// The window thread calls the system file chooser. Each result is terminated
// separately; a path containing a newline cannot select another file.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static int add_path(char *out, size_t cap, size_t *used, const char *path) {
    if (!path || !*path) return 0;
    size_t n = strlen(path) + 1;
    if (n > cap - *used) return 0;
    memcpy(out + *used, path, n);
    *used += n;
    return 1;
}

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commdlg.h>

int32_t ph_pick(char *out, size_t cap) {
    const DWORD len = 1024 * 512;
    WCHAR *names = calloc(len, sizeof(WCHAR));
    if (!names) return -1;
    OPENFILENAMEW picker = {0};
    picker.lStructSize = sizeof(picker);
    picker.hwndOwner = GetActiveWindow();
    picker.lpstrFilter = L"Books and recordings\0*.epub;*.mp3;*.m4b;*.m4a\0";
    picker.lpstrFile = names;
    picker.nMaxFile = len - 1;
    picker.lpstrTitle = L"Choose a book or recording";
    picker.Flags = OFN_HIDEREADONLY | OFN_EXPLORER | OFN_ALLOWMULTISELECT | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST;
    int result = -1;
    if (!GetOpenFileNameW(&picker)) {
        result = CommDlgExtendedError() ? -1 : 0;
        goto finish;
    }
    size_t root = wcslen(names);
    const WCHAR *next = names + root + 1;
    int many = *next != 0;
    if (!many) next = names;
    size_t used = 0;
    for (; *next; next += wcslen(next) + 1) {
        size_t count = root + wcslen(next) + 2;
        WCHAR *full = calloc(count, sizeof(WCHAR));
        if (!full) goto finish;
        if (many) {
            wcscpy(full, names);
            if (root && names[root-1] != L'\\') wcscat(full, L"\\");
        }
        wcscat(full, next);
        int n = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, full, -1, out + used, (int)(cap-used), NULL, NULL);
        free(full);
        if (n <= 0 || (size_t)n > cap-used) goto finish;
        used += (size_t)n;
    }
    result = (int)used;
