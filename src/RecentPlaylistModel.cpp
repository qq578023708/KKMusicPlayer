#include "RecentPlaylistModel.h"

#include <QDateTime>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>

namespace {
constexpr int kMaxRecentTracks = 50;
const char *kSettingsKey = "recent/tracks";
}

RecentPlaylistModel::RecentPlaylistModel(QObject *parent)
    : QAbstractListModel(parent)
{
    load();
}

int RecentPlaylistModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_items.size();
}

QVariant RecentPlaylistModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_items.size())
        return QVariant();

    const RecentItem &item = m_items.at(index.row());
    switch (role) {
    case TitleRole:    return item.title;
    case ArtistRole:   return item.artist;
    case AlbumRole:    return item.album;
    case TrackIdRole:  return item.trackId;
    case CoverUrlRole: return item.coverUrl;
    case PluginIdRole: return item.pluginId;
    case UrlRole:      return item.url;
    case KeyRole:      return item.key;
    default:           return QVariant();
    }
}

QHash<int, QByteArray> RecentPlaylistModel::roleNames() const
{
    return {
        { TitleRole,    "title" },
        { ArtistRole,   "artist" },
        { AlbumRole,    "album" },
        { TrackIdRole,  "trackId" },
        { CoverUrlRole, "coverUrl" },
        { PluginIdRole, "pluginId" },
        { UrlRole,      "url" },
        { KeyRole,      "key" }
    };
}

int RecentPlaylistModel::count() const
{
    return m_items.size();
}

QVariantMap RecentPlaylistModel::get(int row) const
{
    QVariantMap map;
    if (row < 0 || row >= m_items.size())
        return map;

    const RecentItem &item = m_items.at(row);
    map.insert(QStringLiteral("title"), item.title);
    map.insert(QStringLiteral("artist"), item.artist);
    map.insert(QStringLiteral("album"), item.album);
    map.insert(QStringLiteral("trackId"), item.trackId);
    map.insert(QStringLiteral("coverUrl"), item.coverUrl);
    map.insert(QStringLiteral("pluginId"), item.pluginId);
    map.insert(QStringLiteral("url"), item.url);
    map.insert(QStringLiteral("key"), item.key);
    return map;
}

QString RecentPlaylistModel::makeKey(const QString &trackId,
                                     const QString &pluginId,
                                     const QString &url)
{
    if (!trackId.isEmpty())
        return QStringLiteral("id:") + pluginId + QLatin1Char('|') + trackId;
    return QStringLiteral("url:") + url;
}

void RecentPlaylistModel::addTrack(const QString &title, const QString &artist,
                                   const QString &album, const QString &trackId,
                                   const QString &coverUrl, const QString &pluginId,
                                   const QString &url)
{
    const QString key = makeKey(trackId, pluginId, url);
    if (key == QStringLiteral("url:"))
        return;

    RecentItem item;
    item.title = title;
    item.artist = artist;
    item.album = album;
    item.trackId = trackId;
    item.coverUrl = coverUrl;
    item.pluginId = pluginId;
    item.url = url;
    item.key = key;

    for (int i = 0; i < m_items.size(); ++i) {
        if (m_items.at(i).key == key) {
            beginRemoveRows(QModelIndex(), i, i);
            m_items.removeAt(i);
            endRemoveRows();
            break;
        }
    }

    beginInsertRows(QModelIndex(), 0, 0);
    m_items.prepend(item);
    endInsertRows();

    if (m_items.size() > kMaxRecentTracks) {
        beginRemoveRows(QModelIndex(), kMaxRecentTracks, m_items.size() - 1);
        m_items.remove(kMaxRecentTracks, m_items.size() - kMaxRecentTracks);
        endRemoveRows();
    }

    emit countChanged();
    save();
}

void RecentPlaylistModel::clear()
{
    beginResetModel();
    m_items.clear();
    endResetModel();
    emit countChanged();
    save();
}

void RecentPlaylistModel::load()
{
    QSettings settings;
    const QByteArray raw = settings.value(QLatin1String(kSettingsKey)).toByteArray();
    if (raw.isEmpty())
        return;

    const QJsonDocument doc = QJsonDocument::fromJson(raw);
    if (!doc.isArray())
        return;

    const QJsonArray array = doc.array();
    for (int i = 0; i < array.size() && i < kMaxRecentTracks; ++i) {
        const QJsonObject obj = array.at(i).toObject();
        RecentItem item;
        item.title = obj.value(QLatin1String("title")).toString();
        item.artist = obj.value(QLatin1String("artist")).toString();
        item.album = obj.value(QLatin1String("album")).toString();
        item.trackId = obj.value(QLatin1String("trackId")).toString();
        item.coverUrl = obj.value(QLatin1String("coverUrl")).toString();
        item.pluginId = obj.value(QLatin1String("pluginId")).toString();
        item.url = obj.value(QLatin1String("url")).toString();
        item.key = makeKey(item.trackId, item.pluginId, item.url);
        if (!item.key.isEmpty() && item.key != QStringLiteral("url:"))
            m_items.append(item);
    }
}

void RecentPlaylistModel::save() const
{
    QJsonArray array;
    for (const RecentItem &item : m_items) {
        QJsonObject obj;
        obj.insert(QLatin1String("title"), item.title);
        obj.insert(QLatin1String("artist"), item.artist);
        obj.insert(QLatin1String("album"), item.album);
        obj.insert(QLatin1String("trackId"), item.trackId);
        obj.insert(QLatin1String("coverUrl"), item.coverUrl);
        obj.insert(QLatin1String("pluginId"), item.pluginId);
        obj.insert(QLatin1String("url"), item.url);
        array.append(obj);
    }

    QSettings settings;
    settings.setValue(QLatin1String(kSettingsKey),
                      QJsonDocument(array).toJson(QJsonDocument::Compact));
}
