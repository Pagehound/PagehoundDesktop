// Minimal libmpv v2 client/stream ABI. Only the block requested by the
// decoder crosses this boundary. Blood owns HTTPS, authorization and timing.
#define SDL_MAIN_HANDLED
#if __has_include(<SDL2/SDL.h>)
#include <SDL2/SDL.h>
#else
#include <SDL.h>
#endif
#include <stdint.h>
#include <stdio.h>
#include <locale.h>
#include <string.h>

typedef struct mpv_handle MPV;
typedef struct {
    void *cookie;
    int64_t (*read)(void *, char *, uint64_t);
    int64_t (*seek)(void *, int64_t);
    int64_t (*size)(void *);
    void (*close)(void *);
    void (*cancel)(void *);
} IO;
typedef struct { int id, error; uint64_t tag; void *data; } Event;
typedef struct { const char *name; int format; void *data; } Property;
typedef struct {
    unsigned long (*version)(void);
    MPV *(*create)(void);
    int (*option)(MPV *, const char *, const char *);
    int (*init)(MPV *);
    int (*add)(MPV *, const char *, void *, int (*)(void *, char *, IO *));
    int (*observe)(MPV *, uint64_t, const char *, int);
    int (*command)(MPV *, uint64_t, const char **);
    Event *(*event)(MPV *, double);
    void (*destroy)(MPV *);
} API;
static API api;
static void *library;

// Called on the application thread only. Keep the module resident while
// worker threads can be shutting down. Never look for a DLL in the cwd.
#ifdef _WIN32
#include <windows.h>
static void *load_player(void) {
    return (void *)LoadLibraryExW(L"libmpv-2.dll", NULL, LOAD_LIBRARY_SEARCH_APPLICATION_DIR |
                                 LOAD_LIBRARY_SEARCH_SYSTEM32);
}
#else
static void *load_player(void) {
#ifdef __APPLE__
    const char *names[] = { "@executable_path/../Frameworks/libmpv.2.dylib",
        "/opt/homebrew/lib/libmpv.2.dylib", "/usr/local/lib/libmpv.2.dylib", NULL };
#else
    const char *names[] = { "libmpv.so.2", NULL };
#endif
    for (int i=0; names[i]; ++i) {
        void *lib = SDL_LoadObject(names[i]);
        if (lib) return lib;
    }
    return NULL;
}
#endif
int32_t ph_stream_available(void) {
    static int checked, ready;
    if (checked) return ready;
    checked = 1;
    // libmpv and its numeric options require the C radix. Set once on startup.
    if (!setlocale(LC_NUMERIC, "C")) return 0;
    library = load_player();
    if (!library) return 0;
#define RESOLVE(field, symbol) do { \
    void *ptr = SDL_LoadFunction(library, "mpv_" #symbol); \
    if (!ptr) return 0; \
    memcpy(&api.field, &ptr, sizeof ptr); \
} while (0)
    RESOLVE(version, client_api_version);
    if ((api.version() >> 16) != 2) return 0;
    RESOLVE(create, create);
    RESOLVE(option, set_option_string);
    RESOLVE(init, initialize);
    RESOLVE(add, stream_cb_add_ro);
    RESOLVE(observe, observe_property);
    RESOLVE(command, command_async);
    RESOLVE(event, wait_event);
    RESOLVE(destroy, terminate_destroy);
#undef RESOLVE
    ready = 1;
    return 1;
}

typedef struct {
    MPV *player;
    SDL_mutex *mutex;
    SDL_cond *available;
    uint64_t size, cursor, start, count, wanted;
    int waiting, cancelled, opened, running, end, tail;
    double seconds, duration;
    unsigned char bytes[262144];
} Stream;

static void cancel(void *user) {
    Stream *s = user;
    SDL_LockMutex(s->mutex);
    s->cancelled = 1;
    SDL_CondBroadcast(s->available);
    SDL_UnlockMutex(s->mutex);
}
static int64_t read_block(void *user, char *out, uint64_t n) {
    Stream *s = user;
    SDL_LockMutex(s->mutex);
    while (!s->cancelled && s->cursor < s->size &&
           (s->cursor < s->start || s->cursor >= s->start + s->count)) {
        s->waiting = 1;
        s->wanted = s->cursor;
        SDL_CondWait(s->available, s->mutex);
    }
    int64_t result = -1;
    if (!s->cancelled) {
        if (s->cursor == s->size) result = 0;
        else {
            uint64_t offset = s->cursor - s->start;
            if (n > s->count - offset) n = s->count - offset;
            memcpy(out, s->bytes + offset, n);
            s->cursor += n;
            if (n && s->cursor == s->size) s->tail = 1;
            result = (int64_t)n;
        }
    }
    SDL_UnlockMutex(s->mutex);
    return result;
}
static int64_t seek_block(void *user, int64_t pos) {
    Stream *s = user;
    if (pos < 0 || (uint64_t)pos > s->size) return -1;
    SDL_LockMutex(s->mutex);
    if ((uint64_t)pos < s->size) s->tail = 0;
    s->cursor = (uint64_t)pos;
    SDL_UnlockMutex(s->mutex);
    return pos;
}
static int64_t media_size(void *user) { return (int64_t)((Stream *)user)->size; }
static void closed(void *user) { (void)user; }
static int open_stream(void *user, char *uri, IO *io) {
    Stream *s = user;
    if (strcmp(uri, "pagehound://track") || s->opened) return -1;
    s->opened = 1;
    *io = (IO){ s, read_block, seek_block, media_size, closed, cancel };
    return 0;
}

