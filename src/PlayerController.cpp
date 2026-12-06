#include "PlayerController.h"

#include "PluginHost.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPainter>
#include <QPainterPath>
#include <QStandardPaths>
#include <QTextStream>
#include <QTimer>

PlayerController::PlayerController(QObject *parent)
    : QObject(parent),
      m_player(new QMediaPlayer(this)),
      m_audioOutput(new QAudioOutput(this)),
      m_mediaDevices(new QMediaDevices(this))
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
                if (status == QMediaPlayer::EndOfMedia && m_playlist.count() > 1)
                    next();
            });
    connect(m_player, &QMediaPlayer::errorOccurred,
            this, [this](QMediaPlayer::Error error, const QString &message) {
                logEvent(QStringLiteral("ERROR code=%1 msg=%2 pos=%3 dur=%4")
                             .arg(static_cast<int>(error))
                             .arg(message)
                             .arg(m_player->position())
                             .arg(m_player->duration()));
                emit errorChanged(message);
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
    m_player->setSource(url);
    emit sourceChanged();
}

void PlayerController::setPosition(qint64 ms)
{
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

    // Online tracks have a plugin track id but no direct file url. Resolve the
    // real playable url through the SAME plugin that produced the track.
    // Using an arbitrary "best" plugin here can silently pick a demo plugin.
    if (url.isEmpty() && !trackId.isEmpty() && m_pluginHost) {
        m_player->stop();
        emit sourceChanged();
        const QString resolved = m_pluginHost->resolveUrl(pluginId, trackId, 320);
        if (!resolved.isEmpty()) {
            // Cache the full audio locally first. Qt's direct network-stream
            // playback can freeze mid-track (BufferedMedia + playing=1 but
            // position stops), which is exactly the reported "stops halfway".
            const QString local = toLocalCache(resolved, trackId);
            url = QUrl::fromUserInput(local.isEmpty() ? resolved : local);
        } else {
            emit errorChanged(QStringLiteral("无法获取播放地址: ") + trackId);
        }
    }

    if (m_currentTrackId != trackId || m_currentTrackPluginId != pluginId) {
        m_currentTrackId = trackId;
        m_currentTrackPluginId = pluginId;
        emit currentTrackIdChanged(trackId);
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
    } else if (m_playlist.count() > 0) {
        playIndex(0);
    }
}

void PlayerController::pause()
{
    logEvent(QStringLiteral("call pause() pos=%1 dur=%2").arg(m_player->position())
                 .arg(m_player->duration()));
    m_player->pause();
}

void PlayerController::stop()
{
    logEvent(QStringLiteral("call stop() pos=%1 dur=%2").arg(m_player->position())
                 .arg(m_player->duration()));
    m_player->stop();
}

void PlayerController::next()
{
    if (m_playlist.count() == 0)
        return;
    playIndex((m_currentIndex + 1) % m_playlist.count());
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
    m_player->play();
}

QString PlayerController::currentTrackPluginId() const
{
    return m_currentTrackPluginId;
}

void PlayerController::resetPlaylist()
{
    m_player->stop();
    m_playlist.clear();
    m_currentIndex = -1;
    m_currentTrackId.clear();
    m_currentTrackPluginId.clear();
    emit currentIndexChanged();
    emit currentTrackIdChanged(QString());
    setSource(QUrl());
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

QString PlayerController::toLocalCache(const QString &remoteUrl, const QString &cacheKey)
{
    if (remoteUrl.isEmpty())
        return QString();
    if (!remoteUrl.startsWith(QStringLiteral("http://"), Qt::CaseInsensitive) &&
        !remoteUrl.startsWith(QStringLiteral("https://"), Qt::CaseInsensitive))
        return remoteUrl; // already a local file url

    QString dir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    if (dir.isEmpty())
        dir = QDir::tempPath();
    dir = QDir(dir).filePath(QStringLiteral("ModernMusicPlayer/audio"));
    QDir().mkpath(dir);

    // Sanitize the key into a safe filename.
    QString name = cacheKey;
    for (QChar c : name) {
        if (!c.isLetterOrNumber() && c != QLatin1Char('_') && c != QLatin1Char('-'))
            c = QLatin1Char('_');
    }
    if (name.isEmpty())
        name = QStringLiteral("track");
    const QString path = QDir(dir).filePath(name + QStringLiteral(".mp3"));

    // Cache hit: reuse a non-trivial file.
    QFileInfo existing(path);
    if (existing.exists() && existing.size() > 4096) {
        logEvent(QStringLiteral("cache hit key=%1 path=%2").arg(cacheKey, path));
        return QUrl::fromLocalFile(path).toString();
    }

    logEvent(QStringLiteral("cache download start key=%1 url=%2")
                 .arg(cacheKey, remoteUrl));
    QNetworkAccessManager manager;
    QNetworkRequest request{remoteUrl};
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::NoLessSafeRedirectPolicy);
    QNetworkReply *reply = manager.get(request);

    QEventLoop loop;
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    loop.exec();

    const bool ok = (reply->error() == QNetworkReply::NoError);
    QByteArray data;
    if (ok)
        data = reply->readAll();
    const QString err = reply->errorString();
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    reply->deleteLater();

    if (!ok || data.size() <= 4096) {
        logEvent(QStringLiteral("cache download FAIL key=%1 status=%2 err=%3")
                     .arg(cacheKey).arg(status).arg(err));
        return QString(); // caller falls back to the remote URL
    }

    QFile out(path);
    if (!out.open(QIODevice::WriteOnly) || out.write(data) != data.size()) {
        logEvent(QStringLiteral("cache write FAIL key=%1 path=%2").arg(cacheKey, path));
        return QString();
    }
    out.close();
    logEvent(QStringLiteral("cache download done key=%1 bytes=%2 path=%3")
                 .arg(cacheKey).arg(data.size()).arg(path));
    return QUrl::fromLocalFile(path).toString();
}

void PlayerController::downloadTrack(const QString &title, const QString &artist,
                                     const QString &trackId, const QString &pluginId,
                                     const QString &url)
{
    if (m_downloadReply) {
        emit downloadFailed(QStringLiteral("已有下载任务进行中，请稍后再试"));
        return;
    }

    QString remote = url;
    if (remote.isEmpty() && !trackId.isEmpty() && m_pluginHost)
        remote = m_pluginHost->resolveUrl(pluginId, trackId, 320);

    if (remote.isEmpty()) {
        emit downloadFailed(QStringLiteral("无法获取下载地址，请确认音源插件可用"));
        return;
    }

    QString dir = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    if (dir.isEmpty())
        dir = QStandardPaths::writableLocation(QStandardPaths::MusicLocation);
    if (dir.isEmpty())
        dir = QDir::homePath();
    dir = QDir(dir).filePath(QStringLiteral("KKMusicPlayer"));
    if (!QDir().mkpath(dir)) {
        emit downloadFailed(QStringLiteral("无法创建下载目录"));
        return;
    }

    QString base = artist.trimmed();
    if (!base.isEmpty())
        base += QStringLiteral(" - ");
    base += title.trimmed();
    for (QChar c : base) {
        if (c.isLetterOrNumber() || c == QLatin1Char('_') || c == QLatin1Char('-'))
            continue;
        c = QLatin1Char('_');
    }
    if (base.trimmed().isEmpty())
        base = QStringLiteral("track");
    base = base.left(120);

    QString path = QDir(dir).filePath(base + QStringLiteral(".mp3"));
    for (int n = 2; QFileInfo::exists(path); ++n)
        path = QDir(dir).filePath(base + QStringLiteral("_%1.mp3").arg(n));
    m_downloadPath = path;

    if (remote.startsWith(QStringLiteral("file://"), Qt::CaseInsensitive)) {
        const QString local = QUrl(remote).toLocalFile();
        if (QFile::copy(local, path))
            emit downloadFinished(path);
        else
            emit downloadFailed(QStringLiteral("复制本地文件失败"));
        return;
    }

    if (!remote.startsWith(QStringLiteral("http://"), Qt::CaseInsensitive) &&
        !remote.startsWith(QStringLiteral("https://"), Qt::CaseInsensitive)) {
        emit downloadFailed(QStringLiteral("不支持的下载地址"));
        return;
    }

    if (!m_downloadManager) {
        m_downloadManager = new QNetworkAccessManager(this);
        connect(m_downloadManager, &QNetworkAccessManager::finished,
                this, &PlayerController::onDownloadFinished);
    }

    QNetworkRequest request{remote};
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::NoLessSafeRedirectPolicy);
    m_downloadReply = m_downloadManager->get(request);
}

