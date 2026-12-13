#include "TileHighlight.h"
#include "Toolbox.h"
#include "Graphics.h"
#include "Common.h"
#include "Inventory.h"
#include "Globals.h"
#include "Shell.h"
#include "Creatures.h"
#include "GameText.h"
#include <stdio.h>
#include <stdlib.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifdef DEBUG

//=============================================================================
// Globals
//=============================================================================

static TBoolean g_borderEnabled = true;
static int g_currentTileIndex = -1;
static UInt16 g_currentTileID = 0;
static int g_currentWorldRow = 0;
static int g_currentWorldCol = 0;

// External references
extern TRect destRect[kMaxScreenElements];
extern TRect destScreenRect[kMaxScreenElements];
extern UInt16 mapToScreenRow[kMaxScreenElements];
extern UInt16 mapToScreenCol[kMaxScreenElements];
extern TRect playScreenRect;
extern UInt16 playerRow;
extern UInt16 playerCol;
extern UInt16 clientMap[kMapWidth][kMapHeight];  // Client's world map
extern TBoolean canWalkOn[kMaxIcons];
extern TBoolean canSwimIn[kMaxIcons];
extern TBoolean canFlyOver[kMaxIcons];
extern TBoolean doorway[kMaxIcons];
extern TBoolean sign[kMaxIcons];
extern TBoolean elevated[kMaxIcons];
extern UInt8 sourceGrid[kMaxIcons];
extern UInt16 base[kMaxIcons];
extern int tbTileInfoWindow;
extern TBoolean windowVisible[kMaxWindows];
extern TRect playScreenRect;

// Creature data arrays (read on-demand, not cached)
extern UInt16 state[kMaxScreenElements];
extern int creatureID[kMaxScreenElements];
extern UInt8 creatureHealth[kMaxScreenElements];
extern UInt8 creatureDirection[kMaxScreenElements];
extern TBoolean poisoned[kMaxScreenElements];
extern TBoolean cursed[kMaxScreenElements];
extern TBoolean isPet[kMaxScreenElements];
extern TBoolean afk[kMaxScreenElements];
extern TBoolean gmChar[kMaxScreenElements];
extern TBoolean questChar[kMaxScreenElements];
extern TBoolean stealthChar[kMaxScreenElements];
extern TBoolean morphed[kMaxScreenElements];
extern TBoolean regenerating[kMaxScreenElements];

// For pixel-perfect click detection
extern TBoolean gr_ClickedOnCreatureRegion(TPoint pt, int i);

// For creature rendering
extern void gr_GetCreatureRect(int i, TRect *r);
extern TBitmap creatureGridBMP[11];
extern TBitmap creatureGridMaskBMP[11];
extern TBitmap creatureColorizerBMP;
extern void tb_ColorizeCreature(TBitmap workBMP, int color, TRect *a);

//=============================================================================
// Toggle highlighting
//=============================================================================

void ToggleTileHighlight(void)
{
    g_borderEnabled = !g_borderEnabled;
}

TBoolean IsTileHighlightEnabled(void)
{
    return g_borderEnabled;
}

int GetCurrentTileIndex(void)
{
    return g_currentTileIndex;
}

//=============================================================================
// Get tile under mouse (public function)
//=============================================================================

