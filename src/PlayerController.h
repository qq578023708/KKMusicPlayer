#pragma once

#include <QAudioDevice>
#include <QAudioOutput>
#include <QMediaDevices>
#include <QMediaPlayer>
#include <QObject>
#include <QStringList>
#include <QUrl>

#include "PlaylistModel.h"

class PluginHost;
class QFile;
class QNetworkAccessManager;
class QNetworkReply;
class QTimer;

class PlayerController : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QUrl source READ source WRITE setSource NOTIFY sourceChanged)
    Q_PROPERTY(bool playing READ isPlaying NOTIFY playingChanged)
    Q_PROPERTY(qint64 position READ position WRITE setPosition NOTIFY positionChanged)
    Q_PROPERTY(qint64 duration READ duration NOTIFY durationChanged)
    Q_PROPERTY(qreal volume READ volume WRITE setVolume NOTIFY volumeChanged)
    Q_PROPERTY(int currentIndex READ currentIndex WRITE setCurrentIndex NOTIFY currentIndexChanged)
    Q_PROPERTY(PlaylistModel *playlist READ playlist CONSTANT)
    Q_PROPERTY(QStringList audioOutputDevices READ audioOutputDevices NOTIFY audioOutputDevicesChanged)
    Q_PROPERTY(int audioOutputDeviceIndex READ audioOutputDeviceIndex WRITE setAudioOutputDeviceIndex NOTIFY audioOutputDeviceIndexChanged)

public:
    explicit PlayerController(QObject *parent = nullptr);

    QUrl source() const;
    bool isPlaying() const;
    qint64 position() const;
    qint64 duration() const;
    qreal volume() const;
    int currentIndex() const;
    PlaylistModel *playlist();
    QMediaPlayer *mediaPlayer() const;
    QStringList audioOutputDevices() const;
    int audioOutputDeviceIndex() const;

    void setSource(const QUrl &url);
    void setPosition(qint64 ms);
    void setVolume(qreal value);
    void setCurrentIndex(int index);
    void setAudioOutputDeviceIndex(int index);

    void setPluginHost(PluginHost *host);

    Q_INVOKABLE void play();
    Q_INVOKABLE void pause();
    Q_INVOKABLE void stop();
    Q_INVOKABLE void next();
    Q_INVOKABLE void previous();
    Q_INVOKABLE void playIndex(int index);
    Q_INVOKABLE void addFileUrl(const QUrl &url);
    Q_INVOKABLE void resetPlaylist();
    Q_INVOKABLE QString currentTrackPluginId() const;
    // Download a remote cover, crop it into an antialiased circle with QPainter,
    // cache the PNG locally and return a file:// URL. Empty input returns empty.
    Q_INVOKABLE QString circularCoverUrl(const QString &remoteUrl);
    // Download a track into the user's Downloads/KKMusicPlayer folder and add
    // it to the local library when finished.
    Q_INVOKABLE void downloadTrack(const QString &title, const QString &artist,
                                   const QString &trackId, const QString &pluginId,
                                   const QString &url);

signals:
    void downloadFinished(const QString &path);
    void downloadFailed(const QString &message);
    void sourceChanged();
    void playingChanged();
    void positionChanged();
    void durationChanged();
    void volumeChanged();
    void currentIndexChanged();
    void audioOutputDevicesChanged();
    void audioOutputDeviceIndexChanged();
    void errorChanged(const QString &message);
    void currentTrackIdChanged(const QString &trackId);

private slots:
    void refreshAudioDevices();
    void onAudioDeviceChanged();
    void logProgressTick();
    void onDownloadFinished();

private:
    // Lightweight on-disk playback log (playback.log next to the executable).
    // Used to diagnose "playback stops halfway" issues after the fact.
    void logEvent(const QString &message);
    void openPlaybackLog();
    // Download a remote URL to a local cache file and return the file:// URL.
    // Qt's network-stream playback can stall mid-track (state stays BufferedMedia
    // but position freezes); playing from a local file avoids that entirely.
    QString toLocalCache(const QString &remoteUrl, const QString &cacheKey);
    QUrl toCircularCover(const QUrl &remoteUrl);

    QMediaPlayer *m_player = nullptr;
    QAudioOutput *m_audioOutput = nullptr;
    PlaylistModel m_playlist;
    int m_currentIndex = -1;
    QMediaDevices *m_mediaDevices = nullptr;
    QList<QAudioDevice> m_outputDevices;
    QStringList m_outputDeviceNames;
    int m_outputDeviceIndex = -1;
    PluginHost *m_pluginHost = nullptr;
    QString m_currentTrackId;
    QString m_currentTrackPluginId;

    QFile *m_logFile = nullptr;
    QTimer *m_logTimer = nullptr;

    QNetworkAccessManager *m_downloadManager = nullptr;
    QNetworkReply *m_downloadReply = nullptr;
    QString m_downloadPath;
};
