#import <Cocoa/Cocoa.h>
#include "appframework/cocoahelpers.h"

void Cocoa_RestoreWindow(void *handle)
{
    NSCAssert([NSThread isMainThread], @"Window operations require the main thread");
    NSWindow *window = (NSWindow *)handle;
    if ([window isMiniaturized]) [window deminiaturize:nil];
    [window makeKeyAndOrderFront:nil];
}

void Cocoa_MinimizeWindow(void *handle)
{
    NSCAssert([NSThread isMainThread], @"Window operations require the main thread");
    [(NSWindow *)handle miniaturize:nil];
}

void Cocoa_InvalidateWindow(void *handle)
{
    NSCAssert([NSThread isMainThread], @"Window operations require the main thread");
    [[(NSWindow *)handle contentView] setNeedsDisplay:YES];
}
