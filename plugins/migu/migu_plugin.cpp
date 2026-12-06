// Migu Music (咪咕音乐) real-data source plugin, ABI v2.
//   - playlists / detail / search / lyrics: migu.cn web + mobile APIs
//   - playable URL: Xinghai unified backend source=mg
#include "plugin_common.h"
#include <chrono>

#ifndef MP_PLUGIN_BUILD
#define MP_PLUGIN_BUILD
#endif

static const char *kMgReferer = "https://m.music.migu.cn/";
static const char *kMgDeviceId = "963B7AA0D21511ED807EE5846EC87D20";

static std::string mgCover(const std::string &raw) {
    if (raw.empty()) return std::string();
    if (raw.compare(0, 4, "http") == 0) return raw;
    return "http://d.musicapp.migu.cn" + raw;
}

static void collectMgPlaylists(const mj::Value *node, mp_playlist_list_t *out, int &limit) {
    if (!node || limit <= 0) return;
    if (node->type == mj::Value::Array) {
        for (const auto &item : node->arr) {
            if (limit <= 0) break;
            collectMgPlaylists(&item, out, limit);
        }
        return;
    }
    if (node->type != mj::Value::Object) return;
    const mj::Value *children = node->get("contents");
    if (children && children->type == mj::Value::Array) {
        collectMgPlaylists(children, out, limit);
        return;
    }
    if (node->stringValue("resType") != "2021") return;

    mp_playlist_t &item = out->items[out->count];
    item.id = toMpString(node->stringValue("resId"));
    item.name = toMpString(htmlDecode(node->stringValue("txt")));
    item.cover_url = toMpString(mgCover(node->stringValue("img")));
    item.author = toMpString(htmlDecode(node->stringValue("txt2")));
    item.description = toMpString(htmlDecode(node->stringValue("txt2")));
    item.track_count = 0;
    item.play_count = 0;
    ++out->count;
    --limit;
}

// ------------------------------------------------------------------ playlists
static mp_result_t mgGetPlaylists(const char *, int32_t page, mp_playlist_list_t *out) {
    if (!out) return MP_ERR_INVALID_ARG;
    if (page < 1) page = 1;
    const std::string url =
        "https://app.c.nf.migu.cn/pc/bmw/page-data/playlist-square-recommend/v1.0"
        "?templateVersion=2&pageNo=" + std::to_string(page);
    std::string body;
    if (!httpGet(url, kMgReferer, body)) return MP_ERR_NETWORK;
    mj::Value root;
    if (!mj::Parser(body).parse(root)) return MP_ERR_PARSE;
    const mj::Value *data = root.get("data");
    const mj::Value *contents = data ? data->get("contents") : nullptr;
    if (!contents || contents->type != mj::Value::Array) return MP_ERR_PARSE;

    out->count = 0;
    out->items = static_cast<mp_playlist_t *>(g_alloc.allocate(sizeof(mp_playlist_t) * 30));
    if (!out->items) return MP_ERR_INTERNAL;
    std::memset(out->items, 0, sizeof(mp_playlist_t) * 30);
    int limit = 30;
    collectMgPlaylists(contents, out, limit);
    if (out->count == 0) {
        g_alloc.deallocate(out->items);
        out->items = nullptr;
    }
    return MP_OK;
}

// ------------------------------------------------------------------ detail
static mp_result_t mgGetPlaylistTracksImpl(const char *playlist_id, mp_track_list_t *out) {
    if (!out || !playlist_id || !*playlist_id || !std::isdigit((unsigned char)playlist_id[0]))
        return MP_ERR_INVALID_ARG;
    const std::string url =
        "https://app.c.nf.migu.cn/MIGUM3.0/resource/playlist/song/v2.0?pageNo=1"
        "&pageSize=100&playlistId=" + urlEncode(playlist_id);
    std::string body;
    if (!httpGet(url, kMgReferer, body)) return MP_ERR_NETWORK;
    mj::Value root;
    if (!mj::Parser(body).parse(root)) return MP_ERR_PARSE;
    const mj::Value *data = root.get("data");
    const mj::Value *songs = data ? data->get("songList") : nullptr;
    if (!songs || songs->type != mj::Value::Array) return MP_ERR_PARSE;

    out->count = 0;
    out->items = nullptr;
    if (songs->arr.empty()) return MP_OK;
    out->items = static_cast<mp_track_t *>(g_alloc.allocate(sizeof(mp_track_t) * songs->arr.size()));
    if (!out->items) return MP_ERR_INTERNAL;
    std::memset(out->items, 0, sizeof(mp_track_t) * songs->arr.size());

    for (size_t i = 0; i < songs->arr.size(); ++i) {
        const mj::Value &t = songs->arr[i];
        fillTrack(out->items[i], valueString(t.get("songId")),
                  t.stringValue("songName"), joinArrayStrings(t.get("singerList"), "name"),
                  t.stringValue("album"), mgCover(t.stringValue("img3")),
                  valueString(t.get("duration")),
                  t.stringValue("lrcUrl"), valueString(t.get("copyrightId")));
        ++out->count;
    }
    return MP_OK;
}

