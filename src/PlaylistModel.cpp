#include "PlaylistModel.h"

PlaylistModel::PlaylistModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int PlaylistModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_tracks.size();
}

QVariant PlaylistModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_tracks.size())
        return QVariant();

    const TrackItem &item = m_tracks.at(index.row());
    switch (role) {
    case TitleRole:    return item.title;
    case ArtistRole:   return item.artist;
    case AlbumRole:    return item.album;
    case UrlRole:      return item.url;
    case TrackIdRole:  return item.trackId;
    case CoverUrlRole: return item.coverUrl;
    case PluginIdRole: return item.pluginId;
    default:           return QVariant();
    }
}

QHash<int, QByteArray> PlaylistModel::roleNames() const
{
    return {
        { TitleRole,    "title" },
        { ArtistRole,   "artist" },
        { AlbumRole,    "album" },
        { UrlRole,      "url" },
        { TrackIdRole,  "trackId" },
        { CoverUrlRole, "coverUrl" },
        { PluginIdRole, "pluginId" }
    };
}

void PlaylistModel::addTrack(const QString &title, const QString &artist,
                             const QUrl &url, const QString &album,
                             const QString &trackId, const QString &coverUrl,
                             const QString &pluginId)
{
    const int row = m_tracks.size();
    beginInsertRows(QModelIndex(), row, row);
    TrackItem item;
    item.title = title;
    item.artist = artist;
    item.album = album;
    item.url = url;
    item.trackId = trackId;
    item.coverUrl = coverUrl;
    item.pluginId = pluginId;
    m_tracks.push_back(item);
    endInsertRows();
    emit countChanged();
}

void PlaylistModel::clear()
{
    beginResetModel();
    m_tracks.clear();
    endResetModel();
    emit countChanged();
}

bool PlaylistModel::moveTrack(int from, int to)
{
    if (from < 0 || from >= m_tracks.size() || to < 0 || to >= m_tracks.size() ||
        from == to)
        return false;

    // QAbstractItemModel::beginMoveRows 的 destinationChild 是"移动前"坐标系里的
    // 插入位置；向下移动时要 +1，QVector::move 用的是移动后的目标下标。
    const int destination = (from < to) ? to + 1 : to;
    beginMoveRows(QModelIndex(), from, from, QModelIndex(), destination);
    m_tracks.move(from, to);
    endMoveRows();
    return true;
}

bool PlaylistModel::removeTrack(int index)
{
    if (index < 0 || index >= m_tracks.size())
        return false;
    beginRemoveRows(QModelIndex(), index, index);
    m_tracks.remove(index);
    endRemoveRows();
    emit countChanged();
    return true;
}

QUrl PlaylistModel::urlAt(int index) const
{
    if (index < 0 || index >= m_tracks.size())
        return QUrl();
    return m_tracks.at(index).url;
}

QString PlaylistModel::titleAt(int index) const
{
    if (index < 0 || index >= m_tracks.size())
        return QString();
    return m_tracks.at(index).title;
}

QString PlaylistModel::artistAt(int index) const
{
    if (index < 0 || index >= m_tracks.size())
        return QString();
    return m_tracks.at(index).artist;
}

QString PlaylistModel::albumAt(int index) const
{
    if (index < 0 || index >= m_tracks.size())
        return QString();
    return m_tracks.at(index).album;
}

QString PlaylistModel::trackIdAt(int index) const
{
    if (index < 0 || index >= m_tracks.size())
        return QString();
    return m_tracks.at(index).trackId;
}

QString PlaylistModel::coverUrlAt(int index) const
{
    if (index < 0 || index >= m_tracks.size())
        return QString();
    return m_tracks.at(index).coverUrl;
}

QString PlaylistModel::pluginIdAt(int index) const
{
    if (index < 0 || index >= m_tracks.size())
        return QString();
    return m_tracks.at(index).pluginId;
}

int PlaylistModel::count() const
{
    return m_tracks.size();
}
