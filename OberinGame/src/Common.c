/********************************************************************************/
// INCLUDES
/********************************************************************************/
#include "Toolbox.h"
#include "Common.h"
#include "Globals.h"
#include "Graphics.h"
#include "Creatures.h"
#include "Network.h"
#include "Players.h"
#include "PlayerHotkeys.h"
#include "FileIO.h"
#include "Resource.h"
#include "Skills.h"
#include "Items.h"
#include "Npc.h"
#include "CustomTrades.h"
#include "Shops.h"
#include "Splash.h"
#include "SelectedServerState.h"
#include "FX.h"
#include "Action.h"
#include "GameText.h"
#include "GroundEffects.h"
#include "MusicVolume.h"
#include "RuntimePaths.h"
#include "NativeWindowLayout.h"
#include <math.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifdef _SERVER
static TBoolean cm_OpenServerWorldFileForRead(FSSpec* outWorldFSSpec, short* outRefNum)
{
    char resolvedPath[4096];

    if (outWorldFSSpec == NULL || outRefNum == NULL)
    {
        return false;
    }

    if (rp_ResolvePathForOpen("Oberin World", "r", resolvedPath, sizeof(resolvedPath), NULL) == 0)
    {
        return false;
    }

    if (FSMakeFSSpec(0, 0, resolvedPath, outWorldFSSpec) != noErr)
    {
        return false;
    }

    return FSpOpenDF(outWorldFSSpec, fsRdPerm, outRefNum) == noErr;
}
#endif

//********************************************************************************/
//* PROPERTIES
//********************************************************************************/
TWindow tbWindow; // main window
TBoolean onLine;

#ifdef _SERVER
UInt16 map[kMapWidth][kMapHeight];
#endif

// UInt16   map2[kMapWidth][kMapHeight];
UInt16 mapToScreenRow[kMaxScreenElements];
UInt16 mapToScreenCol[kMaxScreenElements];

TRect clickBaseRect[kMaxScreenElements];
TRect clickObjectRect[kMaxScreenElements];
TRect clickCreatureRect[kMaxScreenElements];
// RgnHandle    clickCreatureRgn[kMaxScreenElements];
TRect clickTerrainRect[kMaxScreenElements];
int clickTerrainID[kMaxScreenElements];

TBoolean makeCategory[kMaxInventorySize];

TRect inventoryDropRect[kMaxInventorySize];
TRect pickUpRect[kMaxInventorySize];
TRect inventoryGiveRect[kMaxInventorySize];
TRect inventoryUseRect[kMaxInventorySize];
TRect skillDirectionRect[kMaxSkills];
TRect skillRect[kMaxSkills];

TRect characterTabRect;
TRect inventoryTabRect;
TRect skillsTabRect;

TRect displayAreaButton[11];
int displayAreaButtonState[11];
int displayAreaButtonCurrent[11];

int currentInfoDisplay;

UInt16 playerRow;
UInt16 playerCol;

UInt16 previousPlayerRow;
UInt16 previousPlayerCol;

UInt16 playerID;

UInt16 state[kMaxScreenElements];
TBoolean poisoned[kMaxScreenElements];
TBoolean festering[kMaxScreenElements];
TBoolean cursed[kMaxScreenElements];
TBoolean isPet[kMaxScreenElements];
TBoolean regenerating[kMaxScreenElements];
TBoolean afk[kMaxScreenElements];
TBoolean gmChar[kMaxScreenElements];
TBoolean questChar[kMaxScreenElements];
TBoolean stealthChar[kMaxScreenElements];
TBoolean playerOnline[kMaxScreenElements];
TBoolean morphed[kMaxScreenElements];

int frame;


char playerText[kStringLength]; //[kCommandStringMaxLength];

TRect chatUpRect;
TRect chatDownRect;
TRect chatThumbRect;
int startChatLine;
TRect chatPageUpRect;
TRect chatPageDownRect;

TBoolean chimeOn;
int targetMode;
TBoolean warOn = false;
int monsterTime;    // beta
int refreshTime;    // beta
int decayTime;      // beta
int resourceTime;   // beta
int rotateShopTime; // beta
int serverFXTime;   // beta

int moveCount = 0; // beta

char message[kStringLength];  //[128];
char itemName[kStringLength]; //[48];

int playerAction = 0; // used for dropping multiple items
int targetSlot;       // used for dropping/giving multiple items
int targetCount;      // used for dropping/giving multiple items
int insertionPoint;

int previousTile = 256;
TBoolean hudOn;
TBoolean namesOn;
TBoolean musicOn;
TBoolean pathFind;
unsigned long nextPathTime;
unsigned long nextHouseKeeping;
int useSlot;
TBoolean keyPadControl;
TBoolean backgroundnotification;
TBoolean colorOwnName;
TBoolean useHotkeys;
TBoolean skipStartupPresentation;
TBoolean enteringText;
static TBoolean gPrefsInitialized = false;
static TBoolean gPendingDefaultWindowLayout = false;
static void cm_EnsureSelectedServerPersistenceCallbackInstalled(void);
static void cm_PersistSelectedServerState(const SelectedServerState *state);

int currentDragLine;
int currentDragDest;
int currentDragDestGapLine;
int currentDragSourceSlot;
int currentDragSourceRank;
WindowRef dragInitWindow;

char f1Str[kStringLength];  //[kCommandStringMaxLength];
char f2Str[kStringLength];  //[kCommandStringMaxLength];
char f3Str[kStringLength];  //[kCommandStringMaxLength];
char f4Str[kStringLength];  //[kCommandStringMaxLength];
char f5Str[kStringLength];  //[kCommandStringMaxLength];
char f6Str[kStringLength];  //[kCommandStringMaxLength];
char f7Str[kStringLength];  //[kCommandStringMaxLength];
char f8Str[kStringLength];  //[kCommandStringMaxLength];
char f9Str[kStringLength];  //[kCommandStringMaxLength];
char f10Str[kStringLength]; //[kCommandStringMaxLength];
char f11Str[kStringLength]; //[kCommandStringMaxLength];
char f12Str[kStringLength]; //[kCommandStringMaxLength];
char f13Str[kStringLength]; //[kCommandStringMaxLength];
char f14Str[kStringLength]; //[kCommandStringMaxLength];
char f15Str[kStringLength]; //[kCommandStringMaxLength];

#ifdef _SERVER
#ifndef _SERVERONLY
int clearMap = 0;
#endif
#endif

#ifndef _SERVERONLY
char localMacros[kMaxMacros][2][kStringLength];
#endif

extern unsigned long nextStep;
extern unsigned long nextRender;
extern Boolean gHost;
extern UInt32 lastRefreshTick;


extern EventRecord *gMouseDownRef;
extern DragTrackingHandlerUPP gDragTrackingHandlerUPP;
extern DragReceiveHandlerUPP gDragReceiveHandlerUPP;
extern PicHandle PHandle;

extern TBoolean logText;
extern TBoolean skipOldMessages;
extern TBoolean displayFeedback;

extern int gSoundVolume;
extern int gMusicVolume;

extern int horizontalOffset;
extern int verticalOffset;
extern TRect playScreenRect;
extern TRect playOSScreenRect;
extern TRect playRect;
extern int currentDialog;
extern TRect currentDialogButton1;
extern TRect currentDialogButton2;
extern TBoolean darkTextBacks;
extern TBitmap textLineBMP;
extern TRect textLineScreenRect;

extern int xOffset;
extern int yOffset;
extern playerLocalSkillsType localSkills[kMaxSkills];
extern itemType itemList[kMaxItems];
extern int flip; // beta
extern TBoolean canStep;
extern TBoolean applicationSuspended;
extern FSSpec AppFSSpec;
extern TRect chessScreenRect[96];
extern int chessSelectedPiece;
extern int actionValue;
extern TBoolean canSwimIn[kMaxIcons]; // specifies whether object is water
extern int magicLoreTarget;
// extern Movie theMusic;
extern TBoolean gotFirstRefresh;
extern char localContainerName[kStringLength]; //[15];
extern void startMusic(void);
extern inventoryType localSortedInventory[kMaxInventorySize];
extern int localInventoryLookup[kMaxInventorySize];
extern TRect currentMapWindowsRect;
extern TRect inventoryWindowRect;
extern TRect bankWindowRect;
extern int gxoffset;
extern int gyoffset;

extern int tbMapWindow;
extern int tbInventoryWindow;
extern int tbPackContentsWindow;
extern int tbShopContentsWindow;
extern int tbSellListWindow;
extern int tbIDWindow;
extern int tbMakeWindow;
extern int tbSkillsWindow;
extern int tbStatsWindow;
extern int tbChatWindow;
extern int tbCharacterWindow;
extern int tbChessWindow;
extern int tbLogOnWindow;
extern int tbBankWindow;
extern int tbPartyWindow;
extern int tbQuestWindow;
extern int tbPetsWindow;
extern int tbAboutWindow;
extern int tbCalendarWindow;
extern int tbTradeWindow;
#if defined(DEBUG) && !defined(_SERVER)
extern int tbTileInfoWindow;
extern int GetTileUnderMouse(void);
extern void gr_RenderTileInfoWindow(void);
#endif

extern UInt32 cursorBlinkTime;
extern TBoolean drawHealthBars;


//********************************************************************************/
//* DIRECTIONAL MOVEMENT HELPERS
//********************************************************************************/

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// Get player screen center for angle-based directional movement
// Both pt from tb_GetLocalMousePosition and playScreenRect are in local window coordinates
static void GetPlayerScreenCenter(int* outX, int* outY)
{
    extern TRect playScreenRect;
    *outX = playScreenRect.left + ((playScreenRect.right - playScreenRect.left) / 2);
    *outY = playScreenRect.top + ((playScreenRect.bottom - playScreenRect.top) / 2);
}

// Calculate direction (1-8 keypad) from click point relative to center
#define DIR_DEAD_ZONE 10

static int GetDirectionFromPoint(TPoint pt, int centerX, int centerY)
{
    int dx = pt.h - centerX;
    int dy = pt.v - centerY;
    
    // Dead zone near center (no movement if click too close)
    if (abs(dx) < DIR_DEAD_ZONE && abs(dy) < DIR_DEAD_ZONE)
        return 0;
    
    // Calculate angle in radians (negate dy because screen Y increases downward)
    float angle = atan2f((float)(-dy), (float)dx);
    if (angle < 0.0f)
        angle += 2.0f * (float)M_PI;
    
    // Map to octant (0-7)
    int octant = (int)((angle + (float)M_PI/8.0f) / ((float)M_PI/4.0f)) % 8;
    
    // Map octant to keypad direction (1-8)
    // Octant 0=E, 1=NE, 2=N, 3=NW, 4=W, 5=SW, 6=S, 7=SE
    // Keypad: 1=N, 2=NE, 3=E, 4=SE, 5=S, 6=SW, 7=W, 8=NW
    static const int octantToDir[8] = {
        3,  // 0: East  → direction 3
        2,  // 1: NE    → direction 2
        1,  // 2: North → direction 1
        8,  // 3: NW    → direction 8
        7,  // 4: West  → direction 7
        6,  // 5: SW    → direction 6
        5,  // 6: South → direction 5
        4   // 7: SE    → direction 4
    };
    
    return octantToDir[octant];
}

// Map direction to kFace command (Control+click)
static int GetFaceCommandForDirection(int dir)
{
    switch (dir) {
        case 1: return kFace5;  // N
        case 2: return kFace4;  // NE
        case 3: return kFace7;  // E
        case 4: return kFace2;  // SE
        case 5: return kFace8;  // S
        case 6: return kFace3;  // SW
        case 7: return kFace6;  // W
        case 8: return kFace1;  // NW
        default: return 0;
    }
}

// Map direction to move action (Shift+click - different from kFace!)
static int GetMoveActionForDirection(int dir)
{
    switch (dir) {
        case 1: return 5;  // N
        case 2: return 4;  // NE
        case 3: return 6;  // E
        case 4: return 2;  // SE
        case 5: return 8;  // S
        case 6: return 3;  // SW
        case 7: return 7;  // W
        case 8: return 1;  // NW
        default: return 0;
    }
}

// Map direction to cursor ID
static int GetCursorForDirection(int dir)
{
    switch (dir) {
        case 1: return kCursorNorth;      // N
        case 2: return kCursorNorthEast;  // NE
        case 3: return kCursorEast;       // E
        case 4: return kCursorSouthEast;  // SE
        case 5: return kCursorSouth;      // S
        case 6: return kCursorSouthWest;  // SW
        case 7: return kCursorWest;       // W
        case 8: return kCursorNorthWest;  // NW
        default: return kPointerCursor;
    }
}

extern WindowPtr makeWindow;
extern WindowPtr inventoryWindow;
extern WindowPtr bankWindow;
extern WindowPtr packContentsWindow;
extern TPoint mainWindowPosition;
extern TPoint serverMainWindowPosition;
extern TPoint windowPosition[kMaxWindows];
extern TBoolean windowVisible[kMaxWindows];
extern TBoolean windowActive[kMaxWindows];
extern inventoryType bankInventory[kMaxInventorySize];
extern char localParty[16][kStringLength]; //[15];
extern TBoolean standingOnContainer;

extern int localPetStatus[kMaxPets];
extern int localPetType[kMaxPets];
extern char localPetName[kMaxPets][kStringLength];
extern int localPetLoyalty[kMaxPets];
extern char partyFilename[kStringLength];
extern int creatureID[kMaxScreenElements];

extern WindowPtr mapWindow;
extern void GetKeyEvents(void);

extern UInt16 localRightFinger;
extern UInt16 localLeftFinger;
extern UInt8 localClass;
extern UInt8 localSpeed;

extern int maxSkillLevel[7][kMaxSkills];

typedef enum cmPointerDispatchPhase
{
    kCmPointerDispatchNormal = 0,
    kCmPointerDispatchReplayRelease = 1
} cmPointerDispatchPhase;

typedef struct cmFloaterPressState
{
    TBoolean active;
    TBoolean releasePending;
    TBoolean drawTick;
    TBoolean shiftHeldAtPress;
    TBoolean reversed;
    TBoolean sticky;
    TBoolean use;
    TBoolean hoverInside;
    TBitmap bmp;
    TRect rect;
    int activePic;
    int pressedPic;
    int theButton;
    int dragLine;
    TPoint startPt;
    TPoint releasePt;
    unsigned long minReleaseTick;
} cmFloaterPressState;

typedef struct cmSkillPressState
{
    TBoolean active;
    TBoolean hoverInside;
    TBoolean releasePending;
    TBoolean releaseInside;
    int skillIndex;
    int compactIndex;
    unsigned long minReleaseTick;
} cmSkillPressState;

static cmPointerDispatchPhase gCmPointerDispatchPhase = kCmPointerDispatchNormal;
static cmFloaterPressState gCmFloaterPressState = { false, false, false, false, false, false, false, false, 0, {0, 0, 0, 0}, 0, 0, -1, 0, {0, 0}, {0, 0}, 0 };
static cmSkillPressState gCmSkillPressState = { false, false, false, false, -1, 0, 0 };
static TBoolean gCmDispatchingDeferredFloaterRelease = false;
static const unsigned long kCmMinPressedVisualTicks = 2;

static TBoolean cm_FloaterSupportsShiftDrag(TBitmap bmp);
static TBoolean cm_PointMoved(TPoint a, TPoint b);
static TBoolean cm_FloaterStateMatches(const cmFloaterPressState *state, TBitmap bmp, TRect r, int active, int pressed, TBoolean reversed, TBoolean sticky, int theButton, TBoolean use);
static void cm_DrawFloaterVisual(const cmFloaterPressState *state, TBoolean inside, TRect *dirtyRect);
static void cm_ClearFloaterPressState(void);
static void cm_UpdateFloaterPressState(void);
static void cm_DispatchDeferredFloaterRelease(void);
static void cm_UpdateSkillPressState(void);

static TBoolean cm_FloaterSupportsShiftDrag(TBitmap bmp)
{
    return (bmp == tbInventoryWindow || bmp == tbBankWindow || bmp == tbPackContentsWindow);
}

static TBoolean cm_PointMoved(TPoint a, TPoint b)
{
    return (a.h != b.h || a.v != b.v);
}

static TBoolean cm_FloaterStateMatches(const cmFloaterPressState *state, TBitmap bmp, TRect r, int active, int pressed, TBoolean reversed, TBoolean sticky, int theButton, TBoolean use)
{
    (void)active;
    (void)pressed;
    (void)reversed;
    (void)sticky;
    (void)theButton;
    (void)use;

    if (!state->active || !state->releasePending)
        return false;

    if (state->bmp != bmp)
        return false;

    return (state->rect.left == r.left &&
            state->rect.top == r.top &&
            state->rect.right == r.right &&
            state->rect.bottom == r.bottom);
}

static void cm_DrawFloaterVisual(const cmFloaterPressState *state, TBoolean inside, TRect *dirtyRect)
{
    int pictureID;

    if (!state->drawTick)
        return;

    pictureID = inside ? (state->reversed ? state->activePic : state->pressedPic)
                       : (state->reversed ? state->pressedPic : state->activePic);
    tb_DrawPictureToBitmap(state->bmp, pictureID, state->rect.left, state->rect.top, dirtyRect);
}

static void cm_ClearFloaterPressState(void)
{
    gCmFloaterPressState.active = false;
    gCmFloaterPressState.releasePending = false;
    gCmFloaterPressState.drawTick = false;
    gCmFloaterPressState.shiftHeldAtPress = false;
    gCmFloaterPressState.reversed = false;
    gCmFloaterPressState.sticky = false;
    gCmFloaterPressState.use = false;
    gCmFloaterPressState.hoverInside = false;
    gCmFloaterPressState.bmp = 0;
    gCmFloaterPressState.rect.left = 0;
    gCmFloaterPressState.rect.top = 0;
    gCmFloaterPressState.rect.right = 0;
    gCmFloaterPressState.rect.bottom = 0;
    gCmFloaterPressState.activePic = 0;
    gCmFloaterPressState.pressedPic = 0;
    gCmFloaterPressState.theButton = -1;
    gCmFloaterPressState.dragLine = 0;
    gCmFloaterPressState.startPt.h = 0;
    gCmFloaterPressState.startPt.v = 0;
    gCmFloaterPressState.releasePt.h = 0;
    gCmFloaterPressState.releasePt.v = 0;
    gCmFloaterPressState.minReleaseTick = 0;
}

static void cm_UpdateFloaterPressState(void)
{
    TPoint mpt;
    TBoolean inside;
    TBoolean shiftDragHeld;
    TRect dirtyRect;
    int savedDragLine;

    if (!gCmFloaterPressState.active || gCmFloaterPressState.releasePending)
        return;

    tb_SetPort(gCmFloaterPressState.bmp);
    tb_GetMousePosition(&mpt);
    inside = tb_PointInRect(mpt, &gCmFloaterPressState.rect);

    if (gCmFloaterPressState.drawTick && inside != gCmFloaterPressState.hoverInside)
    {
        cm_DrawFloaterVisual(&gCmFloaterPressState, inside, &dirtyRect);
        gCmFloaterPressState.hoverInside = inside;
    }

    shiftDragHeld = gCmFloaterPressState.shiftHeldAtPress || tb_IsKeyDown(ShiftKey);

    if (cm_FloaterSupportsShiftDrag(gCmFloaterPressState.bmp) &&
        gCmFloaterPressState.dragLine > 0 &&
        shiftDragHeld &&
        cm_PointMoved(mpt, gCmFloaterPressState.startPt))
    {
        savedDragLine = currentDragLine;
        currentDragLine = gCmFloaterPressState.dragLine;
        cm_DrawFloaterVisual(&gCmFloaterPressState, false, &dirtyRect);
        DoStartDrag(gCmFloaterPressState.rect, gCmFloaterPressState.bmp);
        currentDragLine = savedDragLine;
        cm_ClearFloaterPressState();
        return;
    }

    if (!tb_IsButtonDown())
    {
        gCmFloaterPressState.releasePending = true;
        gCmFloaterPressState.releasePt = mpt;
    }
}

static void cm_DispatchDeferredFloaterRelease(void)
{
    unsigned long now;

    if (!gCmFloaterPressState.active || !gCmFloaterPressState.releasePending || gCmDispatchingDeferredFloaterRelease)
        return;

    now = TickCount();
    if (now < gCmFloaterPressState.minReleaseTick)
        return;

    gCmDispatchingDeferredFloaterRelease = true;
    gCmPointerDispatchPhase = kCmPointerDispatchReplayRelease;

    switch (gCmFloaterPressState.bmp)
    {
    case 0:
        break;
    default:
        if (gCmFloaterPressState.bmp == tbWindow)
            MouseDownEvent(tbWindow, gCmFloaterPressState.releasePt);
        else if (gCmFloaterPressState.bmp == tbPackContentsWindow)
            MouseDownEventPackContentsWindow(gCmFloaterPressState.releasePt);
        else if (gCmFloaterPressState.bmp == tbShopContentsWindow)
            MouseDownEventShopContentsWindow(gCmFloaterPressState.releasePt);
        else if (gCmFloaterPressState.bmp == tbTradeWindow)
            MouseDownEventTradeWindow(gCmFloaterPressState.releasePt);
        else if (gCmFloaterPressState.bmp == tbSellListWindow)
            MouseDownEventSellListWindow(gCmFloaterPressState.releasePt);
        else if (gCmFloaterPressState.bmp == tbInventoryWindow)
            MouseDownEventInventoryWindow(gCmFloaterPressState.releasePt);
        else if (gCmFloaterPressState.bmp == tbMakeWindow)
            MouseDownEventMakeWindow(gCmFloaterPressState.releasePt);
        else if (gCmFloaterPressState.bmp == tbBankWindow)
            MouseDownEventBankWindow(gCmFloaterPressState.releasePt);
        else
            cm_ClearFloaterPressState();
        break;
    }

    gCmPointerDispatchPhase = kCmPointerDispatchNormal;
    gCmDispatchingDeferredFloaterRelease = false;

    // Defensive fallback: if nothing consumed the deferred release, clear it.
    if (gCmFloaterPressState.active && gCmFloaterPressState.releasePending)
        cm_ClearFloaterPressState();
}

static void cm_UpdateSkillPressState(void)
{
    TPoint mpt;
    TBoolean inside;
    TRect dirtyRect;

    if (!gCmSkillPressState.active)
        return;

    tb_SetPort(tbSkillsWindow);
    tb_GetMousePosition(&mpt);
    inside = tb_PointInRect(mpt, &skillRect[gCmSkillPressState.skillIndex]);

    if (!gCmSkillPressState.releasePending && inside != gCmSkillPressState.hoverInside)
    {
        tb_DrawPictureToBitmap(tbSkillsWindow,
                               inside ? 141 : 140,
                               553 - 547,
                               70 + (gCmSkillPressState.compactIndex * 13) - 10 - 18,
                               &dirtyRect);
        gCmSkillPressState.hoverInside = inside;
    }

    if (!gCmSkillPressState.releasePending && !tb_IsButtonDown())
    {
        gCmSkillPressState.releasePending = true;
        gCmSkillPressState.releaseInside = inside;

        if (!inside)
        {
            tb_DrawPictureToBitmap(tbSkillsWindow,
                                   140,
                                   553 - 547,
                                   70 + (gCmSkillPressState.compactIndex * 13) - 10 - 18,
                                   &dirtyRect);
            gCmSkillPressState.hoverInside = false;
        }
    }

    if (gCmSkillPressState.releasePending)
    {
        if (TickCount() < gCmSkillPressState.minReleaseTick)
            return;

        tb_DrawPictureToBitmap(tbSkillsWindow,
                               140,
                               553 - 547,
                               70 + (gCmSkillPressState.compactIndex * 13) - 10 - 18,
                               &dirtyRect);

        if (gCmSkillPressState.releaseInside)
            sk_UseSkill(gCmSkillPressState.skillIndex);

        gCmSkillPressState.active = false;
        gCmSkillPressState.hoverInside = false;
        gCmSkillPressState.releasePending = false;
        gCmSkillPressState.releaseInside = false;
        gCmSkillPressState.skillIndex = -1;
        gCmSkillPressState.compactIndex = 0;
        gCmSkillPressState.minReleaseTick = 0;
    }
}

void cm_UpdatePointerInteractions(void)
{
    cm_UpdateFloaterPressState();
    cm_DispatchDeferredFloaterRelease();
    cm_UpdateSkillPressState();
}

TBoolean cm_HasActivePointerInteraction(void)
{
    if (gCmFloaterPressState.active)
        return true;

    if (gCmSkillPressState.active)
        return true;

    return false;
}

//********************************************************************************/
//* CLEAR PARTY
//********************************************************************************/
void cm_ClearParty(void)
{
    int i;

    for (i = 0; i < 16; i++)
        strcpy(localParty[i], "");
}

//********************************************************************************/
//* READ PARTY
//********************************************************************************/
void cm_ReadParty(void)
{
    int i;

    if (strcmp(partyFilename, "") == 0)
        return;

    if (tb_OpenPartyFileForInput(partyFilename) == 0)
    {

        for (i = 0; i < 16; i++)
            if (tb_ReadFromFile(&localParty[i][0], sizeof(localParty[i])) != 0)
                goto fileError;

        tb_CloseFile();

        return;
    }

fileError:

    tb_CloseFile();
    cm_ClearParty();
    // cm_WriteParty();
}

//********************************************************************************/
//* WRITE PARTY
//********************************************************************************/
void cm_WriteParty(void)
{
    int i;

    if (strcmp(partyFilename, "") == 0)
        return;

    if (tb_OpenPartyFileForOutput(partyFilename) == 0)
    {
        for (i = 0; i < 16; i++)
            tb_WriteToFile(&localParty[i][0], sizeof(localParty[i]));

        tb_CloseFile();
    }
}

//********************************************************************************/
//* Clear Preferences
//********************************************************************************/
void cm_ClearPrefs(void)
{
    int i;

    cm_EnsureSelectedServerPersistenceCallbackInstalled();
    fi_WriteToErrorLog((char *)"Clearing Prefs");
    gPrefsInitialized = true;
#if !defined(_SERVERONLY)
    gPendingDefaultWindowLayout = true;
#endif

    // Set preferences to their default status
    tb_SoundOn = true;
    musicOn = true;
    hudOn = false;
    pathFind = false; // Dave 11-23-2012 true
    namesOn = true;
    drawHealthBars = true;
    currentSkillDisplay = 0;
    currentCategory = 0;
    chimeOn = true;
    logText = false;
    displayFeedback = true;
    keyPadControl = true; // Dave 11-23-2012 false
    backgroundnotification = true;
    colorOwnName = false;
    useHotkeys = false;
    skipStartupPresentation = false;
    enteringText = false;
    darkTextBacks = false;
    gr_SetSpeechFontPreference(kGrSpeechFontClassicScript);
    gr_SetSpeechFontWeightPreference(kGrSpeechFontWeightNormal);
    gr_SetSpeechFontSizePreference(kGrSpeechFontSizeNormal);
    gSoundVolume = kAudioVolumeLevelDefault;
    gMusicVolume = kAudioVolumeLevelDefault;
    skipOldMessages = true;
    tb_PlaySound(9999);

    // Clear text
    strcpy(f1Str, "");
    strcpy(f2Str, "");
    strcpy(f3Str, "");
    strcpy(f4Str, "");
    strcpy(f5Str, "");
    strcpy(f6Str, "");
    strcpy(f7Str, "");
    strcpy(f8Str, "");
    strcpy(f9Str, "");
    strcpy(f10Str, "");
    strcpy(f11Str, "");
    strcpy(f12Str, "");
    strcpy(f13Str, "");
    strcpy(f14Str, "");
    strcpy(f15Str, "");

    // Clear local party
    for (i = 0; i < 16; i++)
        strcpy(localParty[i], "");

    // Set windows to default values
    for (i = 0; i < kMaxWindows; i++)
    {
        windowPosition[i].h = 532 - 6;
        windowPosition[i].v = 38 - 22 + 6;
        windowVisible[i] = false;
        windowActive[i] = false;
    }

    // Set main window default values
    mainWindowPosition.h = 8 - 6;
    mainWindowPosition.v = 44 - 22;

    // Keep the server window on its own persisted track so client launches do
    // not overwrite the server's preferred location.
    serverMainWindowPosition.h = 7 - 6;
    serverMainWindowPosition.v = 47 - 22;

    // Set status window default values
    windowPosition[kStatsWindow].h = 532 - 6;
    windowPosition[kStatsWindow].v = 38 - 22 + 6;
    windowVisible[kStatsWindow] = true;
    windowActive[kStatsWindow] = true;

    // Set character window default values
    windowPosition[kCharacterWindow].h = 532 - 6;
    windowPosition[kCharacterWindow].v = 128 - 22 + 6;
    windowVisible[kCharacterWindow] = true;

    // Set map window default values
    windowPosition[kMapWindow].h = 532 - 6;
    windowPosition[kMapWindow].v = 458 - 22 + 6;
    windowVisible[kMapWindow] = true;

    ss_ApplyPersistedSelectedServerState(false, "", "");

}

