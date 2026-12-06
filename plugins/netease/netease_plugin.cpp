// NetEase Cloud Music (网易云音乐) real-data source plugin, ABI v2.
//   - playlists / detail / search / lyrics: official music.163.com JSON APIs
//   - playable URL: Xinghai unified backend source=wy
#include "plugin_common.h"

#ifndef MP_PLUGIN_BUILD
#define MP_PLUGIN_BUILD
#endif

static const char *kWyReferer = "https://music.163.com/";

static std::string secondsOf(const mj::Value *v) {
    if (!v) return std::string();
    double ms = v->type == mj::Value::Number ? v->number : (double)v->asInt();
    if (ms > 100000) ms /= 1000.0;
    return std::to_string(static_cast<long long>(ms));
}

static std::string albumCover(const mj::Value *album) {
    return album ? album->stringValue("picUrl") : std::string();
}

// ------------------------------------------------------------------ playlists
static mp_result_t wyGetPlaylists(const char *category, int32_t page, mp_playlist_list_t *out) {
    if (!out) return MP_ERR_INVALID_ARG;
    if (page < 1) page = 1;
    const std::string cat = (category && *category) ? category : "全部";
    const std::string url =
        "https://music.163.com/api/playlist/list?cat=" + urlEncode(cat) +
        "&order=hot&limit=30&offset=" + std::to_string(30 * (page - 1));
    std::string body;
    if (!httpGet(url, kWyReferer, body)) return MP_ERR_NETWORK;
    mj::Value root;
    if (!mj::Parser(body).parse(root)) return MP_ERR_PARSE;
    const mj::Value *list = root.get("playlists");
    if (!list || list->type != mj::Value::Array) return MP_ERR_PARSE;

    out->count = 0;
    out->items = nullptr;
    if (list->arr.empty()) return MP_OK;
    out->items = static_cast<mp_playlist_t *>(g_alloc.allocate(sizeof(mp_playlist_t) * list->arr.size()));
    if (!out->items) return MP_ERR_INTERNAL;
    std::memset(out->items, 0, sizeof(mp_playlist_t) * list->arr.size());

    for (size_t i = 0; i < list->arr.size(); ++i) {
        const mj::Value &p = list->arr[i];
        const mj::Value *creator = p.get("creator");
        mp_playlist_t &item = out->items[i];
        item.id = toMpString(valueString(p.get("id")));
        item.name = toMpString(htmlDecode(p.stringValue("name")));
        item.cover_url = toMpString(p.stringValue("coverImgUrl"));
        item.author = toMpString(creator ? creator->stringValue("nickname") : std::string());
        item.description = toMpString(htmlDecode(p.stringValue("description")));
        item.track_count = p.get("trackCount") ? p.get("trackCount")->asInt() : 0;
        item.play_count = p.get("playCount") ? p.get("playCount")->asInt() : 0;
        ++out->count;
    }
    return MP_OK;
}

// ------------------------------------------------------------------ detail
static mp_result_t wyGetPlaylistTracksImpl(const char *playlist_id, mp_track_list_t *out) {
    if (!out || !playlist_id || !*playlist_id || !std::isdigit((unsigned char)playlist_id[0]))
        return MP_ERR_INVALID_ARG;
    const std::string url =
        "https://music.163.com/api/playlist/detail?id=" + urlEncode(playlist_id);
    std::string body;
    if (!httpGet(url, kWyReferer, body)) return MP_ERR_NETWORK;
    mj::Value root;
    if (!mj::Parser(body).parse(root)) return MP_ERR_PARSE;
    const mj::Value *result = root.get("result");
    const mj::Value *songs = result ? result->get("tracks") : nullptr;
    if (!songs || songs->type != mj::Value::Array) return MP_ERR_PARSE;

    out->count = 0;
    out->items = nullptr;
    if (songs->arr.empty()) return MP_OK;
    out->items = static_cast<mp_track_t *>(g_alloc.allocate(sizeof(mp_track_t) * songs->arr.size()));
    if (!out->items) return MP_ERR_INTERNAL;
    std::memset(out->items, 0, sizeof(mp_track_t) * songs->arr.size());

    for (size_t i = 0; i < songs->arr.size(); ++i) {
        const mj::Value &t = songs->arr[i];
        // /api/playlist/detail uses ar/al/dt while search uses artists/album/duration.
        const mj::Value *artists = t.get("ar");
        if (!artists) artists = t.get("artists");
        const mj::Value *album = t.get("al");
        if (!album) album = t.get("album");
        const mj::Value *duration = t.get("dt");
        if (!duration) duration = t.get("duration");
        fillTrack(out->items[i], valueString(t.get("id")),
                  t.stringValue("name"), joinArrayStrings(artists, "name"),
                  album ? album->stringValue("name") : std::string(),
                  albumCover(album), secondsOf(duration));
        ++out->count;
    }
    return MP_OK;
}

