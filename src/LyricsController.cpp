#include "LyricsController.h"

#include "PlayerController.h"

#include <QRegularExpression>
#include <QVariantMap>

#include <algorithm>

namespace {

struct LyricEntry {
    qint64 time;
    QString text;
};

} // namespace

LyricsController::LyricsController(PlayerController *player, QObject *parent)
    : QObject(parent),
      m_player(player)
{
    if (m_player)
        connect(m_player, &PlayerController::positionChanged,
                this, &LyricsController::onPositionChanged);
}

void LyricsController::loadLrc(const QString &lrc)
{
    QVector<LyricEntry> entries;
    const QRegularExpression tag(QStringLiteral("\\[(\\d{1,3}):(\\d{1,2}(?:\\.\\d{1,3})?)\\]"));

    const QStringList lines = lrc.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (const QString &line : lines) {
        QRegularExpressionMatchIterator iterator = tag.globalMatch(line);
        QString text;
        QVector<qint64> stamps;

        while (iterator.hasNext()) {
            const QRegularExpressionMatch match = iterator.next();
            const qint64 ms = match.captured(1).toLongLong() * 60000
                              + qRound(match.captured(2).toDouble() * 1000.0);
            stamps.append(ms);
            text = line.mid(match.capturedEnd()).trimmed();
        }

        if (stamps.isEmpty() || text.isEmpty())
            continue;
        for (qint64 stamp : stamps)
            entries.append({ stamp, text });
    }

    std::sort(entries.begin(), entries.end(), [](const LyricEntry &a, const LyricEntry &b) {
        return a.time < b.time;
    });

    m_times.clear();
    m_lines.clear();
    for (const LyricEntry &entry : entries) {
        m_times.append(entry.time);
        QVariantMap item;
        item[QStringLiteral("time")] = entry.time;
        item[QStringLiteral("text")] = entry.text;
        m_lines.append(item);
    }

    emit linesChanged();
    onPositionChanged();
}

void LyricsController::loadDemo()
{
    loadLrc(QStringLiteral(
        "[00:00.00]示例曲目\n"
        "[00:03.00]欢迎使用现代音乐播放器\n"
        "[00:06.00]深色沉浸界面与旋转唱片\n"
        "[00:09.00]右侧是随播放进度滚动的歌词\n"
        "[00:12.00]底部频谱来自真实解码音频\n"
        "[00:15.00]左侧插件会自动加载扩展能力\n"
        "[00:18.00]拖入本地音频文件即可开始播放\n"
        "[00:21.00]排行榜与歌词由插件提供\n"
        "[00:24.00]接口保持纯 C ABI 方便扩展\n"
        "[00:27.00]这是最后一句示例歌词\n"
    ));
}

QVariantList LyricsController::lines() const
{
    return m_lines;
}

int LyricsController::currentIndex() const
{
    return m_currentIndex;
}

QString LyricsController::plainText() const
{
    QStringList texts;
    for (const QVariant &line : m_lines)
        texts.append(line.toMap().value(QStringLiteral("text")).toString());
    return texts.join(QLatin1Char('\n'));
}

void LyricsController::onPositionChanged()
{
    int index = -1;
    const qint64 position = m_player ? m_player->position() : 0;
    for (int i = 0; i < m_times.size(); ++i) {
        if (m_times.at(i) <= position)
            index = i;
        else
            break;
    }

    if (index != m_currentIndex) {
        m_currentIndex = index;
        emit currentIndexChanged();
    }
}
