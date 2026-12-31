// SPDX-License-Identifier: AGPL-3.0-only
// Included by media_controls.c on Windows and macOS. Only the window
// thread talks to the OS. Button callbacks may run on any thread.
#include <string.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
static SRWLOCK button_lock = SRWLOCK_INIT;
static void lock_buttons(void) { AcquireSRWLockExclusive(&button_lock); }
static void unlock_buttons(void) { ReleaseSRWLockExclusive(&button_lock); }
#else
#include <pthread.h>
static pthread_mutex_t button_lock = PTHREAD_MUTEX_INITIALIZER;
static void lock_buttons(void) { pthread_mutex_lock(&button_lock); }
static void unlock_buttons(void) { pthread_mutex_unlock(&button_lock); }
#endif

enum { PLAYING = 1, SEEK = 2, BACK = 4, FORWARD = 8, DRAG = 16, DISCARD = 32 };
enum { PLAY = 1, PAUSE, TOGGLE, PREVIOUS, NEXT };
static struct {
    uint64_t owner, generation;
    int active, flags;
    unsigned used;
    unsigned char actions[8];
} buttons;

static int supported(int action) {
    if (action == PREVIOUS) return (buttons.flags & (SEEK | BACK)) == (SEEK | BACK);
    if (action == NEXT) return (buttons.flags & (SEEK | FORWARD)) == (SEEK | FORWARD);
    return action == PLAY || action == PAUSE || action == TOGGLE;
}

// A callback keeps its registration's generation, even if delivered
// after removal, switching to the mini player, or losing the output.
static int press(uint64_t generation, int action) {
    lock_buttons();
    int accept = buttons.active && generation == buttons.generation &&
        supported(action) && buttons.used < sizeof buttons.actions;
    if (accept) buttons.actions[buttons.used++] = (unsigned char)action;
    unlock_buttons();
    return accept;
}

#if defined(PH_TEST_TRANSPORT)
static void unbind_transport(void);
static int bind_transport(uint64_t generation);
static int publish_transport(int64_t at, int64_t length, int flags, int quarters);
#elif defined(_WIN32)
#include "windows_transport.h"
#else
#include "mac_transport.h"
#endif

int32_t ph_controls_watch(uint64_t id, int64_t at, int64_t length, int32_t flags, int32_t quarters) {
    // Do not call an OS method under the callback lock. Detach first so
    // even a callback delivered synchronously by removal is harmless.
    lock_buttons();
    int active = buttons.active;
    int changed = buttons.owner != id || ((buttons.flags ^ flags) & (DRAG | SEEK)) || (flags & DISCARD);
    int update = changed || buttons.flags != flags;
    if (changed) {
        buttons.active = 0;
        buttons.used = 0;
        buttons.owner = id;
        ++buttons.generation;
    }
    buttons.flags = flags & ~DISCARD;
    uint64_t generation = buttons.generation;
    unlock_buttons();

    if (changed && active) { unbind_transport(); active = 0; }
    if (!id || (flags & DRAG)) return 0;
    // If the OS service is unavailable, retry on a transport change only.
    if (!active && !update) return 0;
    if ((!active && !bind_transport(generation)) ||
        !publish_transport(at, length, flags & ~DISCARD, quarters)) {
        lock_buttons();
        buttons.active = 0;
        buttons.used = 0;
        ++buttons.generation;
        unlock_buttons();
        unbind_transport();
        return 0;
    }
    if (!active) {
        lock_buttons();
        buttons.active = 1;
        unlock_buttons();
    }
    return 1;
}

int64_t ph_controls_take(uint64_t id) {
    int action = 0;
    lock_buttons();
    while (id && id == buttons.owner && buttons.active && buttons.used) {
        action = buttons.actions[0];
        memmove(buttons.actions, buttons.actions + 1, --buttons.used);
        if (supported(action)) break;
        action = 0;
    }
    unlock_buttons();
    return action;
}
