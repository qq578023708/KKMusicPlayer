// QQ Music (QQ音乐) real-data source plugin for ModernMusicPlayer.
// ABI v2: chart / playlists / playlist tracks / search / resolve_url / get_lyrics.
// Network logic follows LXMusic's tx source and XinghaiMusicSource QQ section:
//   - playlists / detail / search / lyrics: official y.qq.com endpoints
//   - playable URL: Xinghai backend source=qq, with QQ VKEY fallback
// JSON helper is shared from the Kuwo plugin (same plugin ABI project).
#include "musicplayer_plugin.h"
#include "mini_json.h"

#include <windows.h>
#include <winhttp.h>
#include <string>
#include <vector>
#include <map>
#include <cstdlib>
#include <cstring>
#include <cctype>
#include <ctime>
#include <cmath>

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
static std::wstring toWide(const std::string &s) {
    if (s.empty()) return std::wstring();
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
    if (n <= 0) return std::wstring();
    std::wstring w(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &w[0], n);
    return w;
}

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

static std::string valueString(const mj::Value *v) {
    if (!v) return std::string();
    if (v->type == mj::Value::String) return v->str;
    if (v->type == mj::Value::Number) {
        if (std::fabs(v->number - std::floor(v->number)) < 1e-9)
            return std::to_string(static_cast<long long>(v->number));
        return std::to_string(v->number);
    }
    return std::string();
}

static std::string firstArrayString(const mj::Value *arr, const char *key) {
    if (!arr || arr->type != mj::Value::Array || arr->arr.empty()) return std::string();
    return arr->arr[0].stringValue(key);
}

// QQ descriptions contain &amp; / &nbsp; and literal <br> tags.
static std::string htmlDecode(const std::string &in) {
    std::string s = in;
    const char *tags[] = { "<br/>", "<BR/>", "<br>", "<BR>" };
    for (const char *tag : tags) {
        size_t p = 0;
        while ((p = s.find(tag, p)) != std::string::npos) {
            s.replace(p, std::strlen(tag), "\n");
            p += 1;
        }
    }
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] != '&') { out.push_back(s[i]); continue; }
        size_t semi = s.find(';', i + 1);
        if (semi == std::string::npos || semi - i > 12) { out.push_back(s[i]); continue; }
        std::string ent = s.substr(i + 1, semi - i - 1);
        if (ent == "nbsp" || ent == "#160") out.push_back(' ');
        else if (ent == "amp") out.push_back('&');
        else if (ent == "lt") out.push_back('<');
        else if (ent == "gt") out.push_back('>');
        else if (ent == "quot") out.push_back('"');
        else if (ent == "apos" || ent == "#39") out.push_back('\'');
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
            out.append(s, i, semi - i + 1);
        }
        i = semi;
    }
    return out;
}

static std::string base64Decode(const std::string &in) {
    static const char *tbl =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    int val[256];
    std::memset(val, -1, sizeof(val));
    for (int i = 0; i < 64; ++i) val[static_cast<unsigned char>(tbl[i])] = i;

    std::string out;
    int acc = 0, bits = 0;
    for (unsigned char c : in) {
        if (c == '=') break;
        int v = val[c];
        if (v < 0) continue; // skip CR/LF/whitespace
        acc = (acc << 6) | v;
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out.push_back(static_cast<char>((acc >> bits) & 0xFF));
        }
    }
    return out;
}

