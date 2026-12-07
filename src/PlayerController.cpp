#include "PlayerController.h"

#include "PluginHost.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPainter>
#include <QPainterPath>
#include <QRandomGenerator>
#include <QStandardPaths>
#include <QTextStream>
#include <QTimer>

PlayerController::PlayerController(QObject *parent)
    : QObject(parent),
      m_player(new QMediaPlayer(this)),
      m_audioOutput(new QAudioOutput(this)),
      m_mediaDevices(new QMediaDevices(this)),
      m_network(new QNetworkAccessManager(this))
{
    m_player->setAudioOutput(m_audioOutput);
    m_audioOutput->setVolume(0.7);

    openPlaybackLog();
    logEvent(QStringLiteral("=== session start ==="));

    // Periodically snapshot playback progress so a stop can be diagnosed
    // afterwards (position/duration/state at the exact moment it happens).
    m_logTimer = new QTimer(this);
    m_logTimer->setInterval(2000);
    connect(m_logTimer, &QTimer::timeout, this, &PlayerController::logProgressTick);
    m_logTimer->start();

    // 只在直连网络源播放时监控：网络断开或播放位置长时间冻结就提示用户。
    m_netMonitorTimer = new QTimer(this);
    m_netMonitorTimer->setInterval(1000);
    connect(m_netMonitorTimer, &QTimer::timeout,
            this, &PlayerController::checkNetworkStall);
    QNetworkInformation::loadBackendByFeatures(
        QNetworkInformation::Features{QNetworkInformation::Feature::Reachability});
    if (QNetworkInformation *netInfo = QNetworkInformation::instance()) {
        connect(netInfo, &QNetworkInformation::reachabilityChanged,
                this, &PlayerController::onNetworkReachabilityChanged);
    }

    connect(m_mediaDevices, &QMediaDevices::audioOutputsChanged,
            this, &PlayerController::refreshAudioDevices);
    connect(m_audioOutput, &QAudioOutput::deviceChanged,
            this, &PlayerController::onAudioDeviceChanged);
    refreshAudioDevices();

    connect(m_player, &QMediaPlayer::playingChanged,
            this, &PlayerController::playingChanged);
    connect(m_player, &QMediaPlayer::positionChanged,
            this, &PlayerController::positionChanged);
    connect(m_player, &QMediaPlayer::durationChanged,
            this, &PlayerController::durationChanged);
    connect(m_player, &QMediaPlayer::mediaStatusChanged,
            this, [this](QMediaPlayer::MediaStatus status) {
                logEvent(QStringLiteral("mediaStatus=%1 pos=%2 dur=%3 playing=%4")
                             .arg(static_cast<int>(status))
                             .arg(m_player->position())
                             .arg(m_player->duration())
                             .arg(m_player->isPlaying()));
                // 让 next() 根据播放模式决定：单曲循环重播、顺序播放停在末尾。
                if (status == QMediaPlayer::EndOfMedia && m_playlist.count() > 0)
                    next();
            });
    connect(m_player, &QMediaPlayer::errorOccurred,
            this, [this](QMediaPlayer::Error error, const QString &message) {
                logEvent(QStringLiteral("ERROR code=%1 msg=%2 pos=%3 dur=%4")
                             .arg(static_cast<int>(error))
                             .arg(message)
                             .arg(m_player->position())
                             .arg(m_player->duration()));
                if (error == QMediaPlayer::NetworkError) {
                    // 网络类错误单独走网络提示通道，避免误导成普通播放失败。
                    logEvent(QStringLiteral("network error, notifying user"));
                    emit playbackIssue(QStringLiteral("网络连接异常，播放已中断：") + message);
                } else {
                    emit errorChanged(message);
                }
            });
    connect(m_player, &QMediaPlayer::playingChanged,
            this, [this](bool playing) {
                logEvent(QStringLiteral("playing=%1 pos=%2 dur=%3 status=%4")
                             .arg(playing)
                             .arg(m_player->position())
                             .arg(m_player->duration())
                             .arg(static_cast<int>(m_player->mediaStatus())));
            });
}

QUrl PlayerController::source() const
{
    return m_player->source();
}

bool PlayerController::isPlaying() const
{
    return m_player->isPlaying();
}

