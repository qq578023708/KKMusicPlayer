#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QVariantList>

#include <vector>

class QAudioBuffer;
class QAudioBufferOutput;
class QMediaPlayer;

class SpectrumAnalyzer : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList levels READ levels NOTIFY levelsChanged)

public:
    explicit SpectrumAnalyzer(QObject *parent = nullptr);

    void attach(QMediaPlayer *player);
    QVariantList levels() const;

    Q_INVOKABLE void decay();

signals:
    void levelsChanged();

private slots:
    void onAudioBuffer(const QAudioBuffer &buffer);

private:
    QAudioBufferOutput *m_output = nullptr;
    QVariantList m_levels;
    std::vector<double> m_smoothed;
    std::vector<double> m_history;   // rolling mono samples for FFT
    QElapsedTimer m_throttle;
};
