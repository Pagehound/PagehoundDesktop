// Pagehound's native audiobook adapter. Decoders have no URL protocols.
// Blood supplies one verified block at a time and owns the playback session.
#define SDL_MAIN_HANDLED
#include <SDL2/SDL.h>
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavfilter/buffersink.h>
#include <libavfilter/buffersrc.h>
#include <libavutil/opt.h>
#include <libavutil/mem.h>
#include <libavutil/sha.h>
#include <stdio.h>
#include <math.h>
#include <string.h>

#ifdef _WIN32
#define API __declspec(dllexport)
#else
#define API __attribute__((visibility("default")))
#endif
// libavutil is private to this library. Keep only two SHA contexts on
// the transfer worker, regardless of the size of the original recording.
typedef struct {
    struct AVSHA *track, *block;
    size_t used;
} TrackDigest;

API void ph_digest_free(void *handle) {
    TrackDigest *d = handle;
    if (!d) return;
    av_free(d->track);
    av_free(d->block);
    av_free(d);
}

API void *ph_digest_start(uint64_t length) {
    TrackDigest *d = av_mallocz(sizeof *d);
    if (!d) return NULL;
    d->track = av_sha_alloc();
    d->block = av_sha_alloc();
    if (!d->track || !d->block || av_sha_init(d->track, 256) || av_sha_init(d->block, 256)) {
        ph_digest_free(d);
        return NULL;
    }
    char prefix[32];
    int n = snprintf(prefix, sizeof prefix, "%llu:", (unsigned long long)length);
    av_sha_update(d->track, (uint8_t *)prefix, n);
    return d;
}

static void digest_hex(struct AVSHA *ctx, uint8_t out[64]) {
    static const char hex[] = "0123456789abcdef";
    uint8_t bytes[32];
    av_sha_final(ctx, bytes);
    for (size_t i=0; i<32; ++i) {
        out[2*i] = hex[bytes[i] >> 4];
        out[2*i+1] = hex[bytes[i] & 15];
    }
}

static void finish_block(TrackDigest *d) {
    uint8_t hex[64];
    digest_hex(d->block, hex);
    av_sha_update(d->track, hex, sizeof hex);
    av_sha_init(d->block, 256);
    d->used = 0;
}

// Same scanner format as track_digest in epub.blood. Network buffers
// can straddle a 512 KiB boundary or end exactly on one.
API void ph_digest_update(void *handle, const uint8_t *bytes, size_t n) {
    TrackDigest *d = handle;
    const size_t block = 512 * 1024;
    while (n) {
        size_t take = n < block-d->used ? n : block-d->used;
        av_sha_update(d->block, bytes, take);
        d->used += take;
        bytes += take;
        n -= take;
        if (d->used == block) finish_block(d);
    }
}

// The track context contains only complete 512 KiB block hashes. A
// checkpoint deliberately excludes bytes in the unfinished block.
API int ph_digest_checkpoint(void *handle, uint8_t out[64]) {
    TrackDigest *d = handle;
    struct AVSHA *snapshot = av_memdup(d->track, av_sha_size);
    if (!snapshot) return 0;
    digest_hex(snapshot, out);
    av_free(snapshot);
    return 1;
}

API int ph_digest_finish(void *handle, const char *expected) {
    TrackDigest *d = handle;
    uint8_t hex[64];
    if (d->used) finish_block(d);
    digest_hex(d->track, hex);
    return !memcmp(hex, expected, sizeof hex);
}

// SDL's PulseAudio backend can cache the old default until a sink itself
// changes. Subscribe to server changes as well, on the same sound server
// SDL is already using. Dispatch only from the caller, without waiting.
#if defined(__linux__) && __has_include(<pulse/pulseaudio.h>)
#include <pulse/pulseaudio.h>
#define PULSE_SYMBOLS(X) \
    X(pa_mainloop_new) X(pa_mainloop_free) X(pa_mainloop_get_api) X(pa_mainloop_iterate) \
    X(pa_context_new) X(pa_context_connect) X(pa_context_disconnect) X(pa_context_unref) \
    X(pa_context_get_state) X(pa_context_set_subscribe_callback) X(pa_context_subscribe) \
    X(pa_context_get_sink_info_by_name) X(pa_operation_unref)