// WinHTTP GET with custom headers. QQ endpoints require different Referer
// values, and the Xinghai backend requires X-Token / X-Client.
static bool httpGetEx(const std::string &url,
                      const std::string &referer,
                      const std::map<std::string, std::string> &extraHeaders,
                      std::string &out,
                      int timeoutMs = 8000) {
    URL_COMPONENTSW uc{};
    uc.dwStructSize = sizeof(uc);
    wchar_t hostBuf[256]{}, pathBuf[4096]{};
    uc.lpszHostName = hostBuf; uc.dwHostNameLength = 256;
    uc.lpszUrlPath = pathBuf;  uc.dwUrlPathLength = 4096;
    std::wstring wurl = toWide(url);
    if (!WinHttpCrackUrl(wurl.c_str(), 0, 0, &uc)) return false;

    bool secure = (uc.nScheme == INTERNET_SCHEME_HTTPS);
    HINTERNET session = WinHttpOpen(L"ModernMusicPlayer/1.0 (QQPlugin)",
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

    DWORD flags = WINHTTP_DECOMPRESSION_FLAG_GZIP | WINHTTP_DECOMPRESSION_FLAG_DEFLATE;
    WinHttpSetOption(request, WINHTTP_OPTION_DECOMPRESSION, &flags, sizeof(flags));

    std::map<std::string, std::string> allHeaders;
    allHeaders["User-Agent"] = "Mozilla/5.0 (Windows NT 10.0; Win64; x64)";
    allHeaders["Accept"] = "*/*";
    if (!referer.empty()) allHeaders["Referer"] = referer;
    for (const auto &kv : extraHeaders) allHeaders[kv.first] = kv.second;
    std::wstring headers;
    for (const auto &kv : allHeaders)
        headers += toWide(kv.first) + L": " + toWide(kv.second) + L"\r\n";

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

static bool httpGet(const std::string &url, const std::string &referer, std::string &out) {
    static const std::map<std::string, std::string> none;
    return httpGetEx(url, referer, none, out);
}

// Follow a 302 Location header without downloading the body (signed short link).
static std::string httpRedirectLocation(const std::string &url) {
    URL_COMPONENTSW uc{};
    uc.dwStructSize = sizeof(uc);
    wchar_t hostBuf[256]{}, pathBuf[4096]{};
    uc.lpszHostName = hostBuf; uc.dwHostNameLength = 256;
    uc.lpszUrlPath = pathBuf;  uc.dwUrlPathLength = 4096;
    std::wstring wurl = toWide(url);
    if (!WinHttpCrackUrl(wurl.c_str(), 0, 0, &uc)) return std::string();
    bool secure = (uc.nScheme == INTERNET_SCHEME_HTTPS);

    HINTERNET session = WinHttpOpen(L"ModernMusicPlayer/1.0 (QQPlugin)",
        WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME,
        WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) return std::string();
    WinHttpSetTimeouts(session, 6000, 6000, 6000, 6000);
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
                      L"Referer: https://y.qq.com/\r\n";
    bool sent = WinHttpSendRequest(request, headers, (DWORD)-1,
                                   WINHTTP_NO_REQUEST_DATA, 0, 0, 0);
    bool gotResp = sent && WinHttpReceiveResponse(request, nullptr);
    std::string result;
    if (gotResp) {
        wchar_t loc[2048]{};
        DWORD locLen = sizeof(loc);
        if (WinHttpQueryHeaders(request, WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX,
                                loc, &locLen, WINHTTP_NO_HEADER_INDEX)) {
            int n = WideCharToMultiByte(CP_UTF8, 0, loc, -1, nullptr, 0, nullptr, nullptr);
            if (n > 0) {
                result.assign(static_cast<size_t>(n - 1), '\0');
                WideCharToMultiByte(CP_UTF8, 0, loc, -1, &result[0], n, nullptr, nullptr);
            }
        }
    }
    WinHttpCloseHandle(request);
    WinHttpCloseHandle(connect);
    WinHttpCloseHandle(session);
    return result;
}

// ------------------------------------------------------------------ metadata cache
// ABI only passes track_id + bitrate. QQ's Xinghai backend needs richer
// metadata, so remember whatever our list/search calls saw.
struct TrackMeta {
    std::string name;
    std::string singer;
    std::string album;
    std::string interval;
    std::string mediaMid;
};
static std::map<std::string, TrackMeta> g_meta;

static void rememberMeta(const std::string &id, const std::string &name,
                         const std::string &singer, const std::string &album,
                         const std::string &interval, const std::string &mediaMid = std::string()) {
    if (id.empty()) return;
    TrackMeta &m = g_meta[id];
    if (!name.empty()) m.name = name;
    if (!singer.empty()) m.singer = singer;
    if (!album.empty()) m.album = album;
    if (!interval.empty()) m.interval = interval;
    if (!mediaMid.empty()) m.mediaMid = mediaMid;
}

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

static std::string coverFromAlbum(const std::string &albumMid, const std::string &singerMid) {
    if (!albumMid.empty())
        return "https://y.gtimg.cn/music/photo_new/T002R500x500M000" + albumMid + ".jpg";
    if (!singerMid.empty())
        return "https://y.gtimg.cn/music/photo_new/T001R500x500M000" + singerMid + ".jpg";
    return std::string();
}

static void fillTrack(mp_track_t &t, const std::string &id,
                      const std::string &title, const std::string &artist,
                      const std::string &album, const std::string &cover,
                      const std::string &interval = std::string(),
                      const std::string &mediaMid = std::string()) {
    t.id = toMpString(id);
    t.title = toMpString(htmlDecode(title));
    t.artist = toMpString(htmlDecode(artist));
    t.album = toMpString(htmlDecode(album));
    t.cover_url = toMpString(cover);
    rememberMeta(id, title, artist, album, interval, mediaMid);
}

static mp_result_t qqGetPlaylistTracksImpl(const char *playlist_id, mp_track_list_t *out);

// ------------------------------------------------------------------ playlists
static std::string playlistListUrl(int page, int order) {
    const std::string data =
        "{\"comm\":{\"cv\":1602,\"ct\":20},"
        "\"playlist\":{\"method\":\"get_playlist_by_tag\",\"param\":{"
        "\"id\":10000000,\"sin\":" + std::to_string(36 * (page - 1)) +
        ",\"size\":36,\"order\":" + std::to_string(order) +
        ",\"cur_page\":" + std::to_string(page) +
        "},\"module\":\"playlist.PlayListPlazaServer\"}}";
    return "https://u.y.qq.com/cgi-bin/musicu.fcg?loginUin=0&hostUin=0"
           "&format=json&inCharset=utf-8&outCharset=utf-8&notice=0"
           "&platform=wk_v15.json&needNewCode=0&data=" + urlEncode(data);
}

static mp_result_t qqGetPlaylists(const char *category, int32_t page, mp_playlist_list_t *out) {
    if (!out) return MP_ERR_INVALID_ARG;
    if (page < 1) page = 1;
    std::string cat = category ? category : "";
    const int order = (cat == "new" || cat == "latest") ? 2 : 5;

    std::string body;
    if (!httpGet(playlistListUrl(page, order), "https://y.qq.com/", body))
        return MP_ERR_NETWORK;
    mj::Value root;
    if (!mj::Parser(body).parse(root)) return MP_ERR_PARSE;

    const mj::Value *plist = root.get("playlist");
    const mj::Value *data = plist ? plist->get("data") : nullptr;
    const mj::Value *list = data ? data->get("v_playlist") : nullptr;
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
        const mj::Value *creator = p.get("creator_info");
        const mj::Value *songs = p.get("song_ids");
        std::string cover = p.stringValue("cover_url_medium");
        if (cover.empty()) cover = p.stringValue("cover_url_big");
        if (cover.empty()) cover = p.stringValue("cover_url_small");

        item.id = toMpString(valueString(p.get("tid")));
        item.name = toMpString(htmlDecode(p.stringValue("title")));
        item.cover_url = toMpString(cover);
        item.author = toMpString(creator ? htmlDecode(creator->stringValue("nick")) : std::string());
        item.description = toMpString(htmlDecode(p.stringValue("desc")));
        item.track_count = songs && songs->type == mj::Value::Array
                         ? static_cast<int32_t>(songs->arr.size()) : 0;
        item.play_count = p.has("access_num") ? p.get("access_num")->asInt() : 0;
        ++out->count;
    }
    return MP_OK;
}

// Playlist detail. LXMusic's old fcg_ucc_getcdinfo endpoint now returns
// "check privacy error"; the v8 playlist endpoint still returns full songs.
static mp_result_t qqGetPlaylistTracksImpl(const char *playlist_id, mp_track_list_t *out) {
    if (!out || !playlist_id || !*playlist_id) return MP_ERR_INVALID_ARG;
    std::string pid = playlist_id;
    const std::string url =
        "https://c.y.qq.com/v8/fcg-bin/fcg_v8_playlist_cp.fcg?format=json&id=" +
        urlEncode(pid) +
        "&newsong=1&platform=json&loginUin=0&hostUin=0"
        "&inCharset=utf8&outCharset=utf-8&notice=0";
    std::string body;
    if (!httpGet(url, "https://y.qq.com/n/ryqq/playlist/" + pid + ".html", body))
        return MP_ERR_NETWORK;
    mj::Value root;
    if (!mj::Parser(body).parse(root)) return MP_ERR_PARSE;

    const mj::Value *data = root.get("data");
    const mj::Value *cdlist = data ? data->get("cdlist") : nullptr;
    if (!cdlist || cdlist->type != mj::Value::Array || cdlist->arr.empty())
        return MP_ERR_PARSE;
    const mj::Value *songs = cdlist->arr[0].get("songlist");
    if (!songs || songs->type != mj::Value::Array) return MP_ERR_PARSE;

    const size_t n = songs->arr.size();
    out->count = 0;
    out->items = nullptr;
    if (n == 0) return MP_OK;
    out->items = static_cast<mp_track_t *>(g_alloc.allocate(sizeof(mp_track_t) * n));
    if (!out->items) return MP_ERR_INTERNAL;
    std::memset(out->items, 0, sizeof(mp_track_t) * n);

    for (size_t i = 0; i < n; ++i) {
        const mj::Value &t = songs->arr[i];
        const mj::Value *album = t.get("album");
        const mj::Value *file = t.get("file");
        const mj::Value *singers = t.get("singer");
        std::string mid = valueString(t.get("mid"));
        if (mid.empty()) mid = valueString(t.get("songmid"));
        std::string albumName = album ? album->stringValue("name") : std::string();
        std::string albumMid = album ? album->stringValue("mid") : std::string();
        std::string singerMid = firstArrayString(singers, "mid");
        std::string cover = coverFromAlbum(albumMid, singerMid);

        fillTrack(out->items[i], mid,
                  t.stringValue("title"), firstArrayString(singers, "name"),
                  albumName, cover, valueString(t.get("interval")),
                  file ? file->stringValue("media_mid") : std::string());
        ++out->count;
    }
    return MP_OK;
}

// ------------------------------------------------------------------ search
static mp_result_t qqSearch(const char *keyword, int32_t page, mp_track_list_t *out) {
    if (!out || !keyword || !*keyword) return MP_ERR_INVALID_ARG;
    if (page < 1) page = 1;
    const std::string url =
        "https://shc.y.qq.com/soso/fcgi-bin/search_for_qq_cp?g_tk=5381&uin=0"
        "&format=json&inCharset=utf8&outCharset=utf-8&notice=0&platform=h5"
        "&needNewCode=1&w=" + urlEncode(keyword) +
        "&zhidatype=0&tsn=1&t=0&page=" + std::to_string(page) +
        "&pagesize=30&x=0&y=0&remoteplace=txt.yqq.top";
    std::string body;
    if (!httpGet(url, "https://y.qq.com/mobile/search.html", body))
        return MP_ERR_NETWORK;
    mj::Value root;
    if (!mj::Parser(body).parse(root)) return MP_ERR_PARSE;

    const mj::Value *data = root.get("data");
    const mj::Value *song = data ? data->get("song") : nullptr;
    const mj::Value *list = song ? song->get("list") : nullptr;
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
        const mj::Value *singers = t.get("singer");
        std::string mid = t.stringValue("songmid");
        std::string albumMid = t.stringValue("albummid");
        fillTrack(out->items[i], mid,
                  t.stringValue("songname"), firstArrayString(singers, "name"),
                  t.stringValue("albumname"), coverFromAlbum(albumMid, firstArrayString(singers, "mid")),
                  valueString(t.get("interval")));
        ++out->count;
    }
    return MP_OK;
}