finish:
    free(names);
    return result;
}
#elif defined(__APPLE__)
// NSOpenPanel is modal and runs on AppKit's main thread. The native Blood
// event loop has already initialized NSApplication through SDL.
#include <objc/message.h>
#include <objc/runtime.h>
#define SEND(type, obj, sel) ((type (*)(id,SEL))objc_msgSend)((id)(obj),sel_registerName(sel))
int32_t ph_pick(char *out, size_t cap) {
    id pool = SEND(id, objc_getClass("NSAutoreleasePool"), "new");
    id panel = SEND(id, objc_getClass("NSOpenPanel"), "openPanel");
    int result = -1;
    if (panel) {
        ((void (*)(id,SEL,BOOL))objc_msgSend)(panel,sel_registerName("setAllowsMultipleSelection:"),YES);
        id types = SEND(id, objc_getClass("NSMutableArray"), "array");
        const char *extensions[] = {"epub", "mp3", "m4a", "m4b"};
        for (size_t i = 0; i < sizeof extensions / sizeof extensions[0]; ++i) {
            id ext = ((id (*)(id,SEL,const char *))objc_msgSend)(
                (id)objc_getClass("NSString"),sel_registerName("stringWithUTF8String:"),extensions[i]);
            ((void (*)(id,SEL,id))objc_msgSend)(types,sel_registerName("addObject:"),ext);
        }
        ((void (*)(id,SEL,id))objc_msgSend)(panel,sel_registerName("setAllowedFileTypes:"),types);
        result = 0;
        if (SEND(long, panel, "runModal") == 1) {
            id urls = SEND(id, panel, "URLs");
            unsigned long count = SEND(unsigned long, urls, "count");
            size_t used = 0;
            for (unsigned long i = 0; i < count; ++i) {
                id url = ((id (*)(id,SEL,unsigned long))objc_msgSend)(urls,sel_registerName("objectAtIndex:"),i);
                if (!SEND(BOOL, url, "isFileURL") ||
                    !add_path(out, cap, &used, SEND(const char *, url, "fileSystemRepresentation"))) {
                    result = -1;
                    break;
                }
                result = (int)used;
            }
        }
    }
    SEND(void, pool, "drain");
    return result;
}
#else
#include <dlfcn.h>
typedef struct Link { char *name; struct Link *next; } Link;
#define GTK(ret, name, args) ret (*name) args = dlsym(gtk, #name); if (!name) return -1
int32_t ph_pick(char *out, size_t cap) {
    // Keep GTK loaded after initialization. It registers process-wide types.
    static void *gtk;
    if (!gtk) gtk = dlopen("libgtk-3.so.0", RTLD_LAZY | RTLD_LOCAL);
    if (!gtk) return -1;
    GTK(int, gtk_init_check, (int *, char ***));
    GTK(void *, gtk_file_chooser_native_new, (const char *, void *, int, const char *, const char *));
    GTK(void, gtk_file_chooser_set_select_multiple, (void *, int));
    GTK(void *, gtk_file_filter_new, (void));
    GTK(void, gtk_file_filter_set_name, (void *, const char *));
    GTK(void, gtk_file_filter_add_pattern, (void *, const char *));
    GTK(void, gtk_file_chooser_add_filter, (void *, void *));
    GTK(int, gtk_native_dialog_run, (void *));
    GTK(void, gtk_native_dialog_destroy, (void *));
    GTK(void *, gdk_display_get_default, (void));
    GTK(void, gdk_display_flush, (void *));
    GTK(int, g_main_context_iteration, (void *, int));
    GTK(Link *, gtk_file_chooser_get_filenames, (void *));
    GTK(void, g_object_unref, (void *));
    GTK(void, g_slist_free_full, (Link *, void (*)(void *)));
    GTK(void, g_free, (void *));
    if (!gtk_init_check(NULL, NULL)) return -1;
    void *picker = gtk_file_chooser_native_new("Choose a book or recording", NULL, 0, "Choose", "Cancel");
    if (!picker) return -1;
    gtk_file_chooser_set_select_multiple(picker, 1);
    void *filter = gtk_file_filter_new();
    gtk_file_filter_set_name(filter, "Books and recordings");
    // GPatternSpec has no bracket classes. Include each case permutation.
    const char *types[] = {"*.epub", "*.mp3", "*.m4a", "*.m4b"};
    for (size_t i = 0; i < sizeof types / sizeof types[0]; ++i) {
        for (unsigned mask = 0; mask < (i == 0 ? 16u : 4u); ++mask) {
            char pattern[7];
            strcpy(pattern, types[i]);
            unsigned bit = 1;
            for (char *p = pattern + 2; *p; ++p) {
                if (*p >= 'a' && *p <= 'z') {
                    if (mask & bit) *p -= 'a' - 'A';
                    bit <<= 1;
                }
            }
            gtk_file_filter_add_pattern(filter, pattern);
        }
    }
    gtk_file_chooser_add_filter(picker, filter);
    int result = 0;
    if (gtk_native_dialog_run(picker) == -3) {
        Link *names = gtk_file_chooser_get_filenames(picker);
        size_t used = 0;
        for (Link *p = names; p; p = p->next) {
            if (!add_path(out, cap, &used, p->name)) { result = -1; break; }
            result = (int)used;
        }
        g_slist_free_full(names, g_free);
    }
    gtk_native_dialog_destroy(picker);
    g_object_unref(picker);
    // SDL owns the outer event loop. Deliver queued dialog destruction and
    // flush GTK's independent connection before returning to that loop.
    for (int i = 0; i < 64 && g_main_context_iteration(NULL, 0); ++i) {}
    gdk_display_flush(gdk_display_get_default());
    return result;
}
#endif

