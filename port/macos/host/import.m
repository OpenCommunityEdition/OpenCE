#import <Cocoa/Cocoa.h>
#include "xiso.h"

void macos_activate(void) {
    @autoreleasepool {
        [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
        [NSApp activate];
    }
}

int macos_import_maps(const char *root, const char *image) {
    @autoreleasepool {
        char error[1024] = {0};
        NSOpenPanel *panel = nil;
        if (!image) {
            panel = [NSOpenPanel openPanel];
            panel.message = @"Choose your Xbox Halo disc image (.iso or .xiso). OpenCE will copy the maps into Application Support.";
            panel.prompt = @"Import";
            if ([panel runModal] != NSModalResponseOK) return 0;
            image = panel.URL.fileSystemRepresentation;
        }
        if (xiso_extract_maps(image, root, NULL, NULL, error, sizeof(error))) return 1;
        fprintf(stderr, "%s\n", error);
        if (panel) {
            NSAlert *alert = [[NSAlert alloc] init];
            alert.messageText = @"OpenCE could not import the game";
            alert.informativeText = [NSString stringWithUTF8String:error] ?: @"Invalid disc image";
            [alert runModal];
            [alert release];
        }
        return 0;
    }
}
