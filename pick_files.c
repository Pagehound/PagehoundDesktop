// The window thread calls the system file chooser. Each result is terminated
// separately; a path containing a newline cannot select another file.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum PickKind { BOOKS, FOLDER, IMAGE_FILE, THEME_FILE };

#ifndef _WIN32
static int add_path(char *out, size_t cap, size_t *used, const char *path) {
    if (!path || !*path) return 0;
    size_t n = strlen(path) + 1;
    if (n > cap - *used) return 0;
    memcpy(out + *used, path, n);
    *used += n;
    return 1;
}

#endif

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include <windows.h>
#include <commdlg.h>
#include <shobjidl.h>

int32_t ph_pick_folder(char *out, size_t cap) {
    HRESULT init = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    if (FAILED(init)) return -1;
    IFileOpenDialog *picker = NULL;
    IShellItem *item = NULL;
    PWSTR path = NULL;
    int result = -1;
    FILEOPENDIALOGOPTIONS options;
    if (FAILED(CoCreateInstance(&CLSID_FileOpenDialog, NULL, CLSCTX_INPROC_SERVER,
            &IID_IFileOpenDialog, (void **)&picker)) ||
        FAILED(IFileOpenDialog_GetOptions(picker, &options)) ||
        FAILED(IFileOpenDialog_SetOptions(picker, options | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM |
                FOS_PATHMUSTEXIST | FOS_NOCHANGEDIR | FOS_DONTADDTORECENT)) ||
        FAILED(IFileOpenDialog_SetTitle(picker, L"Choose a folder"))) goto done;
    HRESULT choice = IFileOpenDialog_Show(picker, GetActiveWindow());
    if (choice == HRESULT_FROM_WIN32(ERROR_CANCELLED)) result = 0;
    if (FAILED(choice) || FAILED(IFileOpenDialog_GetResult(picker, &item)) ||
        FAILED(IShellItem_GetDisplayName(item, SIGDN_FILESYSPATH, &path))) goto done;
    int n = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, path, -1, out, (int)cap, NULL, NULL);
    if (n > 1) result = n;
done:
    CoTaskMemFree(path);
    if (item) IShellItem_Release(item);
    if (picker) IFileOpenDialog_Release(picker);
    CoUninitialize();
    return result;
}

