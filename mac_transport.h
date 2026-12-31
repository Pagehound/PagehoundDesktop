// SPDX-License-Identifier: AGPL-3.0-only
#include <CoreFoundation/CoreFoundation.h>
#include <objc/message.h>
#include <objc/runtime.h>

// MediaPlayer's public dictionary keys are NSString constants. Like the
// AppKit chooser, this bridge is compiled as C by Blood on both Mac CPUs.
extern const CFStringRef MPMediaItemPropertyTitle;
extern const CFStringRef MPMediaItemPropertyPlaybackDuration;
extern const CFStringRef MPNowPlayingInfoPropertyElapsedPlaybackTime;
extern const CFStringRef MPNowPlayingInfoPropertyPlaybackRate;
enum { MP_PLAYING = 1, MP_PAUSED = 2, MP_STOPPED = 3, MP_FAILED = 200 };
typedef long (^CommandBlock)(id);
static struct {
    const char *selector;
    int action;
    id command, token;
} commands[] = {
    { "playCommand", PLAY, nil, nil },
    { "pauseCommand", PAUSE, nil, nil },
    { "stopCommand", PAUSE, nil, nil },
    { "togglePlayPauseCommand", TOGGLE, nil, nil },
    { "previousTrackCommand", PREVIOUS, nil, nil },
    { "nextTrackCommand", NEXT, nil, nil },
};
#define COMMAND_COUNT (sizeof commands / sizeof commands[0])
static struct {
    id info;
    int flags, quarters;
    int64_t at, length;
} mac;

static id get_object(id receiver, const char *name) {
    return ((id (*)(id,SEL))objc_msgSend)(receiver, sel_registerName(name));
}
static void send_void(id receiver, const char *name) {
    ((void (*)(id,SEL))objc_msgSend)(receiver, sel_registerName(name));
}
static void send_object(id receiver, const char *name, id argument) {
    ((void (*)(id,SEL,id))objc_msgSend)(receiver, sel_registerName(name), argument);
}
static void playback_state(long state) {
    ((void (*)(id,SEL,long))objc_msgSend)(mac.info, sel_registerName("setPlaybackState:"), state);
}
static void enable_command(id command, BOOL enabled) {
    ((void (*)(id,SEL,BOOL))objc_msgSend)(command, sel_registerName("setEnabled:"), enabled);
}

static void unbind_transport(void) {
    id pool = get_object((id)objc_getClass("NSAutoreleasePool"), "new");
    for (size_t i = 0; i < COMMAND_COUNT; ++i) {
        id command = commands[i].command, token = commands[i].token;
        if (token) {
            enable_command(command, NO);
            send_object(command, "removeTarget:", token);
            send_void(token, "release");
        }
        commands[i].token = commands[i].command = nil;
    }
    playback_state(MP_STOPPED);
    send_object(mac.info, "setNowPlayingInfo:", nil);
    memset(&mac, 0, sizeof mac);
    send_void(pool, "drain");
}

static int bind_transport(uint64_t generation) {
    id pool = get_object((id)objc_getClass("NSAutoreleasePool"), "new");
    id center = get_object((id)objc_getClass("MPRemoteCommandCenter"), "sharedCommandCenter");
    mac.info = get_object((id)objc_getClass("MPNowPlayingInfoCenter"), "defaultCenter");
    mac.flags = -1;
    int ok = center && mac.info;
    for (size_t i = 0; ok && i < COMMAND_COUNT; ++i) {
        id command = get_object(center, commands[i].selector);
        int action = commands[i].action;
        // The center copies the block and both immutable numbers. It
        // returns a separate opaque target needed to remove this handler.
        CommandBlock handler = ^long(id event) {
            (void)event;
            return press(generation, action) ? 0L : (long)MP_FAILED;
        };
        id token = ((id (*)(id,SEL,CommandBlock))objc_msgSend)(
            command, sel_registerName("addTargetWithHandler:"), handler);
        commands[i].command = command;
        commands[i].token = get_object(token, "retain");
        ok = token != nil;
    }
    send_void(pool, "drain");
    return ok;
}

static int publish_transport(int64_t at, int64_t length, int flags, int quarters) {
    // Now Playing advances its clock from the elapsed time and rate.
    // Refresh once per second during playback, immediately when paused.
    if (mac.flags == flags && mac.length == length && mac.quarters == quarters &&
        (mac.at == at || ((flags & PLAYING) && at >= mac.at && at - mac.at < 1000000))) return 1;
    id pool = get_object((id)objc_getClass("NSAutoreleasePool"), "new");
    if (mac.flags != flags) {
        for (size_t i = 0; i < COMMAND_COUNT; ++i)
            enable_command(commands[i].command, supported(commands[i].action));
    }
    double seconds = length / 1000000.0, elapsed = at / 1000000.0;
    double rate = flags & PLAYING ? quarters / 4.0 : 0.0;
    const void *keys[] = { MPMediaItemPropertyTitle, MPMediaItemPropertyPlaybackDuration,
        MPNowPlayingInfoPropertyElapsedPlaybackTime, MPNowPlayingInfoPropertyPlaybackRate };
    const void *values[] = { CFSTR("Pagehound"),
        CFNumberCreate(NULL, kCFNumberDoubleType, &seconds),
        CFNumberCreate(NULL, kCFNumberDoubleType, &elapsed),
        CFNumberCreate(NULL, kCFNumberDoubleType, &rate) };
    CFDictionaryRef info = CFDictionaryCreate(NULL, keys, values, 4,
        &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    send_object(mac.info, "setNowPlayingInfo:", (id)info);
    playback_state(flags & PLAYING ? MP_PLAYING : MP_PAUSED);
    CFRelease(info);
    for (size_t i = 1; i < 4; ++i) CFRelease(values[i]);
    mac.flags = flags;
    mac.at = at;
    mac.length = length;
    mac.quarters = quarters;
    send_void(pool, "drain");
    return 1;
}
