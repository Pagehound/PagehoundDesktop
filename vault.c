// One login per installation. A worker owns native keychain calls, which may
// block while the user unlocks their desktop. The password never comes here.
#define SDL_MAIN_HANDLED
#if __has_include(<SDL2/SDL.h>)
#include <SDL2/SDL.h>
#else
#include <SDL.h>
#endif
#include <stdint.h>
#include <string.h>
#define SERVICE "codes.noli.pagehound.desktop"
#define CAP 16384
enum { READ_LOGIN = 1, WRITE_LOGIN, DELETE_LOGIN };
static int copy_login(char *out, const void *p, size_t n) {
    if (!p || !n || n > CAP || memchr(p, 0, n)) return -1;
    memcpy(out, p, n);
    return (int)n;
}
#ifdef _WIN32
#include <windows.h>
#include <wincred.h>
static int vault(int op, char *data, size_t n) {
    WCHAR name[] = L"codes.noli.pagehound.desktop/current";
    if (op == DELETE_LOGIN)
        return CredDeleteW(name, CRED_TYPE_GENERIC, 0) || GetLastError() == ERROR_NOT_FOUND ? 0 : -1;
    if (op == WRITE_LOGIN) {
        if (n > CRED_MAX_CREDENTIAL_BLOB_SIZE) return -1;
        CREDENTIALW item = {0};
        item.Type = CRED_TYPE_GENERIC;
        item.TargetName = name;
        item.UserName = L"Pagehound";
        item.Persist = CRED_PERSIST_LOCAL_MACHINE;
        item.CredentialBlob = (BYTE *)data;
        item.CredentialBlobSize = (DWORD)n;
        return CredWriteW(&item, 0) ? 0 : -1;
    }
    PCREDENTIALW item = NULL;
    if (!CredReadW(name, CRED_TYPE_GENERIC, 0, &item)) return GetLastError() == ERROR_NOT_FOUND ? 0 : -1;
    int result = copy_login(data, item->CredentialBlob, item->CredentialBlobSize);
    CredFree(item);
    return result;
}
#elif defined(__APPLE__)
#include <Security/Security.h>
static int vault(int op, char *data, size_t n) {
    const void *keys[] = {kSecClass,kSecAttrService,kSecAttrAccount,kSecReturnData,kSecValueData};
    const void *values[] = {kSecClassGenericPassword,CFSTR(SERVICE),CFSTR("current"),kCFBooleanTrue,NULL};
    CFDictionaryRef query = CFDictionaryCreate(NULL,keys,values,op == READ_LOGIN ? 4 : 3,&kCFTypeDictionaryKeyCallBacks,&kCFTypeDictionaryValueCallBacks);
    if (!query) return -1;
    OSStatus status;
    int result = 0;
    if (op == READ_LOGIN) {
        CFTypeRef item = NULL;
        status = SecItemCopyMatching(query,&item);
        if (status == errSecSuccess && item && CFGetTypeID(item) == CFDataGetTypeID())
            result = copy_login(data,CFDataGetBytePtr(item),CFDataGetLength(item));
        if (item) CFRelease(item);
    } else if (op == DELETE_LOGIN) status = SecItemDelete(query);
    else {
        CFDataRef bytes = CFDataCreate(NULL,(const UInt8 *)data,n);
        if (!bytes) { CFRelease(query); return -1; }
        values[4] = bytes;
        CFDictionaryRef patch = CFDictionaryCreate(NULL,keys+4,values+4,1,&kCFTypeDictionaryKeyCallBacks,&kCFTypeDictionaryValueCallBacks);
        if (!patch) { CFRelease(bytes); CFRelease(query); return -1; }
        status = SecItemUpdate(query,patch);
        CFRelease(patch);
        if (status == errSecItemNotFound) {
            CFMutableDictionaryRef add = CFDictionaryCreateMutableCopy(NULL,0,query);
            if (!add) { CFRelease(bytes); CFRelease(query); return -1; }
            CFDictionarySetValue(add,kSecValueData,bytes);
            status = SecItemAdd(add,NULL);
            CFRelease(add);
        }
        CFRelease(bytes);
    }
    CFRelease(query);
    if (op != WRITE_LOGIN && status == errSecItemNotFound) return 0;
    return status == errSecSuccess ? result : -1;
}
#else
#include <dlfcn.h>
static int vault(int op, char *data, size_t n) {
    (void)n;
    // Keep libsecret optional on desktops without a Secret Service.
    static void *lib;
    if (!lib) lib = dlopen("libsecret-1.so.0",RTLD_NOW|RTLD_LOCAL);
    if (!lib) return -1;
    void *(*schema_new)(const char *,int,...) = dlsym(lib,"secret_schema_new");
    void (*unref)(void *) = dlsym(lib,"secret_schema_unref");
    char *(*lookup)(void *,void *,void **,...) = dlsym(lib,"secret_password_lookup_sync");
    int (*store)(void *,const char *,const char *,const char *,void *,void **,...) = dlsym(lib,"secret_password_store_sync");
    int (*clear)(void *,void *,void **,...) = dlsym(lib,"secret_password_clear_sync");
    void (*release)(char *) = dlsym(lib,"secret_password_free");
    void (*error_free)(void *) = dlsym(lib,"g_error_free");
    if (!schema_new || !unref || !lookup || !store || !clear || !release || !error_free) return -1;
    void *schema = schema_new(SERVICE,0,"account",0,NULL), *error = NULL;
    if (!schema) return -1;
    int result = 0;
    if (op == READ_LOGIN) {
        char *p = lookup(schema,NULL,&error,"account","current",NULL);
        if (p) { result = copy_login(data,p,strlen(p)); release(p); }
    } else if (op == WRITE_LOGIN) {
        if (!store(schema,NULL,"Pagehound Desktop",data,NULL,&error,"account","current",NULL)) result = -1;
    } else clear(schema,NULL,&error,"account","current",NULL);
    if (error) { error_free(error); result = -1; }
    unref(schema);
    return result;
}
#endif

static struct {
    SDL_Thread *thread;
    SDL_atomic_t done;
    int op, result;
    size_t length;
    char bytes[CAP+1];
} task;
static int SDLCALL run_vault(void *unused) {
    (void)unused;
    task.result = vault(task.op, task.bytes, task.length);
    if (task.op == WRITE_LOGIN && task.result < 0)
        task.result = vault(task.op, task.bytes, task.length);
    SDL_AtomicSet(&task.done,1);
    return 0;
}
int32_t ph_vault_start(int32_t op, const char *bytes, size_t n) {
    if (task.thread || n > CAP || op < READ_LOGIN || op > DELETE_LOGIN) return 0;
    task.op = op;
    task.length = n;
    if (n) memcpy(task.bytes,bytes,n);
    task.bytes[n] = 0;
    SDL_AtomicSet(&task.done,0);
    task.thread = SDL_CreateThread(run_vault,"Pagehound Login",NULL);
    return task.thread != NULL;
}
int32_t ph_vault_finish(char *out, size_t cap) {
    if (!task.thread) return -1;
    if (!SDL_AtomicGet(&task.done)) return -2;
    SDL_WaitThread(task.thread,NULL);
    task.thread = NULL;
    int result = task.result;
    if (result > 0) result = (size_t)result <= cap ? copy_login(out,task.bytes,result) : -1;
    volatile char *p = task.bytes;
    for (size_t i=0;i<sizeof task.bytes;i++) p[i]=0;
    return result;
}
