#include "DownloadManager.h"

#include "PluginHost.h"

#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMutexLocker>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSettings>
#include <QStandardPaths>
#include <QUrl>
#include <QUuid>
#include <QtConcurrent/QtConcurrentRun>

namespace {
const char *kSettingsKey = "downloads/items";
}

DownloadManager::DownloadManager(QObject *parent)
    : QAbstractListModel(parent)
{
    m_dir = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    if (m_dir.isEmpty())
        m_dir = QStandardPaths::writableLocation(QStandardPaths::MusicLocation);
    if (m_dir.isEmpty())
        m_dir = QDir::homePath();
    m_dir = QDir(m_dir).filePath(QStringLiteral("KKMusicPlayer"));
    QDir().mkpath(m_dir);

    m_manager = new QNetworkAccessManager(this);
    load();
}

DownloadManager::~DownloadManager()
{
    for (QNetworkReply *reply : m_replyIds.keys()) {
        reply->disconnect(this);
        reply->abort();
        reply->deleteLater();
    }
    for (QFile *file : m_replyFiles.values())
        delete file;
}

void DownloadManager::setPluginHost(PluginHost *host)
{
    m_pluginHost = host;
}

int DownloadManager::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_items.size();
}

QVariant DownloadManager::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_items.size())
        return QVariant();
    const DownloadItem &item = m_items.at(index.row());
    switch (role) {
    case IdRole: return item.id;
    case TitleRole: return item.title;
    case ArtistRole: return item.artist;
    case AlbumRole: return item.album;
    case TrackIdRole: return item.trackId;
    case PluginIdRole: return item.pluginId;
    case CoverUrlRole: return item.coverUrl;
    case SourceUrlRole: return item.sourceUrl;
    case PathRole: return item.path;
    case StatusRole: return item.status;
    case ProgressRole: return item.progress;
    case BytesReceivedRole: return item.bytesReceived;
    case BytesTotalRole: return item.bytesTotal;
    case ErrorRole: return item.error;
    case CreatedRole: return item.created.toString(QStringLiteral("yyyy-MM-dd HH:mm"));
    default: return QVariant();
    }
}

QHash<int, QByteArray> DownloadManager::roleNames() const
{
    return {
        { IdRole, "id" },
        { TitleRole, "title" },
        { ArtistRole, "artist" },
        { AlbumRole, "album" },
        { TrackIdRole, "trackId" },
        { PluginIdRole, "pluginId" },
        { CoverUrlRole, "coverUrl" },
        { SourceUrlRole, "sourceUrl" },
        { PathRole, "path" },
        { StatusRole, "status" },
        { ProgressRole, "progress" },
        { BytesReceivedRole, "bytesReceived" },
        { BytesTotalRole, "bytesTotal" },
        { ErrorRole, "error" },
        { CreatedRole, "created" }
    };
}

int DownloadManager::itemCount() const
{
    return m_items.size();
}

int DownloadManager::activeCount() const
{
    int n = 0;
    for (const DownloadItem &item : m_items) {
        if (item.status == QLatin1String("downloading") ||
            item.status == QLatin1String("queued"))
            ++n;
    }
    return n;
}

int DownloadManager::finishedCount() const
{
    int n = 0;
    for (const DownloadItem &item : m_items) {
        if (item.status == QLatin1String("finished"))
            ++n;
    }
    return n;
}

int DownloadManager::failedCount() const
{
    int n = 0;
    for (const DownloadItem &item : m_items) {
        if (item.status == QLatin1String("failed"))
            ++n;
    }
    return n;
}

QString DownloadManager::downloadDir() const
{
    return m_dir;
}

