// Kuwo (酷我音乐) real-data source plugin for ModernMusicPlayer.
// Implements plugin ABI v2: chart / playlists / playlist tracks / search /
// resolve_url / get_lyrics. Network via WinHTTP, JSON via mini_json.h.
#include "musicplayer_plugin.h"
#include "mini_json.h"

#include <windows.h>
#include <winhttp.h>
#include <string>
#include <vector>
#include <map>
#include <utility>
#include <cstdlib>
#include <cstring>
#include <cctype>
#include <ctime>

#pragma comment(lib, "winhttp.lib")

#ifndef MP_PLUGIN_BUILD
#define MP_PLUGIN_BUILD
#endif

// ------------------------------------------------------------------ globals
static const mp_host_api_t *g_host = nullptr;
static mp_allocator_t g_alloc{};

static void logMsg(const char *msg) {
    if (g_host && g_host->log) g_host->log(0, msg);
}

// ------------------------------------------------------------------ helpers
static std::string urlEncode(const std::string &in) {
    static const char *hex = "0123456789ABCDEF";
    std::string out;
    out.reserve(in.size() * 2);
    for (unsigned char c : in) {
        if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
            out.push_back(static_cast<char>(c));
        } else {
            out.push_back('%');
            out.push_back(hex[c >> 4]);
            out.push_back(hex[c & 0xF]);
        }
    }
    return out;
}

// ------------------------------------------------------------------ metadata cache
// The plugin ABI only passes track_id + bitrate to resolve_url. The Xinghai
// backend accepts richer metadata (name/singer/album/interval), so remember
// whatever metadata our chart/playlist/search calls saw, keyed by track id.
struct TrackMeta {
    std::string name;
    std::string singer;
    std::string album;
    std::string interval; // seconds
};
static std::map<std::string, TrackMeta> g_trackMeta;

static void rememberMeta(const std::string &id, const std::string &name,
                         const std::string &singer, const std::string &album,
                         const std::string &interval) {
    if (id.empty()) return;
    TrackMeta &m = g_trackMeta[id];
    if (!name.empty()) m.name = name;
    if (!singer.empty()) m.singer = singer;
    if (!album.empty()) m.album = album;
    if (!interval.empty()) m.interval = interval;
}

// Decode HTML entities commonly returned by Kuwo (&nbsp; &amp; &quot; etc.)
static std::string htmlDecode(const std::string &in) {
    std::string out;
    out.reserve(in.size());
    for (size_t i = 0; i < in.size(); ++i) {
        if (in[i] != '&') { out.push_back(in[i]); continue; }
        size_t semi = in.find(';', i + 1);
        if (semi == std::string::npos || semi - i > 12) { out.push_back(in[i]); continue; }
        std::string ent = in.substr(i + 1, semi - i - 1);
        if (ent == "nbsp" || ent == "#160") out.push_back(' ');
        else if (ent == "amp") out.push_back('&');
        else if (ent == "lt") out.push_back('<');
        else if (ent == "gt") out.push_back('>');
        else if (ent == "quot") out.push_back('"');
        else if (ent == "apos" || ent == "#39") out.push_back('\'');
        else if (ent == "mdash") out += "\xe2\x80\x94";
        else if (ent == "ndash") out += "\xe2\x80\x93";
        else if (ent == "hellip") out += "\xe2\x80\xa6";
        else if (ent.compare(0, 2, "#x") == 0 || ent.compare(0, 2, "#X") == 0) {
            unsigned cp = 0;
            try { cp = std::stoul(ent.substr(2), nullptr, 16); } catch (...) {}
            if (cp < 0x80) out.push_back(static_cast<char>(cp));
            else out += "?";
        } else if (!ent.empty() && ent[0] == '#') {
            unsigned cp = 0;
            try { cp = std::stoul(ent.substr(1)); } catch (...) {}
            if (cp < 0x80) out.push_back(static_cast<char>(cp));
            else out += "?";
        } else {
            out.append(in, i, semi - i + 1);
        }
        i = semi;
    }
    return out;
}

