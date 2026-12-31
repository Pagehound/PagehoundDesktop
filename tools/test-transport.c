// SPDX-License-Identifier: AGPL-3.0-only
// Standalone check for the two callback-based players. Linux exercises
// the exact queue with a fake service, including service failures.
#ifdef __linux__
#define PH_TEST_TRANSPORT
#endif
#include "../media_controls.c"
#include <assert.h>
#include <stdio.h>
#ifdef NDEBUG
#error Transport tests require assertions
#endif

#if defined(PH_TEST_TRANSPORT)
static unsigned registrations, removals;
static int fail_bind, fail_publish;
static uint64_t registered;
static int bind_transport(uint64_t generation) {
    ++registrations;
    registered = generation;
    return !fail_bind;
}
static int publish_transport(int64_t at, int64_t length, int flags, int quarters) {
    assert(at >= 0 && at < length && !(flags & (DRAG | DISCARD)) && quarters == 4);
    return !fail_publish;
}
static void unbind_transport(void) {
    ++removals;
    assert(!press(registered, PLAY));
}
#elif defined(_WIN32)
static HRESULT STDMETHODCALLTYPE next_key(ButtonArgs *args,
        enum __x_ABI_CWindows_CMedia_CSystemMediaTransportControlsButton *key) {
    (void)args;
    *key = SystemMediaTransportControlsButton_Next;
    return S_OK;
}
static void check_windows(uint64_t generation, int full) {
    Controls *c = win.controls;
    assert(c && win.subscribed);
    boolean enabled;
    assert(SUCCEEDED(c->lpVtbl->get_IsEnabled(c, &enabled)) && enabled);
    assert(SUCCEEDED(c->lpVtbl->get_IsNextEnabled(c, &enabled)) && !!enabled == full);
    enum __x_ABI_CWindows_CMedia_CMediaPlaybackStatus status;
    assert(SUCCEEDED(c->lpVtbl->get_PlaybackStatus(c, &status)));
    assert(status == (full ? MediaPlaybackStatus_Playing : MediaPlaybackStatus_Paused));
    struct __x_ABI_CWindows_CMedia_CISystemMediaTransportControlsButtonPressedEventArgsVtbl methods = {0};
    methods.get_Button = next_key;
    ButtonArgs args = { &methods };
    Subscription sub = { { &button_methods }, 1, generation };
    assert(SUCCEEDED(sub.handler.lpVtbl->Invoke(&sub.handler, c, &args)));
    assert(ph_controls_take(1) == (full ? NEXT : 0));
}
#elif defined(__APPLE__)
static void check_mac(int full) {
    assert(mac.info && commands[0].token);
    long state = ((long (*)(id,SEL))objc_msgSend)(mac.info, sel_registerName("playbackState"));
    assert(state == (full ? MP_PLAYING : MP_PAUSED));
    CFDictionaryRef info = (CFDictionaryRef)get_object(mac.info, "nowPlayingInfo");
    assert(info && CFEqual(CFDictionaryGetValue(info, MPMediaItemPropertyTitle), CFSTR("Pagehound")));
    for (size_t i = 0; i < COMMAND_COUNT; i++) {
        BOOL enabled = ((BOOL (*)(id,SEL))objc_msgSend)(commands[i].command, sel_registerName("isEnabled"));
        assert(!!enabled == (full || commands[i].action < PREVIOUS));
    }
}
#endif

static int watch(uint64_t owner, int flags) {
    return ph_controls_watch(owner, 1000000, 90000000, flags, 4);
}

int main(void) {
#if defined(_WIN32)
    HWND window = CreateWindowExW(0, L"STATIC", L"Pagehound", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
        0, 0, 320, 240, NULL, NULL, GetModuleHandleW(NULL), NULL);
    assert(window);
#elif defined(__APPLE__)
    id pool = get_object((id)objc_getClass("NSAutoreleasePool"), "new");
    assert(get_object((id)objc_getClass("NSApplication"), "sharedApplication"));
#endif
    int full = PLAYING | SEEK | BACK | FORWARD;
    assert(watch(1, full));
    uint64_t first = buttons.generation;
#if defined(_WIN32)
    check_windows(first, 1);
#elif defined(__APPLE__)
    check_mac(1);
#endif
    assert(press(first, PREVIOUS) && press(first, NEXT));
    assert(watch(1, full & ~BACK));
    assert(ph_controls_take(2) == 0 && ph_controls_take(1) == NEXT);
    assert(press(first, TOGGLE) && watch(1, 0));
    assert(!press(first, PLAY) && !ph_controls_take(1));
    uint64_t mini = buttons.generation;
#if defined(_WIN32)
    check_windows(mini, 0);
#elif defined(__APPLE__)
    check_mac(0);
#endif
    assert(!press(mini, NEXT) && !press(mini, PREVIOUS));
    assert(press(mini, PLAY) && press(mini, PAUSE));
    assert(ph_controls_take(1) == PLAY && ph_controls_take(1) == PAUSE);
    assert(!watch(1, DRAG) && !press(mini, PLAY));
    assert(watch(1, full));
    uint64_t before_loss = buttons.generation;
    assert(press(before_loss, TOGGLE));
    assert(watch(1, (full & ~PLAYING) | DISCARD));
    assert(!press(before_loss, PLAY) && !ph_controls_take(1));
    uint64_t old = buttons.generation;
    for (int i = 0; i < 8; i++) assert(press(old, NEXT));
    assert(!press(old, NEXT) && watch(2, full));
    assert(!press(old, PLAY) && !ph_controls_take(2));
    assert(press(buttons.generation, PAUSE));
    // Keep independent OS references long enough to check that releasing
    // our own handles also turns off the actual system controls.
#if defined(_WIN32)
    assert(SUCCEEDED(RoInitialize(RO_INIT_SINGLETHREADED)));
    Controls *last = win.controls;
    last->lpVtbl->AddRef(last);
#elif defined(__APPLE__)
    id last = get_object(mac.info, "retain");
#endif
    assert(!watch(0, 0) && !ph_controls_take(2));
#if defined(PH_TEST_TRANSPORT)
    assert(registrations == removals);
    fail_bind = 1;
    assert(!watch(3, 0));
    unsigned attempts = registrations;
    assert(!watch(3, 0) && registrations == attempts);
    fail_bind = 0;
    fail_publish = 1;
    assert(!watch(3, PLAYING));
    uint64_t canceled = registered;
    fail_publish = 0;
    assert(watch(3, 0) && !press(canceled, TOGGLE));
    assert(!watch(0, 0) && registrations == removals);
#elif defined(_WIN32)
    assert(!win.controls && !win.initialized);
    boolean enabled;
    assert(SUCCEEDED(last->lpVtbl->get_IsEnabled(last, &enabled)) && !enabled);
    last->lpVtbl->Release(last);
    RoUninitialize();
    DestroyWindow(window);
#elif defined(__APPLE__)
    assert(!mac.info && !commands[0].token);
    assert(!get_object(last, "nowPlayingInfo"));
    send_void(last, "release");
    send_void(pool, "drain");
#endif
    puts("Verified media control ownership, command delivery, interruption and release.");
    return 0;
}