QVariantMap DownloadManager::itemAt(int row) const
{
    QVariantMap map;
    if (row < 0 || row >= m_items.size())
        return map;
    const DownloadItem &item = m_items.at(row);
    map.insert(QStringLiteral("id"), item.id);
    map.insert(QStringLiteral("title"), item.title);
    map.insert(QStringLiteral("artist"), item.artist);
    map.insert(QStringLiteral("album"), item.album);
    map.insert(QStringLiteral("trackId"), item.trackId);
    map.insert(QStringLiteral("pluginId"), item.pluginId);
    map.insert(QStringLiteral("coverUrl"), item.coverUrl);
    map.insert(QStringLiteral("url"), item.sourceUrl);
    map.insert(QStringLiteral("path"), item.path);
    map.insert(QStringLiteral("status"), item.status);
    map.insert(QStringLiteral("progress"), item.progress);
    map.insert(QStringLiteral("error"), item.error);
    return map;
}

int DownloadManager::indexOfId(const QString &id) const
{
    for (int i = 0; i < m_items.size(); ++i) {
        if (m_items.at(i).id == id)
            return i;
    }
    return -1;
}

void DownloadManager::touch(int row)
{
    if (row >= 0 && row < m_items.size())
        emit dataChanged(index(row), index(row));
}

void DownloadManager::load()
{
    QSettings settings(QStringLiteral("WorkBuddy"), QStringLiteral("ModernMusicPlayer"));
    const QJsonDocument doc = QJsonDocument::fromJson(
        settings.value(QLatin1String(kSettingsKey)).toByteArray());
    if (!doc.isArray())
        return;

    const QJsonArray array = doc.array();
    for (const QJsonValue &value : array) {
        const QJsonObject obj = value.toObject();
        DownloadItem item;
        item.id = obj.value(QStringLiteral("id")).toString();
        if (item.id.isEmpty())
            continue;
        item.title = obj.value(QStringLiteral("title")).toString();
        item.artist = obj.value(QStringLiteral("artist")).toString();
        item.album = obj.value(QStringLiteral("album")).toString();
        item.trackId = obj.value(QStringLiteral("trackId")).toString();
        item.pluginId = obj.value(QStringLiteral("pluginId")).toString();
        item.coverUrl = obj.value(QStringLiteral("coverUrl")).toString();
        item.sourceUrl = obj.value(QStringLiteral("sourceUrl")).toString();
        item.path = obj.value(QStringLiteral("path")).toString();
        item.status = obj.value(QStringLiteral("status")).toString();
        item.progress = obj.value(QStringLiteral("progress")).toInt();
        item.bytesReceived = static_cast<qint64>(
            obj.value(QStringLiteral("bytesReceived")).toDouble());
        item.bytesTotal = static_cast<qint64>(
            obj.value(QStringLiteral("bytesTotal")).toDouble());
        item.error = obj.value(QStringLiteral("error")).toString();
        item.created = QDateTime::fromString(
            obj.value(QStringLiteral("created")).toString(), Qt::ISODate);
        // 上次退出时未完成的任务无法继续，标记为中断，可手动重试。
        if (item.status == QLatin1String("downloading") ||
            item.status == QLatin1String("queued")) {
            item.status = QLatin1String("failed");
            item.error = QStringLiteral("程序退出导致下载中断，可点击重试");
            item.progress = 0;
        }
        m_items.append(item);
    }
}

void DownloadManager::save() const
{
    QJsonArray array;
    for (const DownloadItem &item : m_items) {
        QJsonObject obj;
        obj.insert(QStringLiteral("id"), item.id);
        obj.insert(QStringLiteral("title"), item.title);
        obj.insert(QStringLiteral("artist"), item.artist);
        obj.insert(QStringLiteral("album"), item.album);
        obj.insert(QStringLiteral("trackId"), item.trackId);
        obj.insert(QStringLiteral("pluginId"), item.pluginId);
        obj.insert(QStringLiteral("coverUrl"), item.coverUrl);
        obj.insert(QStringLiteral("sourceUrl"), item.sourceUrl);
        obj.insert(QStringLiteral("path"), item.path);
        obj.insert(QStringLiteral("status"), item.status);
        obj.insert(QStringLiteral("progress"), item.progress);
        obj.insert(QStringLiteral("bytesReceived"),
                   static_cast<double>(item.bytesReceived));
        obj.insert(QStringLiteral("bytesTotal"), static_cast<double>(item.bytesTotal));
        obj.insert(QStringLiteral("error"), item.error);
        obj.insert(QStringLiteral("created"), item.created.toString(Qt::ISODate));
        array.append(obj);
    }
    QSettings settings(QStringLiteral("WorkBuddy"), QStringLiteral("ModernMusicPlayer"));
    settings.setValue(QLatin1String(kSettingsKey),
                      QJsonDocument(array).toJson(QJsonDocument::Compact));
}