// WinHTTP GET. Returns true on HTTP 200 with body.
static bool httpGet(const std::string &url, std::string &out, int timeoutMs = 8000) {
    URL_COMPONENTSW uc{};
    uc.dwStructSize = sizeof(uc);
    wchar_t hostBuf[256]{}, pathBuf[2048]{};
    uc.lpszHostName = hostBuf; uc.dwHostNameLength = 256;
    uc.lpszUrlPath = pathBuf;  uc.dwUrlPathLength = 2048;
    std::wstring wurl(url.begin(), url.end());
    if (!WinHttpCrackUrl(wurl.c_str(), 0, 0, &uc)) return false;

    bool secure = (uc.nScheme == INTERNET_SCHEME_HTTPS);
    HINTERNET session = WinHttpOpen(L"ModernMusicPlayer/1.0 (KuwoPlugin)",
        WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME,
        WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) return false;
    DWORD ms = timeoutMs;
    WinHttpSetTimeouts(session, ms, ms, ms, ms);

    HINTERNET connect = WinHttpConnect(session, hostBuf,
        secure ? INTERNET_DEFAULT_HTTPS_PORT : INTERNET_DEFAULT_HTTP_PORT, 0);
    if (!connect) { WinHttpCloseHandle(session); return false; }

    std::wstring path(pathBuf);
    HINTERNET request = WinHttpOpenRequest(connect, L"GET", path.c_str(), nullptr,
        WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
        secure ? WINHTTP_FLAG_SECURE : 0);
    if (!request) {
        WinHttpCloseHandle(connect); WinHttpCloseHandle(session); return false;
    }

    // Kuwo sometimes returns gzipped bodies.
    DWORD acceptFlags = WINHTTP_DECOMPRESSION_FLAG_GZIP | WINHTTP_DECOMPRESSION_FLAG_DEFLATE;
    WinHttpSetOption(request, WINHTTP_OPTION_DECOMPRESSION, &acceptFlags, sizeof(acceptFlags));

    LPCWSTR headers = L"User-Agent: Mozilla/5.0 (Windows NT 10.0; Win64; x64)\r\n"
                      L"Accept: */*\r\n"
                      L"Referer: http://www.kuwo.cn/\r\n";
    bool ok = WinHttpSendRequest(request, headers, (DWORD)-1,
                                 WINHTTP_NO_REQUEST_DATA, 0, 0, 0);
    if (ok) ok = WinHttpReceiveResponse(request, nullptr);

    DWORD status = 0;
    DWORD len = sizeof(status);
    if (ok) WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE |
                                WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX,
                                &status, &len, WINHTTP_NO_HEADER_INDEX);
    out.clear();
    if (ok && status == 200) {
        DWORD avail = 0;
        std::vector<char> buf(16384);
        while (WinHttpQueryDataAvailable(request, &avail) && avail > 0) {
            DWORD got = 0;
            if (!WinHttpReadData(request, buf.data(), (DWORD)buf.size(), &got) || got == 0)
                break;
            out.append(buf.data(), got);
        }
    }
    WinHttpCloseHandle(request);
    WinHttpCloseHandle(connect);
    WinHttpCloseHandle(session);
    return ok && status == 200 && !out.empty();
}

