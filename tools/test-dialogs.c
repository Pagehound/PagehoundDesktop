// Exercise the real common dialogs, with a synthetic directory supplied by
// the test driver. No keyboard, mouse or other process's windows are used.
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include <windows.h>
#include <commdlg.h>
#include <shobjidl.h>
#ifdef NDEBUG
#error Dialog checks require assertions
#endif
#include <assert.h>
#include <stdio.h>
#include <string.h>

static WCHAR directory[4096], choice[4352];
static HWND owner;
static IFileOpenDialog *open_panel;
static int folder, accept, ready_ticks, posted;
static const WCHAR suggestion[] = L"A short novel.epub";

static BOOL CALLBACK act(HWND window, LPARAM ignored) {
    WCHAR title[128], type[64];
    (void)ignored;
    if (!IsWindowVisible(window) || !IsWindowEnabled(window) || GetWindow(window, GW_OWNER) != owner ||
        !GetClassNameW(window, type, 64) || wcscmp(type, L"#32770") ||
        !GetWindowTextW(window, title, 128) || wcscmp(title, folder ? L"Choose a folder" : L"Save a copy"))
        return TRUE;
    if (open_panel) {
        IShellItem *item = NULL;
        PWSTR path = NULL;
        if (FAILED(IFileOpenDialog_GetFolder(open_panel, &item))) return TRUE;
        HRESULT hr = IShellItem_GetDisplayName(item, SIGDN_FILESYSPATH, &path);
        // The Windows shell can enter the named subfolder on the first
        // OK. Confirm there only after verifying the exact child directory.
        int entered = SUCCEEDED(hr) && accept && posted && !_wcsicmp(path, choice);
        int ready = SUCCEEDED(hr) && (!_wcsicmp(path, directory) || entered);
        if (entered && ready_ticks == 3) fprintf(stderr, "Entered selected subfolder\n");
        IShellItem_Release(item);
        CoTaskMemFree(path);
        if (!ready) return TRUE;
    } else {
        WCHAR path[4096] = {0};
        LRESULT size = SendMessageW(window, CDM_GETFOLDERPATH, 4096, (LPARAM)path);
        // Vista-style dialogs need not respond to this Explorer message.
        // The absolute destination is set before Show and checked on exit.
        if (size > 4096 || (size > 0 && _wcsicmp(path, directory))) return TRUE;
    }
    int button = accept ? IDOK : IDCANCEL;
    HWND target = GetDlgItem(window, button);
    if (!target || !IsWindowEnabled(target)) return TRUE;
    if (++ready_ticks % 3 == 2 && PostMessageW(window, WM_COMMAND, MAKEWPARAM(button, BN_CLICKED), (LPARAM)target)) {
        fprintf(stderr, "Sent dialog button %d\n", button);
        ++posted;
    }
    return FALSE;
}

static void CALLBACK tick(HWND window, UINT msg, UINT_PTR timer, DWORD time) {
    (void)window; (void)msg; (void)timer; (void)time;
    if (posted < 3) EnumThreadWindows(GetCurrentThreadId(), act, 0);
}

static HRESULT show_folder(IFileOpenDialog *panel, HWND parent) {
    FILEOPENDIALOGOPTIONS options = 0;
    IShellItem *item = NULL;
    assert(folder && parent == owner);
    assert(SUCCEEDED(IFileOpenDialog_GetOptions(panel, &options)));
    assert((options & FOS_PICKFOLDERS) && (options & FOS_FORCEFILESYSTEM));
    assert(SUCCEEDED(SHCreateItemFromParsingName(directory, NULL, &IID_IShellItem, (void **)&item)));
    assert(SUCCEEDED(IFileOpenDialog_SetFolder(panel, item)));
    IShellItem_Release(item);
    if (accept) assert(SUCCEEDED(IFileOpenDialog_SetFileName(panel, L"Shelf 1")));
    open_panel = panel;
    HRESULT hr = IFileOpenDialog_Show(panel, parent);
    open_panel = NULL;
    return hr;
}

static BOOL show_save(OPENFILENAMEW *panel) {
    assert(!folder && panel->hwndOwner == owner && !wcscmp(panel->lpstrFile, suggestion));
    assert(!wcscmp(panel->lpstrDefExt, L"epub") && (panel->Flags & OFN_NOTESTFILECREATE));
    assert(wcslen(choice) < panel->nMaxFile);
    wcscpy(panel->lpstrFile, choice);
    panel->lpstrInitialDir = directory;
    return GetSaveFileNameW(panel);
}

#undef IFileOpenDialog_Show
#define IFileOpenDialog_Show show_folder
#define GetSaveFileNameW show_save
#include "../pick_files.c"

int main(int argc, char **argv) {
#ifdef _MSC_VER
    _set_error_mode(_OUT_TO_STDERR);
#endif
    assert(argc == 3);
    folder = !strcmp(argv[1], "folder");
    accept = !strcmp(argv[2], "accept");
    assert((folder || !strcmp(argv[1], "save")) && (accept || !strcmp(argv[2], "cancel")));
    DWORD count = GetCurrentDirectoryW(4096, directory);
    assert(count && count < 4096);
    wcscpy(choice, directory);
    wcscat(choice, L"\\");
    wcscat(choice, folder ? L"Shelf 1" : suggestion);
    if (folder && accept) assert(CreateDirectoryW(L"Shelf 1", NULL));
    HWND window = CreateWindowExW(0, L"STATIC", L"Pagehound", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
        0, 0, 320, 240, NULL, NULL, GetModuleHandleW(NULL), NULL);
    assert(window);
    SetActiveWindow(window);
    owner = GetActiveWindow();
    assert(owner == window || !owner);
    UINT_PTR timer = SetTimer(NULL, 0, 350, tick);
    assert(timer);
    char out[16384] = {0}, empty[16384] = {0};
    const char name[] = "A short novel.epub";
    int n = folder ? ph_pick_folder(out, sizeof out) : ph_save_as(name, strlen(name), out, sizeof out);
    KillTimer(NULL, timer);
    assert(posted && IsWindowEnabled(window));
    if (accept) {
        char expected[16384];
        assert(WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, directory, -1, expected, sizeof expected, NULL, NULL));
        strcat(expected, folder ? "\\Shelf 1" : "\\A short novel.epub");
        if (folder) assert(RemoveDirectoryW(L"Shelf 1"));
        fprintf(stderr, "Expected %zu bytes, got %d\n", strlen(expected) + 1, n);
        assert(n == (int)strlen(expected) + 1 && !memcmp(out, expected, n));
    } else {
        assert(n == 0 && !memcmp(out, empty, sizeof out));
    }
    DestroyWindow(window);
    puts("Common dialog check passed");
    return 0;
}