QString DownloadManager::makePath(const QString &title, const QString &artist) const
{
    QString base = artist.trimmed();
    if (!base.isEmpty())
        base += QStringLiteral(" - ");
    base += title.trimmed();
    for (QChar c : base) {
        if (c.isLetterOrNumber() || c == QLatin1Char('_') || c == QLatin1Char('-'))
            continue;
        c = QLatin1Char('_');
    }
    if (base.trimmed().isEmpty())
        base = QStringLiteral("track");
    base = base.left(120);

    QString path = QDir(m_dir).filePath(base + QStringLiteral(".mp3"));
    for (int n = 2; QFileInfo::exists(path); ++n)
        path = QDir(m_dir).filePath(base + QStringLiteral("_%1.mp3").arg(n));
    return path;
}

void DownloadManager::add(const QString &title, const QString &artist,
                          const QString &album, const QString &trackId,
                          const QString &pluginId, const QString &coverUrl,
                          const QString &url)
{
    DownloadItem item;
    item.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    item.title = title;
    item.artist = artist;
    item.album = album;
    item.trackId = trackId;
    item.pluginId = pluginId;
    item.coverUrl = coverUrl;
    item.sourceUrl = url;
    item.status = QLatin1String("queued");
    item.created = QDateTime::currentDateTime();

    beginInsertRows(QModelIndex(), m_items.size(), m_items.size());
    m_items.append(item);
    endInsertRows();
    emit countChanged();
    emit activeCountChanged();
    save();

    const QString id = item.id;
    if (url.startsWith(QStringLiteral("file://"), Qt::CaseInsensitive)) {
        const QString local = QUrl(url).toLocalFile();
        const QString path = makePath(title, artist);
        if (QFile::copy(local, path))
            finishTask(id, true, QString(), path);
        else
            finishTask(id, false, QStringLiteral("复制本地文件失败"), QString());
        return;
    }
    if (url.startsWith(QStringLiteral("http://"), Qt::CaseInsensitive) ||
        url.startsWith(QStringLiteral("https://"), Qt::CaseInsensitive)) {
        beginTask(id, url);
        return;
    }

    // 插件取链是同步阻塞调用，放到线程池执行，避免点击下载时卡住界面。
    auto *watcher = new QFutureWatcher<QString>(this);
    connect(watcher, &QFutureWatcher<QString>::finished, this,
            [this, watcher, id]() {
        const QString resolved = watcher->result();
        watcher->deleteLater();
        const int row = indexOfId(id);
        if (row < 0 || m_items.at(row).status != QLatin1String("queued"))
            return;
        if (resolved.isEmpty()) {
            finishTask(id, false,
                       QStringLiteral("无法获取下载地址，请确认音源插件可用"),
                       QString());
            return;
        }
        beginTask(id, resolved);
    });
    watcher->setFuture(QtConcurrent::run([this, pluginId, trackId]() -> QString {
        QMutexLocker locker(&m_resolveMutex);
        return m_pluginHost ? m_pluginHost->resolveUrl(pluginId, trackId, 320)
                            : QString();
    }));
}

