#import <AppKit/AppKit.h>
#include "NativeWindowLayout.h"

// SDL's Cocoa backend positions the content rectangle in screen points, but
// our bundled SDL does not supply the surrounding title bar measurements.
int nwl_ReadCocoaBorders(void* windowPointer, NativeWindowFrame* frame)
{
    NSWindow* window = (__bridge NSWindow*)windowPointer;
    if (!window || !frame)
        return 0;

    const NSRect outer = window.frame;
    const NSRect inner = [window contentRectForFrameRect:outer];
    frame->top = (int)ceil(NSMaxY(outer) - NSMaxY(inner));
    frame->left = (int)ceil(NSMinX(inner) - NSMinX(outer));
    frame->bottom = (int)ceil(NSMinY(inner) - NSMinY(outer));
    frame->right = (int)ceil(NSMaxX(outer) - NSMaxX(inner));
    return 1;
}
