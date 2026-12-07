#pragma once

#include <QAudioDevice>
#include <QAudioOutput>
#include <QElapsedTimer>
#include <QMediaDevices>
#include <QNetworkInformation>
#include <QMediaPlayer>
#include <QObject>
#include <QSet>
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
    Q_PROPERTY(int playMode READ playMode WRITE setPlayMode NOTIFY playModeChanged)
    Q_PROPERTY(QString playModeName READ playModeName NOTIFY playModeChanged)
    // 当前曲目的圆形封面（本地 PNG）。缓存未命中时异步生成，完成后 coverChanged 通知。
    Q_PROPERTY(QString circularCover READ circularCover NOTIFY coverChanged)

public:
    // 播放模式：顺序 / 列表循环 / 单曲循环 / 随机
    enum PlayMode {
        Sequential = 0,
        LoopAll,
        LoopOne,
        Shuffle
    };
    Q_ENUM(PlayMode)

    explicit PlayerController(QObject *parent = nullptr);

    int playMode() const;
    QString playModeName() const;
    void setPlayMode(int mode);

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
    // 队列编辑（PlayerController 负责同步当前曲目索引）
    Q_INVOKABLE void movePlaylistTrack(int from, int to);
    Q_INVOKABLE void removePlaylistTrack(int index);
    // 播放模式快捷切换
    Q_INVOKABLE void cyclePlayMode();
    Q_INVOKABLE void toggleShuffle();
    Q_INVOKABLE void cycleRepeatMode();
    Q_INVOKABLE QString currentTrackPluginId() const;
    QString circularCover() const;
    // 非阻塞版本：缓存命中立即返回本地 PNG；未命中则发起异步请求并返回空，
    // 完成后通过 coverChanged 通知重新求值。
    Q_INVOKABLE QString circularCoverUrl(const QString &remoteUrl);
signals:
    void sourceChanged();
    void playingChanged();
    void positionChanged();
    void durationChanged();
    void volumeChanged();
    void currentIndexChanged();
    void audioOutputDevicesChanged();
    void audioOutputDeviceIndexChanged();
    void playModeChanged();
    void errorChanged(const QString &message);
    // 网络/播放状态异常提示（不中断播放、不切源，由 QML 弹 Toast）。
    void playbackIssue(const QString &message);
    void currentTrackIdChanged(const QString &trackId);
    void coverChanged();

private slots:
    void refreshAudioDevices();
    void onAudioDeviceChanged();
    void logProgressTick();
    void checkNetworkStall();
    void onNetworkReachabilityChanged(QNetworkInformation::Reachability reachability);
    void onCoverDownloadFinished();

private:
    // Lightweight on-disk playback log (playback.log next to the executable).
    // Used to diagnose "playback stops halfway" issues after the fact.
    void logEvent(const QString &message);
    void openPlaybackLog();
    void startPlayback();
    void resetNetworkMonitor();
    void refreshCircularCover();
    QUrl makeCircularCover(const QUrl &remoteUrl) const;

    QMediaPlayer *m_player = nullptr;
    QAudioOutput *m_audioOutput = nullptr;
    PlaylistModel m_playlist;
    int m_currentIndex = -1;
    QMediaDevices *m_mediaDevices = nullptr;
    QList<QAudioDevice> m_outputDevices;
    QStringList m_outputDeviceNames;
    int m_outputDeviceIndex = -1;
    int m_playMode = Sequential;
    PluginHost *m_pluginHost = nullptr;
    QString m_currentTrackId;
    QString m_currentTrackPluginId;

    QFile *m_logFile = nullptr;
    QTimer *m_logTimer = nullptr;

    // 异步网络（封面下载；GUI 线程发起，finished 也在 GUI 线程，模型访问安全）
    QNetworkAccessManager *m_network = nullptr;
    // 直连播放的网络状态检测（只提示，不切源/不缓存）
    QTimer *m_netMonitorTimer = nullptr;
    bool m_remoteSource = false;
    QElapsedTimer m_sourceStarted;
    qint64 m_lastNetPos = -1;
    int m_stallSeconds = 0;
    bool m_stallNotified = false;
    bool m_offlineNotified = false;
    // 圆形封面生成
    QString m_circularCover;
    QSet<QString> m_pendingCovers;
};