#define FIELD(sym) __typeof__(&sym) sym;
typedef struct {
    PULSE_SYMBOLS(FIELD)
    void *lib;
    pa_mainloop *loop;
    pa_context *context;
    const char *output;
    int watching, changed;
} PulseWatch;
#undef FIELD

static void close_watch(PulseWatch *w) {
    if (w->context) {
        w->pa_context_disconnect(w->context);
        w->pa_context_unref(w->context);
    }
    if (w->loop) w->pa_mainloop_free(w->loop);
    if (w->lib) SDL_UnloadObject(w->lib);
    *w = (PulseWatch){0};
}

static void open_watch(PulseWatch *w, const char *output) {
    w->lib = SDL_LoadObject("libpulse.so.0");
    if (!w->lib) return;
#define RESOLVE(sym) if (!(w->sym = SDL_LoadFunction(w->lib, #sym))) goto fail;
    PULSE_SYMBOLS(RESOLVE)
#undef RESOLVE
    w->output = output;
    w->loop = w->pa_mainloop_new();
    if (!w->loop) goto fail;
    w->context = w->pa_context_new(w->pa_mainloop_get_api(w->loop), "Pagehound");
    if (w->context && !w->pa_context_connect(w->context, NULL, PA_CONTEXT_NOAUTOSPAWN, NULL)) return;
fail:
    close_watch(w);
}
#undef PULSE_SYMBOLS

static void sink_info(pa_context *ctx, const pa_sink_info *sink, int end, void *data) {
    PulseWatch *w = data;
    if (sink && sink->description && strcmp(sink->description, w->output)) w->changed = 1;
}

static void server_change(pa_context *ctx, pa_subscription_event_type_t type, uint32_t index, void *data) {
    PulseWatch *w = data;
    pa_operation *op = w->pa_context_get_sink_info_by_name(ctx, NULL, sink_info, w);
    if (op) w->pa_operation_unref(op);
}

// -1 means use the SDL default query instead.
static int output_switched(PulseWatch *w) {
    if (!w->loop) return -1;
    for (int i = 0; i < 8; ++i) {
        if (w->pa_mainloop_iterate(w->loop, 0, NULL) <= 0) break;
    }
    pa_context_state_t state = w->pa_context_get_state(w->context);
    if (!PA_CONTEXT_IS_GOOD(state)) {
        int changed = w->changed;
        close_watch(w);
        return changed ? 1 : -1;
    }
    if (!w->watching && state == PA_CONTEXT_READY) {
        w->watching = 1;
        w->pa_context_set_subscribe_callback(w->context, server_change, w);
        pa_operation *op = w->pa_context_subscribe(w->context, PA_SUBSCRIPTION_MASK_SERVER, NULL, NULL);
        if (!op) { close_watch(w); return -1; }
        w->pa_operation_unref(op);
        // Cover a change between opening the decoder and subscribing.
        server_change(w->context, PA_SUBSCRIPTION_EVENT_SERVER, 0, w);
    }
    return w->changed;
}
#else
typedef struct { int unused; } PulseWatch;
static void close_watch(PulseWatch *w) {}
static void open_watch(PulseWatch *w, const char *output) {}
static int output_switched(PulseWatch *w) { return -1; }
#endif

static const char *const formats[] = {"mp3", "mov", "ogg", "flac", "wav", "aac"};
// Only exact packet offsets and timestamps leave the worker. The Blood
// owner keeps at most one track in memory, never compressed audio or URLs.
typedef struct { int64_t pos, pts; } Anchor;
#define MAX_ANCHORS 8192
typedef struct {
    Anchor *anchors;
    uint64_t used;
    SDL_mutex *mutex;
    SDL_cond *available;
    SDL_Thread *worker;
    SDL_AudioDeviceID device;
    char *output;
    PulseWatch watch;
    uint32_t checked;
    int codec, waiting, cancelled, end, tail;
    uint64_t size, cursor, start, count, wanted, queued;
    double offset, duration, speed;
    unsigned char bytes[262144];
} Stream;

