// Device preferences only. Blood owns the clock, solar calculation and all color choices.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

// Bits 0..2 carry the preferences. Bits 3..5 mark individual fields
// unavailable so that a partial reply cannot undo a previous observation.
enum { DARK = 1, CONTRAST = 2, REDUCED = 4,
       NO_SCHEME = 8, NO_CONTRAST = 16, NO_MOTION = 32 };

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

int32_t ph_appearance(void) {
    BOOL animate = TRUE;
    int result = SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &animate, 0)
        ? (animate ? 0 : REDUCED) : NO_MOTION;
    HIGHCONTRASTW contrast = {sizeof contrast, 0, NULL};
    if (!SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof contrast, &contrast, 0)) {
        result |= NO_CONTRAST;
    } else if (contrast.dwFlags & HCF_HIGHCONTRASTON) {
        COLORREF bg = GetSysColor(COLOR_WINDOW);
        return result | CONTRAST |
            (299 * GetRValue(bg) + 587 * GetGValue(bg) + 114 * GetBValue(bg) < 128000 ? DARK : 0);
    }
    DWORD light = 1, size = sizeof light;
    LSTATUS status = RegGetValueW(HKEY_CURRENT_USER,
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
        L"AppsUseLightTheme", RRF_RT_REG_DWORD, NULL, &light, &size);
    if (status == ERROR_FILE_NOT_FOUND || status == ERROR_PATH_NOT_FOUND) return result;
    return result | (status == ERROR_SUCCESS ? (light ? 0 : DARK) : NO_SCHEME);
}