//********************************************************************************/
//* Read preferences
//********************************************************************************/
void cm_ReadPrefs(void)
{
    int i;
    char dummy[16][kStringLength]; //[15];
    SInt32 speechFontPreferenceStorage = (SInt32)kGrSpeechFontClassicScript;
    SInt32 speechFontWeightPreferenceStorage = (SInt32)kGrSpeechFontWeightNormal;
    SInt32 speechFontSizePreferenceStorage = (SInt32)kGrSpeechFontSizeNormal;
    TBoolean selectedServerIsCustom = false;
    char selectedServerId[kStringLength];
    char selectedServerCustomConnectionText[kStringLength];

    selectedServerId[0] = '\0';
    selectedServerCustomConnectionText[0] = '\0';
    cm_EnsureSelectedServerPersistenceCallbackInstalled();

    if (tb_OpenPrefsForInput() == 0)
    {
        if (tb_ReadFromFile(&pathFind, sizeof(pathFind)) != 0)
            goto fileError;
        if (tb_ReadFromFile(&currentSkillDisplay, sizeof(currentSkillDisplay)) != 0)
            goto fileError;
        if (tb_ReadFromFile(&currentCategory, sizeof(currentCategory)) != 0)
            goto fileError;
        if (tb_ReadFromFile(&f1Str[0], sizeof(f1Str)) != 0)
            goto fileError;
        if (tb_ReadFromFile(&f2Str[0], sizeof(f1Str)) != 0)
            goto fileError;
        if (tb_ReadFromFile(&f3Str[0], sizeof(f1Str)) != 0)
            goto fileError;
        if (tb_ReadFromFile(&f4Str[0], sizeof(f1Str)) != 0)
            goto fileError;
        if (tb_ReadFromFile(&f5Str[0], sizeof(f1Str)) != 0)
            goto fileError;
        if (tb_ReadFromFile(&f6Str[0], sizeof(f1Str)) != 0)
            goto fileError;
        if (tb_ReadFromFile(&f7Str[0], sizeof(f1Str)) != 0)
            goto fileError;
        if (tb_ReadFromFile(&f8Str[0], sizeof(f1Str)) != 0)
            goto fileError;
        if (tb_ReadFromFile(&f9Str[0], sizeof(f1Str)) != 0)
            goto fileError;
        if (tb_ReadFromFile(&f10Str[0], sizeof(f1Str)) != 0)
            goto fileError;
        if (tb_ReadFromFile(&f11Str[0], sizeof(f1Str)) != 0)
            goto fileError;
        if (tb_ReadFromFile(&f12Str[0], sizeof(f1Str)) != 0)
            goto fileError;
        if (tb_ReadFromFile(&f13Str[0], sizeof(f1Str)) != 0)
            goto fileError;
        if (tb_ReadFromFile(&f14Str[0], sizeof(f1Str)) != 0)
            goto fileError;
        if (tb_ReadFromFile(&f15Str[0], sizeof(f1Str)) != 0)
            goto fileError;
        if (tb_ReadFromFile(&namesOn, sizeof(namesOn)) != 0)
            goto fileError;
        if (tb_ReadFromFile(&drawHealthBars, sizeof(drawHealthBars)) != 0)
            goto fileError;
        if (tb_ReadFromFile(&mainWindowPosition, sizeof(mainWindowPosition)) != 0)
            goto fileError;
        if (tb_ReadFromFile(&chimeOn, sizeof(chimeOn)) != 0)
            goto fileError;

        // Read window positions
        for (i = 0; i < kMaxWindows; i++)
        {
            if (tb_ReadFromFile(&windowPosition[i], sizeof(windowPosition[i])) != 0)
            {
                goto fileError;
            }
        }

        // Read windows visibility
        for (i = 0; i < kMaxWindows; i++)
        {
            if (tb_ReadFromFile(&windowVisible[i], sizeof(windowVisible[i])) != 0)
            {
                goto fileError;
            }
        }

        // Read size
        for (i = 0; i < 16; i++)
        {
            if (tb_ReadFromFile(&dummy[i][0], sizeof(dummy[i])) != 0)
            {
                goto fileError;
            }
        }

        if (tb_ReadFromFile(&logText, sizeof(logText)) != 0)
        {
            logText = true;
        }
        if (tb_ReadFromFile(&keyPadControl, sizeof(keyPadControl)) != 0)
        {
            keyPadControl = false;
        }
        if (tb_ReadFromFile(&darkTextBacks, sizeof(darkTextBacks)) != 0)
        {
            darkTextBacks = true;
        }
        if (tb_ReadFromFile(&gSoundVolume, sizeof(gSoundVolume)) != 0)
        {
            gSoundVolume = kAudioVolumeLevelDefault;
        }
        if (tb_ReadFromFile(&gMusicVolume, sizeof(gMusicVolume)) != 0)
        {
            gMusicVolume = kAudioVolumeLevelDefault;
        }
        if (tb_ReadFromFile(&skipOldMessages, sizeof(skipOldMessages)) != 0)
        {
            skipOldMessages = true;
        }
        if (tb_ReadFromFile(&backgroundnotification, sizeof(backgroundnotification)) != 0)
        {
            backgroundnotification = true;
        }
        if (tb_ReadFromFile(&colorOwnName, sizeof(colorOwnName)) != 0)
        {
            colorOwnName = true;
        }
        if (tb_ReadFromFile(&displayFeedback, sizeof(displayFeedback)) != 0)
        {
            displayFeedback = true;
        }

        if (tb_ReadFromFile(&useHotkeys, sizeof(useHotkeys)) != 0)
        {
            useHotkeys = false;
        }

        if (tb_ReadFromFile(&skipStartupPresentation, sizeof(skipStartupPresentation)) != 0)
        {
            skipStartupPresentation = false;
        }

        if (tb_ReadFromFile(&serverMainWindowPosition, sizeof(serverMainWindowPosition)) != 0)
        {
            // Older prefs files only stored one main-window position. Reuse that
            // value so existing installs keep their prior placement.
            serverMainWindowPosition = mainWindowPosition;
        }

        if (tb_ReadFromFile(&selectedServerIsCustom, sizeof(selectedServerIsCustom)) == 0)
        {
            if (tb_ReadFromFile(&selectedServerId[0], sizeof(selectedServerId)) != 0)
            {
                selectedServerIsCustom = false;
                selectedServerId[0] = '\0';
                selectedServerCustomConnectionText[0] = '\0';
            }
            else if (tb_ReadFromFile(&selectedServerCustomConnectionText[0], sizeof(selectedServerCustomConnectionText)) != 0)
            {
                selectedServerCustomConnectionText[0] = '\0';
            }
        }

        if (tb_ReadFromFile(&speechFontPreferenceStorage, sizeof(speechFontPreferenceStorage)) != 0)
        {
            speechFontPreferenceStorage = (SInt32)kGrSpeechFontClassicScript;
        }

        if (tb_ReadFromFile(&speechFontWeightPreferenceStorage, sizeof(speechFontWeightPreferenceStorage)) != 0)
        {
            speechFontWeightPreferenceStorage = (SInt32)kGrSpeechFontWeightNormal;
        }

        if (tb_ReadFromFile(&speechFontSizePreferenceStorage, sizeof(speechFontSizePreferenceStorage)) != 0)
        {
            speechFontSizePreferenceStorage = (SInt32)kGrSpeechFontSizeNormal;
        }

        // The appended marker is absent in legacy files. Never reinterpret a
        // saved position as a fresh default just because its coordinates match.
        gPendingDefaultWindowLayout = nwl_ReadPendingDefaultLayout(tb_ReadFromFile);
        tb_CloseFile();
        gPrefsInitialized = true;
        gr_SetSpeechFontPreference((GrSpeechFontPreference)speechFontPreferenceStorage);
        gr_SetSpeechFontWeightPreference((GrSpeechFontWeightPreference)speechFontWeightPreferenceStorage);
        gr_SetSpeechFontSizePreference((GrSpeechFontSizePreference)speechFontSizePreferenceStorage);
        ss_ApplyPersistedSelectedServerState(selectedServerIsCustom, selectedServerId, selectedServerCustomConnectionText);


        // Basic windows that aren't open by default
        windowVisible[kChessWindow] = false;
        windowVisible[kShopContentsWindow] = false;
        windowVisible[kSellListWindow] = false;
        windowVisible[kMakeWindow] = false;
        windowVisible[kPackContentsWindow] = false;
        windowVisible[kQuestWindow] = false;
        windowVisible[kIDWindow] = false;
        windowVisible[kBankWindow] = false;
        windowVisible[kAboutWindow] = false;
        windowVisible[kTradeWindow] = false;

        tb_PlaySound(9999);
        return;
    }

fileError:
    tb_CloseFile();
    cm_ClearPrefs();
    cm_WritePrefs();
}

static void cm_EnsureSelectedServerPersistenceCallbackInstalled(void)
{
    ss_SetSelectedServerStateDidChangeCallback(cm_PersistSelectedServerState);
}

static void cm_PersistSelectedServerState(const SelectedServerState *state)
{
    (void)state;
    cm_WritePrefs();
}


TBoolean cm_HasPendingDefaultWindowLayout(void)
{
    return gPendingDefaultWindowLayout;
}

void cm_FinishDefaultWindowLayout(void)
{
    gPendingDefaultWindowLayout = false;
}

//********************************************************************************/
//* Write preferences
//********************************************************************************/
void cm_WritePrefs(void)
{
    int i;
    SInt32 speechFontPreferenceStorage = (SInt32)gr_GetSpeechFontPreference();
    SInt32 speechFontWeightPreferenceStorage = (SInt32)gr_GetSpeechFontWeightPreference();
    SInt32 speechFontSizePreferenceStorage = (SInt32)gr_GetSpeechFontSizePreference();
    TBoolean selectedServerIsCustom = false;
    int32_t selectedServerIsCustomStorage = 0;
    char selectedServerId[kStringLength];
    char selectedServerCustomConnectionText[kStringLength];

    // Native shutdown and refresh paths can attempt to persist preferences
    // before the initial prefs blob has been loaded. Skip those writes so they
    // cannot overwrite a real saved audio/menu state with zero-initialized
    // globals or placeholder defaults.
    if (!gPrefsInitialized)
    {
        return;
    }

    if (tb_OpenPrefsForOutput() == 0)
    {
        ss_CopyPersistedSelectedServerState(&selectedServerIsCustomStorage,
                                            selectedServerId,
                                            sizeof(selectedServerId),
                                            selectedServerCustomConnectionText,
                                            sizeof(selectedServerCustomConnectionText));
        selectedServerIsCustom = selectedServerIsCustomStorage != 0;

        tb_WriteToFile(&pathFind, sizeof(pathFind));
        tb_WriteToFile(&currentSkillDisplay, sizeof(currentSkillDisplay));
        tb_WriteToFile(&currentCategory, sizeof(currentCategory));
        tb_WriteToFile(&f1Str[0], sizeof(f1Str));
        tb_WriteToFile(&f2Str[0], sizeof(f2Str));
        tb_WriteToFile(&f3Str[0], sizeof(f3Str));
        tb_WriteToFile(&f4Str[0], sizeof(f4Str));
        tb_WriteToFile(&f5Str[0], sizeof(f5Str));
        tb_WriteToFile(&f6Str[0], sizeof(f6Str));
        tb_WriteToFile(&f7Str[0], sizeof(f7Str));
        tb_WriteToFile(&f8Str[0], sizeof(f8Str));
        tb_WriteToFile(&f9Str[0], sizeof(f9Str));
        tb_WriteToFile(&f10Str[0], sizeof(f10Str));
        tb_WriteToFile(&f11Str[0], sizeof(f11Str));
        tb_WriteToFile(&f12Str[0], sizeof(f12Str));
        tb_WriteToFile(&f13Str[0], sizeof(f13Str));
        tb_WriteToFile(&f14Str[0], sizeof(f14Str));
        tb_WriteToFile(&f15Str[0], sizeof(f15Str));
        tb_WriteToFile(&namesOn, sizeof(namesOn));
        tb_WriteToFile(&drawHealthBars, sizeof(drawHealthBars));
        tb_WriteToFile(&mainWindowPosition, sizeof(mainWindowPosition));
        tb_WriteToFile(&chimeOn, sizeof(chimeOn));

        for (i = 0; i < kMaxWindows; i++)
            tb_WriteToFile(&windowPosition[i], sizeof(windowPosition[i]));

        for (i = 0; i < kMaxWindows; i++)
            tb_WriteToFile(&windowVisible[i], sizeof(windowVisible[i]));

        for (i = 0; i < 16; i++)
            tb_WriteToFile(&localParty[i][0], sizeof(localParty[i]));

        tb_WriteToFile(&logText, sizeof(logText));

        tb_WriteToFile(&keyPadControl, sizeof(keyPadControl));

        tb_WriteToFile(&darkTextBacks, sizeof(darkTextBacks));

        tb_WriteToFile(&gSoundVolume, sizeof(gSoundVolume));

        tb_WriteToFile(&gMusicVolume, sizeof(gMusicVolume));

        tb_WriteToFile(&skipOldMessages, sizeof(skipOldMessages));

        tb_WriteToFile(&backgroundnotification, sizeof(backgroundnotification));

        tb_WriteToFile(&colorOwnName, sizeof(colorOwnName));

        tb_WriteToFile(&displayFeedback, sizeof(displayFeedback));

        tb_WriteToFile(&useHotkeys, sizeof(useHotkeys));

        tb_WriteToFile(&skipStartupPresentation, sizeof(skipStartupPresentation));

        tb_WriteToFile(&serverMainWindowPosition, sizeof(serverMainWindowPosition));

        tb_WriteToFile(&selectedServerIsCustom, sizeof(selectedServerIsCustom));
        tb_WriteToFile(&selectedServerId[0], sizeof(selectedServerId));
        tb_WriteToFile(&selectedServerCustomConnectionText[0], sizeof(selectedServerCustomConnectionText));
        tb_WriteToFile(&speechFontPreferenceStorage, sizeof(speechFontPreferenceStorage));
        tb_WriteToFile(&speechFontWeightPreferenceStorage, sizeof(speechFontWeightPreferenceStorage));
        tb_WriteToFile(&speechFontSizePreferenceStorage, sizeof(speechFontSizePreferenceStorage));
        nwl_WritePendingDefaultLayout(tb_WriteToFile, gPendingDefaultWindowLayout);

        tb_CloseFile();

    }

    // cm_WriteParty();
}
#ifndef _SERVERONLY
//********************************************************************************/
//* Clear player action
//********************************************************************************/
void ClearPlayerAction(void)
{
    switch (playerAction)
    {
    case kDropping:
        tx_AddText(kDropCancelledMsg);
        break;
    case kGiving:
        tx_AddText(kGiveCancelledMsg);
        break;
    case kTaking:
        tx_AddText(kTakeCancelledMsg);
        break;
    case kBuying:
        tx_AddText(kBuyCancelledMsg);
        break;
    case kSelling:
        tx_AddText(kSellCancelledMsg);
        break;
    case kDepositing:
        tx_AddText(kDepositCancelledMsg);
        break;
    case kWithdrawing:
        tx_AddText(kWithdrawalCancelledMsg);
        break;
    case kLocate:
        tx_AddText(kLocateCancelledMsg);
        break;
    case kTrading:
        tx_AddText(kTradeCancelledMsg);
        break;
    default:
        break;
    }

    // if (playerAction==kDropping)
    // tx_AddText(kDropCancelledMsg);

    // if (playerAction==kGiving)
    // tx_AddText(kGiveCancelledMsg);

    // if (playerAction==kTaking)
    // tx_AddText(kTakeCancelledMsg);

    // if (playerAction==kBuying)
    // tx_AddText(kBuyCancelledMsg);

    // if (playerAction==kSelling)
    // tx_AddText(kSellCancelledMsg);

    // if (playerAction==kDepositing)
    // tx_AddText(kDepositCancelledMsg);

    // if (playerAction==kWithdrawing)
    // tx_AddText(kWithdrawalCancelledMsg);

    // if (playerAction==kLocate)
    // tx_AddText(kLocateCancelledMsg);

    // Set base properties
    playerAction = 0;
    targetSlot = 0;
    targetCount = 0;
    targetMode = kNoTarget;

    strcpy(playerText, "");
    gr_RenderTextLine();
}
#endif
/*
// ----------------------------------------------------------------- //
TBoolean PointerOverTarget (TPoint pt)
// ----------------------------------------------------------------- //

{
    int                             i;
    int                             tm=targetMode;


    if (targetMode==kNoTarget)
        return (false);
 // else
 //   return (true);

    if (targetMode==kAttackTarget)
        {
            for (i=251;i>=0;i--)
                if (i!=90)
                    {

                        //if (clickCreatureRect[i].bottom!=0)
                        //  {
                        //      tb_SetPort(tbWindow);
                        //      PaintRgn(clickCreatureRgn[i]);
                        //  }

                        //if ((targetMode==kAttackTarget) || (tm==kGiveTarget) || (tm==kHealing) || (tm==kAnatomy) || (tm==kEvaluatingIntelligence))
                        //  {
                                //if (tb_PointInRect(pt, &clickCreatureRect[i]))
                                  if (gr_ClickedOnCreatureRegion(pt, i))

                                    //if (PtInRgn(pt, clickCreatureRgn[i]))
                                        return (true);

                        //  }

                        //else if (targetMode==kLumberjacking)
                        //  {
                        //      if ((clickTerrainID[i]>=359) && (clickTerrainID[i]<=368)) // not a tree -------
                        //          if (tb_PointInRect(pt, &clickTerrainRect[i]))
                        //              if (gr_DistanceFromPlayer(pt)<=100)
                        //                  return (true);
                        //  }

                        //else if (targetMode==kMining)
                        //  {
                        //      if ((clickTerrainID[i]>=536) && (clickTerrainID[i]<=544)) // not a rock -------
                        //          if (tb_PointInRect(pt, &clickTerrainRect[i]))
                        //              if (gr_DistanceFromPlayer(pt)<=100)
                        //                  return (true);
                        //  }

                    }
            return (false);
        }
    else
        return (true);

    return (false);

}
*/
// ----------------------------------------------------------------- //
void CheckKeys(TBoolean mouseEvent, int keyCode)
// ----------------------------------------------------------------- //