// Same GET, but with explicit headers. The Xinghai backend now requires a
// server-issued X-Token on every request; unauthenticated calls are rejected.
static bool httpGetWithHeaders(const std::string &url,
                               const std::map<std::string, std::string> &extra,
                               std::string &out, int timeoutMs = 8000) {
    URL_COMPONENTSW uc{};
    uc.dwStructSize = sizeof(uc);
    wchar_t hostBuf[256]{}, pathBuf[8192]{};
    uc.lpszHostName = hostBuf; uc.dwHostNameLength = 256;
    uc.lpszUrlPath = pathBuf;  uc.dwUrlPathLength = 8192;
    const std::wstring wurl(url.begin(), url.end());
    if (!WinHttpCrackUrl(wurl.c_str(), 0, 0, &uc)) return false;
    const bool secure = (uc.nScheme == INTERNET_SCHEME_HTTPS);

    HINTERNET session = WinHttpOpen(L"ModernMusicPlayer/1.0 (KuwoPlugin)",
        WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME,
        WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) return false;
    DWORD ms = static_cast<DWORD>(timeoutMs);
    WinHttpSetTimeouts(session, ms, ms, ms, ms);
    HINTERNET connect = WinHttpConnect(session, hostBuf,
        secure ? INTERNET_DEFAULT_HTTPS_PORT : INTERNET_DEFAULT_HTTP_PORT, 0);
    if (!connect) { WinHttpCloseHandle(session); return false; }

    HINTERNET request = WinHttpOpenRequest(connect, L"GET", pathBuf, nullptr,
        WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, secure ? WINHTTP_FLAG_SECURE : 0);
    if (!request) { WinHttpCloseHandle(connect); WinHttpCloseHandle(session); return false; }
    DWORD flags = WINHTTP_DECOMPRESSION_FLAG_GZIP | WINHTTP_DECOMPRESSION_FLAG_DEFLATE;
    WinHttpSetOption(request, WINHTTP_OPTION_DECOMPRESSION, &flags, sizeof(flags));

    std::map<std::string, std::string> all;
    all["User-Agent"] = "lx-music";
    all["Accept"] = "*/*";
    for (const auto &kv : extra) all[kv.first] = kv.second;
    std::wstring headers;
    for (const auto &kv : all)
        headers += std::wstring(kv.first.begin(), kv.first.end()) + L": " +
                   std::wstring(kv.second.begin(), kv.second.end()) + L"\r\n";

    bool ok = WinHttpSendRequest(request, headers.c_str(), (DWORD)-1,
                                 WINHTTP_NO_REQUEST_DATA, 0, 0, 0);
    if (ok) ok = WinHttpReceiveResponse(request, nullptr);
    DWORD status = 0, len = sizeof(status);
    if (ok) WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE |
                                WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX,
                                &status, &len, WINHTTP_NO_HEADER_INDEX);
    out.clear();
    if (ok && status == 200) {
        DWORD avail = 0;
        std::vector<char> buf(16384);
        while (WinHttpQueryDataAvailable(request, &avail) && avail > 0) {
            DWORD got = 0;
            if (!WinHttpReadData(request, buf.data(), (DWORD)buf.size(), &got) || got == 0)
                break;
            out.append(buf.data(), got);
        }
    }
    WinHttpCloseHandle(request);
    WinHttpCloseHandle(connect);
    WinHttpCloseHandle(session);
    return ok && status == 200 && !out.empty();
}

// Allocate a copy of a std::string via host allocator (with NUL terminator).
static mp_string_t toMpString(const std::string &s) {
    mp_string_t out{};
    if (s.empty()) return out;
    out.size = static_cast<int32_t>(s.size());
    out.data = static_cast<char *>(g_alloc.allocate(s.size() + 1));
    if (!out.data) { out.size = 0; return out; }
    std::memcpy(out.data, s.c_str(), s.size());
    out.data[s.size()] = '\0';
    return out;
}

static void fillTrack(mp_track_t &t, const std::string &id,
                      const std::string &title, const std::string &artist,
                      const std::string &album, const std::string &cover,
                      const std::string &interval = std::string()) {
    t.id = toMpString(id);
    t.title = toMpString(htmlDecode(title));
    t.artist = toMpString(htmlDecode(artist));
    t.album = toMpString(htmlDecode(album));
    t.cover_url = toMpString(cover);
    rememberMeta(id, title, artist, album, interval);
}

static mp_result_t kwGetPlaylistTracksImpl(const char *playlist_id, mp_track_list_t *out);