size_t ph_zone_name(char *out, size_t cap) {
    DYNAMIC_TIME_ZONE_INFORMATION info;
    if (GetDynamicTimeZoneInformation(&info) == TIME_ZONE_ID_INVALID) return 0;
    // Windows zone keys differ from IANA names. Ask the system ICU when available.
    HMODULE icu = LoadLibraryExW(L"icu.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!icu) return 0;
    typedef int32_t (*map_zone)(const WCHAR *, int32_t, const char *, WCHAR *, int32_t, int32_t *);
    map_zone map = (map_zone)GetProcAddress(icu, "ucal_getTimeZoneIDForWindowsID");
    WCHAR name[128];
    int32_t status = 0;
    int32_t length = map ? map(info.TimeZoneKeyName, -1, NULL, name, 128, &status) : 0;
    FreeLibrary(icu);
    if (status > 0 || length <= 0 || length >= 128 || !cap) return 0;
    return WideCharToMultiByte(CP_UTF8, 0, name, length, out, (int)cap, NULL, NULL);
}

#elif defined(__APPLE__)
#include <CoreFoundation/CoreFoundation.h>
#include <objc/message.h>
#include <objc/runtime.h>
#define SEND(type, obj, sel) ((type (*)(id,SEL))objc_msgSend)((id)(obj),sel_registerName(sel))

int32_t ph_appearance(void) {
    Boolean synced = CFPreferencesSynchronize(kCFPreferencesAnyApplication, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
    CFPropertyListRef style = CFPreferencesCopyValue(CFSTR("AppleInterfaceStyle"),
        kCFPreferencesAnyApplication, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
    int dark = style && CFEqual(style, CFSTR("Dark"));
    if (style) CFRelease(style);
    id pool = SEND(id, objc_getClass("NSAutoreleasePool"), "new");
    id workspace = SEND(id, objc_getClass("NSWorkspace"), "sharedWorkspace");
    int flags = synced ? (dark ? DARK : 0) : NO_SCHEME;
    if (!workspace) flags |= NO_CONTRAST | NO_MOTION;
    if (SEND(BOOL, workspace, "accessibilityDisplayShouldIncreaseContrast")) flags |= CONTRAST;
    if (SEND(BOOL, workspace, "accessibilityDisplayShouldReduceMotion")) flags |= REDUCED;
    SEND(void, pool, "drain");
    return flags;
}

size_t ph_zone_name(char *out, size_t cap) {
    CFTimeZoneResetSystem();
    CFTimeZoneRef zone = CFTimeZoneCopySystem();
    if (!zone) return 0;
    int ok = CFStringGetCString(CFTimeZoneGetName(zone), out, cap, kCFStringEncodingUTF8);
    CFRelease(zone);
    return ok ? strlen(out) : 0;
}

#else
#include <dlfcn.h>
#include <pthread.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>

// GIO is optional. Keep its code resident because GDBus may run worker
// threads after the last reference to the session bus has been released.
static int32_t portal_preference(void) {
    enum { SESSION = 2 };
    void *lib = dlopen("libgio-2.0.so.0", RTLD_LOCAL | RTLD_LAZY | RTLD_NODELETE);
    if (!lib) return -1;
    void *(*get_bus)(int, void *, void **) = dlsym(lib, "g_bus_get_sync");
    void (*exit_on_close)(void *, int) = dlsym(lib, "g_dbus_connection_set_exit_on_close");
    void *(*call)(void *, const char *, const char *, const char *, const char *, void *,
                  const char *, int, int, void *, void **) = dlsym(lib, "g_dbus_connection_call_sync");
    void *(*variant)(const char *, ...) = dlsym(lib, "g_variant_new");
    void (*unpack)(void *, const char *, ...) = dlsym(lib, "g_variant_get");
    int (*find)(void *, const char *, const char *, ...) = dlsym(lib, "g_variant_lookup");
    void (*release)(void *) = dlsym(lib, "g_variant_unref");
    void (*unref)(void *) = dlsym(lib, "g_object_unref");
    int32_t result = -1;
    if (get_bus && exit_on_close && call && variant && unpack && find && release && unref) {
        void *bus = get_bus(SESSION, NULL, NULL);
        if (bus) {
            exit_on_close(bus, 0);
            const char *names[] = {"org.freedesktop.appearance", NULL};
            void *args = variant("(^as)", names);
            void *reply = call(bus, "org.freedesktop.portal.Desktop", "/org/freedesktop/portal/desktop",
                               "org.freedesktop.portal.Settings", "ReadAll", args, "(a{sa{sv}})", 0, 750, NULL, NULL);
            if (reply) {
                void *settings, *appearance;
                unpack(reply, "(@a{sa{sv}})", &settings);
                if (find(settings, names[0], "@a{sv}", &appearance)) {
                    uint32_t value;
                    result = find(appearance, "color-scheme", "u", &value) ? (value == 1 ? DARK : 0) : NO_SCHEME;
                    result |= find(appearance, "contrast", "u", &value) ? (value == 1 ? CONTRAST : 0) : NO_CONTRAST;
                    result |= find(appearance, "reduced-motion", "u", &value) ? (value == 1 ? REDUCED : 0) : NO_MOTION;
                    release(appearance);
                }
                release(settings);
                release(reply);
            }
            unref(bus);
        }
    }
    dlclose(lib);
    return result;
}

// Only startup waits (at most 75 ms) to avoid flashing the wrong theme.
// Later refreshes start one lookup and collect its reply on the retry tick.
// Neither a slow session bus nor a late reply can block playback or queue work.
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t done = PTHREAD_COND_INITIALIZER;
static int started, pending, ready;
static int32_t preference;

static void *lookup(void *unused) {
    (void)unused;
    int32_t result = portal_preference();
    pthread_mutex_lock(&lock);
    preference = result;
    ready = 1;
    pending = 0;
    pthread_cond_signal(&done);
    pthread_mutex_unlock(&lock);
    return NULL;
}

int32_t ph_appearance(void) {
    struct timespec until;
    if (clock_gettime(CLOCK_REALTIME, &until)) return -1;
    until.tv_nsec += 75000000;
    if (until.tv_nsec >= 1000000000) {
        until.tv_nsec -= 1000000000;
        ++until.tv_sec;
    }
    int32_t result = -2;
    pthread_mutex_lock(&lock);
    if (!pending && !ready) {
        pthread_t worker;
        if (pthread_create(&worker, NULL, lookup, NULL) != 0) {
            result = -1;
        } else {
            pthread_detach(worker);
            pending = 1;
            if (!started) {
                started = 1;
                while (pending && pthread_cond_timedwait(&done, &lock, &until) == 0) {}
            }
        }
    }
    if (ready) {
        result = preference;
        ready = 0;
    }
    pthread_mutex_unlock(&lock);
    return result;
}

size_t ph_zone_name(char *out, size_t cap) {
    char buffer[512];
    const char *zone = getenv("TZ");
    if (!zone) {
        ssize_t n = readlink("/etc/localtime", buffer, sizeof buffer - 1);
        if (n > 0 && n < (ssize_t)sizeof buffer - 1) buffer[n] = 0;
        if (n <= 0 || n >= (ssize_t)sizeof buffer - 1 || !strstr(buffer, "zoneinfo/")) {
            FILE *file = fopen("/etc/timezone", "r");
            if (!file) return 0;
            int ok = fgets(buffer, sizeof buffer, file) != NULL;
            fclose(file);
            if (!ok) return 0;
        }
        zone = buffer;
    }
    if (*zone == ':') ++zone;
    const char *prefix = strstr(zone, "zoneinfo/");
    if (prefix) zone = prefix + strlen("zoneinfo/");
    size_t n = strcspn(zone, "\r\n");
    if (n > cap) return 0;
    memcpy(out, zone, n);
    return n;
}
#endif

// A Windows shortcut may have any working directory.
size_t ph_asset_prefix(char *out, size_t cap) {
#if defined(_WIN32)
    WCHAR path[32768];
    DWORD n = GetModuleFileNameW(NULL, path, 32768);
    if (!n || n >= 32768) return 0;
    while (n && path[n-1] != L'\\' && path[n-1] != L'/') n--;
    if (n) return WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, path, (int)n, out, (int)cap, NULL, NULL);
#else
    (void)out;
    (void)cap;
#endif
    return 0;
}
