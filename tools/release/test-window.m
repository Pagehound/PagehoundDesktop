// Read only the launched app's window geometry on a disposable DMG runner.
// No window titles, screenshots, Accessibility control or simulated input.
#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#include <math.h>
#include <signal.h>
#include <sys/stat.h>

static CGSize visibleSize(pid_t pid) {
    NSArray *windows = CFBridgingRelease(CGWindowListCopyWindowInfo(
        kCGWindowListOptionOnScreenOnly | kCGWindowListExcludeDesktopElements, kCGNullWindowID));
    CGSize best = CGSizeZero;
    for (NSDictionary *info in windows) {
        if ([info[(__bridge NSString *)kCGWindowOwnerPID] intValue] != pid ||
            [info[(__bridge NSString *)kCGWindowLayer] intValue] != 0) continue;
        CGRect rect;
        NSDictionary *bounds = info[(__bridge NSString *)kCGWindowBounds];
        if (bounds && CGRectMakeWithDictionaryRepresentation((__bridge CFDictionaryRef)bounds, &rect)
            && rect.size.width * rect.size.height > best.width * best.height) best = rect.size;
    }
    return best;
}

static BOOL launch(NSURL *executable, NSString *path, int width, int height, CGSize *measured) {
    NSData *data = [NSJSONSerialization dataWithJSONObject:@{@"width": @(width), @"height": @(height)}
                                                   options:0 error:NULL];
    if (![data writeToFile:path atomically:YES]) return NO;
    NSTask *app = [NSTask new];
    app.executableURL = executable;
    app.currentDirectoryURL = [NSURL fileURLWithPath:@"/tmp" isDirectory:YES];
    NSError *error = nil;
    if (![app launchAndReturnError:&error]) { NSLog(@"Launch failed: %@", error); return NO; }

    BOOL stable = NO;
    CGSize last = CGSizeZero;
    int steady = 0;
    for (int i = 0; i < 200 && app.running; ++i) {
        @autoreleasepool {
            [NSThread sleepForTimeInterval:0.1];
            CGSize size = visibleSize(app.processIdentifier);
            // Core Graphics reports the outer frame in points, including any title bar.
            BOOL fits = fabs(size.width - width) <= 1 && size.height >= height - 1 && size.height <= height + 64;
            steady = fits && CGSizeEqualToSize(size, last) ? steady + 1 : 0;
            last = size;
            if (steady >= 10 && i >= 49) { stable = YES; break; }
        }
    }
    NSLog(@"Seeded %d x %d, observed %.0f x %.0f", width, height, last.width, last.height);
    if (!app.running) return NO;
    // Same shutdown as the launch smoke test. This verifies restore, not saving a resize.
    [app terminate];
    for (int i = 0; i < 50 && app.running; ++i) [NSThread sleepForTimeInterval:0.1];
    if (app.running) { kill(app.processIdentifier, SIGKILL); stable = NO; }
    [app waitUntilExit];
    *measured = last;
    return stable && ((app.terminationReason == NSTaskTerminationReasonUncaughtSignal && app.terminationStatus == SIGTERM)
        || (app.terminationReason == NSTaskTerminationReasonExit && app.terminationStatus == 0));
}

int main(int argc, const char **argv) {
    @autoreleasepool {
        NSDictionary *env = NSProcessInfo.processInfo.environment;
#ifdef __arm64__
        BOOL runner = [env[@"RUNNER_ARCH"] isEqual:@"ARM64"] && [env[@"GITHUB_JOB"] isEqual:@"build"];
#else
        BOOL runner = [env[@"RUNNER_ARCH"] isEqual:@"X64"] && [env[@"GITHUB_JOB"] isEqual:@"smoke"];
#endif
        if (argc != 2 || !runner || ![env[@"GITHUB_ACTIONS"] isEqual:@"true"] ||
            ![env[@"RUNNER_ENVIRONMENT"] isEqual:@"github-hosted"]) return 2;
        NSString *support = NSSearchPathForDirectoriesInDomains(NSApplicationSupportDirectory, NSUserDomainMask, YES).firstObject;
        NSString *root = [support stringByAppendingPathComponent:@"Pagehound"];
        if (!support.length || mkdir(root.fileSystemRepresentation, 0700) != 0) {
            NSLog(@"Requires a fresh Pagehound profile");
            return 2;
        }
        NSString *desktop = [root stringByAppendingPathComponent:@"Desktop"];
        NSString *path = [desktop stringByAppendingPathComponent:@"window.json"];
        NSURL *app = [NSURL fileURLWithPath:[NSString stringWithUTF8String:argv[1]]];
        CGSize a, b;
        BOOL ok = mkdir(desktop.fileSystemRepresentation, 0700) == 0 &&
                  launch(app, path, 528, 360, &a) && launch(app, path, 704, 464, &b) &&
                  fabs(b.width - a.width - 176) <= 1 && fabs(b.height - a.height - 104) <= 1;
        if (![NSFileManager.defaultManager removeItemAtPath:root error:NULL]) return 3;
        return ok ? 0 : 1;
    }
}