void DownloadManager::beginTask(const QString &id, const QString &resolvedUrl)
{
    if (!resolvedUrl.startsWith(QStringLiteral("http://"), Qt::CaseInsensitive) &&
        !resolvedUrl.startsWith(QStringLiteral("https://"), Qt::CaseInsensitive)) {
        finishTask(id, false, QStringLiteral("不支持的下载地址"), QString());
        return;
    }

    const int row = indexOfId(id);
    if (row < 0)
        return;
    DownloadItem item = m_items.at(row);
    item.status = QLatin1String("downloading");
    item.sourceUrl = resolvedUrl;
    item.path = makePath(item.title, item.artist);
    item.error.clear();
    m_items[row] = item;
    touch(row);
    emit activeCountChanged();

    auto *file = new QFile(item.path);
    if (!file->open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        delete file;
        finishTask(id, false, QStringLiteral("无法创建下载文件"), QString());
        return;
    }

    QNetworkRequest request{resolvedUrl};
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::NoLessSafeRedirectPolicy);
    QNetworkReply *reply = m_manager->get(request);
    m_replyIds.insert(reply, id);
    m_replyFiles.insert(reply, file);
    connect(reply, &QNetworkReply::downloadProgress,
            this, &DownloadManager::onDownloadProgress);
    connect(reply, &QNetworkReply::readyRead,
            this, &DownloadManager::onReadyRead);
    connect(reply, &QNetworkReply::finished,
            this, &DownloadManager::onDownloadDone);
    save();
}

void DownloadManager::onDownloadProgress(qint64 received, qint64 total)
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    const int row = indexOfId(m_replyIds.value(reply));
    if (row < 0)
        return;
    DownloadItem item = m_items.at(row);
    item.bytesReceived = received;
    item.bytesTotal = total;
    item.progress = total > 0 ? static_cast<int>(received * 100 / total) : 0;
    m_items[row] = item;
    touch(row);
}

void DownloadManager::onReadyRead()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    QFile *file = m_replyFiles.value(reply, nullptr);
    if (file)
        file->write(reply->readAll());
}

void DownloadManager::onDownloadDone()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply)
        return;

    const QString id = m_replyIds.take(reply);
    QFile *file = m_replyFiles.take(reply);
    const QString path = file ? file->fileName() : QString();
    const bool cancelled = m_cancelled.removeAll(id) > 0;

    if (reply->error() != QNetworkReply::NoError) {
        const QString message = reply->errorString();
        reply->deleteLater();
        if (file) {
            file->close();
            file->remove();
            delete file;
        }
        finishTask(id, false,
                   cancelled ? QStringLiteral("已取消") : message, QString());
        return;
    }

    if (file) {
        file->flush();
        file->close();
        delete file;
    }
    reply->deleteLater();

    const QFileInfo info(path);
    if (!info.exists() || info.size() <= 4096) {
        QFile::remove(path);
        finishTask(id, false, QStringLiteral("下载内容为空或过小"), QString());
        return;
    }
    finishTask(id, true, QString(), path);
}

void DownloadManager::finishTask(const QString &id, bool ok,
                                 const QString &message, const QString &path)
{
    const int row = indexOfId(id);
    if (row < 0)
        return;
    DownloadItem item = m_items.at(row);
    item.status = ok ? QLatin1String("finished") : QLatin1String("failed");
    item.progress = ok ? 100 : item.progress;
    item.error = message;
    if (!path.isEmpty())
        item.path = path;
    m_items[row] = item;
    touch(row);
    emit countChanged();
    emit activeCountChanged();

    if (ok) {
        emit downloadFinished(path, item.title, item.artist, item.album);
        emit notification(QStringLiteral("已下载：%1，已加入本地曲库").arg(item.title));
    } else {
        emit notification(QStringLiteral("下载失败：%1 · %2")
                              .arg(item.title, message));
    }
    save();
}