// Chart: category "boards" (or empty) returns real QQ Music leaderboards;
// a numeric top id returns the tracks of that board. Endpoints follow LXMusic
// src/renderer/utils/musicSdk/tx/leaderboard.js; the V8 detail endpoint is used
// because the newer GetDetail response lacks songmid/media_mid and cannot be
// resolved to a playable URL.
static mp_result_t qqGetChart(const char *category, int32_t page, mp_track_list_t *out) {
    if (!out) return MP_ERR_INVALID_ARG;
    std::string cat = category ? category : "";

    if (!cat.empty() && cat[0] >= '0' && cat[0] <= '9') {
        const std::string url =
            "https://c.y.qq.com/v8/fcg-bin/fcg_v8_toplist_cp.fcg?topid=" + cat +
            "&format=json&inCharset=utf-8&outCharset=utf-8&notice=0"
            "&platform=h5&needNewCode=1&tpl=3&page=detail&type=top"
            "&loginUin=0&hostUin=0";
        std::string body;
        if (!httpGet(url, "https://y.qq.com/", body)) return MP_ERR_NETWORK;
        mj::Value root;
        if (!mj::Parser(body).parse(root)) return MP_ERR_PARSE;
        const mj::Value *list = root.get("songlist");
        if (!list || list->type != mj::Value::Array) return MP_ERR_PARSE;

        out->count = 0;
        out->items = nullptr;
        if (list->arr.empty()) return MP_OK;
        out->items = static_cast<mp_track_t *>(g_alloc.allocate(sizeof(mp_track_t) * list->arr.size()));
        if (!out->items) return MP_ERR_INTERNAL;
        std::memset(out->items, 0, sizeof(mp_track_t) * list->arr.size());
        for (size_t i = 0; i < list->arr.size(); ++i) {
            const mj::Value *d = list->arr[i].get("data");
            if (!d) continue;
            const std::string mid = d->stringValue("songmid");
            if (mid.empty()) continue;
            const std::string singer = firstArrayString(d->get("singer"), "name");
            const std::string albumMid = d->stringValue("albummid");
            fillTrack(out->items[out->count], mid, d->stringValue("songname"),
                      singer, d->stringValue("albumname"),
                      coverFromAlbum(albumMid, std::string()),
                      valueString(d->get("interval")), d->stringValue("strMediaMid"));
            ++out->count;
        }
        return MP_OK;
    }

    const std::string url =
        "https://c.y.qq.com/v8/fcg-bin/fcg_myqq_toplist.fcg?g_tk=1928093487"
        "&inCharset=utf-8&outCharset=utf-8&notice=0&format=json&uin=0"
        "&needNewCode=1&platform=h5";
    std::string body;
    if (httpGet(url, "https://y.qq.com/", body)) {
        mj::Value root;
        if (mj::Parser(body).parse(root)) {
            const mj::Value *data = root.get("data");
            const mj::Value *list = data ? data->get("topList") : nullptr;
            if (list && list->type == mj::Value::Array && !list->arr.empty()) {
                out->count = 0;
                out->items = static_cast<mp_track_t *>(
                    g_alloc.allocate(sizeof(mp_track_t) * list->arr.size()));
                if (!out->items) return MP_ERR_INTERNAL;
                std::memset(out->items, 0, sizeof(mp_track_t) * list->arr.size());
                for (size_t i = 0; i < list->arr.size(); ++i) {
                    const mj::Value &b = list->arr[i];
                    if (valueString(b.get("id")).empty()) continue;
                    std::string name = b.stringValue("topTitle");
                    const std::string prefix = "巅峰榜·";
                    if (name.compare(0, prefix.size(), prefix) == 0)
                        name = name.substr(prefix.size());
                    fillTrack(out->items[out->count], valueString(b.get("id")), name,
                              "QQ音乐", "排行榜", b.stringValue("picUrl"), std::string());
                    ++out->count;
                }
                if (out->count > 0) return MP_OK;
                g_alloc.deallocate(out->items);
                out->items = nullptr;
            }
        }
    }

    static const char *fallback[][2] = {
        {"4", "流行指数榜"}, {"26", "热歌榜"}, {"27", "新歌榜"},
        {"28", "网络歌曲榜"}, {"60", "抖快榜"}, {"5", "内地榜"},
        {"3", "欧美榜"}, {"59", "香港地区榜"}, {"16", "韩国榜"},
        {"61", "台湾地区榜"}, {"17", "日本榜"}
    };
    const size_t n = sizeof(fallback) / sizeof(fallback[0]);
    out->count = 0;
    out->items = static_cast<mp_track_t *>(g_alloc.allocate(sizeof(mp_track_t) * n));
    if (!out->items) return MP_ERR_INTERNAL;
    std::memset(out->items, 0, sizeof(mp_track_t) * n);
    for (size_t i = 0; i < n; ++i) {
        fillTrack(out->items[i], fallback[i][0], fallback[i][1],
                  "QQ音乐", "排行榜", std::string(), std::string());
        ++out->count;
    }
    return MP_OK;
}