qint64 PlayerController::position() const
{
    return m_player->position();
}

qint64 PlayerController::duration() const
{
    return m_player->duration();
}

qreal PlayerController::volume() const
{
    return m_audioOutput->volume();
}

int PlayerController::currentIndex() const
{
    return m_currentIndex;
}

int PlayerController::playMode() const
{
    return m_playMode;
}

QString PlayerController::playModeName() const
{
    switch (m_playMode) {
    case LoopAll:   return QStringLiteral("列表循环");
    case LoopOne:   return QStringLiteral("单曲循环");
    case Shuffle:   return QStringLiteral("随机播放");
    case Sequential:
    default:        return QStringLiteral("顺序播放");
    }
}

void PlayerController::setPlayMode(int mode)
{
    if (mode < Sequential || mode > Shuffle || mode == m_playMode)
        return;
    m_playMode = mode;
    logEvent(QStringLiteral("playMode=%1 (%2)").arg(m_playMode).arg(playModeName()));
    emit playModeChanged();
}

void PlayerController::cyclePlayMode()
{
    setPlayMode((m_playMode + 1) % 4);
}

void PlayerController::toggleShuffle()
{
    setPlayMode(m_playMode == Shuffle ? Sequential : Shuffle);
}

void PlayerController::cycleRepeatMode()
{
    if (m_playMode == LoopAll)
        setPlayMode(LoopOne);
    else if (m_playMode == LoopOne)
        setPlayMode(Sequential);
    else
        setPlayMode(LoopAll);
}

PlaylistModel *PlayerController::playlist()
{
    return &m_playlist;
}

QMediaPlayer *PlayerController::mediaPlayer() const
{
    return m_player;
}

QStringList PlayerController::audioOutputDevices() const
{
    return m_outputDeviceNames.isEmpty() ? QStringList{QStringLiteral("系统默认")}
                                         : m_outputDeviceNames;
}

int PlayerController::audioOutputDeviceIndex() const
{
    return m_outputDeviceIndex;
}

void PlayerController::refreshAudioDevices()
{
    const auto devices = QMediaDevices::audioOutputs();
    QStringList names;
    names.reserve(devices.size());
    for (const QAudioDevice &device : devices)
        names << device.description();

    const QAudioDevice current = m_audioOutput->device();
    m_outputDeviceIndex = -1;
    for (int i = 0; i < devices.size(); ++i) {
        if (devices.at(i) == current) {
            m_outputDeviceIndex = i;
            break;
        }
    }

    m_outputDevices = devices;
    m_outputDeviceNames = names;
    emit audioOutputDevicesChanged();
    emit audioOutputDeviceIndexChanged();
}

void PlayerController::onAudioDeviceChanged()
{
    const QAudioDevice current = m_audioOutput->device();
    for (int i = 0; i < m_outputDevices.size(); ++i) {
        if (m_outputDevices.at(i) == current) {
            if (m_outputDeviceIndex != i) {
                m_outputDeviceIndex = i;
                emit audioOutputDeviceIndexChanged();
            }
            return;
        }
    }
}

void PlayerController::setAudioOutputDeviceIndex(int index)
{
    if (index < 0 || index >= m_outputDevices.size())
        return;
    if (m_outputDeviceIndex == index)
        return;
    m_audioOutput->setDevice(m_outputDevices.at(index));
    m_outputDeviceIndex = index;
    emit audioOutputDeviceIndexChanged();
}

void PlayerController::setSource(const QUrl &url)
{
    if (m_player->source() == url)
        return;
    logEvent(QStringLiteral("setSource url=%1 trackId=%2 plugin=%3")
                 .arg(url.toString(QUrl::FullyEncoded))
                 .arg(m_currentTrackId)
                 .arg(m_currentTrackPluginId));
    resetNetworkMonitor();
    const QString scheme = url.scheme();
    m_remoteSource = (scheme.compare(QStringLiteral("http"), Qt::CaseInsensitive) == 0 ||
                      scheme.compare(QStringLiteral("https"), Qt::CaseInsensitive) == 0);
    m_player->setSource(url);
    if (m_remoteSource && m_player->isPlaying()) {
        m_sourceStarted.restart();
        m_netMonitorTimer->start();
    }
    emit sourceChanged();
}

