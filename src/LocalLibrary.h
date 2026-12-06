#pragma once

#include <QAbstractListModel>
#include <QDateTime>
#include <QMediaPlayer>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QUrl>
#include <QVector>

struct LocalTrack {
    QString path;
    QString title;
    QString artist;
    QString album;
    qint64 durationMs = 0;
    qint64 fileSize = 0;
    QString format;
    QDateTime added;
};

class LocalLibrary : public QAbstractListModel
{
    Q_OBJECT

    Q_PROPERTY(int count READ itemCount NOTIFY countChanged)
    Q_PROPERTY(QString searchText READ searchText WRITE setSearchText NOTIFY searchTextChanged)
    Q_PROPERTY(bool scanning READ scanning NOTIFY scanningChanged)

public:
    enum Role {
        PathRole = Qt::UserRole + 1,
        TitleRole,
        ArtistRole,
        AlbumRole,
        DurationRole,
        FormatRole,
        SizeRole,
        UrlRole,
        AddedRole
    };
    Q_ENUM(Role)

    explicit LocalLibrary(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int itemCount() const;
    QString searchText() const;
    bool scanning() const;

    void setSearchText(const QString &text);

    Q_INVOKABLE void importFiles(const QList<QUrl> &urls);
    // 下载完成时直接登记已知元数据，避免再启动 QMediaPlayer/FFmpeg 解析文件。
    Q_INVOKABLE void addDownloadedTrack(const QString &path, const QString &title,
                                        const QString &artist, const QString &album);
    Q_INVOKABLE void importFolder(const QUrl &folderUrl);
    Q_INVOKABLE void removeAt(int row);
    Q_INVOKABLE void removePath(const QString &path);
    Q_INVOKABLE void clearAll();
    Q_INVOKABLE QVariantMap trackAt(int row) const;
    Q_INVOKABLE bool containsPath(const QString &path) const;

signals:
    void countChanged();
    void searchTextChanged();
    void scanningChanged();
    void importFinished(int added, int skipped);
    void notification(const QString &message);

private slots:
    void onMetaDataChanged();
    void onDurationChanged(qint64 duration);
    void onMediaError();
    void onWatchdog();

private:
    void enqueuePath(const QString &path);
    void processNext();
    void finishCurrent();
    void applyFilter();
    void save();
    void load();
    void setScanning(bool value);
    static QStringList audioFilesInFolder(const QString &folder);

    QVector<LocalTrack> m_all;
    QVector<int> m_visible;
    QStringList m_queue;
    QString m_currentPath;
    qint64 m_currentDuration = 0;
    bool m_currentMetaReady = false;
    bool m_scanning = false;
    QString m_searchText;
    QMediaPlayer *m_reader = nullptr;
    QTimer *m_watchdog = nullptr;
};
