#import <Cocoa/Cocoa.h>
#include <math.h>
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

bool Cocoa_GetCenteredWindowTopLeft(void *handle, int &x, int &y)
{
    NSCAssert([NSThread isMainThread], @"Window operations require the main thread");
    NSWindow *window = (NSWindow *)handle;
    NSArray *screens = [NSScreen screens];
    if (!window || !screens || [screens count] == 0)
        return false;

    NSScreen *primaryScreen = [screens objectAtIndex:0];
    NSScreen *targetScreen = [window screen];
    if (!targetScreen)
        targetScreen = [NSScreen mainScreen];
    if (!targetScreen)
        targetScreen = primaryScreen;

    CGFloat primaryHeight = [primaryScreen frame].size.height;
    NSRect visible = [targetScreen visibleFrame];
    NSRect winFrame = [window frame];

    CGFloat visibleTop = primaryHeight - NSMaxY(visible);
    CGFloat left = visible.origin.x + floor((visible.size.width - winFrame.size.width) * 0.5);
    if (left < visible.origin.x)
        left = visible.origin.x;

    CGFloat top = visibleTop + floor((visible.size.height - winFrame.size.height) * 0.5);
    if (top < visibleTop)
        top = visibleTop;

    x = (int)left;
    y = (int)top;
    return true;
}
