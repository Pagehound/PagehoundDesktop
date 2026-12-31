// Private to https.c. The worker writes only a new, adjacent staging file.
// Only the foreground can publish after rechecking account and edition.
#include <errno.h>
#include <wctype.h>
#ifndef _WIN32
#include <sys/statvfs.h>
#endif

#define TRACK_BLOCK (512U << 10)
#define SAVE_MAX (UINT64_C(16) << 30)

extern void *ph_digest_start(uint64_t);
extern void ph_digest_free(void *);
extern void ph_digest_update(void *, const uint8_t *, size_t);
extern int ph_digest_checkpoint(void *, uint8_t out[64]);
extern int ph_digest_finish(void *, const char *);

typedef struct {
    uint64_t length, available, expected;
    // A resumed copy owns a read-only prefix and a distinct new stage.
    // Only the worker writes. Pause takes the same lock before detaching.
    SDL_mutex *writer;
    uint64_t written, skip, source;
    char leaf[64], checkpoint[64];
    void *digest;
    char mime[80], tag[132];
    int type_ok, length_ok, tag_ok, offline, io_error;
    SDL_atomic_t percent, last_write, finished, resumable;
#ifdef _WIN32
    HANDLE file;
    WCHAR *path, *stage;
#else
    int file, parent;
    char *path, *stage;
#endif
} SaveFile;

static void save_unlink(SaveFile *s) {
    if (SDL_AtomicCAS(&s->finished, 0, 1)) {
#ifdef _WIN32
        if (s->file != INVALID_HANDLE_VALUE) {
            FILE_DISPOSITION_INFO cancel = { TRUE };
            SetFileInformationByHandle(s->file, FileDispositionInfo, &cancel, sizeof cancel);
        }
#else
        struct stat original, current;
        if (s->file >= 0 && !fstat(s->file, &original) &&
            !fstatat(s->parent, s->stage, &current, AT_SYMLINK_NOFOLLOW) &&
            current.st_dev == original.st_dev && current.st_ino == original.st_ino)
            unlinkat(s->parent, s->stage, 0);
#endif
    }
}

static void save_release(SaveFile *s) {
    if (!s) return;
    save_unlink(s);
#ifdef _WIN32
    if (s->file != INVALID_HANDLE_VALUE) CloseHandle(s->file);
#else
    if (s->file >= 0) close(s->file);
    if (s->parent >= 0) close(s->parent);
#endif
    if (s->writer) SDL_DestroyMutex(s->writer);
    ph_close_file(s->source);
    ph_digest_free(s->digest);
    free(s->stage);
    free(s->path);
    free(s);
}

#ifndef _WIN32
static int save_move(SaveFile *s, const char *dest) {
    // Prefer an exclusive rename. Removable drives may not allow links.
#if defined(__APPLE__) || defined(__linux__)
#ifdef __APPLE__
    int moved = renameatx_np(s->parent, s->stage, s->parent, dest, RENAME_EXCL);
#else
    int moved = renameat2(s->parent, s->stage, s->parent, dest, RENAME_NOREPLACE);
#endif
    if (moved == 0) {
        return 1;
    }
    if (errno == EEXIST) return -1;
    if (errno != EINVAL && errno != ENOSYS && errno != ENOTSUP) return 0;
#endif
    if (linkat(s->parent,s->stage,s->parent,dest,0))
        return errno == EEXIST ? -1 : 0;
    // The destination now exists and belongs to the user. Never roll it back.
    unlinkat(s->parent, s->stage, 0);
    return 1;
}
#endif