static int read_block(void *user, uint8_t *out, int n) {
    Stream *s = user;
    SDL_LockMutex(s->mutex);
    while (!s->cancelled && s->cursor < s->size &&
           (s->cursor < s->start || s->cursor >= s->start + s->count)) {
        s->waiting = 1;
        s->wanted = s->cursor;
        SDL_CondWait(s->available, s->mutex);
    }
    if (s->cancelled) n = AVERROR_EXIT;
    else if (s->cursor == s->size) n = AVERROR_EOF;
    else {
        uint64_t offset = s->cursor - s->start;
        if ((uint64_t)n > s->count - offset) n = (int)(s->count - offset);
        memcpy(out, s->bytes + offset, n);
        s->cursor += n;
        if (s->cursor == s->size) s->tail = 1;
    }
    SDL_UnlockMutex(s->mutex);
    return n;
}

static int64_t seek_block(void *user, int64_t pos, int whence) {
    Stream *s = user;
    whence &= ~AVSEEK_FORCE;
    if (whence == AVSEEK_SIZE) return (int64_t)s->size;
    if (whence != SEEK_SET && whence != SEEK_CUR && whence != SEEK_END) return -1;
    int64_t base = whence == SEEK_SET ? 0 : (int64_t)(whence == SEEK_CUR ? s->cursor : s->size);
    if (pos < -base || pos > (int64_t)s->size - base) return -1;
    s->cursor = base + pos;
    if (s->cursor < s->size) s->tail = 0;
    return (int64_t)s->cursor;
}

typedef struct {
    AVIOContext *io;
    AVFormatContext *file;
    AVCodecContext *decoder;
    AVFilterGraph *graph;
    AVFilterContext *src, *sink;
    AVFrame *input, *output;
    AVPacket *packet;
    AVRational timebase;
    AVStream *indexed;
    int64_t origin, samples;
    int rate, format, errors;
    AVChannelLayout channels;
    double position;
} Reader;

static void dispose(Reader *r) {
    avfilter_graph_free(&r->graph);
    av_channel_layout_uninit(&r->channels);
    av_packet_free(&r->packet);
    av_frame_free(&r->input);
    av_frame_free(&r->output);
    avcodec_free_context(&r->decoder);
    avformat_close_input(&r->file);
    if (r->io) av_freep(&r->io->buffer);
    avio_context_free(&r->io);
}

static int open_input(Reader *r, int codec, void *user, int (*read_fn)(void *,uint8_t *,int),
                      int64_t (*seek_fn)(void *,int64_t,int)) {
    if (codec < 0 || codec >= 6) return -1;
    av_log_set_level(AV_LOG_QUIET);
    const AVInputFormat *fmt = av_find_input_format(formats[codec]);
    AVFormatContext *f = r->file = avformat_alloc_context();
    if (!f || !fmt) return -1;
    uint8_t *buf = av_malloc(32768);
    if (!buf) return -1;
    r->io = avio_alloc_context(buf, 32768, 0, user, read_fn, NULL, seek_fn);
    if (!r->io) { av_free(buf); return -1; }
    f->pb = r->io;
    f->flags |= AVFMT_FLAG_CUSTOM_IO;
    f->max_streams = 32;
    f->probesize = 524288;
    f->max_analyze_duration = 300000;
    AVDictionary *opts = NULL;
    if (codec == 1 && read_fn == read_block) av_dict_set(&opts, "ignore_chapters", "1", 0);
    int status = avformat_open_input(&r->file, NULL, fmt, &opts);
    av_dict_free(&opts);
    if (status < 0) return -1;
    // Before stream analysis FFmpeg sets bit_rate for Xing VBR headers
    // only. Info-tagged constant-rate files support precise byte seeking.
    // A Xing TOC has only 100 entries with 8-bit offsets. Never seed the
    // frame index from it, or the spoken position can drift by seconds.
    if (codec == 0 && f->nb_streams && f->streams[0]->duration > 0 &&
        f->streams[0]->codecpar->bit_rate == 0) f->flags |= AVFMT_FLAG_FAST_SEEK;
    if (avformat_find_stream_info(f, NULL) < 0) return -1;
    return av_find_best_stream(f, AVMEDIA_TYPE_AUDIO, -1, -1, NULL, 0);
}