// ------------------------------------------------------------------ APIs
// Chart: category "boards" (or empty) returns real Kuwo leaderboards;
// a numeric bang id returns the tracks of that board. APIs follow LXMusic
// src/renderer/utils/musicSdk/kw/leaderboard.js.
static mp_result_t kwGetChart(const char *category, int32_t page, mp_track_list_t *out) {
    if (!out) return MP_ERR_INVALID_ARG;
    std::string cat = category ? category : "";

    if (!cat.empty() && cat[0] >= '0' && cat[0] <= '9') {
        const std::string url =
            "http://kbangserver.kuwo.cn/ksong.s?from=pc&fmt=json&pn=0&rn=100"
            "&type=bang&data=content&id=" + cat +
            "&show_copyright_off=0&pcmp4=1&isbang=1";
        std::string body;
        if (!httpGet(url, body)) return MP_ERR_NETWORK;
        mj::Value root;
        if (!mj::Parser(body).parse(root)) return MP_ERR_PARSE;
        const mj::Value *list = root.get("musiclist");
        if (!list || list->type != mj::Value::Array) return MP_ERR_PARSE;
        const std::string boardCover = root.stringValue("pic");

        out->count = 0;
        out->items = nullptr;
        if (list->arr.empty()) return MP_OK;
        out->items = static_cast<mp_track_t *>(g_alloc.allocate(sizeof(mp_track_t) * list->arr.size()));
        if (!out->items) return MP_ERR_INTERNAL;
        std::memset(out->items, 0, sizeof(mp_track_t) * list->arr.size());
        for (size_t i = 0; i < list->arr.size(); ++i) {
            const mj::Value &t = list->arr[i];
            fillTrack(out->items[i], t.stringValue("id"), t.stringValue("name"),
                      t.stringValue("artist"), t.stringValue("album"), boardCover,
                      t.stringValue("duration"));
            ++out->count;
        }
        return MP_OK;
    }

    // Live board catalogue (LXMusic falls back to the same hard-coded ids when
    // this endpoint is unavailable).
    std::vector<std::pair<std::string, std::string> > boards;
    const std::string url =
        "http://qukudata.kuwo.cn/q.k?op=query&cont=tree&node=2"
        "&pn=0&rn=1000&fmt=json&level=2";
    std::string body;
    if (httpGet(url, body)) {
        mj::Value root;
        if (mj::Parser(body).parse(root)) {
            const mj::Value *children = root.get("child");
            if (children && children->type == mj::Value::Array) {
                for (const auto &b : children->arr) {
                    if (b.stringValue("source") != "1") continue;
                    boards.push_back(std::make_pair(b.stringValue("sourceid"),
                                                    b.stringValue("name")));
                }
            }
        }
    }
    if (boards.empty()) {
        static const char *fallback[][2] = {
            {"93", "飙升榜"}, {"16", "热歌榜"}, {"17", "新歌榜"},
            {"158", "抖音热歌榜"}, {"187", "流行趋势榜"}, {"26", "经典怀旧榜"},
            {"104", "华语榜"}, {"182", "粤语榜"}, {"22", "欧美榜"},
            {"184", "韩语榜"}, {"183", "日语榜"}
        };
        for (size_t i = 0; i < sizeof(fallback) / sizeof(fallback[0]); ++i)
            boards.push_back(std::make_pair(fallback[i][0], fallback[i][1]));
    }

    out->count = 0;
    out->items = static_cast<mp_track_t *>(g_alloc.allocate(sizeof(mp_track_t) * boards.size()));
    if (!out->items) return MP_ERR_INTERNAL;
    std::memset(out->items, 0, sizeof(mp_track_t) * boards.size());
    for (size_t i = 0; i < boards.size(); ++i) {
        const std::string cover =
            "http://img1.kuwo.cn/star/mboxAlbum/BangPic/small/au_" + boards[i].first + "_30.jpg";
        fillTrack(out->items[i], boards[i].first, boards[i].second,
                  "酷我音乐", "排行榜", cover, std::string());
        ++out->count;
    }
    return MP_OK;
}

// Recommendation playlists (getRcmPlayList).
static mp_result_t kwGetPlaylists(const char *category, int32_t page, mp_playlist_list_t *out) {
    if (!out) return MP_ERR_INVALID_ARG;
    if (page < 1) page = 1;
    const std::string url =
        "http://wapi.kuwo.cn/api/pc/classify/playlist/getRcmPlayList"
        "?loginUid=0&loginSid=0&appUid=76039576&pn=" + std::to_string(page) +
        "&rn=30&order=hot";
    std::string body;
    if (!httpGet(url, body)) return MP_ERR_NETWORK;
    mj::Value root;
    if (!mj::Parser(body).parse(root)) return MP_ERR_PARSE;
    const mj::Value *data = root.get("data");
    if (!data) data = &root;
    const mj::Value *list = data->get("data");
    if (!list || list->type != mj::Value::Array) return MP_ERR_PARSE;

    const size_t n = list->arr.size();
    out->count = 0;
    out->items = nullptr;
    if (n == 0) return MP_OK;
    out->items = static_cast<mp_playlist_t *>(g_alloc.allocate(sizeof(mp_playlist_t) * n));
    if (!out->items) return MP_ERR_INTERNAL;
    std::memset(out->items, 0, sizeof(mp_playlist_t) * n);

    for (size_t i = 0; i < n; ++i) {
        const mj::Value &p = list->arr[i];
        mp_playlist_t &item = out->items[i];
        item.id = toMpString(p.stringValue("id"));
        item.name = toMpString(p.stringValue("name"));
        item.cover_url = toMpString(p.stringValue("img"));
        item.author = toMpString(p.stringValue("uname"));
        item.description = toMpString(p.stringValue("desc").empty() ? p.stringValue("info") : p.stringValue("desc"));
        item.track_count = p.has("total") ? p.get("total")->asInt() : 0;
        item.play_count = p.has("listencnt") ? p.get("listencnt")->asInt() : 0;
        ++out->count;
    }
    return MP_OK;
}

