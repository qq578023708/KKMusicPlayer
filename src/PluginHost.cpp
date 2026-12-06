#include "PluginHost.h"

#include "AppSettings.h"

#include <QByteArray>
#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QLibrary>
#include <QVariantMap>

#include <algorithm>
#include <cstdlib>
#include <cstring>

PluginHost::PluginHost(AppSettings *settings, QObject *parent)
    : QObject(parent),
      m_settings(settings)
{
    m_hostApi.version = MP_PLUGIN_ABI_VERSION;
    m_hostApi.allocator.allocate = &PluginHost::hostAllocate;
    m_hostApi.allocator.deallocate = &PluginHost::hostDeallocate;
    m_hostApi.log = &PluginHost::hostLog;

    loadPlugins();
}

PluginHost::~PluginHost()
{
    for (LoadedPlugin &plugin : m_plugins)
        unloadOne(plugin);
    m_plugins.clear();
}

QStringList PluginHost::pluginIds() const
{
    QStringList ids;
    for (const LoadedPlugin &plugin : m_plugins)
        ids << plugin.id;
    return ids;
}

QString PluginHost::pluginName(const QString &id) const
{
    const LoadedPlugin *plugin = findPluginConst(id);
    return plugin ? plugin->name : QString();
}

QStringList PluginHost::capabilities(const QString &id) const
{
    QStringList result;
    const LoadedPlugin *plugin = findPluginConst(id);
    if (!plugin || !plugin->api)
        return result;

    if (plugin->api->get_chart)
        result << QStringLiteral("chart");
    if (plugin->api->resolve_url)
        result << QStringLiteral("resolve");
    if (plugin->api->get_lyrics)
        result << QStringLiteral("lyrics");
    if (plugin->apiV2 && plugin->apiV2->get_playlists)
        result << QStringLiteral("playlists");
    if (plugin->apiV2 && plugin->apiV2->get_playlist_tracks)
        result << QStringLiteral("playlistTracks");
    if (plugin->apiV2 && plugin->apiV2->search)
        result << QStringLiteral("search");
    return result;
}

QString PluginHost::pluginError(const QString &id) const
{
    const LoadedPlugin *plugin = findPluginConst(id);
    return plugin ? plugin->error : QString();
}

bool PluginHost::pluginEnabled(const QString &id) const
{
    const LoadedPlugin *plugin = findPluginConst(id);
    return plugin ? plugin->enabled : false;
}

bool PluginHost::pluginLoaded(const QString &id) const
{
    const LoadedPlugin *plugin = findPluginConst(id);
    return plugin ? plugin->loaded : false;
}

int PluginHost::pluginPriority(const QString &id) const
{
    const LoadedPlugin *plugin = findPluginConst(id);
    return plugin ? plugin->priority : 100;
}

QString PluginHost::pluginFile(const QString &id) const
{
    const LoadedPlugin *plugin = findPluginConst(id);
    return plugin ? plugin->fileName : QString();
}

bool PluginHost::hasCapability(const LoadedPlugin &plugin, const QString &capability) const
{
    if (!plugin.loaded || !plugin.api)
        return false;
    if (capability == QStringLiteral("chart"))
        return plugin.api->get_chart != nullptr;
    if (capability == QStringLiteral("resolve"))
        return plugin.api->resolve_url != nullptr;
    if (capability == QStringLiteral("lyrics"))
        return plugin.api->get_lyrics != nullptr;
    if (capability == QStringLiteral("playlists"))
        return plugin.apiV2 && plugin.apiV2->get_playlists != nullptr;
    if (capability == QStringLiteral("playlistTracks"))
        return plugin.apiV2 && plugin.apiV2->get_playlist_tracks != nullptr;
    if (capability == QStringLiteral("search"))
        return plugin.apiV2 && plugin.apiV2->search != nullptr;
    return false;
}

QString PluginHost::bestPluginFor(const QString &capability) const
{
    // m_plugins 已按优先级从高到低排序
    for (const LoadedPlugin &plugin : m_plugins) {
        if (plugin.enabled && hasCapability(plugin, capability))
            return plugin.id;
    }
    return QString();
}

