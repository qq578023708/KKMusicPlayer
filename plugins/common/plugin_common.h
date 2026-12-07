// Shared helpers for real-data source plugins (ABI v2).
// Provides WinHTTP GET, mini_json wrappers, metadata cache and the Xinghai
// unified playback backend. Only network/parsing code lives in each plugin.
#ifndef MP_PLUGIN_COMMON_H
#define MP_PLUGIN_COMMON_H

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
#include <cmath>
#include <cstdint>
#include <ctime>

#pragma comment(lib, "winhttp.lib")

static const mp_host_api_t *g_host = nullptr;
static mp_allocator_t g_alloc{};

static void logMsg(const char *msg) {
    if (g_host && g_host->log) g_host->log(0, msg);
}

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

static std::string joinArrayStrings(const mj::Value *arr, const char *key,
                                    const std::string &sep = ", ") {
    if (!arr || arr->type != mj::Value::Array) return std::string();
    std::string out;
    for (const auto &item : arr->arr) {
        const std::string v = item.stringValue(key);
        if (v.empty()) continue;
        if (!out.empty()) out += sep;
        out += v;
    }
    return out;
}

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
        else { out.append(s, i, semi - i + 1); }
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
        if (v < 0) continue;
        acc = (acc << 6) | v;
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out.push_back(static_cast<char>((acc >> bits) & 0xFF));
        }
    }
    return out;
}

// WinHTTP GET with optional headers. Caller can override UA and Referer via
// extraHeaders; defaults are browser-like.
static bool httpGetEx(const std::string &url,
                      const std::string &referer,
                      const std::map<std::string, std::string> &extraHeaders,
                      std::string &out,
                      int timeoutMs = 8000) {
    URL_COMPONENTSW uc{};
    uc.dwStructSize = sizeof(uc);
    wchar_t hostBuf[256]{}, pathBuf[8192]{};
    uc.lpszHostName = hostBuf; uc.dwHostNameLength = 256;
    uc.lpszUrlPath = pathBuf;  uc.dwUrlPathLength = 8192;
    const std::wstring wurl = toWide(url);
    if (!WinHttpCrackUrl(wurl.c_str(), 0, 0, &uc)) return false;
    const bool secure = (uc.nScheme == INTERNET_SCHEME_HTTPS);

    HINTERNET session = WinHttpOpen(L"ModernMusicPlayer/1.0 (MusicSourcePlugin)",
        WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME,
        WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) return false;
    DWORD ms = static_cast<DWORD>(timeoutMs);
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

    // WinHTTP rejects duplicate header names (ERROR_INVALID_PARAMETER 183),
    // so build a map first and let extraHeaders override the defaults.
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
    if (!ok) {
        logMsg(("http: request failed err=" + std::to_string(GetLastError()) +
                " url=" + url.substr(0, 120)).c_str());
    }
    DWORD status = 0, len = sizeof(status);
    if (ok) WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE |
                                WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX,
                                &status, &len, WINHTTP_NO_HEADER_INDEX);
    out.clear();
    if (ok && status != 200) {
        logMsg(("http: status=" + std::to_string(status) +
                " url=" + url.substr(0, 120)).c_str());
    }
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