static int append(Reader *r, AVFilterContext **last, const char *name, const char *options) {
    AVFilterContext *next;
    const AVFilter *filter = avfilter_get_by_name(name);
    if (!filter || avfilter_graph_create_filter(&next, filter, NULL, options, NULL, r->graph) < 0 ||
        (*last && avfilter_link(*last, 0, next, 0) < 0)) return -1;
    *last = next;
    return 0;
}

// Resample and change tempo without transposing the narration.
static int configure(Reader *r, AVFrame *frame, double speed) {
    char layout[128], options[320];
    const char *fmt = av_get_sample_fmt_name(frame->format);
    if (!fmt || frame->ch_layout.nb_channels < 1 || frame->ch_layout.nb_channels > 8) return -1;
    int len = av_channel_layout_describe(&frame->ch_layout, layout, sizeof layout);
    if (len < 0 || len >= (int)sizeof layout) return -1;
    snprintf(options, sizeof options, "time_base=1/%d:sample_rate=%d:sample_fmt=%s:channel_layout=%s",
             frame->sample_rate, frame->sample_rate, fmt, layout);
    r->rate = frame->sample_rate;
    r->format = frame->format;
    r->samples = 0;
    av_channel_layout_uninit(&r->channels);
    if (av_channel_layout_copy(&r->channels, &frame->ch_layout) < 0) return -1;
    r->graph = avfilter_graph_alloc();
    if (!r->graph) return -1;
    r->graph->nb_threads = 1;
    AVFilterContext *last = NULL;
    if (append(r, &last, "abuffer", options)) return -1;
    r->src = last;
    if (speed > 2) {
        if (append(r, &last, "atempo", "2")) return -1;
        speed /= 2;
    }
    if (speed != 1) {
        int n = (int)(speed * 1000 + 0.5);
        snprintf(options, sizeof options, "%d/1000", n);
        if (append(r, &last, "atempo", options)) return -1;
    }
    if (append(r, &last, "aformat", "sample_fmts=s16:sample_rates=48000:channel_layouts=stereo") ||
        append(r, &last, "abuffersink", NULL)) return -1;
    r->sink = last;
    return avfilter_graph_config(r->graph, NULL);
}

static int cancelled(Stream *s) {
    SDL_LockMutex(s->mutex);
    int stop = s->cancelled;
    SDL_UnlockMutex(s->mutex);
    return stop;
}
static int output(Reader *r, Stream *s, AVFrame *input) {
    if (av_buffersrc_add_frame_flags(r->src, input, 0) < 0) return -1;
    for (;;) {
        int ret = av_buffersink_get_frame(r->sink, r->output);
        if (ret == (input ? AVERROR(EAGAIN) : AVERROR_EOF)) return 0;
        if (ret < 0) return -1;
        while (SDL_GetQueuedAudioSize(s->device) > 960000) {
            if (cancelled(s)) return -1;
            SDL_Delay(5);
        }
        uint32_t bytes = (uint32_t)r->output->nb_samples * 4;
        SDL_LockMutex(s->mutex);
        int ok = !s->cancelled && SDL_QueueAudio(s->device, r->output->data[0], bytes) == 0;
        if (ok) s->queued += bytes;
        SDL_UnlockMutex(s->mutex);
        av_frame_unref(r->output);
        if (!ok) return -1;
    }
}