QVariantList PluginHost::pluginDetails() const
{
    QVariantList result;
    for (const LoadedPlugin &plugin : m_plugins) {
        QVariantMap item;
        item[QStringLiteral("id")] = plugin.id;
        item[QStringLiteral("name")] = plugin.name;
        item[QStringLiteral("file")] = plugin.fileName;
        item[QStringLiteral("error")] = plugin.error;
        item[QStringLiteral("enabled")] = plugin.enabled;
        item[QStringLiteral("loaded")] = plugin.loaded;
        item[QStringLiteral("priority")] = plugin.priority;
        item[QStringLiteral("capabilities")] = capabilities(plugin.id);
        result.append(item);
    }
    return result;
}

void PluginHost::setPluginEnabled(const QString &id, bool enabled)
{
    LoadedPlugin *plugin = findPlugin(id);
    if (!plugin || plugin->enabled == enabled)
        return;

    plugin->enabled = enabled;
    if (m_settings)
        m_settings->setPluginEnabled(id, enabled);

    if (enabled) {
        if (!plugin->loaded) {
            plugin->error.clear();
            if (loadOne(*plugin))
                emit pluginLoadSucceeded(plugin->id);
        }
    } else {
        unloadOne(*plugin);
        plugin->error.clear();
    }

    emit pluginsChanged();
}

void PluginHost::setPluginPriority(const QString &id, int priority)
{
    LoadedPlugin *plugin = findPlugin(id);
    if (!plugin || plugin->priority == priority)
        return;

    plugin->priority = priority;
    if (m_settings)
        m_settings->setPluginPriority(id, priority);
    sortByPriority();
    emit pluginsChanged();
}

QVariantList PluginHost::chart(const QString &pluginId,
                               const QString &category, int page)
{
    QVariantList result;
    const QString id = pluginId.isEmpty() ? bestPluginFor(QStringLiteral("chart")) : pluginId;
    LoadedPlugin *plugin = findPlugin(id);
    if (!plugin || !plugin->enabled || !plugin->api || !plugin->api->get_chart)
        return result;

    const QByteArray categoryBytes = category.toUtf8();
    mp_track_list_t list{};
    const mp_result_t code = plugin->api->get_chart(categoryBytes.constData(), page, &list);
    if (code != MP_OK)
        return result;

    for (int i = 0; i < list.count && list.items; ++i) {
        mp_track_t &track = list.items[i];
        QVariantMap item;
        item[QStringLiteral("id")] = takeString(track.id);
        item[QStringLiteral("title")] = takeString(track.title);
        item[QStringLiteral("artist")] = takeString(track.artist);
        item[QStringLiteral("album")] = takeString(track.album);
        item[QStringLiteral("coverUrl")] = takeString(track.cover_url);
        result.append(item);
    }

    if (list.items)
        m_hostApi.allocator.deallocate(list.items);
    return result;
}

QString PluginHost::resolveUrl(const QString &pluginId,
                               const QString &trackId, int bitrate)
{
    const QString id = pluginId.isEmpty() ? bestPluginFor(QStringLiteral("resolve")) : pluginId;
    LoadedPlugin *plugin = findPlugin(id);
    if (!plugin || !plugin->enabled || !plugin->api || !plugin->api->resolve_url)
        return QString();

    const QByteArray idBytes = trackId.toUtf8();
    mp_string_t out{};
    if (plugin->api->resolve_url(idBytes.constData(), bitrate, &out) != MP_OK)
        return QString();
    return takeString(out);
}

QString PluginHost::lyrics(const QString &pluginId, const QString &trackId)
{
    const QString id = pluginId.isEmpty() ? bestPluginFor(QStringLiteral("lyrics")) : pluginId;
    LoadedPlugin *plugin = findPlugin(id);
    if (!plugin || !plugin->enabled || !plugin->api || !plugin->api->get_lyrics)
        return QString();

    const QByteArray idBytes = trackId.toUtf8();
    mp_string_t out{};
    if (plugin->api->get_lyrics(idBytes.constData(), &out) != MP_OK)
        return QString();
    return takeString(out);
}

