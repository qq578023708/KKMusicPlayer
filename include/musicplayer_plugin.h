#ifndef MUSICPLAYER_PLUGIN_H
#define MUSICPLAYER_PLUGIN_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#if defined(_WIN32) && defined(MP_PLUGIN_BUILD)
#define MP_PLUGIN_API __declspec(dllexport)
#else
#define MP_PLUGIN_API
#endif

#define MP_PLUGIN_ABI_VERSION 1
#define MP_API_VERSION_V1     1
#define MP_API_VERSION_V2     2

typedef int32_t mp_result_t;

#define MP_OK                 0
#define MP_ERR_NOT_IMPLEMENTED (-1)
#define MP_ERR_INVALID_ARG    (-2)
#define MP_ERR_NETWORK        (-3)
#define MP_ERR_PARSE          (-4)
#define MP_ERR_INTERNAL       (-5)

/* All memory crossing the DLL boundary is allocated and freed by the host.
   This avoids CRT mismatch on Windows. */
typedef struct mp_allocator_t {
    void *(*allocate)(size_t size);
    void  (*deallocate)(void *ptr);
} mp_allocator_t;

typedef struct mp_string_t {
    char *data;
    int32_t size;
} mp_string_t;

typedef struct mp_track_t {
    mp_string_t id;
    mp_string_t title;
    mp_string_t artist;
    mp_string_t album;
    mp_string_t cover_url;
} mp_track_t;

typedef struct mp_track_list_t {
    mp_track_t *items;
    int32_t count;
} mp_track_list_t;

/* v2: a playlist (歌单) summary as shown in the recommendation grid. */
typedef struct mp_playlist_t {
    mp_string_t id;
    mp_string_t name;
    mp_string_t cover_url;
    mp_string_t author;
    mp_string_t description;
    int32_t track_count;
    int32_t play_count;
} mp_playlist_t;

typedef struct mp_playlist_list_t {
    mp_playlist_t *items;
    int32_t count;
} mp_playlist_list_t;

typedef struct mp_host_api_t {
    uint32_t version;
    mp_allocator_t allocator;
    void (*log)(int32_t level, const char *message);
} mp_host_api_t;

typedef mp_result_t (*mp_get_chart_fn)(const char *category, int32_t page,
                                       mp_track_list_t *out);
typedef mp_result_t (*mp_resolve_url_fn)(const char *track_id, int32_t bitrate,
                                         mp_string_t *out_url);
typedef mp_result_t (*mp_get_lyrics_fn)(const char *track_id, mp_string_t *out_lrc);

/* v2 capabilities */
typedef mp_result_t (*mp_get_playlists_fn)(const char *category, int32_t page,
                                           mp_playlist_list_t *out);
typedef mp_result_t (*mp_get_playlist_tracks_fn)(const char *playlist_id,
                                                 mp_track_list_t *out);
typedef mp_result_t (*mp_search_fn)(const char *keyword, int32_t page,
                                    mp_track_list_t *out);

typedef struct mp_plugin_api_v1_t {
    uint32_t version;
    mp_get_chart_fn get_chart;
    mp_resolve_url_fn resolve_url;
    mp_get_lyrics_fn get_lyrics;
} mp_plugin_api_v1_t;

/* v2 is layout-compatible with v1 for the first four fields. Host reads
   `version` first, then casts to v2 only when version >= 2. */
typedef struct mp_plugin_api_v2_t {
    uint32_t version;
    mp_get_chart_fn get_chart;
    mp_resolve_url_fn resolve_url;
    mp_get_lyrics_fn get_lyrics;
    mp_get_playlists_fn get_playlists;
    mp_get_playlist_tracks_fn get_playlist_tracks;
    mp_search_fn search;
} mp_plugin_api_v2_t;

#define MP_ABI_SYMBOL     "mp_plugin_abi_version"
#define MP_ID_SYMBOL      "mp_plugin_id"
#define MP_NAME_SYMBOL    "mp_plugin_name"
#define MP_INIT_SYMBOL    "mp_plugin_init"
#define MP_SHUTDOWN_SYMBOL "mp_plugin_shutdown"
#define MP_API_SYMBOL     "mp_plugin_get_api"

#ifdef __cplusplus
}
#endif

#endif /* MUSICPLAYER_PLUGIN_H */