void ph_stream_close(uint64_t id) {
    Stream *s = (Stream *)(uintptr_t)id;
    if (!s) return;
    if (s->mutex && s->available) cancel(s);
    if (s->player) api.destroy(s->player);
    if (s->available) SDL_DestroyCond(s->available);
    if (s->mutex) SDL_DestroyMutex(s->mutex);
    SDL_memset(s->bytes, 0, sizeof s->bytes);
    SDL_free(s);
}

uint64_t ph_stream_open(uint64_t size, int32_t codec, double start, double duration, double speed, int32_t silent) {
    const char *formats[] = {"mp3", "mov", "ogg", "flac", "wav", "aac"};
    if (codec < 0 || codec >= 6 || !size || size > INT64_MAX || !ph_stream_available()) return 0;
    Stream *s = SDL_calloc(1, sizeof *s);
    if (!s) return 0;
    s->size = size;
    s->seconds = start;
    s->duration = duration;
    s->mutex = SDL_CreateMutex();
    s->available = SDL_CreateCond();
    MPV *m = s->player = api.create();
    if (!m || !s->mutex || !s->available) goto fail;
#define SET(k,v) do { if (api.option(m, k, v) < 0) goto fail; } while (0)
    SET("config","no"); SET("load-scripts","no"); SET("ytdl","no");
    SET("terminal","no"); SET("video","no"); SET("audio-display","no");
    SET("sub-auto","no"); SET("audio-file-auto","no"); SET("autoload-files","no");
    SET("cache","no"); SET("demuxer-max-bytes","2097152"); SET("demuxer-readahead-secs","3");
    SET("demuxer","+lavf"); SET("demuxer-lavf-format",formats[codec]);
    SET("demuxer-lavf-o","protocol_whitelist=pagehound");
    SET("audio-pitch-correction","yes");
    if (silent) SET("ao","null");
    char value[64];
    SDL_snprintf(value,sizeof value,"%.6f", start); SET("start",value);
    SDL_snprintf(value,sizeof value,"%.2f", speed); SET("speed",value);
#undef SET
    if (api.init(m) < 0 || api.add(m, "pagehound", s, open_stream) < 0 ||
        api.observe(m, 1, "time-pos", 5) < 0) goto fail;
    const char *args[] = { "loadfile", "pagehound://track", NULL };
    if (api.command(m, 2, args) < 0) goto fail;
    return (uintptr_t)s;
fail:
    ph_stream_close((uintptr_t)s);
    return 0;
}

int64_t ph_stream_wanted(uint64_t id) {
    Stream *s = (Stream *)(uintptr_t)id;
    SDL_LockMutex(s->mutex);
    int64_t result = s->waiting && !s->cancelled ? (int64_t)s->wanted : -1;
    SDL_UnlockMutex(s->mutex);
    return result;
}

void ph_stream_feed(uint64_t id, uint64_t at, const unsigned char *buf, size_t n) {
    Stream *s = (Stream *)(uintptr_t)id;
    SDL_LockMutex(s->mutex);
    if (s->waiting && s->wanted == at && !s->cancelled && n && n <= sizeof s->bytes && n <= s->size - at) {
        s->start = at;
        s->count = n;
        memcpy(s->bytes, buf, n);
        s->waiting = 0;
        SDL_CondBroadcast(s->available);
    }
    SDL_UnlockMutex(s->mutex);
}

// -1 loading, -2 failure, -3 genuine EOF. Never report an initial seek as
// playback or infer completion from an empty network buffer.
double ph_stream_clock(uint64_t id) {
    Stream *s = (Stream *)(uintptr_t)id;
    Event *e;
    while ((e = api.event(s->player, 0))->id) {
        if (e->id == 21) s->running = 1; // MPV_EVENT_PLAYBACK_RESTART
        if (e->id == 22 && e->data) {
            Property *p = e->data;
            if (s->running && p->format == 5 && p->data) s->seconds = *(double *)p->data;
        }
        if (e->id == 7) { // MPV_EVENT_END_FILE, first field is reason
            // A truncated stream is not completion. A very late start
            // inside encoder padding can reach EOF before playback starts.
            int at_end = s->seconds + (s->running ? 0.75 : 0.10) >= s->duration;
            // Headerless VBR MP3 duration may be a bitrate estimate.
            // A clean decoder EOF after consuming the verified final byte
            // also closes a playing track, even when its estimate is long.
            SDL_LockMutex(s->mutex);
            int consumed = s->tail && !s->cancelled;
            SDL_UnlockMutex(s->mutex);
            s->end = (at_end || (s->running && consumed)) && e->data && *(int *)e->data == 0 ? -3 : -2;
        }
        if (e->id == 5 && e->error < 0) s->end = -2;
    }
    return s->end ? s->end : s->running ? s->seconds : -1;
}
