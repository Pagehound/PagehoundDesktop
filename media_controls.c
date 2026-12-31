// SPDX-License-Identifier: AGPL-3.0-only
#include <stdint.h>

#if defined(__APPLE__) || defined(_WIN32) || defined(PH_TEST_TRANSPORT)
#include "native_transport.h"
#elif defined(__linux__)
#include <dlfcn.h>
#include <gio/gio.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>

// The UI thread never opens D-Bus or runs GIO callbacks. Its only shared
// data are transport numbers and a short queue, scoped to one player.
#define ROOT "org.mpris.MediaPlayer2"
#define PLAYER ROOT ".Player"
#define PATH "/org/mpris/MediaPlayer2"
#define COMMANDS 8
enum { PLAYING = 1, SEEK = 2, BACK = 4, FORWARD = 8, DRAG = 16, DISCARD = 32 };
typedef struct {
    uint64_t id;
    int64_t at, length;
    int flags, quarters;
    uint64_t generation;
} Transport;

static struct {
    pthread_mutex_t lock;
    GMainContext *context;
    int started;
    Transport current;
    struct { int64_t action, offset; } queue[COMMANDS];
    unsigned used;
} host = { .lock = PTHREAD_MUTEX_INITIALIZER };

// Resolve the desktop's GIO at runtime, as for the appearance portal.
#define API(X) \
    X(g_main_context_new) X(g_main_context_push_thread_default) \
    X(g_main_context_iteration) X(g_main_context_wakeup) \
    X(g_bus_get_sync) X(g_dbus_connection_set_exit_on_close) \
    X(g_dbus_node_info_new_for_xml) X(g_dbus_connection_register_object) \
    X(g_dbus_connection_unregister_object) X(g_bus_own_name_on_connection) \
    X(g_bus_unown_name) X(g_dbus_connection_emit_signal) \
    X(g_dbus_method_invocation_return_value) X(g_dbus_method_invocation_return_dbus_error) \
    X(g_variant_new) X(g_variant_get) X(g_variant_builder_new) \
    X(g_variant_builder_add) X(g_variant_builder_end) X(g_variant_builder_unref)
#define MEMBER(sym) __typeof__(&sym) sym;
static struct { API(MEMBER) } io;
#define BIND(sym) if (!(io.sym = dlsym(lib, #sym))) return NULL;

#define PROPERTY(n,t) "<property name='" #n "' type='" t "' access='read'/>"
#define METHOD(n) "<method name='" #n "'/>"
static const char xml[] =
    "<node><interface name='" ROOT "'>"
    PROPERTY(CanQuit,"b") PROPERTY(CanRaise,"b") PROPERTY(HasTrackList,"b")
    PROPERTY(Identity,"s") PROPERTY(SupportedUriSchemes,"as") PROPERTY(SupportedMimeTypes,"as")
    "</interface><interface name='" PLAYER "'>"
    METHOD(Play) METHOD(Pause) METHOD(PlayPause) METHOD(Stop) METHOD(Previous) METHOD(Next)
    "<method name='Seek'><arg name='Offset' type='x' direction='in'/></method>"
    "<method name='SetPosition'><arg name='TrackId' type='o' direction='in'/>"
    "<arg name='Position' type='x' direction='in'/></method>"
    "<signal name='Seeked'><arg name='Position' type='x'/></signal>"
    PROPERTY(PlaybackStatus,"s") PROPERTY(Metadata,"a{sv}") PROPERTY(Position,"x")
    PROPERTY(Volume,"d") PROPERTY(Rate,"d") PROPERTY(MinimumRate,"d") PROPERTY(MaximumRate,"d")
    PROPERTY(CanControl,"b") PROPERTY(CanPause,"b") PROPERTY(CanPlay,"b")
    PROPERTY(CanGoPrevious,"b") PROPERTY(CanGoNext,"b") PROPERTY(CanSeek,"b")
    "</interface></node>";

static void track_id(char out[80], uint64_t id) {
    snprintf(out, 80, PATH "/book%llu", (unsigned long long)id);
}

