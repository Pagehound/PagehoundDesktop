// Used only by https.c. File descriptors never enter the worker unowned.
#ifdef _WIN32
#include <windows.h>
typedef struct {
    SDL_atomic_t refs;
    HANDLE file;
    uint64_t size;
    FILETIME changed;
} SelectedFile;
#else
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
typedef struct {
    SDL_atomic_t refs;
    int file;
    uint64_t size;
    struct timespec changed;
} SelectedFile;
#ifdef __APPLE__
#define MTIME(st) ((st).st_mtimespec)
#else
#define MTIME(st) ((st).st_mtim)
#endif
#endif

void ph_close_file(uint64_t handle) {
    SelectedFile *f = (SelectedFile *)(uintptr_t)handle;
    if (!f || !SDL_AtomicDecRef(&f->refs)) return;
#ifdef _WIN32
    CloseHandle(f->file);
#else
    close(f->file);
#endif
    free(f);
}

// Only callers opening a private checkpoint need to distinguish a missing
// or invalid file from one that cannot be read at the moment.
static uint64_t open_selection(const char *path, size_t length, int *invalid) {
    int private_copy = invalid != NULL;
    if (invalid) *invalid = 0;
    if (!length || length > 131072 || memchr(path, 0, length)) return 0;
    SelectedFile *f = calloc(1, sizeof(*f));
    if (!f) return 0;
    SDL_AtomicSet(&f->refs, 1);
#ifdef _WIN32
    WCHAR *name = calloc(length+1, sizeof(WCHAR));
    if (!name || !MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, (int)length, name, (int)length)) {
        free(name); free(f); return 0;
    }
    f->file = CreateFileW(name, GENERIC_READ, FILE_SHARE_READ | (private_copy ? FILE_SHARE_DELETE : 0),
                          NULL, OPEN_EXISTING, private_copy ? FILE_FLAG_OPEN_REPARSE_POINT : FILE_ATTRIBUTE_NORMAL, NULL);
    DWORD cause = GetLastError();
    free(name);
    if (f->file == INVALID_HANDLE_VALUE) {
        if (invalid) *invalid = cause == ERROR_FILE_NOT_FOUND || cause == ERROR_PATH_NOT_FOUND;
        free(f); return 0;
    }
    LARGE_INTEGER size;
    BY_HANDLE_FILE_INFORMATION info;
    if (GetFileType(f->file) != FILE_TYPE_DISK || !GetFileSizeEx(f->file, &size) ||
        !GetFileTime(f->file, NULL, NULL, &f->changed) ||
        (private_copy && !GetFileInformationByHandle(f->file, &info))) {
        ph_close_file((uintptr_t)f); return 0;
    }
    if (size.QuadPart <= 0 || (private_copy && ((info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) ||
                                               info.nNumberOfLinks != 1))) {
        if (invalid) *invalid = 1;
        ph_close_file((uintptr_t)f); return 0;
    }
    f->size = size.QuadPart;
#else
    char *name = malloc(length+1);
    if (!name) { free(f); return 0; }
    memcpy(name, path, length);
    name[length] = 0;
    f->file = open(name, O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
    int cause = errno;
    free(name);
    if (f->file < 0) {
        if (invalid) *invalid = cause == ENOENT || cause == ELOOP;
        free(f); return 0;
    }
    struct stat st;
    if (fstat(f->file, &st)) { ph_close_file((uintptr_t)f); return 0; }
    if (!S_ISREG(st.st_mode) || (private_copy && st.st_nlink != 1) || st.st_size <= 0) {
        if (invalid) *invalid = 1;
        ph_close_file((uintptr_t)f); return 0;
    }
    f->size = st.st_size;
    f->changed = MTIME(st);
#endif
    return (uintptr_t)f;
}

uint64_t ph_open_file(const char *path, size_t length) {
    return open_selection(path, length, NULL);
}

uint64_t ph_file_size(uint64_t handle) {
    SelectedFile *f = (SelectedFile *)(uintptr_t)handle;
    if (!f) return 0;
#ifdef _WIN32
    FILETIME time;
    LARGE_INTEGER size;
    if (!GetFileTime(f->file, NULL, NULL, &time) || CompareFileTime(&time, &f->changed) ||
        !GetFileSizeEx(f->file, &size) || (uint64_t)size.QuadPart != f->size) return 0;
#else
    struct stat st;
    if (fstat(f->file, &st) || (uint64_t)st.st_size != f->size ||
        MTIME(st).tv_sec != f->changed.tv_sec || MTIME(st).tv_nsec != f->changed.tv_nsec) return 0;
#endif
    return f->size;
}

static int read_piece(uint64_t handle, uint64_t start, char *buf, size_t n) {
    SelectedFile *f = (SelectedFile *)(uintptr_t)handle;
    if (!ph_file_size(handle) || start >= f->size || n > f->size-start) return 0;
#ifdef _WIN32
    DWORD got;
    LARGE_INTEGER pos;
    pos.QuadPart = start;
    if (!SetFilePointerEx(f->file, pos, NULL, FILE_BEGIN) ||
        !ReadFile(f->file, buf, (DWORD)n, &got, NULL) || got != n) return 0;
#else
    size_t offset = 0;
    while (offset < n) {
        ssize_t got = pread(f->file, buf+offset, n-offset, (off_t)(start+offset));
        if (got < 0 && errno == EINTR) continue;
        if (got <= 0) return 0;
        offset += (size_t)got;
    }
#endif
    return ph_file_size(handle) != 0;
}

// Reading a selected local file uses the same size and mtime checks as upload.
// The file never goes to a network worker.
int32_t ph_read_piece(uint64_t handle, uint64_t start, char *out, size_t n) {
    return n <= 16777216 && read_piece(handle, start, out, n);
}