void PlayerController::onDownloadFinished()
{
    QNetworkReply *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply || reply != m_downloadReply)
        return;
    m_downloadReply = nullptr;

    if (reply->error() != QNetworkReply::NoError) {
        const QString message = reply->errorString();
        reply->deleteLater();
        QFile::remove(m_downloadPath);
        emit downloadFailed(message);
        return;
    }

    const QByteArray data = reply->readAll();
    reply->deleteLater();
    if (data.size() <= 4096) {
        QFile::remove(m_downloadPath);
        emit downloadFailed(QStringLiteral("下载内容为空或过小"));
        return;
    }

    QFile out(m_downloadPath);
    if (!out.open(QIODevice::WriteOnly) || out.write(data) != data.size()) {
        emit downloadFailed(QStringLiteral("保存下载文件失败"));
        return;
    }
    out.close();
    emit downloadFinished(m_downloadPath);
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

QString PlayerController::circularCoverUrl(const QString &remoteUrl)
{
    if (remoteUrl.isEmpty())
        return QString();
    const QUrl local = toCircularCover(QUrl(remoteUrl));
    return local.isEmpty() ? QString() : local.toString();
}

QUrl PlayerController::toCircularCover(const QUrl &remoteUrl)
{
    if (remoteUrl.isEmpty())
        return QUrl();

    const QString source = remoteUrl.toString();
    const bool isRemote = source.startsWith(QStringLiteral("http://"), Qt::CaseInsensitive) ||
                          source.startsWith(QStringLiteral("https://"), Qt::CaseInsensitive);
    if (!isRemote)
        return remoteUrl; // already local

    QString dir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    if (dir.isEmpty())
        dir = QDir::tempPath();
    dir = QDir(dir).filePath(QStringLiteral("ModernMusicPlayer/covers"));
    QDir().mkpath(dir);

    // Stable cache filename from the URL.
    const QByteArray key = QCryptographicHash::hash(source.toUtf8(),
                                                    QCryptographicHash::Md5).toHex();
    const QString path = QDir(dir).filePath(QString::fromLatin1(key) + QStringLiteral(".png"));
    if (QFileInfo::exists(path))
        return QUrl::fromLocalFile(path);

    QNetworkAccessManager manager;
    QNetworkRequest request{remoteUrl};
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::NoLessSafeRedirectPolicy);
    QNetworkReply *reply = manager.get(request);
    QEventLoop loop;
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    loop.exec();
    const bool ok = (reply->error() == QNetworkReply::NoError);
    QByteArray data = ok ? reply->readAll() : QByteArray();
    reply->deleteLater();
    if (!ok || data.isEmpty())
        return QUrl();

    QImage src;
    if (!src.loadFromData(data))
        return QUrl();

    // Center crop to a square, then render into a transparent PNG through an
    // antialiased circular clip. QPainter's clip path + Antialiasing gives a
    // mathematically smooth edge, independent of display size.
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
        return QUrl();
    return QUrl::fromLocalFile(path);
}
