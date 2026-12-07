#pragma once

#include <QAbstractListModel>
#include <QString>
#include <QUrl>
#include <QVector>

struct TrackItem {
    QString title;
    QString artist;
    QString album;
    QUrl url;
    QString trackId;   // non-empty for online tracks resolved via plugins
    QString coverUrl;
    QString pluginId;  // which plugin can resolve/lyrics this track
};

class PlaylistModel : public QAbstractListModel
{
    Q_OBJECT

    Q_PROPERTY(int count READ count NOTIFY countChanged)

signals:
    void countChanged();

public:
    enum Role {
        TitleRole = Qt::UserRole + 1,
        ArtistRole,
        AlbumRole,
        UrlRole,
        TrackIdRole,
        CoverUrlRole,
        PluginIdRole
    };
    Q_ENUM(Role)

    explicit PlaylistModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    Q_INVOKABLE void addTrack(const QString &title, const QString &artist,
                              const QUrl &url, const QString &album = QString(),
                              const QString &trackId = QString(),
                              const QString &coverUrl = QString(),
                              const QString &pluginId = QString());
    Q_INVOKABLE void clear();
    // 队列编辑：返回 false 表示索引无效。移动后各行的 trackId/pluginId 不变。
    Q_INVOKABLE bool moveTrack(int from, int to);
    Q_INVOKABLE bool removeTrack(int index);

    Q_INVOKABLE QUrl urlAt(int index) const;
    Q_INVOKABLE QString titleAt(int index) const;
    Q_INVOKABLE QString artistAt(int index) const;
    Q_INVOKABLE QString albumAt(int index) const;
    Q_INVOKABLE QString trackIdAt(int index) const;
    Q_INVOKABLE QString coverUrlAt(int index) const;
    Q_INVOKABLE QString pluginIdAt(int index) const;
    Q_INVOKABLE int count() const;

private:
    QVector<TrackItem> m_tracks;
};
