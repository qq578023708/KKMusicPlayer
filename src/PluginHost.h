#pragma once

#include <QObject>
#include <QStringList>
#include <QVariantList>
#include <QVector>

#include "musicplayer_plugin.h"

class QLibrary;
class AppSettings;

struct LoadedPlugin {
    QString id;
    QString name;
    QString fileName;
    QString filePath;
    QString error;
    bool enabled = true;
    bool loaded = false;
    int priority = 100;
    QLibrary *library = nullptr;
    const mp_plugin_api_v1_t *api = nullptr;
    const mp_plugin_api_v2_t *apiV2 = nullptr;
    mp_result_t (*init)(const mp_host_api_t *) = nullptr;
    void (*shutdown)() = nullptr;
};

class PluginHost : public QObject
{
    Q_OBJECT

public:
    explicit PluginHost(AppSettings *settings, QObject *parent = nullptr);
    ~PluginHost() override;

    QStringList pluginIds() const;
    Q_INVOKABLE QString pluginName(const QString &id) const;
    QStringList capabilities(const QString &id) const;
    QString pluginError(const QString &id) const;
    bool pluginEnabled(const QString &id) const;
    bool pluginLoaded(const QString &id) const;
    int pluginPriority(const QString &id) const;
    QString pluginFile(const QString &id) const;

    Q_INVOKABLE QString bestPluginFor(const QString &capability) const;

    Q_INVOKABLE QVariantList pluginDetails() const;
    Q_INVOKABLE void setPluginEnabled(const QString &id, bool enabled);
    Q_INVOKABLE void setPluginPriority(const QString &id, int priority);

    Q_INVOKABLE QVariantList chart(const QString &pluginId,
                                   const QString &category, int page);
    Q_INVOKABLE QString resolveUrl(const QString &pluginId,
                                   const QString &trackId, int bitrate);
    Q_INVOKABLE QString lyrics(const QString &pluginId, const QString &trackId);

    // v2 capabilities
    Q_INVOKABLE QVariantList playlists(const QString &pluginId,
                                       const QString &category, int page);
    Q_INVOKABLE QVariantList playlistTracks(const QString &pluginId,
                                            const QString &playlistId);
    Q_INVOKABLE QVariantList search(const QString &pluginId,
                                    const QString &keyword, int page);

signals:
    void pluginLoadSucceeded(const QString &id);
    void pluginsChanged();

private:
    LoadedPlugin *findPlugin(const QString &id) const;
    const LoadedPlugin *findPluginConst(const QString &id) const;
    void loadPlugins();
    bool loadOne(LoadedPlugin &plugin);
    void unloadOne(LoadedPlugin &plugin);
    void sortByPriority();
    bool hasCapability(const LoadedPlugin &plugin, const QString &capability) const;
    QString takeString(const mp_string_t &value) const;

    static void *hostAllocate(size_t size);
    static void hostDeallocate(void *ptr);
    static void hostLog(int32_t level, const char *message);

    AppSettings *m_settings = nullptr;
    QVector<LoadedPlugin> m_plugins;
    mp_host_api_t m_hostApi{};
};