static GVariant *property(Transport t, const char *key) {
    if (!strcmp(key, "Identity")) return io.g_variant_new("s", "Pagehound");
    if (!strcmp(key, "SupportedUriSchemes") || !strcmp(key, "SupportedMimeTypes"))
        return io.g_variant_new("as", NULL);
    if (!strcmp(key, "PlaybackStatus"))
        return io.g_variant_new("s", !t.id ? "Stopped" : t.flags & PLAYING ? "Playing" : "Paused");
    if (!strcmp(key, "Metadata")) {
        if (!t.id) return io.g_variant_new("a{sv}", NULL);
        char path[80];
        track_id(path, t.id);
        GVariantBuilder *b = io.g_variant_builder_new(G_VARIANT_TYPE_VARDICT);
        io.g_variant_builder_add(b, "{sv}", "mpris:trackid", io.g_variant_new("o", path));
        io.g_variant_builder_add(b, "{sv}", "mpris:length", io.g_variant_new("x", t.length));
        io.g_variant_builder_add(b, "{sv}", "xesam:title", io.g_variant_new("s", "Pagehound"));
        GVariant *result = io.g_variant_builder_end(b);
        io.g_variant_builder_unref(b);
        return result;
    }
    if (!strcmp(key, "Position")) return io.g_variant_new("x", t.at);
    if (!strcmp(key, "Volume")) return io.g_variant_new("d", 1.0);
    if (!strcmp(key, "Rate") || !strcmp(key, "MinimumRate") || !strcmp(key, "MaximumRate"))
        return io.g_variant_new("d", t.id ? t.quarters / 4.0 : 1.0);
    if (!strcmp(key, "CanControl")) return io.g_variant_new("b", t.id != 0);
    int enabled = t.id && !(t.flags & DRAG) && (!strcmp(key, "CanPlay") ||
        !strcmp(key, "CanPause") || (!strcmp(key, "CanSeek") && (t.flags & SEEK)) ||
        (!strcmp(key, "CanGoPrevious") && (t.flags & BACK)) ||
        (!strcmp(key, "CanGoNext") && (t.flags & FORWARD)));
    return io.g_variant_new("b", enabled);
}

static Transport snapshot(void) {
    pthread_mutex_lock(&host.lock);
    Transport t = host.current;
    pthread_mutex_unlock(&host.lock);
    return t;
}

static GVariant *get(GDBusConnection *conn, const char *sender, const char *path,
                     const char *interface, const char *key, GError **error, void *owner) {
    Transport t = snapshot();
    if (t.id != (uintptr_t)owner) t = (Transport){0};
    return property(t, key);
}

static void call(GDBusConnection *conn, const char *sender, const char *path,
                 const char *interface, const char *method, GVariant *args,
                 GDBusMethodInvocation *reply, void *owner) {
    Transport t = snapshot();
    int64_t action = 0;
    gint64 offset = 0;
    if (!strcmp(method, "Play")) action = 1;
    else if (!strcmp(method, "Pause") || !strcmp(method, "Stop")) action = 2;
    else if (!strcmp(method, "PlayPause")) action = 3;
    else if (!strcmp(method, "Previous") && (t.flags & BACK)) action = 4;
    else if (!strcmp(method, "Next") && (t.flags & FORWARD)) action = 5;
    else if (t.flags & SEEK) {
        gint64 at = -1;
        if (!strcmp(method, "Seek")) {
            io.g_variant_get(args, "(x)", &offset);
            action = 6;
        } else if (!strcmp(method, "SetPosition")) {
            const char *track;
            char actual[80];
            track_id(actual, t.id);
            io.g_variant_get(args, "(&ox)", &track, &at);
            if (strcmp(actual, track)) at = -1;
        }
        if (at >= 0 && at <= t.length) action = 16 + at;
    }
    pthread_mutex_lock(&host.lock);
    int live = t.id && t.id == (uintptr_t)owner && t.id == host.current.id &&
               t.generation == host.current.generation && !((t.flags | host.current.flags) & DRAG);
    int full = host.used == COMMANDS;
    if (live && action && !full) {
        host.queue[host.used].action = action;
        host.queue[host.used++].offset = offset;
    }
    pthread_mutex_unlock(&host.lock);
    if (!live || full)
        io.g_dbus_method_invocation_return_dbus_error(reply, ROOT ".Busy", "Player unavailable");
    else io.g_dbus_method_invocation_return_value(reply, NULL);
}

static void changed(GDBusConnection *bus, Transport old, Transport now) {
    if (old.id != now.id || old.length != now.length || old.flags != now.flags || old.quarters != now.quarters) {
        const char *keys[] = { "PlaybackStatus", "CanGoNext", "CanGoPrevious", "CanSeek",
                                "CanPlay", "CanPause", "Rate", "MinimumRate", "MaximumRate", NULL };
        GVariantBuilder *b = io.g_variant_builder_new(G_VARIANT_TYPE_VARDICT);
        if (old.id != now.id || old.length != now.length)
            io.g_variant_builder_add(b, "{sv}", "Metadata", property(now, "Metadata"));
        for (int i = 0; keys[i]; i++)
            io.g_variant_builder_add(b, "{sv}", keys[i], property(now, keys[i]));
        io.g_dbus_connection_emit_signal(bus, NULL, PATH, "org.freedesktop.DBus.Properties",
            "PropertiesChanged", io.g_variant_new("(sa{sv}as)", PLAYER, b, NULL), NULL);
        io.g_variant_builder_unref(b);
    }
    if (now.at < old.at || now.at - old.at > 500000 || (!(old.flags & PLAYING) && now.at != old.at))
        io.g_dbus_connection_emit_signal(bus, NULL, PATH, PLAYER, "Seeked",
            io.g_variant_new("(x)", now.at), NULL);
}

