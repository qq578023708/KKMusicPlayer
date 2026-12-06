// Kugou Music (酷狗音乐) real-data source plugin, ABI v2.
//   - playlists / detail / search / lyrics: kugou web + mobile APIs
//   - playable URL: Xinghai unified backend source=kg (hash + album id)
#include "plugin_common.h"

#ifndef MP_PLUGIN_BUILD
#define MP_PLUGIN_BUILD
#endif

static const char *kKgReferer = "https://www.kugou.com/";

static std::string secondsOf(const mj::Value *v) {
    if (!v) return std::string();
    double n = v->type == mj::Value::Number ? v->number : (double)v->asInt();
    if (n > 100000) n /= 1000.0;
    return std::to_string(static_cast<long long>(n));
}

static std::string coverFromHash(const std::string &hash) {
    if (hash.empty()) return std::string();
    return "https://imge.kugou.com/stdmusic/240/" + hash + ".jpg";
}

static std::string extractJsArray(const std::string &text, const char *marker) {
    const size_t p = text.find(marker);
    if (p == std::string::npos) return std::string();
    const size_t start = text.find('[', p + std::strlen(marker));
    if (start == std::string::npos) return std::string();
    int depth = 0;
    bool inStr = false, escaped = false;
    for (size_t i = start; i < text.size(); ++i) {
        const char c = text[i];
        if (inStr) {
            if (escaped) escaped = false;
            else if (c == '\\') escaped = true;
            else if (c == '"') inStr = false;
            continue;
        }
        if (c == '"') inStr = true;
        else if (c == '[') ++depth;
        else if (c == ']') {
            if (--depth == 0) return text.substr(start, i - start + 1);
        }
    }
    return std::string();
}

// ------------------------------------------------------------------ playlists
static mp_result_t kgGetPlaylists(const char *category, int32_t page, mp_playlist_list_t *out) {
    if (!out) return MP_ERR_INVALID_ARG;
    if (page < 1) page = 1;
    const std::string url =
        "http://www2.kugou.kugou.com/yueku/v9/special/getSpecial?is_ajax=1&cdn=cdn"
        "&t=5&c=all&p=" + std::to_string(page);
    std::string body;
    if (!httpGet(url, kKgReferer, body)) return MP_ERR_NETWORK;
    mj::Value root;
    if (!mj::Parser(body).parse(root)) return MP_ERR_PARSE;
    const mj::Value *list = root.get("special_db");
    if (!list || list->type != mj::Value::Array) return MP_ERR_PARSE;

    out->count = 0;
    out->items = nullptr;
    if (list->arr.empty()) return MP_OK;
    out->items = static_cast<mp_playlist_t *>(g_alloc.allocate(sizeof(mp_playlist_t) * list->arr.size()));
    if (!out->items) return MP_ERR_INTERNAL;
    std::memset(out->items, 0, sizeof(mp_playlist_t) * list->arr.size());

    for (size_t i = 0; i < list->arr.size(); ++i) {
        const mj::Value &p = list->arr[i];
        mp_playlist_t &item = out->items[i];
        item.id = toMpString(valueString(p.get("specialid")));
        item.name = toMpString(htmlDecode(p.stringValue("specialname")));
        item.cover_url = toMpString(p.stringValue("img"));
        item.author = toMpString(htmlDecode(p.stringValue("nickname")));
        item.description = toMpString(htmlDecode(p.stringValue("intro")));
        item.track_count = p.get("song_count") ? p.get("song_count")->asInt() : 0;
        const std::string play = p.stringValue("total_play_count");
        item.play_count = play.empty() ? 0 : p.get("total_play_count")->asInt();
        ++out->count;
    }
    return MP_OK;
}