// Read 302 Location without downloading the body (signed short links).
static std::string httpRedirectLocation(const std::string &url) {
    URL_COMPONENTSW uc{};
    uc.dwStructSize = sizeof(uc);
    wchar_t hostBuf[256]{}, pathBuf[8192]{};
    uc.lpszHostName = hostBuf; uc.dwHostNameLength = 256;
    uc.lpszUrlPath = pathBuf;  uc.dwUrlPathLength = 8192;
    const std::wstring wurl = toWide(url);
    if (!WinHttpCrackUrl(wurl.c_str(), 0, 0, &uc)) return std::string();
    const bool secure = (uc.nScheme == INTERNET_SCHEME_HTTPS);
    HINTERNET session = WinHttpOpen(L"ModernMusicPlayer/1.0 (MusicSourcePlugin)",
        WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME,
        WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) return std::string();
    WinHttpSetTimeouts(session, 6000, 6000, 6000, 6000);
    DWORD policy = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
    WinHttpSetOption(session, WINHTTP_OPTION_REDIRECT_POLICY, &policy, sizeof(policy));
    HINTERNET connect = WinHttpConnect(session, hostBuf,
        secure ? INTERNET_DEFAULT_HTTPS_PORT : INTERNET_DEFAULT_HTTP_PORT, 0);
    if (!connect) { WinHttpCloseHandle(session); return std::string(); }
    std::wstring path(pathBuf);
    HINTERNET request = WinHttpOpenRequest(connect, L"GET", path.c_str(), nullptr,
        WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, secure ? WINHTTP_FLAG_SECURE : 0);
    if (!request) { WinHttpCloseHandle(connect); WinHttpCloseHandle(session); return std::string(); }
    LPCWSTR headers = L"User-Agent: Mozilla/5.0 (Windows NT 10.0; Win64; x64)\r\n";
    const bool sent = WinHttpSendRequest(request, headers, (DWORD)-1,
                                         WINHTTP_NO_REQUEST_DATA, 0, 0, 0);
    const bool gotResp = sent && WinHttpReceiveResponse(request, nullptr);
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

// -------------------------------------------------------------- metadata cache
// ABI only passes track_id + bitrate, but the unified playback backend needs
// richer metadata. Remember whatever our list/search calls saw.
struct TrackMeta {
    std::string name;
    std::string singer;
    std::string album;
    std::string interval;   // seconds
    std::string extra1;     // e.g. kugou hash / migu lrc url
    std::string extra2;     // e.g. kugou album_id / migu copyright id
};
static std::map<std::string, TrackMeta> g_meta;

static void rememberMeta(const std::string &id,
                         const std::string &name, const std::string &singer,
                         const std::string &album, const std::string &interval,
                         const std::string &extra1 = std::string(),
                         const std::string &extra2 = std::string()) {
    if (id.empty()) return;
    TrackMeta &m = g_meta[id];
    if (!name.empty()) m.name = name;
    if (!singer.empty()) m.singer = singer;
    if (!album.empty()) m.album = album;
    if (!interval.empty()) m.interval = interval;
    if (!extra1.empty()) m.extra1 = extra1;
    if (!extra2.empty()) m.extra2 = extra2;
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

static void fillTrack(mp_track_t &t, const std::string &id,
                      const std::string &title, const std::string &artist,
                      const std::string &album, const std::string &cover,
                      const std::string &interval = std::string(),
                      const std::string &extra1 = std::string(),
                      const std::string &extra2 = std::string()) {
    t.id = toMpString(id);
    t.title = toMpString(htmlDecode(title));
    t.artist = toMpString(htmlDecode(artist));
    t.album = toMpString(htmlDecode(album));
    t.cover_url = toMpString(cover);
    rememberMeta(id, title, artist, album, interval, extra1, extra2);
}

// -------------------------------------------------------------- unified backend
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
    const std::string token = data ? data->stringValue("token") : std::string();
    if (!token.empty()) {
        g_token = token;
        g_tokenAt = std::time(nullptr);
    }
    return g_token;
}

// The server rejects tokens bound to another device/IP or past their lifetime.
// Retry once with a freshly issued token instead of reporting a false failure.
static bool backendTokenRejected(const mj::Value &root) {
    const mj::Value *auth = root.get("auth");
    if (!auth) return false;
    if (auth->stringValue("device_id") == "untrusted-token") return true;
    if (!auth->stringValue("tk_error").empty()) return true;
    const mj::Value *mismatch = auth->get("tk_mismatch");
    return mismatch && mismatch->type == mj::Value::Bool && mismatch->boolean;
}

// params must already contain "source" and source-specific identifiers.
static std::string backendResolve(std::map<std::string, std::string> params,
                                   int bitrate, const char *tag) {
    params["quality"] = (bitrate >= 320) ? "320k" : "128k";
    std::string query;
    for (const auto &kv : params) {
        if (!query.empty()) query += "&";
        query += urlEncode(kv.first) + "=" + urlEncode(kv.second);
    }

    // Old zddyr.top / dpdns.org hosts were seized by the registrar in 2026-12.
    // Upstream now serves everything from yy.kxwa.top only.
    const std::string host = "https://yy.kxwa.top/lx/api/";
    for (int attempt = 0; attempt < 2; ++attempt) {
        std::map<std::string, std::string> headers;
        headers["X-Client"] = xinghaiClient();
        const std::string token = ensureBackendToken(attempt > 0);
        if (!token.empty()) headers["X-Token"] = token;

        std::string body;
        if (!httpGetEx(host + "?" + query, std::string(), headers, body, 9000))
            continue;
        mj::Value root;
        if (!mj::Parser(body).parse(root)) continue;
        const mj::Value *code = root.get("code");
        if (!code || code->asInt() != 200) {
            logMsg((std::string(tag) + ": backend said " + body.substr(0, 160)).c_str());
            if (attempt == 0 && backendTokenRejected(root)) continue;
            return std::string();
        }
        const std::string shortUrl = root.stringValue("url");
        if (shortUrl.empty()) continue;
        // The backend returns a signed short link on its own host; follow the
        // 302 to verify the real CDN url (and avoid feeding a redirect to a
        // second QMediaPlayer instance).
        const std::string finalUrl = httpRedirectLocation(shortUrl);
        if (!finalUrl.empty()) {
            logMsg((std::string(tag) + ": resolved full audio").c_str());
            return finalUrl;
        }
        return shortUrl;
    }
    return std::string();
}

static std::string backendResolveMeta(const std::string &source,
                                      const std::string &id,
                                      int bitrate, const char *tag) {
    TrackMeta meta;
    auto it = g_meta.find(id);
    if (it != g_meta.end()) meta = it->second;
    std::map<std::string, std::string> p;
    p["source"] = source;
    p["name"] = meta.name;
    p["singer"] = meta.singer;
    p["songmid"] = id;
    p["interval"] = meta.interval;
    p["albumName"] = meta.album;
    return backendResolve(p, bitrate, tag);
}

// -------------------------------------------------------------- MD5 (Migu sign)
static std::string md5Hex(const std::string &input) {
    static uint32_t K[64];
    static bool initialized = false;
    if (!initialized) {
        for (int i = 0; i < 64; ++i)
            K[i] = static_cast<uint32_t>(std::fabs(std::sin(static_cast<double>(i + 1))) * 4294967296.0);
        initialized = true;
    }
    static const int S[64] = {
        7,12,17,22, 7,12,17,22, 7,12,17,22, 7,12,17,22,
        5, 9,14,20, 5, 9,14,20, 5, 9,14,20, 5, 9,14,20,
        4,11,16,23, 4,11,16,23, 4,11,16,23, 4,11,16,23,
        6,10,15,21, 6,10,15,21, 6,10,15,21, 6,10,15,21
    };
    std::vector<unsigned char> msg(input.begin(), input.end());
    const uint64_t bitLen = static_cast<uint64_t>(msg.size()) * 8;
    msg.push_back(0x80);
    while (msg.size() % 64 != 56) msg.push_back(0);
    for (int i = 0; i < 8; ++i)
        msg.push_back(static_cast<unsigned char>((bitLen >> (8 * i)) & 0xFF));

    uint32_t a0 = 0x67452301, b0 = 0xefcdab89, c0 = 0x98badcfe, d0 = 0x10325476;
    auto rotl = [](uint32_t x, int n) { return (x << n) | (x >> (32 - n)); };
    for (size_t off = 0; off < msg.size(); off += 64) {
        uint32_t M[16];
        for (int i = 0; i < 16; ++i)
            M[i] = static_cast<uint32_t>(msg[off + 4 * i]) |
                   (static_cast<uint32_t>(msg[off + 4 * i + 1]) << 8) |
                   (static_cast<uint32_t>(msg[off + 4 * i + 2]) << 16) |
                   (static_cast<uint32_t>(msg[off + 4 * i + 3]) << 24);
        uint32_t a = a0, b = b0, c = c0, d = d0;
        for (int i = 0; i < 64; ++i) {
            uint32_t f; int g;
            if (i < 16)      { f = (b & c) | (~b & d); g = i; }
            else if (i < 32) { f = (d & b) | (~d & c); g = (5 * i + 1) % 16; }
            else if (i < 48) { f = b ^ c ^ d;          g = (3 * i + 5) % 16; }
            else             { f = c ^ (b | ~d);       g = (7 * i) % 16; }
            f += a + K[i] + M[g];
            a = d; d = c; c = b;
            b += rotl(f, S[i]);
        }
        a0 += a; b0 += b; c0 += c; d0 += d;
    }
    static const char *hex = "0123456789abcdef";
    auto append = [&](std::string &out, uint32_t v) {
        for (int i = 0; i < 4; ++i) {
            unsigned char byte = static_cast<unsigned char>((v >> (8 * i)) & 0xFF);
            out.push_back(hex[byte >> 4]);
            out.push_back(hex[byte & 0xF]);
        }
    };
    std::string out;
    out.reserve(32);
    append(out, a0); append(out, b0); append(out, c0); append(out, d0);
    return out;
}

#endif // MP_PLUGIN_COMMON_H