QVariantList PluginHost::playlists(const QString &pluginId,
                                   const QString &category, int page)
{
    QVariantList result;
    const QString id = pluginId.isEmpty() ? bestPluginFor(QStringLiteral("playlists")) : pluginId;
    LoadedPlugin *plugin = findPlugin(id);
    if (!plugin || !plugin->enabled || !plugin->apiV2 || !plugin->apiV2->get_playlists)
        return result;

    const QByteArray catBytes = category.toUtf8();
    mp_playlist_list_t list{};
    if (plugin->apiV2->get_playlists(catBytes.constData(), page, &list) != MP_OK)
        return result;

    for (int i = 0; i < list.count && list.items; ++i) {
        mp_playlist_t &p = list.items[i];
        QVariantMap item;
        item[QStringLiteral("id")] = takeString(p.id);
        item[QStringLiteral("name")] = takeString(p.name);
        item[QStringLiteral("coverUrl")] = takeString(p.cover_url);
        item[QStringLiteral("author")] = takeString(p.author);
        item[QStringLiteral("description")] = takeString(p.description);
        item[QStringLiteral("trackCount")] = p.track_count;
        item[QStringLiteral("playCount")] = p.play_count;
        result.append(item);
    }
    if (list.items)
        m_hostApi.allocator.deallocate(list.items);
    return result;
}

QVariantList PluginHost::playlistTracks(const QString &pluginId,
                                        const QString &playlistId)
{
    QVariantList result;
    const QString id = pluginId.isEmpty() ? bestPluginFor(QStringLiteral("playlistTracks")) : pluginId;
    LoadedPlugin *plugin = findPlugin(id);
    if (!plugin || !plugin->enabled || !plugin->apiV2 || !plugin->apiV2->get_playlist_tracks)
        return result;

    const QByteArray pidBytes = playlistId.toUtf8();
    mp_track_list_t list{};
    if (plugin->apiV2->get_playlist_tracks(pidBytes.constData(), &list) != MP_OK)
        return result;

    for (int i = 0; i < list.count && list.items; ++i) {
        mp_track_t &track = list.items[i];
        QVariantMap item;
        item[QStringLiteral("id")] = takeString(track.id);
        item[QStringLiteral("title")] = takeString(track.title);
        item[QStringLiteral("artist")] = takeString(track.artist);
        item[QStringLiteral("album")] = takeString(track.album);
        item[QStringLiteral("coverUrl")] = takeString(track.cover_url);
        result.append(item);
    }
    if (list.items)
        m_hostApi.allocator.deallocate(list.items);
    return result;
}

QVariantList PluginHost::search(const QString &pluginId,
                                const QString &keyword, int page)
{
    QVariantList result;
    const QString id = pluginId.isEmpty() ? bestPluginFor(QStringLiteral("search")) : pluginId;
    LoadedPlugin *plugin = findPlugin(id);
    if (!plugin || !plugin->enabled || !plugin->apiV2 || !plugin->apiV2->search)
        return result;

    const QByteArray kwBytes = keyword.toUtf8();
    mp_track_list_t list{};
    if (plugin->apiV2->search(kwBytes.constData(), page, &list) != MP_OK)
        return result;

    for (int i = 0; i < list.count && list.items; ++i) {
        mp_track_t &track = list.items[i];
        QVariantMap item;
        item[QStringLiteral("id")] = takeString(track.id);
        item[QStringLiteral("title")] = takeString(track.title);
        item[QStringLiteral("artist")] = takeString(track.artist);
        item[QStringLiteral("album")] = takeString(track.album);
        item[QStringLiteral("coverUrl")] = takeString(track.cover_url);
        result.append(item);
    }
    if (list.items)
        m_hostApi.allocator.deallocate(list.items);
    return result;
}

