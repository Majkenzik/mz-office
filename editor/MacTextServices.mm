#import <AppKit/AppKit.h>

#include "OfficePage.h"

void OfficePage::prepareMacTextServices()
{
    // On macOS 15 the first access populates a menu. AppKit waits for
    // notifications on the main thread. If LibreOfficeKit's startup thread
    // triggers it, the main thread is already waiting for that thread.
    Q_ASSERT([NSThread isMainThread]);
    @autoreleasepool {
        (void)[NSSpellChecker sharedSpellChecker];
    }
}