// ------------------------------------------------------------------ search
static mp_result_t wySearch(const char *keyword, int32_t page, mp_track_list_t *out) {
    if (!out || !keyword || !*keyword) return MP_ERR_INVALID_ARG;
    if (page < 1) page = 1;
    const std::string url =
        "https://music.163.com/api/search/get/web?s=" + urlEncode(keyword) +
        "&type=1&offset=" + std::to_string(30 * (page - 1)) +
        "&total=true&limit=30";
    std::string body;
    if (!httpGet(url, kWyReferer, body)) return MP_ERR_NETWORK;
    mj::Value root;
    if (!mj::Parser(body).parse(root)) return MP_ERR_PARSE;
    const mj::Value *result = root.get("result");
    const mj::Value *songs = result ? result->get("songs") : nullptr;
    if (!songs || songs->type != mj::Value::Array) return MP_ERR_PARSE;

    out->count = 0;
    out->items = nullptr;
    if (songs->arr.empty()) return MP_OK;
    out->items = static_cast<mp_track_t *>(g_alloc.allocate(sizeof(mp_track_t) * songs->arr.size()));
    if (!out->items) return MP_ERR_INTERNAL;
    std::memset(out->items, 0, sizeof(mp_track_t) * songs->arr.size());

    for (size_t i = 0; i < songs->arr.size(); ++i) {
        const mj::Value &t = songs->arr[i];
        const mj::Value *album = t.get("album");
        fillTrack(out->items[i], valueString(t.get("id")),
                  t.stringValue("name"), joinArrayStrings(t.get("artists"), "name"),
                  album ? album->stringValue("name") : std::string(),
                  albumCover(album), secondsOf(t.get("duration")));
        ++out->count;
    }
    return MP_OK;
}

// Chart: category "boards" (or empty) returns real NetEase leaderboards;
// a numeric board id returns the tracks of that board. Board ids are from
// LXMusic src/renderer/utils/musicSdk/wy/leaderboard.js.
static mp_result_t wyGetChart(const char *category, int32_t page, mp_track_list_t *out) {
    if (!out) return MP_ERR_INVALID_ARG;
    std::string cat = category ? category : "";
    if (!cat.empty() && cat[0] >= '0' && cat[0] <= '9')
        return wyGetPlaylistTracksImpl(cat.c_str(), out);

    static const char *boards[][2] = {
        {"19723756", "飙升榜"}, {"3778678", "热歌榜"}, {"3779629", "新歌榜"},
        {"2884035", "原创榜"}, {"2250011882", "抖音排行榜"}, {"71384707", "古典榜"},
        {"1978921795", "电音榜"}, {"745956260", "韩语榜"}, {"21845217", "KTV唛榜"},
        {"180106", "UK排行榜周榜"}, {"60198", "美国Billboard榜"},
        {"10520166", "国电榜"}, {"71385702", "ACG榜"}, {"991319590", "说唱榜"},
        {"5059661515", "民谣榜"}, {"6732051320", "俄语榜"}
    };
    const size_t n = sizeof(boards) / sizeof(boards[0]);
    out->count = 0;
    out->items = static_cast<mp_track_t *>(g_alloc.allocate(sizeof(mp_track_t) * n));
    if (!out->items) return MP_ERR_INTERNAL;
    std::memset(out->items, 0, sizeof(mp_track_t) * n);
    for (size_t i = 0; i < n; ++i) {
        fillTrack(out->items[i], boards[i][0], boards[i][1],
                  "网易云音乐", "排行榜", std::string(), std::string());
        ++out->count;
    }
    return MP_OK;
}

// ------------------------------------------------------------------ playback
static mp_result_t wyResolveUrl(const char *track_id, int32_t bitrate, mp_string_t *out) {
    if (!out || !track_id || !*track_id) return MP_ERR_INVALID_ARG;
    const std::string url = backendResolveMeta("wy", track_id, bitrate, "wy");
    if (url.empty()) {
        logMsg("wy: no playable URL from backend");
        return MP_ERR_NETWORK;
    }
    *out = toMpString(url);
    return MP_OK;
}

// ------------------------------------------------------------------ lyrics
static mp_result_t wyGetLyrics(const char *track_id, mp_string_t *out) {
    if (!out || !track_id || !*track_id) return MP_ERR_INVALID_ARG;
    const std::string url =
        "https://music.163.com/api/song/lyric?id=" + urlEncode(track_id) +
        "&lv=1&kv=1&tv=-1";
    std::string body;
    if (!httpGet(url, kWyReferer, body)) return MP_ERR_NETWORK;
    mj::Value root;
    if (!mj::Parser(body).parse(root)) return MP_ERR_PARSE;
    const mj::Value *lrc = root.get("lrc");
    std::string text = lrc ? lrc->stringValue("lyric") : std::string();
    if (text.empty()) {
        const mj::Value *tlrc = root.get("tlyric");
        text = tlrc ? tlrc->stringValue("lyric") : std::string();
    }
    if (text.empty()) text = "[by:ModernMusicPlayer/NeteasePlugin]\n";
    *out = toMpString("[by:ModernMusicPlayer/NeteasePlugin]\n" + text);
    return MP_OK;
}

// ------------------------------------------------------------------ ABI
static mp_plugin_api_v2_t g_api{};

extern "C" {

__declspec(dllexport) uint32_t mp_plugin_abi_version(void) { return MP_PLUGIN_ABI_VERSION; }
__declspec(dllexport) const char *mp_plugin_id(void) { return "netease"; }
__declspec(dllexport) const char *mp_plugin_name(void) { return "网易云音乐音源"; }

__declspec(dllexport) mp_result_t mp_plugin_init(const mp_host_api_t *host) {
    if (!host || !host->allocator.allocate || !host->allocator.deallocate)
        return MP_ERR_INVALID_ARG;
    g_host = host;
    g_alloc = host->allocator;
    g_api.version = MP_API_VERSION_V2;
    g_api.get_chart = &wyGetChart;
    g_api.get_playlists = &wyGetPlaylists;
    g_api.get_playlist_tracks = &wyGetPlaylistTracksImpl;
    g_api.search = &wySearch;
    g_api.resolve_url = &wyResolveUrl;
    g_api.get_lyrics = &wyGetLyrics;
    return MP_OK;
}

__declspec(dllexport) void mp_plugin_shutdown(void) { g_host = nullptr; }

__declspec(dllexport) const mp_plugin_api_v2_t *mp_plugin_get_api(void) { return &g_api; }

} // extern "C"