// The suggested name is one short, sanitized component. The export worker
// checks again at publication that the chosen file does not already exist.
static int choose_save(const char *name, char *out, size_t cap) {
#ifdef _WIN32
    WCHAR path[32768];
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, name, -1, path, 32768)) return -1;
    OPENFILENAMEW picker = {0};
    picker.lStructSize = sizeof picker;
    picker.hwndOwner = GetActiveWindow();
    picker.lpstrFile = path;
    picker.nMaxFile = 32768;
    picker.lpstrTitle = L"Save a copy";
    WCHAR extension[16];
    const WCHAR *suffix = wcsrchr(path,L'.');
    if (!suffix || wcslen(suffix) >= 16) return -1;
    wcscpy(extension, suffix+1);
    picker.lpstrDefExt = extension;
    picker.Flags = OFN_EXPLORER | OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST | OFN_NOTESTFILECREATE;
    if (!GetSaveFileNameW(&picker)) return CommDlgExtendedError() ? -1 : 0;
    int n = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, path, -1, out, (int)cap, NULL, NULL);
    return n > 0 ? n : -1;
#elif defined(__APPLE__)
    id pool = SEND(id, objc_getClass("NSAutoreleasePool"), "new");
    id panel = SEND(id, objc_getClass("NSSavePanel"), "savePanel");
    id suggestion = ((id (*)(id,SEL,const char *))objc_msgSend)(
        (id)objc_getClass("NSString"), sel_registerName("stringWithUTF8String:"), name);
    int result = -1;
    if (panel && suggestion) {
        ((void (*)(id,SEL,id))objc_msgSend)(panel,sel_registerName("setNameFieldStringValue:"),suggestion);
        result = 0;
        if (SEND(long, panel, "runModal") == 1) {
            id url = SEND(id, panel, "URL");
            size_t used = 0;
            result = SEND(BOOL, url, "isFileURL") &&
                add_path(out, cap, &used, SEND(const char *, url, "fileSystemRepresentation")) ? (int)used : -1;
        }
    }
    SEND(void, pool, "drain");
    return result;
#else
    static void *gtk;
    if (!gtk) gtk = dlopen("libgtk-3.so.0", RTLD_LAZY | RTLD_LOCAL);
    if (!gtk) return -1;
    GTK(int, gtk_init_check, (int *, char ***));
    GTK(void *, gtk_file_chooser_native_new, (const char *, void *, int, const char *, const char *));
    GTK(void, gtk_file_chooser_set_current_name, (void *, const char *));
    GTK(int, gtk_native_dialog_run, (void *));
    GTK(void, gtk_native_dialog_destroy, (void *));
    GTK(char *, gtk_file_chooser_get_filename, (void *));
    GTK(void, g_object_unref, (void *));
    GTK(void, g_free, (void *));
    GTK(void *, gdk_display_get_default, (void));
    GTK(void, gdk_display_flush, (void *));
    GTK(int, g_main_context_iteration, (void *, int));
    if (!gtk_init_check(NULL, NULL)) return -1;
    void *picker = gtk_file_chooser_native_new("Save a copy", NULL, 1, "Save", "Cancel");
    if (!picker) return -1;
    gtk_file_chooser_set_current_name(picker, name);
    int result = 0;
    if (gtk_native_dialog_run(picker) == -3) {
        char *file = gtk_file_chooser_get_filename(picker);
        size_t used = 0;
        result = add_path(out, cap, &used, file) ? (int)used : -1;
        g_free(file);
    }
    gtk_native_dialog_destroy(picker);
    g_object_unref(picker);
    for (int i=0; i<64 && g_main_context_iteration(NULL, 0); ++i) {}
    gdk_display_flush(gdk_display_get_default());
    return result;
#endif
}

int32_t ph_save_as(const char *name, size_t n, char *out, size_t cap) {
    char suggested[256];
    if (!n || n >= sizeof suggested || !memchr(name, '.', n) || memchr(name, 0, n) ||
        memchr(name,'/',n) || memchr(name,'\\',n)) return -1;
    memcpy(suggested, name, n);
    suggested[n] = 0;
    return choose_save(suggested, out, cap);
}
