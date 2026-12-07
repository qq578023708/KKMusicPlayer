#include "SpectrumAnalyzer.h"

#include <QAudioBuffer>
#include <QAudioBufferOutput>
#include <QAudioFormat>
#include <QMediaPlayer>

#include <algorithm>
#include <cmath>
#include <complex>

namespace {

// FFT 窗口固定取 1024 个采样点。单次 QAudioBuffer 通常不足这个长度，
// 由 m_history 滚动累积后再做变换，避免补零造成的频谱失真。
constexpr int kFftSize = 1024;
constexpr int kBands = 96;
constexpr double kPi = 3.14159265358979323846;

void inPlaceFft(std::vector<std::complex<double>> &data)
{
    const int n = static_cast<int>(data.size());

    for (int i = 1, j = 0; i < n; ++i) {
        int bit = n >> 1;
        for (; j & bit; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j)
            std::swap(data[i], data[j]);
    }

    for (int length = 2; length <= n; length <<= 1) {
        const double angle = -2.0 * kPi / length;
        const std::complex<double> step(std::cos(angle), std::sin(angle));
        for (int start = 0; start < n; start += length) {
            std::complex<double> factor(1.0, 0.0);
            for (int i = 0; i < length / 2; ++i) {
                const std::complex<double> even = data[start + i];
                const std::complex<double> odd = data[start + i + length / 2] * factor;
                data[start + i] = even + odd;
                data[start + i + length / 2] = even - odd;
                factor *= step;
            }
        }
    }
}

} // namespace

SpectrumAnalyzer::SpectrumAnalyzer(QObject *parent)
    : QObject(parent),
      m_smoothed(kBands, 0.0),
      m_history(kFftSize, 0.0)
{
    m_levels.reserve(kBands);
    for (int i = 0; i < kBands; ++i)
        m_levels.append(0.0);
    m_throttle.start();
}

void SpectrumAnalyzer::attach(QMediaPlayer *player)
{
    if (!player)
        return;

    if (!m_output) {
        m_output = new QAudioBufferOutput(this);
        connect(m_output, &QAudioBufferOutput::audioBufferReceived,
                this, &SpectrumAnalyzer::onAudioBuffer);
    }
    player->setAudioBufferOutput(m_output);
}

QVariantList SpectrumAnalyzer::levels() const
{
    return m_levels;
}

void SpectrumAnalyzer::decay()
{
    bool changed = false;
    for (int i = 0; i < kBands; ++i) {
        const double next = m_smoothed[i] * 0.88;
        if (std::abs(next - m_smoothed[i]) > 0.0001) {
            m_smoothed[i] = next;
            m_levels[i] = next;
            changed = true;
        }
    }
    if (changed)
        emit levelsChanged();
}

void SpectrumAnalyzer::onAudioBuffer(const QAudioBuffer &buffer)
{
    if (m_throttle.elapsed() < 30)
        return;
    m_throttle.restart();

    const QAudioFormat format = buffer.format();
    const int sampleRate = format.sampleRate();
    const qsizetype frames = buffer.frameCount();
    if (sampleRate <= 0 || frames <= 0)
        return;

    const int channels = std::max(1, format.channelCount());
    const qsizetype totalSamples = frames * channels;

    // 把本次 buffer 的单声道样本滚入历史缓冲，凑够 kFftSize 个连续采样再做 FFT。
    // 单次 QAudioBuffer 通常只有 512~1024 帧，直接用它补零会让频谱失真。
    const int take = static_cast<int>(std::min<qsizetype>(frames, kFftSize));
    if (take == 0)
        return;
    std::move(m_history.begin() + take, m_history.end(), m_history.begin());

    const bool int16 = format.sampleFormat() == QAudioFormat::Int16;
    const bool floating = format.sampleFormat() == QAudioFormat::Float;
    if (!int16 && !floating)
        return;
    const qint16 *i16 = int16 ? buffer.constData<qint16>() : nullptr;
    const float *f32 = floating ? buffer.constData<float>() : nullptr;

    for (int i = 0; i < take; ++i) {
        double mono = 0.0;
        for (int ch = 0; ch < channels; ++ch) {
            const qsizetype source = static_cast<qsizetype>(i) * channels + ch;
            if (source >= totalSamples)
                continue;
            mono += int16 ? (i16 ? i16[source] / 32768.0 : 0.0)
                          : (f32 ? static_cast<double>(f32[source]) : 0.0);
        }
        m_history[kFftSize - take + i] = mono / channels;
    }

    std::vector<std::complex<double>> samples(kFftSize);
    for (int i = 0; i < kFftSize; ++i) {
        const double window = 0.5 * (1.0 - std::cos(2.0 * kPi * i / (kFftSize - 1)));
        samples[i] = std::complex<double>(m_history[i] * window, 0.0);
    }

    inPlaceFft(samples);

    // 收窄采样范围：极低频能量集中容易顶格，高频尾段几乎无能量。
    // 起始频率按对数跨度累计上移约 30%（80Hz -> 340Hz），减少低频区域占比。
    const double minFrequency = 340.0;
    const double maxFrequency = 10000.0;
    const double scale = maxFrequency / minFrequency;

    for (int band = 0; band < kBands; ++band) {
        const double low = minFrequency * std::pow(scale, double(band) / kBands);
        const double high = minFrequency * std::pow(scale, double(band + 1) / kBands);

        int lowBin = std::max(1, static_cast<int>(low * kFftSize / sampleRate));
        int highBin = static_cast<int>(high * kFftSize / sampleRate);
        highBin = std::min(kFftSize / 2 - 1, std::max(lowBin + 1, highBin));

        double sum = 0.0;
        for (int bin = lowBin; bin <= highBin; ++bin)
            sum += std::abs(samples[bin]);

        const double magnitude = sum / (highBin - lowBin + 1) / kFftSize;
        // 低频额外的能量倾斜补偿，避免前段柱子长期顶格
        const double tilt = 0.55 + 0.45 * (double(band) / (kBands - 1));
        double level = std::log10(1.0 + magnitude * 6000.0 * tilt) / 2.0;
        level = std::clamp(level, 0.0, 1.0);

        m_smoothed[band] = std::max(level, m_smoothed[band] * 0.86);
        m_levels[band] = m_smoothed[band];
    }

    emit levelsChanged();
}