void PlayerController::setPosition(qint64 ms)
{
    // 用户拖动进度时重新计时，避免把缓冲阶段误判成卡顿。
    if (m_remoteSource) {
        m_sourceStarted.restart();
        m_lastNetPos = -1;
        m_stallSeconds = 0;
        m_stallNotified = false;
    }
    m_player->setPosition(ms);
}

void PlayerController::setVolume(qreal value)
{
    if (qFuzzyCompare(static_cast<qreal>(m_audioOutput->volume()), value))
        return;
    m_audioOutput->setVolume(value);
    emit volumeChanged();
}

void PlayerController::setPluginHost(PluginHost *host)
{
    m_pluginHost = host;
}

void PlayerController::setCurrentIndex(int index)
{
    if (index < 0 || index >= m_playlist.count())
        return;
    if (m_currentIndex == index)
        return;

    m_currentIndex = index;
    emit currentIndexChanged();

    const QString trackId = m_playlist.trackIdAt(index);
    logEvent(QStringLiteral("setCurrentIndex=%1 trackId=%2 plugin=%3")
                 .arg(index)
                 .arg(trackId)
                 .arg(m_playlist.pluginIdAt(index)));
    const QString pluginId = m_playlist.pluginIdAt(index);
    QUrl url = m_playlist.urlAt(index);

    // 曲目信息/封面与是否异步下载无关，先更新，保证界面立即响应。
    if (m_currentTrackId != trackId || m_currentTrackPluginId != pluginId) {
        m_currentTrackId = trackId;
        m_currentTrackPluginId = pluginId;
        emit currentTrackIdChanged(trackId);
    }
    refreshCircularCover();

    // Online tracks have a plugin track id but no direct file url. Resolve the
    // real playable url through the SAME plugin that produced the track.
    // Using an arbitrary "best" plugin here can silently pick a demo plugin.
    if (url.isEmpty() && !trackId.isEmpty() && m_pluginHost) {
        m_player->stop();
        emit sourceChanged();
        const QString resolved = m_pluginHost->resolveUrl(pluginId, trackId, 320);
        if (!resolved.isEmpty()) {
            // 只用直连方案：取到链就交给 QMediaPlayer，不再等待整首下载。
            url = QUrl::fromUserInput(resolved);
        } else {
            emit errorChanged(QStringLiteral("无法获取播放地址: ") + trackId);
        }
    }

    setSource(url);
}

void PlayerController::play()
{
    logEvent(QStringLiteral("call play() pos=%1 dur=%2 status=%3")
                 .arg(m_player->position())
                 .arg(m_player->duration())
                 .arg(static_cast<int>(m_player->mediaStatus())));
    if (!m_player->source().isEmpty()) {
        m_player->play();
        if (m_remoteSource) {
            m_sourceStarted.restart();
            m_lastNetPos = -1;
            m_stallSeconds = 0;
            m_stallNotified = false;
            m_netMonitorTimer->start();
        }
    } else if (m_playlist.count() > 0) {
        // source 为空说明取链/缓存失败，重试当前曲目。playIndex() 现在只调
        // startPlayback()，不会再回到 play()，因此不存在无限递归。
        playIndex(m_currentIndex < 0 ? 0 : m_currentIndex);
    }
}

void PlayerController::pause()
{
    logEvent(QStringLiteral("call pause() pos=%1 dur=%2").arg(m_player->position())
                 .arg(m_player->duration()));
    m_netMonitorTimer->stop();
    m_player->pause();
}

void PlayerController::stop()
{
    logEvent(QStringLiteral("call stop() pos=%1 dur=%2").arg(m_player->position())
                 .arg(m_player->duration()));
    resetNetworkMonitor();
    m_player->stop();
}

