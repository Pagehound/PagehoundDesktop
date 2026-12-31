// SPDX-License-Identifier: AGPL-3.0-only
#include <roapi.h>
#include <winstring.h>
#include <systemmediatransportcontrolsinterop.h>
#include <windows.media.h>
#include <stdlib.h>

typedef __x_ABI_CWindows_CMedia_CISystemMediaTransportControls Controls;
typedef __x_ABI_CWindows_CMedia_CISystemMediaTransportControlsButtonPressedEventArgs ButtonArgs;
typedef __FITypedEventHandler_2_Windows__CMedia__CSystemMediaTransportControls_Windows__CMedia__CSystemMediaTransportControlsButtonPressedEventArgs ButtonHandler;
typedef struct __FITypedEventHandler_2_Windows__CMedia__CSystemMediaTransportControls_Windows__CMedia__CSystemMediaTransportControlsButtonPressedEventArgsVtbl ButtonMethods;

// The two Windows SDKs supply the C interfaces but do not both export
// these WinRT and desktop interop IIDs in their import libraries.
static const IID interop_iid = {0xddb0472d,0xc911,0x4a1f,{0x86,0xd9,0xdc,0x3d,0x71,0xa9,0x5f,0x5a}};
static const IID controls_iid = {0x99fa3ff4,0x1742,0x42a6,{0x90,0x2e,0x08,0x7d,0x41,0xf9,0x65,0xec}};
static const IID handler_iid = {0x0557e996,0x7b23,0x5bae,{0xaa,0x81,0xea,0x0d,0x67,0x11,0x43,0xa4}};
static const IID agile_iid = {0x94ea2b94,0xe9cc,0x49e0,{0xc0,0xff,0xee,0x64,0xca,0x8f,0x5b,0x90}};

typedef struct {
    ButtonHandler handler;
    LONG refs;
    uint64_t generation;
} Subscription;

static ULONG STDMETHODCALLTYPE retain_handler(ButtonHandler *self) {
    return InterlockedIncrement(&((Subscription *)self)->refs);
}
static ULONG STDMETHODCALLTYPE release_handler(ButtonHandler *self) {
    LONG refs = InterlockedDecrement(&((Subscription *)self)->refs);
    if (!refs) free(self);
    return refs;
}
static HRESULT STDMETHODCALLTYPE query_handler(ButtonHandler *self, REFIID iid, void **out) {
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualIID(iid, &IID_IUnknown) && !IsEqualIID(iid, &handler_iid) &&
        !IsEqualIID(iid, &agile_iid)) return E_NOINTERFACE;
    *out = self;
    retain_handler(self);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE on_button(ButtonHandler *self, Controls *sender, ButtonArgs *args) {
    (void)sender;
    enum __x_ABI_CWindows_CMedia_CSystemMediaTransportControlsButton key;
    HRESULT hr = args->lpVtbl->get_Button(args, &key);
    if (FAILED(hr)) return hr;
    int action;
    switch (key) {
    case SystemMediaTransportControlsButton_Play: action = PLAY; break;
    case SystemMediaTransportControlsButton_Pause:
    case SystemMediaTransportControlsButton_Stop: action = PAUSE; break;
    case SystemMediaTransportControlsButton_Previous: action = PREVIOUS; break;
    case SystemMediaTransportControlsButton_Next: action = NEXT; break;
    default: return S_OK;
    }
    press(((Subscription *)self)->generation, action);
    return S_OK;
}
static ButtonMethods button_methods = { query_handler, retain_handler, release_handler, on_button };

static struct {
    Controls *controls;
    EventRegistrationToken token;
    int initialized, subscribed, flags;
} win;

static BOOL CALLBACK find_player(HWND window, LPARAM out) {
    if (!IsWindowVisible(window) || GetWindow(window, GW_OWNER) ||
        (GetWindowLongPtrW(window, GWL_EXSTYLE) & WS_EX_TOOLWINDOW)) return TRUE;
    *(HWND *)out = window;
    return FALSE;
}

static void unbind_transport(void) {
    Controls *c = win.controls;
    if (c) {
        if (win.subscribed) c->lpVtbl->remove_ButtonPressed(c, win.token);
        c->lpVtbl->put_IsEnabled(c, FALSE);
        c->lpVtbl->put_PlaybackStatus(c, MediaPlaybackStatus_Closed);
        c->lpVtbl->Release(c);
    }
    if (win.initialized) RoUninitialize();
    memset(&win, 0, sizeof win);
}

static int bind_transport(uint64_t generation) {
    HWND window = NULL;
    EnumThreadWindows(GetCurrentThreadId(), find_player, (LPARAM)&window);
    if (!window) return 0;
    HRESULT hr = RoInitialize(RO_INIT_SINGLETHREADED);
    if (hr == RPC_E_CHANGED_MODE) hr = RoInitialize(RO_INIT_MULTITHREADED);
    if (FAILED(hr)) return 0;
    win.initialized = 1;
    win.flags = -1;
    static const WCHAR name[] = L"Windows.Media.SystemMediaTransportControls";
    HSTRING class_name;
    if (FAILED(WindowsCreateString(name, ARRAYSIZE(name) - 1, &class_name))) return 0;
    ISystemMediaTransportControlsInterop *factory = NULL;
    hr = RoGetActivationFactory(class_name, &interop_iid, (void **)&factory);
    WindowsDeleteString(class_name);
    if (FAILED(hr)) return 0;
    hr = factory->lpVtbl->GetForWindow(factory, window, &controls_iid, (void **)&win.controls);
    factory->lpVtbl->Release(factory);
    if (FAILED(hr)) return 0;

    Subscription *sub = calloc(1, sizeof *sub);
    if (!sub) return 0;
    sub->handler.lpVtbl = &button_methods;
    sub->refs = 1;
    sub->generation = generation;
    Controls *c = win.controls;
    hr = c->lpVtbl->add_ButtonPressed(c, &sub->handler, &win.token);
    release_handler(&sub->handler);
    win.subscribed = SUCCEEDED(hr);
    return win.subscribed;
}

static int publish_transport(int64_t at, int64_t length, int flags, int quarters) {
    (void)at; (void)length; (void)quarters;
    if (win.flags == flags) return 1;
    Controls *c = win.controls;
    if (win.flags == -1 && (FAILED(c->lpVtbl->put_IsPlayEnabled(c, TRUE)) ||
            FAILED(c->lpVtbl->put_IsPauseEnabled(c, TRUE)) ||
            FAILED(c->lpVtbl->put_IsStopEnabled(c, TRUE)))) return 0;
    if (FAILED(c->lpVtbl->put_IsPreviousEnabled(c, supported(PREVIOUS))) ||
        FAILED(c->lpVtbl->put_IsNextEnabled(c, supported(NEXT))) ||
        FAILED(c->lpVtbl->put_PlaybackStatus(c, flags & PLAYING ?
            MediaPlaybackStatus_Playing : MediaPlaybackStatus_Paused)) ||
        (win.flags == -1 && FAILED(c->lpVtbl->put_IsEnabled(c, TRUE)))) return 0;
    win.flags = flags;
    return 1;
}
