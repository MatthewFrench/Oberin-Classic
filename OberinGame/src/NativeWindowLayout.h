#ifndef OBERIN_NATIVE_WINDOW_LAYOUT_H
#define OBERIN_NATIVE_WINDOW_LAYOUT_H

#include <stdint.h>

typedef struct NativeWindowFrame
{
    int x, y, width, height; /* SDL client bounds, including any in-client menu. */
    int top, left, bottom, right; /* Measured native decorations. */
} NativeWindowFrame;

#ifdef __APPLE__
#ifdef __cplusplus
extern "C"
#endif
int nwl_ReadCocoaBorders(void* windowPointer, NativeWindowFrame* frame);
#endif

typedef struct NativeWindowWorkArea
{
    int x, y, width, height;
} NativeWindowWorkArea;

/* Optional trailing preference: older files must never opt into a new layout. */
static inline int nwl_ReadPendingDefaultLayout(int (*readBytes)(void*, long))
{
    int32_t pending = 0;
    return readBytes(&pending, sizeof(pending)) == 0 && pending == 1;
}

static inline int nwl_WritePendingDefaultLayout(int (*writeBytes)(void*, long), int pending)
{
    int32_t stored = pending ? 1 : 0;
    return writeBytes(&stored, sizeof(stored));
}

/* Only the fresh Statistics/Character/Map stack is managed. Leave all output
 * untouched if there is no room, or if the positions came from saved prefs. */
static inline int nwl_PlanDefaultPanelStack(int pending, const NativeWindowFrame* mainWindow,
                                           const NativeWindowWorkArea* area,
                                           NativeWindowFrame panels[3])
{
    const int gap = 6;
    int64_t stackHeight = 2 * gap;
    int64_t stackWidth = 0;
    if (!pending || !mainWindow || !area || !panels ||
        area->width <= 0 || area->height <= 0 || mainWindow->width <= 0)
    {
        return 0;
    }
    for (int i = 0; i < 3; ++i)
    {
        const NativeWindowFrame* panel = &panels[i];
        if (panel->width <= 0 || panel->height <= 0 || panel->top < 0 ||
            panel->left < 0 || panel->bottom < 0 || panel->right < 0)
        {
            return 0;
        }
        const int64_t width = (int64_t)panel->width + panel->left + panel->right;
        if (width > stackWidth)
        {
            stackWidth = width;
        }
        stackHeight += (int64_t)panel->height + panel->top + panel->bottom;
    }
    if (stackHeight > area->height || stackWidth > area->width)
    {
        return 0;
    }

    const int64_t areaRight = (int64_t)area->x + area->width;
    const int64_t areaBottom = (int64_t)area->y + area->height;
    int64_t x = (int64_t)mainWindow->x + mainWindow->width + mainWindow->right + gap;
    if (x + stackWidth > areaRight)
    {
        x = (int64_t)mainWindow->x - mainWindow->left - gap - stackWidth;
    }
    if (x < area->x || x + stackWidth > areaRight)
    {
        return 0;
    }
    int64_t y = (int64_t)mainWindow->y - mainWindow->top;
    if (y + stackHeight > areaBottom)
    {
        y = areaBottom - stackHeight;
    }
    if (y < area->y)
    {
        y = area->y;
    }
    for (int i = 0; i < 3; ++i)
    {
        panels[i].x = (int)(x + panels[i].left);
        panels[i].y = (int)(y + panels[i].top);
        y += (int64_t)panels[i].height + panels[i].top + panels[i].bottom + gap;
    }
    return 1;
}

#endif
