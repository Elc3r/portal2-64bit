#ifndef APPFRAMEWORK_COCOAHELPERS_H
#define APPFRAMEWORK_COCOAHELPERS_H

// Main-thread operations on the opaque NSWindow handle returned by the
// 64-bit Cocoa launcher. No Carbon WindowRef conversion is involved.
void Cocoa_RestoreWindow(void *window);
void Cocoa_MinimizeWindow(void *window);
void Cocoa_InvalidateWindow(void *window);
bool Cocoa_GetCenteredWindowTopLeft(void *window, int &x, int &y);

#endif