// No truncation and no automatic replacement, including a destination
// created by another process while the download was in flight.
static int save_open(SaveFile *s, const char *path, size_t n) {
#ifdef _WIN32
    if (n > 98000) return 0;
    s->path = calloc(n+1, sizeof(WCHAR));
    s->stage = calloc(n+64, sizeof(WCHAR));
    if (!s->path || !s->stage || !MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, (int)n, s->path, (int)n)) return 0;
    if (s->offline) {
        for (WCHAR *c=s->path; *c; ++c) if (*c == L'/') *c = L'\\';
    }
    if (wcslen(s->path) < 4 || !iswalpha(s->path[0]) || s->path[1] != L':' ||
        s->path[2] != L'\\' || wcschr(s->path + 2,L':') || wcschr(s->path,L'/')) return 0;
    if (GetFileAttributesW(s->path) != INVALID_FILE_ATTRIBUTES) return -1;
    if (GetLastError() != ERROR_FILE_NOT_FOUND) return 0;
    wcscpy(s->stage, s->path);
    WCHAR *leaf = wcsrchr(s->stage, L'\\')+1;
    for (int i=0; i<32; ++i) {
        swprintf(leaf, 64, L".pagehound-%lu-%llu-%d.part", GetCurrentProcessId(), (unsigned long long)SDL_GetTicks64(), i);
        s->file = CreateFileW(s->stage, GENERIC_WRITE | DELETE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
        if (s->file != INVALID_HANDLE_VALUE) {
            ULARGE_INTEGER space;
            if (!WideCharToMultiByte(CP_UTF8, 0, leaf, -1, s->leaf, sizeof s->leaf, NULL, NULL)) return 0;
            *leaf = 0;
            if (GetDiskFreeSpaceExW(s->stage, &space, NULL, NULL)) s->available = space.QuadPart;
            return 1;
        }
        if (GetLastError() != ERROR_FILE_EXISTS) break;
    }
#else
    if (path[0] != '/' || n > 65535) return 0;
    s->path = calloc(n+1, 1);
    s->stage = calloc(n+64, 1);
    if (!s->path || !s->stage) return 0;
    memcpy(s->path, path, n);
    char *leaf = strrchr(s->path, '/')+1;
    if (!*leaf || !strcmp(leaf, ".") || !strcmp(leaf, "..")) return 0;
    memcpy(s->stage, path, leaf-s->path);
    s->parent = open(s->stage, O_RDONLY|O_DIRECTORY|O_CLOEXEC);
    if (s->parent < 0) return 0;
    memmove(s->path, leaf, strlen(leaf)+1);
    struct stat st;
    if (fstatat(s->parent, s->path, &st, AT_SYMLINK_NOFOLLOW) == 0) return -1;
    if (errno != ENOENT) return 0;
    static SDL_atomic_t counter;
    for (int attempt=0; attempt<32; ++attempt) {
        int i = SDL_AtomicAdd(&counter, 1) & 0x7fffffff;
        snprintf(s->stage, 64, ".pagehound-%ld-%llu-%d.part", (long)getpid(), (unsigned long long)SDL_GetTicks64(), i);
        s->file = openat(s->parent, s->stage, O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC|O_NOFOLLOW, 0600);
        if (s->file >= 0) {
            // Check the filesystem before transferring a potentially large book.
            char probe[64];
            snprintf(probe, sizeof probe, ".pagehound-%ld-%llu-%d-save.part",
                     (long)getpid(), (unsigned long long)SDL_GetTicks64(), i);
            int moved = save_move(s, probe);
            if (moved < 0) {
                save_unlink(s);
                close(s->file);
                s->file = -1;
                SDL_AtomicSet(&s->finished, 0);
                continue;
            }
            if (!moved) return -2;
            strcpy(s->stage, probe);
            strcpy(s->leaf, probe);
            return 1;
        }
        if (errno != EEXIST) break;
    }
#endif
    return 0;
}

#ifndef _WIN32
static int save_value(const char *expected, const char *wire, size_t n, int prior) {
    return !prior && n == strlen(expected) && !memcmp(wire,expected,n) ? 1 : -1;
}

#endif

static int save_length(SaveFile *s, const char *wire, size_t n) {
    if (s->length_ok || !n || n > 11 || wire[0] == '0') return -1;
    uint64_t length = 0;
    for (size_t i=0; i<n; i++) {
        if (wire[i] < '0' || wire[i] > '9') return -1;
        length = 10*length + wire[i]-'0';
    }
    length += s->skip;
    if ((s->expected && s->expected != length) || length > SAVE_MAX || (s->available && length > s->available)) return -1;
    s->length = length;
    return 1;
}

static int save_headers(SaveFile *s) {
    return s->length_ok == 1 && s->tag_ok == 1 && s->type_ok == 1;
}

// Preserve the same free-space floor as the mobile download manager.
static int save_room(SaveFile *s, uint64_t remaining) {
    if (!s->offline) return 1;
    uint64_t required = remaining + (1ULL << 30);
#ifdef _WIN32
    ULARGE_INTEGER space;
    return GetDiskFreeSpaceExW(s->stage, &space, NULL, NULL) && space.QuadPart >= required;
#else
    struct statvfs disk;
    return !fstatvfs(s->file, &disk) && disk.f_frsize &&
        disk.f_bavail >= (required + disk.f_frsize - 1) / disk.f_frsize;
#endif
}