static int decode(Reader *r, Stream *s, AVPacket *packet) {
    int sent = avcodec_send_packet(r->decoder, packet);
    if (packet && sent == AVERROR_INVALIDDATA && ++r->errors <= 16) return 0;
    if (sent < 0) return -1;
    AVFrame *f = r->input;
    for (;;) {
        int ret = avcodec_receive_frame(r->decoder, f);
        if (ret == (packet ? AVERROR(EAGAIN) : AVERROR_EOF)) return 0;
        if (packet && ret == AVERROR_INVALIDDATA && ++r->errors <= 16) continue;
        if (ret < 0 || f->sample_rate <= 0 || cancelled(s)) return -1;
        r->errors = 0;
        if (f->best_effort_timestamp != AV_NOPTS_VALUE)
            r->position = ((double)f->best_effort_timestamp - r->origin) * av_q2d(r->timebase);
        double skip = (s->offset - r->position) * f->sample_rate;
        r->position += (double)f->nb_samples / f->sample_rate;
        if (skip < f->nb_samples) {
            if (f->ch_layout.order == AV_CHANNEL_ORDER_UNSPEC)
                av_channel_layout_default(&f->ch_layout, f->ch_layout.nb_channels);
            if (r->graph && (r->rate != f->sample_rate || r->format != f->format ||
                av_channel_layout_compare(&r->channels, &f->ch_layout))) {
                if (output(r, s, NULL)) return -1;
                avfilter_graph_free(&r->graph);
            }
            if (!r->graph && configure(r, f, s->speed) < 0) return -1;
            if (skip >= 1) {
                int planes = av_sample_fmt_is_planar(f->format) ? f->ch_layout.nb_channels : 1;
                int step = av_get_bytes_per_sample(f->format) * (planes == 1 ? f->ch_layout.nb_channels : 1);
                for (int i = 0; i < planes; ++i) f->extended_data[i] += (int)skip * step;
                f->nb_samples -= (int)skip;
            }
            f->pts = r->samples;
            r->samples += f->nb_samples;
            if (output(r, s, f)) return -1;
        }
        av_frame_unref(f);
    }
}

static void save_index(Stream *s, AVStream *st) {
    if (!st || !s->anchors) return;
    int count = avformat_index_get_entries_count(st);
    if (count <= 0) return;
    // Repeated seeks add a dense cluster of packets near the new time.
    // Keep one anchor per time bucket plus the last known frame, so those
    // clusters cannot progressively push older parts out of the index.
    const AVIndexEntry *last = avformat_index_get_entry(st, count - 1);
    if (!last || last->timestamp < 0) return;
    int64_t second = av_rescale_q(1, (AVRational){1,1}, st->time_base);
    int64_t interval = last->timestamp / (MAX_ANCHORS - 1) + 1;
    if (interval < second) interval = second;
    int64_t bucket = -1;
    size_t n = 0;
    for (int i = 0; i < count && n < MAX_ANCHORS; ++i) {
        const AVIndexEntry *e = avformat_index_get_entry(st, i);
        if (!e || !(e->flags & AVINDEX_KEYFRAME) || e->timestamp < 0 ||
            e->pos < 0 || (uint64_t)e->pos >= s->size) continue;
        if (e->timestamp / interval == bucket && i + 1 < count) continue;
        bucket = e->timestamp / interval;
        s->anchors[n++] = (Anchor){ e->pos, e->timestamp };
    }
    s->used = n;
}

