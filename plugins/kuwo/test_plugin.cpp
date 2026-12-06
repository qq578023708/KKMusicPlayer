// Standalone test harness for the kuwo plugin (not part of the app build).
// Usage: test_plugin.exe <path-to-kuwo.dll>
#include "musicplayer_plugin.h"
#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

static mp_allocator_t alloc_;
static void *doAlloc(size_t n) { return std::malloc(n); }
static void doFree(void *p) { std::free(p); }
static void doLog(int32_t lvl, const char *msg) { std::printf("[log %d] %s\n", lvl, msg ? msg : ""); }

static std::string mpstr(const mp_string_t &s) {
    if (!s.data) return "";
    return std::string(s.data, s.size > 0 ? (size_t)s.size : std::strlen(s.data));
}

int main(int argc, char **argv) {
    if (argc < 2) { std::printf("usage: test_plugin.exe <kuwo.dll>\n"); return 1; }
    HMODULE h = LoadLibraryA(argv[1]);
    if (!h) { std::printf("LoadLibrary failed: %lu\n", GetLastError()); return 1; }
    auto abiFn = (uint32_t(*)())GetProcAddress(h, MP_ABI_SYMBOL);
    auto idFn = (const char*(*)())GetProcAddress(h, MP_ID_SYMBOL);
    auto initFn = (mp_result_t(*)(const mp_host_api_t*))GetProcAddress(h, MP_INIT_SYMBOL);
    auto apiFn = (const mp_plugin_api_v2_t*(*)())GetProcAddress(h, MP_API_SYMBOL);
    if (!abiFn || !idFn || !initFn || !apiFn) { std::printf("missing symbols\n"); return 1; }
    std::printf("ABI=%u id=%s\n", abiFn(), idFn());

    alloc_.allocate = &doAlloc; alloc_.deallocate = &doFree;
    mp_host_api_t host{};
    host.version = MP_PLUGIN_ABI_VERSION;
    host.allocator = alloc_; host.log = &doLog;
    if (initFn(&host) != MP_OK) { std::printf("init failed\n"); return 1; }
    const mp_plugin_api_v2_t *api = apiFn();
    std::printf("API version=%u\n", api->version);

    // 1) playlists
    std::printf("\n=== get_playlists ===\n");
    mp_playlist_list_t pls{};
    mp_result_t r = api->get_playlists("hot", 1, &pls);
    std::printf("result=%d count=%d\n", r, pls.count);
    std::string firstPid;
    for (int i = 0; i < pls.count && i < 3; ++i) {
        std::printf("  [%d] %s | %s | tracks=%d author=%s\n", i,
            mpstr(pls.items[i].name).c_str(), mpstr(pls.items[i].id).c_str(),
            pls.items[i].track_count, mpstr(pls.items[i].author).c_str());
        if (i == 0) firstPid = mpstr(pls.items[i].id);
    }
    if (!firstPid.empty()) {
        std::printf("\n=== get_playlist_tracks (%s) ===\n", firstPid.c_str());
        mp_track_list_t trs{};
        r = api->get_playlist_tracks(firstPid.c_str(), &trs);
        std::printf("result=%d count=%d\n", r, trs.count);
        std::string firstTid;
        for (int i = 0; i < trs.count && i < 3; ++i) {
            std::printf("  [%d] %s - %s [%s]\n", i,
                mpstr(trs.items[i].title).c_str(), mpstr(trs.items[i].artist).c_str(),
                mpstr(trs.items[i].id).c_str());
            if (i == 0) firstTid = mpstr(trs.items[i].id);
        }
        if (!firstTid.empty()) {
            std::printf("\n=== resolve_url (%s) ===\n", firstTid.c_str());
            mp_string_t url{};
            r = api->resolve_url(firstTid.c_str(), 320, &url);
            std::printf("result=%d url=%s\n", r, mpstr(url).c_str());
            std::printf("\n=== get_lyrics (%s) ===\n", firstTid.c_str());
            mp_string_t lrc{};
            r = api->get_lyrics(firstTid.c_str(), &lrc);
            std::string l = mpstr(lrc);
            std::printf("result=%d lrc_len=%zu head=%s\n", r, l.size(), l.substr(0, 80).c_str());
        }
    }
    std::printf("\n=== chart boards ===\n");
    mp_track_list_t boards{};
    r = api->get_chart("boards", 1, &boards);
    std::printf("result=%d count=%d\n", r, boards.count);
    std::string firstBoard;
    for (int i = 0; i < boards.count && i < 3; ++i) {
        std::printf("  [%d] %s | id=%s | cover=%s\n", i,
            mpstr(boards.items[i].title).c_str(), mpstr(boards.items[i].id).c_str(),
            mpstr(boards.items[i].cover_url).substr(0, 60).c_str());
        if (i == 0) firstBoard = mpstr(boards.items[i].id);
    }
    if (!firstBoard.empty()) {
        std::printf("\n=== chart tracks (%s) ===\n", firstBoard.c_str());
        mp_track_list_t chartTracks{};
        r = api->get_chart(firstBoard.c_str(), 1, &chartTracks);
        std::printf("result=%d count=%d\n", r, chartTracks.count);
        for (int i = 0; i < chartTracks.count && i < 3; ++i)
            std::printf("  [%d] %s - %s [%s]\n", i,
                mpstr(chartTracks.items[i].title).c_str(),
                mpstr(chartTracks.items[i].artist).c_str(),
                mpstr(chartTracks.items[i].id).c_str());
    }

    std::printf("\n=== search ===\n");
    mp_track_list_t sr{};
    r = api->search("\xe5\xad\xa4\xe5\x8b\x87\xe8\x80\x85", 1, &sr); // 孤勇者 utf8
    std::printf("result=%d count=%d\n", r, sr.count);
    for (int i = 0; i < sr.count && i < 3; ++i)
        std::printf("  [%d] %s - %s [%s]\n", i,
            mpstr(sr.items[i].title).c_str(), mpstr(sr.items[i].artist).c_str(),
            mpstr(sr.items[i].id).c_str());
    return 0;
}