// ------------------------------------------------------------------ detail
static mp_result_t kgGetPlaylistTracksImpl(const char *playlist_id, mp_track_list_t *out) {
    if (!out || !playlist_id || !*playlist_id || !std::isdigit((unsigned char)playlist_id[0]))
        return MP_ERR_INVALID_ARG;
    const std::string url =
        "http://www2.kugou.kugou.com/yueku/v9/special/single/" +
        std::string(playlist_id) + "-5-9999.html";
    std::string page;
    if (!httpGet(url, kKgReferer, page)) return MP_ERR_NETWORK;
    const std::string arrayText = extractJsArray(page, "global.data = ");
    if (arrayText.empty()) return MP_ERR_PARSE;
    mj::Value songs;
    if (!mj::Parser(arrayText).parse(songs) || songs.type != mj::Value::Array)
        return MP_ERR_PARSE;

    out->count = 0;
    out->items = nullptr;
    if (songs.arr.empty()) return MP_OK;
    out->items = static_cast<mp_track_t *>(g_alloc.allocate(sizeof(mp_track_t) * songs.arr.size()));
    if (!out->items) return MP_ERR_INTERNAL;
    std::memset(out->items, 0, sizeof(mp_track_t) * songs.arr.size());

    for (size_t i = 0; i < songs.arr.size(); ++i) {
        const mj::Value &t = songs.arr[i];
        const std::string hash = t.stringValue("hash");
        fillTrack(out->items[i], hash,
                  t.stringValue("songname"), t.stringValue("singername"),
                  t.stringValue("album_name"), coverFromHash(hash),
                  secondsOf(t.get("duration")),
                  hash, valueString(t.get("album_id")));
        ++out->count;
    }
    return MP_OK;
}

// ------------------------------------------------------------------ search
static mp_result_t kgSearch(const char *keyword, int32_t page, mp_track_list_t *out) {
    if (!out || !keyword || !*keyword) return MP_ERR_INVALID_ARG;
    if (page < 1) page = 1;
    const std::string url =
        "http://iOScdn.kugou.com/api/v3/search/song?keyword=" + urlEncode(keyword) +
        "&page=" + std::to_string(page) +
        "&pagesize=30&showtype=10&plat=0&correct=1&api_ver=3&tag=0&version=9108";
    std::string body;
    if (!httpGet(url, kKgReferer, body)) {
        logMsg("kg: search request failed");
        return MP_ERR_NETWORK;
    }
    mj::Value root;
    if (!mj::Parser(body).parse(root)) {
        logMsg(("kg: search parse failed: " + body.substr(0, 120)).c_str());
        return MP_ERR_PARSE;
    }
    const mj::Value *data = root.get("data");
    const mj::Value *list = data ? data->get("info") : nullptr;
    if (!list || list->type != mj::Value::Array) return MP_ERR_PARSE;

    out->count = 0;
    out->items = nullptr;
    if (list->arr.empty()) return MP_OK;
    out->items = static_cast<mp_track_t *>(g_alloc.allocate(sizeof(mp_track_t) * list->arr.size()));
    if (!out->items) return MP_ERR_INTERNAL;
    std::memset(out->items, 0, sizeof(mp_track_t) * list->arr.size());

    for (size_t i = 0; i < list->arr.size(); ++i) {
        const mj::Value &t = list->arr[i];
        const std::string hash = t.stringValue("hash");
        fillTrack(out->items[i], hash,
                  t.stringValue("songname"), t.stringValue("singername"),
                  t.stringValue("album_name"), coverFromHash(hash),
                  secondsOf(t.get("duration")),
                  hash, valueString(t.get("album_id")));
        ++out->count;
    }
    return MP_OK;
}