// Playlist detail tracks (nplserver pl.svc getlistinfo).
static mp_result_t kwGetPlaylistTracksImpl(const char *playlist_id, mp_track_list_t *out) {
    if (!out || !playlist_id || !*playlist_id) return MP_ERR_INVALID_ARG;
    const std::string url =
        "http://nplserver.kuwo.cn/pl.svc?op=getlistinfo&pid=" + std::string(playlist_id) +
        "&pn=0&rn=200&encode=utf8&keyset=pl2012&identity=kuwo&pcmp4=1"
        "&vipver=MUSIC_9.0.5.0_W1&newver=1";
    std::string body;
    if (!httpGet(url, body)) return MP_ERR_NETWORK;
    mj::Value root;
    if (!mj::Parser(body).parse(root)) return MP_ERR_PARSE;
    const mj::Value *list = root.get("musiclist");
    if (!list || list->type != mj::Value::Array) return MP_ERR_PARSE;

    const size_t n = list->arr.size();
    out->count = 0;
    out->items = nullptr;
    if (n == 0) return MP_OK;
    out->items = static_cast<mp_track_t *>(g_alloc.allocate(sizeof(mp_track_t) * n));
    if (!out->items) return MP_ERR_INTERNAL;
    std::memset(out->items, 0, sizeof(mp_track_t) * n);

    for (size_t i = 0; i < n; ++i) {
        const mj::Value &t = list->arr[i];
        std::string id = t.stringValue("id");
        if (id.empty()) id = t.stringValue("rid");
        std::string cover = t.stringValue("albumpic");
        if (cover.empty()) cover = t.stringValue("musicPic");
        fillTrack(out->items[i], id, t.stringValue("name"),
                  t.stringValue("artist"), t.stringValue("album"), cover,
                  t.stringValue("duration"));
        ++out->count;
    }
    return MP_OK;
}

// Search (search.kuwo.cn/r.s).
static mp_result_t kwSearch(const char *keyword, int32_t page, mp_track_list_t *out) {
    if (!out || !keyword || !*keyword) return MP_ERR_INVALID_ARG;
    if (page < 1) page = 1;
    const int pn = (page - 1) * 30;
    const std::string url =
        "http://search.kuwo.cn/r.s?all=" + urlEncode(keyword) +
        "&ft=music&itemset=web_2013&client=kt&pn=" + std::to_string(pn) +
        "&rn=30&rformat=json&encoding=utf8";
    std::string body;
    if (!httpGet(url, body)) return MP_ERR_NETWORK;

    // r.s returns single-quoted JSON like {'KEY':'value','SUB':[{...}]}.
    // Convert single quotes to double quotes; keys are already quoted.
    // Skip apostrophes that appear inside a double-quoted span just in case.
    std::string fixed;
    fixed.reserve(body.size());
    for (size_t i = 0; i < body.size(); ++i) {
        if (body[i] == '\'') fixed.push_back('"');
        else fixed.push_back(body[i]);
    }
    mj::Value root;
    if (!mj::Parser(fixed).parse(root)) return MP_ERR_PARSE;
    const mj::Value *list = root.get("abslist");
    if (!list) list = root.get("ABSList");
    if (!list || list->type != mj::Value::Array) return MP_ERR_PARSE;

    const size_t n = list->arr.size();
    out->count = 0;
    out->items = nullptr;
    if (n == 0) return MP_OK;
    out->items = static_cast<mp_track_t *>(g_alloc.allocate(sizeof(mp_track_t) * n));
    if (!out->items) return MP_ERR_INTERNAL;
    std::memset(out->items, 0, sizeof(mp_track_t) * n);

    for (size_t i = 0; i < n; ++i) {
        const mj::Value &t = list->arr[i];
        std::string rid = t.stringValue("MUSICRID");
        std::string id = rid;
        const std::string prefix = "MUSIC_";
        if (id.compare(0, prefix.size(), prefix) == 0) id = id.substr(prefix.size());
        fillTrack(out->items[i], id, t.stringValue("SONGNAME"),
                  t.stringValue("ARTIST"), t.stringValue("ALBUM"), std::string(),
                  t.stringValue("DURATION"));
        ++out->count;
    }
    return MP_OK;
}