LoadedPlugin *PluginHost::findPlugin(const QString &id) const
{
    for (const LoadedPlugin &plugin : m_plugins) {
        if (plugin.id == id)
            return const_cast<LoadedPlugin *>(&plugin);
    }
    return nullptr;
}

const LoadedPlugin *PluginHost::findPluginConst(const QString &id) const
{
    for (const LoadedPlugin &plugin : m_plugins) {
        if (plugin.id == id)
            return &plugin;
    }
    return nullptr;
}

void PluginHost::unloadOne(LoadedPlugin &plugin)
{
    if (plugin.shutdown) {
        plugin.shutdown();
        plugin.shutdown = nullptr;
    }
    if (plugin.library) {
        plugin.library->unload();
        delete plugin.library;
        plugin.library = nullptr;
    }
    plugin.api = nullptr;
    plugin.apiV2 = nullptr;
    plugin.init = nullptr;
    plugin.loaded = false;
}

bool PluginHost::loadOne(LoadedPlugin &plugin)
{
    if (plugin.filePath.isEmpty())
        return false;

    QLibrary *library = new QLibrary(plugin.filePath);
    if (!library->load()) {
        plugin.error = library->errorString();
        delete library;
        return false;
    }

    auto abiFn = reinterpret_cast<uint32_t (*)()>(library->resolve(MP_ABI_SYMBOL));
    auto idFn = reinterpret_cast<const char *(*)()>(library->resolve(MP_ID_SYMBOL));
    auto nameFn = reinterpret_cast<const char *(*)()>(library->resolve(MP_NAME_SYMBOL));
    auto initFn = reinterpret_cast<mp_result_t (*)(const mp_host_api_t *)>(
        library->resolve(MP_INIT_SYMBOL));
    auto shutdownFn = reinterpret_cast<void (*)()>(library->resolve(MP_SHUTDOWN_SYMBOL));
    auto apiFn = reinterpret_cast<const void *(*)()>(
        library->resolve(MP_API_SYMBOL));

    if (!abiFn || !idFn || !nameFn || !initFn || !shutdownFn || !apiFn) {
        plugin.error = QStringLiteral("缺少必需的插件导出符号");
        library->unload();
        delete library;
        return false;
    }
    if (abiFn() != MP_PLUGIN_ABI_VERSION) {
        plugin.error = QStringLiteral("ABI 版本不兼容");
        library->unload();
        delete library;
        return false;
    }
    if (initFn(&m_hostApi) != MP_OK) {
        plugin.error = QStringLiteral("插件初始化失败");
        library->unload();
        delete library;
        return false;
    }
    const void *apiRaw = apiFn();
    if (!apiRaw) {
        shutdownFn();
        plugin.error = QStringLiteral("插件 API 为空");
        library->unload();
        delete library;
        return false;
    }
    const uint32_t apiVersion = *reinterpret_cast<const uint32_t *>(apiRaw);
    const mp_plugin_api_v1_t *api = nullptr;
    const mp_plugin_api_v2_t *apiV2 = nullptr;
    if (apiVersion == MP_API_VERSION_V1) {
        api = reinterpret_cast<const mp_plugin_api_v1_t *>(apiRaw);
    } else if (apiVersion >= MP_API_VERSION_V2) {
        apiV2 = reinterpret_cast<const mp_plugin_api_v2_t *>(apiRaw);
        api = reinterpret_cast<const mp_plugin_api_v1_t *>(apiRaw); // layout compatible
    } else {
        shutdownFn();
        plugin.error = QStringLiteral("不支持的插件 API 版本");
        library->unload();
        delete library;
        return false;
    }

    const char *name = nameFn();
    plugin.name = name ? QString::fromUtf8(name) : plugin.id;
    plugin.library = library;
    plugin.api = api;
    plugin.apiV2 = apiV2;
    plugin.init = initFn;
    plugin.shutdown = shutdownFn;
    plugin.loaded = true;
    plugin.error.clear();
    return true;
}