{
    TPoint pt;
    int dir;
    TBoolean keyMove = false;
    int minDist;
    int tempDist;
    int foundIndex;
    int centerX;
    int centerY;
    int i;

    if (applicationSuspended)
    {
        // Suspended app should never keep gameplay affordance cursors visible.
        tb_SetCursor(kPointerCursor);
        return;
    }
    
    // Suppress gameplay mouse handling when ImGui UI is capturing mouse
    // (prevents menu clicks from also triggering player movement). While captured,
    // force neutral arrow so menu/dialog overlays don't inherit gameplay cursors.
    if (UI_IsMouseCaptured())
    {
        tb_SetCursor(kPointerCursor);
        return;
    }

    // Join can succeed before the first world refresh is received. While the
    // splash "connecting" transition is still up, keep the join-progress cursor
    // visible without blocking the main thread.
    if (onLine && !gotFirstRefresh)
    {
        tb_SetCursor(kCursorJoinProgress);
        return;
    }

#ifdef _SERVERONLY
    // Server-only lane never enters gameplay pointer states; keep default arrow.
    tb_SetCursor(kPointerCursor);

    return;

#endif

#ifdef _SERVER
#ifndef _SERVERONLY
    if (clearMap != 0)
    {
        map[mapToScreenRow[90] + playerRow][mapToScreenCol[90] + playerCol] = clearMap;
        // clientMap[mapToScreenRow[90]+playerRow][mapToScreenCol[90]+playerCol]=clearMap;
        clientMap[mapToScreenRow[90] + playerRow][mapToScreenCol[90] + playerCol] = clearMap;
    }

#endif
#endif

    //-------------------------------------------------------------------------

    if (keyPadControl)
    {
        if (keyCode != 0)
        {
            if (keyCode == KeyPad8Key)
            {
                dir = 1;
                keyMove = true;
            }
            else if (keyCode == KeyPad9Key)
            {
                dir = 2;
                keyMove = true;
            }
            else if (keyCode == KeyPad6Key)
            {
                dir = 3;
                keyMove = true;
            }
            else if (keyCode == KeyPad3Key)
            {
                dir = 4;
                keyMove = true;
            }
            else if (keyCode == KeyPad2Key)
            {
                dir = 5;
                keyMove = true;
            }
            else if (keyCode == KeyPad1Key)
            {
                dir = 6;
                keyMove = true;
            }
            else if (keyCode == KeyPad4Key)
            {
                dir = 7;
                keyMove = true;
            }
            else if (keyCode == KeyPad7Key)
            {
                dir = 8;
                keyMove = true;
            }
        }
        else
        {
            if (tb_IsKeyDown(KeyPad8Key))
            {
                dir = 1;
                keyMove = true;
            }
            else if (tb_IsKeyDown(KeyPad9Key))
            {
                dir = 2;
                keyMove = true;
            }
            else if (tb_IsKeyDown(KeyPad6Key))
            {
                dir = 3;
                keyMove = true;
            }
            else if (tb_IsKeyDown(KeyPad3Key))
            {
                dir = 4;
                keyMove = true;
            }
            else if (tb_IsKeyDown(KeyPad2Key))
            {
                dir = 5;
                keyMove = true;
            }
            else if (tb_IsKeyDown(KeyPad1Key))
            {
                dir = 6;
                keyMove = true;
            }
            else if (tb_IsKeyDown(KeyPad4Key))
            {
                dir = 7;
                keyMove = true;
            }
            else if (tb_IsKeyDown(KeyPad7Key))
            {
                dir = 8;
                keyMove = true;
            }
        }

        if (keyMove)
        {
            if (tb_IsKeyDown(ControlKey))
            {
                if (dir == 1)
                {
                    nw_SendAction(kFace5, kNormalPriority, kCanWait, true);
                    tb_FlushMouseEvents();
                }
                else if (dir == 2)
                {
                    nw_SendAction(kFace4, kNormalPriority, kCanWait, true);
                    tb_FlushMouseEvents();
                }

                else if (dir == 3)
                {
                    nw_SendAction(kFace7, kNormalPriority, kCanWait, true);
                    tb_FlushMouseEvents();
                }

                else if (dir == 4)
                {
                    nw_SendAction(kFace2, kNormalPriority, kCanWait, true);
                    tb_FlushMouseEvents();
                }
                else if (dir == 5)
                {
                    nw_SendAction(kFace8, kNormalPriority, kCanWait, true);
                    tb_FlushMouseEvents();
                }
                else if (dir == 6)
                {
                    nw_SendAction(kFace3, kNormalPriority, kCanWait, true);
                    tb_FlushMouseEvents();
                }
                else if (dir == 7)
                {
                    nw_SendAction(kFace6, kNormalPriority, kCanWait, true);
                    tb_FlushMouseEvents();
                }
                else if (dir == 8)
                {
                    nw_SendAction(kFace1, kNormalPriority, kCanWait, true);
                    tb_FlushMouseEvents();
                }
            }
            else
            {
                if (dir == 8)
                {
                    nw_SendAction(1, kNormalPriority, kCanWait, true);
                    tb_FlushMouseEvents();
                }
                else if (dir == 4)
                {
                    nw_SendAction(2, kNormalPriority, kCanWait, true);
                    tb_FlushMouseEvents();
                }
                else if (dir == 6)
                {
                    nw_SendAction(3, kNormalPriority, kCanWait, true);
                    tb_FlushMouseEvents();
                }
                else if (dir == 2)
                {
                    nw_SendAction(4, kNormalPriority, kCanWait, true);
                    tb_FlushMouseEvents();
                }
                else if (dir == 1)
                {
                    nw_SendAction(5, kNormalPriority, kCanWait, true);
                    tb_FlushMouseEvents();
                }
                else if (dir == 3)
                {
                    nw_SendAction(6, kNormalPriority, kCanWait, true);
                    tb_FlushMouseEvents();
                }
                else if (dir == 5)
                {
                    nw_SendAction(8, kNormalPriority, kCanWait, true);
                    tb_FlushMouseEvents();
                }
                else if (dir == 7)
                {
                    nw_SendAction(7, kNormalPriority, kCanWait, true);
                    tb_FlushMouseEvents();
                }

                return;
            }
        }
    }

    //-------------------------------------------------------------------------
    // NOTE: gr_PointerOverFloatingWindow removed - was using current mouse position
    // instead of click position, causing incorrect blocking. Floating window clicks
    // are already handled by FindWindow routing in DoMouseDown.

    tb_GetLocalMousePosition(tbWindow, &pt);

    //--------------------------------------------------------------------------

    if (tb_IsKeyDown(ControlKey))
    {
        // Only process if mouse is in play area
        if (!tb_LocalPointInContent(tbWindow, pt) || !tb_PointInRect(pt, &playScreenRect))
            return;
        
        int centerX, centerY;
        GetPlayerScreenCenter(&centerX, &centerY);
        int dir = GetDirectionFromPoint(pt, centerX, centerY);
        
        if (dir > 0)
        {
            // Control+hover previews the facing direction using directional cursor art.
            tb_SetCursor(GetCursorForDirection(dir));
            
            if (tb_IsButtonDown())
            {
                int faceCmd = GetFaceCommandForDirection(dir);
                if (faceCmd > 0)
                {
                    nw_SendAction(faceCmd, kNormalPriority, kCanWait, true);
                    tb_FlushMouseEvents();
                }
            }
        }

        return;
    }

    //--------------------------------------------------------------------------

    if (targetMode != kNoTarget)
    {
        // Any active target-mode action uses the explicit target-selection cursor.
        tb_SetCursor(kCursorTargetSelect);
    }
    else if (tb_PointInRect(pt, &playScreenRect))
    {
        if ((tb_IsKeyDown(OptionKey)) && (playerDead == false))
        {
            // Option modifier shows the legacy sword/attack override cursor (ID 139).
            tb_SetCursor(kCursorForcedMove);
        }
        else if (pathFind)
        {
            // Pathfinding mode keeps the watch/path cursor while hovering the map.
            tb_SetCursor(kCursorPathfind);
        }
    }
    else
    {
        // Inside main window but outside play area: force neutral arrow (cursor 0).
        tb_SetCursor(kPointerCursor);
    }

    if (pathFind)
    {
        if (TickCount() > nextPathTime)
        {
            if (tb_IsButtonDown())
            {
                if (tb_LocalPointInContent(tbWindow, pt))
                {
                    if (targetMode == kNoTarget)
                    {
                        if (!tb_IsKeyDown(OptionKey))
                        {
                            if (tb_PointInRect(pt, &playScreenRect))
                            {
                                minDist = 1000;
                                foundIndex = -1;

                                for (i = 0; i < kMaxScreenElements; i++)
                                    if (tb_PointInRect(pt, &destScreenRect[i]))
                                    {
                                        centerX = destScreenRect[i].left + ((destScreenRect[i].right - destScreenRect[i].left) / 2);
                                        centerY = destScreenRect[i].top + ((destScreenRect[i].bottom - destScreenRect[i].top) / 2);
                                        tempDist = fabs(centerX - pt.h) + fabs(centerY - pt.v);

                                        if (tempDist < minDist)
                                        {
                                            minDist = tempDist;
                                            foundIndex = i;
                                        }
                                    }

                                if (foundIndex != -1)
                                {
                                    nw_SendPathMessage(mapToScreenRow[foundIndex] + playerRow, mapToScreenCol[foundIndex] + playerCol);
                                    nextPathTime = TickCount() + 60; // version 0.1.2
                                    return;
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    //-------------------------------------
    if (targetMode == kNoTarget)
    {
        if (pathFind == false)
        {
            if (!tb_IsKeyDown(OptionKey))
            {
                // Only process if mouse is in play area
                if (!tb_LocalPointInContent(tbWindow, pt) || !tb_PointInRect(pt, &playScreenRect))
                    return;
                
                int centerX, centerY;
                GetPlayerScreenCenter(&centerX, &centerY);
                int dir = GetDirectionFromPoint(pt, centerX, centerY);
                
                if (dir > 0)
                {
                    // Neutral movement hover uses directional cursor art around player center.
                    tb_SetCursor(GetCursorForDirection(dir));
                    
                    if (tb_IsButtonDown())
                    {
                        int moveAction = GetMoveActionForDirection(dir);
                        if (moveAction > 0)
                        {
                            nw_SendAction(moveAction, kNormalPriority, kCanWait, true);
                            tb_FlushMouseEvents();
                        }
                    }
                }
            }
        }
    }
}
#ifdef _SERVER
// ----------------------------------------------------------------- //
void cm_HouseKeeping(void) // mod 8/12
// ----------------------------------------------------------------- //

{
    if (TickCount() < nextHouseKeeping)
        return;

    fi_SaveAllContainers();

    nextHouseKeeping = TickCount() + 5 * 60 * 60;
}
#endif
// ----------------------------------------------------------------- //
void NullEvent(void)
// ----------------------------------------------------------------- //

{


    GetKeyEvents();

#ifndef _SERVERONLY
    //----------------------------------    not online

    if (onLine == false)
    {
        sp_SplashNullEvent();
        return;
    }
    else
        nw_IsGameOkay();

    cm_UpdatePointerInteractions();
    gr_UpdateChatInteractions();
    DragManager_ServiceFrame();

    //----------------------------------
#endif

#ifdef _SERVER
    if (gNetGame == NULL)
        nw_RestartServer();

    // if (TickCount()>nextHouseKeeping) // mod 8/12
    cm_HouseKeeping();

    in_CheckContainerDecay();

    rs_RefreshResources();

    sh_RotateShopInventory();

    cr_CheckCreaturePopulation();

#endif

#ifndef _SERVERONLY
    if (nextStep != 0)
        if (TickCount() > nextStep)
        {
            canStep = true;
            xOffset = 0;
            yOffset = 0;
            nextStep = 0;
            nextRender = 0;
            if (flip == 0)
                flip = 1;
            else
                flip = 0;
        }

    if (TickCount() > nextRender) // test comment out 11/3
    {
        gxoffset = xOffset;
        gyoffset = yOffset;
        GetKeyEvents();
        gr_RenderPlayArea(xOffset, yOffset, true);
        GetKeyEvents();
    }
    
#if defined(DEBUG) && !defined(_SERVER)
    // Update tile under mouse every frame
    GetTileUnderMouse();
    
    // Update tile info window if visible
    if (windowVisible[kTileInfoWindow]) {
        gr_RenderTileInfoWindow();
    }
#endif

    if (TickCount() > cursorBlinkTime) // test comment out 11/3
        gr_RenderTextLine();

#endif

#ifdef _SERVER
    nw_SendRefreshToAllPlayers();

    cr_MoveCreatures();

    fx_ServiceFX();

    rs_GetCurrentCalendar();

#endif
}

#ifdef _SERVER
// ----------------------------------------------------------------- //
TBoolean isGrass(int row, int col)
// ----------------------------------------------------------------- //

{

    if ((map[row][col] >= 256) && (map[row][col] <= 263))
        return (true);
    else
        return (false);
}

#endif

// ----------------------------------------------------------------- //
void BeginEvent(void)
// ----------------------------------------------------------------- //

{
    int i;
    TPoint RgnArray[tb_MaxRegionsPoints];
    // long                 size;
    int row;
    int col;
    OSErr e;
    short refNum;
    // short                    vRefNum;
    // long                 dirID;
    long s;  // Keep as long for FSRead() API compatibility
    // short                    tempRefNum;
    // FSSpec               tempFSSpec;
    FSSpec worldFSSpec;
    // int           count;
    // int                      r;
    // int                      c;
    // int                      o;
    // TBoolean         good;
    // int                      h;
    // int                      w;
    // int                      r1;
    // int                      c1;

    fx_Initialize();

    // Initialise item durability
    it_InitialiseItemDurabilitySettings();

#ifndef _SERVERONLY
    // Directional movement now uses angle-based detection - no region creation needed
#endif

#ifdef _SERVER
    nextHouseKeeping = TickCount() + 5 * 60 * 60; //+216000;
    if (!cm_OpenServerWorldFileForRead(&worldFSSpec, &refNum))
    {
        printf("Fatal: unable to open redirected server world data.\n");
        ExitToShell();
    }
    e = SetFPos(refNum, fsFromStart, 0);
    s = (kMapHeight * 2) * 500;

    for (row = 0; row < kMapHeight; row = row + 500)
    {
        e = FSRead(refNum, &s, (Ptr)&map[row][0]);
    }

    e = FSClose(refNum);

    // anub since the map was saved in BE, we need to alter for host format
    for (int r = 0; r < kMapHeight; r++)
    {
        for (int c = 0; c < kMapWidth; c++)
        {
            map[r][c] = CFSwapInt16BigToHost(map[r][c]);
        }
    }

    // count=0;

    /*
       for (row=1;row<(kMapHeight-1);row++)
        for (col=1;col<(kMapWidth-1);col++)
            {
                if (map[row][col]==1048)
                    {
                      tb_Idle();;
                    }
            }
    */

    /*
       for (row=1;row<(kMapHeight-1);row++)
        for (col=1;col<(kMapWidth-1);col++)
            {
                if ((map[row][col]>=1040) && (map[row][col]<=1047))
                    {
                      map[row][col]=tb_Rnd(257,263);
                    }
            }
    */

    /*
        for (count=0;count<100;count++)
            for (row=448;row<577;row++)
                for (col=69;col<209;col++)
                    {

                        r=tb_Rnd(451,574);
                        c=tb_Rnd(72,206);

                        w=tb_Rnd(4,13);
                        h=tb_Rnd(4,13);

                        good=true;
                        for (r1=r-1;r1<r+w+1;r1++)
                            for (c1=c-1;c1<c+h+1;c1++)
                                if (map[r1][c1]!=608)
                                    good=false;

                        if (good)
                            {
                                for (r1=r;r1<r+w;r1++)
                                    for (c1=c;c1<c+h;c1++)
                                        map[r1][c1]=1011;

                                for (r1=r;r1<r+w;r1++)
                                    map[r1][c+h]=907;

                                for (c1=c;c1<c+h;c1++)
                                    map[r+w][c1]=905;

                                map[r+w][c+h]=906;
                            }

                    }

    */
    // Randomize underground rocks   Dave 11-25-2012 commented out
    // Randomize rocks: Bobley commented this out 2020-06-02
    // for (row=0;row<kMapWidth;row++)
    // for (col=0;col<kMapHeight;col++)
    // {
    // if (map[row][col]>535 && map[row][col]<545)
    // map[row][col]=tb_Rnd(536,544);
    // else if (map[row][col]>=992 && map[row][col]<=994)
    // map[row][col]=tb_Rnd(992,994);
    // }

    /*
        count=0;
        while (count<150)
            {
                r=tb_Rnd(784,1043);
                c=tb_Rnd(2944,3255);
                if ((map[r][c]>256) && (map[r][c]<264))
                    {
                        map[r][c]=tb_Rnd(1040,1047);
                        count++;
                    }
            }
    */

    /*
        count=0;
        while (count<200)
            {
                r=tb_Rnd(451,574);
                c=tb_Rnd(72,206);
                if (map[r][c]==608)
                    {
                        map[r][c]=tb_Rnd(895,899);
                        count++;
                    }
            }
    */

    /*
       for (row=1;row<(kMapHeight-1);row++)
        for (col=1;col<(kMapWidth-1);col++)
            {
              if (gr_SnowAt(row,col)==true)
                if ((map[row][col]>=257) && (map[row][col]<=263))
                    {
                      map[row][col]=256;
                    }
            }
    */

    /*
      for (row=1;row<(kMapHeight-1);row++)
        for (col=1;col<(kMapWidth-1);col++)
            {

                if (map[row][col]==263)
                  map[row][col]=tb_Rnd(256,262);
                //if (((map[row][col]>=359) && (map[row][col]<=373)) && (tb_Rnd(1,3)==1))
                //  {
                //    map[row][col]=tb_Rnd(256,263);
                //  }

            }
    */

    /*
      for (row=1;row<(kMapHeight-1);row++)
        for (col=1;col<(kMapWidth-1);col++)
            {

                if (((map[row][col]>=359) && (map[row][col]<=368)) && (map[row][col]!=364))
                  {
                    map[row][col]=tb_Rnd(359,373);
                    if (map[row][col]==364)
                      map[row][col]=tb_Rnd(359,373);
                    if (map[row][col]==364)
                      map[row][col]=tb_Rnd(359,373);
                  }

            }
    */

    // for (row=340;row<=440;row++)
    // for (col=60;col<=197;col++)
    // map[row][col]=990;

    // for (row=331;row<=339;row++)
    // for (col=59;col<=197;col++)
    // map[row][col]=535;
    /*
      count=0;
       for (row=1;row<(kMapHeight-1);row++)
        for (col=1;col<(kMapWidth-1);col++)
            {
              if (gr_SnowAt(row,col)==false)
                if ((map[row][col]>=359) && (map[row][col]<=368))
                    {
                      count++;
                    }
            }

    tb_Idle();
    */

    /*
      count=0;
      while (count<100000)
        {
          row=tb_Rnd(1,kMapHeight);
          col=tb_Rnd(1,kMapWidth);
            if ((map[row][col]>=359) && (map[row][col]<=368))
              if (!((row>2075) && (row<2310) && (col>1749) && (col<2001)))
                if (gr_SnowAt(row,col)==false)
                {
                        map[row][col]=tb_Rnd(256,262);
                        count++;
                }
        }
    */

    // count=0;
    // for (row=1;row<(kMapHeight-1);row++)
    // for (col=1;col<(kMapWidth-1);col++)
    // {

    // if (map[row][col]==263)
    // {
    // if (!((row>2075) && (row<2310) && (col>1749) && (col<2001)))
    // count++;
    // map[row][col]=tb_Rnd(256,262);
    // }

    // }

#endif

#ifndef _SERVERONLY

    FSMakeFSSpec(AppFSSpec.vRefNum, AppFSSpec.parID, "Oberin World", &worldFSSpec);

    e = FSpOpenDF(&worldFSSpec, fsRdPerm, &refNum);

    e = SetFPos(refNum, fsFromStart, 0);

    s = (kMapHeight * 2) * 500;

    for (row = 0; row < kMapHeight; row = row + 500)
    {
        e = FSRead(refNum, &s, (Ptr)&clientMap[row][0]);
    }

    e = FSClose(refNum);

    // anub since the map was saved in BE, we need to alter for host format
    for (int r = 0; r < kMapHeight; r++)
    {
        for (int c = 0; c < kMapWidth; c++)
        {
            clientMap[r][c] = CFSwapInt16BigToHost(clientMap[r][c]);
        }
    }

    // gs map change // fi_OpenMapFile();

    // gs map change // for (row=0;row<400;row++)
    // gs map change //     for (col=0;col<400;col++)
    // gs map change //         clientMap[row][col]=0;

    // gs map change // rowOffset=65000;
    // gs map change // colOffset=65000;
    /**/

    // Bobley commented this out: 2020-06-02
    // for (row=0;row<kMapWidth;row++)
    // for (col=0;col<kMapHeight;col++)
    // {
    // if (clientMap[row][col]>535 && clientMap[row][col]<545)
    // clientMap[row][col]=tb_Rnd(536,544);
    // else if (clientMap[row][col]>=992 && clientMap[row][col]<=994)
    // clientMap[row][col]=tb_Rnd(992,994);
    // }

#endif

    /**/
// rock randomization Dave 11-25-2012 commented out
#ifdef _SERVER

    // Bobley: 2020-06-02 Commented out
    // for (row=0;row<kMapWidth;row++)
    // for (col=0;col<kMapHeight;col++)
    // {
    // if (map[row][col]>535 && map[row][col]<545)
    // map[row][col]=tb_Rnd(536,544);
    // else if (map[row][col]>=992 && map[row][col]<=994)
    // map[row][col]=tb_Rnd(992,994);
    // }

#endif

    /*
        i=0;
        while (i<20000)
            {
                row=tb_Rnd(1,kMapHeight);
                col=tb_Rnd(1,kMapWidth);
                if (!gr_SnowAt(row, col))
                    if ((map[row][col]>=359) && (map[row][col]<=368))
                        {
                            map[row][col]=tb_Rnd(256,263);
                            i++;
                        }
            }
    */
    /*
        i=0;
        while (i<100000)
            {
                row=tb_Rnd(1,kMapHeight);
                col=tb_Rnd(1,kMapWidth);
                if (!gr_SnowAt(row, col))
                    if ((map[row][col]>=256) && (map[row][col]<=263))
                        {
                            map[row][col]=tb_Rnd(918,927);
                            i++;
                        }
            }
    */

    // i=0;
    // while (i<20000)
    // {
    // row=tb_Rnd(1,kMapHeight);
    // col=tb_Rnd(1,kMapWidth);
    // if (!gr_SnowAt(row, col))
    // if ((map[row][col]>=256) && (map[row][col]<=263))
    // {
    // map[row][col]=tb_Rnd(915,917);
    // i++;
    // }
    // }

    // diversify roads
    // for (row=1;row<(kMapHeight-1);row++)
    // for (col=1;col<(kMapWidth-1);col++)
    // if (map[row][col]==401)
    // {
    // i=tb_Rnd(908,914);
    // if (i==908) i=401;
    // map[row][col]=i;
    // }

    // tb_OpenNamedInputFile("world");
    // for (row=0;row<kMapHeight;row++)
    // for (col=0;col<kMapWidth;col++)
    // {
    // tb_ReadFromFile(&map[row][col], 2);
    // if (tb_IsKeyDown(SpaceBar))
    // tb_Idle();
    // }
    // tb_CloseFile();

    // tb_OpenNamedInputFile("world");
    // size=sizeof(map);
    // tb_ReadFromFile(&map[0], size);
    // tb_CloseFile();
    /*
        // smooth
        for (row=1;row<(kMapHeight-1);row++)
            for (col=1;col<(kMapWidth-1);col++)
                {
                    map[row][col]=map2[row][col];

                    if ((map2[row][col]==401) && (map2[row][col+1]!=401) && (map2[row][col-1]==401) && isGrass(row-1,col))
                        map[row][col]=407;//tb_Rnd(407,410);

                    if ((map2[row][col]==401) && (map2[row][col-1]!=401) && (map2[row][col+1]==401) && isGrass(row+1,col))
                        map[row][col]=411;//tb_Rnd(407,410);

                    if ((map2[row][col]==401) && isGrass(row+1,col) && isGrass(row,col+1))
                        map[row][col]=415;//tb_Rnd(407,410);

                    if ((map2[row][col]==401) && isGrass(row-1,col) && isGrass(row,col-1))
                        map[row][col]=423;//tb_Rnd(407,410);

                }

        // smooth
        for (row=1;row<(kMapHeight-1);row++)
            for (col=1;col<(kMapWidth-1);col++)
                {

                    if ((map[row][col]==401) && isGrass(row,col+1))
                        map[row][col]=403;//tb_Rnd(403,406);

                    if ((map[row][col]==401) && isGrass(row,col-1))
                        map[row][col]=431;//tb_Rnd(403,406);

                    if ((map[row][col]==401) && isGrass(row-1,col))
                        map[row][col]=427;//tb_Rnd(403,406);

                    if ((map[row][col]==401) && isGrass(row+1,col))
                        map[row][col]=435;//tb_Rnd(403,406);

                }
    */
    // for (x=0;x<kMapWidth;x++)
    // for (y=0;y<kMapWidth;y++)
    // map[x][y]=tb_Rnd(256,262);

    // for (i=0;i<50000;i++)
    // map[tb_Rnd(0,(kMapWidth-1))][tb_Rnd(0,(kMapHeight-1))]=tb_Rnd(264,266);

    // for (i=0;i<1000000;i++)
    // map[tb_Rnd(0,(kMapWidth-1))][tb_Rnd(0,(kMapHeight-1))]=tb_Rnd(359,368);

    frame = 0;

    strcpy(playerText, "");

    insertionPoint = 0;

    playerRow = 65000;

    playerCol = 65000;

    localSpeed = 0;

    previousPlayerRow = 0;

    previousPlayerCol = 0;

    nextPathTime = 0;

    currentInfoDisplay = kCharacterDisplay;

    targetMode = kNoTarget;

    magicLoreTarget = -1;

    for (i = 0; i < kMaxInventorySize; i++)
    {
        tb_SetRect(&inventoryDropRect[i], 0, 0, 0, 0);
        tb_SetRect(&pickUpRect[i], 0, 0, 0, 0);
        tb_SetRect(&inventoryGiveRect[i], 0, 0, 0, 0);
        tb_SetRect(&inventoryUseRect[i], 0, 0, 0, 0);
    }

    tb_SetRect(&characterTabRect, 548 + horizontalOffset, 19 + verticalOffset, 636 + horizontalOffset, 42 + verticalOffset);

    tb_SetRect(&inventoryTabRect, 636 + horizontalOffset, 19 + verticalOffset, 726 + horizontalOffset, 42 + verticalOffset);
    tb_SetRect(&skillsTabRect, 726 + horizontalOffset, 19 + verticalOffset, 783 + horizontalOffset, 42 + verticalOffset);

    for (i = 0; i < kMaxScreenElements; i++)
    {
        tb_SetRect(&clickBaseRect[i], 0, 0, 0, 0);
        tb_SetRect(&clickObjectRect[i], 0, 0, 0, 0);
        tb_SetRect(&clickCreatureRect[i], 0, 0, 0, 0);
        tb_SetRect(&clickTerrainRect[i], 0, 0, 0, 0);
        // clickCreatureRgn[i]=NewRgn();
        clickTerrainID[i] = 0;
    }

    // #ifndef _SERVERONLY
    gr_InitializeRectangles();

    sk_InitializeSkills();

    // #endif

#ifdef _SERVER
    np_InitNPCs();

    ct_InitializeCustomTrades();

    qu_InitializeQuests();

    in_InitializeContainers();

    it_InitializeItems();

    cr_InitCreatures();

    pl_InitPlayers();

    ac_InitializeActions();

    fi_GetBankSettings();

    fi_GetTempleSettings();

    fi_GetPortalSettings();

    fi_GetStableSettings();

    fi_GetShopSettings();

    fi_GetNPCSettings();

    fi_GetCustomTradeSettings();

    fi_GetGMSettings();

    gh_InitGuildHalls();

    rs_InitResources();

    fi_GetLadderSettings();

    fi_LoadLightingAreas();

    ge_Initialise();
#endif

#ifndef _SERVER
    fi_ReadHealthbarColourSettings();
#endif

#ifndef _SERVERONLY
    gr_CreateBitmaps();

    // fi_LoadMacros();

#endif

    nw_InitNetworking();

#ifdef _SERVER
    nw_DoHost();
    sh_RefreshShopInventoryNow();

    onLine = true;

    tx_AddText(kWelcomeMsg);

#endif

    tb_FlushMouseEvents();
}
#ifdef _SERVER
// ----------------------------------------------------------------- //
void cm_ReloadSettings(void)
// ----------------------------------------------------------------- //

{
    fi_GetBankSettings();
    fi_LoadBanFile();
    fi_GetTempleSettings();
    fi_GetPortalSettings();
    fi_GetStableSettings();
    fi_GetShopSettings();
    np_ClearAllNPCs();
    cr_ReloadCreatures();
    fi_GetNPCSettings();
    fi_GetCustomTradeSettings();
    fi_GetLadderSettings();
    fi_GetGMSettings();
    fi_GetWeaponSettings();
    fi_GetItemSettings();
    fi_LoadLightingAreas();
    sh_AdjustShopPrices();
    sh_RefreshShopInventoryNow();
}
#endif
// ----------------------------------------------------------------- //
void EndEvent(void)
// ----------------------------------------------------------------- //

{

#ifndef _SERVERONLY
    // Native titlebar drags do not pass through the Classic inDrag handler.
    // Snapshot a displayed world before normal quit closes its windows. A
    // login-only exit must retain the stored world positions and pending layout.
    if (onLine && gotFirstRefresh)
    {
        gr_SaveWindowPrefs();
    }
    else
    {
        cm_WritePrefs();
    }
#endif

#ifdef _SERVER
#ifndef _SERVERONLY
    fi_Logout(1);
#endif
#endif
    nw_ShutdownNetworking();
}

// ----------------------------------------------------------------- //
void UpdateEvent(int theWindow)
// ----------------------------------------------------------------- //

{
#ifndef _SERVERONLY

    TRect b;
    TRect r;
    TRect s;

    if (theWindow == tbMapWindow)
    {
        gr_RenderMapWindow(true);
        return;
    }

    if (theWindow == tbInventoryWindow)
    {
        gr_RenderInventoryWindow();
        return;
    }

    if (theWindow == tbCalendarWindow)
    {
        gr_RenderCalendarWindow();
        return;
    }

    if (theWindow == tbPackContentsWindow)
    {
        gr_RenderPackContentsWindow();
        return;
    }

    if (theWindow == tbQuestWindow)
    {
        gr_RenderQuestWindow();
        return;
    }

    if (theWindow == tbShopContentsWindow)
    {
        gr_RenderShopContentsWindow();
        return;
    }

    if (theWindow == tbSellListWindow)
    {
        gr_RenderSellListWindow();
        return;
    }

    if (theWindow == tbIDWindow)
    {
        gr_RenderIDDisplayWindow();
        return;
    }

    if (theWindow == tbMakeWindow)
    {
        gr_RenderMakeListWindow(currentSkillDisplay, currentCategory);
        return;
    }

    if (theWindow == tbSkillsWindow)
    {
        gr_RenderSkillsWindow();
        return;
    }

    if (theWindow == tbStatsWindow)
    {
        gr_RenderStatsWindow();
        return;
    }

    if (theWindow == tbChatWindow)
    {
        gr_RenderChatDisplayWindow(0);
        return;
    }

    if (theWindow == tbCharacterWindow)
    {
        gr_RenderCharacterDisplayWindow();
        return;
    }

    if (theWindow == tbChessWindow)
    {
        gr_RenderChessWindow();
        return;
    }

    if (theWindow == tbLogOnWindow)
    {
        sp_DrawSplash();
        return;
    }

    if (theWindow == tbBankWindow)
    {
        gr_RenderBankWindow();
        return;
    }

    if (theWindow == tbPartyWindow)
    {
        gr_RenderPartyWindow();
        return;
    }

    if (theWindow == tbPetsWindow)
    {
        gr_RenderPetsWindow();
        return;
    }

    if (theWindow == tbAboutWindow)
    {
        gr_RenderAboutWindow();
        return;
    }

    if (theWindow == tbTradeWindow)
    {
        gr_RenderTradeWindow();
        return;
    }

#if defined(DEBUG) && !defined(_SERVER)
    if (theWindow == tbTileInfoWindow)
    {
        gr_RenderTileInfoWindow();
        return;
    }
#endif

#endif  // #ifndef _SERVERONLY

#ifdef _SERVERONLY
    gr_DrawServerMain();

    return;

#endif

#ifndef _SERVERONLY

    if (onLine == false)
    {
        sp_DrawSplashIfNeeded();
        return;
    }

    if (theWindow == tbWindow)
    {
        gr_RenderPlayArea(xOffset, yOffset, false);
        gr_RenderTextLine();
        return;
    }

    return;

    tb_DrawPictureToBitmap(osBMP, 130, 0, 0, &r);
    gr_RenderPlayerDisplay(false);
    displayAreaButtonCurrent[0] = -1;
    displayAreaButtonCurrent[1] = -1;
    displayAreaButtonCurrent[2] = -1;
    displayAreaButtonCurrent[3] = -1;
    displayAreaButtonCurrent[4] = -1;
    displayAreaButtonCurrent[5] = -1;
    displayAreaButtonCurrent[6] = -1;
    displayAreaButtonCurrent[7] = -1;
    displayAreaButtonCurrent[8] = -1;
    displayAreaButtonCurrent[9] = -1;
    displayAreaButtonCurrent[10] = -1;
    // gr_DrawButtons(false);
    gr_RenderMapView(false);
    // gr_RenderPlayArea2(false);
    gxoffset = xOffset;
    gyoffset = yOffset;
    // fl_UpdateFloater(kMainFloater);
    // gr_RenderPlayArea3();
    gr_RenderPlayArea(xOffset, yOffset, false);

    tb_SetRect(&s, 0, 0, 800, 600);
    r = s;
    tb_OffsetRect(&r, horizontalOffset, verticalOffset);
    tb_CopyBitmap(osBMP, tbWindow, &s, &r, false);

    tb_SetForeColor(tbWindow, 0, 0, 0);

    tb_SetRect(&b, 0, 0, screenBounds.right, r.top - 1);
    tb_PaintRect(tbWindow, &b);

    tb_SetRect(&b, 0, r.bottom + 1, screenBounds.right, screenBounds.bottom);
    tb_PaintRect(tbWindow, &b);

    tb_SetRect(&b, 0, 0, r.left - 1, screenBounds.bottom);
    tb_PaintRect(tbWindow, &b);

    tb_SetRect(&b, r.right + 1, 0, screenBounds.right, screenBounds.bottom);
    tb_PaintRect(tbWindow, &b);

#endif
}

// ----------------------------------------------------------------- //
void MyMenuEvent(int theMenu, int theMenuItem)
// ----------------------------------------------------------------- //

{

    // Not used
}

static int cm_FilterPasteTextForChat(const char *source, char *filtered, int filteredCapacity)
{
    int sourceIndex = 0;
    int filteredLength = 0;

    if (source == NULL || filtered == NULL || filteredCapacity <= 0)
    {
        return 0;
    }

    while (source[sourceIndex] != '\0' && filteredLength < (filteredCapacity - 1))
    {
        unsigned char current = (unsigned char)source[sourceIndex++];

        // Preserve readable chat flow by flattening line breaks/tab stops into spaces.
        if (current == '\r' || current == '\n' || current == '\t')
        {
            current = ' ';
        }

        if (current < 0x20 || current > 0x7E)
        {
            continue;
        }

        filtered[filteredLength++] = (char)current;
    }

    filtered[filteredLength] = '\0';
    return filteredLength;
}

void cm_PasteText(const char *text)
{
#ifndef _SERVERONLY
    char filtered[kStringLength];
    char merged[kStringLength];
    int currentLength;
    int filteredLength;
    int available;
    int copied;
    int i;

    if (text == NULL || text[0] == '\0')
    {
        return;
    }

    if (enteringText == false)
    {
        return;
    }

    filteredLength = cm_FilterPasteTextForChat(text, filtered, kStringLength);
    if (filteredLength <= 0)
    {
        return;
    }

    currentLength = (int)strlen(playerText);
    if (insertionPoint < 0)
    {
        insertionPoint = 0;
    }
    else if (insertionPoint > currentLength)
    {
        insertionPoint = currentLength;
    }

    available = (kStringLength - 1) - currentLength;
    if (available <= 0)
    {
        tb_Beep(0);
        return;
    }

    copied = filteredLength;
    if (copied > available)
    {
        copied = available;
    }

    for (i = 0; i < insertionPoint; i++)
    {
        merged[i] = playerText[i];
    }

    for (i = 0; i < copied; i++)
    {
        merged[insertionPoint + i] = filtered[i];
    }

    for (i = insertionPoint; i <= currentLength; i++)
    {
        merged[copied + i] = playerText[i];
    }

    strcpy(playerText, merged);
    insertionPoint += copied;
    gr_RenderTextLine();

    if (copied < filteredLength)
    {
        tb_Beep(0);
    }
#else
    (void)text;
#endif
}

// ----------------------------------------------------------------- //
void KeyDownEvent(char key, TBoolean repeatKey, UInt16 keyCode)
// ----------------------------------------------------------------- //

{
#ifndef _SERVERONLY
    int i;
    char temp[kStringLength];

    // If not online, handle the online screen
    if (onLine == false)
    {
        if (enteringText == true)
        {
            enteringText = false;
        }

        sp_SplashKeyDownEvent(key);

        return;
    }

    // Check if the current dialog is currently in use
    if (currentDialog != 0)
    {
        return;
    }

    // Move with keypad control
    if (keyPadControl && ((keyCode > 82 && keyCode < 90) || (keyCode > 90 && keyCode < 93)))
    {
        return;
    }

    // Handle hotkey use
    if (plh_HandleHotkeyPressed((int)keyCode, useHotkeys, enteringText))
    {
        return;
    }

    // If entering text
    if (enteringText == true)
    {
        // Mode 1:
        // only f1-f15 can be used, together with modifier keys
        // you can type by default
        // hitting enter will send the message
        // Left arrow key - accept both legacy char-code and Mac key code
        if ((keyCode == ArrowLeftKey) || (key == '\34'))
        {
            insertionPoint--;

            if (insertionPoint < 0)
                insertionPoint = 0;

            gr_RenderTextLine();
            return;
        }

        // Right arrow key - accept both legacy char-code and Mac key code
        if ((keyCode == ArrowRightKey) || (key == '\35'))
        {
            insertionPoint++;

            if (insertionPoint > strlen(playerText))
                insertionPoint = (int)strlen(playerText);

            gr_RenderTextLine();
            return;
        }

        // Home key
        if (keyCode == HomeKey)
        {
            insertionPoint = 0;
            gr_RenderTextLine();
            return;
        }

        // End key
        if (keyCode == EndKey)
        {
            insertionPoint = (int)strlen(playerText);
            gr_RenderTextLine();
            return;
        }

        // Keypad clear
        if ((int)keyCode == 71)
        {
            strcpy(playerText, "");
            gr_RenderTextLine();
            return;
        }

        // Escape
        if ((int)key == 27)
        {
            targetMode = kNoTarget;
            ClearPlayerAction();
            return;
        }

        // Backspace (delete text entry)
        if ((int)key == 8)
        {
            if (strlen(playerText) > 0)
            {
                if (insertionPoint == strlen(playerText))
                {
                    playerText[strlen(playerText) - 1] = '\0';
                    insertionPoint--;

                    if (insertionPoint < 0)
                        insertionPoint = 0;
                }
                else
                {
                    insertionPoint--;

                    if (insertionPoint < 0)
                        insertionPoint = 0;

                    // if (insertionPoint>0)
                    for (i = insertionPoint; i < strlen(playerText); i++)
                        playerText[i] = playerText[i + 1];

                    // insertionPoint--;
                    // if (insertionPoint<0) insertionPoint=0;
                }

                // playerText[strlen(playerText)-1]='\0';
                // insertionPoint--;
                // if (insertionPoint<0) insertionPoint=0;
            }

            gr_RenderTextLine();

            return;
        }

        // Hit enter
        if (((int)key == 13) || ((int)key == 3))
        {
            // Empty enter exits chat mode; enter with text submits and keeps chat mode active.
            if (playerText[0] == '\0')
            {
                enteringText = false;
                gr_RenderTextLine();
                return;
            }

            // If the message starts with '/', it means it's a command and should be parsed
            if ((playerText[0] == '/') || (playerAction != 0))
            {
                ParseInputString();
                return;
            }

            // Otherwise, it's a message
            if (strcmp(playerText, "") != 0)
            {
                nw_SendTextToHost(playerText);
            }

            // Clear player text
            strcpy(playerText, "");
            gr_RenderTextLine();
            return;
        }

        // Only printable ASCII characters should mutate chat input.
        // Control/navigation keys are handled above via keyCode-specific branches.
        if (((unsigned char)key < 0x20) || ((unsigned char)key > 0x7E))
        {
            return;
        }

        // Verify length of input string
        if (strlen(playerText) >= (kStringLength - 1))
        {
            tb_Beep(0);
            return;
        }

        // Copy to temp
        for (i = 0; i < insertionPoint; i++)
        {
            temp[i] = playerText[i];
        }

        // Add key input
        temp[insertionPoint] = key;
        temp[insertionPoint + 1] = '\0';

        // Repair input
        for (i = insertionPoint; i < strlen(playerText); i++)
        {
            temp[i + 1] = playerText[i];
            temp[i + 2] = '\0';
        }

        // Set text & render
        insertionPoint++;
        strcpy(playerText, temp);
        gr_RenderTextLine();
    }

    // Mode 2: only hotkeys, no typing allowed
    else
    {
        // Hit enter to activate text-entry mode
        if (((int)key == 13 || (int)key == 3) && enteringText == false)
        {
            enteringText = true;
            gr_RenderTextLine();
            return;
        }

        // Slash-to-command shortcut: when chat is inactive, pressing '/'
        // should enter chat mode and seed the command prefix immediately.
        if ((key == '/') && (enteringText == false))
        {
            enteringText = true;
            insertionPoint = (int)strlen(playerText);
            cm_PasteText("/");
            return;
        }

        gr_RenderTextLine();
    }
#endif
}
#ifndef _SERVERONLY
// ----------------------------------------------------------------- //
void checkHitCreature(TPoint pt, int theSkill, char failMessage[kStringLength]) //[100])
// ----------------------------------------------------------------- //

{
    int i;
    int slot;
    int hits;

    if (!tb_PointInRect(pt, &playScreenRect))
    {
        return;
    }

    hits = 0;

    for (i = (kMaxScreenElements - 1); i >= 0; i--)
        if (creatureID[i] != 0)
            if (clickCreatureRect[i].right != 0) // 11/3
                if (tb_PointInRect(pt, &clickCreatureRect[i]))
                    hits++;

    if (hits > 0)
        for (i = (kMaxScreenElements - 1); i >= 0; i--)
            if (creatureID[i] != 0)
                if (clickCreatureRect[i].right != 0) // 11/3
                    if (tb_PointInRect(pt, &clickCreatureRect[i]))
                        if ((gr_ClickedOnCreatureRegion(pt, i)) || (hits == 1))
                        {
                            if (theSkill == kGiveTarget)
                            {
                                if (i != 90)
                                {
                                    if (targetSlot == 0)
                                        nw_SendGiveGold(i, targetCount);
                                    else
                                    {
                                        // nw_SendItemTransferMessage(i, targetSlot, targetCount);
                                        nw_SendItemTransferMessage(creatureID[i], targetSlot, targetCount);
                                    }
                                }

                                playerAction = 0;

                                targetMode = kNoTarget;
                                targetSlot = 0;
                                targetCount = 0;
                                strcpy(playerText, "");
                                return;
                            }

                            //------- healing ... dec bandage ----------
                            else if (theSkill == kHealing)
                            {
                                slot = in_PlayerHas(kBandage);

                                if (slot > 0)
                                {
                                    // nw_SendTargetMessage(i,theSkill);
                                    nw_SendTargetMessage(creatureID[i], theSkill);
                                    nw_SendDeleteFromInventorySlot(slot);

                                    if (localInventory[slot].itemCount > 0)
                                        localInventory[slot].itemCount--;

                                    if (localInventory[slot].itemCount == 0)
                                        localInventory[slot].itemID = 0;

                                    gr_RenderPlayerDisplay(true);
                                }
                                else
                                {
                                    targetMode = kNoTarget;
                                    targetSlot = 0;
                                    targetCount = 0;
                                }
                            }

                            //------- res spell  ----------
                            else if (theSkill == kResurrectTarget)
                            {
                                if (i != 90)
                                    nw_SendTargetMessage(creatureID[i], kResurrectTarget);

                                // nw_SendTargetMessage(i,kResurrectTarget);
                                targetMode = kNoTarget;

                                targetSlot = 0;

                                targetCount = 0;
                            }

                            //------- lightning bolt spell  ----------
                            else if (theSkill == kLightningBoltTarget)
                            {
                                if (i != 90)
                                    nw_SendTargetMessage(creatureID[i], kLightningBoltTarget);

                                // nw_SendTargetMessage(i,kLightningBoltTarget);
                                targetMode = kNoTarget;

                                targetSlot = 0;

                                targetCount = 0;
                            }

                            //---------- smite spell --------------
                            else if (theSkill == kSmiteTarget)
                            {
                                if (i != 90)
                                    nw_SendTargetMessage(creatureID[i], kSmiteTarget);

                                targetMode = kNoTarget;
                                targetSlot = 0;
                            }

                            //--------- pacify spell ------------
                            else if (theSkill == kPacifyTarget)
                            {
                                if (i != 90)
                                    nw_SendTargetMessage(creatureID[i], kPacifyTarget);

                                targetMode = kNoTarget;
                                targetSlot = 0;
                                targetCount = 0;
                            }

                            //------- lesser l spell  ----------
                            else if (theSkill == kLesserHealTarget)
                            {
                                // nw_SendTargetMessage(i,kLesserHealTarget);
                                nw_SendTargetMessage(creatureID[i], kLesserHealTarget);
                                targetMode = kNoTarget;
                                targetSlot = 0;
                                targetCount = 0;
                            }

                            //------- greater heal spell  ----------
                            else if (theSkill == kGreaterHealTarget)
                            {
                                // nw_SendTargetMessage(i,kGreaterHealTarget);
                                nw_SendTargetMessage(creatureID[i], kGreaterHealTarget);
                                targetMode = kNoTarget;
                                targetSlot = 0;
                                targetCount = 0;
                            }

                            //------- remove curse spell  ----------
                            else if (theSkill == kRemoveCurseTarget)
                            {
                                nw_SendTargetMessage(creatureID[i], kRemoveCurseTarget);
                                targetMode = kNoTarget;
                                targetSlot = 0;
                                targetCount = 0;
                            }

                            //------- full heal spell  ----------
                            else if (theSkill == kFullHealTarget)
                            {
                                // nw_SendTargetMessage(i,kFullHealTarget);
                                nw_SendTargetMessage(creatureID[i], kFullHealTarget);
                                targetMode = kNoTarget;
                                targetSlot = 0;
                                targetCount = 0;
                            }

                            //------- poison spell  ----------
                            else if (theSkill == kPoisonTarget)
                            {
                                // nw_SendTargetMessage(i,kPoisonTarget);
                                nw_SendTargetMessage(creatureID[i], kPoisonTarget);
                                targetMode = kNoTarget;
                                targetSlot = 0;
                                targetCount = 0;
                            }

                            //------- reflective armor spell  ----------
                            else if (theSkill == kReflectiveArmorTarget)
                            {
                                // nw_SendTargetMessage(i,kReflectiveArmorTarget);
                                nw_SendTargetMessage(creatureID[i], kReflectiveArmorTarget);
                                targetMode = kNoTarget;
                                targetSlot = 0;
                                targetCount = 0;
                            }

                            //------- drain mana spell  ----------
                            else if (theSkill == kDrainManaTarget)
                            {
                                // nw_SendTargetMessage(i,kDrainManaTarget);
                                nw_SendTargetMessage(creatureID[i], kDrainManaTarget);
                                targetMode = kNoTarget;
                                targetSlot = 0;
                                targetCount = 0;
                            }

                            //------- disorientation spell  ----------
                            else if (theSkill == kDisorientationTarget)
                            {
                                // nw_SendTargetMessage(i,kDisorientationTarget);
                                nw_SendTargetMessage(creatureID[i], kDisorientationTarget);
                                targetMode = kNoTarget;
                                targetSlot = 0;
                                targetCount = 0;
                            }

                            //------- magic reflection spell  ----------
                            else if (theSkill == kMagicReflectionTarget)
                            {
                                // nw_SendTargetMessage(i,kMagicReflectionTarget);
                                nw_SendTargetMessage(creatureID[i], kMagicReflectionTarget);
                                targetMode = kNoTarget;
                                targetSlot = 0;
                                targetCount = 0;
                            }

                            //------- paralyze spell  ----------
                            else if (theSkill == kParalyzeTarget)
                            {
                                // nw_SendTargetMessage(i,kParalyzeTarget);
                                nw_SendTargetMessage(creatureID[i], kParalyzeTarget);
                                targetMode = kNoTarget;
                                targetSlot = 0;
                                targetCount = 0;
                            }

                            //------- clumsy spell  ----------
                            else if (theSkill == kClumsySpellTarget)
                            {
                                // nw_SendTargetMessage(i,kClumsySpellTarget);
                                nw_SendTargetMessage(creatureID[i], kClumsySpellTarget);
                                targetMode = kNoTarget;
                                targetSlot = 0;
                                targetCount = 0;
                            }

                            //------- agility spell  ----------
                            else if (theSkill == kAgilitySpellTarget)
                            {
                                // nw_SendTargetMessage(i,kAgilitySpellTarget);
                                nw_SendTargetMessage(creatureID[i], kAgilitySpellTarget);
                                targetMode = kNoTarget;
                                targetSlot = 0;
                                targetCount = 0;
                            }

                            //------- weaken spell  ----------
                            else if (theSkill == kWeakenSpellTarget)
                            {
                                // nw_SendTargetMessage(i,kWeakenSpellTarget);
                                nw_SendTargetMessage(creatureID[i], kWeakenSpellTarget);
                                targetMode = kNoTarget;
                                targetSlot = 0;
                                targetCount = 0;
                            }

                            //------- strength spell  ----------
                            else if (theSkill == kStrengthSpellTarget)
                            {
                                // nw_SendTargetMessage(i,kStrengthSpellTarget);
                                nw_SendTargetMessage(creatureID[i], kStrengthSpellTarget);
                                targetMode = kNoTarget;
                                targetSlot = 0;
                                targetCount = 0;
                            }

                            //------- simple mind spell  ----------
                            else if (theSkill == kSimpleMindSpellTarget)
                            {
                                // nw_SendTargetMessage(i,kSimpleMindSpellTarget);
                                nw_SendTargetMessage(creatureID[i], kSimpleMindSpellTarget);
                                targetMode = kNoTarget;
                                targetSlot = 0;
                                targetCount = 0;
                            }

                            //------- elevate mind spell  ----------
                            else if (theSkill == kElevateMindTarget)
                            {
                                // nw_SendTargetMessage(i,kElevateMindTarget);
                                nw_SendTargetMessage(creatureID[i], kElevateMindTarget);
                                targetMode = kNoTarget;
                                targetSlot = 0;
                                targetCount = 0;
                            }

                            //------- fireball spell  ----------
                            else if (theSkill == kFireballTarget)
                            {
                                nw_SendTargetMessage(creatureID[i], kFireballTarget);
                                targetMode = kNoTarget;
                                targetSlot = 0;
                                targetCount = 0;
                            }

                            //------- fireblast spell  ----------
                            else if (theSkill == kFireblastTarget)
                            {
                                nw_SendTargetMessage(creatureID[i], kFireblastTarget);
                                targetMode = kNoTarget;
                                targetSlot = 0;
                                targetCount = 0;
                            }

                            //------- fireblast2 spell  ----------
                            else if (theSkill == kMagicMissileTarget)
                            {
                                nw_SendTargetMessage(creatureID[i], kMagicMissileTarget);
                                targetMode = kNoTarget;
                                targetSlot = 0;
                                targetCount = 0;
                            }

                            //------- fireblast3 spell  ----------
                            else if (theSkill == kFireblast3Target)
                            {
                                nw_SendTargetMessage(creatureID[i], kFireblast3Target);
                                targetMode = kNoTarget;
                                targetSlot = 0;
                                targetCount = 0;
                            }

                            //------- fireblast4 spell  ----------
                            else if (theSkill == kFireblast4Target)
                            {
                                nw_SendTargetMessage(creatureID[i], kFireblast4Target);
                                targetMode = kNoTarget;
                                targetSlot = 0;
                                targetCount = 0;
                            }

                            //------- fireblast5 spell  ----------
                            else if (theSkill == kFireblast5Target)
                            {
                                nw_SendTargetMessage(creatureID[i], kFireblast5Target);
                                targetMode = kNoTarget;
                                targetSlot = 0;
                                targetCount = 0;
                            }

                            //------- lesser cure spell  ----------
                            else if (theSkill == kLesserDetoxifyTarget)
                            {
                                // nw_SendTargetMessage(i,kLesserDetoxifyTarget);
                                nw_SendTargetMessage(creatureID[i], kLesserDetoxifyTarget);
                                targetMode = kNoTarget;
                                targetSlot = 0;
                                targetCount = 0;
                            }

                            //------- greater cure spell  ----------
                            else if (theSkill == kGreaterDetoxifyTarget)
                            {
                                // nw_SendTargetMessage(i,kGreaterDetoxifyTarget);
                                nw_SendTargetMessage(creatureID[i], kGreaterDetoxifyTarget);
                                targetMode = kNoTarget;
                                targetSlot = 0;
                                targetCount = 0;
                            }

                            //------- full cure spell  ----------
                            else if (theSkill == kFullDetoxifyTarget)
                            {
                                // nw_SendTargetMessage(i,kFullDetoxifyTarget);
                                nw_SendTargetMessage(creatureID[i], kFullDetoxifyTarget);
                                targetMode = kNoTarget;
                                targetSlot = 0;
                                targetCount = 0;
                            }

                            //------- explosion spell  ----------
                            else if (theSkill == kExplosionTarget)
                            {
                                // nw_SendTargetMessage(i,kExplosionTarget);
                                nw_SendTargetMessage(creatureID[i], kExplosionTarget);
                                targetMode = kNoTarget;
                                targetSlot = 0;
                                targetCount = 0;
                            }

                            //------- invisibility spell  ----------
                            else if (theSkill == kInvisibilityTarget)
                            {
                                // nw_SendTargetMessage(i,kInvisibilityTarget);
                                nw_SendTargetMessage(creatureID[i], kInvisibilityTarget);
                                targetMode = kNoTarget;
                                targetSlot = 0;
                                targetCount = 0;
                            }

                            //------- opportunity spell  ----------
                            else if (theSkill == kOpportunityTarget)
                            {
                                // nw_SendTargetMessage(i,kInvisibilityTarget);
                                nw_SendTargetMessage(creatureID[i], kOpportunityTarget);
                                targetMode = kNoTarget;
                                targetSlot = 0;
                                targetCount = 0;
                            }

                            //------- night vision spell  ----------
                            else if (theSkill == kNightVisionTarget)
                            {
                                // nw_SendTargetMessage(i,kNightVisionTarget);
                                nw_SendTargetMessage(creatureID[i], kNightVisionTarget);
                                targetMode = kNoTarget;
                                targetSlot = 0;
                                targetCount = 0;
                            }

                            //------- attacking  ----------
                            else if (theSkill == kAttackTarget)
                            {
                                // if (i!=90)
                                // nw_SendTargetMessage(i,kAttackTarget);
                                nw_SendTargetMessage(creatureID[i], kAttackTarget);
                            }
                            else
                            {
                                nw_SendTargetMessage(creatureID[i], theSkill);
                            } //-------------------------------------

                            // nw_SendTargetMessage(i,theSkill);
                            //-------------------------------------------

                            return;
                        }

    if (theSkill == kAttackTarget)
        return;

    gr_AddText(failMessage, false, true);

    // Targeting failed; reset to neutral arrow immediately with targetMode reset.
    tb_SetCursor(kPointerCursor);

    playerAction = 0;

    targetMode = kNoTarget;
    targetSlot = 0;
    targetCount = 0;

    return;
}

// ----------------------------------------------------------------- //
TBoolean DoButton(TPoint pt, TRect r, int active, int pressed, TBoolean reversed, TBoolean sticky, int theButton)
// ----------------------------------------------------------------- //

{
    return DoFloaterButton(tbWindow, pt, r, active, pressed, reversed, sticky, theButton, false);
}
#endif
#ifndef _SERVERONLY
// ----------------------------------------------------------------- //
void chooseMakeCategory(int category)
// ----------------------------------------------------------------- //

{

    if (currentSkillDisplay == kTailoringLeatherworking)
    {
        // currentInfoDisplay=kMakeDisplay;
        gr_OpenFloatingWindow(tbMakeWindow);
        // ShowWindow(makeWindow);
        // SelectWindow(makeWindow);
        // UpdateEvent(tbMakeWindow);
        windowVisible[kMakeWindow] = true;

        if (category == 1)
            gr_RenderMakeListWindow(currentSkillDisplay, kShirtType);

        if (category == 2)
            gr_RenderMakeListWindow(currentSkillDisplay, kPantsType);

        if (category == 3)
            gr_RenderMakeListWindow(currentSkillDisplay, kRobeType);

        if (category == 4)
            gr_RenderMakeListWindow(currentSkillDisplay, kLeatherArmorType);

        if (category == 5)
            gr_RenderMakeListWindow(currentSkillDisplay, kWizardHatType);
        // Dave
        if (category == 6)
            gr_RenderMakeListWindow(currentSkillDisplay, kJesterHatType);

        if (category == 7)
            gr_RenderMakeListWindow(currentSkillDisplay, kMagicRobeType);

        if (category == 8)
            gr_RenderMakeListWindow(currentSkillDisplay, kMiscTailorType);

        // if (category==5) gr_RenderMakeList(true, currentSkillDisplay, kBootsType);
        // if (category==6) gr_RenderMakeList(true, currentSkillDisplay, kWaistType);
    }
    else if (currentSkillDisplay == kEnchanting)
    {
        gr_OpenFloatingWindow(tbMakeWindow);
        windowVisible[kMakeWindow] = true;

        if (category == 1)
            gr_RenderMakeListWindow(currentSkillDisplay, kEtheriteType);

        if (category == 2)
            gr_RenderMakeListWindow(currentSkillDisplay, kInfusedCrystalType);

        if (category == 3)
            gr_RenderMakeListWindow(currentSkillDisplay, kLesserRingType);

        if (category == 4)
            gr_RenderMakeListWindow(currentSkillDisplay, kCharmType);

        if (category == 5)
            gr_RenderMakeListWindow(currentSkillDisplay, kMiscType);
        // Dave
        if (category == 6)
            gr_RenderMakeListWindow(currentSkillDisplay, kOrbType);
    }
    else if (currentSkillDisplay == kBlacksmithing)
    {
        gr_OpenFloatingWindow(tbMakeWindow);
        windowVisible[kMakeWindow] = true;

        if (category == 1)
            gr_RenderMakeListWindow(currentSkillDisplay, kArmorType);

        if (category == 2)
            gr_RenderMakeListWindow(currentSkillDisplay, kAnyWeaponType);

        if (category == 3)
            gr_RenderMakeListWindow(currentSkillDisplay, kMagicWeaponType);

        if (category == 4)
            gr_RenderMakeListWindow(currentSkillDisplay, kMiscType);
        // Dave
        if (category == 5)
            gr_RenderMakeListWindow(currentSkillDisplay, kToolType);
        // if (category==5) gr_RenderMakeListWindow(currentSkillDisplay, kLumberjackToolType, kMiningToolType, kSewingToolType, kTinkerToolType, kWoodToolType, kBlacksmithToolType);
        /*if (category==5)  gr_RenderMakeListWindow(currentSkillDisplay, kLumberjackToolType);
            gr_RenderMakeListWindow(currentSkillDisplay, kMiningToolType);
            gr_RenderMakeListWindow(currentSkillDisplay, kSewingToolType);
            gr_RenderMakeListWindow(currentSkillDisplay, kTinkerToolType);
            gr_RenderMakeListWindow(currentSkillDisplay, kWoodToolType);
            gr_RenderMakeListWindow(currentSkillDisplay, kBlacksmithToolType);
        */
    }
}

#endif
#ifndef _SERVERONLY
// ----------------------------------------------------------------- //
void cm_MoveInsertionPoint(int x)
// ----------------------------------------------------------------- //

{
    int i;
    char theText1[kStringLength];
    char theText2[kStringLength];

    tb_SetFont(textLineBMP, kFontIDGeneva);
    tb_SetFontSize(textLineBMP, 10);
    tb_SetFontStyle(textLineBMP, tb_Bold);

    if (strcmp(playerText, "") == 0)
    {
        insertionPoint = 0;
        return;
    }

    x = x + 2;

    theText1[0] = playerText[0];
    theText1[1] = '\0';

    if (x < tb_StringWidth(textLineBMP, theText1))
    {
        insertionPoint = 0;
        return;
    }

    if (x > tb_StringWidth(textLineBMP, playerText))
    {
        insertionPoint = (int)strlen(playerText);
        return;
    }

    strcpy(theText1, "");

    strcpy(theText2, "");

    for (i = 0; i < strlen(playerText); i++)
    {
        theText1[i] = playerText[i];
        theText1[i + 1] = '\0';

        theText2[i] = playerText[i];
        theText2[i + 1] = playerText[i + 1];
        theText2[i + 2] = '\0';

        if ((tb_StringWidth(textLineBMP, theText1) < x) && (tb_StringWidth(textLineBMP, theText2) > x))
        {
            insertionPoint = i + 1;
            return;
        }
    }
}
#endif
// ----------------------------------------------------------------- //
void MouseDownEvent(int theWindow, TPoint pt)
// ----------------------------------------------------------------- //

{
#ifdef _SERVERONLY
    if (theWindow == tbWindow)
        gr_HandleServerFilesClick(pt);
#endif
#ifndef _SERVERONLY

    int i;
    // TRect                            r;
    // TPoint                       mpt;
    int line = 0;
    // int                              canAdd;
    // UInt32                       canAddGold;
    // UInt32                       goldTotal;
    // int                              gold1;
    // int                              gold2;
    int minDist;
    int tempDist;
    int foundIndex;
    int centerX;
    int centerY;
    // TBoolean          targeting;
    // TBoolean          sticky;

    //---------------------------------------------------- not online

    if (onLine == false)
    {
        // Splash controls live on the dedicated logon window. Routing offline
        // clicks from other windows through splash hit-testing can trigger unintended
        // actions such as Quit.
        if (theWindow == tbLogOnWindow)
            sp_SplashMouseDownEvent(theWindow, pt);
        return;
    }

    // if (currentInfoDisplay==kChatDisplay)
    // {
    // if (gr_CheckMouseOnUpButton(pt))              tb_Idle();
    // else if (gr_CheckMouseOnDownButton(pt))       tb_Idle();
    // else if (gr_DragThumb(pt))                    tb_Idle();
    // else if (gr_CheckMouseOnPageUpButton(pt))     tb_Idle();
    // else if (gr_CheckMouseOnPageDownButton(pt))   tb_Idle();
    // }
    //----------------------------------------------------
    if (enteringText == true && !tb_PointInRect(pt, &textLineScreenRect))
    {
        enteringText = false;
        gr_RenderTextLine();
    }

    if (tb_PointInRect(pt, &textLineScreenRect))
    {
        enteringText = true;

        // tb_Beep(0);
        cm_MoveInsertionPoint(pt.h);
        gr_RenderTextLine();
        return;
    }

    if ((tb_PointInRect(pt, &playScreenRect)) && (pathFind == false))
    {
        CheckKeys(true, 0);
    }

    if (targetMode == kNoTarget)
        if ((pathFind) && (tb_PointInRect(pt, &playScreenRect)))
            if (!tb_IsKeyDown(OptionKey))
            {
                minDist = 1000;
                foundIndex = -1;

                for (i = 0; i < kMaxScreenElements; i++)
                    if (tb_PointInRect(pt, &destScreenRect[i]))
                    {
                        centerX = destScreenRect[i].left + ((destScreenRect[i].right - destScreenRect[i].left) / 2);
                        centerY = destScreenRect[i].top + ((destScreenRect[i].bottom - destScreenRect[i].top) / 2);
                        tempDist = fabs(centerX - pt.h) + fabs(centerY - pt.v);

                        if (tempDist < minDist)
                        {
                            minDist = tempDist;
                            foundIndex = i;
                        }
                    }

                if (foundIndex != -1)
                {
                    nw_SendPathMessage(mapToScreenRow[foundIndex] + playerRow, mapToScreenCol[foundIndex] + playerCol);
                    nextPathTime = TickCount() + 60; // version 0.1.2
                    return;
                }
            }

    //--------------------------------------------------------------------------
    if (targetMode == kNoTarget)
        if (tb_IsKeyDown(OptionKey))
        {
            checkHitCreature(pt, kAttackTarget, (char *)"");
            return;
        }

    // if (!tb_IsKeyDown(OptionKey))
    {

        // if (targetMode==kCreatureTarget) // target creature  -------------------------------------------------- // beta .. take out
        // {
        // if (!tb_PointInRect(pt, &playScreenRect))
        // return;
        // for (i=251;i>=0;i--)
        // if (tb_PointInRect(pt, &clickCreatureRect[i]))
        // {
        // nw_SendTargetMessage(i,0);
        // return;
        // }
        // }
        //
        // else

        if (targetMode == kJailTarget) // id    --------------------------------------------------
        {
            checkHitCreature(pt, kJailTarget, (char *)"");
            return;
        }
        else if (targetMode == kMuteTarget) // id   --------------------------------------------------
        {
            checkHitCreature(pt, kMuteTarget, (char *)"");
            return;
        }
        else if (targetMode == kNPCITarget) // id   --------------------------------------------------
        {
            checkHitCreature(pt, kNPCITarget, (char *)"");
            return;
        }
        else if (targetMode == kCreatureInfoTarget) // id
        {
            checkHitCreature(pt, kCreatureInfoTarget, (char *)"");
            return;
        }
        else if (targetMode == kSkillsTarget) // id --------------------------------------------------
        {
            checkHitCreature(pt, kSkillsTarget, (char *)"");
            return;
        }
        else if (targetMode == kMsayTarget) // id   --------------------------------------------------
        {
            checkHitCreature(pt, kMsayTarget, (char *)"");
            return;
        }
        else if (targetMode == kMakeEvilTarget) // id   --------------------------------------------------
        {
            checkHitCreature(pt, kMakeEvilTarget, (char *)"");
            return;
        }
        else if (targetMode == kMakeGoodTarget) // id   --------------------------------------------------
        {
            checkHitCreature(pt, kMakeGoodTarget, (char *)"");
            return;
        }
        else if (targetMode == kMakeNeutralTarget) // id    --------------------------------------------------
        {
            checkHitCreature(pt, kMakeNeutralTarget, (char *)"");
            return;
        }
        else if (targetMode == kKillTarget) // id   --------------------------------------------------
        {
            checkHitCreature(pt, kKillTarget, (char *)"");
            return;
        }
        else if (targetMode == kUnmuteTarget) // id --------------------------------------------------
        {
            checkHitCreature(pt, kUnmuteTarget, (char *)"");
            return;
        }
        else if (targetMode == kPitTarget) // id    --------------------------------------------------
        {
            checkHitCreature(pt, kPitTarget, (char *)"");
            return;
        }
        else if (targetMode == kKickTarget) // id   --------------------------------------------------
        {
            checkHitCreature(pt, kKickTarget, (char *)"");
            return;
        }
        else if (targetMode == kBanTarget) // id    --------------------------------------------------
        {
            checkHitCreature(pt, kBanTarget, (char *)"");
            return;
        }
        else if (targetMode == kBanishTarget) // id --------------------------------------------------
        {
            checkHitCreature(pt, kBanishTarget, (char *)"");
            return;
        }
        else if (targetMode == kAKATarget) // id    --------------------------------------------------
        {
            checkHitCreature(pt, kAKATarget, (char *)"");
            return;
        }
        else if (targetMode == kIPTarget) // ip --------------------------------------------------
        {
            checkHitCreature(pt, kIPTarget, (char *)"");
            return;
        }
        else if (targetMode == kNoGainTarget) // id --------------------------------------------------  // mod 8/4
        {
            checkHitCreature(pt, kNoGainTarget, (char *)"");
            return;
        }
        else if (targetMode == kGainTarget) // id   --------------------------------------------------  // mod 8/4
        {
            checkHitCreature(pt, kGainTarget, (char *)"");
            return;
        }
        else if (targetMode == kResTarget) // id    --------------------------------------------------
        {
            checkHitCreature(pt, kResTarget, (char *)"");
            return;
        }
        else if (targetMode == kDressupTarget) // id    --------------------------------------------------
        {
            checkHitCreature(pt, kDressupTarget, (char *)"");
            return;
        }
        else if (targetMode == kSkinToneTarget) // id   --------------------------------------------------
        {
            checkHitCreature(pt, kSkinToneTarget, (char *)"");
            return;
        }
        else if (targetMode == kResetTarget) // id  --------------------------------------------------
        {
            checkHitCreature(pt, kResetTarget, (char *)"");
            return;
        }
        else if (targetMode == kHomeTarget) // id   --------------------------------------------------
        {
            checkHitCreature(pt, kHomeTarget, (char *)"");
            return;
        }
        else if (targetMode == kActivateTarget) // id   --------------------------------------------------
        {
            checkHitCreature(pt, kActivateTarget, (char *)"");
            return;
        }
        else if (targetMode == kDumpInvTarget) // id    --------------------------------------------------
        {
            checkHitCreature(pt, kDumpInvTarget, (char *)"");
            return;
        }
        else if (targetMode == kDumpBankTarget) // id   --------------------------------------------------
        {
            checkHitCreature(pt, kDumpBankTarget, (char *)"");
            return;
        }
        else if (targetMode == kClassTarget) // id  --------------------------------------------------
        {
            checkHitCreature(pt, kClassTarget, (char *)"");
            return;
        }
        else if (targetMode == kTameTarget) // id   --------------------------------------------------
        {
            checkHitCreature(pt, kTameTarget, (char *)"You must target a creature."); // to tame.");
            return;
        }
        else if (targetMode == kIDTarget) // id --------------------------------------------------
        {
            checkHitCreature(pt, kIDTarget, (char *)"You must target a creature."); // to identify.");
            return;
        }
        else if (targetMode == kLesserHealTarget) // lesser heal spell  --------------------------------------------------
        {
            checkHitCreature(pt, kLesserHealTarget, (char *)"You must target a creature."); // when casting a lesser heal spell.");
            return;
        }
        else if (targetMode == kNightVisionTarget) // night vision spell    --------------------------------------------------
        {
            checkHitCreature(pt, kNightVisionTarget, (char *)"You must target a creature."); // when casting a night vision spell.");
            return;
        }
        else if (targetMode == kInvisibilityTarget) // invisibility spell   --------------------------------------------------
        {
            checkHitCreature(pt, kInvisibilityTarget, (char *)"You must target a creature."); // when casting an invisibility spell.");
            return;
        }
        else if (targetMode == kOpportunityTarget) // opportunity spell --------------------------------------------------
        {
            checkHitCreature(pt, kOpportunityTarget, (char *)"You must target a creature."); // when casting an invisibility spell.");
            return;
        }
        else if (targetMode == kExplosionTarget) // greater cure spell  --------------------------------------------------
        {
            checkHitCreature(pt, kExplosionTarget, (char *)"You must target a creature."); // when casting an explosion spell.");
            return;
        }
        else if (targetMode == kGreaterDetoxifyTarget) // greater cure spell    --------------------------------------------------
        {
            checkHitCreature(pt, kGreaterDetoxifyTarget, (char *)"You must target a creature."); // when casting a greater detoxify spell.");
            return;
        }
        else if (targetMode == kFullDetoxifyTarget) // greater cure spell   --------------------------------------------------
        {
            checkHitCreature(pt, kFullDetoxifyTarget, (char *)"You must target a creature."); // when casting a full detoxify spell.");
            return;
        }
        else if (targetMode == kClumsySpellTarget) // clumsy spell  --------------------------------------------------
        {
            checkHitCreature(pt, kClumsySpellTarget, (char *)"You must target a creature."); // when casting a clumsy spell.");
            return;
        }
        else if (targetMode == kAgilitySpellTarget) // agility spell    --------------------------------------------------
        {
            checkHitCreature(pt, kAgilitySpellTarget, (char *)"You must target a creature."); // when casting an agility spell.");
            return;
        }
        else if (targetMode == kWeakenSpellTarget) // weaken spell  --------------------------------------------------
        {
            checkHitCreature(pt, kWeakenSpellTarget, (char *)"You must target a creature."); // when casting a weaken spell.");
            return;
        }
        else if (targetMode == kStrengthSpellTarget) // strength spell  --------------------------------------------------
        {
            checkHitCreature(pt, kStrengthSpellTarget, (char *)"You must target a creature."); // when casting a strength spell.");
            return;
        }
        else if (targetMode == kSimpleMindSpellTarget) // simple mind spell --------------------------------------------------
        {
            checkHitCreature(pt, kSimpleMindSpellTarget, (char *)"You must target a creature."); // when casting a simple mind spell.");
            return;
        }
        else if (targetMode == kElevateMindTarget) // elevate mind spell    --------------------------------------------------
        {
            checkHitCreature(pt, kElevateMindTarget, (char *)"You must target a creature."); // when casting an elevate mind spell.");
            return;
        }
        else if (targetMode == kFireballTarget) // fireball spell   --------------------------------------------------
        {
            checkHitCreature(pt, kFireballTarget, (char *)"You must target a creature."); // when casting an elevate mind spell.");
            return;
        }
        else if (targetMode == kFireblastTarget) // fireblast spell --------------------------------------------------
        {
            checkHitCreature(pt, kFireblastTarget, (char *)"You must target a creature."); // when casting an elevate mind spell.");
            return;
        }
        else if (targetMode == kMagicMissileTarget) // fireblast spell  --------------------------------------------------
        {
            checkHitCreature(pt, kMagicMissileTarget, (char *)"You must target a creature."); // when casting an elevate mind spell.");
            return;
        }
        else if (targetMode == kFireblast3Target) // fireblast spell    --------------------------------------------------
        {
            checkHitCreature(pt, kFireblast3Target, (char *)"You must target a creature."); // when casting an elevate mind spell.");
            return;
        }
        else if (targetMode == kFireblast4Target) // fireblast spell    --------------------------------------------------
        {
            checkHitCreature(pt, kFireblast4Target, (char *)"You must target a creature."); // when casting an elevate mind spell.");
            return;
        }
        else if (targetMode == kFireblast5Target) // fireblast spell    --------------------------------------------------
        {
            checkHitCreature(pt, kFireblast5Target, (char *)"You must target a creature."); // when casting an elevate mind spell.");
            return;
        }
        else if (targetMode == kLesserDetoxifyTarget) // lesser cure spell  --------------------------------------------------
        {
            checkHitCreature(pt, kLesserDetoxifyTarget, (char *)"You must target a creature."); // when casting a lesser detoxify spell.");
            return;
        }
        else if (targetMode == kDrainManaTarget) // paralyze spell  --------------------------------------------------
        {
            checkHitCreature(pt, kDrainManaTarget, (char *)"You must target a creature."); // when casting a drain mana spell.");
            return;
        }
        else if (targetMode == kDisorientationTarget) // disorientation spell   --------------------------------------------------
        {
            checkHitCreature(pt, kDisorientationTarget, (char *)"You must target a creature."); // when casting a disorientation spell.");
            return;
        }
        else if (targetMode == kMagicReflectionTarget) // magic reflection spell    --------------------------------------------------
        {
            checkHitCreature(pt, kMagicReflectionTarget, (char *)"You must target a creature."); // when casting a magic reflection spell.");
            return;
        }
        else if (targetMode == kParalyzeTarget) // paralyze spell   --------------------------------------------------
        {
            checkHitCreature(pt, kParalyzeTarget, (char *)"You must target a creature."); // when casting a paralyze spell.");
            return;
        }
        else if (targetMode == kPoisonTarget) // poison spell   --------------------------------------------------
        {
            checkHitCreature(pt, kPoisonTarget, (char *)"You must target a creature."); // when casting a poison spell.");
            return;
        }
        else if (targetMode == kReflectiveArmorTarget) // reflective armor spell    --------------------------------------------------
        {
            checkHitCreature(pt, kReflectiveArmorTarget, (char *)"You must target a creature."); // when casting a reflective armor spell.");
            return;
        }
        else if (targetMode == kGreaterHealTarget) // greater heal spell    --------------------------------------------------
        {
            checkHitCreature(pt, kGreaterHealTarget, (char *)"You must target a creature."); // when casting a greater heal spell.");
            return;
        }
        else if (targetMode == kRemoveCurseTarget) // remove curse spell    --------------------------------------------------
        {
            checkHitCreature(pt, kRemoveCurseTarget, (char *)"You must target a creature."); // when casting a remove curse spell.");
            return;
        }
        else if (targetMode == kFullHealTarget) // full heal spell  --------------------------------------------------
        {
            checkHitCreature(pt, kFullHealTarget, (char *)"You must target a creature."); // when casting a full heal spell.");
            return;
        }
        else if (targetMode == kResurrectTarget) // res spell   --------------------------------------------------
        {
            checkHitCreature(pt, kResurrectTarget, (char *)"You must target a ghost."); // when casting a resurrect spell.");
            return;
        }
        else if (targetMode == kLightningBoltTarget) // lightning bolt spell    --------------------------------------------------
        {
            checkHitCreature(pt, kLightningBoltTarget, (char *)"You must target a creature."); // when casting a lightning bolt spell.");
            return;
        }
        else if (targetMode == kSmiteTarget) // smite spell ----------------------------------------------------------------------
        {
            checkHitCreature(pt, kSmiteTarget, (char *)"You must target a creature."); // when casting smite spell.");
            return;
        }
        else if (targetMode == kPacifyTarget)
        {
            checkHitCreature(pt, kPacifyTarget, (char *)"You must target a creature."); // when casting pacify.");
            return;
        }
        else if (targetMode == kGiveTarget) // giving an item to a creature --------------------------------------------------
        {
            checkHitCreature(pt, kGiveTarget, (char *)"You must target a creature."); // when giving an item.");
            return;
        }
        else if (targetMode == kHealing) // healing target creature --------------------------------------------------
        {
            checkHitCreature(pt, kHealing, (char *)"You must target a creature."); // when using the healing skill.");
            return;
        }

        /*else if (targetMode==kStealth)    // thievery target creature --------------------------------------------------
            {
                //checkHitCreature(pt, kStealth, "You must target a creature when using the thievery skill.");
                return;
            }   */
        else if (targetMode == kAnatomy) // anatomy target creature --------------------------------------------------
        {
            checkHitCreature(pt, kAnatomy, (char *)"You must target a creature."); // when using the anatomy skill.");
            return;
        }

        else if (targetMode == kLumberjacking) // target tree   ------------------------------------------------------
        {
            if (!tb_PointInRect(pt, &playScreenRect))
                return;

            for (i = 251; i >= 0; i--)
                if (tb_PointInRect(pt, &clickTerrainRect[i]))
                {
                    if ((clickTerrainID[i] < 359) || (clickTerrainID[i] > 378)) // not a tree -------
                    {
                        tx_AddText(kMustTargetTreeMsg);
                        // Invalid lumberjack target cancels targeting and restores default cursor.
                        tb_SetCursor(kPointerCursor);

                        targetMode = kNoTarget;
                    }
                    else if (gr_DistanceFromPlayer(pt) > 80) // too far from tree ... pixel distance from tree ------
                    {
                        tx_AddText(kTooFarFromTreeMsg);
                        // Out-of-range lumberjack target cancels targeting and restores default cursor.
                        tb_SetCursor(kPointerCursor);

                        targetMode = kNoTarget;
                    }
                    else // ok ... chop tree ------
                    {
                        tx_AddText(kStartChoppingTreeMsg);
                        nw_SendTargetResourceMessage(mapToScreenRow[i] + playerRow, mapToScreenCol[i] + playerCol, kLumberjacking);

                        targetMode = kNoTarget;
                    }

                    return;
                }

            tx_AddText(kMustTargetTreeMsg); // clicked in play area, but not on object

            // Clicked no valid tree while in lumberjack mode; clear mode + cursor.
            tb_SetCursor(kPointerCursor);

            targetMode = kNoTarget;
        }

        else if (targetMode == kMining) // target rock  ------------------------------------------------------
        {
            if (!tb_PointInRect(pt, &playScreenRect))
                return;

            for (i = 251; i >= 0; i--)
                if (tb_PointInRect(pt, &clickTerrainRect[i]))
                {
                    if (clickTerrainID[i] < 386 || (clickTerrainID[i] < 536 && clickTerrainID[i] > 394) || (clickTerrainID[i] > 544)) // not a rock -------
                    {
                        tx_AddText(kMustTargetRockMsg);
                        // Invalid mining target cancels targeting and restores default cursor.
                        tb_SetCursor(kPointerCursor);

                        targetMode = kNoTarget;
                    }
                    else if (gr_DistanceFromPlayer(pt) > 80) // too far from rock ... pixel distance from rock ------
                    {
                        tx_AddText(kTooFarFromRockMsg);
                        // Out-of-range mining target cancels targeting and restores default cursor.
                        tb_SetCursor(kPointerCursor);

                        targetMode = kNoTarget;
                    }
                    else // ok ... mine for ore ------
                    {
                        tx_AddText(kStartMiningOreMsg);
                        nw_SendTargetResourceMessage(mapToScreenRow[i] + playerRow, mapToScreenCol[i] + playerCol, kMining);

                        targetMode = kNoTarget;
                    }

                    return;
                }

            tx_AddText(kMustTargetRockMsg);

            // Clicked no valid rock while in mining mode; clear mode + cursor.
            tb_SetCursor(kPointerCursor);

            targetMode = kNoTarget;
        }
        else if ((targetMode == kFireFieldTarget) || (targetMode == kTeleportTarget)) // Teleport & Fire Field Spell    ------------------------------------------------------
        {
            if (!tb_PointInRect(pt, &playScreenRect))
                return;

            // for (i=251;i>=0;i--)
            minDist = 1000;

            foundIndex = -1;

            for (i = 0; i < kMaxScreenElements; i++)
                if (tb_PointInRect(pt, &destScreenRect[i]))
                {
                    centerX = destScreenRect[i].left + ((destScreenRect[i].right - destScreenRect[i].left) / 2);
                    centerY = destScreenRect[i].top + ((destScreenRect[i].bottom - destScreenRect[i].top) / 2);
                    tempDist = fabs(centerX - pt.h) + fabs(centerY - pt.v);

                    if (tempDist < minDist)
                    {
                        minDist = tempDist;
                        foundIndex = i;
                    }
                }

            if (foundIndex != -1)
            {
                nw_SendTargetResourceMessage(mapToScreenRow[foundIndex] + playerRow, mapToScreenCol[foundIndex] + playerCol, targetMode);

                // targetMode=kAttackTarget;
                return;
            }
        }
        else //------------------------------------------------------------------------------------------------
        {
        }
    }

#endif
}
#ifndef _SERVERONLY
// ----------------------------------------------------------------- //
TBoolean DoFloaterButton(TBitmap bmp, TPoint pt, TRect r, int active, int pressed, TBoolean reversed, TBoolean sticky, int theButton, TBoolean use)
// ----------------------------------------------------------------- //

{
    TBoolean drawTick = true;
    TBoolean releaseInside;
    TRect dirtyRect;

    if (bmp == tbInventoryWindow)
        if (!in_ItemIsUsable(localInventory[currentDragLine].itemID))
            if (use)
                drawTick = false;

    if (bmp == tbBankWindow)
        if (!in_ItemIsUsable(bankInventory[currentDragLine].itemID))
            if (use)
                drawTick = false;

    if (bmp == tbPackContentsWindow)
        if (!in_ItemIsUsable(pickUpInventory[currentDragLine].itemID))
            if (use)
                drawTick = false;

    if (gCmPointerDispatchPhase == kCmPointerDispatchReplayRelease)
    {
        if (!cm_FloaterStateMatches(&gCmFloaterPressState, bmp, r, active, pressed, reversed, sticky, theButton, use))
            return false;

        releaseInside = gCmFloaterPressState.drawTick && tb_PointInRect(gCmFloaterPressState.releasePt, &r);

        if (gCmFloaterPressState.drawTick)
            cm_DrawFloaterVisual(&gCmFloaterPressState, false, &dirtyRect);

        if (releaseInside && gCmFloaterPressState.sticky && gCmFloaterPressState.theButton > 0)
        {
            if (gCmFloaterPressState.reversed)
            {
                displayAreaButtonState[gCmFloaterPressState.theButton] = kActiveButton;
                displayAreaButtonCurrent[gCmFloaterPressState.theButton] = kActiveButton;
            }
            else
            {
                displayAreaButtonState[gCmFloaterPressState.theButton] = kPressedButton;
                displayAreaButtonCurrent[gCmFloaterPressState.theButton] = kPressedButton;
            }
        }

        cm_ClearFloaterPressState();
        return releaseInside;
    }

    if (!tb_PointInRect(pt, &r))
        return false;

    if (gCmFloaterPressState.active)
        return false;

    if (drawTick)
    {
        // Releasing an active floater press cancels modal action state/cursor hint.
        tb_SetCursor(kPointerCursor);
        targetMode = kNoTarget;
        ClearPlayerAction();
    }

    gCmFloaterPressState.active = true;
    gCmFloaterPressState.releasePending = false;
    gCmFloaterPressState.drawTick = drawTick;
    gCmFloaterPressState.shiftHeldAtPress =
        ((gMouseDownRef != NULL) && ((gMouseDownRef->modifiers & macShiftKey) != 0)) ? true : false;
    gCmFloaterPressState.reversed = reversed;
    gCmFloaterPressState.sticky = sticky;
    gCmFloaterPressState.use = use;
    gCmFloaterPressState.hoverInside = true;
    gCmFloaterPressState.bmp = bmp;
    gCmFloaterPressState.rect = r;
    gCmFloaterPressState.activePic = active;
    gCmFloaterPressState.pressedPic = pressed;
    gCmFloaterPressState.theButton = theButton;
    gCmFloaterPressState.dragLine = currentDragLine;
    gCmFloaterPressState.startPt = pt;
    gCmFloaterPressState.releasePt = pt;
    gCmFloaterPressState.minReleaseTick = TickCount() + (drawTick ? kCmMinPressedVisualTicks : 0);

    if (drawTick)
        cm_DrawFloaterVisual(&gCmFloaterPressState, true, &dirtyRect);

    return false;
}
#endif

// ----------------------------------------------------------------- //
static WindowRef cm_GetSortWindowForBitmap(TBitmap bmp)
// ----------------------------------------------------------------- //
{
    if (bmp == tbInventoryWindow)
        return inventoryWindow;
    if (bmp == tbBankWindow)
        return bankWindow;
    if (bmp == tbPackContentsWindow)
        return packContentsWindow;
    return NULL;
}

// ----------------------------------------------------------------- //
static int cm_CountSortableItems(WindowRef windowRef)
// ----------------------------------------------------------------- //
{
    int i;
    int count = 0;

    if (windowRef == inventoryWindow)
    {
        for (i = 1; i < kMaxInventorySize; i++)
            if (localInventory[i].itemID != 0)
                count++;
    }
    else if (windowRef == bankWindow)
    {
        for (i = 1; i < kMaxInventorySize; i++)
            if (bankInventory[i].itemID != 0)
                count++;
    }
    else if (windowRef == packContentsWindow)
    {
        for (i = 1; i < kMaxInventorySize; i++)
            if (pickUpInventory[i].itemID != 0)
                count++;
    }

    return count;
}

// ----------------------------------------------------------------- //
static int cm_GetSortableBaseLine(WindowRef windowRef)
// ----------------------------------------------------------------- //
{
    int line = 0;

    if (windowRef == inventoryWindow)
    {
        return 1; // Gold row occupies line 0 in inventory.
    }

    if (windowRef == bankWindow)
    {
        if (((bankInventory[0].itemID != 0) || (bankInventory[0].itemCount != 0)) &&
            (bankInventory[0].itemID < 60000))
        {
            line = 1; // Optional gold row occupies line 0 in bank.
        }
        return line;
    }

    if (windowRef == packContentsWindow)
    {
        if (strcmp(localContainerName, "") != 0)
            line = 1; // Optional container-name row.

        if (((pickUpInventory[0].itemID != 0) || (pickUpInventory[0].itemCount != 0)) &&
            (pickUpInventory[0].itemID < 60000))
        {
            line++;
        }
        return line;
    }

    return 1;
}

// ----------------------------------------------------------------- //
static int cm_MapSortRankToSlot(WindowRef windowRef, int rank)
// ----------------------------------------------------------------- //
{
    int i;
    int count = 0;

    if (rank <= 0)
        return 0;

    if (windowRef == inventoryWindow)
    {
        for (i = 1; i < kMaxInventorySize; i++)
        {
            if (localInventory[i].itemID != 0)
                count++;
            if (count == rank)
                return i;
        }
    }
    else if (windowRef == bankWindow)
    {
        for (i = 1; i < kMaxInventorySize; i++)
        {
            if (bankInventory[i].itemID != 0)
                count++;
            if (count == rank)
                return i;
        }
    }
    else if (windowRef == packContentsWindow)
    {
        for (i = 1; i < kMaxInventorySize; i++)
        {
            if (pickUpInventory[i].itemID != 0)
                count++;
            if (count == rank)
                return i;
        }
    }

    return 0;
}

// ----------------------------------------------------------------- //
static int cm_GetSortRankForSlot(WindowRef windowRef, int slot)
// ----------------------------------------------------------------- //
{
    int i;
    int count = 0;

    if (slot <= 0 || slot >= kMaxInventorySize)
        return 0;

    if (windowRef == inventoryWindow)
    {
        for (i = 1; i < kMaxInventorySize; i++)
        {
            if (localInventory[i].itemID != 0)
                count++;
            if (i == slot)
                return (localInventory[i].itemID != 0) ? count : 0;
        }
    }
    else if (windowRef == bankWindow)
    {
        for (i = 1; i < kMaxInventorySize; i++)
        {
            if (bankInventory[i].itemID != 0)
                count++;
            if (i == slot)
                return (bankInventory[i].itemID != 0) ? count : 0;
        }
    }
    else if (windowRef == packContentsWindow)
    {
        for (i = 1; i < kMaxInventorySize; i++)
        {
            if (pickUpInventory[i].itemID != 0)
                count++;
            if (i == slot)
                return (pickUpInventory[i].itemID != 0) ? count : 0;
        }
    }

    return 0;
}

// ----------------------------------------------------------------- //
static int cm_ComputeDragDestinationRank(WindowRef windowRef, int localY, int sourceRank, int *outGapLine)
// ----------------------------------------------------------------- //
{
    int sortableCount = cm_CountSortableItems(windowRef);
    int baseLine;
    int lineUnits;
    int rowLine;
    int rowOffset;
    int gapLine;
    int gapRank;
    int destRank;

    if (sortableCount <= 0)
    {
        if (outGapLine != NULL)
            *outGapLine = 0;
        return 0;
    }

    baseLine = cm_GetSortableBaseLine(windowRef);
    lineUnits = localY - 42;
    if (lineUnits <= 0)
    {
        rowLine = 0;
        rowOffset = 0;
    }
    else
    {
        rowLine = lineUnits / 13;
        rowOffset = lineUnits % 13;
    }

    gapLine = rowLine;
    if (rowOffset >= 7)
        gapLine++;

    gapRank = (gapLine - baseLine) + 1;
    if (gapRank < 1)
        gapRank = 1;
    if (gapRank > sortableCount + 1)
        gapRank = sortableCount + 1;

    // Convert from "gap before/after rows" to final destination rank after the
    // source row is removed, so dragging below the source row does not overshoot.
    destRank = gapRank;
    if (sourceRank > 0 && gapRank > sourceRank)
        destRank = gapRank - 1;

    if (destRank < 1)
        destRank = 1;
    if (destRank > sortableCount)
        destRank = sortableCount;

    if (outGapLine != NULL)
        *outGapLine = baseLine + gapRank - 1;

    return destRank;
}

// ----------------------------------------------------------------- //
static void cm_ResetDragSortState(void)
// ----------------------------------------------------------------- //
{
    dragInitWindow = NULL;
    currentDragLine = 0;
    currentDragDest = 0;
    currentDragDestGapLine = 0;
    currentDragSourceSlot = 0;
    currentDragSourceRank = 0;
}

// ----------------------------------------------------------------- //
void DoStartDrag(TRect r, TBitmap bmp)
// ----------------------------------------------------------------- //
{
    OSErr theErr;
    DragReference dragRef;
    RgnHandle theRgn;
    // TRect            bmpRect;
    Rect originalHiliteRect, zeroedHiliteRect;
    Rect *PicRec;
    Point offsetPoint;
    CGrafPtr savedPortPtr;
    GDHandle saveDeviceHdl;
    GWorldPtr dragGWorldPtr = NULL;
    PixMapHandle dragPixMapHdl; //, windPixMapHdl;
    RgnHandle dragRgnHdl, tempRgnHdl;
    RgnHandle maskRgnHdl;
    char theName[kStringLength];
    // int              theSize;
    Str255 ps = {0}; // Initialize to prevent crashes from garbage length byte
    RGBColor DragClr;
    int start, stop2, stop;
    WindowRef sourceWindow;

    if ((theErr = NewDrag(&dragRef)))
    {
        return;
    }

    // fi_WriteToErrorLog("init drag..");

    // fi_WriteToErrorLog("Getting name...");

    if (bmp == tbInventoryWindow && localInventory[currentDragLine].itemID > 0)
        in_GetItemName(localInventory[currentDragLine].itemID, theName, localInventory[currentDragLine].itemCount);
    else if (bmp == tbBankWindow && bankInventory[currentDragLine].itemID > 0)
        in_GetItemName(bankInventory[currentDragLine].itemID, theName, bankInventory[currentDragLine].itemCount);
    else if (bmp == tbPackContentsWindow && pickUpInventory[currentDragLine].itemID > 0)
        in_GetItemName(pickUpInventory[currentDragLine].itemID, theName, pickUpInventory[currentDragLine].itemCount);
    else
    {
        cm_ResetDragSortState();
        start = currentDragLine;
        stop = currentDragDest;
        return;
    }

    sourceWindow = cm_GetSortWindowForBitmap(bmp);
    currentDragSourceSlot = currentDragLine;
    currentDragSourceRank = cm_GetSortRankForSlot(sourceWindow, currentDragSourceSlot);
    currentDragDest = currentDragSourceRank;
    currentDragDestGapLine = (currentDragSourceRank > 0)
                                 ? (cm_GetSortableBaseLine(sourceWindow) + currentDragSourceRank - 1)
                                 : 0;

    tb_CtoPStr255(theName, (unsigned char *)ps);

    /*strcat(theName,";");

    theSize=0;
    while(theName[theSize]!=';')
        theSize++;

    AddDragItemFlavor(dragRef,1,'TEXT',theName, theSize, flavorSenderOnly);*/

    // fi_WriteToErrorLog("Setting Rgn..");

    theRgn = NewRgn();

    // tb_GetWindowRect(bmp, &bmpRect);

    SetRectRgn(theRgn, r.left, r.top, r.right, r.bottom);

    maskRgnHdl = dragRgnHdl = tempRgnHdl = NULL;

    GetRegionBounds(theRgn, &originalHiliteRect);

    zeroedHiliteRect = originalHiliteRect;

    OffsetRect(&zeroedHiliteRect, -originalHiliteRect.left, -originalHiliteRect.top);

    GetGWorld(&savedPortPtr, &saveDeviceHdl);

    // fi_WriteToErrorLog("drag image..");

    theErr = NewGWorld(&dragGWorldPtr, 0, &zeroedHiliteRect, NULL, NULL, 0);

    if (dragGWorldPtr != NULL && theErr == noErr)
    {
        // fi_WriteToErrorLog("setGworld..");
        SetGWorld(dragGWorldPtr, NULL);
        // fi_WriteToErrorLog("set.");
        DragClr.red = 58339;
        DragClr.green = 58339;
        DragClr.blue = 58339;
        RGBBackColor(&DragClr);
        EraseRect(&zeroedHiliteRect);
        // fi_WriteToErrorLog("Getting PixMap..");
        dragPixMapHdl = GetGWorldPixMap(dragGWorldPtr);
        // fi_WriteToErrorLog("got. Drawing Tick...");

        if (bmp == tbInventoryWindow)
        {
            // fi_WriteToErrorLog("1");
            MoveTo(0, 10);

            PHandle = NULL;
            // fi_WriteToErrorLog("2");
            /*if (in_ItemIsUsable(localInventory[currentDragLine].itemID))
            {
                fi_WriteToErrorLog("3");
                if (in_ItemEquiped(currentDragLine))
                {
                    fi_WriteToErrorLog("4");
                    PHandle=GetPictureCached(gr_ActiveButtonOf(currentDragLine)+1);
                    fi_WriteToErrorLog("5");
                }
                else
                {
                    PHandle=GetPictureCached(gr_ActiveButtonOf(currentDragLine));
                    fi_WriteToErrorLog("6");
                }
            }*/

            if (PHandle != NULL)
            {
                // fi_WriteToErrorLog("7");
                SetRect(PicRec, 0, 0, ((**(PHandle)).picFrame.right - (**(PHandle)).picFrame.left), ((**(PHandle)).picFrame.bottom - (**(PHandle)).picFrame.top));
                // fi_WriteToErrorLog("8");
                
                DrawPicture(PHandle, PicRec);
                // fi_WriteToErrorLog("drawn.");
                ReleaseResource((Handle)PHandle);
            }
        }

        // Sort Bank
        if (bmp == tbBankWindow)
        {
            MoveTo(0, 10);

            PHandle = NULL;

            if (PHandle != NULL)
            {
                SetRect(PicRec, 0, 0, ((**(PHandle)).picFrame.right - (**(PHandle)).picFrame.left), ((**(PHandle)).picFrame.bottom - (**(PHandle)).picFrame.top));
                
                DrawPicture(PHandle, PicRec);
                // fi_WriteToErrorLog("drawn.");
                ReleaseResource((Handle)PHandle);
            }
        }
        // Sort Chest
        if (bmp == tbPackContentsWindow)
        {
            MoveTo(0, 10);

            PHandle = NULL;

            if (PHandle != NULL)
            {
                SetRect(PicRec, 0, 0, ((**(PHandle)).picFrame.right - (**(PHandle)).picFrame.left), ((**(PHandle)).picFrame.bottom - (**(PHandle)).picFrame.top));
                
                DrawPicture(PHandle, PicRec);
                // fi_WriteToErrorLog("drawn.");
                ReleaseResource((Handle)PHandle);
            }
        }
        // fi_WriteToErrorLog("Name..");
        MoveTo(14, 10);

        TextFont(kFontIDGeneva);

        TextFace(0);

        TextSize(10);

        DrawString(ps);

        // fi_WriteToErrorLog("All done. Setting old GWorld back...");
        SetGWorld(savedPortPtr, saveDeviceHdl);

        // fi_WriteToErrorLog("set.");

        maskRgnHdl = NewRgn();

        if (maskRgnHdl != NULL)
        {
            CopyRgn(theRgn, maskRgnHdl);
            OffsetRgn(maskRgnHdl, -originalHiliteRect.left, -originalHiliteRect.top);

            SetPt(&offsetPoint, originalHiliteRect.left, originalHiliteRect.top);
            LocalToGlobal(&offsetPoint);
            // fi_WriteToErrorLog("Setting drag image...");
            SetDragImage(dragRef, dragPixMapHdl, maskRgnHdl, offsetPoint, kDragStandardTranslucency);
            // fi_WriteToErrorLog("set.");
        }
    }

    // SetRectRgn(theRgn, r.left, r.bottom, r.left+150, r.bottom+1);
    // SetPt(&offsetPoint, 0, 0);
    // LocalToGlobal(&offsetPoint);
    // OffsetRgn(theRgn, offsetPoint.h, offsetPoint.v);

    // fi_WriteToErrorLog("Tracking drag..");

    theErr = TrackDrag(dragRef, gMouseDownRef, theRgn);
    if (theErr != noErr)
    {
        cm_ResetDragSortState();
    }

    /*if (theErr!=noErr && theErr!=userCanceledErr)
        return;*/
    // fi_WriteToErrorLog("disposing");

    if (dragRef)
        DisposeDrag(dragRef);

    if (theRgn)
        DisposeRgn(theRgn);

    if (dragGWorldPtr)
        DisposeGWorld(dragGWorldPtr);

    if (dragRgnHdl)
        DisposeRgn(dragRgnHdl);

    if (tempRgnHdl)
        DisposeRgn(tempRgnHdl);

    targetMode = kNoTarget;

    // fi_WriteToErrorLog("disposed");
}

// ----------------------------------------------------------------- //
OSErr dragTrackingHandler(DragTrackingMessage trackingMessage, WindowRef windowRef, void *handlerRefCon, DragRef dragRef)
// ----------------------------------------------------------------- //
{
    // RgnHandle    windowRgn;
    Point mousePt;
    int sourceRankForWindow;
    // char debug[kStringLength];

    /*windowRgn=NewRgn();
    if (windowRef==inventoryWindow)
        RectRgn(windowRgn, &inventoryWindowRect);
    else if (windowRef==bankWindow)
        RectRgn(windowRgn, &bankWindowRect);*/

    switch (trackingMessage)
    {
    case kDragTrackingEnterHandler:

        if (dragInitWindow == NULL)
            dragInitWindow = windowRef;

        if (currentDragSourceSlot <= 0)
            currentDragSourceSlot = currentDragLine;

        if (currentDragSourceRank <= 0)
            currentDragSourceRank = cm_GetSortRankForSlot(windowRef, currentDragSourceSlot);

        if (currentDragDest <= 0 && currentDragSourceRank > 0)
            currentDragDest = currentDragSourceRank;

        break;

        /*case kDragTrackingEnterWindow:
            ShowDragHilite(dragRef, windowRgn, true);
        break;*/

    case kDragTrackingInWindow:
        SetPortWindowPort(windowRef);
        if (!DragManager_GetActiveGlobalPoint(&mousePt))
        {
            tb_GetMousePosition(&mousePt);
        }
        else
        {
            GlobalToLocal(&mousePt);
        }

        sourceRankForWindow = 0;
        if (windowRef == dragInitWindow)
            sourceRankForWindow = currentDragSourceRank;

        currentDragDest = cm_ComputeDragDestinationRank(
            windowRef,
            mousePt.v,
            sourceRankForWindow,
            &currentDragDestGapLine);

        // ShowDragHilite(dragRef, windowRgn, true);
        break;

    /*case kDragTrackingLeaveWindow:
        //HideDragHilite(dragRef);
    break;*/
    case kDragTrackingLeaveHandler:
        cm_ResetDragSortState();
        break;
    case kDragTrackingEnterWindow:
    case kDragTrackingLeaveWindow:
        break;
    }
    return noErr;
}
#ifndef _SERVERONLY
// ----------------------------------------------------------------- //
OSErr dragReceiveHandler(WindowRef windowRef, void *handlerRefCon, DragRef dragRef)
// ----------------------------------------------------------------- //
{
    int i;
    int start = 0;
    int stop = 0;
    int futureEquip[kMaxInventorySize];
    int sourceSlot;
    int sourceRank;
    inventoryType moved;
    // char             debug[kStringLength];

    sourceSlot = currentDragSourceSlot;
    if (sourceSlot <= 0)
        sourceSlot = currentDragLine;

    if (sourceSlot <= 0 || sourceSlot >= kMaxInventorySize)
    {
        cm_ResetDragSortState();
        return noErr;
    }

    if (windowRef == inventoryWindow)
    {
        if (dragInitWindow != inventoryWindow)
        {
            cm_ResetDragSortState();
            return noErr;
        }

        sourceRank = currentDragSourceRank;
        if (sourceRank <= 0)
            sourceRank = cm_GetSortRankForSlot(windowRef, sourceSlot);

        if (currentDragDest < 1 || (sourceRank > 0 && currentDragDest == sourceRank))
        {
            cm_ResetDragSortState();
            return noErr;
        }

        start = sourceSlot;
        stop = cm_MapSortRankToSlot(windowRef, currentDragDest);

        // tb_IntegerToString(start, debug);
        // gr_AddText(debug, false, true);

        // tb_IntegerToString(stop, debug);
        // gr_AddText(debug, false, true);

        if (stop <= 0 || start <= 0 || stop >= kMaxInventorySize || start >= kMaxInventorySize || stop == start)
        {
            cm_ResetDragSortState();
            return noErr;
        }

        moved = localInventory[start];

        futureEquip[stop] = in_GetEquipSlot(start);

        if (start > stop)
        {
            for (i = start; i > stop; i--)
            {
                futureEquip[i] = in_GetEquipSlot(i - 1);
                localInventory[i].itemID = localInventory[i - 1].itemID;
                localInventory[i].itemCount = localInventory[i - 1].itemCount;
            }
        }
        else
        {
            for (i = start; i < stop; i++)
            {
                futureEquip[i] = in_GetEquipSlot(i + 1);
                localInventory[i].itemID = localInventory[i + 1].itemID;
                localInventory[i].itemCount = localInventory[i + 1].itemCount;
            }
        }

        localInventory[stop].itemID = moved.itemID;

        localInventory[stop].itemCount = moved.itemCount;

        if (start > stop)
        {
            for (i = start; i >= stop; i--)
                in_EquipLocal(futureEquip[i], i);
        }
        else
        {
            for (i = start; i <= stop; i++)
                in_EquipLocal(futureEquip[i], i);
        }

        gr_RenderInventoryWindow();
    }
    else if (windowRef == bankWindow)
    {
        if (dragInitWindow != bankWindow)
        {
            cm_ResetDragSortState();
            return noErr;
        }

        sourceRank = currentDragSourceRank;
        if (sourceRank <= 0)
            sourceRank = cm_GetSortRankForSlot(windowRef, sourceSlot);

        if (currentDragDest < 1 || (sourceRank > 0 && currentDragDest == sourceRank))
        {
            cm_ResetDragSortState();
            return noErr;
        }

        start = sourceSlot;
        stop = cm_MapSortRankToSlot(windowRef, currentDragDest);

        // tb_IntegerToString(start, debug);
        // gr_AddText(debug, false, true);

        // tb_IntegerToString(stop, debug);
        // gr_AddText(debug, false, true);

        if (stop <= 0 || start <= 0 || stop >= kMaxInventorySize || start >= kMaxInventorySize || stop == start)
        {
            cm_ResetDragSortState();
            return noErr;
        }

        moved = bankInventory[start];

        if (start > stop)
        {
            for (i = start; i > stop; i--)
            {
                bankInventory[i].itemID = bankInventory[i - 1].itemID;
                bankInventory[i].itemCount = bankInventory[i - 1].itemCount;
            }
        }
        else
        {
            for (i = start; i < stop; i++)
            {
                bankInventory[i].itemID = bankInventory[i + 1].itemID;
                bankInventory[i].itemCount = bankInventory[i + 1].itemCount;
            }
        }

        bankInventory[stop].itemID = moved.itemID;

        bankInventory[stop].itemCount = moved.itemCount;

        gr_RenderBankWindow();
    }
    else if (windowRef == packContentsWindow)
    {
        if (dragInitWindow != packContentsWindow)
        {
            cm_ResetDragSortState();
            return noErr;
        }

        sourceRank = currentDragSourceRank;
        if (sourceRank <= 0)
            sourceRank = cm_GetSortRankForSlot(windowRef, sourceSlot);

        if (currentDragDest < 1 || (sourceRank > 0 && currentDragDest == sourceRank))
        {
            cm_ResetDragSortState();
            return noErr;
        }

        start = sourceSlot;
        stop = cm_MapSortRankToSlot(windowRef, currentDragDest);

        // tb_IntegerToString(start, debug);
        // gr_AddText(debug, false, true);

        // tb_IntegerToString(stop, debug);
        // gr_AddText(debug, false, true);

        if (stop <= 0 || start <= 0 || stop >= kMaxInventorySize || start >= kMaxInventorySize || stop == start)
        {
            cm_ResetDragSortState();
            return noErr;
        }

        moved = pickUpInventory[start];

        if (start > stop)
        {
            for (i = start; i > stop; i--)
            {
                pickUpInventory[i].itemID = pickUpInventory[i - 1].itemID;
                pickUpInventory[i].itemCount = pickUpInventory[i - 1].itemCount;
            }
        }
        else
        {
            for (i = start; i < stop; i++)
            {
                pickUpInventory[i].itemID = pickUpInventory[i + 1].itemID;
                pickUpInventory[i].itemCount = pickUpInventory[i + 1].itemCount;
            }
        }

        pickUpInventory[stop].itemID = moved.itemID;

        pickUpInventory[stop].itemCount = moved.itemCount;

        gr_RenderPackContentsWindow();
    }
    else
    {
        cm_ResetDragSortState();
        return noErr;
    }

    cm_ResetDragSortState();
    nw_SendSortMessageToServer(windowRef, start, stop);
    return noErr;
}
#endif
// ----------------------------------------------------------------- //
void MouseDownEventPackContentsWindow(TPoint pt)
// ----------------------------------------------------------------- //

{
#ifndef _SERVERONLY
    int i;
    // TRect                            r;
    // TPoint                       mpt;
    int line = 0;
    int canAdd;
    UInt32 canAddGold;
    UInt32 goldTotal;
    int gold1;
    int gold2;
    // int                              minDist;
    // int                              tempDist;
    // int                              foundIndex;
    // int                              centerX;
    // int                              centerY;
    // TBoolean          targeting;
    // TBoolean          sticky;

    //-----------------------------------------------

    if (strcmp(localContainerName, "") == 0)
        line = 0;
    else
        line = 1;

    if (((pickUpInventory[0].itemID != 0) || (pickUpInventory[0].itemCount != 0)) && (pickUpInventory[0].itemID < 60000))
    {
        tb_SetRect(&pickUpRect[0], 553 - 547, 70 + (line * 13) - 10 - 18, 553 - 547 + 12, 70 + (line * 13) - 10 + 12 - 18);
        pickUpRect[0].right = 784 - 547;

        if (DoFloaterButton(tbPackContentsWindow, pt, pickUpRect[0], 132, 175, false, false, -1, false))
        {
            if (tb_IsKeyDown(OptionKey))
            {
                tx_AddText(kHowMuchGoldToTakeMsg);
                playerAction = kTaking;
                targetSlot = 0;
                targetCount = 0;
                strcpy(playerText, "");
            }
            else if (nw_CanSend())
            {
                goldTotal = in_GetGoldTotal(pickUpInventory[0].itemID, pickUpInventory[0].itemCount);
                canAddGold = in_CanAddGoldtoInventory_c(goldTotal);

                if (canAddGold > 0)
                {
                    goldTotal = goldTotal - canAddGold;
                    in_SetGoldTotal(goldTotal, &gold1, &gold2);
                    pickUpInventory[0].itemID = gold1;
                    pickUpInventory[0].itemCount = gold2;
                    nw_SendTakeFromList(0, canAddGold);
                    gr_RenderPlayerDisplay(true);
                }
                else
                    tx_AddText(kCantCarryMoreGoldMsg);
            }
        }

        line++;
    }

    for (i = 1; i < kMaxInventorySize; i++) // check for pick up buttons
    {
        currentDragLine = i;
        if ((pickUpInventory[i].itemID != 0) && (pickUpInventory[i].itemID < 60000))
        {
            tb_SetRect(&pickUpRect[i], 553 - 547, 70 + (line * 13) - 10 - 18, 553 - 547 + 12, 70 + (line * 13) - 10 + 12 - 18);
            pickUpRect[i].right = 784 - 547;
            line++;
        }
        else
            tb_SetRect(&pickUpRect[i], 0, 0, 0, 0);

        if (DoFloaterButton(tbPackContentsWindow, pt, pickUpRect[i], 132, 175, false, false, -1, false))
        {
            if ((tb_IsKeyDown(OptionKey)) && (in_CanGroup(pickUpInventory[i].itemID)) && (pickUpInventory[i].itemCount > 1))
            {
                tx_AddText(kHowManyToTakeMsg);
                playerAction = kTaking;
                targetSlot = i;
                targetCount = 0;
                strcpy(playerText, "");
            }
            else if (nw_CanSend())
            {
                canAdd = in_CanAddtoInventory_c(pickUpInventory[i].itemID, pickUpInventory[i].itemCount);

                if (canAdd > 0)
                {
                    nw_SendTakeFromList(i, canAdd);

                    if (in_CanGroup(pickUpInventory[i].itemID))
                    {
                        pickUpInventory[i].itemCount = pickUpInventory[i].itemCount - canAdd;

                        if (pickUpInventory[i].itemCount == 0)
                            pickUpInventory[i].itemID = 0;
                    }
                    else
                    {
                        pickUpInventory[i].itemID = 0;
                        pickUpInventory[i].itemCount = 0;
                    }

                    gr_RenderPlayerDisplay(true); //?
                }
                else
                    tx_AddText(kPackIsFullMsg);
            }

            return;
        }
    }

#endif
}

// ----------------------------------------------------------------- //
void MouseDownEventShopContentsWindow(TPoint pt)
// ----------------------------------------------------------------- //

{
#ifndef _SERVERONLY
    int i;
    // TRect                            r;
    // TPoint                       mpt;
    int line = 0;
    int canAdd;
    // UInt32                       canAddGold;
    UInt32 goldTotal;
    // int                              gold1;
    // int                              gold2;
    // int                              minDist;
    // int                              tempDist;
    // int                              foundIndex;
    // int                              centerX;
    // int                              centerY;
    // TBoolean          targeting;
    // TBoolean          sticky;

    line = 1;

    for (i = 0; i < kMaxInventorySize; i++) // check for buy buttons
    {

        if (shopInventory[i].itemID != 0)
        {
            tb_SetRect(&pickUpRect[i], 553 - 547, 75 + (line * 13) - 10 - 18, 553 + 12 - 547, 75 + (line * 13) - 10 + 12 - 18);
            pickUpRect[i].right = 784;
            line++;
        }
        else
            tb_SetRect(&pickUpRect[i], 0, 0, 0, 0);

        if (DoFloaterButton(tbShopContentsWindow, pt, pickUpRect[i], 132, 175, false, false, -1, false))
        {
            if ((tb_IsKeyDown(OptionKey)) && (in_CanGroup(shopInventory[i].itemID)))
            {
                gr_AddText((char *)"How many do you want to buy?", false, true);
                playerAction = kBuying;
                targetSlot = i;
                targetCount = 0;
                strcpy(playerText, "");
            }
            else if (nw_CanSend())
            {
                goldTotal = in_GetGoldTotal(localInventory[0].itemID, localInventory[0].itemCount);

                if (shopInventory[i].cost > goldTotal)
                {
                    gr_AddText((char *)"You don't have enough gold.", false, true);
                }
                else
                {
                    canAdd = in_CanAddtoInventory_c(shopInventory[i].itemID, 1);

                    if (canAdd > 0)
                    {
                        nw_SendBuyFromList(i, canAdd);
                    }
                    else
                        gr_AddText((char *)"Your pack is full.", false, true);
                }
            }

            return;
        }
    }

#endif
}

//********************************************************************************/
//* Click inside the trade window
//********************************************************************************/
void MouseDownEventTradeWindow(TPoint pt)
{
#ifndef _SERVERONLY
    switch (localCustomTrade.type)
    {
    case kCustomTradeForeteller:
        MouseDownEventCustomTradeForeteller(pt);
        break;
    case kCustomTradeExchangeOldRings:
        MouseDownEventCustomTradeExchangeOldRings(pt);
        break;
    default:
        gr_AddText((char *)"Unknown. Contact Administrator.", true, true);
        break;
    }
#endif
}

void MouseDownEventCustomTradeForeteller(TPoint pt)
{
#ifndef _SERVERONLY
    // Initialise properties
    UInt32 gold;
    int lineHeight = 13;
    int top = 20;
    int i = 0;
    int skill;

    // Set top
    top += 2 * lineHeight + 5;

    // Loop over skills
    for (skill = 0; skill < kMaxSkills; skill++)
    {
        if (maxSkillLevel[localClass][skill] > 0)
        {
            // Set rect
            tb_SetRect(&pickUpRect[i], 6, top + i * lineHeight - 10, 6 + 12, top + i * lineHeight - 10 + 12);

            // Verify if the skill was clicked
            if (DoFloaterButton(tbTradeWindow, pt, pickUpRect[i], 132, 175, false, false, -1, false))
            {
                // Check if we can send a message to the server
                if (nw_CanSend())
                {
                    // Verify if the player has enough gold
                    if (in_GetGoldTotal(localInventory[0].itemID, localInventory[0].itemCount) < localCustomTradeForeteller.cost)
                    {
                        gr_AddText((char *)"You don't have enough gold.", false, true);
                    }
                    else
                    {
                        // nw_SendBuyFromList but for trade
                        nw_SendTradeForetellerRequest(skill);
                    }
                }
            }

            // Increment counter
            i++;
        }
    }
#endif
}

void MouseDownEventCustomTradeExchangeOldRings(TPoint pt)
{
#ifndef _SERVERONLY
    // Initialise properties
    int lineHeight = 13;
    int top = 20;
    int i = 0;
    int j = 0;

    // Set top
    top += 2 * lineHeight + 5;

    // Loop over the inventory
    for (i = 1; i < kMaxInventorySize; i++)
    {
        // Check for a broken ring
        if (!(localInventory[i].itemID == kBrokenRingOfStrength || localInventory[i].itemID == kBrokenRingOfBruteStrength || localInventory[i].itemID == kBrokenLesserManaRing))
        {
            continue;
        }

        // Check for equipped
        if (in_ItemEquiped(localInventoryLookup[i]))
        {
            continue;
        }

        // Set rect
        tb_SetRect(&pickUpRect[i], 6, top + j * lineHeight - 10, 6 + 12, top + j * lineHeight - 10 + 12);

        // Verify if the skill was clicked
        if (DoFloaterButton(tbTradeWindow, pt, pickUpRect[i], 132, 175, false, false, -1, false))
        {
            // Check if we can send a message to the server
            if (nw_CanSend())
            {
                // Send request
                nw_SendExchangeOldRingRequest(i, localInventory[i].itemID);
            }
        }

        // Increment counter
        j++;
    }
#endif
}

// ----------------------------------------------------------------- //
void MouseDownEventSellListWindow(TPoint pt)
// ----------------------------------------------------------------- //

{
#ifndef _SERVERONLY
    int i;
    // TRect                            r;
    // TPoint                       mpt;
    int line = 0;
    // int                              canAdd;
    // UInt32                       canAddGold;
    // UInt32                       goldTotal;
    // int                              gold1;
    // int                              gold2;
    // int                              minDist;
    // int                              tempDist;
    // int                              foundIndex;
    // int                              centerX;
    // int                              centerY;
    // TBoolean          targeting;
    // TBoolean          sticky;

    line = 1;

    for (i = 1; i < kMaxInventorySize; i++) // check for sell buttons
    {

        tb_SetRect(&pickUpRect[i], 0, 0, 0, 0);

        if (localInventory[i].itemID != 0)
            if (sh_InSellList(localInventory[i].itemID))
            {
                tb_SetRect(&pickUpRect[i], 553 - 547, 75 + (line * 13) - 10 - 18, 553 + 12 - 547, 75 + (line * 13) - 10 + 12 - 18);
                pickUpRect[i].right = 784 - 547;
                line++;
            }

        if (DoFloaterButton(tbSellListWindow, pt, pickUpRect[i], 135, 176, false, false, -1, false))
        {
            if ((tb_IsKeyDown(AltKey)) && (in_CanGroup(localInventory[i].itemID)))
            {
                if (nw_CanSend())
                {
                    if (in_CanGroup(localInventory[i].itemID))
                        nw_SendItemTransferMessage(254, i, kMaxInventoryItemCount);
                    else
                        nw_SendItemTransferMessage(254, i, localInventory[i].itemCount);
                }
            }
            else if ((tb_IsKeyDown(OptionKey)) && (in_CanGroup(localInventory[i].itemID)))
            {
                gr_AddText((char *)"How many do you want to sell?", false, true);
                playerAction = kSelling;
                targetSlot = i;
                targetCount = 0;
                strcpy(playerText, "");
            }
            else if (nw_CanSend())
            {
                if (in_CanGroup(localInventory[i].itemID))
                    nw_SendItemTransferMessage(254, i, 1);
                else
                    nw_SendItemTransferMessage(254, i, localInventory[i].itemCount);
            }

            return;
        }
    }

#endif
}

// ----------------------------------------------------------------- //
void MouseDownEventInventoryWindow(TPoint pt)
// ----------------------------------------------------------------- //

{
#ifndef _SERVERONLY
    int i;
    // TRect                            r;
    // TPoint                       mpt;
    int line = 0;
    // int                              canAdd;
    // UInt32                       canAddGold;
    // UInt32                       goldTotal;
    // int                              gold1;
    // int                              gold2;
    // int                              minDist;
    // int                              tempDist;
    // int                              foundIndex;
    // int                              centerX;
    // int                              centerY;
    // TBoolean          targeting;
    TBoolean sticky;
    TBoolean targetInventory = false;

    //-----------------------------------------------

    if (targetMode == kInventoryTarget)
        targetInventory = true;

    tb_SetRect(&inventoryDropRect[0], 553 - 547, 70 + (0 * 13) - 10 - 18, 553 + 12 - 547, 70 + (0 * 13) - 10 + 12 - 18);

    tb_SetRect(&inventoryGiveRect[0], 567 - 547, 70 + (0 * 13) - 10 - 18, 567 + 12 - 547, 70 + (0 * 13) - 10 + 12 - 18);

    if (DoFloaterButton(tbInventoryWindow, pt, inventoryDropRect[0], 135, 176, false, false, -1, false))
    {
        if (tb_IsKeyDown(AltKey))
        {
            nw_SendGiveGold(255, kMaxGold);
        }
        else if (tb_IsKeyDown(OptionKey))
        {
            if (standingInBank)
            {
                gr_AddText((char *)"How much gold do you want to deposit?", false, true);
                playerAction = kDepositing;
                strcpy(playerText, "");
            }
            else
            {
                gr_AddText((char *)"How much gold do you want to drop?", false, true);
                playerAction = kDropping;
                strcpy(playerText, "");
            }

            targetSlot = 0;

            targetCount = 0;
        }
        else if (nw_CanSend())
        {
            nw_SendGiveGold(255, 1);
        }

        return;
    }

    if (DoFloaterButton(tbInventoryWindow, pt, inventoryGiveRect[0], 146, 177, false, false, -1, false))
    {
        if (tb_IsKeyDown(AltKey))
        {
            gr_AddText((char *)"Target the recepient.", false, false);
            targetMode = kGiveTarget;
            targetSlot = 0;
            targetCount = kMaxGold;
        }
        else if (tb_IsKeyDown(OptionKey))
        {
            gr_AddText((char *)"How much gold do you want to give?", false, true);
            playerAction = kGiving;
            targetSlot = 0;
            targetCount = 0;
            strcpy(playerText, "");
        }
        else if (nw_CanSend())
        {
            gr_AddText((char *)"Target the recepient.", false, false);
            targetMode = kGiveTarget;
            targetSlot = 0;
            targetCount = 1;
            strcpy(playerText, "");
        }

        return;
    }

    line = 0;

    for (i = 1; i < kMaxInventorySize; i++) // check for inventory drop buttons
    {
        currentDragLine = i;

        if (localSortedInventory[i].itemID != 0)
        {
            line++;
            tb_SetRect(&inventoryDropRect[i], 553 - 547, 70 + (line * 13) - 10 - 18, 553 + 12 - 547, 70 + (line * 13) - 10 + 12 - 18);
            tb_SetRect(&inventoryGiveRect[i], 567 - 547, 70 + (line * 13) - 10 - 18, 567 + 12 - 547, 70 + (line * 13) - 10 + 12 - 18);
            // if (in_ItemIsUsable(localSortedInventory[i].itemID))
            tb_SetRect(&inventoryUseRect[i], 581 - 547, 70 + (line * 13) - 10 - 18, 581 + 12 - 547, 70 + (line * 13) - 10 + 12 - 18);
            // else
            // tb_SetRect(&inventoryUseRect[i],0,0,0,0);
            inventoryUseRect[i].right = 784 - 547;
        }
        else
        {
            tb_SetRect(&inventoryDropRect[i], 0, 0, 0, 0);
            tb_SetRect(&inventoryGiveRect[i], 0, 0, 0, 0);
            tb_SetRect(&inventoryUseRect[i], 0, 0, 0, 0);
        }

        if (DoFloaterButton(tbInventoryWindow, pt, inventoryGiveRect[i], 146, 177, false, false, -1, false))
        {
            if ((tb_IsKeyDown(AltKey)) && (in_CanGroup(localSortedInventory[i].itemID)))
            {
                gr_AddText((char *)"Target the recepient.", false, false);
                targetMode = kGiveTarget;
                targetSlot = localInventoryLookup[i];

                if (in_CanGroup(localSortedInventory[i].itemID))
                    targetCount = kMaxInventoryItemCount;
                else
                    targetCount = localSortedInventory[i].itemCount;
            }
            else if ((tb_IsKeyDown(OptionKey)) && (in_CanGroup(localSortedInventory[i].itemID)) && (localSortedInventory[i].itemCount > 1))
            {
                gr_AddText((char *)"How many do you want to give?", false, true);
                playerAction = kGiving;
                targetSlot = localInventoryLookup[i];
                strcpy(playerText, "");
            }
            else if (nw_CanSend())
            {
                gr_AddText((char *)"Target the recepient.", false, false);
                targetMode = kGiveTarget;
                targetSlot = localInventoryLookup[i];

                if (in_CanGroup(localSortedInventory[i].itemID))
                    targetCount = 1;
                else
                    targetCount = localSortedInventory[i].itemCount;
            }

            return;
        }

        if (DoFloaterButton(tbInventoryWindow, pt, inventoryDropRect[i], 135, 176, false, false, -1, false) && !playerDead)
        {
            if ((tb_IsKeyDown(AltKey)) && (in_CanGroup(localSortedInventory[i].itemID)))
            {
                if (nw_CanSend())
                {
                    if (in_CanGroup(localSortedInventory[i].itemID))
                        nw_SendItemTransferMessage(255, localInventoryLookup[i], kMaxInventoryItemCount);
                    else
                        nw_SendItemTransferMessage(255, localInventoryLookup[i], localSortedInventory[i].itemCount);
                }
            }
            else if ((tb_IsKeyDown(OptionKey)) && (in_CanGroup(localSortedInventory[i].itemID)) && (localSortedInventory[i].itemCount > 1))
            {
                if (standingInBank)
                {
                    gr_AddText((char *)"How many do you want to deposit?", false, true);
                    playerAction = kDepositing;
                    strcpy(playerText, "");
                }
                else
                {
                    gr_AddText((char *)"How many do you want to drop?", false, true);
                    playerAction = kDropping;
                    strcpy(playerText, "");
                }

                targetSlot = localInventoryLookup[i];
            }
            else if (nw_CanSend())
            {
                if (in_CanGroup(localSortedInventory[i].itemID))
                    nw_SendItemTransferMessage(255, localInventoryLookup[i], 1);
                else
                    nw_SendItemTransferMessage(255, localInventoryLookup[i], localSortedInventory[i].itemCount);

                playerAction = 0;

                targetSlot = 0;

                strcpy(playerText, "");
            }

            return;
        }

        // if (targetMode==kMagicLore) // target inventory item
        // if (DoFloaterButton (tbInventoryWindow, pt, inventoryUseRect[i], gr_ActiveButtonOf(localInventoryLookup[i]), gr_ActiveButtonOf(localInventoryLookup[i])+1, in_ItemEquiped(localInventoryLookup[i]), false, -1))
        // {
        // if (itemList[localSortedInventory[i].itemID].magical==false)
        // {
        // gr_AddText("It appears to be an ordinary item.",false,true);
        // if (warOn)
        // {
        // targetMode=kAttackTarget;
        // targetSlot=0;
        // targetCount=0;
        // }
        // else
        // {
        // targetMode=kNoTarget;
        // targetSlot=0;
        // targetCount=0;
        // }
        // }
        // else
        // {
        // magicLoreTarget=localSortedInventory[i].itemID;
        // nw_SendTargetMessage(localInventoryLookup[i],kMagicLore);
        // }
        // return;
        // }

        if (itemList[localInventory[localInventoryLookup[i]].itemID].useLocation == kCantArm)
            sticky = false;
        else
            sticky = true;

        if (targetInventory)
        {
            if (DoFloaterButton(tbInventoryWindow, pt, inventoryUseRect[i], gr_ActiveButtonOf(localInventoryLookup[i]), gr_ActiveButtonOf(localInventoryLookup[i]) + 1, in_ItemEquiped(localInventoryLookup[i]), false, -1, true))
            {
                it_TryToRepairItem(localInventoryLookup[i]);
                ClearPlayerAction();
            }
        }

        else if (DoFloaterButton(tbInventoryWindow, pt, inventoryUseRect[i], gr_ActiveButtonOf(localInventoryLookup[i]), gr_ActiveButtonOf(localInventoryLookup[i]) + 1, in_ItemEquiped(localInventoryLookup[i]), sticky, -1, true))
        {
            if (in_ItemEquiped(localInventoryLookup[i]) && !playerDead)
            {
                in_UnEquipItem(localInventoryLookup[i]);
                return;
            }
            else
            {
                useSlot = localInventoryLookup[i];
                in_UseItem(localInventoryLookup[i]);
                return;
            }
        }
    }

#endif
}

// ----------------------------------------------------------------- //
void MouseDownEventSkillsWindow(TPoint pt)
// ----------------------------------------------------------------- //

{
#ifndef _SERVERONLY
    int i, cpt;
    TRect dirtyRect;
    // int                              canAdd;
    // UInt32                       canAddGold;
    // UInt32                       goldTotal;
    // int                              gold1;
    // int                              gold2;
    // int                              minDist;
    // int                              tempDist;
    // int                              foundIndex;
    // int                              centerX;
    // int                              centerY;
    // TBoolean          targeting;
    // TBoolean          sticky;

    //-----------------------------------------------
    // for (i=0;i<kMaxSkills;i++)   // check for skill direction buttons
    // if (tb_PointInRect(pt, &skillDirectionRect[i]))
    // {
    // nw_SendSkillDirectionChange(i);
    // localSkills[i].direction++;
    // if (localSkills[i].direction==3) localSkills[i].direction=0;
    // tb_DrawPictureToBitmap(tbSkillsWindow, 137+localSkills[i].direction, 767-547, 70+(i*13)-10-18, &skillDirectionRect[i]);
    // return;
    // }

    cpt = 0;

    for (i = 0; i < kMaxSkills; i++) // check for skill buttons
        if (localClass > 6 || maxSkillLevel[localClass][i] > 0 || questChar[90] || (localRightFinger != 0 && itemList[itemList[localInventory[localRightFinger].itemID].spell].makeSkill == i) || (localLeftFinger != 0 && itemList[itemList[localInventory[localLeftFinger].itemID].spell].makeSkill == i))
        {
            if (tb_PointInRect(pt, &skillRect[i]))
            {
                if (!gCmSkillPressState.active)
                {
                    gCmSkillPressState.active = true;
                    gCmSkillPressState.hoverInside = true;
                    gCmSkillPressState.releasePending = false;
                    gCmSkillPressState.releaseInside = false;
                    gCmSkillPressState.skillIndex = i;
                    gCmSkillPressState.compactIndex = cpt;
                    gCmSkillPressState.minReleaseTick = TickCount() + kCmMinPressedVisualTicks;
                    tb_DrawPictureToBitmap(tbSkillsWindow, 141, 553 - 547, 70 + (cpt * 13) - 10 - 18, &dirtyRect);
                }
                return;
            }

            cpt++;
        }

#endif
}

// ----------------------------------------------------------------- //
void MouseDownEventMakeWindow(TPoint pt)
// ----------------------------------------------------------------- //

{
#ifndef _SERVERONLY
    int i;
    TRect r;
    // TPoint                       mpt;
    int line = 0;
    // int                              canAdd;
    // UInt32                       canAddGold;
    // UInt32                       goldTotal;
    // int                              gold1;
    // int                              gold2;
    // int                              minDist;
    // int                              tempDist;
    // int                              foundIndex;
    // int                              centerX;
    // int                              centerY;
    // TBoolean          targeting;
    // TBoolean          sticky;

    if (currentSkillDisplay == kTailoringLeatherworking || currentSkillDisplay == kEnchanting || currentSkillDisplay == kBlacksmithing)
        if (currentCategory == 0)
        {
            line = 0;

            for (i = 1; i < kMaxInventorySize; i++) // check for make buttons
            {
                if (makeCategory[i])
                {
                    tb_SetRect(&r, 553 - 547, 70 + (line * 13) - 10 - 18, 553 + 12 - 547, 70 + (line * 13) - 10 + 12 - 18);
                    r.right = 784 - 547;
                    line++;
                }
                else
                    tb_SetRect(&r, 0, 0, 0, 0);

                if (DoFloaterButton(tbMakeWindow, pt, r, 140, 141, false, false, -1, false))
                {
                    chooseMakeCategory(i);
                    return;
                }
            }
        }

    //-----------------------------------------------

    line = 0;

    for (i = 1; i < kMaxInventorySize; i++) // check for make buttons
    {

        if (makeList[i].itemID != 0)
        {
            if (it_HaveIngredients(makeList[i].itemID) || (localRightFinger != 0 && itemList[localInventory[localRightFinger].itemID].spell == makeList[i].itemID) || (localLeftFinger != 0 && itemList[localInventory[localLeftFinger].itemID].spell == makeList[i].itemID))
            {
                tb_SetRect(&r, 553 - 547, 70 + (line * 13) - 10 - 18, 553 + 12 - 547, 70 + (line * 13) - 10 + 12 - 18);
                r.right = 784 - 547;
            }
            else
                tb_SetRect(&r, 0, 0, 0, 0);

            line++;
        }
        else
            tb_SetRect(&r, 0, 0, 0, 0);

        if (DoFloaterButton(tbMakeWindow, pt, r, 140, 141, false, false, -1, false))
        {
            if (nw_CanSend())
            {
                it_TryToMakeItem(makeList[i].itemID, false);
            }

            return;
        }
    }

#endif
}

// ----------------------------------------------------------------- //
void MouseDownEventChessWindow(TPoint pt)
// ----------------------------------------------------------------- //

{
#ifndef _SERVERONLY
    int i;

    for (i = 0; i < 96; i++)
        if (tb_PointInRect(pt, &chessScreenRect[i]))
        {
            if (chessSelectedPiece == i)
            {
                chessSelectedPiece = -1;
                gr_RenderChessWindow();
                return;
            }
            else if (chessSelectedPiece == -1)
            {
                chessSelectedPiece = i;
                gr_RenderChessWindow();
                return;
            }
            else
            {
                nw_SendChessMove(chessSelectedPiece, i);
                chessSelectedPiece = -1;
                gr_RenderChessWindow();
                return;
            }
        }

#endif
}

// ----------------------------------------------------------------- //
void MouseDownEventBankWindow(TPoint pt)
// ----------------------------------------------------------------- //

{
#ifndef _SERVERONLY
    int i;
    // TRect                            r;
    // TPoint                       mpt;
    int line = 0;
    int canAdd;
    UInt32 canAddGold;
    UInt32 goldTotal;
    int gold1;
    int gold2;
    // int                              minDist;
    // int                              tempDist;
    // int                              foundIndex;
    // int                              centerX;
    // int                              centerY;
    // TBoolean          targeting;
    // TBoolean          sticky;

    line = 0;

    if (((bankInventory[0].itemID != 0) || (bankInventory[0].itemCount != 0)) && (bankInventory[0].itemID < 60000))
    {
        tb_SetRect(&pickUpRect[0], 553 - 547, 70 + (line * 13) - 10 - 18, 553 + 12 - 547, 70 + (line * 13) - 10 + 12 - 18);
        pickUpRect[0].right = 784 - 547;

        if (DoFloaterButton(tbBankWindow, pt, pickUpRect[0], 132, 175, false, false, -1, false))
        {
            if (tb_IsKeyDown(OptionKey))
            {
                gr_AddText((char *)"How much gold do you want to withdraw?", false, true);
                playerAction = kWithdrawing;
                targetSlot = 0;
                targetCount = 0;
                strcpy(playerText, "");
            }
            else if (nw_CanSend())
            {
                goldTotal = in_GetGoldTotal(bankInventory[0].itemID, bankInventory[0].itemCount);
                canAddGold = in_CanAddGoldtoInventory_c(goldTotal);

                if (canAddGold > 0)
                {
                    if (canAddGold > 999999)
                        canAddGold = 999999;

                    goldTotal = goldTotal - canAddGold;

                    in_SetGoldTotal(goldTotal, &gold1, &gold2);

                    bankInventory[0].itemID = gold1;

                    bankInventory[0].itemCount = gold2;

                    nw_SendTakeFromBank(0, canAddGold);

                    gr_RenderPlayerDisplay(true);
                }
                else
                    gr_AddText((char *)"You can't carry any more gold.", false, true);
            }
        }

        line++;
    }

    for (i = 1; i < kMaxInventorySize; i++) // check for pick up buttons
    {
        currentDragLine = i;

        if ((bankInventory[i].itemID != 0) && (bankInventory[i].itemID < 60000))
        {
            tb_SetRect(&pickUpRect[i], 553 - 547, 70 + (line * 13) - 10 - 18, 553 + 12 - 547, 70 + (line * 13) - 10 + 12 - 18);
            pickUpRect[i].right = 784 - 547;
            line++;
        }
        else
            tb_SetRect(&pickUpRect[i], 0, 0, 0, 0);

        if (DoFloaterButton(tbBankWindow, pt, pickUpRect[i], 132, 175, false, false, -1, false))
        {
            if ((tb_IsKeyDown(OptionKey)) && (in_CanGroup(bankInventory[i].itemID)) && (bankInventory[i].itemCount > 1))
            {
                gr_AddText((char *)"How many do you want to withdraw?", false, true);
                playerAction = kWithdrawing;
                targetSlot = i;
                targetCount = 0;
                strcpy(playerText, "");
            }
            else if (nw_CanSend())
            {
                canAdd = in_CanAddtoInventory_c(bankInventory[i].itemID, bankInventory[i].itemCount);

                if (canAdd > 0)
                {
                    nw_SendTakeFromBank(i, canAdd);

                    if (in_CanGroup(bankInventory[i].itemID))
                    {
                        bankInventory[i].itemCount = bankInventory[i].itemCount - canAdd;

                        if (bankInventory[i].itemCount == 0)
                            bankInventory[i].itemID = 0;
                    }
                    else
                    {
                        bankInventory[i].itemID = 0;
                        bankInventory[i].itemCount = 0;
                    }

                    gr_RenderPlayerDisplay(true);
                }
                else
                    gr_AddText((char *)"Your pack is full.", false, true);
            }

            return;
        }
    }

#endif
}

#ifndef _SERVERONLY
// ----------------------------------------------------------------- //
void CheckMacro(void)
// ----------------------------------------------------------------- //
{
    int cpt;
    TBoolean again = false;
    char firstWord[kStringLength];
    TBoolean petCommand = false;
    TBoolean found = false;
    char macroText[kStringLength];

    return;

    for (cpt = 0; cpt < strlen(playerText); cpt++)
    {
        if (playerText[cpt] == ' ')
            found = true;

        if (playerText[cpt] == '\0')
            break;

        macroText[cpt] = playerText[cpt];
        macroText[cpt + 1] = '\0';

        if (!found)
        {
            firstWord[cpt] = playerText[cpt];
            firstWord[cpt + 1] = '\0';
        }
    }

    if (pl_IsPetCommand(firstWord))
    {
        petCommand = true;
        strcpy(macroText, firstWord);
    }

    for (cpt = 0; cpt < kMaxMacros; cpt++)
    {
        if (strcmp(localMacros[cpt][0], macroText) == 0)
        {
            if (localMacros[cpt][1][0] == '/') // Macro generated command
            {
                if (petCommand) // pet commands can't generate other commands
                    return;

                strcpy(playerText, localMacros[cpt][1]);
                again = true;
            }
            else // Macro generated text
            {
                nw_SendTextToHost(localMacros[cpt][1]);
                again = false;
            }
        }
    }

    if (again)
        CheckMacro(); // Recursive
}

// ----------------------------------------------------------------- //
void ParseInputString(void)
// ----------------------------------------------------------------- //

{
    SInt32 count;
    SInt32 count1;
    UInt32 gold;
    int gold1;
    int gold2;
    char countStr[kStringLength]; //[16];
    char countStr1[kStringLength];
    char temp;
    SInt32 mapElement;
    int i;
    int j;
    // OSErr                        e;
    // long                     s;
    // FSSpec                       worldFSSpec;
    int row;
    int col;
    char systemMessage[kStringLength]; //[128];
    SInt32 num1;
    SInt32 num2;
    char numStr1[kStringLength]; //[16];
    char numStr2[kStringLength]; //[16];
    TBoolean found;

    if (currentDialog != 0)
        return;

    if (strcmp(playerText, "") == 0)
        return;

    for (i = 0; i < kStringLength; i++)
    {
        numStr1[i] = '\0';
        numStr2[i] = '\0';
    }

    strcpy(numStr1, playerText);

    for (i = 0; i < kStringLength; i++)
        playerText[i] = '\0';

    strcpy(playerText, numStr1);

    strcpy(countStr, "");

    strcpy(systemMessage, "");

    strcpy(numStr1, "");

    strcpy(numStr2, "");

    // if (playerText[0]=='/')
    // CheckMacro();

#ifdef _SERVER
    /*
        if (strcmp(playerText,"/h1")==0)
        {
          tb_Beep();
          for (row=2102;row<=2107;row++)
            for (col=1977;col<=1981;col++)
              {
                    map[mapToScreenRow[90]+playerRow+row-2102][mapToScreenCol[90]+playerCol+col-1977]=map[row][col]; // server
                    clientMap[mapToScreenRow[90]+playerRow+row-2102][mapToScreenCol[90]+playerCol+col-1977]=map[row][col];
              }
                strcpy(playerText,"");
          gr_RenderTextLine();
                return;
        }

        if (strcmp(playerText,"/h2")==0)
        {
          tb_Beep();
          for (row=2090;row<=2095;row++)
            for (col=1975;col<=1979;col++)
              {
                    map[mapToScreenRow[90]+playerRow+row-2090][mapToScreenCol[90]+playerCol+col-1975]=map[row][col]; // server
                    clientMap[mapToScreenRow[90]+playerRow+row-2090][mapToScreenCol[90]+playerCol+col-1975]=map[row][col];
              }
                strcpy(playerText,"");
          gr_RenderTextLine();
                return;
        }

        if (strcmp(playerText,"/h3")==0)
        {
          tb_Beep();
          for (row=2096;row<=2101;row++)
            for (col=1966;col<=1970;col++)
              {
                    map[mapToScreenRow[90]+playerRow+row-2096][mapToScreenCol[90]+playerCol+col-1966]=map[row][col]; // server
                    clientMap[mapToScreenRow[90]+playerRow+row-2096][mapToScreenCol[90]+playerCol+col-1966]=map[row][col];
              }
                strcpy(playerText,"");
          gr_RenderTextLine();
                return;
        }

    if (strcmp(playerText,".")==0)
    {
        map[mapToScreenRow[90]+playerRow][mapToScreenCol[90]+playerCol]=previousTile; // server
        clientMap[mapToScreenRow[90]+playerRow][mapToScreenCol[90]+playerCol]=previousTile;
    }

    if (playerText[0]=='.') // beta ---- map editor
    {
        i=0;

        while (playerText[i]!='\0')
        {
            playerText[i]=playerText[i+1];
            i++;
        }

        playerText[i]='\0';

        tb_StringToNum(playerText,&mapElement);

        if ((mapElement>1) && (mapElement<kMaxIcons))
        {
            map[mapToScreenRow[90]+playerRow][mapToScreenCol[90]+playerCol]=mapElement;
            clientMap[mapToScreenRow[90]+playerRow][mapToScreenCol[90]+playerCol]=mapElement;
            previousTile=mapElement;
        }

        strcpy(playerText,"");

        gr_RenderTextLine();
        return;
    }

    if (playerText[0]=='+') // beta ---- map editor
    {
        i=0;

        while (playerText[i]!='\0')
        {
            playerText[i]=playerText[i+1];
            i++;
        }

        playerText[i]='\0';

        tb_StringToNum(playerText,&mapElement);

        if ((mapElement>1) && (mapElement<kMaxIcons))
        {
            clearMap=mapElement;
        }
        else
            clearMap=0;

        strcpy(playerText,"");

        gr_RenderTextLine();

        return;
    }*/

#endif

    //---------------------------------------------------------------------------------------------------
    if ((playerText[0] == '/') && (playerText[1] == 'p') && (playerText[2] == 'e') && (playerText[3] == 't'))
    {
        int petCommandLength = 4;
        int petSlotNumber = 0;
        int petIndex;

        while ((playerText[petCommandLength] >= '0') && (playerText[petCommandLength] <= '9'))
        {
            petSlotNumber = (petSlotNumber * 10) + (playerText[petCommandLength] - '0');
            petCommandLength++;
        }

        if ((petSlotNumber > 0) && ((playerText[petCommandLength] == ' ') || (playerText[petCommandLength] == '\0')))
        {
            petIndex = petSlotNumber - 1;

            if ((petIndex < 0) || (petIndex >= kMaxPets) || (localPetType[petIndex] == 0))
            {
                tx_AddText(kPetNotFoundMsg);
                strcpy(playerText, "");
                gr_RenderTextLine();
                return;
            }

            tb_CopyStringAt(playerText, systemMessage, petCommandLength + 1);
            tb_DeleteStringPadding(systemMessage);

            if (strcmp(systemMessage, "") != 0)
            {
                if (strlen(systemMessage) < 14)
                {
                    for (i = 0; i < strlen(systemMessage); i++)
                        if (systemMessage[i] == ' ')
                            systemMessage[i] = '-';

                    strcpy(localPetName[petIndex], systemMessage);
                    nw_SendPetName(petIndex, systemMessage);
                    tx_AddText(kPetNamedMsg);
                    gr_RenderPetsWindow();
                }
                else
                {
                    tx_AddText(kNameToLongMsg);
                }
            }

            strcpy(playerText, "");
            gr_RenderTextLine();
            return;
        }
    }

    // add to party
    if ((playerText[0] == '/') && (playerText[1] == 'a') && (playerText[2] == 'd') && (playerText[3] == 'd'))
    {
        tb_CopyStringAt(playerText, systemMessage, 5);
        tb_DeleteStringPadding(systemMessage);

        if (strcmp(systemMessage, "") == 0)
        {
            strcpy(playerText, "");
            gr_RenderTextLine();
            return;
        }

        strcpy(numStr1, systemMessage);

        tb_MakeLowerCase(numStr1);

        for (i = 0; i < 16; i++)
        {
            strcpy(numStr2, localParty[i]);
            tb_MakeLowerCase(numStr2);

            if (strcmp(numStr1, numStr2) == 0)
            {
                tx_AddText(kAlreadyInPartyMsg);
                strcpy(playerText, "");
                gr_RenderTextLine();
                return;
            }
        }

        if (strlen(systemMessage) < 15)
        {
            found = false;

            for (i = 0; i < 16; i++)
                if (strcmp(localParty[i], "") == 0)
                {
                    found = true;
                    nw_SendAddToParty(i, systemMessage);
                    strcpy(localParty[i], systemMessage);
                    gr_RenderPartyWindow();
                    cm_WriteParty();
                    break;
                }

            if (found == false)
                tx_AddText(kPartyFullMsg);
        }
        else
            tx_AddText(kInvalidNameMsg);

        strcpy(playerText, "");

        gr_RenderTextLine();

        return;
    }

    // remove from party
    if ((playerText[0] == '/') && (playerText[1] == 'r') && (playerText[2] == 'e') && (playerText[3] == 'm') && (playerText[4] == 'o') && (playerText[5] == 'v') && (playerText[6] == 'e'))
    {
        tb_CopyStringAt(playerText, systemMessage, 8);
        tb_DeleteStringPadding(systemMessage);

        if (strlen(systemMessage) < 15)
        {
            for (i = 0; i < strlen(systemMessage); i++)
                if (((int)systemMessage[i] >= 65) && ((int)systemMessage[i] <= 90))
                    systemMessage[i] = (char)((int)systemMessage[i] + 32);

            found = false;

            for (i = 0; i < 16; i++)
            {
                strcpy(numStr1, localParty[i]);

                for (j = 0; j < strlen(numStr1); j++)
                    if (((int)numStr1[j] >= 65) && ((int)numStr1[j] <= 90))
                        numStr1[j] = (char)((int)numStr1[j] + 32);

                if (strcmp(numStr1, systemMessage) == 0)
                {
                    found = true;
                    strcpy(localParty[i], "");
                    nw_SendRemoveFromParty(i);
                    gr_RenderPartyWindow();
                    cm_WriteParty();
                    break;
                }
            }

            if (found == false)
                tx_AddText(kNotFoundInPartyMsg);
        }
        else
            tx_AddText(kInvalidNameMsg);

        strcpy(playerText, "");

        gr_RenderTextLine();

        return;
    }

    if (strcmp(playerText, "/debug containers") == 0)
    {
        nw_SendDebugRequest(kDebugTypeCurrentContainers);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/inv") == 0)
    {
        targetMode = kDumpInvTarget;
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/showbank") == 0)
    {
        targetMode = kDumpBankTarget;
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/activate") == 0)
    {
        targetMode = kActivateTarget;
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/aka") == 0)
    {
        targetMode = kAKATarget;
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/ip") == 0)
    {
        targetMode = kIPTarget;
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/skilloff") == 0) // mod 8/4
    {
        targetMode = kNoGainTarget;
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/skillon") == 0) // mod 8/4
    {
        targetMode = kGainTarget;
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/kill") == 0)
    {
        targetMode = kKillTarget;
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/res") == 0)
    {
        targetMode = kResTarget;
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/reset") == 0)
    {
        targetMode = kResetTarget;
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/banish") == 0)
    {
        targetMode = kBanishTarget;
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/kick") == 0)
    {
        targetMode = kKickTarget;
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/ban") == 0)
    {
        targetMode = kBanTarget;
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/jail") == 0)
    {
        targetMode = kJailTarget;
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/npcinfo") == 0)
    {
        targetMode = kNPCITarget;
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/creatureinfo") == 0)
    {
        targetMode = kCreatureInfoTarget;
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/mute") == 0)
    {
        targetMode = kMuteTarget;
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/skills") == 0)
    {
        targetMode = kSkillsTarget;
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/unmute") == 0)
    {
        targetMode = kUnmuteTarget;
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/class") == 0)
    {
        targetMode = kClassTarget;
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/makeevil") == 0)
    {
        targetMode = kMakeEvilTarget;
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/makegood") == 0)
    {
        targetMode = kMakeGoodTarget;
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/makeneutral") == 0)
    {
        targetMode = kMakeNeutralTarget;
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/pit") == 0)
    {
        targetMode = kPitTarget;
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/home") == 0)
    {
        targetMode = kHomeTarget;
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/slow") == 0)
    {
        nw_SendAction(kSlow, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/fast") == 0)
    {
        nw_SendAction(kFast, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    // if (strcmp(playerText,"/ip")==0)
    // {
    // nw_SendAction(kGetIP, kHighPriority, kSendNow,false);
    // strcpy(playerText,"");
    // gr_RenderTextLine();
    // return;
    // }

    if (strcmp(playerText, "/init") == 0)
    {
        nw_SendAction(kGMInit, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/info") == 0)
    {
        nw_SendAction(kGMInfo, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    /*
        if (strcmp(playerText,"/gmhome")==0)
            {
                nw_SendAction(kGMHome, kHighPriority, kSendNow,false);
                strcpy(playerText,"");
          gr_RenderTextLine();
          return;
            }
    */
    if (strcmp(playerText, "/ccon") == 0)
    {
        nw_SendAction(kCCOn, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/ccoff") == 0)
    {
        nw_SendAction(kCCOff, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/news") == 0)
    {
        nw_SendAction(kNews, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/msgon") == 0)
    {
        nw_SendAction(kMsgOn, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/msgoff") == 0)
    {
        nw_SendAction(kMsgOff, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/showmsg") == 0)
    {
        nw_SendAction(kMsgShow, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/shutdown") == 0)
    {
        nw_SendAction(kShutdown, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/fanfare") == 0)
    {
        nw_SendAction(kFanfare, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/accounts audit") == 0)
    {
        nw_SendGMCommand(22, 0, 0);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/accounts convert") == 0)
    {
        nw_SendGMCommand(22, 1, 0);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/reload") == 0)
    {
        nw_SendAction(kReload, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/reload macros") == 0)
    {
        fi_LoadMacros();
        gr_AddText((char *)"Macros reloaded.", false, true);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/reload healthbar colours") == 0)
    {
        fi_ReadHealthbarColourSettings();
        gr_AddText((char *)"Healthbar colours reloaded.", false, true);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/boom") == 0)
    {
        nw_SendAction(kBoom, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/beep") == 0)
    {
        nw_SendAction(kBeep, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/thunder") == 0)
    {
        nw_SendAction(kThunder, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/horn") == 0)
    {
        nw_SendAction(kHorn, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/flight") == 0)
    {
        nw_SendAction(kDragon, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/flute") == 0)
    {
        nw_SendAction(kFlute, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/scream") == 0)
    {
        nw_SendAction(kScream, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }
    // Dave
    if (strcmp(playerText, "/laugh") == 0)
    {
        nw_SendAction(kLichLaugh, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/splash") == 0)
    {
        nw_SendAction(kSplash, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/shark") == 0)
    {
        nw_SendAction(kJaws, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }
    // Dave^
    if (strcmp(playerText, "/mdeath") == 0)
    {
        nw_SendAction(kGasp, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/fdeath") == 0)
    {
        nw_SendAction(kFemaleGasp, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }
    /*
    if (strcmp(playerText,"/afk")==0)
    {
        nw_SendAction(kAFK, kHighPriority, kSendNow,false);
        strcpy(playerText,"");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText,"/gkarma")==0)
    {
            if (strcmp(systemMessage,"")==0)
        {
            strcpy(playerText,"");
            gr_RenderTextLine();
            return;
        }

        strcpy(numStr1,systemMessage);

        tb_MakeLowerCase(numStr1);


    }

    if ((playerText[0]=='/') && (playerText[1]=='r') && (playerText[2]=='o') && (playerText[3]=='l') && (playerText[4]=='l'))
    {
        int dieNum;
        int dieKind;
        tb_CopyStringAt(playerText,countStr, 7);
        tb_StringToNum(countStr,&count);

        strcpy(playerText,"");
        gr_RenderTextLine();
        return;
    }


    if (strcmp(playerText,"/curse")==0)

    {
        targetMode=kGMCurse;
        strcpy(playerText,"");
        gr_RenderTextLine();
        return;
    }
    */

    // dev
    if ((playerText[0] == '/') && (playerText[1] == 'd') && (playerText[2] == 'e') && (playerText[3] == 'v'))
    {
        nw_SendAction(kDev, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/good") == 0)
    {
        nw_SendAction(kGoodChar, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/evil") == 0)
    {
        nw_SendAction(kEvilChar, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/meet next") == 0)
    {
        nw_SendAction(kMeetNext, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/meet last") == 0)
    {
        nw_SendAction(kMeetLast, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    // /guild x
    if ((playerText[0] == '/') && (playerText[1] == 'g') && (playerText[2] == 'u') && (playerText[3] == 'i') && (playerText[4] == 'l') && (playerText[5] == 'd')) // mod 8/25
    {
        tb_CopyStringAt(playerText, systemMessage, 7);

        if (strlen(systemMessage) < 48)
            nw_SendGuildToHost(systemMessage);

        strcpy(playerText, "");

        gr_RenderTextLine();

        return;
    }

    // /sign x
    if ((playerText[0] == '/') && (playerText[1] == 's') && (playerText[2] == 'i') && (playerText[3] == 'g') && (playerText[4] == 'n')) // mod 8/25
    {
        tb_CopyStringAt(playerText, systemMessage, 6);

        if (strlen(systemMessage) < kCommandStringMaxLength)
            nw_SendSignToHost(systemMessage);

        strcpy(playerText, "");

        gr_RenderTextLine();

        return;
    }

    // msay x
    if ((playerText[0] == '/') && (playerText[1] == 'm') && (playerText[2] == 's') && (playerText[3] == 'a') && (playerText[4] == 'y'))
    {
        tb_CopyStringAt(playerText, systemMessage, 6);

        if (strlen(systemMessage) < kCommandStringMaxLength)
            nw_SendMsayToHost(systemMessage);

        targetMode = kMsayTarget;

        strcpy(playerText, "");

        gr_RenderTextLine();

        return;
    }

    // note x
    if ((playerText[0] == '/') && (playerText[1] == 'n') && (playerText[2] == 'o') && (playerText[3] == 't') && (playerText[4] == 'e'))
    {
        tb_CopyStringAt(playerText, systemMessage, 6);

        if (strlen(systemMessage) < kCommandStringMaxLength)
            nw_SendNoteToHost(systemMessage);

        strcpy(playerText, "");

        gr_RenderTextLine();

        return;
    }

    // hall x
    if ((playerText[0] == '/') && (playerText[1] == 'h') && (playerText[2] == 'a') && (playerText[3] == 'l') && (playerText[4] == 'l')) // mod 8/25
    {
        tb_CopyStringAt(playerText, systemMessage, 6);

        if (strlen(systemMessage) < kCommandStringMaxLength)
            nw_SendHallToHost(systemMessage);

        strcpy(playerText, "");

        gr_RenderTextLine();

        return;
    }

    // tname x
    if ((playerText[0] == '/') && (playerText[1] == 't') && (playerText[2] == 'n') && (playerText[3] == 'a') && (playerText[4] == 'm') && (playerText[5] == 'e')) // mod 8/25
    {
        // if (pl_AuthorizedTo(player[i].creatureIndex,kIsApprenticeGM)==false)//Dave add 11-05-2010

        tb_CopyStringAt(playerText, systemMessage, 7);
        if (strlen(systemMessage) < 48)
            nw_SendNameChangeToHost(systemMessage, 0);

        strcpy(playerText, "");

        gr_RenderTextLine();

        return;
    }

    // pname x
    if ((playerText[0] == '/') && (playerText[1] == 'p') && (playerText[2] == 'n') && (playerText[3] == 'a') && (playerText[4] == 'm') && (playerText[5] == 'e')) // mod 8/25
    {
        tb_CopyStringAt(playerText, systemMessage, 7);

        if (strlen(systemMessage) < 48)
            nw_SendNameChangeToHost(systemMessage, 1);

        strcpy(playerText, "");

        gr_RenderTextLine();

        return;
    }

    // title x
    if ((playerText[0] == '/') && (playerText[1] == 't') && (playerText[2] == 'i') && (playerText[3] == 't') && (playerText[4] == 'l') && (playerText[5] == 'e')) // mod 8/25
    {
        tb_CopyStringAt(playerText, systemMessage, 7);

        if (strlen(systemMessage) < 48)
            nw_SendCustomTitleToHost(systemMessage);

        strcpy(playerText, "");

        gr_RenderTextLine();

        return;
    }

    // exp
    if ((playerText[0] == '/') && (playerText[1] == 'e') && (playerText[2] == 'x') && (playerText[3] == 'p')) // mod 8/25
    {
        tb_CopyStringAt(playerText, systemMessage, 5);

        if (strlen(systemMessage) < 48)
            nw_SendExpToHost(systemMessage);

        strcpy(playerText, "");

        gr_RenderTextLine();

        return;
    }

    // rexp
    if ((playerText[0] == '/') && (playerText[1] == 'r') && (playerText[2] == 'e') && (playerText[3] == 'x') && (playerText[4] == 'p')) // mod 8/25
    {
        tb_CopyStringAt(playerText, systemMessage, 6);

        if (strlen(systemMessage) < 48)
            nw_SendRExpToHost(systemMessage);

        strcpy(playerText, "");

        gr_RenderTextLine();

        return;
    }

    // whisper
    if ((playerText[0] == '/') && (playerText[1] == 'w') && (playerText[2] == 'h') && (playerText[3] == 'i') && (playerText[4] == 's') && (playerText[5] == 'p') && (playerText[6] == 'e') && (playerText[7] == 'r'))
    {
        tb_CopyStringAt(playerText, systemMessage, 9);
        // if (strlen(systemMessage)<48)
        nw_SendWhisperToHost(systemMessage);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    // if ((playerText[0]=='/') && (playerText[1]=='m') && (playerText[2]=='s') && (playerText[3]=='g') && (playerText[4]=='1')) // mod 8/25
    // {
    // tb_CopyStringAt(playerText,systemMessage, 6);
    // if (strlen(systemMessage)<kStringLength)
    // nw_SendMsgToHost(1,systemMessage);
    // strcpy(playerText,"");
    // gr_RenderTextLine();
    // return;
    // }

    // if ((playerText[0]=='/') && (playerText[1]=='m') && (playerText[2]=='s') && (playerText[3]=='g') && (playerText[4]=='2')) // mod 8/25
    // {
    // tb_CopyStringAt(playerText,systemMessage, 6);
    // if (strlen(systemMessage)<kStringLength)
    // nw_SendMsgToHost(2,systemMessage);
    // strcpy(playerText,"");
    // gr_RenderTextLine();
    // return;
    // }

    // if ((playerText[0]=='/') && (playerText[1]=='m') && (playerText[2]=='s') && (playerText[3]=='g') && (playerText[4]=='3')) // mod 8/25
    // {
    // tb_CopyStringAt(playerText,systemMessage, 6);
    // if (strlen(systemMessage)<kStringLength)
    // nw_SendMsgToHost(3,systemMessage);
    // strcpy(playerText,"");
    // gr_RenderTextLine();
    // return;
    // }

    // owner
    if ((playerText[0] == '/') && (playerText[1] == 'o') && (playerText[2] == 'w') && (playerText[3] == 'n') && (playerText[4] == 'e') && (playerText[5] == 'r')) // mod 8/25
    {
        tb_CopyStringAt(playerText, systemMessage, 7);

        if (strlen(systemMessage) < 48)
            nw_SendGiftToHost(systemMessage);

        strcpy(playerText, "");

        gr_RenderTextLine();

        return;
    }

    // meet
    if ((playerText[0] == '/') && (playerText[1] == 'm') && (playerText[2] == 'e') && (playerText[3] == 'e') && (playerText[4] == 't'))
    {
        tb_CopyStringAt(playerText, systemMessage, 6);

        if (strlen(systemMessage) < 15)
            nw_SendMeetToHost(systemMessage, false);
        else
            tx_AddText(kInvalidPlayerNameMsg);

        strcpy(playerText, "");

        gr_RenderTextLine();

        return;
    }

    // summon
    if ((playerText[0] == '/') && (playerText[1] == 's') && (playerText[2] == 'u') && (playerText[3] == 'm') && (playerText[4] == 'm') && (playerText[5] == 'o') && (playerText[6] == 'n'))
    {
        tb_CopyStringAt(playerText, systemMessage, 8);

        if (strlen(systemMessage) < 15)
            nw_SendSummonToHost(systemMessage, 1);
        else
            tx_AddText(kInvalidPlayerNameMsg);

        strcpy(playerText, "");

        gr_RenderTextLine();

        return;
    }

    // return
    if ((playerText[0] == '/') && (playerText[1] == 'r') && (playerText[2] == 'e') && (playerText[3] == 't') && (playerText[4] == 'u') && (playerText[5] == 'r') && (playerText[6] == 'n'))
    {
        tb_CopyStringAt(playerText, systemMessage, 8);

        if (strlen(systemMessage) < 15)
            nw_SendSummonToHost(systemMessage, 2);
        else
            tx_AddText(kInvalidPlayerNameMsg);

        strcpy(playerText, "");

        gr_RenderTextLine();

        return;
    }

    // ann
    if (playerText[0] == '/' && playerText[1] == 'a' && playerText[2] == 'n' && playerText[3] == 'n') // /ann
    {
        tb_CopyStringAt(playerText, systemMessage, 5);
        nw_SendAnnounceToHost(systemMessage);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    // tmeet
    if ((playerText[0] == '/') && (playerText[1] == 't') && (playerText[2] == 'm') && (playerText[3] == 'e') && (playerText[4] == 'e') && (playerText[5] == 't')) // tmeet
    {
        tb_CopyStringAt(playerText, systemMessage, 7);

        if (strlen(systemMessage) < 15)
            nw_SendMeetToHost(systemMessage, true);
        else
            tx_AddText(kInvalidPlayerNameMsg);

        strcpy(playerText, "");

        gr_RenderTextLine();

        return;
    }

    // bug
    if ((playerText[0] == '/') && (playerText[1] == 'b') && (playerText[2] == 'u') && (playerText[3] == 'g'))
    {
        tb_CopyStringAt(playerText, systemMessage, 4);
        nw_SendBugTextToHost(systemMessage);
        strcpy(playerText, "");
        tx_AddText(kCommentLoggedMsg);
        gr_RenderTextLine();
        return;
    }

    // all
    if ((playerText[0] == '/') && (playerText[1] == 'a') && (playerText[2] == 'l') && (playerText[3] == 'l') && (playerText[4] == ' '))
    {
        tb_CopyStringAt(playerText, systemMessage, 5);
        nw_SendBroadcastTextToHost(systemMessage);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/sharing on") == 0)
    {
        nw_SendAction(kSharingOn, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        tx_AddText(kSharingOnMsg);
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/sharing off") == 0)
    {
        nw_SendAction(kSharingOff, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        tx_AddText(kSharingOffMsg);
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/sharing status") == 0)
    {
        nw_SendAction(kSharingStatus, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/retaliate on") == 0)
    {
        nw_SendAction(kRetaliateOn, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        tx_AddText(kRetaliateOnMsg);
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/retaliate off") == 0)
    {
        nw_SendAction(kRetaliateOff, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        tx_AddText(kRetaliateOffMsg);
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/retaliate status") == 0)
    {
        nw_SendAction(kRetaliateStatus, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/orbOfSeeing on") == 0 || strcmp(playerText, "/orb on") == 0)
    {
        nw_SendAction(kOrbOfSeeingEnabled, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        tx_AddText(kOrbOfSeeingEnabledMessage);
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/orbOfSeeing off") == 0 || strcmp(playerText, "/orb off") == 0)
    {
        nw_SendAction(kOrbOfSeeingDisabled, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        tx_AddText(kOrbOfSeeingDisabledMessage);
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/orbOfSeeing status") == 0 || strcmp(playerText, "/orb status") == 0)
    {
        nw_SendAction(kOrbOfSeeingStatus, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    // if (strcmp(playerText,"/return")==0)
    // {
    // nw_SendAction(kReturn, kHighPriority, kSendNow,false);
    // strcpy(playerText,"");
    // gr_RenderTextLine();
    // }

    if (strcmp(playerText, "/users") == 0)
    {
        nw_SendAction(kUsers, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/status") == 0)
    {
        nw_SendAction(kStatus, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/pos") == 0)
    {
        nw_SendAction(kPosition, kHighPriority, kSendNow, false);

        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/stealth on") == 0)
    {
        nw_SendAction(kStealthOn, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/stealth off") == 0)
    {
        nw_SendAction(kStealthOff, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/notrack on") == 0)
    {
        nw_SendAction(kNoTrackOn, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/notrack off") == 0)
    {
        nw_SendAction(kNoTrackOff, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/autolock on") == 0)
    {
        nw_SendAction(kAutoLockOn, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/autolock off") == 0)
    {
        nw_SendAction(kAutoLockOff, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/godmode on") == 0)
    {
        nw_SendAction(kGodModeOn, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/godmode off") == 0)
    {
        nw_SendAction(kGodModeOff, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/nodeath on") == 0)
    {
        nw_SendAction(kNoDeathOn, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/nodeath off") == 0)
    {
        nw_SendAction(kNoDeathOff, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/poisonImmunity on") == 0)
    {
        nw_SendAction(kPoisonImmunityOn, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/poisonImmunity off") == 0)
    {
        nw_SendAction(kPoisonImmunityOff, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/attackable on") == 0)
    {
        nw_SendAction(kAttackableOn, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/attackable off") == 0)
    {
        nw_SendAction(kAttackableOff, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    //-------------------------------------

    //-------------------------------------

    if (strcmp(playerText, "/fx") == 0)
    {
        nw_SendAction(kGetFX, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/clear") == 0)
    {
        nw_SendAction(kKillFX, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }
    //-------------------------------------

    // spawn
    if ((playerText[0] == '/') && (playerText[1] == 's') && (playerText[2] == 'p') && (playerText[3] == 'a') && (playerText[4] == 'w') && (playerText[5] == 'n') && (playerText[6] == ' '))
    {

        if ((playerText[8] == '\0') || (playerText[8] == ' '))
        {
            tb_CopyStringAt(playerText, countStr1, 7);
            numStr1[0] = countStr1[0];
            numStr1[1] = '\0';
            tb_StringToNum(numStr1, &count1);
            tb_CopyStringAt(playerText, countStr, 9);
            tb_StringToNum(countStr, &count);
            nw_SendGMCommand(0, count1, count);
            strcpy(playerText, "");
            gr_RenderTextLine();
            count = 1;
            return;
        }

        if ((playerText[9] == '\0') || (playerText[9] == ' '))
        {
            tb_CopyStringAt(playerText, countStr1, 7);
            numStr1[0] = countStr1[0];
            numStr1[1] = countStr1[1];
            numStr1[2] = '\0';
            tb_StringToNum(numStr1, &count1);
            tb_CopyStringAt(playerText, countStr, 10);
            tb_StringToNum(countStr, &count);
            nw_SendGMCommand(0, count1, count);
            strcpy(playerText, "");
            gr_RenderTextLine();
            count = 1;
            return;
        }

        if ((playerText[10] == '\0') || (playerText[10] == ' '))
        {
            tb_CopyStringAt(playerText, countStr1, 7);
            numStr1[0] = countStr1[0];
            numStr1[1] = countStr1[1];
            numStr1[2] = countStr1[2];
            numStr1[3] = '\0';
            tb_StringToNum(numStr1, &count1);
            tb_CopyStringAt(playerText, countStr, 11);
            tb_StringToNum(countStr, &count);
            nw_SendGMCommand(0, count1, count);
            strcpy(playerText, "");
            gr_RenderTextLine();
            count = 1;
            return;
        }

        if ((playerText[11] == '\0') || (playerText[11] == ' '))
        {
            tb_CopyStringAt(playerText, countStr1, 7);
            numStr1[0] = countStr1[0];
            numStr1[1] = countStr1[1];
            numStr1[2] = countStr1[2];
            numStr1[3] = countStr1[3];
            numStr1[4] = '\0';
            tb_StringToNum(numStr1, &count1);
            tb_CopyStringAt(playerText, countStr, 12);
            tb_StringToNum(countStr, &count);
            nw_SendGMCommand(0, count1, count);
            strcpy(playerText, "");
            gr_RenderTextLine();
            count = 1;
            return;
        }
    }

    // go
    if (strstr(playerText, "/go "))
    {
        tb_CopyStringAt(playerText, countStr, 4);
        numStr1[0] = countStr[0];
        numStr1[1] = countStr[1];
        numStr1[2] = countStr[2];
        numStr1[3] = countStr[3];
        numStr1[4] = '\0';
        numStr2[0] = countStr[5];
        numStr2[1] = countStr[6];
        numStr2[2] = countStr[7];
        numStr2[3] = countStr[8];
        numStr2[4] = '\0';
        tb_StringToNum(numStr1, &num1);
        tb_StringToNum(numStr2, &num2);
        nw_SendGMCommand(1, num1, num2);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    // create
    if ((playerText[0] == '/') && (playerText[1] == 'c') && (playerText[2] == 'r') && (playerText[3] == 'e') && (playerText[4] == 'a') && (playerText[5] == 't') && (playerText[6] == 'u') && (playerText[7] == 'r') && (playerText[8] == 'e') && (playerText[9] == ' '))
    {
        if ((playerText[11] == '\0') || (playerText[11] == ' '))
        {
            tb_CopyStringAt(playerText, countStr1, 10);
            numStr1[0] = countStr1[0];
            numStr1[1] = '\0';
            tb_StringToNum(numStr1, &count1);
            tb_CopyStringAt(playerText, countStr, 12);
            tb_StringToNum(countStr, &count);
            nw_SendGMCommand(2, count1, count);
            strcpy(playerText, "");
            gr_RenderTextLine();
            count = 1;
            return;
        }

        if ((playerText[12] == '\0') || (playerText[12] == ' '))
        {
            tb_CopyStringAt(playerText, countStr1, 10);
            numStr1[0] = countStr1[0];
            numStr1[1] = countStr1[1];
            numStr1[2] = '\0';
            tb_StringToNum(numStr1, &count1);
            tb_CopyStringAt(playerText, countStr, 13);
            tb_StringToNum(countStr, &count);
            nw_SendGMCommand(2, count1, count);
            strcpy(playerText, "");
            gr_RenderTextLine();
            count = 1;
            return;
        }

        if ((playerText[13] == '\0') || (playerText[13] == ' '))
        {
            tb_CopyStringAt(playerText, countStr1, 10);
            numStr1[0] = countStr1[0];
            numStr1[1] = countStr1[1];
            numStr1[2] = countStr1[2];
            numStr1[3] = '\0';
            tb_StringToNum(numStr1, &count1);
            tb_CopyStringAt(playerText, countStr, 14);
            tb_StringToNum(countStr, &count);
            nw_SendGMCommand(2, count1, count);
            strcpy(playerText, "");
            gr_RenderTextLine();
            count = 1;
            return;
        }
        return;
    }

    // banish
    if ((playerText[0] == '/') && (playerText[1] == 'b') && (playerText[2] == 'a') && (playerText[3] == 'n') && (playerText[4] == 'i') && (playerText[5] == 's') && (playerText[6] == 'h') && (playerText[7] == ' '))
    {

        tb_CopyStringAt(playerText, countStr1, 8);
        tb_StringToNum(countStr1, &count);
        nw_SendGMCommand(18, 0, count);
        strcpy(playerText, "");
        gr_RenderTextLine();
        count = 1;
        return;
    }

    // morph
    if ((playerText[0] == '/') && (playerText[1] == 'm') && (playerText[2] == 'o') && (playerText[3] == 'r') && (playerText[4] == 'p') && (playerText[5] == 'h'))
    {
        tb_CopyStringAt(playerText, countStr, 7);
        tb_StringToNum(countStr, &count);
        nw_SendGMCommand(3, count, 0);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    // drop
    if ((playerText[0] == '/') && (playerText[1] == 'd') && (playerText[2] == 'r') && (playerText[3] == 'o') && (playerText[4] == 'p'))
    {
        tb_CopyStringAt(playerText, countStr, 6);
        tb_StringToNum(countStr, &count);
        nw_SendGMCommand(4, count, 0);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    // decay
    if ((playerText[0] == '/') && (playerText[1] == 'd') && (playerText[2] == 'e') && (playerText[3] == 'c') && (playerText[4] == 'a') && (playerText[5] == 'y'))
    {
        tb_CopyStringAt(playerText, countStr, 7);
        tb_StringToNum(countStr, &count);
        nw_SendGMCommand(5, count, 0);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    // lock
    if ((playerText[0] == '/') && (playerText[1] == 'l') && (playerText[2] == 'o') && (playerText[3] == 'c') && (playerText[4] == 'k') && (playerText[5] == ' '))
    {
        tb_CopyStringAt(playerText, countStr, 6);
        tb_StringToNum(countStr, &count);
        nw_SendGMCommand(6, count, 0);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    // trap
    if ((playerText[0] == '/') && (playerText[1] == 't') && (playerText[2] == 'r') && (playerText[3] == 'a') && (playerText[4] == 'p'))
    {
        tb_CopyStringAt(playerText, countStr, 6);
        tb_StringToNum(countStr, &count);
        nw_SendGMCommand(7, count, 0);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    // prop
    if ((playerText[0] == '/') && (playerText[1] == 'p') && (playerText[2] == 'r') && (playerText[3] == 'o') && (playerText[4] == 'p'))
    {
        tb_CopyStringAt(playerText, countStr, 6);
        tb_StringToNum(countStr, &count);
        nw_SendGMCommand(8, count, 0);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    // Track
    if ((playerText[0] == '/') && (playerText[1] == 't') && (playerText[2] == 'r') && (playerText[3] == 'a') && (playerText[4] == 'c') && (playerText[5] == 'k') && (playerText[6] == 's'))
    {
        tb_CopyStringAt(playerText, countStr, 8);
        tb_StringToNum(countStr, &count);
        nw_SendGMCommand(9, count, 0);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    // Npc
    if ((playerText[0] == '/') && (playerText[1] == 'n') && (playerText[2] == 'p') && (playerText[3] == 'c'))
    {
        tb_CopyStringAt(playerText, countStr, 5);
        numStr1[0] = countStr[0];
        i = 0;
        for (j = 0; j <= strlen(countStr); j++)
        {
            if (countStr[j] == ',')
                break;

            numStr1[i] = countStr[j];
            i++;
        }
        j++;
        numStr1[i] = '\0';
        i = 0;

        for (j = j; j <= strlen(countStr); j++)
        {
            numStr2[i] = countStr[j];
            i++;
        }

        numStr2[i] = '\0';
        tb_StringToNum(numStr1, &num1);
        tb_StringToNum(numStr2, &num2);
        nw_SendGMCommand(10, num1, num2);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    // speed
    if ((playerText[0] == '/') && (playerText[1] == 's') && (playerText[2] == 'p') && (playerText[3] == 'e') && (playerText[4] == 'e') && (playerText[5] == 'd'))
    {
        tb_CopyStringAt(playerText, countStr, 7);
        tb_StringToNum(countStr, &count);
        nw_SendGMCommand(15, count, 0);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    // guild
    if ((playerText[0] == '/') && (playerText[1] == 'h') && (playerText[2] == 'g') && (playerText[3] == 'u') && (playerText[4] == 'i') && (playerText[5] == 'l') && (playerText[6] == 'd'))
    {
        tb_CopyStringAt(playerText, countStr, 8);
        nw_SendHallGuildToServer(countStr);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    // hextra
    if ((playerText[0] == '/') && (playerText[1] == 'h') && (playerText[2] == 'e') && (playerText[3] == 'x') && (playerText[4] == 't') && (playerText[5] == 'r') && (playerText[6] == 'a'))
    {
        tb_CopyStringAt(playerText, countStr, 8);
        tb_StringToNum(countStr, &count);
        nw_SendGMCommand(12, count, 0);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    // gmspawn
    if ((playerText[0] == '/') && (playerText[1] == 'g') && (playerText[2] == 'm') && (playerText[3] == 's') && (playerText[4] == 'p') && (playerText[5] == 'a') && (playerText[6] == 'w') && (playerText[7] == 'n') && (playerText[8] == ' '))
    {
        if ((playerText[10] == '\0') || (playerText[10] == ' '))
        {
            tb_CopyStringAt(playerText, countStr1, 9);
            numStr1[0] = countStr1[0];
            numStr1[1] = '\0';
            tb_StringToNum(numStr1, &count1);
            tb_CopyStringAt(playerText, countStr, 11);
            tb_StringToNum(countStr, &count);
            nw_SendGMCommand(14, count1, count);
            strcpy(playerText, "");
            gr_RenderTextLine();
            count = 1;
            return;
        }

        if ((playerText[11] == '\0') || (playerText[11] == ' '))
        {
            tb_CopyStringAt(playerText, countStr1, 9);
            numStr1[0] = countStr1[0];
            numStr1[1] = countStr1[1];
            numStr1[2] = '\0';
            tb_StringToNum(numStr1, &count1);
            tb_CopyStringAt(playerText, countStr, 12);
            tb_StringToNum(countStr, &count);
            nw_SendGMCommand(14, count1, count);
            strcpy(playerText, "");
            gr_RenderTextLine();
            count = 1;
            return;
        }

        if ((playerText[12] == '\0') || (playerText[12] == ' '))
        {
            tb_CopyStringAt(playerText, countStr1, 9);
            numStr1[0] = countStr1[0];
            numStr1[1] = countStr1[1];
            numStr1[2] = countStr1[2];
            numStr1[3] = '\0';
            tb_StringToNum(numStr1, &count1);
            tb_CopyStringAt(playerText, countStr, 13);
            tb_StringToNum(countStr, &count);
            nw_SendGMCommand(14, count1, count);
            strcpy(playerText, "");
            gr_RenderTextLine();
            count = 1;
            return;
        }

        if ((playerText[13] == '\0') || (playerText[13] == ' '))
        {
            tb_CopyStringAt(playerText, countStr1, 9);
            numStr1[0] = countStr1[0];
            numStr1[1] = countStr1[1];
            numStr1[2] = countStr1[2];
            numStr1[3] = countStr1[3];
            numStr1[4] = '\0';
            tb_StringToNum(numStr1, &count1);
            tb_CopyStringAt(playerText, countStr, 14);
            tb_StringToNum(countStr, &count);
            nw_SendGMCommand(14, count1, count);
            strcpy(playerText, "");
            gr_RenderTextLine();
            count = 1;
            return;
        }
    }

    // dnpc
    if ((playerText[0] == '/') && (playerText[1] == 'd') && (playerText[2] == 'n') && (playerText[3] == 'p') && (playerText[4] == 'c'))
    {
        tb_CopyStringAt(playerText, countStr, 6);
        tb_StringToNum(countStr, &count);
        nw_SendGMCommand(16, count, 0);
        strcpy(playerText, "");
        gr_RenderTextLine();
        targetMode = kDressupTarget;
        return;
    }

    // dred
    if ((playerText[0] == '/') && (playerText[1] == 'd') && (playerText[2] == 'r') && (playerText[3] == 'e') && (playerText[4] == 'd'))
    {
        tb_CopyStringAt(playerText, countStr, 6);
        tb_StringToNum(countStr, &count);
        nw_SendGMCommand(17, count, 0);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    // mdred
    if ((playerText[0] == '/') && (playerText[1] == 'm') && (playerText[2] == 'd') && (playerText[3] == 'r') && (playerText[4] == 'e') && (playerText[5] == 'd'))
    {
        tb_CopyStringAt(playerText, countStr, 7);
        tb_StringToNum(countStr, &count);
        nw_SendGMCommand(19, count, 0);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    // Set own skin tone
    if ((playerText[0] == '/') && (playerText[1] == 's') && (playerText[2] == 'k') && (playerText[3] == 'i') && (playerText[4] == 'n') && (playerText[5] == 't') && (playerText[6] == 'o') && (playerText[7] == 'n') && (playerText[8] == 'e'))
    {
        tb_CopyStringAt(playerText, countStr, 10);
        tb_StringToNum(countStr, &count);
        nw_SendGMCommand(20, count, 0);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    // Set npc skin tone
    if ((playerText[0] == '/') && (playerText[1] == 'd') && (playerText[2] == 's') && (playerText[3] == 'k') && (playerText[4] == 'i') && (playerText[5] == 'n') && (playerText[6] == 't') && (playerText[7] == 'o') && (playerText[8] == 'n') && (playerText[9] == 'e'))
    {
        tb_CopyStringAt(playerText, countStr, 11);
        tb_StringToNum(countStr, &count);
        nw_SendGMCommand(21, count, 0);
        strcpy(playerText, "");
        gr_RenderTextLine();
        targetMode = kSkinToneTarget;
        return;
    }

#ifdef _SERVER
    if (strcmp(playerText, "/id") == 0)
    {
        tb_NumToString(map[mapToScreenRow[90] + playerRow][mapToScreenRow[90] + playerCol], countStr);
        gr_AddText(countStr, false, true);
        strcpy(playerText, "");
        gr_RenderTextLine();
    }

#endif

    // #ifdef _DEBUGGING
    // if (strcmp(playerText,"/pos")==0)
    // {
    // numtostring((mapToScreenRow[90]+playerRow),countStr);
    // gr_AddText(countStr,false,true);
    // numtostring((mapToScreenRow[90]+playerCol),countStr);
    // gr_AddText(countStr,false,true);
    // strcpy(playerText,"");
    // }
    // #endif

#ifdef _SERVER
    if (strcmp(playerText, "/opos") == 0)
    {
        tb_NumToString((playerRow), countStr);
        gr_AddText(countStr, false, true);
        tb_NumToString((playerCol), countStr);
        gr_AddText(countStr, false, true);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

#endif

    if (strcmp(playerText, "/hchest") == 0)
    {
        nw_SendGMCommand(11, 0, 0);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/hclear") == 0)
    {
        nw_SendGMCommand(13, 0, 0);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

#ifdef _SERVER
    if (strcmp(playerText, "/save") == 0)
    {
        for (row = 1; row < (kMapHeight - 1); row++)
            for (col = 1; col < (kMapWidth - 1); col++)
            {

                if ((map[row][col] == 535) && canSwimIn[map[row][col + 1]])
                    map[row][col + 1] = 275;

                if ((map[row][col] == 535) && canSwimIn[map[row + 1][col]])
                    map[row + 1][col] = 275;

                if ((map[row][col] == 535) && canSwimIn[map[row][col - 1]])
                    map[row][col - 1] = 275;

                if ((map[row][col] == 535) && canSwimIn[map[row - 1][col]])
                    map[row - 1][col] = 275;
            }

        // fi_SaveGuildHalls();
        tb_OpenOutputFile("Oberin World 2", false);

        tb_WriteToFile(&map[0], sizeof(map));

        tb_CloseFile();

        strcpy(playerText, "");

        gr_RenderTextLine();

        /*FSMakeFSSpec(AppFSSpec.vRefNum, AppFSSpec.parID, "world 2", &worldFSSpec);
        e=FSpOp}F (&worldFSSpec, fsCurPerm, &refNum);
        e=SetFPos(refNum, fsFromStart,0);
        s=(kMapHeight*2)*700;
        for (row=0;row<kMapHeight;row=row+700)
            {
                e = FSWrite(refNum, &s, &map[row][0]);
            }
        e   =   FSClose(refNum);
        strcpy(playerText,"");*/
    }

#endif

    // if (strcmp(playerText,"/i")==0)
    // {
    // nw_SendAction(kRefreshInventory, kHighPriority, kSendNow,true);
    // strcpy(playerText,"");
    // ClearPlayerAction();
    // return;
    // }

    //-------------- player command line --------------

    if (playerText[0] == '/') // convert command line to lower case
    {
        tb_DeleteStringPadding(playerText);

        for (i = 0; i < strlen(playerText); i++)
            if (((int)playerText[i] >= 65) && ((int)playerText[i] <= 90)) // make item name lower case
                playerText[i] = (char)((int)playerText[i] + 32);
    }

    if (strcmp(playerText, "/help") == 0)
    {
        nw_SendAction(kHelp, kHighPriority, kSendNow, false);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strncmp(playerText, "/help ", 6) == 0)
    {
        nw_SendTextToHost(playerText);
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    //----------------------------- skills

    if (!playerDead)
    {

        if (strcmp(playerText, "/alchemy/cleric") == 0)
        {
            sk_UseSkill(kAlchemyCleric);
            strcpy(playerText, "");
            gr_RenderTextLine();
            return;
        }

        if (strcmp(playerText, "/alchemy/druid") == 0)
        {
            sk_UseSkill(kAlchemyDruid);
            strcpy(playerText, "");
            gr_RenderTextLine();
            return;
        }

        if (strcmp(playerText, "/enchanting") == 0)
        {
            sk_UseSkill(kEnchanting);
            strcpy(playerText, "");
            gr_RenderTextLine();
            return;
        }

        if (strcmp(playerText, "/poisoning") == 0)
        {
            sk_UseSkill(kPoisoning);
            strcpy(playerText, "");
            gr_RenderTextLine();
            return;
        }

        if (strcmp(playerText, "/anatomy") == 0)
        {
            sk_UseSkill(kAnatomy);
            strcpy(playerText, "");
            gr_RenderTextLine();
            return;
        }

        if (strcmp(playerText, "/blacksmithing") == 0)
        {
            sk_UseSkill(kBlacksmithing);
            strcpy(playerText, "");
            gr_RenderTextLine();
            return;
        }

        if (strcmp(playerText, "/cooking") == 0)
        {
            sk_UseSkill(kCooking);
            strcpy(playerText, "");
            gr_RenderTextLine();
            return;
        }

        if (strcmp(playerText, "/detecting hidden") == 0)
        {
            sk_UseSkill(kDetectingHidden);
            strcpy(playerText, "");
            gr_RenderTextLine();
            return;
        }

        if (strcmp(playerText, "/fishing") == 0)
        {
            sk_UseSkill(kFishing);
            strcpy(playerText, "");
            gr_RenderTextLine();
            return;
        }

        if (strcmp(playerText, "/healing") == 0)
        {
            sk_UseSkill(kHealing);
            strcpy(playerText, "");
            gr_RenderTextLine();
            return;
        }

        if (strcmp(playerText, "/hiding") == 0)
        {
            sk_UseSkill(kHiding);
            strcpy(playerText, "");
            gr_RenderTextLine();
            return;
        }

        if (strcmp(playerText, "/lockpicking") == 0)
        {
            sk_UseSkill(kLockpicking);
            strcpy(playerText, "");
            gr_RenderTextLine();
            return;
        }

        if (strcmp(playerText, "/lumberjacking") == 0)
        {
            sk_UseSkill(kLumberjacking);
            strcpy(playerText, "");
            gr_RenderTextLine();
            return;
        }

        if (strcmp(playerText, "/magery/cleric") == 0)
        {
            sk_UseSkill(kMageryCleric);
            strcpy(playerText, "");
            gr_RenderTextLine();
            return;
        }

        if (strcmp(playerText, "/magery/druid") == 0)
        {
            sk_UseSkill(kMageryDruid);
            strcpy(playerText, "");
            gr_RenderTextLine();
            return;
        }

        if (strcmp(playerText, "/magery/wizard") == 0)
        {
            sk_UseSkill(kMageryWizard);
            strcpy(playerText, "");
            gr_RenderTextLine();
            return;
        }

        if (strcmp(playerText, "/meditation") == 0)
        {
            sk_UseSkill(kMeditation);
            strcpy(playerText, "");
            gr_RenderTextLine();
            return;
        }

        if (strcmp(playerText, "/special/fighter") == 0)
        {
            sk_UseSkill(kSpecialFighter);
            strcpy(playerText, "");
            gr_RenderTextLine();
            return;
        }

        if (strcmp(playerText, "/special/ranger") == 0)
        {
            sk_UseSkill(kSpecialRanger);
            strcpy(playerText, "");
            gr_RenderTextLine();
            return;
        }

        if (strcmp(playerText, "/special/rogue") == 0)
        {
            sk_UseSkill(kSpecialRogue);
            strcpy(playerText, "");
            gr_RenderTextLine();
            return;
        }

        if (strcmp(playerText, "/mining") == 0)
        {
            sk_UseSkill(kMining);
            strcpy(playerText, "");
            gr_RenderTextLine();
            return;
        }

        if (strcmp(playerText, "/removing traps") == 0)
        {
            sk_UseSkill(kRemoveTrap);
            strcpy(playerText, "");
            gr_RenderTextLine();
            return;
        }

        if (strcmp(playerText, "/tailoring") == 0)
        {
            sk_UseSkill(kTailoringLeatherworking);
            strcpy(playerText, "");
            gr_RenderTextLine();
            return;
        }

        if (strcmp(playerText, "/enchanting") == 0)
        {
            sk_UseSkill(kEnchanting);
            strcpy(playerText, "");
            gr_RenderTextLine();
            return;
        }

        if (strcmp(playerText, "/tinkering") == 0)
        {
            sk_UseSkill(kTinkering);
            strcpy(playerText, "");
            gr_RenderTextLine();
            return;
        }

        if (strcmp(playerText, "/woodcrafting") == 0)
        {
            sk_UseSkill(kWoodworking);
            strcpy(playerText, "");
            gr_RenderTextLine();
            return;
        }

        if (strcmp(playerText, "/stealth") == 0)
        {
            sk_UseSkill(kStealth);
            strcpy(playerText, "");
            gr_RenderTextLine();
            return;
        }

        if (strcmp(playerText, "/taming") == 0)
        {
            sk_UseSkill(kTaming);
            strcpy(playerText, "");
            gr_RenderTextLine();
            return;
        }

        if (strcmp(playerText, "/tracking") == 0)
        {
            sk_UseSkill(kTracking);
            strcpy(playerText, "");
            gr_RenderTextLine();
            return;
        }

        if ((strcmp(playerText, "/get") == 0) && (playerDead == false))
        {
            strcpy(playerText, "");
            gr_RenderTextLine();
            ClearPlayerAction();

            if (standingOnContainer)
            {
                nw_SendAction(kPickUp, kNormalPriority, kCanWait, true);
                in_ClearPickUpPack();

                if (currentInfoDisplay == kPackContentsDisplay)
                {
                    currentInfoDisplay = kCharacterDisplay;
                    gr_RenderPlayerDisplay(true);
                }
            }

            return;
        }

        if (strcmp(playerText, "/insult") == 0)
        {
            nw_SendAction(kInsult, kNormalPriority, kCanWait, true);
            strcpy(playerText, "");
            gr_RenderTextLine();
            ClearPlayerAction();
            return;
        }
    }

    //----------------------------- path find on/off

    if (strcmp(playerText, "/map") == 0)
    {
        strcpy(playerText, "");
        gr_RenderTextLine();
        cm_WritePrefs();
        return;
    }

    if (strcmp(playerText, "/path on") == 0)
    {
        pathFind = true;
        strcpy(playerText, "");
        gr_RenderTextLine();
        cm_WritePrefs();
        return;
    }

    if (strcmp(playerText, "/path off") == 0)
    {
        pathFind = false;
        strcpy(playerText, "");
        gr_RenderTextLine();
        cm_WritePrefs();
        return;
    }

    if (strcmp(playerText, "/path toggle") == 0)
    {
        if (pathFind)
        {
            pathFind = false;
            cm_WritePrefs();
            strcpy(playerText, "");
            gr_RenderTextLine();
        }
        else
        {
            pathFind = true;
            cm_WritePrefs();
            strcpy(playerText, "");
            gr_RenderTextLine();
        }

        return;
    }

    //----------------------------- hud display on/off
    /*
    if (strcmp(playerText,"/hud on")==0)
        {
            hudOn=true;
            strcpy(playerText,"");
      cm_WritePrefs();
            return;
        }

    if (strcmp(playerText,"/hud off")==0)
        {
            hudOn=false;
            strcpy(playerText,"");
      cm_WritePrefs();
            return;
        }

    if (strcmp(playerText,"/hud toggle")==0)
        {
          if (hudOn)
            {
                hudOn=false;
          cm_WritePrefs();
                strcpy(playerText,"");
              }
            else
              {
                hudOn=true;
          cm_WritePrefs();
                strcpy(playerText,"");
              }
            return;
        }
    */
    //----------------------------- chat display

    //----------------------------- names display on/off

    if (strcmp(playerText, "/names on") == 0)
    {
        namesOn = true;
        strcpy(playerText, "");
        gr_RenderTextLine();
        cm_WritePrefs();
        return;
    }

    if (strcmp(playerText, "/names off") == 0)
    {
        namesOn = false;
        strcpy(playerText, "");
        gr_RenderTextLine();
        cm_WritePrefs();
        return;
    }

    if (strcmp(playerText, "/names toggle") == 0)
    {
        if (namesOn)
        {
            namesOn = false;
            cm_WritePrefs();
            strcpy(playerText, "");
            gr_RenderTextLine();
        }
        else
        {
            namesOn = true;
            cm_WritePrefs();
            strcpy(playerText, "");
            gr_RenderTextLine();
        }

        return;
    }

    // DICE ROLLS
    if (strcmp(playerText, "/flip") == 0 || strcmp(playerText, "/coinflip") == 0)
    {
        nw_SendAction(kCoinFlip, kNormalPriority, kCanWait, true);
        strcpy(playerText, "");
        gr_RenderTextLine();
        ClearPlayerAction();
        return;
    }

    if (strcmp(playerText, "/1d4") == 0)
    {
        nw_SendAction(k1d4, kNormalPriority, kCanWait, true);
        strcpy(playerText, "");
        gr_RenderTextLine();
        ClearPlayerAction();
        return;
    }

    if (strcmp(playerText, "/1d6") == 0)
    {
        nw_SendAction(k1d6, kNormalPriority, kCanWait, true);
        strcpy(playerText, "");
        gr_RenderTextLine();
        ClearPlayerAction();
        return;
    }

    if (strcmp(playerText, "/1d8") == 0)
    {
        nw_SendAction(k1d8, kNormalPriority, kCanWait, true);
        strcpy(playerText, "");
        gr_RenderTextLine();
        ClearPlayerAction();
        return;
    }

    if (strcmp(playerText, "/1d10") == 0)
    {
        nw_SendAction(k1d10, kNormalPriority, kCanWait, true);
        strcpy(playerText, "");
        gr_RenderTextLine();
        ClearPlayerAction();
        return;
    }

    if (strcmp(playerText, "/1d12") == 0)
    {
        nw_SendAction(k1d12, kNormalPriority, kCanWait, true);
        strcpy(playerText, "");
        gr_RenderTextLine();
        ClearPlayerAction();
        return;
    }

    if (strcmp(playerText, "/1d20") == 0)
    {
        nw_SendAction(k1d20, kNormalPriority, kCanWait, true);
        strcpy(playerText, "");
        gr_RenderTextLine();
        ClearPlayerAction();
        return;
    }

    if (strcmp(playerText, "/1d100") == 0)
    {
        nw_SendAction(k1d100, kNormalPriority, kCanWait, true);
        strcpy(playerText, "");
        gr_RenderTextLine();
        ClearPlayerAction();
        return;
    }

    if (strcmp(playerText, "/int") == 0)

    {
        nw_SendAction(kWisdomRoll, kNormalPriority, kCanWait, true);
        strcpy(playerText, "");
        gr_RenderTextLine();
        ClearPlayerAction();
        return;
    }

    if (strcmp(playerText, "/str") == 0)

    {
        nw_SendAction(kStrengthRoll, kNormalPriority, kCanWait, true);
        strcpy(playerText, "");
        gr_RenderTextLine();
        ClearPlayerAction();
        return;
    }

    if (strcmp(playerText, "/dex") == 0)

    {
        nw_SendAction(kDexRoll, kNormalPriority, kCanWait, true);
        strcpy(playerText, "");
        gr_RenderTextLine();
        ClearPlayerAction();
        return;
    }

    //----------------------------- chime effects on/off

    if (strcmp(playerText, "/chime on") == 0)
    {
        chimeOn = true;
        cm_WritePrefs();
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/chime off") == 0)
    {
        chimeOn = false;
        cm_WritePrefs();
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (strcmp(playerText, "/chime toggle") == 0)
    {
        if (chimeOn)
        {
            chimeOn = false;
            cm_WritePrefs();
            strcpy(playerText, "");
            gr_RenderTextLine();
        }
        else
        {
            chimeOn = true;
            cm_WritePrefs();
            strcpy(playerText, "");
            gr_RenderTextLine();
        }

        return;
    }

    // Bind command has been called, send the command to the player hotkey functions to execute
    if (strstr(playerText, "/bind "))
    {
        switch (plh_TryBindHotkey(playerText))
        {
        case 0:
            gr_AddText((char *)"Failed to bind hotkey.", false, true);
            break;
        case 1:
            break;
        default:
            gr_AddText((char *)"Unknown result binding hotkey.", false, true);
            break;
        }

        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    //----------------------------- music effects on/off
    /*
        if (strcmp(playerText,"/music on")==0)
            {
                musicOn=true;
          startMusic();
          cm_WritePrefs();
                strcpy(playerText,"");
          gr_RenderTextLine();
                return;
            }

        if (strcmp(playerText,"/music off")==0)
            {
                musicOn=false;
            if (theMusic!=NULL)
                StopMovie(theMusic);
          cm_WritePrefs();
                strcpy(playerText,"");
          gr_RenderTextLine();
                return;
            }

        if (strcmp(playerText,"/music toggle")==0)
            {
              if (musicOn)
                {
                    musicOn=false;
                if (theMusic!=NULL)
                    StopMovie(theMusic);
              cm_WritePrefs();
                    strcpy(playerText,"");
              gr_RenderTextLine();
                  }
                else
                  {
                    musicOn=true;
              startMusic();
              cm_WritePrefs();
                    strcpy(playerText,"");
              gr_RenderTextLine();
                  }
                return;
            }
    */
    //----------------------------- sound effects on/off
    /*
        if (strcmp(playerText,"/sound on")==0)
            {
                tb_SoundOn=true;
          cm_WritePrefs();
                strcpy(playerText,"");
          gr_RenderTextLine();
                return;
            }

        if (strcmp(playerText,"/sound off")==0)
            {
                tb_SoundOn=false;
          cm_WritePrefs();
                strcpy(playerText,"");
          gr_RenderTextLine();
                return;
            }

        if (strcmp(playerText,"/sound toggle")==0)
            {
              if (tb_SoundOn)
                {
                    tb_SoundOn=false;
              cm_WritePrefs();
                    strcpy(playerText,"");
              gr_RenderTextLine();
                  }
                else
                  {
                    tb_SoundOn=true;
              cm_WritePrefs();
                    strcpy(playerText,"");
              gr_RenderTextLine();
                  }
                return;
            }
    */
    //-----------------------------

    // if (strcmp(playerText,"/r")==0)
    // {
    // gr_AddText("Target the item in your inventory that you want to repair...");
    // targetMode=kInventoryTarget;
    // strcpy(playerText,"");
    // ClearPlayerAction();
    // return;
    // }

    if (playerAction == kGiving) //--------------------------------------------------------------------
    {
        count = 0;
        tb_StringToNum(playerText, &count);

        if (count < 1)
        {
            ClearPlayerAction();
            return;
        }

        tx_AddText(kTargetRecepientMsg);

        targetMode = kGiveTarget;
        targetCount = (int) count;
        strcpy(playerText, "");
        gr_RenderTextLine();
        return;
    }

    if (playerAction == kLocate) //--------------------------------------------------------------------
    {
        if ((strcmp(playerText, "") == 0) || (strlen(playerText) > 14))
        {
            ClearPlayerAction();
            return;
        }

        nw_SendLocateToHost(playerText);

        strcpy(playerText, "");
        gr_RenderTextLine();
        playerAction = 0;
        ClearPlayerAction();
        return;
    }

    if ((playerAction == kDropping) || (playerAction == kDepositing)) //--------------------------------------------------------------------
    {
        count = 0;
        tb_StringToNum(playerText, &count);

        if (count < 1)
        {
            ClearPlayerAction();
            return;
        }

        if (targetSlot == 0)
        {
            gold = in_GetGoldTotal(localInventory[0].itemID, localInventory[0].itemCount);

            if (count > gold)
                count = gold;

            nw_SendGiveGold(255, (unsigned int) count);

            strcpy(playerText, "");

            gr_RenderTextLine();

            playerAction = 0;

            ClearPlayerAction();
        }
        else
        {
            if (in_CanGroup(localInventory[targetSlot].itemID))
            {
                if (count > kMaxInventoryItemCount)
                    count = kMaxInventoryItemCount;

                if (count > localInventory[targetSlot].itemCount)
                    count = localInventory[targetSlot].itemCount;
            }

            nw_SendItemTransferMessage(255, targetSlot, (int)count);

            playerAction = 0;
            targetSlot = 0;
            strcpy(playerText, "");
            gr_RenderTextLine();
            ClearPlayerAction();
        }

        return;
    }

    if (playerAction == kTaking) //--------------------------------------------------------------------
    {
        count = 0;
        tb_StringToNum(playerText, &count);

        if (count < 1)
        {
            ClearPlayerAction();
            return;
        }

        if (targetSlot == 0)
        {
            gold = in_GetGoldTotal(pickUpInventory[0].itemID, pickUpInventory[0].itemCount);

            if (count > gold)
                count = gold;

            count = in_CanAddGoldtoInventory_c((unsigned int) count);

            if (count > 0)
            {
                gold = gold - (unsigned int)count;
                in_SetGoldTotal(gold, &gold1, &gold2);
                pickUpInventory[0].itemID = gold1;
                pickUpInventory[0].itemCount = (int)gold2;
                nw_SendTakeFromList(0, (int)count);
                gr_RenderPlayerDisplay(true);
            }
            else
                tx_AddText(kCantCarryMoreGoldMsg);

            strcpy(playerText, "");

            gr_RenderTextLine();

            playerAction = 0;

            ClearPlayerAction();
        }
        else
        {
            if (count > kMaxInventoryItemCount)
                count = kMaxInventoryItemCount;

            if (count > pickUpInventory[targetSlot].itemCount)
                count = pickUpInventory[targetSlot].itemCount;

            count = in_CanAddtoInventory_c(pickUpInventory[targetSlot].itemID, (int)count);

            if (count > 0)
            {
                nw_SendTakeFromList(targetSlot, (int)count);

                if (in_CanGroup(pickUpInventory[targetSlot].itemID))
                {
                    pickUpInventory[targetSlot].itemCount = pickUpInventory[targetSlot].itemCount - count;

                    if (pickUpInventory[targetSlot].itemCount == 0)
                        pickUpInventory[targetSlot].itemID = 0;
                }
                else
                {
                    pickUpInventory[targetSlot].itemID = 0;
                    pickUpInventory[targetSlot].itemCount = 0;
                }

                gr_RenderPlayerDisplay(true);
            }
            else
                tx_AddText(kPackIsFullMsg);

            playerAction = 0;

            targetSlot = 0;

            strcpy(playerText, "");

            gr_RenderTextLine();

            ClearPlayerAction();
        }

        return;
    }

    if (playerAction == kWithdrawing) //--------------------------------------------------------------------
    {
        count = 0;
        tb_StringToNum(playerText, &count);

        if (count < 1)
        {
            ClearPlayerAction();
            return;
        }

        if (targetSlot == 0)
        {
            gold = in_GetGoldTotal(bankInventory[0].itemID, bankInventory[0].itemCount);

            if (count > gold)
                count = gold;

            count = in_CanAddGoldtoInventory_c((int)count);

            if (count > 0)
            {
                if (count > 999999)
                    count = 999999;

                gold = gold - (unsigned int)count;

                in_SetGoldTotal(gold, &gold1, &gold2);

                bankInventory[0].itemID = gold1;

                bankInventory[0].itemCount = gold2;

                nw_SendTakeFromBank(0, (int)count);

                gr_RenderPlayerDisplay(true);
            }
            else
                tx_AddText(kCantCarryMoreGoldMsg);

            strcpy(playerText, "");

            gr_RenderTextLine();

            playerAction = 0;

            ClearPlayerAction();
        }
        else
        {
            if (count > kMaxInventoryItemCount)
                count = kMaxInventoryItemCount;

            if (count > bankInventory[targetSlot].itemCount)
                count = bankInventory[targetSlot].itemCount;

            count = in_CanAddtoInventory_c(bankInventory[targetSlot].itemID, (int)count);

            if (count > 0)
            {
                nw_SendTakeFromBank(targetSlot, (int)count);

                if (in_CanGroup(bankInventory[targetSlot].itemID))
                {
                    bankInventory[targetSlot].itemCount = bankInventory[targetSlot].itemCount - count;

                    if (bankInventory[targetSlot].itemCount == 0)
                        bankInventory[targetSlot].itemID = 0;
                }
                else
                {
                    bankInventory[targetSlot].itemID = 0;
                    bankInventory[targetSlot].itemCount = 0;
                }

                gr_RenderPlayerDisplay(true);
            }
            else
                tx_AddText(kPackIsFullMsg);

            playerAction = 0;

            targetSlot = 0;

            strcpy(playerText, "");

            gr_RenderTextLine();

            ClearPlayerAction();
        }

        return;
    }

    if (playerAction == kBuying) //--------------------------------------------------------------------
    {
        count = 0;
        tb_StringToNum(playerText, &count);

        if (count < 1)
        {
            ClearPlayerAction();
            return;
        }

        if (count > kMaxInventoryItemCount)
            count = kMaxInventoryItemCount;

        if (count > 0)
        {
            gold = in_GetGoldTotal(localInventory[0].itemID, localInventory[0].itemCount);

            if (shopInventory[targetSlot].cost > gold)
            {
                tx_AddText(kNotEnoughGoldMsg);
            }
            else
            {
                count = in_CanAddtoInventory_c(shopInventory[targetSlot].itemID, (int)count);

                if (count > 0)
                {
                    while ((shopInventory[targetSlot].cost * count) > gold)
                    {
                        count--;

                        if (count == 0)
                            break;
                    }

                    if (count > 0)
                    {
                        nw_SendBuyFromList(targetSlot, (int)count);
                    }
                }
                else
                    tx_AddText(kPackIsFullMsg);
            }
        }

        playerAction = 0;

        targetSlot = 0;
        strcpy(playerText, "");
        gr_RenderTextLine();
        ClearPlayerAction();
        return;
    }

    if (playerAction == kSelling) //--------------------------------------------------------------------
    {
        count = 0;
        tb_StringToNum(playerText, &count);

        if (count < 1)
        {
            ClearPlayerAction();
            return;
        }

        if (in_CanGroup(localInventory[targetSlot].itemID))
        {
            if (count > in_QuantityOf_c(localInventory[targetSlot].itemID))
                count = in_QuantityOf_c(localInventory[targetSlot].itemID);
        }

        nw_SendItemTransferMessage(254, targetSlot, (int)count);

        playerAction = 0;
        targetSlot = 0;
        strcpy(playerText, "");
        gr_RenderTextLine();
        ClearPlayerAction();
        return;
    }

    nw_SendTextToHost(playerText);

    strcpy(playerText, "");
    gr_RenderTextLine();
    ClearPlayerAction();
}

#endif

#ifdef __cplusplus
}
#endif