// ------------------------------------------------------------------ playable URL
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
    if (!httpGetEx(url, std::string(), headers, body, 8000)) return std::string();
    mj::Value root;
    if (!mj::Parser(body).parse(root)) return std::string();
    const mj::Value *data = root.get("data");
    std::string token = data ? data->stringValue("token") : std::string();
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

// Xinghai unified backend, same source=qq request shape as the JS source.
static std::string resolveViaBackend(const std::string &id, int32_t bitrate) {
    const char *quality = (bitrate >= 320) ? "320k" : "128k";
    TrackMeta meta;
    auto it = g_meta.find(id);
    if (it != g_meta.end()) meta = it->second;
    const std::string query =
        "?source=qq&name=" + urlEncode(meta.name) +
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
        if (!httpGetEx(host + query, std::string(), headers, body, 8000)) continue;
        mj::Value root;
        if (!mj::Parser(body).parse(root)) continue;
        const mj::Value *code = root.get("code");
        if (!code || code->asInt() != 200) {
            logMsg(("qq: backend said " + body.substr(0, 160)).c_str());
            if (attempt == 0 && backendTokenRejected(root)) continue;
            return std::string();
        }
        const std::string shortUrl = root.stringValue("url");
        if (shortUrl.empty()) continue;
        const std::string finalUrl = httpRedirectLocation(shortUrl);
        if (!finalUrl.empty()) {
            logMsg(("qq: xinghai resolved full audio: " + finalUrl).c_str());
            return finalUrl;
        }
        return shortUrl;
    }
    return std::string();
}