// ------------------------------------------------------------------ search
static mp_result_t mgSearch(const char *keyword, int32_t page, mp_track_list_t *out) {
    if (!out || !keyword || !*keyword) return MP_ERR_INVALID_ARG;
    if (page < 1) page = 1;
    const long long now = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
    const std::string timeStr = std::to_string(now);
    const std::string sign = md5Hex(std::string(keyword) +
        "6cdc72a439cef99a3418d2a78aa28c73" +
        "yyapp2d16148780a1dcc7408e06336b98cfd50" +
        kMgDeviceId + timeStr);

    const std::string url =
        "https://jadeite.migu.cn/music_search/v3/search/searchAll"
        "?isCorrect=0&isCopyright=1"
        "&searchSwitch=%7B%22song%22%3A1%2C%22album%22%3A0%2C%22singer%22%3A0%2C"
        "%22tagSong%22%3A1%2C%22mvSong%22%3A0%2C%22bestShow%22%3A1%2C"
        "%22songlist%22%3A0%2C%22lyricSong%22%3A0%7D"
        "&pageSize=30&text=" + urlEncode(keyword) +
        "&pageNo=" + std::to_string(page) + "&sort=0&sid=USS";
    std::map<std::string, std::string> headers;
    headers["uiVersion"] = "A_music_3.6.1";
    headers["deviceId"] = kMgDeviceId;
    headers["timestamp"] = timeStr;
    headers["sign"] = sign;
    headers["channel"] = "0146921";
    headers["User-Agent"] =
        "Mozilla/5.0 (Linux; U; Android 11.0.0; zh-cn; MI 11 Build/OPR1.170623.032) "
        "AppleWebKit/534.30 (KHTML, like Gecko) Version/4.0 Mobile Safari/534.30";
    std::string body;
    if (!httpGetEx(url, kMgReferer, headers, body)) {
        logMsg("mg: search request failed");
        return MP_ERR_NETWORK;
    }
    mj::Value root;
    if (!mj::Parser(body).parse(root)) {
        logMsg(("mg: search parse failed: " + body.substr(0, 120)).c_str());
        return MP_ERR_PARSE;
    }
    if (root.stringValue("code") != "000000") {
        logMsg(("mg: search returned " + body.substr(0, 120)).c_str());
        return MP_ERR_PARSE;
    }
    const mj::Value *result = root.get("songResultData");
    const mj::Value *groups = result ? result->get("resultList") : nullptr;
    if (!groups || groups->type != mj::Value::Array) return MP_ERR_PARSE;

    std::vector<const mj::Value *> tracks;
    for (const auto &group : groups->arr) {
        if (group.type != mj::Value::Array) continue;
        for (const auto &item : group.arr) tracks.push_back(&item);
    }
    out->count = 0;
    out->items = nullptr;
    if (tracks.empty()) return MP_OK;
    out->items = static_cast<mp_track_t *>(g_alloc.allocate(sizeof(mp_track_t) * tracks.size()));
    if (!out->items) return MP_ERR_INTERNAL;
    std::memset(out->items, 0, sizeof(mp_track_t) * tracks.size());

    for (size_t i = 0; i < tracks.size(); ++i) {
        const mj::Value &t = *tracks[i];
        fillTrack(out->items[i], valueString(t.get("songId")),
                  t.stringValue("name"), joinArrayStrings(t.get("singerList"), "name"),
                  t.stringValue("album"), mgCover(t.stringValue("img3")),
                  valueString(t.get("duration")),
                  t.stringValue("lrcUrl"), valueString(t.get("copyrightId")));
        ++out->count;
    }
    return MP_OK;
}

