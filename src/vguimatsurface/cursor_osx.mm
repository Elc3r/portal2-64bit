#import <Cocoa/Cocoa.h>
#undef MIN
#undef MAX
#define DONT_DEFINE_BOOL
#include "vgui/cursor.h"

void SurfaceSetOSXCursor(vgui::HCursor shape)
{
    NSCursor *cursor = [NSCursor arrowCursor];
    switch (shape)
    {
    case vgui::dc_ibeam: cursor = [NSCursor IBeamCursor]; break;
    case vgui::dc_crosshair: cursor = [NSCursor crosshairCursor]; break;
    case vgui::dc_up: cursor = [NSCursor resizeUpCursor]; break;
    case vgui::dc_sizewe: cursor = [NSCursor resizeLeftRightCursor]; break;
    case vgui::dc_sizens:
    case vgui::dc_sizenwse:
    case vgui::dc_sizenesw: cursor = [NSCursor resizeUpDownCursor]; break;
    case vgui::dc_sizeall: cursor = [NSCursor openHandCursor]; break;
    case vgui::dc_no: cursor = [NSCursor operationNotAllowedCursor]; break;
    case vgui::dc_hand: cursor = [NSCursor pointingHandCursor]; break;
    default: break; // Cocoa has no public busy cursor; retain the arrow.
    }
    if ([NSThread isMainThread]) [cursor set];
    else dispatch_async(dispatch_get_main_queue(), ^{ [cursor set]; });
}