static int play(Reader *r, Stream *s) {
    int index = open_input(r, s->codec, s, read_block, seek_block);
    if (index < 0) return -1;
    for (unsigned i = 0; i < r->file->nb_streams; ++i)
        if (i != (unsigned)index) r->file->streams[i]->discard = AVDISCARD_ALL;
    AVStream *stream = r->file->streams[index];
    const AVCodec *codec = avcodec_find_decoder(stream->codecpar->codec_id);
    r->decoder = avcodec_alloc_context3(codec);
    r->input = av_frame_alloc();
    r->output = av_frame_alloc();
    r->packet = av_packet_alloc();
    if (!codec || !r->decoder || !r->input || !r->output || !r->packet ||
        avcodec_parameters_to_context(r->decoder, stream->codecpar) < 0) return -1;
    r->decoder->thread_count = 1;
    r->decoder->pkt_timebase = r->timebase = stream->time_base;
    if (avcodec_open2(r->decoder, codec, NULL) < 0) return -1;
    r->origin = stream->start_time == AV_NOPTS_VALUE ? 0 : stream->start_time;
    if (s->codec == 0 && !(r->file->flags & AVFMT_FLAG_FAST_SEEK)) {
        r->indexed = stream;
        for (size_t i = 0; i < s->used; ++i) {
            Anchor a = s->anchors[i];
            if (a.pos >= 0 && (uint64_t)a.pos < s->size && a.pts >= 0)
                av_add_index_entry(stream, a.pos, a.pts, 0, 0, AVINDEX_KEYFRAME);
        }
    }
    if (s->offset > 0.25) {
        int64_t at = av_rescale_q((int64_t)((s->offset - 0.25)*AV_TIME_BASE), AV_TIME_BASE_Q, r->timebase);
        if (at < 0 || r->origin > INT64_MAX - at ||
            av_seek_frame(r->file, index, r->origin + at, AVSEEK_FLAG_BACKWARD) < 0) return -1;
        avcodec_flush_buffers(r->decoder);
        r->position = s->offset - 0.25;
    }
    int rc = AVERROR_EXIT;
    while (!cancelled(s) && (rc = av_read_frame(r->file, r->packet)) >= 0) {
        if (r->packet->stream_index == index && decode(r, s, r->packet)) return -1;
        av_packet_unref(r->packet);
    }
    if (cancelled(s) || rc != AVERROR_EOF || decode(r, s, NULL)) return -1;
    return r->graph ? output(r, s, NULL) : 0;
}

static int SDLCALL worker(void *user) {
    Stream *s = user;
    Reader r = {0};
    int rc = play(&r, s);
    save_index(s, r.indexed);
    dispose(&r);
    SDL_LockMutex(s->mutex);
    double played = s->offset + s->queued * s->speed / 192000.0;
    // A headerless VBR file can outlast or undershoot the server estimate.
    int complete = s->queued ? (s->tail || played + 0.75 >= s->duration) : s->offset + 0.10 >= s->duration;
    s->end = !rc && complete ? -3 : -2;
    SDL_UnlockMutex(s->mutex);
    return 0;
}

API int32_t ph_stream_available(void) { return 1; }
API void ph_stream_close(uint64_t id, uint8_t *out, size_t len) {
    Stream *s = (Stream *)(uintptr_t)id;
    if (!s) return;
    if (s->worker) {
        SDL_LockMutex(s->mutex);
        s->cancelled = 1;
        SDL_CondBroadcast(s->available);
        SDL_UnlockMutex(s->mutex);
        SDL_WaitThread(s->worker, NULL);
    }
    if (s->anchors && out && len >= sizeof(uint64_t) + sizeof(Anchor) * s->used) {
        memcpy(out, &s->used, sizeof(uint64_t));
        memcpy(out + sizeof(uint64_t), s->anchors, sizeof(Anchor) * s->used);
    }
    SDL_free(s->anchors);
    if (s->device) SDL_CloseAudioDevice(s->device);
    close_watch(&s->watch);
    SDL_free(s->output);
    if (s->available) SDL_DestroyCond(s->available);
    if (s->mutex) SDL_DestroyMutex(s->mutex);
    SDL_memset(s->bytes, 0, sizeof s->bytes);
    SDL_free(s);
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
}

// Open a known default by name. On removal the named stream stops instead
// of following a system fallback to the speakers. Some SDL backends have
// no named default. Keep their ordinary open path and explicit overrides.
static char *default_output(void) {
    SDL_AudioSpec spec = {0};
    char *name = NULL;
    if (SDL_GetDefaultAudioInfo(&name, &spec, 0) == 0 && name && *name) return name;
    SDL_free(name);
    return NULL;
}