void DownloadManager::retry(int row)
{
    if (row < 0 || row >= m_items.size())
        return;
    DownloadItem item = m_items.at(row);
    if (item.status == QLatin1String("downloading") ||
        item.status == QLatin1String("queued"))
        return;

    item.status = QLatin1String("queued");
    item.error.clear();
    item.progress = 0;
    item.bytesReceived = 0;
    item.bytesTotal = 0;
    m_items[row] = item;
    touch(row);
    emit activeCountChanged();
    save();

    const QString id = item.id;
    if (item.sourceUrl.startsWith(QStringLiteral("http://"), Qt::CaseInsensitive) ||
        item.sourceUrl.startsWith(QStringLiteral("https://"), Qt::CaseInsensitive)) {
        beginTask(id, item.sourceUrl);
        return;
    }
    if (item.sourceUrl.startsWith(QStringLiteral("file://"), Qt::CaseInsensitive)) {
        const QString local = QUrl(item.sourceUrl).toLocalFile();
        const QString path = makePath(item.title, item.artist);
        if (QFile::copy(local, path))
            finishTask(id, true, QString(), path);
        else
            finishTask(id, false, QStringLiteral("复制本地文件失败"), QString());
        return;
    }

    auto *watcher = new QFutureWatcher<QString>(this);
    connect(watcher, &QFutureWatcher<QString>::finished, this,
            [this, watcher, id]() {
        const QString resolved = watcher->result();
        watcher->deleteLater();
        const int current = indexOfId(id);
        if (current < 0 || m_items.at(current).status != QLatin1String("queued"))
            return;
        if (resolved.isEmpty()) {
            finishTask(id, false,
                       QStringLiteral("无法获取下载地址，请确认音源插件可用"),
                       QString());
            return;
        }
        beginTask(id, resolved);
    });
    const QString pluginId = item.pluginId;
    const QString trackId = item.trackId;
    watcher->setFuture(QtConcurrent::run([this, pluginId, trackId]() -> QString {
        QMutexLocker locker(&m_resolveMutex);
        return m_pluginHost ? m_pluginHost->resolveUrl(pluginId, trackId, 320)
                            : QString();
    }));
}

void DownloadManager::retryFailed()
{
    for (int i = m_items.size() - 1; i >= 0; --i) {
        if (m_items.at(i).status == QLatin1String("failed"))
            retry(i);
    }
}

void DownloadManager::cancel(int row)
{
    if (row < 0 || row >= m_items.size())
        return;
    const QString id = m_items.at(row).id;
    for (auto it = m_replyIds.cbegin(); it != m_replyIds.cend(); ++it) {
        if (it.value() == id) {
            m_cancelled.append(id);
            it.key()->abort();
            return;
        }
    }
    // 仍在取链阶段：改成失败即可，异步回调会因为状态变化而跳过。
    DownloadItem item = m_items.at(row);
    if (item.status == QLatin1String("queued")) {
        item.status = QLatin1String("failed");
        item.error = QStringLiteral("已取消");
        m_items[row] = item;
        touch(row);
        emit activeCountChanged();
        save();
    }
}

void DownloadManager::remove(int row, bool deleteFile)
{
    if (row < 0 || row >= m_items.size())
        return;
    const DownloadItem item = m_items.at(row);
    for (auto it = m_replyIds.cbegin(); it != m_replyIds.cend(); ++it) {
        if (it.value() == item.id) {
            m_cancelled.append(item.id);
            it.key()->abort();
            break;
        }
    }
    beginRemoveRows(QModelIndex(), row, row);
    m_items.remove(row);
    endRemoveRows();
    if (deleteFile && !item.path.isEmpty())
        QFile::remove(item.path);
    emit countChanged();
    emit activeCountChanged();
    save();
}

void DownloadManager::clearFinished()
{
    QVector<DownloadItem> keep;
    for (const DownloadItem &item : m_items) {
        if (item.status != QLatin1String("finished"))
            keep.append(item);
    }
    if (keep.size() == m_items.size())
        return;
    beginResetModel();
    m_items = keep;
    endResetModel();
    emit countChanged();
    save();
}

void DownloadManager::openFolder(int row)
{
    if (row < 0 || row >= m_items.size())
        return;
    const QString path = m_items.at(row).path;
    if (path.isEmpty()) {
        emit notification(QStringLiteral("该文件尚未下载完成"));
        return;
    }
    const QFileInfo info(path);
    QDesktopServices::openUrl(QUrl::fromLocalFile(
        info.exists() ? info.absolutePath() : m_dir));
}

void DownloadManager::openDownloadDir()
{
    QDesktopServices::openUrl(QUrl::fromLocalFile(m_dir));
}