static int save_write(SaveFile *s, const unsigned char *bytes, size_t n, uint64_t before) {
    if (SDL_AtomicGet(&s->finished) || before > s->length || n > s->length-before) return 0;
    if (!n) return 1;
    if ((!before || (before >> 20) != ((before+n) >> 20)) && !save_room(s,s->length-before)) return 0;
#ifdef _WIN32
    DWORD wrote;
    if (n > MAXDWORD || !WriteFile(s->file, bytes, (DWORD)n, &wrote, NULL) || wrote != n) return 0;
#else
    if (!before) {
        struct statvfs disk;
        if (!fstatvfs(s->file, &disk) && disk.f_frsize &&
            disk.f_bavail < (s->length + disk.f_frsize - 1) / disk.f_frsize) return 0;
    }
    size_t off = 0;
    while (off < n) {
        ssize_t k = write(s->file, bytes+off, n-off);
        if (k < 0 && errno == EINTR) continue;
        if (k <= 0) return 0;
        off += (size_t)k;
    }
#endif
    if (s->digest) ph_digest_update(s->digest, bytes, n);
    s->written = before + n;
    if (s->writer && s->written >= s->skip + TRACK_BLOCK) SDL_AtomicSet(&s->resumable, 1);
    SDL_AtomicSet(&s->last_write, (int)SDL_GetTicks());
    SDL_AtomicSet(&s->percent, (int)((before+n)*100 / s->length));
    return 1;
}

static int save_bytes(SaveFile *s, const unsigned char *bytes, size_t n, uint64_t before) {
    if (!save_headers(s) || before > s->length || n > s->length-before) return 0;
    if (s->writer && SDL_LockMutex(s->writer)) return 0;
    int ok = save_write(s, bytes, n, before);
    if (!ok) s->io_error = 1;
    if (s->writer) SDL_UnlockMutex(s->writer);
    return ok;
}

// Called under writer. Like Mobile, close an incomplete cache file without
// forcing a disk flush on the UI thread. A resume must rehash it. Only a
// verified complete track is flushed for publication, on the worker.
static uint64_t save_hold(SaveFile *s, uint8_t *out) {
    uint64_t bytes = s->written / TRACK_BLOCK * TRACK_BLOCK;
    if (bytes <= s->skip || s->written >= s->expected || SDL_AtomicGet(&s->finished) ||
        !ph_digest_checkpoint(s->digest, out)) return 0;
#ifdef _WIN32
    LARGE_INTEGER end;
    end.QuadPart = bytes;
    if (!SetFilePointerEx(s->file, end, NULL, FILE_BEGIN) ||
        !SetEndOfFile(s->file)) return 0;
#else
    struct stat staged, current;
    if (fstat(s->file,&staged) || fstatat(s->parent,s->stage,&current,AT_SYMLINK_NOFOLLOW) ||
        staged.st_ino != current.st_ino || staged.st_dev != current.st_dev ||
        staged.st_nlink != 1 || (uint64_t)staged.st_size < bytes ||
        ftruncate(s->file, (off_t)bytes)) return 0;
#endif
    if (!SDL_AtomicCAS(&s->finished, 0, 1)) return 0;
#ifdef _WIN32
    int closed = CloseHandle(s->file);
    s->file = INVALID_HANDLE_VALUE;
#else
    int closed = close(s->file) == 0;
    s->file = -1;
#endif
    if (!closed) return 0;
    memcpy(out + 64, s->leaf, 64);
    return bytes;
}

static int save_flush(SaveFile *s) {
    if (s->digest && !ph_digest_finish(s->digest, s->tag+1)) return 0;
#ifdef _WIN32
    s->io_error = !FlushFileBuffers(s->file);
#else
    s->io_error = fsync(s->file) != 0;
#endif
    return !s->io_error;
}

static int save_publish(SaveFile *s) {
    if (SDL_AtomicGet(&s->finished) || !save_room(s,0)) return 0;
#ifdef _WIN32
    // The open handle disallows replacement of the staging file.
    size_t n = wcslen(s->path) * sizeof(WCHAR);
    DWORD size = (DWORD)(sizeof(FILE_RENAME_INFO) + n);
    FILE_RENAME_INFO *ri = calloc(1, size);
    if (!ri) return 0;
    ri->FileNameLength = (DWORD)n;
    memcpy(ri->FileName, s->path, n);
    BOOL ok = SetFileInformationByHandle(s->file, FileRenameInfo, ri, size);
    DWORD code = GetLastError();
    free(ri);
    if (!ok) return code == ERROR_ALREADY_EXISTS || code == ERROR_FILE_EXISTS ? -1 : 0;
    SDL_AtomicSet(&s->finished, 1);
#else
    struct stat staged, current;
    if (fstat(s->file,&staged) || fstatat(s->parent,s->stage,&current,AT_SYMLINK_NOFOLLOW) ||
        staged.st_ino != current.st_ino || staged.st_dev != current.st_dev ||
        staged.st_nlink != 1 || (uint64_t)staged.st_size != s->length) return 0;
    int result = save_move(s, s->path);
    if (result != 1) return result;
    SDL_AtomicSet(&s->finished, 1);
#endif
    return 1;
}