// Chart: category "boards" (or empty) returns real Kugou leaderboards;
// a numeric rank id returns the tracks of that board. Ids from LXMusic
// src/renderer/utils/musicSdk/kg/leaderboard.js.
static mp_result_t kgGetChart(const char *category, int32_t page, mp_track_list_t *out) {
    if (!out) return MP_ERR_INVALID_ARG;
    std::string cat = category ? category : "";

    if (!cat.empty() && cat[0] >= '0' && cat[0] <= '9') {
        const std::string url =
            "http://mobilecdnbj.kugou.com/api/v3/rank/song?version=9108&ranktype=1"
            "&plat=0&pagesize=100&area_code=1&page=1&rankid=" + cat +
            "&with_res_tag=0&show_portrait_mv=1";
        std::string body;
        if (!httpGet(url, "https://www.kugou.com/", body)) return MP_ERR_NETWORK;
        mj::Value root;
        if (!mj::Parser(body).parse(root)) return MP_ERR_PARSE;
        const mj::Value *data = root.get("data");
        const mj::Value *list = data ? data->get("info") : nullptr;
        if (!list || list->type != mj::Value::Array) return MP_ERR_PARSE;

        out->count = 0;
        out->items = nullptr;
        if (list->arr.empty()) return MP_OK;
        out->items = static_cast<mp_track_t *>(g_alloc.allocate(sizeof(mp_track_t) * list->arr.size()));
        if (!out->items) return MP_ERR_INTERNAL;
        std::memset(out->items, 0, sizeof(mp_track_t) * list->arr.size());
        for (size_t i = 0; i < list->arr.size(); ++i) {
            const mj::Value &t = list->arr[i];
            const std::string artist = joinArrayStrings(t.get("authors"), "author_name", "、");
            fillTrack(out->items[i], valueString(t.get("audio_id")),
                      t.stringValue("songname"), artist,
                      t.stringValue("remark"), std::string(),
                      valueString(t.get("duration")),
                      t.stringValue("hash"), valueString(t.get("album_id")));
            ++out->count;
        }
        return MP_OK;
    }

    static const char *boards[][2] = {
        {"8888", "TOP500"}, {"6666", "飙升榜"}, {"59703", "蜂鸟流行音乐榜"},
        {"52144", "抖音热歌榜"}, {"52767", "快手热歌榜"}, {"24971", "DJ热歌榜"},
        {"23784", "网络红歌榜"}, {"44412", "说唱先锋榜"}, {"31308", "内地榜"},
        {"33160", "电音榜"}, {"31313", "香港地区榜"}, {"54848", "台湾地区榜"},
        {"31310", "欧美榜"}, {"31311", "韩国榜"}, {"31312", "日本榜"},
        {"49225", "80后热歌榜"}, {"33165", "粤语金曲榜"}, {"33163", "影视金曲榜"}
    };
    const size_t n = sizeof(boards) / sizeof(boards[0]);
    out->count = 0;
    out->items = static_cast<mp_track_t *>(g_alloc.allocate(sizeof(mp_track_t) * n));
    if (!out->items) return MP_ERR_INTERNAL;
    std::memset(out->items, 0, sizeof(mp_track_t) * n);
    for (size_t i = 0; i < n; ++i) {
        fillTrack(out->items[i], boards[i][0], boards[i][1],
                  "酷狗音乐", "排行榜", std::string(), std::string());
        ++out->count;
    }
    return MP_OK;
}

// ------------------------------------------------------------------ playback
static mp_result_t kgResolveUrl(const char *track_id, int32_t bitrate, mp_string_t *out) {
    if (!out || !track_id || !*track_id) return MP_ERR_INVALID_ARG;
    TrackMeta meta;
    auto it = g_meta.find(track_id);
    if (it != g_meta.end()) meta = it->second;
    const std::string hash = meta.extra1.empty() ? std::string(track_id) : meta.extra1;

    std::map<std::string, std::string> p;
    p["source"] = "kg";
    p["songmid"] = track_id;
    p["mainHash"] = hash;
    p["hash"] = hash;
    p["albumId"] = meta.extra2;
    p["name"] = meta.name;
    p["singer"] = meta.singer;
    const std::string url = backendResolve(p, bitrate, "kg");
    if (url.empty()) {
        logMsg("kg: no playable URL from backend");
        return MP_ERR_NETWORK;
    }
    *out = toMpString(url);
    return MP_OK;
}

