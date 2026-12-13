#pragma once

#include "Common.h"

#ifdef __cplusplus
extern "C" {
#endif

#ifdef DEBUG

/**
 * Toggle tile highlighting on/off
 * Bind to F3 key or similar
 */
void ToggleTileHighlight(void);

/**
 * Get the tile index under mouse (returns -1 if none)
 */
int GetTileUnderMouse(void);

/**
 * Get the current cached tile index
 */
int GetCurrentTileIndex(void);

/**
 * Render tile info window content
 */
void RenderTileInfoWindow(void);

/**
 * Draw diamond border around specified tile (called during tile rendering)
 */
void DrawTileBorder(int tileIndex, TBitmap targetBitmap, TRect tileRect);

/**
 * Check if tile highlighting is enabled
 */
TBoolean IsTileHighlightEnabled(void);

#endif // DEBUG

#ifdef __cplusplus
}
#endif
