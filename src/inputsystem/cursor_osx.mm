#import <Cocoa/Cocoa.h>

bool InputSystem_IsOSXWindowVisible(void *handle)
{
    NSWindow *window = (NSWindow *)handle;
    return [window isVisible] && ![window isMiniaturized] &&
        ([window occlusionState] & NSWindowOcclusionStateVisible) != 0;
}

// The 64-bit launcher supplies an opaque NSWindow pointer. Return Source-style
// content coordinates (origin at the top left), independent of the renderer.
void InputSystem_GetOSXCursorPosition(void *handle, int *x, int *y)
{
    NSWindow *window = (NSWindow *)handle;
    NSView *view = [window contentView];
    NSPoint point = [window convertPointFromScreen:[NSEvent mouseLocation]];
    point = [view convertPoint:point fromView:nil];
    NSRect bounds = [view bounds];
    *x = static_cast<int>(point.x - bounds.origin.x);
    *y = static_cast<int>([view isFlipped] ? point.y - bounds.origin.y : NSMaxY(bounds) - point.y);
}