static char *named_output(void) {
    const char *driver = SDL_GetCurrentAudioDriver();
    if (!driver || SDL_getenv("SDL_AUDIO_DEVICE_NAME") ||
        (!strcmp(driver, "pulseaudio") && SDL_getenv("PULSE_SINK")) ||
        (!strcmp(driver, "alsa") && SDL_getenv("AUDIODEV"))) return NULL;
    char *name = default_output();
    if (!name) return NULL;
    int count = SDL_GetNumAudioDevices(0);
    for (int i = 0; i < count; ++i) {
        const char *candidate = SDL_GetAudioDeviceName(i, 0);
        if (candidate && !strcmp(candidate, name)) return name;
    }
    SDL_free(name);
    return NULL;
}

// Opaque comparison only. Neither the name nor the number is persisted.
API uint64_t ph_stream_route(uint64_t id) {
    Stream *s = (Stream *)(uintptr_t)id;
    if (!s || !s->output) return 0;
    uint64_t key = UINT64_C(14695981039346656037);
    for (const unsigned char *p = (const unsigned char *)s->output; *p; ++p)
        key = (key ^ *p) * UINT64_C(1099511628211);
    return key ? key : 1;
}

API uint64_t ph_stream_open(uint64_t size, int32_t codec, double start, double duration, double speed, int32_t silent,
                            const uint8_t *saved, size_t len) {
    if (codec < 0 || codec >= 6 || !size || size > INT64_MAX ||
        !(start >= 0 && duration > 0 && start <= duration + 0.001 && duration < 1e9 && speed >= 0.5 && speed <= 4)) return 0;
    SDL_SetMainReady();
    if (silent && !SDL_SetHintWithPriority("SDL_AUDIODRIVER", "dummy", SDL_HINT_OVERRIDE)) return 0;
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) return 0;
    Stream *s = SDL_calloc(1, sizeof *s);
    if (!s) { SDL_QuitSubSystem(SDL_INIT_AUDIO); return 0; }
    s->size = size;
    s->offset = start > duration ? duration : start;
    s->duration = duration;
    s->speed = speed;
    s->codec = codec;
    if (codec == 0 && saved && len >= sizeof(uint64_t) + sizeof(Anchor) * MAX_ANCHORS) {
        s->anchors = SDL_malloc(sizeof(Anchor) * MAX_ANCHORS);
        if (s->anchors) {
            memcpy(&s->used, saved, sizeof(uint64_t));
            if (s->used > MAX_ANCHORS) s->used = 0;
            memcpy(s->anchors, saved + sizeof(uint64_t), sizeof(Anchor) * s->used);
        }
    }
    s->mutex = SDL_CreateMutex();
    s->available = SDL_CreateCond();
    SDL_AudioSpec spec = { .freq=48000, .format=AUDIO_S16SYS, .channels=2, .samples=512 };
    if (!s->mutex || !s->available || (silent && (!SDL_GetCurrentAudioDriver() ||
        strcmp(SDL_GetCurrentAudioDriver(), "dummy")))) goto fail;
    if (!silent) s->output = named_output();
    s->checked = SDL_GetTicks();
    s->device = SDL_OpenAudioDevice(s->output, 0, &spec, NULL, 0);
    if (!s->device) goto fail;
    if (s->output && !strcmp(SDL_GetCurrentAudioDriver(), "pulseaudio")) open_watch(&s->watch, s->output);
    SDL_PauseAudioDevice(s->device, 0);
    s->worker = SDL_CreateThread(worker, "audiobook", s);
    if (s->worker) return (uintptr_t)s;
fail:
    ph_stream_close((uintptr_t)s, NULL, 0);
    return 0;
}
API int64_t ph_stream_wanted(uint64_t id) {
    Stream *s = (Stream *)(uintptr_t)id;
    SDL_LockMutex(s->mutex);
    int64_t result = s->waiting && !s->cancelled ? (int64_t)s->wanted : -1;
    SDL_UnlockMutex(s->mutex);
    return result;
}