// Best-effort direct QQ VKEY fallback. Xinghai QQ is occasionally unavailable
// ("upstream HTTP 503"); this uses the same vkey.GetVkeyServer call LXMusic
// relies on for browser-side playback.
static std::string resolveViaVkey(const std::string &id) {
    const std::string guid = "1234567890";
    const std::string data =
        "{\"req\":{\"module\":\"CDN.SrfCdnDispatchServer\",\"method\":\"GetCdnDispatch\","
        "\"param\":{\"guid\":\"" + guid + "\",\"caller\":0,\"userip\":\"\"}},"
        "\"req_0\":{\"module\":\"vkey.GetVkeyServer\",\"method\":\"CgiGetVkey\","
        "\"param\":{\"guid\":\"" + guid + "\",\"songmid\":[\"" + id + "\"],"
        "\"songtype\":[0],\"uin\":\"0\",\"loginflag\":1,\"platform\":\"20\"}},"
        "\"comm\":{\"uin\":0,\"format\":\"json\",\"ct\":24,\"cv\":0}}";
    const std::string url =
        "https://u.y.qq.com/cgi-bin/musicu.fcg?format=json&data=" + urlEncode(data);
    std::string body;
    if (!httpGet(url, "https://y.qq.com/portal/player.html", body)) return std::string();
    mj::Value root;
    if (!mj::Parser(body).parse(root)) return std::string();

    const mj::Value *req0 = root.get("req_0");
    const mj::Value *vdata = req0 ? req0->get("data") : nullptr;
    if (!vdata) return std::string();
    const mj::Value *items = vdata->get("midurlinfo");
    if (items && items->type == mj::Value::Array && !items->arr.empty()) {
        const std::string purl = items->arr[0].stringValue("purl");
        if (!purl.empty()) {
            const mj::Value *sip = vdata->get("sip");
            std::string base = "http://dl.stream.qqmusic.qq.com/";
            if (sip && sip->type == mj::Value::Array && !sip->arr.empty())
                base = sip->arr[0].asString();
            return base + purl;
        }
    }
    // Some responses expose only keepalivefile; it is still a valid CDN path.
    const std::string keepAlive = vdata->stringValue("keepalivefile");
    if (!keepAlive.empty())
        return "http://dl.stream.qqmusic.qq.com/" + keepAlive;
    return std::string();
}