void PlayerController::next()
{
    const int count = m_playlist.count();
    if (count == 0)
        return;

    if (m_playMode == LoopOne && m_currentIndex >= 0) {
        logEvent(QStringLiteral("repeat one: restart current track"));
        m_player->setPosition(0);
        if (!m_player->isPlaying())
            m_player->play();
        return;
    }

    int nextIndex = -1;
    if (m_playMode == Shuffle && count > 1) {
        // 优先选不同于当前的曲目，避免伪随机原地不动。
        for (int attempt = 0; attempt < 10 && nextIndex < 0; ++attempt) {
            const int candidate = QRandomGenerator::global()->bounded(count);
            if (candidate != m_currentIndex)
                nextIndex = candidate;
        }
        if (nextIndex < 0)
            nextIndex = (m_currentIndex + 1) % count;
    } else {
        nextIndex = m_currentIndex + 1;
        if (nextIndex >= count) {
            if (m_playMode == Sequential) {
                // 顺序播放到末尾就停住，不回头。
                logEvent(QStringLiteral("sequential playback finished"));
                m_player->stop();
                return;
            }
            nextIndex = 0; // 列表循环
        }
    }
    playIndex(nextIndex);
}

void PlayerController::previous()
{
    if (m_playlist.count() == 0)
        return;
    const int index = m_currentIndex <= 0 ? m_playlist.count() - 1 : m_currentIndex - 1;
    playIndex(index);
}

void PlayerController::playIndex(int index)
{
    if (index < 0 || index >= m_playlist.count())
        return;
    // Re-clicking the current row must retry resolution/playback instead of
    // being swallowed by setCurrentIndex()'s equality guard.
    if (m_currentIndex == index) {
        m_player->stop();
        setSource(QUrl());
        m_currentIndex = -1;
        emit currentIndexChanged();
    }
    setCurrentIndex(index);
    // 不调用 play()：play() 在 source 为空时会回掉 playIndex(0)，
    // 取链失败时会形成无限递归。这里直接尝试起播即可。
    startPlayback();
}

void PlayerController::startPlayback()
{
    if (!m_player->source().isEmpty())
        m_player->play();
}

QString PlayerController::currentTrackPluginId() const
{
    return m_currentTrackPluginId;
}

void PlayerController::resetPlaylist()
{
    resetNetworkMonitor();
    m_player->stop();
    m_playlist.clear();
    m_currentIndex = -1;
    m_currentTrackId.clear();
    m_currentTrackPluginId.clear();
    emit currentIndexChanged();
    emit currentTrackIdChanged(QString());
    refreshCircularCover();
    setSource(QUrl());
}

void PlayerController::movePlaylistTrack(int from, int to)
{
    if (!m_playlist.moveTrack(from, to))
        return;
    // 当前曲目只是位置变化，source/trackId 都不变，只修正索引。
    int newIndex = m_currentIndex;
    if (from == m_currentIndex)
        newIndex = to;
    else if (from < m_currentIndex && to >= m_currentIndex)
        --newIndex;
    else if (from > m_currentIndex && to <= m_currentIndex)
        ++newIndex;
    if (newIndex != m_currentIndex) {
        m_currentIndex = newIndex;
        emit currentIndexChanged();
    }
    logEvent(QStringLiteral("moveTrack %1 -> %2, currentIndex=%3")
                 .arg(from).arg(to).arg(m_currentIndex));
}

void PlayerController::removePlaylistTrack(int index)
{
    if (index < 0 || index >= m_playlist.count())
        return;
    const bool removingCurrent = (index == m_currentIndex);
    m_playlist.removeTrack(index);
    logEvent(QStringLiteral("removeTrack=%1 wasCurrent=%2").arg(index).arg(removingCurrent));

    if (removingCurrent) {
        // 删除正在播放的曲目：停止播放，顺延选中下一首但不自动起播。
        resetNetworkMonitor();
        m_player->stop();
        const int next = qMin(index, m_playlist.count() - 1);
        m_currentIndex = next;
        const QString trackId = (next >= 0) ? m_playlist.trackIdAt(next) : QString();
        const QString pluginId = (next >= 0) ? m_playlist.pluginIdAt(next) : QString();
        if (m_currentTrackId != trackId || m_currentTrackPluginId != pluginId) {
            m_currentTrackId = trackId;
            m_currentTrackPluginId = pluginId;
            emit currentTrackIdChanged(trackId);
        }
        refreshCircularCover();
        setSource(QUrl());
        emit currentIndexChanged();
    } else if (index < m_currentIndex) {
        --m_currentIndex;
        emit currentIndexChanged();
    }
}