int GetTileUnderMouse(void)
{
    TPoint mousePt;
    tb_GetLocalMousePosition(tbWindow, &mousePt);
    
    // Check if mouse is actually over main window content (not floating windows)
    if (!tb_LocalPointInContent(tbWindow, mousePt))
    {
        g_currentTileIndex = -1;
        return -1;
    }
    
    // Check if mouse is in play area
    if (!tb_PointInRect(mousePt, &playScreenRect))
    {
        g_currentTileIndex = -1;
        return -1;
    }
    
    // Find closest tile
    int closestTile = -1;
    int minDistance = 1000;
    
    for (int i = 0; i < kMaxScreenElements; i++)
    {
        if (tb_PointInRect(mousePt, &destScreenRect[i]))
        {
            int centerX = destScreenRect[i].left + 
                         ((destScreenRect[i].right - destScreenRect[i].left) / 2);
            int centerY = destScreenRect[i].top + 
                         ((destScreenRect[i].bottom - destScreenRect[i].top) / 2);
            
            int distX = abs(centerX - mousePt.h);
            int distY = abs(centerY - mousePt.v);
            int distance = distX + distY;
            
            if (distance < minDistance)
            {
                minDistance = distance;
                closestTile = i;
            }
        }
    }
    
    // Update cached tile info
    if (closestTile >= 0)
    {
        int worldRow = mapToScreenRow[closestTile] + playerRow;
        int worldCol = mapToScreenCol[closestTile] + playerCol;
        
        if (worldRow >= 0 && worldRow < kMapWidth && worldCol >= 0 && worldCol < kMapHeight)
        {
            g_currentTileIndex = closestTile;
            g_currentTileID = clientMap[worldRow][worldCol];
            g_currentWorldRow = worldRow;
            g_currentWorldCol = worldCol;
            return closestTile;
        }
    }
    
    g_currentTileIndex = -1;
    return -1;
}

//=============================================================================
// Find tile under mouse (internal helper - kept for compatibility)
//=============================================================================

static int FindTileUnderMouse(TPoint mousePt)
{
    // Check if mouse is in play area
    if (!tb_PointInRect(mousePt, &playScreenRect))
    {
        return -1;
    }
    
    // Find closest tile (handles overlapping tiles in isometric view)
    int closestTile = -1;
    int minDistance = 1000;
    
    for (int i = 0; i < kMaxScreenElements; i++)
    {
        if (tb_PointInRect(mousePt, &destScreenRect[i]))
        {
            // Calculate distance from mouse to tile center
            int centerX = destScreenRect[i].left + 
                         ((destScreenRect[i].right - destScreenRect[i].left) / 2);
            int centerY = destScreenRect[i].top + 
                         ((destScreenRect[i].bottom - destScreenRect[i].top) / 2);
            
            int distX = abs(centerX - mousePt.h);
            int distY = abs(centerY - mousePt.v);
            int distance = distX + distY;  // Manhattan distance
            
            if (distance < minDistance)
            {
                minDistance = distance;
                closestTile = i;
            }
        }
    }
    
    return closestTile;
}

//=============================================================================
// Get highlight color based on tile properties
//=============================================================================

static void GetHighlightColor(UInt16 tileID, UInt16* r, UInt16* g, UInt16* b)
{
    // Walkable terrain (green)
    if (canWalkOn[tileID])
    {
        *r = 0;
        *g = 65535;
        *b = 0;
        return;
    }
    
    // Water (blue)
    if (canSwimIn[tileID])
    {
        *r = 25600;
        *g = 38400;
        *b = 65535;
        return;
    }
    
    // Door (yellow)
    if (doorway[tileID])
    {
        *r = 65535;
        *g = 65535;
        *b = 0;
        return;
    }
    
    // Sign (orange)
    if (sign[tileID])
    {
        *r = 65535;
        *g = 42240;
        *b = 0;
        return;
    }
    
    // Blocked (red)
    *r = 65535;
    *g = 25600;
    *b = 25600;
}

//=============================================================================
// Draw diamond border around tile (called during tile rendering in gr_RenderPlayArea)
//=============================================================================

