#pragma once

#include <QAbstractListModel>
#include <QDateTime>
#include <QMutex>
#include <QString>
#include <QVector>

class PluginHost;
class QFile;
class QNetworkAccessManager;
class QNetworkReply;

struct DownloadItem {
    QString id;
    QString title;
    QString artist;
    QString album;
    QString trackId;
    QString pluginId;
    QString coverUrl;
    QString sourceUrl;
    QString path;
    QString status;   // queued | downloading | finished | failed
    int progress = 0;
    qint64 bytesReceived = 0;
    qint64 bytesTotal = 0;
    QString error;
    QDateTime created;
};

class DownloadManager : public QAbstractListModel
{
    Q_OBJECT

    Q_PROPERTY(int count READ itemCount NOTIFY countChanged)
    Q_PROPERTY(int activeCount READ activeCount NOTIFY activeCountChanged)
    Q_PROPERTY(int finishedCount READ finishedCount NOTIFY countChanged)
    Q_PROPERTY(int failedCount READ failedCount NOTIFY countChanged)
    Q_PROPERTY(QString downloadDir READ downloadDir CONSTANT)

public:
    enum Role {
        IdRole = Qt::UserRole + 1,
        TitleRole,
        ArtistRole,
        AlbumRole,
        TrackIdRole,
        PluginIdRole,
        CoverUrlRole,
        SourceUrlRole,
        PathRole,
        StatusRole,
        ProgressRole,
        BytesReceivedRole,
        BytesTotalRole,
        ErrorRole,
        CreatedRole
    };
    Q_ENUM(Role)

    explicit DownloadManager(QObject *parent = nullptr);
    ~DownloadManager() override;

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int itemCount() const;
    int activeCount() const;
    int finishedCount() const;
    int failedCount() const;
    QString downloadDir() const;

    void setPluginHost(PluginHost *host);

    Q_INVOKABLE void add(const QString &title, const QString &artist,
                         const QString &album, const QString &trackId,
                         const QString &pluginId, const QString &coverUrl,
                         const QString &url);
    Q_INVOKABLE void retry(int row);
    Q_INVOKABLE void retryFailed();
    Q_INVOKABLE void cancel(int row);
    Q_INVOKABLE void remove(int row, bool deleteFile = true);
    Q_INVOKABLE void clearFinished();
    Q_INVOKABLE void openFolder(int row);
    Q_INVOKABLE void openDownloadDir();
    Q_INVOKABLE QVariantMap itemAt(int row) const;

signals:
    void countChanged();
    void activeCountChanged();
    void downloadFinished(const QString &path, const QString &title,
                          const QString &artist, const QString &album);
    void notification(const QString &message);

private slots:
    void onDownloadProgress(qint64 received, qint64 total);
    void onReadyRead();
    void onDownloadDone();

private:
    void load();
    void save() const;
    int indexOfId(const QString &id) const;
    void touch(int row);
    void beginTask(const QString &id, const QString &resolvedUrl);
    void finishTask(const QString &id, bool ok, const QString &message,
                    const QString &path);
    QString makePath(const QString &title, const QString &artist) const;

    QVector<DownloadItem> m_items;
    PluginHost *m_pluginHost = nullptr;
    QNetworkAccessManager *m_manager = nullptr;
    QHash<QNetworkReply *, QString> m_replyIds;
    QHash<QNetworkReply *, QFile *> m_replyFiles;
    QVector<QString> m_cancelled;
    QMutex m_resolveMutex;
    QString m_dir;
};