// ------------------------------------------------------------------ lyrics
static mp_result_t kgGetLyrics(const char *track_id, mp_string_t *out) {
    if (!out || !track_id || !*track_id) return MP_ERR_INVALID_ARG;
    TrackMeta meta;
    auto it = g_meta.find(track_id);
    if (it != g_meta.end()) meta = it->second;
    const std::string hash = meta.extra1.empty() ? std::string(track_id) : meta.extra1;
    std::map<std::string, std::string> headers;
    headers["KG-RC"] = "1";
    headers["KG-THash"] = "expand_search_manager.cpp:852736169:451";
    headers["User-Agent"] = "KuGou2012-9020-ExpandSearchManager";

    const std::string searchUrl =
        "http://lyrics.kugou.com/search?ver=1&man=yes&client=pc&keyword=" +
        urlEncode(meta.name) + "&hash=" + urlEncode(hash) +
        "&timelength=" + urlEncode(meta.interval) + "&lrctxt=1";
    std::string body;
    if (!httpGetEx(searchUrl, kKgReferer, headers, body)) return MP_ERR_NETWORK;
    mj::Value root;
    if (!mj::Parser(body).parse(root)) return MP_ERR_PARSE;
    const mj::Value *candidates = root.get("candidates");
    if (!candidates || candidates->type != mj::Value::Array || candidates->arr.empty())
        return MP_ERR_PARSE;
    const mj::Value &c = candidates->arr[0];
    const std::string id = valueString(c.get("id"));
    const std::string key = c.stringValue("accesskey");
    if (id.empty() || key.empty()) return MP_ERR_PARSE;

    const std::string dlUrl =
        "http://lyrics.kugou.com/download?ver=1&client=pc&id=" + urlEncode(id) +
        "&accesskey=" + urlEncode(key) + "&fmt=lrc&charset=utf8";
    if (!httpGetEx(dlUrl, kKgReferer, headers, body)) return MP_ERR_NETWORK;
    mj::Value dl;
    if (!mj::Parser(body).parse(dl)) return MP_ERR_PARSE;
    std::string lrc = base64Decode(dl.stringValue("content"));
    if (lrc.empty()) return MP_ERR_PARSE;
    *out = toMpString("[by:ModernMusicPlayer/KugouPlugin]\n" + lrc);
    return MP_OK;
}

// ------------------------------------------------------------------ ABI
static mp_plugin_api_v2_t g_api{};

extern "C" {

__declspec(dllexport) uint32_t mp_plugin_abi_version(void) { return MP_PLUGIN_ABI_VERSION; }
__declspec(dllexport) const char *mp_plugin_id(void) { return "kugou"; }
__declspec(dllexport) const char *mp_plugin_name(void) { return "酷狗音乐音源"; }

__declspec(dllexport) mp_result_t mp_plugin_init(const mp_host_api_t *host) {
    if (!host || !host->allocator.allocate || !host->allocator.deallocate)
        return MP_ERR_INVALID_ARG;
    g_host = host;
    g_alloc = host->allocator;
    g_api.version = MP_API_VERSION_V2;
    g_api.get_chart = &kgGetChart;
    g_api.get_playlists = &kgGetPlaylists;
    g_api.get_playlist_tracks = &kgGetPlaylistTracksImpl;
    g_api.search = &kgSearch;
    g_api.resolve_url = &kgResolveUrl;
    g_api.get_lyrics = &kgGetLyrics;
    return MP_OK;
}

__declspec(dllexport) void mp_plugin_shutdown(void) { g_host = nullptr; }

__declspec(dllexport) const mp_plugin_api_v2_t *mp_plugin_get_api(void) { return &g_api; }

} // extern "C"
