#pragma once

#include <QAbstractListModel>
#include <QJsonArray>
#include <QString>
#include <QVariantMap>
#include <QVector>

// 最近播放：按播放时间倒序保存，最多 50 条，写入 QSettings 持久化。
class RecentPlaylistModel : public QAbstractListModel
{
    Q_OBJECT

    Q_PROPERTY(int count READ count NOTIFY countChanged)

public:
    enum Role {
        TitleRole = Qt::UserRole + 1,
        ArtistRole,
        AlbumRole,
        TrackIdRole,
        CoverUrlRole,
        PluginIdRole,
        UrlRole,
        KeyRole
    };
    Q_ENUM(Role)

    explicit RecentPlaylistModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const;

    Q_INVOKABLE QVariantMap get(int row) const;

public slots:
    void addTrack(const QString &title, const QString &artist,
                  const QString &album, const QString &trackId,
                  const QString &coverUrl, const QString &pluginId,
                  const QString &url);
    void clear();

signals:
    void countChanged();

private:
    struct RecentItem {
        QString title;
        QString artist;
        QString album;
        QString trackId;
        QString coverUrl;
        QString pluginId;
        QString url;
        QString key;
    };

    void load();
    void save() const;
    static QString makeKey(const QString &trackId, const QString &pluginId,
                           const QString &url);

    QVector<RecentItem> m_items;
};