// QQ's upstream has been intermittently returning 503. As a last resort,
// find the same titled track on Kugou and use the working kg backend so the
// user still gets playable audio instead of a hard failure.
static std::string resolveViaKugouFallback(const TrackMeta &meta, int32_t bitrate) {
    if (meta.name.empty()) return std::string();
    const std::string searchUrl =
        "http://iOScdn.kugou.com/api/v3/search/song?keyword=" + urlEncode(meta.name) +
        "&page=1&pagesize=10&showtype=10&plat=0&correct=1&api_ver=3&tag=0&version=9108";
    std::string body;
    if (!httpGet(searchUrl, "https://www.kugou.com/", body)) {
        logMsg("qq fallback: kugou search request failed");
        return std::string();
    }
    mj::Value root;
    if (!mj::Parser(body).parse(root)) {
        logMsg("qq fallback: kugou search parse failed");
        return std::string();
    }
    const mj::Value *data = root.get("data");
    const mj::Value *list = data ? data->get("info") : nullptr;
    if (!list || list->type != mj::Value::Array || list->arr.empty()) {
        logMsg("qq fallback: kugou search returned no songs");
        return std::string();
    }

    const mj::Value *chosen = &list->arr[0];
    if (!meta.singer.empty()) {
        for (const auto &item : list->arr) {
            const std::string artist = item.stringValue("singername");
            if (!artist.empty() &&
                (artist.find(meta.singer) != std::string::npos ||
                 meta.singer.find(artist) != std::string::npos)) {
                chosen = &item;
                break;
            }
        }
    }
    const std::string hash = chosen->stringValue("hash");
    if (hash.empty()) return std::string();

    std::string query =
        "source=kg&quality=" + std::string(bitrate >= 320 ? "320k" : "128k") +
        "&songmid=" + urlEncode(hash) +
        "&mainHash=" + urlEncode(hash) +
        "&hash=" + urlEncode(hash) +
        "&albumId=" + urlEncode(valueString(chosen->get("album_id"))) +
        "&name=" + urlEncode(meta.name) +
        "&singer=" + urlEncode(meta.singer);
    const std::string token = ensureBackendToken();
    std::map<std::string, std::string> headers;
    headers["X-Client"] = xinghaiClient();
    if (!token.empty()) headers["X-Token"] = token;

    const char *hosts[] = {
        "https://yy.kxwa.top/lx/api/",
    };
    for (const char *host : hosts) {
        std::string result;
        if (!httpGetEx(std::string(host) + "?" + query, std::string(), headers, result, 9000))
            continue;
        mj::Value reply;
        if (!mj::Parser(result).parse(reply)) continue;
        const mj::Value *code = reply.get("code");
        if (!code || code->asInt() != 200) continue;
        const std::string url = reply.stringValue("url");
        if (url.empty()) continue;
        logMsg("qq: using Kugou fallback audio because QQ upstream is unavailable");
        return url;
    }
    return std::string();
}

