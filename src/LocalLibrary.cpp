#include "LocalLibrary.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMediaMetaData>
#include <QStandardPaths>
#include <QVariantMap>

#include <algorithm>

namespace {
constexpr int kWatchdogMs = 2500;

QString storagePath()
{
    const QString base = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    return base + QStringLiteral("/library.json");
}

QString metaString(const QMediaPlayer *player, QMediaMetaData::Key key)
{
    const QVariant v = player->metaData().value(key);
    if (v.isValid() && !v.toString().trimmed().isEmpty())
        return v.toString().trimmed();
    return QString();
}

QStringList splitName(const QString &baseName)
{
    const int dash = baseName.indexOf(QStringLiteral(" - "));
    if (dash > 0)
        return QStringList{baseName.left(dash).trimmed(), baseName.mid(dash + 3).trimmed()};
    return QStringList{QString(), baseName.trimmed()};
}
}

LocalLibrary::LocalLibrary(QObject *parent)
    : QAbstractListModel(parent)
{
    m_reader = new QMediaPlayer(this);
    m_watchdog = new QTimer(this);
    m_watchdog->setSingleShot(true);

    connect(m_reader, &QMediaPlayer::metaDataChanged, this, &LocalLibrary::onMetaDataChanged);
    connect(m_reader, &QMediaPlayer::durationChanged, this, &LocalLibrary::onDurationChanged);
    connect(m_reader, &QMediaPlayer::errorOccurred, this, &LocalLibrary::onMediaError);
    connect(m_watchdog, &QTimer::timeout, this, &LocalLibrary::onWatchdog);

    load();
    applyFilter();
}

int LocalLibrary::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_visible.size();
}

QVariant LocalLibrary::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_visible.size())
        return QVariant();

    const LocalTrack &t = m_all.at(m_visible.at(index.row()));
    switch (role) {
    case PathRole: return t.path;
    case TitleRole: return t.title;
    case ArtistRole: return t.artist;
    case AlbumRole: return t.album;
    case DurationRole: return t.durationMs;
    case FormatRole: return t.format;
    case SizeRole: return t.fileSize;
    case UrlRole: return QUrl::fromLocalFile(t.path);
    case AddedRole: return t.added;
    default: return QVariant();
    }
}

QHash<int, QByteArray> LocalLibrary::roleNames() const
{
    return {
        {PathRole, "path"},
        {TitleRole, "title"},
        {ArtistRole, "artist"},
        {AlbumRole, "album"},
        {DurationRole, "duration"},
        {FormatRole, "format"},
        {SizeRole, "fileSize"},
        {UrlRole, "url"},
        {AddedRole, "added"}
    };
}

int LocalLibrary::itemCount() const
{
    return m_all.size();
}

QString LocalLibrary::searchText() const
{
    return m_searchText;
}

bool LocalLibrary::scanning() const
{
    return m_scanning;
}

void LocalLibrary::setSearchText(const QString &text)
{
    if (m_searchText == text)
        return;
    m_searchText = text;
    emit searchTextChanged();
    applyFilter();
}

void LocalLibrary::setScanning(bool value)
{
    if (m_scanning == value)
        return;
    m_scanning = value;
    emit scanningChanged();
}

void LocalLibrary::applyFilter()
{
    beginResetModel();
    m_visible.clear();
    const QString needle = m_searchText.trimmed().toCaseFolded();
    for (int i = 0; i < m_all.size(); ++i) {
        const LocalTrack &t = m_all.at(i);
        if (needle.isEmpty()
            || t.title.toCaseFolded().contains(needle)
            || t.artist.toCaseFolded().contains(needle)
            || t.album.toCaseFolded().contains(needle)
            || t.path.toCaseFolded().contains(needle)) {
            m_visible.append(i);
        }
    }
    endResetModel();
    emit countChanged();
}

QStringList LocalLibrary::audioFilesInFolder(const QString &folder)
{
    static const QStringList suffixes{
        QStringLiteral("mp3"), QStringLiteral("m4a"), QStringLiteral("aac"),
        QStringLiteral("flac"), QStringLiteral("wav"), QStringLiteral("ogg"),
        QStringLiteral("wma"), QStringLiteral("opus"), QStringLiteral("aiff"),
        QStringLiteral("mp4"), QStringLiteral("mpeg"), QStringLiteral("mp2")
    };

    QStringList result;
    QDirIterator it(folder, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString path = it.next();
        const QString suffix = QFileInfo(path).suffix().toLower();
        if (suffixes.contains(suffix))
            result.append(QDir::cleanPath(path));
    }
    result.sort(Qt::CaseInsensitive);
    return result;
}

