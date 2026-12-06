#include "musicplayer_plugin.h"

#include <cstdlib>
#include <cstring>

namespace {

mp_allocator_t g_allocator{};

void *duplicateBytes(const char *source, int length)
{
    if (!source || length < 0)
        return nullptr;

    void *buffer = g_allocator.allocate(static_cast<size_t>(length) + 1);
    if (!buffer)
        return nullptr;

    std::memcpy(buffer, source, static_cast<size_t>(length));
    static_cast<char *>(buffer)[length] = '\0';
    return buffer;
}

mp_string_t makeString(const char *value)
{
    mp_string_t result{nullptr, 0};
    if (!value)
        return result;

    const int length = static_cast<int>(std::strlen(value));
    result.data = static_cast<char *>(duplicateBytes(value, length));
    result.size = length;
    return result;
}

mp_result_t pluginInit(const mp_host_api_t *host)
{
    if (!host || !host->allocator.allocate || !host->allocator.deallocate)
        return MP_ERR_INVALID_ARG;

    g_allocator = host->allocator;
    if (host->log)
        host->log(0, "example_chart initialized");
    return MP_OK;
}

void pluginShutdown()
{
    g_allocator = mp_allocator_t{};
}

mp_result_t pluginGetChart(const char *, int32_t, mp_track_list_t *out)
{
    if (!out || !g_allocator.allocate)
        return MP_ERR_INVALID_ARG;

    out->items = nullptr;
    out->count = 0;

    constexpr int count = 2;
    mp_track_t *items = static_cast<mp_track_t *>(
        g_allocator.allocate(sizeof(mp_track_t) * static_cast<size_t>(count)));
    if (!items)
        return MP_ERR_INTERNAL;

    items[0].id = makeString("demo-track-1");
    items[0].title = makeString("示例曲目一");
    items[0].artist = makeString("示例歌手");
    items[0].album = makeString("示例专辑");
    items[0].cover_url = makeString("");

    items[1].id = makeString("demo-track-2");
    items[1].title = makeString("示例曲目二");
    items[1].artist = makeString("示例歌手");
    items[1].album = makeString("示例专辑");
    items[1].cover_url = makeString("");

    out->items = items;
    out->count = count;
    return MP_OK;
}

mp_result_t pluginResolveUrl(const char *, int32_t, mp_string_t *)
{
    return MP_ERR_NOT_IMPLEMENTED;
}

mp_result_t pluginGetLyrics(const char *, mp_string_t *out)
{
    if (!out || !g_allocator.allocate)
        return MP_ERR_INVALID_ARG;

    static const char kLrc[] =
        "[00:00.00]示例曲目\n"
        "[00:03.00]欢迎使用现代音乐播放器\n"
        "[00:06.00]深色沉浸界面与旋转唱片\n"
        "[00:09.00]右侧是随播放进度滚动的歌词\n"
        "[00:12.00]底部频谱来自真实解码音频\n"
        "[00:15.00]左侧插件会自动加载扩展能力\n"
        "[00:18.00]拖入本地音频文件即可开始播放\n"
        "[00:21.00]排行榜与歌词由插件提供\n"
        "[00:24.00]接口保持纯 C ABI 方便扩展\n"
        "[00:27.00]这是最后一句示例歌词\n";

    const int length = static_cast<int>(sizeof(kLrc) - 1);
    out->data = static_cast<char *>(duplicateBytes(kLrc, length));
    out->size = length;
    return out->data ? MP_OK : MP_ERR_INTERNAL;
}

const mp_plugin_api_v1_t kApi{
    1,
    pluginGetChart,
    pluginResolveUrl,
    pluginGetLyrics
};

} // namespace

extern "C" {

MP_PLUGIN_API uint32_t mp_plugin_abi_version()
{
    return MP_PLUGIN_ABI_VERSION;
}

MP_PLUGIN_API const char *mp_plugin_id()
{
    return "example_chart";
}

MP_PLUGIN_API const char *mp_plugin_name()
{
    return "示例榜单插件";
}

MP_PLUGIN_API mp_result_t mp_plugin_init(const mp_host_api_t *host)
{
    return pluginInit(host);
}

MP_PLUGIN_API void mp_plugin_shutdown()
{
    pluginShutdown();
}

MP_PLUGIN_API const mp_plugin_api_v1_t *mp_plugin_get_api()
{
    return &kApi;
}

} // extern "C"