API void ph_stream_feed(uint64_t id, uint64_t at, const unsigned char *buf, size_t n) {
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

// A stalled download cannot advance this clock. EOF waits for the device.
API double ph_stream_clock(uint64_t id) {
    Stream *s = (Stream *)(uintptr_t)id;
    // Ask for the system default sparingly and never under the decoder
    // lock. A named stream may remain alive on the previous output.
    int switched = output_switched(&s->watch);
    if (switched > 0) return -4;
    if (switched < 0 && s->output && SDL_GetTicks() - s->checked >= 1000) {
        // An exclusive device can be busy while we hold it. A failed
        // lookup is inconclusive. SDL_AUDIO_STOPPED is still definitive.
        char *name = default_output();
        int changed = name && strcmp(name, s->output);
        SDL_free(name);
        s->checked = SDL_GetTicks();
        if (changed) return -4;
    }
    SDL_LockMutex(s->mutex);
    uint32_t pending = SDL_GetQueuedAudioSize(s->device);
    uint64_t played = s->queued > pending ? s->queued - pending : 0;
    if (SDL_GetAudioDeviceStatus(s->device) == SDL_AUDIO_STOPPED) {
        SDL_UnlockMutex(s->mutex);
        return -4;
    }
    double time = s->end && !pending ? s->end :
        played ? s->offset + played * s->speed / 192000.0 : -1;
    SDL_UnlockMutex(s->mutex);
    return time;
}

static int read_local(void *user, uint8_t *out, int size) {
    int n = (int)SDL_RWread(user, out, 1, size);
    return n ? n : AVERROR_EOF;
}
static int64_t seek_local(void *user, int64_t offset, int whence) {
    whence &= ~AVSEEK_FORCE;
    if (whence == AVSEEK_SIZE) return SDL_RWsize(user);
    if (whence == SEEK_SET) return SDL_RWseek(user, offset, RW_SEEK_SET);
    if (whence == SEEK_CUR) return SDL_RWseek(user, offset, RW_SEEK_CUR);
    if (whence == SEEK_END) return SDL_RWseek(user, offset, RW_SEEK_END);
    return -1;
}

// File metadata stays local. Fixed-width title and artist slots are followed
// by a length-prefixed picture. No FFmpeg URL handler is ever enabled.
API double ph_probe(const char *name, size_t n, int32_t codec, uint8_t *out, size_t capacity) {
    if (!n || n > 131072 || memchr(name, 0, n) || capacity < 2052) return 0;
    char *path = SDL_malloc(n + 1);
    if (!path) return 0;
    memcpy(path, name, n);
    path[n] = 0;
    SDL_RWops *file = SDL_RWFromFile(path, "rb");
    SDL_free(path);
    if (!file) return 0;
    Reader r = {0};
    int index = open_input(&r, codec, file, read_local, seek_local);
    double seconds = 0;
    if (index >= 0) {
        AVStream *a = r.file->streams[index];
        if (a->duration > 0) seconds = a->duration * av_q2d(a->time_base);
        else if (r.file->duration > 0) seconds = (double)r.file->duration / AV_TIME_BASE;
        for (int i = 0; i < 2; ++i) {
            const char *key = i ? "artist" : "title";
            AVDictionaryEntry *tag = av_dict_get(r.file->metadata, key, NULL, 0);
            if (!tag) tag = av_dict_get(a->metadata, key, NULL, 0);
            if (tag && strlen(tag->value) < 1024)
                memcpy(out + 1024 * i, tag->value, strlen(tag->value));
        }
        for (unsigned i = 0; i < r.file->nb_streams; ++i) {
            const AVPacket *pic = &r.file->streams[i]->attached_pic;
            if (pic->size <= 0 || (size_t)pic->size > capacity - 2052) continue;
            for (int j = 0; j < 4; ++j) out[2048+j] = (uint8_t)(pic->size >> (8*j));
            memcpy(out + 2052, pic->data, pic->size);
            break;
        }
    }
    dispose(&r);
    SDL_RWclose(file);
    return seconds;
}