// Chart: category "boards" (or empty) returns real Migu leaderboards;
// a numeric column id returns the tracks of that board. Ids from LXMusic
// src/renderer/utils/musicSdk/mg/leaderboard.js.
static mp_result_t mgGetChart(const char *category, int32_t page, mp_track_list_t *out) {
    if (!out) return MP_ERR_INVALID_ARG;
    std::string cat = category ? category : "";

    if (!cat.empty() && cat[0] >= '0' && cat[0] <= '9') {
        const std::string url =
            "https://app.c.nf.migu.cn/MIGUM2.0/v1.0/content/querycontentbyId.do"
            "?columnId=" + cat + "&needAll=0";
        std::string body;
        if (!httpGet(url, kMgReferer, body)) return MP_ERR_NETWORK;
        mj::Value root;
        if (!mj::Parser(body).parse(root)) return MP_ERR_PARSE;
        if (root.stringValue("code") != "000000") return MP_ERR_PARSE;
        const mj::Value *column = root.get("columnInfo");
        const mj::Value *list = column ? column->get("contents") : nullptr;
        if (!list || list->type != mj::Value::Array) return MP_ERR_PARSE;

        std::vector<const mj::Value *> tracks;
        for (const auto &entry : list->arr) {
            const mj::Value *obj = entry.get("objectInfo");
            if (obj) tracks.push_back(obj);
        }
        out->count = 0;
        out->items = nullptr;
        if (tracks.empty()) return MP_OK;
        out->items = static_cast<mp_track_t *>(g_alloc.allocate(sizeof(mp_track_t) * tracks.size()));
        if (!out->items) return MP_ERR_INTERNAL;
        std::memset(out->items, 0, sizeof(mp_track_t) * tracks.size());
        for (size_t i = 0; i < tracks.size(); ++i) {
            const mj::Value &t = *tracks[i];
            std::string artist = t.stringValue("singer");
            if (artist.empty()) artist = joinArrayStrings(t.get("singerList"), "name");
            std::string cover = mgCover(t.stringValue("img3"));
            if (cover.empty()) {
                const mj::Value *imgs = t.get("albumImgs");
                if (imgs && imgs->type == mj::Value::Array && !imgs->arr.empty()) {
                    const mj::Value *first = &imgs->arr[0];
                    cover = mgCover(first->type == mj::Value::String ? first->str
                                                                    : first->stringValue("imgUrl"));
                }
            }
            fillTrack(out->items[i], valueString(t.get("songId")),
                      t.stringValue("songName"), artist, t.stringValue("album"),
                      cover, valueString(t.get("duration")),
                      t.stringValue("lrcUrl"), valueString(t.get("copyrightId")));
            ++out->count;
        }
        return MP_OK;
    }

    static const char *boards[][2] = {
        {"27553319", "尖叫新歌榜"}, {"27186466", "尖叫热歌榜"},
        {"27553408", "尖叫原创榜"}, {"75959118", "音乐风向榜"},
        {"76557036", "彩铃分贝榜"}, {"76557745", "会员臻爱榜"},
        {"23189800", "港台榜"}, {"23189399", "内地榜"},
        {"19190036", "欧美榜"}, {"83176390", "国风金曲榜"}
    };
    const size_t n = sizeof(boards) / sizeof(boards[0]);
    out->count = 0;
    out->items = static_cast<mp_track_t *>(g_alloc.allocate(sizeof(mp_track_t) * n));
    if (!out->items) return MP_ERR_INTERNAL;
    std::memset(out->items, 0, sizeof(mp_track_t) * n);
    for (size_t i = 0; i < n; ++i) {
        fillTrack(out->items[i], boards[i][0], boards[i][1],
                  "咪咕音乐", "排行榜", std::string(), std::string());
        ++out->count;
    }
    return MP_OK;
}

// ------------------------------------------------------------------ playback
static mp_result_t mgResolveUrl(const char *track_id, int32_t bitrate, mp_string_t *out) {
    if (!out || !track_id || !*track_id) return MP_ERR_INVALID_ARG;
    const std::string url = backendResolveMeta("mg", track_id, bitrate, "mg");
    if (url.empty()) {
        logMsg("mg: no playable URL from backend");
        return MP_ERR_NETWORK;
    }
    *out = toMpString(url);
    return MP_OK;
}

// ------------------------------------------------------------------ lyrics
static mp_result_t mgGetLyrics(const char *track_id, mp_string_t *out) {
    if (!out || !track_id || !*track_id) return MP_ERR_INVALID_ARG;
    auto it = g_meta.find(track_id);
    if (it == g_meta.end() || it->second.extra1.empty())
        return MP_ERR_INVALID_ARG;
    std::string body;
    if (!httpGet(it->second.extra1, kMgReferer, body)) return MP_ERR_NETWORK;
    // Some Migu sources prefix the LRC with a small binary header.
    const size_t bracket = body.find('[');
    if (bracket != std::string::npos && bracket > 0) body.erase(0, bracket);
    if (body.empty()) return MP_ERR_PARSE;
    *out = toMpString("[by:ModernMusicPlayer/MiguPlugin]\n" + body);
    return MP_OK;
}

// ------------------------------------------------------------------ ABI
static mp_plugin_api_v2_t g_api{};

extern "C" {

__declspec(dllexport) uint32_t mp_plugin_abi_version(void) { return MP_PLUGIN_ABI_VERSION; }
__declspec(dllexport) const char *mp_plugin_id(void) { return "migu"; }
__declspec(dllexport) const char *mp_plugin_name(void) { return "咪咕音乐音源"; }

__declspec(dllexport) mp_result_t mp_plugin_init(const mp_host_api_t *host) {
    if (!host || !host->allocator.allocate || !host->allocator.deallocate)
        return MP_ERR_INVALID_ARG;
    g_host = host;
    g_alloc = host->allocator;
    g_api.version = MP_API_VERSION_V2;
    g_api.get_chart = &mgGetChart;
    g_api.get_playlists = &mgGetPlaylists;
    g_api.get_playlist_tracks = &mgGetPlaylistTracksImpl;
    g_api.search = &mgSearch;
    g_api.resolve_url = &mgResolveUrl;
    g_api.get_lyrics = &mgGetLyrics;
    return MP_OK;
}

__declspec(dllexport) void mp_plugin_shutdown(void) { g_host = nullptr; }

__declspec(dllexport) const mp_plugin_api_v2_t *mp_plugin_get_api(void) { return &g_api; }

} // extern "C"