void PlayerController::addFileUrl(const QUrl &url)
{
    if (!url.isValid())
        return;

    const QString fileName = url.isLocalFile()
        ? QFileInfo(url.toLocalFile()).completeBaseName()
        : url.fileName();

    m_playlist.addTrack(fileName.isEmpty() ? url.toString() : fileName,
                        QStringLiteral("本地文件"), url);

    if (m_currentIndex < 0)
        setCurrentIndex(0);
}

void PlayerController::openPlaybackLog()
{
    const QString dir = QCoreApplication::applicationDirPath();
    const QString path = QDir(dir).filePath(QStringLiteral("playback.log"));
    m_logFile = new QFile(path, this);
    // Append so multiple sessions accumulate; each session is delimited.
    if (!m_logFile->open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text))
        return;
}

void PlayerController::logEvent(const QString &message)
{
    if (!m_logFile || !m_logFile->isOpen())
        return;
    const QString ts = QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss.zzz"));
    QTextStream out(m_logFile);
    out << ts << QStringLiteral(" ") << message << Qt::endl;
}

void PlayerController::resetNetworkMonitor()
{
    if (m_netMonitorTimer)
        m_netMonitorTimer->stop();
    m_remoteSource = false;
    m_lastNetPos = -1;
    m_stallSeconds = 0;
    m_stallNotified = false;
    m_offlineNotified = false;
}

void PlayerController::checkNetworkStall()
{
    if (!m_remoteSource || !m_player->isPlaying()) {
        m_stallSeconds = 0;
        return;
    }
    // 起播/恢复播放后给 8 秒缓冲宽限，避免正常加载被误判为卡顿。
    if (m_sourceStarted.elapsed() < 8000)
        return;

    const qint64 pos = m_player->position();
    if (pos != m_lastNetPos) {
        m_lastNetPos = pos;
        m_stallSeconds = 0;
        if (m_stallNotified) {
            m_stallNotified = false;
            emit playbackIssue(QStringLiteral("网络已恢复，播放继续"));
            logEvent(QStringLiteral("network playback recovered pos=%1").arg(pos));
        }
        return;
    }

    if (++m_stallSeconds < 5 || m_stallNotified)
        return;

    m_stallNotified = true;
    logEvent(QStringLiteral("network stall pos=%1 status=%2, notifying user")
                 .arg(pos).arg(static_cast<int>(m_player->mediaStatus())));
    emit playbackIssue(QStringLiteral("网络卡顿，播放已停止推进，请检查网络或稍后重试"));
}

void PlayerController::onNetworkReachabilityChanged(QNetworkInformation::Reachability reachability)
{
    if (reachability == QNetworkInformation::Reachability::Disconnected) {
        logEvent(QStringLiteral("network reachability=Disconnected"));
        if (m_remoteSource && (m_player->isPlaying() || m_netMonitorTimer->isActive()) &&
            !m_offlineNotified) {
            m_offlineNotified = true;
            emit playbackIssue(QStringLiteral("网络连接已断开，播放可能中断，请检查网络后重试"));
        }
        return;
    }
    if (m_offlineNotified && reachability != QNetworkInformation::Reachability::Unknown) {
        m_offlineNotified = false;
        emit playbackIssue(QStringLiteral("网络已恢复，播放继续"));
    }
}

void PlayerController::logProgressTick()
{
    // Only log while something is loaded/playing to keep the file compact.
    const QMediaPlayer::MediaStatus status = m_player->mediaStatus();
    if (status == QMediaPlayer::NoMedia)
        return;
    logEvent(QStringLiteral("TICK pos=%1 dur=%2 status=%3 playing=%4 idx=%5 trackId=%6")
                 .arg(m_player->position())
                 .arg(m_player->duration())
                 .arg(static_cast<int>(status))
                 .arg(m_player->isPlaying())
                 .arg(m_currentIndex)
                 .arg(m_currentTrackId));
}

QString PlayerController::circularCover() const
{
    return m_circularCover;
}

