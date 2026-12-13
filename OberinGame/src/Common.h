#ifndef _COMMON
#define _COMMON

#include "Pomme.h"
#include "PommeTypes.h"
#include "PommeEnums.h"

//********************************************************************************/
//* INCLUDES
//********************************************************************************/
#include "Keys.h"
#include "Remap.h"
#include "Inventory.h"

//********************************************************************************/
//* DISPLAY DEFINES
//********************************************************************************/
#define kCharacterDisplay 1
#define kInventoryDisplay 2
#define kSpellsDisplay 3
#define kSkillsDisplay 4
#define kPackContentsDisplay 5
#define kShopContentsDisplay 6
#define kSellListDisplay 7
#define kBankContentsDisplay 8
#define kMakeDisplay 9
#define kMakeCategoryDisplay 10
#define kIDDisplay 11
#define kActionDisplay 12
#define kChatDisplay 13

//********************************************************************************/
//* MISC DEFINES
//********************************************************************************/
#define kCommandStringMaxLength 80 // 64

//********************************************************************************/
//* POINTER DEFINES
//********************************************************************************/
// Default system arrow used for neutral UI states (menus, dialogs, splash, etc.).
#define kPointerCursor 0
// Legacy watch cursor resource kept for compatibility; active gameplay pathfinding
// uses cursor ID 140 in CheckKeys().
#define kWatchCursor 128

// Eight-direction movement/facing cursor resources around the player.
#define kCursorNorth 130
#define kCursorSouth 131
#define kCursorWest 132
#define kCursorEast 133
#define kCursorSouthWest 134
#define kCursorSouthEast 135
#define kCursorNorthWest 136
#define kCursorNorthEast 137

// Target-selection cursor shown while targetMode is active.
#define kCursorTargetSelect 138
// Legacy Option override cursor (sword/attack indicator) shown in play area while alive.
#define kCursorForcedMove 139
// Pathfinding cursor shown while click-to-path mode is enabled.
#define kCursorPathfind 140
// Progress cursor shown while asynchronous join/connect is in flight.
#define kCursorJoinProgress 228

//********************************************************************************/
//* SCREEN DEFINES
//********************************************************************************/
#define kNull -1
#define kOffScreen 0
#define kOnScreen 1
#define kOnAndOffScreen 2
#define kDontDraw 3

#ifdef __cplusplus
extern "C" {
#endif

//********************************************************************************/
//* PROPERTY DEFINITIONS
//********************************************************************************/
extern TWindow tbWindow; // main window
extern TBitmap osBMP;    // offscreen bitmap
extern TBoolean onLine;
extern int currentInfoDisplay;
extern TBoolean makeCategory[kMaxInventorySize];
extern UInt16 playerRow;
extern UInt16 playerCol;

//********************************************************************************/
//* FUNCTION DEFINITIONS
//********************************************************************************/
void cm_MakeRect(TRect *r, int left, int top, int width, int height);
void CreateBitmaps(void);
void InitializeRectangles(void);
void RenderPlayArea(int xOff, int yOff);

void GameMenuSelection(short menuItem);
void BeginEvent(void);
void EndEvent(void);
void MouseDownEvent(int theWindow, TPoint pt);
void UpdateEvent(int theWindow);
void MyMenuEvent(int theMenu, int theMenuItem);
void NullEvent(void);
void cm_UpdatePointerInteractions(void);
TBoolean cm_HasActivePointerInteraction(void);
TBoolean isGrass(int row, int col);
void KeyDownEvent(char key, TBoolean repeatKey, UInt16 keyCode);
void checkHitCreature(TPoint pt, int theSkill, char failMessage[kStringLength]);
void CheckKeys(TBoolean mouseEvent, int keyCode);
void ParseInputString(void);
void CheckMacro(void);
void ClearPlayerAction(void);
void cm_PasteText(const char *text);
TBoolean DoButton(TPoint pt, TRect r, int active, int pressed, TBoolean reversed, TBoolean sticky, int theButton);
TBoolean PointerOverTarget(TPoint pt);
void chooseMakeCategory(int category);
void cm_ClearPrefs(void);
void cm_ReadPrefs(void);
void cm_WritePrefs(void);
TBoolean cm_HasPendingDefaultWindowLayout(void);
void cm_FinishDefaultWindowLayout(void);
void cm_ClearParty(void);
void cm_ReadParty(void);
void cm_WriteParty(void);
void cm_HouseKeeping(void);
void cm_MoveInsertionPoint(int x);
void cm_ReloadSettings(void);

void MouseDownEventInventoryWindow(TPoint pt);
void MouseDownEventPackContentsWindow(TPoint pt);
void MouseDownEventShopContentsWindow(TPoint pt);
void MouseDownEventTradeWindow(TPoint pt);
void MouseDownEventCustomTradeForeteller(TPoint pt);
void MouseDownEventCustomTradeExchangeOldRings(TPoint pt);
void MouseDownEventSellListWindow(TPoint pt);
void MouseDownEventMakeWindow(TPoint pt);
void MouseDownEventSkillsWindow(TPoint pt);
void MouseDownEventChessWindow(TPoint pt);
void MouseDownEventBankWindow(TPoint pt);
void DoStartDrag(TRect rect, TBitmap bmp);
OSErr dragTrackingHandler(DragTrackingMessage message, WindowPtr window, void *userData, DragRef drag);
OSErr dragReceiveHandler(WindowPtr window, void *userData, DragRef drag);

TBoolean DoFloaterButton(TBitmap bmp, TPoint pt, TRect r, int active, int pressed, TBoolean reversed, TBoolean sticky, int theButton, TBoolean use);

#ifdef __cplusplus
}
#endif

#endif