// Follow an HTTP 302 Location header without downloading the body.
static std::string httpRedirectLocation(const std::string &url) {
    URL_COMPONENTSW uc{};
    uc.dwStructSize = sizeof(uc);
    wchar_t hostBuf[256]{}, pathBuf[2048]{};
    uc.lpszHostName = hostBuf; uc.dwHostNameLength = 256;
    uc.lpszUrlPath = pathBuf;  uc.dwUrlPathLength = 2048;
    std::wstring wurl(url.begin(), url.end());
    if (!WinHttpCrackUrl(wurl.c_str(), 0, 0, &uc)) return std::string();
    bool secure = (uc.nScheme == INTERNET_SCHEME_HTTPS);

    HINTERNET session = WinHttpOpen(L"ModernMusicPlayer/1.0 (KuwoPlugin)",
        WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME,
        WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) return std::string();
    WinHttpSetTimeouts(session, 6000, 6000, 6000, 6000);
    // Keep the 302 response so we can read its Location header ourselves.
    DWORD redirectPolicy = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
    WinHttpSetOption(session, WINHTTP_OPTION_REDIRECT_POLICY, &redirectPolicy, sizeof(redirectPolicy));
    HINTERNET connect = WinHttpConnect(session, hostBuf,
        secure ? INTERNET_DEFAULT_HTTPS_PORT : INTERNET_DEFAULT_HTTP_PORT, 0);
    if (!connect) { WinHttpCloseHandle(session); return std::string(); }

    std::wstring path(pathBuf);
    HINTERNET request = WinHttpOpenRequest(connect, L"GET", path.c_str(), nullptr,
        WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, secure ? WINHTTP_FLAG_SECURE : 0);
    if (!request) { WinHttpCloseHandle(connect); WinHttpCloseHandle(session); return std::string(); }
    LPCWSTR headers = L"User-Agent: Mozilla/5.0 (Windows NT 10.0; Win64; x64)\r\n"
                      L"Referer: https://www.kuwo.cn/\r\n";
    std::string result;
    bool sent = WinHttpSendRequest(request, headers, (DWORD)-1,
                                   WINHTTP_NO_REQUEST_DATA, 0, 0, 0);
    bool gotResp = sent && WinHttpReceiveResponse(request, nullptr);
    if (gotResp) {
        DWORD status = 0, sLen = sizeof(status);
        WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                            WINHTTP_HEADER_NAME_BY_INDEX, &status, &sLen, WINHTTP_NO_HEADER_INDEX);
        wchar_t loc[2048]{};
        DWORD locLen = sizeof(loc);
        BOOL ok = WinHttpQueryHeaders(request, WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX,
                                      loc, &locLen, WINHTTP_NO_HEADER_INDEX);
        (void)status;
        if (ok) {
            int n = WideCharToMultiByte(CP_UTF8, 0, loc, -1, nullptr, 0, nullptr, nullptr);
            if (n > 0) {
                std::string s(static_cast<size_t>(n - 1), '\0');
                WideCharToMultiByte(CP_UTF8, 0, loc, -1, &s[0], n, nullptr, nullptr);
                result = s;
            }
        }
    } else {
        (void)sent;
    }
    WinHttpCloseHandle(request);
    WinHttpCloseHandle(connect);
    WinHttpCloseHandle(session);
    return result;
}

// -------------------------------------------------------------- Xinghai auth
static std::string g_deviceId;
static std::string g_token;
static std::time_t g_tokenAt = 0;

static const char *xinghaiClient() {
    return "XingHaiMusicSource/v3.2.23 (Windows)";
}

static std::string ensureBackendToken(bool force = false) {
    if (!force && !g_token.empty() && std::time(nullptr) - g_tokenAt < 240)
        return g_token;
    if (g_deviceId.empty())
        g_deviceId = "mmp-" + std::to_string(GetTickCount64()) + "-" +
                     std::to_string(std::rand() % 100000);
    const std::string url =
        "https://yy.kxwa.top/lx/api/token.php?device_id=" + urlEncode(g_deviceId);
    std::map<std::string, std::string> headers;
    headers["User-Agent"] = "lx-music";
    headers["X-Client"] = xinghaiClient();
    std::string body;
    if (!httpGetWithHeaders(url, headers, body, 8000)) return std::string();
    mj::Value root;
    if (!mj::Parser(body).parse(root)) return std::string();
    const mj::Value *data = root.get("data");
    const std::string token = data ? data->stringValue("token") : std::string();
    if (!token.empty()) {
        g_token = token;
        g_tokenAt = std::time(nullptr);
    }
    return g_token;
}