static mp_result_t qqResolveUrl(const char *track_id, int32_t bitrate, mp_string_t *out) {
    if (!out || !track_id || !*track_id) return MP_ERR_INVALID_ARG;
    std::string id = track_id;

    std::string url = resolveViaBackend(id, bitrate);
    if (url.empty()) {
        logMsg("qq: xinghai backend unavailable, trying QQ VKEY fallback");
        url = resolveViaVkey(id);
    }
    if (url.empty()) {
        logMsg("qq: trying same-track Kugou fallback");
        TrackMeta meta;
        auto it = g_meta.find(id);
        if (it != g_meta.end()) meta = it->second;
        url = resolveViaKugouFallback(meta, bitrate);
    }
    if (url.empty()) {
        logMsg("qq: no playable URL available");
        return MP_ERR_NETWORK;
    }
    *out = toMpString(url);
    return MP_OK;
}

// ------------------------------------------------------------------ lyrics
static mp_result_t qqGetLyrics(const char *track_id, mp_string_t *out) {
    if (!out || !track_id || !*track_id) return MP_ERR_INVALID_ARG;
    const std::string url =
        "https://c.y.qq.com/lyric/fcgi-bin/fcg_query_lyric_new.fcg?songmid=" +
        urlEncode(track_id) +
        "&g_tk=5381&loginUin=0&hostUin=0&format=json"
        "&inCharset=utf8&outCharset=utf-8&platform=yqq";
    std::string body;
    if (!httpGet(url, "https://y.qq.com/portal/player.html", body))
        return MP_ERR_NETWORK;
    mj::Value root;
    if (!mj::Parser(body).parse(root)) return MP_ERR_PARSE;

    std::string lrc = base64Decode(root.stringValue("lyric"));
    if (lrc.empty()) lrc = base64Decode(root.stringValue("trans"));
    if (lrc.empty())
        lrc = "[by:ModernMusicPlayer/QQPlugin]\n";
    else
        lrc = "[by:ModernMusicPlayer/QQPlugin]\n" + lrc;
    *out = toMpString(lrc);
    return MP_OK;
}