void LocalLibrary::enqueuePath(const QString &path)
{
    const QString cleaned = QDir::cleanPath(path);
    if (containsPath(cleaned))
        return;
    m_queue.append(cleaned);
}

void LocalLibrary::importFiles(const QList<QUrl> &urls)
{
    int queued = 0;
    for (const QUrl &url : urls) {
        if (!url.isLocalFile())
            continue;
        const QString path = QDir::cleanPath(url.toLocalFile());
        const QFileInfo fi(path);
        if (!fi.isFile())
            continue;
        const int before = m_queue.size();
        enqueuePath(path);
        if (m_queue.size() > before)
            ++queued;
    }
    if (queued == 0) {
        emit notification(QStringLiteral("没有新增可导入的音频文件"));
        return;
    }

    const bool wasScanning = m_scanning;
    setScanning(true);
    if (!wasScanning)
        processNext();
}

void LocalLibrary::addDownloadedTrack(const QString &path, const QString &title,
                                      const QString &artist, const QString &album)
{
    const QString cleaned = QDir::cleanPath(path);
    if (cleaned.isEmpty() || !QFileInfo::exists(cleaned) || containsPath(cleaned))
        return;

    LocalTrack track;
    track.path = cleaned;
    const QFileInfo fi(cleaned);
    track.title = title.trimmed().isEmpty() ? fi.completeBaseName() : title.trimmed();
    track.artist = artist.trimmed();
    track.album = album.trimmed();
    if (track.album.isEmpty())
        track.album = fi.dir().dirName();
    track.durationMs = 0;
    track.fileSize = fi.size();
    track.format = fi.suffix().toUpper();
    track.added = QDateTime::currentDateTime();

    m_all.append(track);
    applyFilter();
    save();
}

void LocalLibrary::importFolder(const QUrl &folderUrl)
{
    if (!folderUrl.isLocalFile())
        return;
    const QString folder = folderUrl.toLocalFile();
    int queued = 0;
    for (const QString &path : audioFilesInFolder(folder)) {
        const int before = m_queue.size();
        enqueuePath(path);
        if (m_queue.size() > before)
            ++queued;
    }
    if (queued == 0) {
        emit notification(QStringLiteral("该文件夹没有新增可导入的音频文件"));
        return;
    }

    const bool wasScanning = m_scanning;
    setScanning(true);
    if (!wasScanning)
        processNext();
}

void LocalLibrary::processNext()
{
    if (m_queue.isEmpty()) {
        m_currentPath.clear();
        m_watchdog->stop();
        m_reader->stop();
        // 不要清空 source：FFmpeg 后端在 stop 后反复 setSource(空 URL) 会崩溃。
        save();
        setScanning(false);
        emit importFinished(m_all.size(), 0);
        emit notification(QStringLiteral("曲库导入完成"));
        return;
    }

    const QString path = m_queue.takeFirst();
    m_currentPath = path;
    m_currentDuration = 0;
    m_currentMetaReady = false;
    m_reader->setSource(QUrl::fromLocalFile(path));
    m_watchdog->start(kWatchdogMs);
}

void LocalLibrary::onMetaDataChanged()
{
    if (m_currentPath.isEmpty())
        return;
    m_currentMetaReady = true;
    if (m_currentDuration > 0)
        finishCurrent();
}

void LocalLibrary::onDurationChanged(qint64 duration)
{
    if (m_currentPath.isEmpty())
        return;
    m_currentDuration = duration;
    if (m_currentMetaReady || duration > 0)
        finishCurrent();
}

void LocalLibrary::onMediaError()
{
    if (m_currentPath.isEmpty())
        return;
    finishCurrent();
}

void LocalLibrary::onWatchdog()
{
    if (!m_currentPath.isEmpty())
        finishCurrent();
}

void LocalLibrary::finishCurrent()
{
    if (m_currentPath.isEmpty())
        return;

    const QString path = m_currentPath;
    m_currentPath.clear();
    m_watchdog->stop();

    LocalTrack track;
    track.path = path;
    track.durationMs = m_currentDuration;
    track.added = QDateTime::currentDateTime();

    const QFileInfo fi(path);
    track.fileSize = fi.size();
    track.format = fi.suffix().toUpper();

    const QString title = metaString(m_reader, QMediaMetaData::Title);
    const QString artist = metaString(m_reader, QMediaMetaData::Author);
    const QString album = metaString(m_reader, QMediaMetaData::AlbumTitle);

    const QStringList parsed = splitName(fi.completeBaseName());
    track.title = title.isEmpty() ? parsed.value(1) : title;
    track.artist = artist.isEmpty() ? parsed.value(0) : artist;
    track.album = album.isEmpty() ? fi.dir().dirName() : album;

    if (track.title.isEmpty())
        track.title = fi.fileName();

    if (!containsPath(path)) {
        m_all.append(track);
        beginInsertRows(QModelIndex(), m_visible.size(), m_visible.size());
        m_visible.append(m_all.size() - 1);
        endInsertRows();
        emit countChanged();
    }

    m_reader->stop();
    processNext();
}