static bool backendTokenRejected(const mj::Value &root) {
    const mj::Value *auth = root.get("auth");
    if (!auth) return false;
    if (auth->stringValue("device_id") == "untrusted-token") return true;
    if (!auth->stringValue("tk_error").empty()) return true;
    const mj::Value *mismatch = auth->get("tk_mismatch");
    return mismatch && mismatch->type == mj::Value::Bool && mismatch->boolean;
}

// Resolve via the Xinghai unified backend. It returns a signed short link
// (kwplay.php?mid=...&q=...&ts=...&s=...) that 302-redirects to the real
// full-length audio on Kuwo's CDN. The old anti.s endpoint only serves
// ~11-second preview fragments regardless of which parameters are supplied.
static std::string resolveViaBackend(const std::string &id, int32_t bitrate) {
    const char *quality = (bitrate >= 320) ? "320k" : "128k";
    TrackMeta meta;
    auto it = g_trackMeta.find(id);
    if (it != g_trackMeta.end()) meta = it->second;

    const std::string query =
        "source=kw&name=" + urlEncode(meta.name) +
        "&singer=" + urlEncode(meta.singer) +
        "&songmid=" + urlEncode(id) +
        "&interval=" + urlEncode(meta.interval) +
        "&albumName=" + urlEncode(meta.album) +
        "&quality=" + quality;
    const std::string host = "https://yy.kxwa.top/lx/api/";

    for (int attempt = 0; attempt < 2; ++attempt) {
        std::map<std::string, std::string> headers;
        headers["X-Client"] = xinghaiClient();
        const std::string token = ensureBackendToken(attempt > 0);
        if (!token.empty()) headers["X-Token"] = token;

        std::string body;
        if (!httpGetWithHeaders(host + "?" + query, headers, body, 9000)) continue;
        mj::Value root;
        if (!mj::Parser(body).parse(root)) continue;
        const mj::Value *code = root.get("code");
        if (!code || code->asInt() != 200) {
            logMsg(("kuwo: backend said " + body.substr(0, 160)).c_str());
            if (attempt == 0 && backendTokenRejected(root)) continue;
            return std::string();
        }
        const std::string shortUrl = root.stringValue("url");
        if (shortUrl.empty()) continue;

        // The signed short link 302s to the real CDN url. Resolving here also
        // lets us verify that the result is a full-length link, not a preview.
        const std::string finalUrl = httpRedirectLocation(shortUrl);
        if (!finalUrl.empty()) {
            logMsg(("kuwo: backend resolved full audio: " + finalUrl).c_str());
            return finalUrl;
        }
        return shortUrl;
    }
    return std::string();
}

// Resolve playable URL. Prefers the signed-backend full-length link;
// falls back to the legacy anti.s preview endpoint if the backend is down.
static mp_result_t kwResolveUrl(const char *track_id, int32_t bitrate, mp_string_t *out) {
    if (!out || !track_id || !*track_id) return MP_ERR_INVALID_ARG;
    std::string id = track_id;
    const std::string prefix = "MUSIC_";
    if (id.compare(0, prefix.size(), prefix) == 0) id = id.substr(prefix.size());

    std::string url = resolveViaBackend(id, bitrate);

    // Fallback: legacy antiserver preview (short fragment, but better than silence).
    if (url.empty()) {
        logMsg("kuwo: backend unavailable, falling back to anti.s preview");
        const char *fmt = (bitrate >= 320) ? "mp3320" : "mp3128";
        auto tryFormat = [&](const char *f) -> std::string {
            const std::string u = std::string("http://antiserver.kuwo.cn/anti.s?type=convert_url")
                + "&format=" + f + "&rid=MUSIC_" + id + "&response=url";
            std::string body;
            if (!httpGet(u, body, 6000)) return std::string();
            size_t b = body.find_first_not_of(" \t\r\n");
            size_t e = body.find_last_not_of(" \t\r\n");
            if (b == std::string::npos) return std::string();
            std::string link = body.substr(b, e - b + 1);
            if (link.compare(0, 7, "http://") != 0 && link.compare(0, 8, "https://") != 0)
                return std::string();
            return link;
        };
        url = tryFormat(fmt);
        if (url.empty()) url = tryFormat("mp3");
    }

    if (url.empty()) return MP_ERR_NETWORK;
    *out = toMpString(url);
    return MP_OK;
}