static void *serve(void) {
    void *lib = dlopen("libgio-2.0.so.0", RTLD_LOCAL | RTLD_LAZY | RTLD_NODELETE);
    if (!lib) return NULL;
    API(BIND)
    GMainContext *ctx = io.g_main_context_new();
    io.g_main_context_push_thread_default(ctx);
    GDBusConnection *bus = io.g_bus_get_sync(G_BUS_TYPE_SESSION, NULL, NULL);
    if (!bus) return NULL;
    io.g_dbus_connection_set_exit_on_close(bus, FALSE);
    GDBusNodeInfo *node = io.g_dbus_node_info_new_for_xml(xml, NULL);
    if (!node) return NULL;
    static const GDBusInterfaceVTable table = { .method_call = call, .get_property = get };
    char name[96];
    snprintf(name, sizeof name, ROOT ".Pagehound.instance%ld", (long)getpid());
    guint root = 0, player = 0, owned = 0;
    Transport old = {0};
    pthread_mutex_lock(&host.lock);
    host.context = ctx;
    pthread_mutex_unlock(&host.lock);
    // Keep this one thread asleep between bus events and transport changes.
    // Registering fresh callbacks binds queued calls to their original player.
    for (;;) {
        Transport now = snapshot();
        if (now.id != old.id) {
            if (root) io.g_dbus_connection_unregister_object(bus, root);
            if (player) io.g_dbus_connection_unregister_object(bus, player);
            root = player = 0;
            if (now.id) {
                void *owner = (void *)(uintptr_t)now.id;
                root = io.g_dbus_connection_register_object(bus, PATH, node->interfaces[0], &table, owner, NULL, NULL);
                player = io.g_dbus_connection_register_object(bus, PATH, node->interfaces[1], &table, owner, NULL, NULL);
            }
            if (!root || !player) {
                if (root) io.g_dbus_connection_unregister_object(bus, root);
                if (player) io.g_dbus_connection_unregister_object(bus, player);
                if (owned) io.g_bus_unown_name(owned);
                owned = root = player = 0;
            } else if (!owned) {
                owned = io.g_bus_own_name_on_connection(bus, name, G_BUS_NAME_OWNER_FLAGS_DO_NOT_QUEUE,
                                                         NULL, NULL, NULL, NULL);
            } else changed(bus, old, now);
        } else if (owned) changed(bus, old, now);
        old = now;
        io.g_main_context_iteration(ctx, TRUE);
    }
}

static int session_bus(void) {
    const char *address = getenv("DBUS_SESSION_BUS_ADDRESS");
    if (address) return *address != 0;
    const char *dir = getenv("XDG_RUNTIME_DIR");
    if (!dir || *dir != '/') return 0;
    char path[4096];
    struct stat info;
    int len = snprintf(path, sizeof path, "%s/bus", dir);
    return len > 0 && (size_t)len < sizeof path && !stat(path, &info) &&
           S_ISSOCK(info.st_mode) && info.st_uid == geteuid();
}

static void *run(void *unused) {
    if (session_bus()) serve();
    pthread_mutex_lock(&host.lock);
    host.started = -1;
    pthread_mutex_unlock(&host.lock);
    return NULL;
}

int32_t ph_controls_watch(uint64_t id, int64_t at, int64_t length, int32_t flags, int32_t quarters) {
    pthread_mutex_lock(&host.lock);
    if (id && !host.started) {
        host.started = -1;
        pthread_t thread;
        const char *disabled = getenv("PAGEHOUND_NO_MPRIS");
        if ((!disabled || !*disabled || !strcmp(disabled, "0")) &&
            !pthread_create(&thread, NULL, run, NULL)) {
            pthread_detach(thread);
            host.started = 1;
        }
    }
    Transport old = host.current;
    // An in-flight callback may still hold a pre-interruption snapshot
    // even when the book and all advertised capabilities stay the same.
    uint64_t generation = old.generation;
    if (id != old.id || (flags & (DRAG | DISCARD)) || ((flags ^ old.flags) & SEEK)) {
        host.used = 0;
        ++generation;
    }
    flags &= ~DISCARD;
    host.current = (Transport){id, at, length, flags, quarters, generation};
    if (host.context && (id != old.id || flags != old.flags || quarters != old.quarters || length != old.length || at != old.at))
        io.g_main_context_wakeup(host.context);
    int available = host.started == 1;
    pthread_mutex_unlock(&host.lock);
    return available;
}

int64_t ph_controls_take(uint64_t id) {
    int64_t action = 0;
    pthread_mutex_lock(&host.lock);
    if (id && id == host.current.id && host.used) {
        action = host.queue[0].action;
        // Resolve each relative seek after earlier commands have taken
        // effect, including bursts of multiple hardware button presses.
        if (action == 6) {
            int64_t offset = host.queue[0].offset;
            Transport t = host.current;
            int64_t at = offset < -t.at ? 0 : offset > t.length - t.at ? t.length : t.at + offset;
            action = 16 + at;
        }
        memmove(host.queue, host.queue + 1, --host.used * sizeof(host.queue[0]));
    }
    pthread_mutex_unlock(&host.lock);
    return action;
}
#else
int32_t ph_controls_watch(uint64_t id, int64_t at, int64_t length, int32_t flags, int32_t quarters) { return 0; }
int64_t ph_controls_take(uint64_t id) { return 0; }
#endif