void DrawTileBorder(int tileIndex, TBitmap targetBitmap, TRect tileRect)
{
    if (!g_borderEnabled || g_currentTileIndex != tileIndex)
    {
        return;
    }
    
    // Get highlight color based on cached tile type
    UInt16 r, g, b;
    GetHighlightColor(g_currentTileID, &r, &g, &b);
    
    // Draw diamond border (3 pixels thick) to match isometric tiles
    int borderWidth = 3;
    
    tb_SetForeColor(targetBitmap, r, g, b);
    
    // Calculate diamond points from tile bounding rectangle
    int centerX = (tileRect.left + tileRect.right) / 2;
    int centerY = (tileRect.top + tileRect.bottom) / 2;
    int topX = centerX;
    int topY = tileRect.top;
    int rightX = tileRect.right;
    int rightY = centerY;
    int bottomX = centerX;
    int bottomY = tileRect.bottom;
    int leftX = tileRect.left;
    int leftY = centerY;
    
    // Draw diamond outline with multiple lines for thickness
    for (int i = 0; i < borderWidth; i++)
    {
        // Top-left edge
        tb_Line(targetBitmap, topX - i, topY + i, leftX + i, leftY - i, 1);
        tb_Line(targetBitmap, topX + i, topY + i, leftX + i, leftY + i, 1);
        
        // Top-right edge
        tb_Line(targetBitmap, topX - i, topY + i, rightX - i, rightY - i, 1);
        tb_Line(targetBitmap, topX + i, topY + i, rightX - i, rightY + i, 1);
        
        // Bottom-left edge
        tb_Line(targetBitmap, leftX + i, leftY - i, bottomX - i, bottomY - i, 1);
        tb_Line(targetBitmap, leftX + i, leftY + i, bottomX + i, bottomY - i, 1);
        
        // Bottom-right edge
        tb_Line(targetBitmap, rightX - i, rightY - i, bottomX - i, bottomY - i, 1);
        tb_Line(targetBitmap, rightX - i, rightY + i, bottomX + i, bottomY - i, 1);
    }
}

//=============================================================================
// Render tile info window
//=============================================================================