static int32_t choose_open(char *out, size_t cap, enum PickKind kind) {
    const DWORD len = 1024 * 512;
    WCHAR *names = calloc(len, sizeof(WCHAR));
    if (!names) return -1;
    OPENFILENAMEW picker = {0};
    picker.lStructSize = sizeof(picker);
    picker.hwndOwner = GetActiveWindow();
    picker.lpstrFilter = kind == THEME_FILE ? L"Color themes\0*.json;*.jsonc;*.vsix\0" :
        kind == IMAGE_FILE ? L"Images\0*.jpg;*.jpeg;*.png;*.webp\0" : L"Books and recordings\0*.epub;*.mp3;*.m4b;*.m4a\0";
    picker.lpstrFile = names;
    picker.nMaxFile = len - 1;
    picker.lpstrTitle = kind == THEME_FILE ? L"Choose a color theme" : kind == IMAGE_FILE ? L"Choose an image" : L"Choose a book or recording";
    picker.Flags = OFN_HIDEREADONLY | OFN_EXPLORER | (kind == BOOKS ? OFN_ALLOWMULTISELECT : OFN_DONTADDTORECENT) | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST;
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
static long run_panel(id panel) {
#ifdef PH_DIALOG_TEST
    prepare_panel(panel);
#endif
    return SEND(long, panel, "runModal");
}

static int add_file_url(char *out, size_t cap, size_t *used, id url) {
    return SEND(BOOL, url, "isFileURL") &&
        add_path(out, cap, used, SEND(const char *, url, "fileSystemRepresentation"));
}

static int32_t choose_open(char *out, size_t cap, enum PickKind kind) {
    int folder = kind == FOLDER;
    id pool = SEND(id, objc_getClass("NSAutoreleasePool"), "new");
    id panel = SEND(id, objc_getClass("NSOpenPanel"), "openPanel");
    int result = -1;
    if (panel) {
        ((void (*)(id,SEL,BOOL))objc_msgSend)(panel,sel_registerName("setAllowsMultipleSelection:"),kind == BOOKS);
        ((void (*)(id,SEL,BOOL))objc_msgSend)(panel,sel_registerName("setCanChooseDirectories:"),folder);
        ((void (*)(id,SEL,BOOL))objc_msgSend)(panel,sel_registerName("setCanChooseFiles:"),!folder);
        if (!folder) {
            id types = SEND(id, objc_getClass("NSMutableArray"), "array");
            const char *extensions[] = {"epub", "mp3", "m4a", "m4b"};
            const char *images[] = {"jpg", "jpeg", "png", "webp"};
            const char *themes[] = {"json", "jsonc", "vsix"};
            size_t count_types = kind == THEME_FILE ? sizeof themes / sizeof themes[0] : sizeof extensions / sizeof extensions[0];
            for (size_t i = 0; i < count_types; ++i) {
                id ext = ((id (*)(id,SEL,const char *))objc_msgSend)(
                    (id)objc_getClass("NSString"),sel_registerName("stringWithUTF8String:"),kind == THEME_FILE ? themes[i] : kind == IMAGE_FILE ? images[i] : extensions[i]);
                ((void (*)(id,SEL,id))objc_msgSend)(types,sel_registerName("addObject:"),ext);
            }
            ((void (*)(id,SEL,id))objc_msgSend)(panel,sel_registerName("setAllowedFileTypes:"),types);
        }
        result = 0;
        if (run_panel(panel) == 1) {
            id urls = SEND(id, panel, "URLs");
            unsigned long count = SEND(unsigned long, urls, "count");
            size_t used = 0;
            for (unsigned long i = 0; i < count; ++i) {
                id url = ((id (*)(id,SEL,unsigned long))objc_msgSend)(urls,sel_registerName("objectAtIndex:"),i);
                if (!add_file_url(out, cap, &used, url)) {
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
static int32_t choose_open(char *out, size_t cap, enum PickKind kind) {
    int folder = kind == FOLDER;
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
    void *picker = gtk_file_chooser_native_new(folder ? "Choose a folder" : kind == THEME_FILE ? "Choose a color theme" : kind == IMAGE_FILE ? "Choose an image" : "Choose a book or recording",
        NULL, folder ? 2 : 0, "Choose", "Cancel");
    if (!picker) return -1;
    gtk_file_chooser_set_select_multiple(picker, kind == BOOKS);
    if (!folder) {
        void *filter = gtk_file_filter_new();
        gtk_file_filter_set_name(filter, kind == THEME_FILE ? "Color themes" : kind == IMAGE_FILE ? "Images" : "Books and recordings");
        // GPatternSpec has no bracket classes. Include each case permutation.
        const char *types[] = {"*.epub", "*.mp3", "*.m4a", "*.m4b"};
        const char *images[] = {"*.jpg", "*.jpeg", "*.png", "*.webp"};
        const char *themes[] = {"*.json", "*.jsonc", "*.vsix"};
        size_t count_types = kind == THEME_FILE ? sizeof themes / sizeof themes[0] : sizeof types / sizeof types[0];
        for (size_t i = 0; i < count_types; ++i) {
            const char *type = kind == THEME_FILE ? themes[i] : kind == IMAGE_FILE ? images[i] : types[i];
            unsigned count = 1;
            for (const char *s = type; *s; ++s) if (*s >= 'a' && *s <= 'z') count *= 2;
            for (unsigned mask = 0; mask < count; ++mask) {
                char pattern[sizeof "*.jsonc"];
                strcpy(pattern, type);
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
    }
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

int32_t ph_pick(char *out, size_t cap) { return choose_open(out, cap, BOOKS); }
int32_t ph_pick_theme(char *out, size_t cap) { return choose_open(out, cap, THEME_FILE); }
int32_t ph_pick_image(char *out, size_t cap) { return choose_open(out, cap, IMAGE_FILE); }
#ifndef _WIN32
int32_t ph_pick_folder(char *out, size_t cap) { return choose_open(out, cap, FOLDER); }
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
        if (run_panel(panel) == 1) {
            id url = SEND(id, panel, "URL");
            size_t used = 0;
            result = add_file_url(out, cap, &used, url) ? (int)used : -1;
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

// Return regular file names only. Keep directory enumeration bounded even
// for folders full of unrelated files. Blood selects the supported formats.
#ifndef _WIN32
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

int32_t ph_folder_files(const char *folder, size_t n, char *out, size_t cap) {
    if (!n || n > 131072 || memchr(folder, 0, n)) return -1;
    size_t used = 0, seen = 0;
    int error = 0;
#ifdef _WIN32
    WCHAR dir[32768];
    int len = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, folder, (int)n, dir, 32765);
    if (!len) return -1;
    dir[len] = 0;
    DWORD root = GetFileAttributesW(dir);
    if (root == INVALID_FILE_ATTRIBUTES || !(root & FILE_ATTRIBUTE_DIRECTORY)) return -1;
    if (root & FILE_ATTRIBUTE_REPARSE_POINT) return -3;
    if (dir[len-1] != L'\\' && dir[len-1] != L'/') dir[len++] = L'\\';
    dir[len++] = L'*';
    dir[len] = 0;
    WIN32_FIND_DATAW entry;
    HANDLE search = FindFirstFileW(dir, &entry);
    if (search == INVALID_HANDLE_VALUE) return GetLastError() == ERROR_FILE_NOT_FOUND ? 0 : -1;
    do {
        if (!wcscmp(entry.cFileName, L".") || !wcscmp(entry.cFileName, L"..")) continue;
        if (++seen > 10000) { error = -2; break; }
        if (entry.cFileName[0] == L'.' || entry.dwFileAttributes & (FILE_ATTRIBUTE_HIDDEN |
                FILE_ATTRIBUTE_SYSTEM | FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT |
                FILE_ATTRIBUTE_DEVICE)) continue;
        if (used >= cap) { error = -2; break; }
        int bytes = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, entry.cFileName, -1,
            out + used, (int)(cap - used), NULL, NULL);
        if (!bytes) {
            DWORD reason = GetLastError();
            // Empty entries count skipped names that cannot be represented in UTF-8.
            if (reason == ERROR_NO_UNICODE_TRANSLATION) { out[used++] = 0; continue; }
            error = reason == ERROR_INSUFFICIENT_BUFFER ? -2 : -1;
            break;
        }
        used += (size_t)bytes;
    } while (FindNextFileW(search, &entry));
    if (!error && GetLastError() != ERROR_NO_MORE_FILES) error = -1;
    FindClose(search);
#else
    char *path = malloc(n+1);
    if (!path) return -1;
    memcpy(path, folder, n);
    path[n] = 0;
    while (n > 1 && path[n-1] == '/') path[--n] = 0;
    struct stat root;
    if (!lstat(path, &root) && S_ISLNK(root.st_mode)) { free(path); return -3; }
    int fd = open(path, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    free(path);
    if (fd < 0) return -1;
    DIR *dir = fdopendir(fd);
    if (!dir) { close(fd); return -1; }
    for (;;) {
        errno = 0;
        struct dirent *entry = readdir(dir);
        if (!entry) { if (errno) error = -1; break; }
        const char *name = entry->d_name;
        if (!strcmp(name, ".") || !strcmp(name, "..")) continue;
        if (++seen > 10000) { error = -2; break; }
        if (name[0] == '.') continue;
        struct stat st;
        if (fstatat(fd, name, &st, AT_SYMLINK_NOFOLLOW)) {
            if (errno == ENOENT) continue;
            error = -1;
            break;
        }
        if (!S_ISREG(st.st_mode)) continue;
#ifdef __APPLE__
        if (st.st_flags & UF_HIDDEN) continue;
#endif
        if (!add_path(out, cap, &used, name)) { error = -2; break; }
    }
    closedir(dir);
#endif
    return error ? error : (int32_t)used;
}