// ------------------------------------------------------------------ ABI exports
static mp_plugin_api_v2_t g_api{};

extern "C" {

__declspec(dllexport) uint32_t mp_plugin_abi_version(void) { return MP_PLUGIN_ABI_VERSION; }

__declspec(dllexport) const char *mp_plugin_id(void) { return "qq"; }

__declspec(dllexport) const char *mp_plugin_name(void) { return "QQ音乐音源"; }

__declspec(dllexport) mp_result_t mp_plugin_init(const mp_host_api_t *host) {
    if (!host || !host->allocator.allocate || !host->allocator.deallocate)
        return MP_ERR_INVALID_ARG;
    g_host = host;
    g_alloc = host->allocator;
    if (g_deviceId.empty())
        g_deviceId = "mmp-" + std::to_string(GetTickCount64());

    g_api.version = MP_API_VERSION_V2;
    g_api.get_chart = &qqGetChart;
    g_api.get_playlists = &qqGetPlaylists;
    g_api.get_playlist_tracks = &qqGetPlaylistTracksImpl;
    g_api.search = &qqSearch;
    g_api.resolve_url = &qqResolveUrl;
    g_api.get_lyrics = &qqGetLyrics;
    return MP_OK;
}

__declspec(dllexport) void mp_plugin_shutdown(void) {
    g_host = nullptr;
}

__declspec(dllexport) const mp_plugin_api_v2_t *mp_plugin_get_api(void) {
    return &g_api;
}

} // extern "C"
