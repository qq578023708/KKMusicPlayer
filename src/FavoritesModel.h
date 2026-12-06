#pragma once

#include <QAbstractListModel>
#include <QJsonArray>
#include <QString>
#include <QVariantMap>
#include <QVector>

// 我的收藏：按添加时间倒序保存，写入 QSettings 持久化。
// revision 每次变更自增，供 QML 的收藏状态绑定刷新。
class FavoritesModel : public QAbstractListModel
{
    Q_OBJECT

    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(int revision READ revision NOTIFY revisionChanged)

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

    explicit FavoritesModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const;
    int revision() const;

    Q_INVOKABLE QVariantMap get(int row) const;
    Q_INVOKABLE bool contains(const QString &trackId, const QString &pluginId,
                              const QString &url) const;

public slots:
    void toggle(const QString &title, const QString &artist,
                const QString &album, const QString &trackId,
                const QString &coverUrl, const QString &pluginId,
                const QString &url);
    void remove(const QString &trackId, const QString &pluginId,
                const QString &url);
    void clear();

signals:
    void countChanged();
    void revisionChanged();

private:
    struct FavoriteItem {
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
    void changed();
    static QString makeKey(const QString &trackId, const QString &pluginId,
                           const QString &url);

    QVector<FavoriteItem> m_items;
    int m_revision = 0;
};