bool LocalLibrary::containsPath(const QString &path) const
{
    const QString cleaned = QDir::cleanPath(path);
    for (const LocalTrack &t : m_all) {
        if (QString::compare(t.path, cleaned, Qt::CaseInsensitive) == 0)
            return true;
    }
    return false;
}

void LocalLibrary::removeAt(int row)
{
    if (row < 0 || row >= m_visible.size())
        return;
    const int sourceIndex = m_visible.at(row);
    m_all.removeAt(sourceIndex);
    save();
    applyFilter();
}

void LocalLibrary::removePath(const QString &path)
{
    const QString cleaned = QDir::cleanPath(path);
    for (int i = 0; i < m_all.size(); ++i) {
        if (QString::compare(m_all.at(i).path, cleaned, Qt::CaseInsensitive) == 0) {
            m_all.removeAt(i);
            save();
            applyFilter();
            return;
        }
    }
}

void LocalLibrary::clearAll()
{
    m_queue.clear();
    m_currentPath.clear();
    m_watchdog->stop();
    m_reader->stop();
    m_all.clear();
    save();
    applyFilter();
}

QVariantMap LocalLibrary::trackAt(int row) const
{
    QVariantMap map;
    if (row < 0 || row >= m_visible.size())
        return map;
    const LocalTrack &t = m_all.at(m_visible.at(row));
    map.insert(QStringLiteral("path"), t.path);
    map.insert(QStringLiteral("title"), t.title);
    map.insert(QStringLiteral("artist"), t.artist);
    map.insert(QStringLiteral("album"), t.album);
    map.insert(QStringLiteral("duration"), t.durationMs);
    map.insert(QStringLiteral("url"), QUrl::fromLocalFile(t.path));
    return map;
}

void LocalLibrary::save()
{
    QJsonArray array;
    for (const LocalTrack &t : m_all) {
        QJsonObject obj;
        obj.insert(QStringLiteral("path"), t.path);
        obj.insert(QStringLiteral("title"), t.title);
        obj.insert(QStringLiteral("artist"), t.artist);
        obj.insert(QStringLiteral("album"), t.album);
        obj.insert(QStringLiteral("duration"), t.durationMs);
        obj.insert(QStringLiteral("fileSize"), t.fileSize);
        obj.insert(QStringLiteral("format"), t.format);
        obj.insert(QStringLiteral("added"), t.added.toString(Qt::ISODate));
        array.append(obj);
    }

    const QString path = storagePath();
    const QFileInfo fi(path);
    QDir().mkpath(fi.absolutePath());

    QFile file(path);
    if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        file.write(QJsonDocument(array).toJson(QJsonDocument::Indented));
        file.close();
    }
}

void LocalLibrary::load()
{
    QFile file(storagePath());
    if (!file.open(QIODevice::ReadOnly))
        return;

    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    file.close();
    if (!doc.isArray())
        return;

    for (const QJsonValue &value : doc.array()) {
        const QJsonObject obj = value.toObject();
        const QString path = obj.value(QStringLiteral("path")).toString();
        if (path.isEmpty() || !QFileInfo::exists(path))
            continue;

        LocalTrack t;
        t.path = QDir::cleanPath(path);
        t.title = obj.value(QStringLiteral("title")).toString();
        t.artist = obj.value(QStringLiteral("artist")).toString();
        t.album = obj.value(QStringLiteral("album")).toString();
        t.durationMs = static_cast<qint64>(obj.value(QStringLiteral("duration")).toDouble());
        t.fileSize = static_cast<qint64>(obj.value(QStringLiteral("fileSize")).toDouble());
        t.format = obj.value(QStringLiteral("format")).toString();
        t.added = QDateTime::fromString(obj.value(QStringLiteral("added")).toString(), Qt::ISODate);
        if (t.title.isEmpty())
            t.title = QFileInfo(t.path).completeBaseName();
        m_all.append(t);
    }
}