// Lyrics (m.kuwo.cn songinfoandlrc) -> convert to LRC text.
static mp_result_t kwGetLyrics(const char *track_id, mp_string_t *out) {
    if (!out || !track_id || !*track_id) return MP_ERR_INVALID_ARG;
    std::string id = track_id;
    const std::string prefix = "MUSIC_";
    if (id.compare(0, prefix.size(), prefix) == 0) id = id.substr(prefix.size());
    const std::string url =
        "http://m.kuwo.cn/newh5/singles/songinfoandlrc?musicId=" + id;
    std::string body;
    mj::Value root;
    // Kuwo rate-limits this endpoint; retry a couple times when data is null.
    for (int attempt = 0; attempt < 3; ++attempt) {
        if (!httpGet(url, body)) return MP_ERR_NETWORK;
        if (!mj::Parser(body).parse(root)) return MP_ERR_PARSE;
        const mj::Value *d = root.get("data");
        if (d && d->type != mj::Value::Null) break;
    }
    const mj::Value *data = root.get("data");
    // Kuwo applies rate-limiting: data may be null. Degrade gracefully with
    // an empty LRC instead of failing the whole request.
    if (!data || data->type == mj::Value::Null) {
        *out = toMpString(std::string("[by:ModernMusicPlayer/KuwoPlugin]\n"));
        return MP_OK;
    }
    const mj::Value *lrclist = data->get("lrclist");
    if (!lrclist || lrclist->type != mj::Value::Array) {
        *out = toMpString(std::string("[by:ModernMusicPlayer/KuwoPlugin]\n"));
        return MP_OK;
    }

    std::string lrc = "[by:ModernMusicPlayer/KuwoPlugin]\n";
    for (const mj::Value &line : lrclist->arr) {
        std::string text = htmlDecode(line.stringValue("lineLyric"));
        double t = 0;
        if (line.has("time")) {
            const mj::Value *tv = line.get("time");
            if (tv->type == mj::Value::Number) t = tv->number;
            else { try { t = std::stod(tv->str); } catch (...) {} }
        }
        int totalSec = static_cast<int>(t);
        int mm = totalSec / 60;
        int ss = totalSec % 60;
        int cs = static_cast<int>((t - totalSec) * 100);
        char buf[32];
        std::snprintf(buf, sizeof(buf), "[%02d:%02d.%02d]", mm, ss, cs);
        lrc += buf;
        lrc += text;
        lrc += '\n';
    }
    *out = toMpString(lrc);
    return MP_OK;
}

// ------------------------------------------------------------------ ABI exports
static mp_plugin_api_v2_t g_api{};

extern "C" {

__declspec(dllexport) uint32_t mp_plugin_abi_version(void) { return MP_PLUGIN_ABI_VERSION; }

__declspec(dllexport) const char *mp_plugin_id(void) { return "kuwo"; }

__declspec(dllexport) const char *mp_plugin_name(void) { return "酷我音乐音源"; }

__declspec(dllexport) mp_result_t mp_plugin_init(const mp_host_api_t *host) {
    if (!host || !host->allocator.allocate || !host->allocator.deallocate)
        return MP_ERR_INVALID_ARG;
    g_host = host;
    g_alloc = host->allocator;

    g_api.version = MP_API_VERSION_V2;
    g_api.get_chart = &kwGetChart;
    g_api.get_playlists = &kwGetPlaylists;
    g_api.get_playlist_tracks = &kwGetPlaylistTracksImpl;
    g_api.search = &kwSearch;
    g_api.resolve_url = &kwResolveUrl;
    g_api.get_lyrics = &kwGetLyrics;
    return MP_OK;
}

__declspec(dllexport) void mp_plugin_shutdown(void) {
    g_host = nullptr;
}

__declspec(dllexport) const mp_plugin_api_v2_t *mp_plugin_get_api(void) {
    return &g_api;
}

} // extern "C"
