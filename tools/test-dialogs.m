// Compile this translation unit only on disposable Mac runners.
#import <AppKit/AppKit.h>
#ifdef NDEBUG
#error Dialog checks require assertions
#endif
#include <assert.h>

static BOOL folder, cancelled;
static NSURL *directory;
static NSString *const suggestion = @"A short novel.epub";

static void prepare_panel(NSSavePanel *panel) {
    if (folder) {
        assert([panel isKindOfClass:NSOpenPanel.class]);
        NSOpenPanel *open = (NSOpenPanel *)panel;
        assert(open.canChooseDirectories && !open.canChooseFiles && !open.allowsMultipleSelection);
    } else {
        assert(![panel isKindOfClass:NSOpenPanel.class]);
        assert([panel.nameFieldStringValue isEqualToString:suggestion]);
    }
    panel.directoryURL = directory;
    // Use only this panel's own cancel action inside its modal run loop.
    NSTimer *timer = [NSTimer timerWithTimeInterval:0.2 repeats:YES block:^(NSTimer *sender) {
        if (!panel.isVisible || NSApp.modalWindow != panel ||
            ![panel.directoryURL.URLByResolvingSymlinksInPath.path isEqualToString:directory.URLByResolvingSymlinksInPath.path]) return;
        [sender invalidate];
        assert(!cancelled);
        cancelled = YES;
        [panel cancel:nil];
    }];
    [NSRunLoop.mainRunLoop addTimer:timer forMode:NSModalPanelRunLoopMode];
}

#define PH_DIALOG_TEST
#include "../pick_files.c"

int main(int argc, char **argv) {
    @autoreleasepool {
        assert(argc == 3 && !strcmp(argv[2], "cancel"));
        folder = !strcmp(argv[1], "folder");
        assert(folder || !strcmp(argv[1], "save"));
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
        [NSApp finishLaunching];
        directory = [NSURL fileURLWithPath:NSFileManager.defaultManager.currentDirectoryPath isDirectory:YES];
        char out[4096] = {0}, empty[4096] = {0};
        const char *name = suggestion.UTF8String;
        int n = folder ? ph_pick_folder(out, sizeof out) : ph_save_as(name, strlen(name), out, sizeof out);
        assert(cancelled && n == 0 && !memcmp(out, empty, sizeof out));

        // AppKit disallows programmatic OK. Check the real URL conversion
        // separately, including a short destination and a non-file URL.
        NSURL *url = folder ? directory : [directory URLByAppendingPathComponent:suggestion];
        const char *expected = url.path.fileSystemRepresentation;
        size_t used = 0;
        assert(!add_file_url(out, sizeof out, &used, [NSURL URLWithString:@"https://example.invalid/book"]));
        assert(!add_file_url(out, strlen(expected), &used, url) && used == 0);
        assert(add_file_url(out, sizeof out, &used, url));
        assert(used == strlen(expected) + 1 && !memcmp(out, expected, used));
        puts("AppKit modal cancellation and file URL checks passed");
    }
    return 0;
}