void PluginHost::sortByPriority()
{
    std::stable_sort(m_plugins.begin(), m_plugins.end(),
                     [](const LoadedPlugin &a, const LoadedPlugin &b) {
                         if (a.priority != b.priority)
                             return a.priority > b.priority;
                         // On equal priority prefer the richer ABI: a v2 plugin
                         // can serve chart/resolve/lyrics with real track ids,
                         // while a v1 demo plugin would return empty URLs.
                         const int av = (a.loaded && a.apiV2) ? 2 : 1;
                         const int bv = (b.loaded && b.apiV2) ? 2 : 1;
                         return av > bv;
                     });
}

void PluginHost::loadPlugins()
{
    const QString dirPath = QCoreApplication::applicationDirPath()
                            + QStringLiteral("/plugins");
    QDir dir(dirPath);
    if (!dir.exists()) {
        qWarning() << "Plugin directory not found:" << dirPath;
        return;
    }

    QStringList filters;
#ifdef Q_OS_WIN
    filters << QStringLiteral("*.dll");
#else
    filters << QStringLiteral("*.so") << QStringLiteral("*.dylib");
#endif

    for (const QString &file : dir.entryList(filters, QDir::Files, QDir::Name)) {
        const QString filePath = dir.filePath(file);
        const QString fileId = QFileInfo(file).completeBaseName();

        LoadedPlugin plugin;
        plugin.id = fileId;
        plugin.name = fileId;
        plugin.fileName = file;
        plugin.filePath = filePath;
        plugin.enabled = m_settings ? m_settings->pluginEnabled(fileId, true) : true;
        plugin.priority = m_settings ? m_settings->pluginPriority(fileId, 100) : 100;

        if (plugin.enabled) {
            if (!loadOne(plugin)) {
                qWarning() << "Failed to load plugin" << file << plugin.error;
            } else {
                const char *id = reinterpret_cast<const char *(*)()>(
                    plugin.library->resolve(MP_ID_SYMBOL))();
                if (id && *id) {
                    const QString realId = QString::fromUtf8(id);
                    // Kuwo stays the default source; the other real-data
                    // plugins are alternatives ranked below it.
                    int defaultPriority = 100;
                    if (realId == QStringLiteral("qq")) defaultPriority = 90;
                    else if (realId == QStringLiteral("netease")) defaultPriority = 88;
                    else if (realId == QStringLiteral("kugou")) defaultPriority = 87;
                    else if (realId == QStringLiteral("migu")) defaultPriority = 86;
                    // The bundled example/demo plugin must never become the
                    // default source on a fresh install.
                    else if (realId == QStringLiteral("example_chart")) defaultPriority = 10;
                    if (m_settings) {
                        plugin.enabled = m_settings->pluginEnabled(realId, plugin.enabled);
                        plugin.priority = m_settings->pluginPriority(realId, defaultPriority);
                    } else {
                        plugin.priority = defaultPriority;
                    }
                    if (!plugin.enabled) {
                        unloadOne(plugin);
                    } else {
                        plugin.id = realId;
                        emit pluginLoaded(plugin.id);
                        qInfo() << "Loaded plugin:" << plugin.id << "-" << plugin.name;
                    }
                }
            }
        } else {
            plugin.error.clear();
        }

        m_plugins.push_back(plugin);
    }

    sortByPriority();
}

QString PluginHost::takeString(const mp_string_t &value) const
{
    if (!value.data)
        return QString();

    const int length = value.size > 0
        ? value.size
        : static_cast<int>(std::strlen(value.data));
    const QString result = QString::fromUtf8(value.data, length);
    m_hostApi.allocator.deallocate(value.data);
    return result;
}

void *PluginHost::hostAllocate(size_t size)
{
    return std::malloc(size);
}

void PluginHost::hostDeallocate(void *ptr)
{
    std::free(ptr);
}

void PluginHost::hostLog(int32_t level, const char *message)
{
    qDebug().noquote() << "[plugin]" << level << (message ? message : "");
}