QString PlayerController::circularCoverUrl(const QString &remoteUrl)
{
    if (remoteUrl.isEmpty())
        return QString();

    // 统一做一次 URL 规范化，保证请求 URL 与 playlist 中的源字符串可比较。
    const QString source = QUrl(remoteUrl).toString();
    const QUrl local = makeCircularCover(QUrl(source));
    if (!local.isEmpty())
        return local.toString();

    // 远程且缓存未命中：后台下载，返回空让 QML 先显示占位；
    // 完成后 coverChanged 通知绑定重新求值。
    const bool isRemote = source.startsWith(QStringLiteral("http://"), Qt::CaseInsensitive) ||
                          source.startsWith(QStringLiteral("https://"), Qt::CaseInsensitive);
    if (isRemote && !m_pendingCovers.contains(source)) {
        m_pendingCovers.insert(source);
        QNetworkRequest request{QUrl(source)};
        request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                             QNetworkRequest::NoLessSafeRedirectPolicy);
        QNetworkReply *reply = m_network->get(request);
        connect(reply, &QNetworkReply::finished,
                this, &PlayerController::onCoverDownloadFinished);
    }
    return QString();
}

QUrl PlayerController::makeCircularCover(const QUrl &remoteUrl) const
{
    if (remoteUrl.isEmpty())
        return QUrl();

    const QString source = remoteUrl.toString();
    const bool isRemote = source.startsWith(QStringLiteral("http://"), Qt::CaseInsensitive) ||
                          source.startsWith(QStringLiteral("https://"), Qt::CaseInsensitive);
    if (!isRemote)
        return remoteUrl; // 本地文件直接显示

    QString dir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    if (dir.isEmpty())
        dir = QDir::tempPath();
    dir = QDir(dir).filePath(QStringLiteral("ModernMusicPlayer/covers"));

    const QByteArray key = QCryptographicHash::hash(source.toUtf8(),
                                                    QCryptographicHash::Md5).toHex();
    const QString path = QDir(dir).filePath(QString::fromLatin1(key) + QStringLiteral(".png"));
    if (QFileInfo::exists(path))
        return QUrl::fromLocalFile(path);
    return QUrl();
}

void PlayerController::refreshCircularCover()
{
    const QString source = (m_currentIndex >= 0)
        ? m_playlist.coverUrlAt(m_currentIndex) : QString();
    const QString value = circularCoverUrl(source);
    if (m_circularCover != value) {
        m_circularCover = value;
        emit coverChanged();
    }
}

void PlayerController::onCoverDownloadFinished()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply)
        return;
    const QString source = reply->url().toString();
    m_pendingCovers.remove(source);
    const bool ok = reply->error() == QNetworkReply::NoError;
    QByteArray data = ok ? reply->readAll() : QByteArray();
    reply->deleteLater();
    if (!ok || data.isEmpty())
        return;

    QString dir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    if (dir.isEmpty())
        dir = QDir::tempPath();
    dir = QDir(dir).filePath(QStringLiteral("ModernMusicPlayer/covers"));
    QDir().mkpath(dir);
    const QByteArray key = QCryptographicHash::hash(source.toUtf8(),
                                                    QCryptographicHash::Md5).toHex();
    const QString path = QDir(dir).filePath(QString::fromLatin1(key) + QStringLiteral(".png"));

    if (!QFileInfo::exists(path)) {
        QImage src;
        if (!src.loadFromData(data))
            return;
        // Center crop to a square, then render into a transparent PNG through
        // an antialiased circular clip (same visual result as before).
        const int side = std::min(src.width(), src.height());
        const QRect square((src.width() - side) / 2, (src.height() - side) / 2, side, side);
        const int size = 512;
        QImage out(size, size, QImage::Format_ARGB32_Premultiplied);
        out.fill(Qt::transparent);
        QPainter painter(&out);
        painter.setRenderHint(QPainter::Antialiasing, true);
        painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
        QPainterPath clipPath;
        clipPath.addEllipse(QRectF(0.5, 0.5, size - 1, size - 1));
        painter.setClipPath(clipPath);
        painter.drawImage(QRect(0, 0, size, size), src, square);
        painter.end();
        if (!out.save(path, "PNG"))
            return;
    }

    const QString current = QUrl((m_currentIndex >= 0)
        ? m_playlist.coverUrlAt(m_currentIndex) : QString()).toString();
    if (current == source) {
        const QString value = QUrl::fromLocalFile(path).toString();
        if (m_circularCover != value) {
            m_circularCover = value;
            emit coverChanged();
        }
    }
}