void RenderTileInfoWindow(void)
{
    if (!windowVisible[kTileInfoWindow] || g_currentTileIndex == -1)
    {
        return;
    }
    
    // Get highlight color
    UInt16 r, g, b;
    GetHighlightColor(g_currentTileID, &r, &g, &b);
    
    // Clear window
    TRect windowBg;
    tb_SetRect(&windowBg, 0, 0, 420, 200);
    tb_SetForeColor(tbTileInfoWindow, 0, 0, 0);
    tb_PaintRect(tbTileInfoWindow, &windowBg);
    
    // Draw colored border
    tb_SetForeColor(tbTileInfoWindow, r, g, b);
    TRect borderRect;
    tb_SetRect(&borderRect, 2, 2, 418, 198);
    tb_FrameRect(tbTileInfoWindow, &borderRect);
    
    // Set up text rendering
    tb_SetForeColor(tbTileInfoWindow, 65535, 65535, 65535);
    tb_SetFont(tbTileInfoWindow, kFontIDGeneva);
    tb_SetFontSize(tbTileInfoWindow, 10);
    tb_SetFontStyle(tbTileInfoWindow, tb_Plain);
    
    int textY = 15;
    int lineHeight = 15;
    char text[256];
    
    // World coordinates
    snprintf(text, sizeof(text), "World: (%d, %d)", g_currentWorldRow, g_currentWorldCol);
    tb_DrawString(tbTileInfoWindow, 10, textY, text);
    textY += lineHeight;
    
    // Tile ID and source grid
    snprintf(text, sizeof(text), "Tile ID: %d | Source Grid: %d", g_currentTileID, sourceGrid[g_currentTileID]);
    tb_DrawString(tbTileInfoWindow, 10, textY, text);
    textY += lineHeight;
    
    // Movement properties
    snprintf(text, sizeof(text), "Walkable: %s | Swim: %s | Fly: %s", 
            canWalkOn[g_currentTileID] ? "YES" : "NO",
            canSwimIn[g_currentTileID] ? "YES" : "NO",
            canFlyOver[g_currentTileID] ? "YES" : "NO");
    tb_DrawString(tbTileInfoWindow, 10, textY, text);
    textY += lineHeight;
    
    // Special properties
    snprintf(text, sizeof(text), "Doorway: %s | Sign: %s | Elevated: %s | Base: %d",
            doorway[g_currentTileID] ? "YES" : "NO",
            sign[g_currentTileID] ? "YES" : "NO",
            elevated[g_currentTileID] ? "YES" : "NO",
            base[g_currentTileID]);
    tb_DrawString(tbTileInfoWindow, 10, textY, text);
    textY += lineHeight;
    
    // Tile index
    snprintf(text, sizeof(text), "Tile Index: %d", g_currentTileIndex);
    tb_DrawString(tbTileInfoWindow, 10, textY, text);
    
    // Creature information (read on-demand for real-time accuracy)
    if (state[g_currentTileIndex] != 0)
    {
        UInt16 creatureState = state[g_currentTileIndex];
        
        textY += lineHeight;  // Separator
        
        // Header
        tb_SetForeColor(tbTileInfoWindow, 65535, 65535, 0);  // Yellow
        snprintf(text, sizeof(text), "=== CREATURE ===");
        tb_DrawString(tbTileInfoWindow, 10, textY, text);
        textY += lineHeight;
        
        // Type classification
        tb_SetForeColor(tbTileInfoWindow, 65535, 65535, 65535);  // White
        char creatureName[kStringLength];
        tx_GetCreatureName(creatureState, creatureName);
        
        if (creatureState == kHuman) {
            if (gmChar[g_currentTileIndex])
                snprintf(text, sizeof(text), "Type: Player (GM)");
            else if (questChar[g_currentTileIndex])
                snprintf(text, sizeof(text), "Type: Player (Quest)");
            else
                snprintf(text, sizeof(text), "Type: Player");
        } else if (questChar[g_currentTileIndex]) {
            snprintf(text, sizeof(text), "Type: NPC - %s", creatureName);
        } else {
            snprintf(text, sizeof(text), "Type: %s", creatureName);
        }
        tb_DrawString(tbTileInfoWindow, 10, textY, text);
        textY += lineHeight;
        
        // ID, Health, Direction
        snprintf(text, sizeof(text), "ID: %d | Health: %d | Dir: %d", 
                 creatureID[g_currentTileIndex], 
                 creatureHealth[g_currentTileIndex],
                 creatureDirection[g_currentTileIndex]);
        tb_DrawString(tbTileInfoWindow, 10, textY, text);
        textY += lineHeight;
        
        // Status flags line 1
        snprintf(text, sizeof(text), "Poisoned: %s | Cursed: %s | Regen: %s",
                 poisoned[g_currentTileIndex] ? "YES" : "NO",
                 cursed[g_currentTileIndex] ? "YES" : "NO",
                 regenerating[g_currentTileIndex] ? "YES" : "NO");
        tb_DrawString(tbTileInfoWindow, 10, textY, text);
        textY += lineHeight;
        
        // Status flags line 2
        snprintf(text, sizeof(text), "Pet: %s | AFK: %s | Stealth: %s | Morphed: %s",
                 isPet[g_currentTileIndex] ? "YES" : "NO",
                 afk[g_currentTileIndex] ? "YES" : "NO",
                 stealthChar[g_currentTileIndex] ? "YES" : "NO",
                 morphed[g_currentTileIndex] ? "YES" : "NO");
        tb_DrawString(tbTileInfoWindow, 10, textY, text);
        textY += lineHeight;
        
        // Clickable detection (pixel-perfect)
        TPoint mousePt;
        tb_GetMousePosition(&mousePt);
        TBoolean clickable = gr_ClickedOnCreatureRegion(mousePt, g_currentTileIndex);
        snprintf(text, sizeof(text), "Mouse Clickable: %s", clickable ? "YES" : "NO");
        tb_SetForeColor(tbTileInfoWindow, clickable ? 0 : 65535, clickable ? 65535 : 0, 0);
        tb_DrawString(tbTileInfoWindow, 10, textY, text);
    }
}

#endif // DEBUG

#ifdef __cplusplus
}
#endif
