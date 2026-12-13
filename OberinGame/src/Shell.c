// Include SDL headers first to avoid macro conflicts with Mac Classic defines
#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>

#include "Shell.h"
#include "Network.h"
#include "FileIO.h"
#include "Resource.h"
#include "Shops.h"
#include "CustomTrades.h"
#include "CharacterCreationHttpService.h"
#include "ServerNotificationService.h"
#include "ServerRuntimeConfig.h"
#include "ServerControlService.h"
#include "FX.h"
// #include "Floater.h"
// #include "MacWindows.h"
// #include "MacTextEditor.h"
#include "Updater.h"
#include "GuildHalls.h"
#include "EffectsSnapshotRuntime.h"
#include "MusicVolume.h"
#include "RuntimePaths.h"
#include "NativeWindowLayout.h"
#include "OberinVersion.h"

#ifndef _WIN32
#include <unistd.h>
#endif
#include <signal.h>
#include <sys/stat.h>
#if defined(__APPLE__)
#include <dirent.h>
#include <limits.h>
#include <sys/types.h>
#include <pwd.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>


// Include Pomme after SDL headers
#include "Pomme.h"
#include <errno.h>
#include "PommeInit.h"
#include "../lib/openplay/Source/Utilities/OPLogging.h"
#define end }

#ifdef __cplusplus
extern "C" {
#endif


#define remove(path) rp_Remove((path), __func__)

void DoMenus(int32_t menuResult);
#ifdef OBERIN_MULTIPLAYER_TEST
void mp_PumpSessionDriver(void);
#endif

#pragma mark Types
/* Types */

#include <stdint.h>
typedef Byte int8;
typedef short int16;
typedef int32_t int32;

#pragma mark Constants
/* Constants */

#define kAppleID 128
#define kFileID 129
#define kEditID 130
#define kActionID 131
#define kViewID 132
#define kPrefsID 133
#define kSoundID 134
#define kMusicID 135
#define kHelpID -16490

#define kAppleM 0
#define kFileM 1
#define kEditM 2
#define kActionM 3
#define kViewM 4
#define kPrefsM 5
#define kSoundM 6
#define kMusicM 7

#define kAppleAboutItem 1

#define kPickUpItem 1
#define kPickUpAll 2
#define kBuyItem 3
#define kSellItem 4
#define kIdentifyItem 5
#define kChessItem 6

#define kRepairItem 7
#define kTrade 8

static volatile sig_atomic_t gPendingGracefulQuitSignal = 0;

static void sh_RecordGracefulQuitSignal(int signalNumber)
{
    gPendingGracefulQuitSignal = signalNumber;
}

static void sh_InstallGracefulQuitSignalHandlers(void)
{
    signal(SIGTERM, sh_RecordGracefulQuitSignal);
    signal(SIGINT, sh_RecordGracefulQuitSignal);
#ifdef _SERVERONLY
#if defined(SIGHUP)
    signal(SIGHUP, sh_RecordGracefulQuitSignal);
#endif
#if defined(SIGQUIT)
    signal(SIGQUIT, sh_RecordGracefulQuitSignal);
#endif
#endif
}

static void sh_ProcessPendingGracefulQuitSignal(void)
{
    if (gPendingGracefulQuitSignal == 0)
    {
        return;
    }

    gPendingGracefulQuitSignal = 0;
#ifdef _SERVERONLY
    svctl_RequestImmediateShutdown();
#else
    sh_RequestGracefulQuit();
#endif
}

#define kInventoryItem 1
#define kSkillsItem 2
#define kMapItem 3
#define kStatsItem 4
#define kTextLogItem 5
#define kCalendarItem 6
#define kCharacterItem 7
#define kBankAccountItem 8
#define kPartyItem 9
#define kPetsItem 10
#define kHealthBarsItem 11
#if defined(DEBUG) && !defined(_SERVER)
#define kTileInfoItem 12  // View menu: Tile Info window (debug only)
#endif

#define kCloseItem 1  // file menu
#define kLogOffItem 3 // file menu
#define kQuit 5       // file menu

#define kEditCutItem 1
#define kEditCopyItem 2
#define kEditPasteItem 3
#define kEditClearItem 4

#define kSoundItem 1
#define kMusicItem 2
#define kPathModeItem 3
#define kLogTextItem 4
#define kKeyPadItem 5
#define kTextBacksItem 6
// #define kSkipMessagesItem            8
#define kBgNoteItem 7
#define kColorOwnNameItem 8
#define kDisplayFeedbackItem 9
#define kUseHotkeysItem 10

#define kSpeechFontMenuID 230
#define kSpeechFontClassicItem 1
#define kSpeechFontReadableSansJPItem 2
#define kSpeechFontGenevaItem 3
#define kSpeechFontWeightNormalItem 5
#define kSpeechFontWeightBoldItem 6
#define kSpeechFontSizeNormalItem 8
#define kSpeechFontSizeBiggerItem 9

#define tb_begin {
#define tb_end }

const MenuCommand kCommandAbout = FOUR_CHAR_CODE('abou');

#pragma mark Globals
/* Globals */
long checkCount;
long checkCount1;
long checkCount2;
long checkCount3;
long checkCount4;
long checkCount5;
long checkCount6;
long checkCount7;
long checkCount8;
long checkCount9;
long checkCount10;
long checkCount11;
long checkCount12;
long checkCount13;
long checkCount14;
long checkCount15;
unsigned long checkGold;
unsigned long checkMaxGold;
char buildString[128];

EventRecord gMouseDownEventSnapshot;
EventRecord *gMouseDownRef = &gMouseDownEventSnapshot;
UniversalProcPtr MyHandleOAppUPP;
UniversalProcPtr MyHandleODocUPP;
UniversalProcPtr MyHandlePDocUPP;
UniversalProcPtr MyHandleQuitUPP;
ModalFilterUPP myGenericFilter;
UniversalProcPtr mySplashFilter;
FILE *dummyStream;
OSErr Error;
PicHandle PictureHandle;
Boolean Done;
Str255 appName = {0}; // Initialize to prevent crashes from garbage length byte
short apRefNum;
Handle apParam;
MenuHandle myMenus[10];
MenuHandle theHelpMenu;
TRect screenRect;
DialogPtr theDialog;
short itemHit = 0;
long exitTick;
Boolean applicationSuspended;
Boolean flag = false;
int i;
int horizontalOffset;
int verticalOffset;
// Movie theMusic;
FSSpec MusicFSSpec;
short musicRefNum;
extern FSSpec AppFSSpec;
Ptr restoreState;
FSSpec GraphicsFSSpec;
FSSpec EmblemsFSSpec;
FSSpec SoundFSSpec;
int origHelpItems;
int callGMItem;
int oberinWebsiteItem;
static short gAppleQuitMenuItem = 0;
static MenuHandle gSpeechFontMenu = NULL;
#if defined(DEBUG) && !defined(_SERVER)
static short gTileHighlightMenuItem = 0;
#endif
TPoint windowPosition[kMaxWindows];
TBoolean windowVisible[kMaxWindows];
TBoolean windowActive[kMaxWindows];
TPoint mainWindowPosition;
TPoint serverMainWindowPosition;
int gMusicVolume;
extern int gSoundVolume;
TBoolean skipOldMessages;
#ifndef _SERVERONLY
static Boolean gPendingMusicVolumeResync = false;
#endif

WindowPtr Window;
extern int tbWindow;

WindowPtr logonWindow;
int tbLogOnWindow;

#if !defined(_SERVERONLY)
static Uint64 sh_GetNativeClientMainLoopTargetUs(void)
{
    static Uint64 cachedTargetUs = 16667ULL;
    static Uint64 nextRefreshQueryMs = 0;
    const Uint64 nowMs = SDL_GetTicks();

    if (nowMs < nextRefreshQueryMs)
        return cachedTargetUs;

    nextRefreshQueryMs = nowMs + 1000ULL;

    WindowPtr pacingWindow = Window ? Window : logonWindow;
    SDL_Window* sdlWindow = NULL;
    SDL_DisplayID displayID = 0;
    const SDL_DisplayMode* mode = NULL;

    if (pacingWindow)
        sdlWindow = GetSDLWindowForGWorld((GWorldPtr)pacingWindow);

    if (sdlWindow)
        displayID = SDL_GetDisplayForWindow(sdlWindow);

    if (displayID == 0)
        displayID = SDL_GetPrimaryDisplay();

    if (displayID != 0)
        mode = SDL_GetCurrentDisplayMode(displayID);

    if (mode && mode->refresh_rate > 1.0f)
    {
        const double refreshRate = (double)mode->refresh_rate;
        const Uint64 refreshTargetUs = (Uint64)((1000000.0 / refreshRate) + 0.5);
        if (refreshTargetUs >= 1000ULL)
            cachedTargetUs = refreshTargetUs;
    }

    return cachedTargetUs;
}

static void sh_PaceNativeClientMainLoop(void)
{
    static Uint64 lastLoopStartCounter = 0;
    const Uint64 frequency = SDL_GetPerformanceFrequency();
    const Uint64 currentCounter = SDL_GetPerformanceCounter();

    if (frequency == 0 || currentCounter == 0)
        return;

    if (lastLoopStartCounter != 0)
    {
        const Uint64 elapsedUs = ((currentCounter - lastLoopStartCounter) * 1000000ULL) / frequency;
        const Uint64 targetUs = sh_GetNativeClientMainLoopTargetUs();
        if (elapsedUs < targetUs)
        {
            Uint32 delayMs = (Uint32)((targetUs - elapsedUs) / 1000ULL);
            if (delayMs == 0)
                delayMs = 1;
            SDL_Delay(delayMs);
        }
    }

    lastLoopStartCounter = SDL_GetPerformanceCounter();
}
#endif

#if defined(__APPLE__)
static const char* sh_GetSavedStateBundleIdentifier(void)
{
#ifdef _SERVER
    return "com.oberin.server";
#else
    return "com.oberin.client";
#endif
}

static const char* sh_GetHomeDirectory(void)
{
    const char* homeDirectory = getenv("HOME");
    if (homeDirectory != NULL && homeDirectory[0] != '\0')
    {
        return homeDirectory;
    }

    struct passwd* passwordEntry = getpwuid(getuid());
    if (passwordEntry != NULL && passwordEntry->pw_dir != NULL && passwordEntry->pw_dir[0] != '\0')
    {
        return passwordEntry->pw_dir;
    }

    return NULL;
}

static void sh_RemovePathRecursively(const char* path)
{
    struct stat pathInfo;
    if (path == NULL || path[0] == '\0')
    {
        return;
    }

    if (lstat(path, &pathInfo) != 0)
    {
        return;
    }

    if (S_ISDIR(pathInfo.st_mode))
    {
        DIR* directory = opendir(path);
        if (directory == NULL)
        {
            return;
        }

        struct dirent* entry = NULL;
        while ((entry = readdir(directory)) != NULL)
        {
            char childPath[PATH_MAX];

            if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
            {
                continue;
            }

            snprintf(childPath, sizeof(childPath), "%s/%s", path, entry->d_name);
            sh_RemovePathRecursively(childPath);
        }

        closedir(directory);
        (void)rmdir(path);
        return;
    }

    (void)unlink(path);
}

// Disable macOS Resume/state restoration for Oberin so crash relaunches never
// offer "re-open windows". The plist flag is not sufficient on its own because
// macOS can still persist stale saved-state bundles across crashes.
static void sh_RemoveSavedStateForBundleIdentifier(const char* homeDirectory, const char* bundleIdentifier)
{
    char savedStatePath[PATH_MAX];

    if (homeDirectory == NULL || bundleIdentifier == NULL || bundleIdentifier[0] == '\0')
    {
        return;
    }

    snprintf(savedStatePath,
             sizeof(savedStatePath),
             "%s/Library/Saved Application State/%s.savedState",
             homeDirectory,
             bundleIdentifier);
    sh_RemovePathRecursively(savedStatePath);
}

static void sh_DisableMacWindowRestore(void)
{
    const char* homeDirectory = sh_GetHomeDirectory();

    (void)setenv("ApplePersistenceIgnoreState", "YES", 1);

    // Isolated runtime launches must not remove another instance's saved state.
#ifdef _SERVER
    const char* runtimeOverride = getenv("OBERIN_RUNTIME_SERVER_ROOT");
#else
    const char* runtimeOverride = getenv("OBERIN_RUNTIME_CLIENT_ROOT");
#endif
    if (runtimeOverride != NULL && runtimeOverride[0] != '\0')
    {
        return;
    }

    if (homeDirectory == NULL)
    {
        return;
    }

    sh_RemoveSavedStateForBundleIdentifier(homeDirectory, sh_GetSavedStateBundleIdentifier());

#ifdef _SERVER
    // Legacy Xcode plist path previously used this bundle identifier. Remove
    // both so the server never surfaces a stale "re-open windows" prompt.
    sh_RemoveSavedStateForBundleIdentifier(homeDirectory, "com.yourcompany.Oberin Server");
#else
    sh_RemoveSavedStateForBundleIdentifier(homeDirectory, "com.yourcompany.Oberin Client");
#endif
}
#endif

WindowPtr mapWindow;
TRect mapWindowRect;
int tbMapWindow;

WindowPtr inventoryWindow;
TRect inventoryWindowRect;
int tbInventoryWindow;

WindowPtr CalendarWindow;
TRect CalendarWindowRect;
int tbCalendarWindow;

WindowPtr packContentsWindow;
TRect packContentsWindowRect;
int tbPackContentsWindow;

WindowPtr shopContentsWindow;
TRect shopContentsWindowRect;
int tbShopContentsWindow;

WindowPtr sellListWindow;
TRect sellListWindowRect;
int tbSellListWindow;

WindowPtr idWindow;
TRect idWindowRect;
int tbIDWindow;

WindowPtr makeWindow;
TRect makeWindowRect;
int tbMakeWindow;

WindowPtr skillsWindow;
TRect skillsWindowRect;
int tbSkillsWindow;

WindowPtr statsWindow;
TRect statsWindowRect;
int tbStatsWindow;

WindowPtr chatWindow;
TRect chatWindowRect;
int tbChatWindow;

WindowPtr characterWindow;
TRect characterWindowRect;
int tbCharacterWindow;

WindowPtr chessWindow;
TRect chessWindowRect;
int tbChessWindow;

WindowPtr bankWindow;
TRect bankWindowRect;
int tbBankWindow;

WindowPtr partyWindow;
TRect partyWindowRect;
int tbPartyWindow;

WindowPtr questWindow;
TRect questWindowRect;
int tbQuestWindow;

WindowPtr petsWindow;
TRect petsWindowRect;
int tbPetsWindow;

WindowPtr aboutWindow;
TRect aboutWindowRect;
int tbAboutWindow;

WindowPtr tradeWindow;
TRect tradeWindowRect;
int tbTradeWindow;

#if defined(DEBUG) && !defined(_SERVER)
WindowPtr tileInfoWindow;
TRect tileInfoWindowRect;
int tbTileInfoWindow;
#endif

TBoolean logText;
TBoolean displayFeedback;

TBoolean usingX;

unsigned long nextKeyCheck;

DragTrackingHandlerUPP gDragTrackingHandlerUPP;
DragReceiveHandlerUPP gDragReceiveHandlerUPP;

// DialogPtr           chatDialog;

extern TBoolean gotFirstRefresh;
extern int xOffset;
extern int yOffset;
extern TBoolean musicOn;
extern TBoolean pathFind;

extern int monsterTime;    // beta
extern int refreshTime;    // beta
extern int decayTime;      // beta
extern int resourceTime;   // beta
extern int rotateShopTime; // beta
extern int serverFXTime;   // beta

extern TBoolean standingOnContainer;
extern TBoolean standingInShop;
extern TBoolean standingInCustomTrade;
extern TBoolean standingOnActionSpot;
extern int actionValue;
extern int targetMode;
extern TBoolean drawHealthBars;
extern TBoolean keyPadControl;
extern TBoolean darkTextBacks;
extern TBoolean attemptingReconnect;
extern TBoolean backgroundnotification;
extern TBoolean colorOwnName;
extern TBoolean useHotkeys;
extern TBoolean skipStartupPresentation;

short theSoundRes;
short theGraphRes;
short theEmblemsRes;

// Commenting out updater code
// TBoolean gUpdating;

extern int guildHallsPtr;

// Commenting out updater code
// extern DialogRef gProgressWindow;
extern WindowRef dragInitWindow;
// FSSpec                  items[5000];

// TXNObject            textObject = NULL;               // text object
// TXNFrameID           frameID    = 0;                  // ID for text frame
// TXNFrameOptions      frameOptions;

#ifndef _SERVERONLY
static TBoolean gMainWindowDialogActive = false;
static WindowPtr gMainWindowDialogWindow = NULL;
static int gMainWindowDialogWindowMatch = WindowError;
static TBoolean gMainWindowDialogQuitOnDismiss = false;
static char gMainWindowDialogMessage[512] = "";
static char gMainWindowDialogTitle[128] = "";
static char gMainWindowDialogButtonText[64] = "";
static char gNextEndSessionDialogTitle[128] = "";
static char gNextEndSessionDialogMessage[512] = "";
static int gMainWindowDialogWidth = 420;
static int gMainWindowDialogHeight = 180;
static const char kMainWindowDialogDefaultTitle[] = "Notice";
static const char kMainWindowDialogDefaultMessage[] = "Could not complete request. Please try again.";
static const char kMainWindowDialogDefaultButton[] = "Okay";

typedef struct sh_MainWindowDialogLayout
{
    TRect frameRect;
    TRect titleBarRect;
    TRect buttonRect;
    int titleX;
    int messageX;
    int messageY;
    int buttonLabelX;
} sh_MainWindowDialogLayout;


void sh_ResetSessionWindowState(void)
{
    windowVisible[kChessWindow] = false;
    windowVisible[kShopContentsWindow] = false;
    windowVisible[kSellListWindow] = false;
    windowVisible[kMakeWindow] = false;
    windowVisible[kPackContentsWindow] = false;
    windowVisible[kQuestWindow] = false;
    windowVisible[kIDWindow] = false;
    windowVisible[kBankWindow] = false;
    windowVisible[kTradeWindow] = false;
}

void sh_SetNextEndSessionDialog(const char *title, const char *message)
{
    const char *resolvedTitle = "Logged Out";

    if (message == NULL || message[0] == '\0')
    {
        sh_ClearNextEndSessionDialog();
        return;
    }

    if (title != NULL && title[0] != '\0')
        resolvedTitle = title;

    snprintf(gNextEndSessionDialogTitle, sizeof(gNextEndSessionDialogTitle), "%s", resolvedTitle);
    snprintf(gNextEndSessionDialogMessage, sizeof(gNextEndSessionDialogMessage), "%s", message);
}

void sh_ClearNextEndSessionDialog(void)
{
    gNextEndSessionDialogTitle[0] = '\0';
    gNextEndSessionDialogMessage[0] = '\0';
}

TBoolean sh_IsMainWindowDialogActive(void)
{
    return gMainWindowDialogActive && (gMainWindowDialogWindow != NULL);
}

TBoolean sh_GetMainWindowDialogImGuiDataForWindow(int targetWindow,
                                                   const char **title,
                                                   const char **message,
                                                   const char **buttonText)
{
    if (!gMainWindowDialogActive || gMainWindowDialogWindowMatch == WindowError)
        return false;
    if (targetWindow != gMainWindowDialogWindowMatch)
        return false;

    if (title != NULL)
        *title = (gMainWindowDialogTitle[0] != '\0') ? gMainWindowDialogTitle : kMainWindowDialogDefaultTitle;
    if (message != NULL)
        *message = (gMainWindowDialogMessage[0] != '\0') ? gMainWindowDialogMessage : kMainWindowDialogDefaultMessage;
    if (buttonText != NULL)
        *buttonText = (gMainWindowDialogButtonText[0] != '\0') ? gMainWindowDialogButtonText : kMainWindowDialogDefaultButton;

    return true;
}

static TBoolean sh_IsMainWindowDialogWindowPtr(WindowPtr window)
{
    if (!gMainWindowDialogActive || gMainWindowDialogWindow == NULL)
        return false;
    return window == gMainWindowDialogWindow;
}

static void sh_ClearMainWindowDialogStrings(void)
{
    gMainWindowDialogTitle[0] = '\0';
    gMainWindowDialogMessage[0] = '\0';
    gMainWindowDialogButtonText[0] = '\0';
}

static WindowPtr sh_ResolveMainWindowDialogAnchorWindow(void)
{
    if (onLine)
    {
        if (Window != NULL)
            return Window;
    }
    else
    {
        if (logonWindow != NULL)
            return logonWindow;
    }

    if (Window != NULL)
        return Window;
    if (logonWindow != NULL)
        return logonWindow;

    return NULL;
}

static void sh_ResolveMainWindowDialogAnchorBounds(int *left, int *top, int *right, int *bottom)
{
    int resolvedLeft = screenBounds.left;
    int resolvedTop = screenBounds.top;
    int resolvedRight = screenBounds.right;
    int resolvedBottom = screenBounds.bottom;
    WindowPtr anchorWindow = sh_ResolveMainWindowDialogAnchorWindow();

    if (anchorWindow != NULL)
    {
        TRect anchorBounds;
        if (GetWindowBounds(anchorWindow, kWindowStructureRgn, &anchorBounds) == noErr)
        {
            if (anchorBounds.right > anchorBounds.left && anchorBounds.bottom > anchorBounds.top)
            {
                resolvedLeft = anchorBounds.left;
                resolvedTop = anchorBounds.top;
                resolvedRight = anchorBounds.right;
                resolvedBottom = anchorBounds.bottom;
            }
        }
    }

    if (resolvedRight <= resolvedLeft || resolvedBottom <= resolvedTop)
    {
        resolvedLeft = 0;
        resolvedTop = 0;
        resolvedRight = 800;
        resolvedBottom = 600;
    }

    if (left != NULL)
        *left = resolvedLeft;
    if (top != NULL)
        *top = resolvedTop;
    if (right != NULL)
        *right = resolvedRight;
    if (bottom != NULL)
        *bottom = resolvedBottom;
}

static void sh_ComputeMainWindowDialogContentBounds(TRect *bounds)
{
    int screenLeft;
    int screenTop;
    int screenRight;
    int screenBottom;
    int screenWidth;
    int screenHeight;
    int width;
    int height;
    int left;
    int top;

    if (bounds == NULL)
        return;

    sh_ResolveMainWindowDialogAnchorBounds(&screenLeft, &screenTop, &screenRight, &screenBottom);
    screenWidth = screenRight - screenLeft;
    screenHeight = screenBottom - screenTop;

    width = gMainWindowDialogWidth;
    height = gMainWindowDialogHeight;

    if (width > screenWidth - 24)
        width = screenWidth - 24;
    if (height > screenHeight - 24)
        height = screenHeight - 24;
    if (width < 280)
        width = 280;
    if (height < 140)
        height = 140;

    left = screenLeft + ((screenWidth - width) / 2);
    top = screenTop + ((screenHeight - height) / 2);

    tb_SetRect(bounds, left, top, left + width, top + height);
}

static void sh_PositionMainWindowDialogWindow(void)
{
    TRect contentBounds;
    TRect currentBounds;
    int dialogWidth;
    int dialogHeight;
    TBoolean needsMove = true;

    if (gMainWindowDialogWindow == NULL)
        return;

    sh_ComputeMainWindowDialogContentBounds(&contentBounds);
    dialogWidth = contentBounds.right - contentBounds.left;
    dialogHeight = contentBounds.bottom - contentBounds.top;

    if (dialogWidth != gMainWindowDialogWidth || dialogHeight != gMainWindowDialogHeight)
    {
        SizeWindow(gMainWindowDialogWindow, dialogWidth, dialogHeight, false);
        gMainWindowDialogWidth = dialogWidth;
        gMainWindowDialogHeight = dialogHeight;
    }

    if (GetWindowBounds(gMainWindowDialogWindow, kWindowStructureRgn, &currentBounds) == noErr)
    {
        if (currentBounds.left == contentBounds.left && currentBounds.top == contentBounds.top)
            needsMove = false;
    }

    if (needsMove)
        MoveWindowStructure(gMainWindowDialogWindow, (short)contentBounds.left, (short)contentBounds.top);
}

static void sh_SetMainWindowDialogAlwaysOnTop(TBoolean alwaysOnTop)
{
    SDL_Window *dialogSDLWindow;

    if (gMainWindowDialogWindow == NULL)
        return;

    dialogSDLWindow = GetSDLWindowForGWorld((GWorldPtr)gMainWindowDialogWindow);
    if (dialogSDLWindow == NULL)
        return;

    if (!SDL_SetWindowAlwaysOnTop(dialogSDLWindow, alwaysOnTop ? true : false))
    {
        printf("sh_SetMainWindowDialogAlwaysOnTop: failed (%s)\n", SDL_GetError());
    }
}

static TBoolean sh_CreateMainWindowDialogWindow(void)
{
    TRect contentBounds;
    OSErr createErr;

    if (gMainWindowDialogWindow != NULL)
        return true;

    sh_ComputeMainWindowDialogContentBounds(&contentBounds);
    gMainWindowDialogWidth = contentBounds.right - contentBounds.left;
    gMainWindowDialogHeight = contentBounds.bottom - contentBounds.top;

    createErr = CreateNewWindow(kFloatingWindowClass,
                                kWindowNoAttributes,
                                &contentBounds,
                                &gMainWindowDialogWindow);
    if (createErr != noErr || gMainWindowDialogWindow == NULL)
    {
        gMainWindowDialogWindow = NULL;
        gMainWindowDialogWindowMatch = WindowError;
        return false;
    }

    gMainWindowDialogWindowMatch = tb_SetWindowPtr(gMainWindowDialogWindow);
    if (gMainWindowDialogWindowMatch == WindowError)
    {
        DisposeWindow(gMainWindowDialogWindow);
        gMainWindowDialogWindow = NULL;
        return false;
    }

    return true;
}

static void sh_DisposeMainWindowDialogWindow(void)
{
    sh_SetMainWindowDialogAlwaysOnTop(false);

    if (gMainWindowDialogWindowMatch != WindowError)
        tb_DisposeOfWindow(gMainWindowDialogWindowMatch);
    else if (gMainWindowDialogWindow != NULL)
        DisposeWindow(gMainWindowDialogWindow);

    gMainWindowDialogWindow = NULL;
    gMainWindowDialogWindowMatch = WindowError;
}

static TBoolean sh_ComputeMainWindowDialogLayout(sh_MainWindowDialogLayout *layout)
{
    int frameWidth;
    int frameHeight;
    int buttonLabelWidth;
    int buttonWidth;
    int buttonLeft;
    int buttonTop;

    if (layout == NULL || gMainWindowDialogWindowMatch == WindowError)
        return false;

    frameWidth = gMainWindowDialogWidth;
    frameHeight = gMainWindowDialogHeight;
    if (frameWidth < 200)
        frameWidth = 200;
    if (frameHeight < 120)
        frameHeight = 120;

    tb_SetRect(&layout->frameRect, 0, 0, frameWidth, frameHeight);
    tb_SetRect(&layout->titleBarRect, 0, 0, 0, 0);

    tb_SetFontSize(gMainWindowDialogWindowMatch, 11);
    tb_SetFontStyle(gMainWindowDialogWindowMatch, tb_Plain);
    layout->messageX = (frameWidth - tb_StringWidth(gMainWindowDialogWindowMatch, gMainWindowDialogMessage)) / 2;
    if (layout->messageX < 12)
        layout->messageX = 12;

    layout->messageY = 64;
    if (layout->messageY > frameHeight - 46)
        layout->messageY = frameHeight - 46;

    tb_SetFontSize(gMainWindowDialogWindowMatch, 10);
    tb_SetFontStyle(gMainWindowDialogWindowMatch, tb_Bold);
    buttonLabelWidth = tb_StringWidth(gMainWindowDialogWindowMatch, gMainWindowDialogButtonText);
    buttonWidth = buttonLabelWidth + 28;
    if (buttonWidth < 100)
        buttonWidth = 100;
    if (buttonWidth > frameWidth - 28)
        buttonWidth = frameWidth - 28;

    buttonLeft = (frameWidth - buttonWidth) / 2;
    buttonTop = frameHeight - 36;
    if (buttonTop < layout->messageY + 14)
        buttonTop = layout->messageY + 14;

    tb_SetRect(&layout->buttonRect, buttonLeft, buttonTop, buttonLeft + buttonWidth, buttonTop + 20);
    layout->buttonLabelX = layout->buttonRect.left + ((buttonWidth - buttonLabelWidth) / 2);
    if (layout->buttonLabelX < layout->buttonRect.left + 8)
        layout->buttonLabelX = layout->buttonRect.left + 8;

    return true;
}

static void sh_DrawMainWindowDialogWindow(void)
{
    sh_MainWindowDialogLayout layout;

    if (!gMainWindowDialogActive || gMainWindowDialogWindowMatch == WindowError)
        return;
    if (!sh_ComputeMainWindowDialogLayout(&layout))
        return;

    tb_SetForeColor(gMainWindowDialogWindowMatch, 65535, 65535, 65535);
    tb_PaintRect(gMainWindowDialogWindowMatch, &layout.frameRect);
    tb_SetForeColor(gMainWindowDialogWindowMatch, 0, 0, 0);
    tb_FrameRect(gMainWindowDialogWindowMatch, &layout.frameRect);

    tb_SetFont(gMainWindowDialogWindowMatch, kFontIDGeneva);
    tb_SetFontSize(gMainWindowDialogWindowMatch, 11);
    tb_SetFontStyle(gMainWindowDialogWindowMatch, tb_Plain);
    tb_SetForeColor(gMainWindowDialogWindowMatch, 0, 0, 0);
    tb_DrawString(gMainWindowDialogWindowMatch, layout.messageX, layout.messageY, gMainWindowDialogMessage);

    tb_SetForeColor(gMainWindowDialogWindowMatch, 65535, 65535, 65535);
    tb_PaintRect(gMainWindowDialogWindowMatch, &layout.buttonRect);
    tb_SetForeColor(gMainWindowDialogWindowMatch, 0, 0, 0);
    tb_FrameRect(gMainWindowDialogWindowMatch, &layout.buttonRect);

    tb_SetFontSize(gMainWindowDialogWindowMatch, 10);
    tb_SetFontStyle(gMainWindowDialogWindowMatch, tb_Bold);
    tb_SetForeColor(gMainWindowDialogWindowMatch, 0, 0, 0);
    tb_DrawString(gMainWindowDialogWindowMatch,
                  layout.buttonLabelX,
                  layout.buttonRect.top + 14,
                  gMainWindowDialogButtonText);
}

static void sh_EnsureMainWindowDialogForeground(void)
{
    if (!gMainWindowDialogActive || gMainWindowDialogWindow == NULL)
        return;

    sh_PositionMainWindowDialogWindow();

    // Keep the native async dialog visually above app windows without repeatedly
    // stealing focus from gameplay/login windows.
    sh_SetMainWindowDialogAlwaysOnTop(true);
}

void sh_DismissMainWindowDialog(void)
{
    TBoolean shouldQuit = gMainWindowDialogQuitOnDismiss;

    gMainWindowDialogQuitOnDismiss = false;
    gMainWindowDialogActive = false;
    sh_DisposeMainWindowDialogWindow();
    sh_ClearMainWindowDialogStrings();

    if (onLine)
    {
        if (Window)
            UpdateEvent(tbWindow);
    }
    else
    {
        if (logonWindow)
            UpdateEvent(tbLogOnWindow);
    }

    if (shouldQuit)
        Done = true;
}

static TBoolean sh_HandleMainWindowDialogKeyDown(char charPressed, UInt16 keyPressed)
{
    (void)keyPressed;

    if (!gMainWindowDialogActive)
        return false;

    if (charPressed == (char)13 || charPressed == (char)3 || charPressed == (char)27)
    {
        sh_DismissMainWindowDialog();
        return true;
    }

    return false;
}

static TBoolean sh_HandleMainWindowDialogMouseDown(int windowPart, WindowPtr wp, const Point *globalPoint)
{
    sh_MainWindowDialogLayout layout;
    Point localPoint;

    if (!gMainWindowDialogActive)
        return false;
    if (gMainWindowDialogWindow == NULL)
    {
        gMainWindowDialogActive = false;
        return false;
    }

    if (wp != gMainWindowDialogWindow || globalPoint == NULL)
        return false;
    if (!sh_ComputeMainWindowDialogLayout(&layout))
        return false;

    if (windowPart == inGoAway)
    {
        sh_DismissMainWindowDialog();
        return true;
    }
    if (windowPart != inContent)
        return false;

    localPoint = *globalPoint;
    SetPortWindowPort(gMainWindowDialogWindow);
    GlobalToLocal(&localPoint);
    if (!PtInRect(localPoint, &layout.buttonRect))
        return true;

    sh_DismissMainWindowDialog();
    return true;
}

void sh_ShowMainWindowDialog(const char *title, const char *message, const char *buttonText)
{
    const char *resolvedTitle = kMainWindowDialogDefaultTitle;
    const char *resolvedMessage = kMainWindowDialogDefaultMessage;
    const char *resolvedButton = kMainWindowDialogDefaultButton;
    Str255 titlePStr = {0};

    if (title != NULL && title[0] != '\0')
        resolvedTitle = title;
    if (message != NULL && message[0] != '\0')
        resolvedMessage = message;
    if (buttonText != NULL && buttonText[0] != '\0')
        resolvedButton = buttonText;

    if (!sh_CreateMainWindowDialogWindow())
        return;

    gMainWindowDialogQuitOnDismiss = false;

    snprintf(gMainWindowDialogTitle,
             sizeof(gMainWindowDialogTitle),
             "%s",
             resolvedTitle);
    snprintf(gMainWindowDialogMessage,
             sizeof(gMainWindowDialogMessage),
             "%s",
             resolvedMessage);
    snprintf(gMainWindowDialogButtonText,
             sizeof(gMainWindowDialogButtonText),
             "%s",
             resolvedButton);
    gMainWindowDialogActive = true;

    sh_PositionMainWindowDialogWindow();
    tb_CtoPStr255(gMainWindowDialogTitle, (unsigned char *)titlePStr);
    SetWTitle(gMainWindowDialogWindow, titlePStr);
    ShowWindow(gMainWindowDialogWindow);
    sh_SetMainWindowDialogAlwaysOnTop(true);
    SelectWindow(gMainWindowDialogWindow);

    sh_DrawMainWindowDialogWindow();
}

void sh_ShowMainWindowDialogAndQuit(const char *title, const char *message, const char *buttonText)
{
    gMainWindowDialogQuitOnDismiss = true;
    sh_ShowMainWindowDialog(title, message, buttonText);
}

void sh_DrawMainWindowDialogForWindow(int targetWindow)
{
    if (!gMainWindowDialogActive || gMainWindowDialogWindowMatch == WindowError)
        return;
    if (targetWindow != gMainWindowDialogWindowMatch)
        return;

    sh_DrawMainWindowDialogWindow();
}

void sh_DrawDisconnectOverlayForWindow(int targetWindow)
{
    sh_DrawMainWindowDialogForWindow(targetWindow);
}

void sh_DrawDisconnectOverlay(void)
{
    sh_DrawMainWindowDialogForWindow(tbWindow);
}

/**@
FUNC: sh_EndSession
PURPOSE: Handles server disconnection by presenting an async dedicated dialog window
PARAMS: None
RETURNS: void
SIDE_EFFECTS: Resets online state, transitions to login, keeps dialog active until user dismisses
CALLED_BY: Network error handlers
*/
// ----------------------------------------------------------------- //
void sh_EndSession(void)
// ----------------------------------------------------------------- //

{
    const char *dialogTitle = "Disconnected";
    const char *dialogMessage = "You were disconnected from the server.";

    if (gNextEndSessionDialogMessage[0] != '\0')
    {
        dialogTitle = (gNextEndSessionDialogTitle[0] != '\0') ? gNextEndSessionDialogTitle : "Logged Out";
        dialogMessage = gNextEndSessionDialogMessage;
        sh_ClearNextEndSessionDialog();
    }

    fi_WriteToErrorLog((char *)"Connection lost");
    nw_ShutdownNetworking();
    onLine = false;
    attemptingReconnect = false;


    sh_ResetSessionWindowState();
    gr_TempHideAllWindows();
    sp_InitSplash();
    UpdateEvent(tbLogOnWindow);
    ShowWindow(logonWindow);
    SelectDocumentWindowWithoutRaise(logonWindow);
    sh_ShowMainWindowDialog(dialogTitle,
                            dialogMessage,
                            "Okay");
}

#endif

/**@
FUNC: MyHandleOApp
PURPOSE: Apple Event handler for application open event (required by Mac Classic)
PARAMS: appleEvt - incoming Apple Event, reply - reply event, refcon - reference constant
RETURNS: OSErr (always noErr)
SIDE_EFFECTS: None
CALLED_BY: Apple Event Manager
*/
// ----------------------------------------------------------------- //
static OSErr MyHandleOApp(const AppleEvent *appleEvt, AppleEvent *reply, long refcon)
// ----------------------------------------------------------------- //

{

    return noErr;
}

/**@
FUNC: MyHandleODoc
PURPOSE: Apple Event handler for open document event (stub - not used by Oberin)
PARAMS: aevt - incoming Apple Event, reply - reply event, refcon - reference constant
RETURNS: OSErr (always noErr)
SIDE_EFFECTS: None
CALLED_BY: Apple Event Manager
*/
// ----------------------------------------------------------------- //
static OSErr MyHandleODoc(const AppleEvent *aevt, AppleEvent *reply, long refcon)
// ----------------------------------------------------------------- //

{

    return noErr;
}

/**@
FUNC: MyHandlePDoc
PURPOSE: Apple Event handler for print document event (stub - not used by Oberin)
PARAMS: appleEvt - incoming Apple Event, reply - reply event, refcon - reference constant
RETURNS: OSErr (always noErr)
SIDE_EFFECTS: None
CALLED_BY: Apple Event Manager
*/
// ----------------------------------------------------------------- //
static OSErr MyHandlePDoc(const AppleEvent *appleEvt, AppleEvent *reply, long refcon)
// ----------------------------------------------------------------- //

{

    return noErr;
}

/**@
FUNC: MyHandleQuit
PURPOSE: Apple Event handler for quit application event - sets Done flag to exit main loop
PARAMS: appleEvt - incoming Apple Event, reply - reply event, refcon - reference constant
RETURNS: OSErr (always noErr)
SIDE_EFFECTS: Sets global Done flag to true
CALLED_BY: Apple Event Manager, system quit requests
*/
// ----------------------------------------------------------------- //
// OSErr MyHandleQuit (AEDescList *aevt, AEDescList *reply, long refCon)
OSErr MyHandleQuit(const AppleEvent *appleEvt, AppleEvent *reply, long refcon)
// ----------------------------------------------------------------- //
{
#ifdef _SERVERONLY
    svctl_RequestImmediateShutdown();
#else
    Done = true;
#endif
    return noErr;
}

/**@
FUNC: SetSizeAndPositionOfWindow
PURPOSE: Calculates and sets main game window size/position based on screen dimensions
PARAMS: None
RETURNS: void
SIDE_EFFECTS: Resizes and repositions main Window, accounts for menu bar height and borders
CALLED_BY: Initialize, window setup routines
*/
// ----------------------------------------------------------------- //
void SetSizeAndPositionOfWindow(void)
// ----------------------------------------------------------------- //
{
    // short                    MenuHeight=LMGetMBarHeight()+1;
    short MenuHeight = GetMBarHeight() + 1;
    TRect r;
    TRect s;
    short h;
    short v;
    short borderLeft;
    short borderTop;
    short borderRight;
    short borderBottom;
    TPoint cUpperLeft;
    TPoint cLowerRight;
    TPoint wUpperLeft;
    TPoint wLowerRight;

    screenRect = screenBounds;
    SetPortWindowPort(Window);

    if (screenBounds.right > 1024)
    {
        SizeWindow(Window, 1024, 768, false);
        h = 2;              // h = (screenBounds.right - (*Window).portRect.right) / 2; // gs carbon
        v = MenuHeight + 2; // v = (screenBounds.bottom - (*Window).portRect.bottom) / 2 + MenuHeight; // gs carbon
        MoveWindow(Window, h, v, false);
        ShowWindow(Window);
        return;
    }

    s = screenBounds;

    if (s.right < 800)
        s.right = 800;

    if (s.bottom < 600)
        s.bottom = 600;

    SizeWindow(Window, s.right, s.bottom, false);

    ShowWindow(Window);

    tb_GetWindowRect(tbWindow, &r);

    wUpperLeft.h = r.left;

    wUpperLeft.v = r.top;

    wLowerRight.h = r.right;

    wLowerRight.v = r.bottom;

    tb_GetClientRect(tbWindow, &r);

    cUpperLeft.h = r.left;

    cUpperLeft.v = r.top;

    cLowerRight.h = r.right;

    cLowerRight.v = r.bottom;

    LocalToGlobal(&cUpperLeft);

    LocalToGlobal(&cLowerRight);

    borderLeft = cUpperLeft.h - wUpperLeft.h;

    borderTop = cUpperLeft.v - wUpperLeft.v;

    borderRight = wLowerRight.h - cLowerRight.h;

    borderBottom = wLowerRight.v - cLowerRight.v;

    r.left = s.left + borderLeft + 1;

    r.top = s.top + borderTop + 1 + MenuHeight;

    r.right = s.right - borderRight - 1;

    r.bottom = s.bottom - borderBottom;

    SizeWindow(Window, (r.right - r.left), (r.bottom - r.top), false);

    MoveWindow(Window, borderLeft + 1, borderTop + MenuHeight, false);
}

#if !defined(_SERVERONLY)
static TBoolean sh_ReadNativeWindowFrame(WindowPtr window, NativeWindowFrame* frame)
{
    SDL_Window* nativeWindow = window ? GetSDLWindowForGWorld((GWorldPtr)window) : NULL;
    if (!nativeWindow || (SDL_GetWindowFlags(nativeWindow) & SDL_WINDOW_HIDDEN) ||
        !SDL_GetWindowPosition(nativeWindow, &frame->x, &frame->y) ||
        !SDL_GetWindowSize(nativeWindow, &frame->width, &frame->height))
        return false;
#ifdef __APPLE__
    void* cocoaWindow = SDL_GetPointerProperty(SDL_GetWindowProperties(nativeWindow),
                                               SDL_PROP_WINDOW_COCOA_WINDOW_POINTER, NULL);
    if (cocoaWindow)
        return nwl_ReadCocoaBorders(cocoaWindow, frame);
#endif
    return SDL_GetWindowBordersSize(nativeWindow, &frame->top, &frame->left,
                                    &frame->bottom, &frame->right);
}

static void sh_ApplyPendingDefaultWindowLayout(void)
{
    if (!cm_HasPendingDefaultWindowLayout() || !onLine || !gotFirstRefresh)
    {
        return;
    }

    // Run once after the first world frame has been presented. Hidden windows
    // do not necessarily have native decoration measurements yet. Never retry
    // later and unexpectedly overwrite a player's manual window movement.
    cm_FinishDefaultWindowLayout();
    WindowPtr windows[3] = {statsWindow, characterWindow, mapWindow};
    const int indices[3] = {kStatsWindow, kCharacterWindow, kMapWindow};
    NativeWindowFrame mainFrame = {};
    NativeWindowFrame panels[3] = {};
    SDL_Rect usable;
    SDL_Window* nativeMain = GetSDLWindowForGWorld((GWorldPtr)Window);
    TBoolean measured = sh_ReadNativeWindowFrame(Window, &mainFrame) && nativeMain &&
        SDL_GetDisplayUsableBounds(SDL_GetDisplayForWindow(nativeMain), &usable);
    for (int i = 0; i < 3 && measured; ++i)
    {
        measured = sh_ReadNativeWindowFrame(windows[i], &panels[i]);
    }
    if (measured)
    {
        const NativeWindowWorkArea area = {usable.x, usable.y, usable.w, usable.h};
        if (nwl_PlanDefaultPanelStack(true, &mainFrame, &area, panels))
        {
            for (int i = 0; i < 3; ++i)
            {
                SDL_Window* nativeWindow = GetSDLWindowForGWorld((GWorldPtr)windows[i]);
                if (SDL_SetWindowPosition(nativeWindow, panels[i].x, panels[i].y))
                {
                    // SDL positioning may be asynchronous; retain the request
                    // until the normal preference snapshot sees the actual move.
                    windowPosition[indices[i]].h = (short)panels[i].x;
                    windowPosition[indices[i]].v = (short)panels[i].y;
                }
                else
                {
                    printf("Default window layout: position request failed: %s\n", SDL_GetError());
                }
            }
        }
        else
        {
            printf("Default window layout: display has no room for the panel stack\n");
        }
    }
    else
    {
        printf("Default window layout: native frame measurements unavailable: %s\n", SDL_GetError());
    }
    cm_WritePrefs();
}
#endif

/**@
FUNC: SetFloatingWindowParents
PURPOSE: Sets SDL parent relationships for all floating windows to group them with main window
PARAMS: parentWindow - the parent WindowPtr to group floaters under
RETURNS: void
SIDE_EFFECTS: Calls SDL_SetWindowParent on all game floating windows (map, inventory, chat, etc.)
CALLED_BY: Window initialization, focus handling
*/
// ----------------------------------------------------------------- //
void SetFloatingWindowParents(WindowPtr parentWindow)
// ----------------------------------------------------------------- //
{

    // Set parent relationships for all floating windows to group them with specified parent
    // This makes windows come forward together and prevents dimming (with SDL_WINDOW_UTILITY)
    SDL_Window* parentSDL = GetSDLWindowForGWorld((GWorldPtr)parentWindow);
    if (!parentSDL) {
        printf("SetFloatingWindowParents: Could not find SDL window for parent\n");
        return;
    }
    
    // Parent all gameplay floating windows (these never need reparenting)
    if (mapWindow) SDL_SetWindowParent(GetSDLWindowForGWorld((GWorldPtr)mapWindow), parentSDL);
    if (inventoryWindow) SDL_SetWindowParent(GetSDLWindowForGWorld((GWorldPtr)inventoryWindow), parentSDL);
    if (CalendarWindow) SDL_SetWindowParent(GetSDLWindowForGWorld((GWorldPtr)CalendarWindow), parentSDL);
    if (packContentsWindow) SDL_SetWindowParent(GetSDLWindowForGWorld((GWorldPtr)packContentsWindow), parentSDL);
    if (shopContentsWindow) SDL_SetWindowParent(GetSDLWindowForGWorld((GWorldPtr)shopContentsWindow), parentSDL);
    if (tradeWindow) SDL_SetWindowParent(GetSDLWindowForGWorld((GWorldPtr)tradeWindow), parentSDL);
    if (sellListWindow) SDL_SetWindowParent(GetSDLWindowForGWorld((GWorldPtr)sellListWindow), parentSDL);
    if (idWindow) SDL_SetWindowParent(GetSDLWindowForGWorld((GWorldPtr)idWindow), parentSDL);
    if (makeWindow) SDL_SetWindowParent(GetSDLWindowForGWorld((GWorldPtr)makeWindow), parentSDL);
    if (skillsWindow) SDL_SetWindowParent(GetSDLWindowForGWorld((GWorldPtr)skillsWindow), parentSDL);
    if (statsWindow) SDL_SetWindowParent(GetSDLWindowForGWorld((GWorldPtr)statsWindow), parentSDL);
    if (chatWindow) SDL_SetWindowParent(GetSDLWindowForGWorld((GWorldPtr)chatWindow), parentSDL);
    if (characterWindow) SDL_SetWindowParent(GetSDLWindowForGWorld((GWorldPtr)characterWindow), parentSDL);
    if (chessWindow) SDL_SetWindowParent(GetSDLWindowForGWorld((GWorldPtr)chessWindow), parentSDL);
    if (bankWindow) SDL_SetWindowParent(GetSDLWindowForGWorld((GWorldPtr)bankWindow), parentSDL);
    if (partyWindow) SDL_SetWindowParent(GetSDLWindowForGWorld((GWorldPtr)partyWindow), parentSDL);
    if (questWindow) SDL_SetWindowParent(GetSDLWindowForGWorld((GWorldPtr)questWindow), parentSDL);
    if (petsWindow) SDL_SetWindowParent(GetSDLWindowForGWorld((GWorldPtr)petsWindow), parentSDL);
    if (aboutWindow) SDL_SetWindowParent(GetSDLWindowForGWorld((GWorldPtr)aboutWindow), parentSDL);
    
#if defined(DEBUG) && !defined(_SERVER)
    if (tileInfoWindow) SDL_SetWindowParent(GetSDLWindowForGWorld((GWorldPtr)tileInfoWindow), parentSDL);
#endif
}

/**@
FUNC: OpenWindow
PURPOSE: Creates all game windows - main window, login window, and 18+ floating UI panels
PARAMS: None
RETURNS: void
SIDE_EFFECTS: Creates and positions logonWindow, Window, and all floating windows (inventory, map, chat, skills, etc.); installs drag handlers
CALLED_BY: Initialize
*/
// ----------------------------------------------------------------- //
void OpenWindow(void)
// ----------------------------------------------------------------- //
{
    short height = GetMBarHeight();
    // TRect                                q;
    TRect r;
    // OSStatus                     status;
    // SInt32                   justification;
    // TXNControlTag          controlTag[1];
    // TXNControlData       controlData[1];
    BitMap screenBits;

    GetQDGlobalsScreenBits(&screenBits);

#ifndef _SERVER
    logonWindow = GetNewCWindow(129, nil, (WindowPtr)-1L);

    if (logonWindow != nil)
    {
        tbLogOnWindow = tb_SetWindowPtr(logonWindow);
        UpdateEvent(tbLogOnWindow);
        ShowWindow(logonWindow);
        SelectDocumentWindowWithoutRaise(logonWindow);
        // tb_DrawPictureToBitmap(tbLogOnWindow, 243, 0, 0, &r);
    }

#endif

#ifdef _SERVERONLY
    Window = GetNewCWindow(130, nil, (WindowPtr)-1L);

    if (Window != nil)
    {
        tbWindow = tb_SetWindowPtr(Window);
        MoveWindowStructure(Window, serverMainWindowPosition.h, serverMainWindowPosition.v);
        ShowWindow(Window);
        SelectDocumentWindowWithoutRaise(Window);
        tb_SetFont(tbWindow, kFontIDGeneva);
        tb_SetFontSize(tbWindow, 24);
        tb_SetFontStyle(tbWindow, tb_Bold);
        tb_DrawString(tbWindow, 5, 25, "Starting up...");
    }
    else
    {
        LOG_ERROR("GetNewCWindow(130) returned NULL - window creation failed!");
    }

    return;

#endif

    Window = GetNewCWindow(128, nil, (WindowPtr)-1L);

    if (Window != nil)
    {
        tbWindow = tb_SetWindowPtr(Window);
        MoveWindowStructure(Window, mainWindowPosition.h, mainWindowPosition.v);
#ifdef _SERVER
        ShowWindow(Window);
        SelectDocumentWindowWithoutRaise(Window);
#endif
    }

    // chatDialog = GetNewDialog(130, nil, (WindowPtr)-1L);
    // ShowWindow(GetDialogWindow(chatDialog));
    // SelectWindow(GetDialogWindow(chatDialog));
    // SetModelessDialogCallbackProc(chatDialog,

    tb_GetClientRect(tbWindow, &r);

    horizontalOffset = 0;

    verticalOffset = 0;

    // character floater
    tb_SetRect(&characterWindowRect, 0, 0, 238, 308);

    CreateNewWindow(kFloatingWindowClass, kWindowStandardFloatingAttributes, &characterWindowRect, &characterWindow);

    tbCharacterWindow = tb_SetWindowPtr(characterWindow);

    tb_SetWindowTitle(tbCharacterWindow, (char *)"Character");

    MoveWindowStructure(characterWindow, windowPosition[kCharacterWindow].h, windowPosition[kCharacterWindow].v);

    // map floater
    tb_SetRect(&mapWindowRect, 0, 0, 147, 131);

    CreateNewWindow(kFloatingWindowClass, kWindowStandardFloatingAttributes, &mapWindowRect, &mapWindow);

    tbMapWindow = tb_SetWindowPtr(mapWindow);

    tb_SetWindowTitle(tbMapWindow, (char *)"Map");

    MoveWindowStructure(mapWindow, windowPosition[kMapWindow].h, windowPosition[kMapWindow].v);

    // inventory floater
    tb_SetRect(&inventoryWindowRect, 0, 0, 238, 564);

    CreateNewWindow(kFloatingWindowClass, kWindowStandardFloatingAttributes, &inventoryWindowRect, &inventoryWindow);

    tbInventoryWindow = tb_SetWindowPtr(inventoryWindow);

    tb_SetWindowTitle(tbInventoryWindow, (char *)"Inventory");

    MoveWindowStructure(inventoryWindow, windowPosition[kInventoryWindow].h, windowPosition[kInventoryWindow].v);

    // Calendar floater
    tb_SetRect(&CalendarWindowRect, 0, 0, 238, 100);

    CreateNewWindow(kFloatingWindowClass, kWindowStandardFloatingAttributes, &CalendarWindowRect, &CalendarWindow);

    tbCalendarWindow = tb_SetWindowPtr(CalendarWindow);

    tb_SetWindowTitle(tbCalendarWindow, (char *)"Calendar");

    MoveWindowStructure(CalendarWindow, windowPosition[kCalendarWindow].h, windowPosition[kCalendarWindow].v);

    // get floater
    tb_SetRect(&packContentsWindowRect, 0, 0, 238, 564);

    CreateNewWindow(kFloatingWindowClass, kWindowStandardFloatingAttributes, &packContentsWindowRect, &packContentsWindow);

    tbPackContentsWindow = tb_SetWindowPtr(packContentsWindow);

    tb_SetWindowTitle(tbPackContentsWindow, (char *)"Get");

    MoveWindowStructure(packContentsWindow, windowPosition[kPackContentsWindow].h, windowPosition[kPackContentsWindow].v);

    // shop floater
    tb_SetRect(&shopContentsWindowRect, 0, 0, 238, 564);

    CreateNewWindow(kFloatingWindowClass, kWindowStandardFloatingAttributes, &shopContentsWindowRect, &shopContentsWindow);

    tbShopContentsWindow = tb_SetWindowPtr(shopContentsWindow);

    tb_SetWindowTitle(tbShopContentsWindow, (char *)"Buy");

    MoveWindowStructure(shopContentsWindow, windowPosition[kShopContentsWindow].h, windowPosition[kShopContentsWindow].v);

    // Trade floater
    tb_SetRect(&tradeWindowRect, 0, 0, 238, 564);
    CreateNewWindow(kFloatingWindowClass, kWindowStandardFloatingAttributes, &tradeWindowRect, &tradeWindow);
    tbTradeWindow = tb_SetWindowPtr(tradeWindow);
    tb_SetWindowTitle(tbTradeWindow, (char *)"Trade");
    MoveWindowStructure(tradeWindow, windowPosition[kTradeWindow].h, windowPosition[kTradeWindow].v);

    // sell floater
    tb_SetRect(&sellListWindowRect, 0, 0, 238, 564);

    CreateNewWindow(kFloatingWindowClass, kWindowStandardFloatingAttributes, &sellListWindowRect, &sellListWindow);

    tbSellListWindow = tb_SetWindowPtr(sellListWindow);

    tb_SetWindowTitle(tbSellListWindow, (char *)"Sell");

    MoveWindowStructure(sellListWindow, windowPosition[kSellListWindow].h, windowPosition[kSellListWindow].v);

    // id floater
    tb_SetRect(&idWindowRect, 0, 0, 238, 564);

    CreateNewWindow(kFloatingWindowClass, kWindowStandardFloatingAttributes, &idWindowRect, &idWindow);

    tbIDWindow = tb_SetWindowPtr(idWindow);

    tb_SetWindowTitle(tbIDWindow, (char *)"Identification");

    MoveWindowStructure(idWindow, windowPosition[kIDWindow].h, windowPosition[kIDWindow].v);

    // make floater
    tb_SetRect(&makeWindowRect, 0, 0, 238, 564);

    CreateNewWindow(kFloatingWindowClass, kWindowStandardFloatingAttributes, &makeWindowRect, &makeWindow);

    tbMakeWindow = tb_SetWindowPtr(makeWindow);

    tb_SetWindowTitle(tbMakeWindow, (char *)"Use Skill");

    MoveWindowStructure(makeWindow, windowPosition[kMakeWindow].h, windowPosition[kMakeWindow].v);

    // skills floater
    // Set the backing content height to the maximum possible skills layout.
    // SetWindowBounds can shrink/grow the window frame later, but the backing
    // surface created here is fixed-size for native window pipelines.
    tb_SetRect(&skillsWindowRect, 0, 0, 152, gr_GetSkillsWindowMaximumContentHeight());

    CreateNewWindow(kFloatingWindowClass, kWindowStandardFloatingAttributes, &skillsWindowRect, &skillsWindow);

    tbSkillsWindow = tb_SetWindowPtr(skillsWindow);

    tb_SetWindowTitle(tbSkillsWindow, (char *)"Skills");

    MoveWindowStructure(skillsWindow, windowPosition[kSkillsWindow].h, windowPosition[kSkillsWindow].v);

    // stats floater
    tb_SetRect(&statsWindowRect, 0, 0, 238, 105);

    CreateNewWindow(kFloatingWindowClass, kWindowStandardFloatingAttributes, &statsWindowRect, &statsWindow);

    tbStatsWindow = tb_SetWindowPtr(statsWindow);

    tb_SetWindowTitle(tbStatsWindow, (char *)"Statistics");

    MoveWindowStructure(statsWindow, windowPosition[kStatsWindow].h, windowPosition[kStatsWindow].v);

    // chat floater
    tb_SetRect(&chatWindowRect, 0, 0, 238, 564);

    CreateNewWindow(kFloatingWindowClass, kWindowStandardFloatingAttributes, &chatWindowRect, &chatWindow);

    tbChatWindow = tb_SetWindowPtr(chatWindow);

    tb_SetWindowTitle(tbChatWindow, (char *)"Text Log");

    MoveWindowStructure(chatWindow, windowPosition[kChatWindow].h, windowPosition[kChatWindow].v);

    // chess floater
    tb_SetRect(&chessWindowRect, 0, 0, 238, 373);

    CreateNewWindow(kFloatingWindowClass, kWindowStandardFloatingAttributes, &chessWindowRect, &chessWindow);

    tbChessWindow = tb_SetWindowPtr(chessWindow);

    tb_SetWindowTitle(tbChessWindow, (char *)"Chess");

    MoveWindowStructure(chessWindow, windowPosition[kChessWindow].h, windowPosition[kChessWindow].v);

    // bank floater
    tb_SetRect(&bankWindowRect, 0, 0, 238, 564);

    CreateNewWindow(kFloatingWindowClass, kWindowStandardFloatingAttributes, &bankWindowRect, &bankWindow);

    tbBankWindow = tb_SetWindowPtr(bankWindow);

    tb_SetWindowTitle(tbBankWindow, (char *)"Bank");

    MoveWindowStructure(bankWindow, windowPosition[kBankWindow].h, windowPosition[kBankWindow].v);

    // party floater
    tb_SetRect(&partyWindowRect, 0, 0, 188, 257);

    CreateNewWindow(kFloatingWindowClass, kWindowStandardFloatingAttributes, &partyWindowRect, &partyWindow);

    tbPartyWindow = tb_SetWindowPtr(partyWindow);

    tb_SetWindowTitle(tbPartyWindow, (char *)"Party");

    MoveWindowStructure(partyWindow, windowPosition[kPartyWindow].h, windowPosition[kPartyWindow].v);

    // quest floater
    tb_SetRect(&questWindowRect, 0, 0, 357, 199);

    CreateNewWindow(kFloatingWindowClass, kWindowStandardFloatingAttributes, &questWindowRect, &questWindow);

    tbQuestWindow = tb_SetWindowPtr(questWindow);

    tb_SetWindowTitle(tbQuestWindow, (char *)"Scroll"); // Dave "Quest"

    MoveWindowStructure(questWindow, windowPosition[kQuestWindow].h, windowPosition[kQuestWindow].v);

    // pets floater
    tb_SetRect(&petsWindowRect, 0, 0, 188, 360);

    CreateNewWindow(kFloatingWindowClass, kWindowStandardFloatingAttributes, &petsWindowRect, &petsWindow);

    tbPetsWindow = tb_SetWindowPtr(petsWindow);

    tb_SetWindowTitle(tbPetsWindow, (char *)"Pets");

    MoveWindowStructure(petsWindow, windowPosition[kPetsWindow].h, windowPosition[kPetsWindow].v);

    // about floater
    tb_SetRect(&aboutWindowRect, 0, 0, 267, 290);

    CreateNewWindow(kFloatingWindowClass, kWindowStandardFloatingAttributes, &aboutWindowRect, &aboutWindow);

    tbAboutWindow = tb_SetWindowPtr(aboutWindow);

    tb_SetWindowTitle(tbAboutWindow, (char *)"About Oberin");

    MoveWindowStructure(aboutWindow, (screenBits.bounds.right / 2) - 136, (screenBits.bounds.bottom / 2) - 150);

#if defined(DEBUG) && !defined(_SERVER)
    // tile info floater (debug builds only)
    tb_SetRect(&tileInfoWindowRect, 0, 0, 420, 200);

    CreateNewWindow(kFloatingWindowClass, kWindowStandardFloatingAttributes, &tileInfoWindowRect, &tileInfoWindow);

    tbTileInfoWindow = tb_SetWindowPtr(tileInfoWindow);

    tb_SetWindowTitle(tbTileInfoWindow, (char *)"Tile Info");

    MoveWindowStructure(tileInfoWindow, windowPosition[kTileInfoWindow].h, windowPosition[kTileInfoWindow].v);
#endif

    // Install drag handlers
    if (InstallTrackingHandler(gDragTrackingHandlerUPP, inventoryWindow, NULL) != noErr)
        tb_Halt();

    if (InstallReceiveHandler(gDragReceiveHandlerUPP, inventoryWindow, NULL) != noErr)
        tb_Halt();

    if (InstallTrackingHandler(gDragTrackingHandlerUPP, bankWindow, NULL) != noErr)
        tb_Halt();
    if (InstallReceiveHandler(gDragReceiveHandlerUPP, bankWindow, NULL) != noErr)
        tb_Halt();

    if (InstallTrackingHandler(gDragTrackingHandlerUPP, packContentsWindow, NULL) != noErr)
        tb_Halt();
    if (InstallReceiveHandler(gDragReceiveHandlerUPP, packContentsWindow, NULL) != noErr)
        tb_Halt();
    dragInitWindow = NULL;

#ifndef _SERVER
    // Reassert login window focus after all auxiliary window creation so first-launch
    // keyboard input is routed deterministically to the visible login surface.
    if (!onLine && logonWindow != nil)
    {
        SelectDocumentWindowWithoutRaise(logonWindow);
    }
#endif
}

/**@
FUNC: System7Dialog
PURPOSE: Legacy System 7 compatibility dialog (currently disabled/stub)
PARAMS: None
RETURNS: void
SIDE_EFFECTS: None (code commented out)
CALLED_BY: Startup checks (legacy)
*/
// ----------------------------------------------------------------- //
void System7Dialog(void)
// ----------------------------------------------------------------- //
{
    // carbon
    /*
            DialogPtr           Dialog;
            short                   itemHit=0;
            int                     h;
            int                     v;


            tb_SetCursor(0);
            Dialog = GetNewDialog(167, nil, (WindowPtr)-1L);
            if (Dialog!=NULL)
                {
                    SysBeep(0);
                    SetPortWindowPort(Dialog);
                    v = Dialog->portRect.top + ((screenBounds.bottom - Dialog->portRect.bottom) / 2) - 25;
                    h = Dialog->portRect.left + ((screenBounds.right - Dialog->portRect.right) / 2);
                    MoveWindow(Dialog, h, v, true);
                    ShowWindow(Dialog);
                    while (itemHit<1)
                        ModalDialog(nil, &itemHit);
                    DisposeDialog(Dialog);
                }

            ExitToShell();
    */
}

/**@
FUNC: InitMLTE
PURPOSE: Initializes Multilingual Text Engine (legacy - currently disabled/stub)
PARAMS: None
RETURNS: void
SIDE_EFFECTS: None (code commented out)
CALLED_BY: Initialize (legacy)
*/
// ----------------------------------------------------------------- //
void InitMLTE(void)
// ----------------------------------------------------------------- //
{
    // OSStatus                                       status;
    // SInt16                                             qdFontID;
    // TXNMacOSPreferredFontDescription   defaults;  // fontFamilyID, point size, style, and script code
    // TXNInitOptions                      options;

    // GetFNum("Geneva", &qdFontID);

    // defaults.fontID = qdFontID;
    // defaults.pointSize = kTXNDefaultFontSize;
    // defaults.encoding = CreateTextEncoding(kTextEncodingMacRoman, kTextEncodingDefaultVariant, kTextEncodingDefaultFormat);
    // defaults.fontStyle  = kTXNDefaultFontStyle;

    // options = kTXNWantMoviesMask | kTXNWantSoundMask | kTXNWantGraphicsMask;
    // options = 0;

    // status = TXNInitTextension(&defaults, 1, options);
}

/**@
FUNC: IsAppWindow
PURPOSE: Checks if a window is an application window with text object (legacy - returns false)
PARAMS: window - WindowPtr to check, object - output TXNObject pointer
RETURNS: Boolean (always false currently)
SIDE_EFFECTS: None
CALLED_BY: DoIdle, text handling routines
*/
// ----------------------------------------------------------------- //
Boolean IsAppWindow(WindowPtr window, TXNObject *object)
// ----------------------------------------------------------------- //
{
    // OSErr status = noErr;

    // status = GetWindowProperty(window, 'GRIT', 'tObj', sizeof(TXNObject), NULL, object);
    // return (window != NULL) && (GetWindowKind(window) == userKind);
    return false; //Temporary stub
}

/**@
FUNC: DoIdle
PURPOSE: Performs idle-time processing (legacy - currently disabled/stub)
PARAMS: None
RETURNS: void
SIDE_EFFECTS: None (code commented out)
CALLED_BY: MainLoop idle processing
*/
// ----------------------------------------------------------------- //
void DoIdle()
// ----------------------------------------------------------------- //
{
    // WindowPtr    window = FrontWindow();
    // TXNObject    object = NULL;

    // if (IsAppWindow(window, &object))
    // TXNIdle(object);

    // if (chatTE!=NULL)
    // TEIdle(teChat);
}

static bool FileExists(const char* path)
{
    struct stat st;
    return path && stat(path, &st) == 0;
}

#if defined(__APPLE__)
static bool DirectoryExists(const char* path)
{
    struct stat st;
    return path && stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

static bool HasExpectedRuntimeResources(const char* root)
{
    char path[PATH_MAX];

    // Shared runtime assets both client and server must resolve before startup
    // can switch into the bundle resource root.
    snprintf(path, sizeof(path), "%s/Oberin Graphics", root);
    if (!DirectoryExists(path))
    {
        return false;
    }

#ifndef _SERVER
    // Client builds still require audio assets in the runtime root. Server
    // builds intentionally omit Oberin Sounds from their packaged layout.
    snprintf(path, sizeof(path), "%s/Oberin Sounds", root);
    if (!DirectoryExists(path))
    {
        return false;
    }
#endif

#ifdef _SERVER
    snprintf(path, sizeof(path), "%s/OberinServer.rsrc", root);
    return FileExists(path);
#else
    snprintf(path, sizeof(path), "%s/OberinClient.rsrc", root);
    return FileExists(path);
#endif
}

static bool TrySwitchToRuntimeRoot(const char* candidatePath, const char* restorePath)
{
    if (!candidatePath || candidatePath[0] == '\0')
    {
        return false;
    }

    if (chdir(candidatePath) != 0)
    {
        return false;
    }

    if (HasExpectedRuntimeResources("."))
    {
        return true;
    }

    if (restorePath && restorePath[0] != '\0')
    {
        (void)chdir(restorePath);
    }

    return false;
}

static bool IsTruthyEnvVar(const char* name)
{
    const char* value = getenv(name);
    if (!value || value[0] == '\0')
    {
        return false;
    }

    return strcmp(value, "0") != 0 &&
           strcmp(value, "false") != 0 &&
           strcmp(value, "FALSE") != 0;
}

static void ConfigureStartupWorkingDirectory(void)
{
    char previousCwd[PATH_MAX] = {0};
    (void)getcwd(previousCwd, sizeof(previousCwd));

    // SDL gives the executable directory (inside .app/Contents/MacOS on macOS).
    const char* basePath = SDL_GetBasePath();
    if (!basePath || basePath[0] == '\0')
    {
        return;
    }

    // Primary runtime layout for macOS bundles (and compatible with App Translocation):
    // resources are loaded from inside .app/Contents/Resources.
    char inBundleResources[PATH_MAX];
    snprintf(inBundleResources, sizeof(inBundleResources), "%s../Resources", basePath);

    bool switched = TrySwitchToRuntimeRoot(inBundleResources, previousCwd);

    // Legacy developer fallback: resources next to the .app bundle.
    // Disabled by default for translocation-safe release behavior; enable explicitly for local dev.
    if (!switched && IsTruthyEnvVar("OBERIN_ENABLE_SIBLING_RUNTIME_FALLBACK"))
    {
        char siblingRuntimeRoot[PATH_MAX];
        snprintf(siblingRuntimeRoot, sizeof(siblingRuntimeRoot), "%s../../../", basePath);
        switched = TrySwitchToRuntimeRoot(siblingRuntimeRoot, previousCwd);
    }

    if (!switched && previousCwd[0] != '\0')
    {
        (void)chdir(previousCwd);
    }

}
#else
static void ConfigureStartupWorkingDirectory(void)
{
}
#endif

static void sh_StopServerRuntimeServices(void)
{
#ifdef _SERVER
    // Server-side helper services own background threads/sockets and must be
    // stopped on every exit path, including Pomme::QuitRequest, so process
    // teardown never reaches global std::thread destruction with joinable work
    // still live.
    svctl_Stop();
    ccsvc_Stop();
    notifysvc_EmitServerStopped();
    notifysvc_Stop();
    serverruntimeconfig_Stop();
#endif
}

#if !defined(_SERVERONLY)
static void sh_RequestMusicVolumeResync(void)
{
    gPendingMusicVolumeResync = true;
}

static void sh_ApplyPendingMusicVolumeResync(void)
{
    if (!gPendingMusicVolumeResync)
    {
        return;
    }

    if (gMusicVolume <= 0)
    {
        StopAsyncLoop();
        gPendingMusicVolumeResync = false;
        return;
    }

    if (!IsMusicPlaying())
    {
        return;
    }

    SetMusicAmp();
    gPendingMusicVolumeResync = false;
}
#endif


static short ChooseNextMusicTrackId(short forcedTrackId)
{
    enum
    {
        kMusicTrackCount = 6
    };

    static short sMusicShuffleBag[kMusicTrackCount] = {0};
    static short sMusicShuffleRemaining = 0;
    static short sLastMusicTrackId = 0;
    static bool sLoadedPersistedShuffleState = false;


    if (forcedTrackId >= 1 && forcedTrackId <= kMusicTrackCount)
    {
        return forcedTrackId;
    }

    if (sMusicShuffleRemaining <= 0 || sMusicShuffleRemaining > kMusicTrackCount)
    {
        short index;
        for (index = 0; index < kMusicTrackCount; ++index)
        {
            sMusicShuffleBag[index] = (short)(index + 1);
        }

        for (index = (short)(kMusicTrackCount - 1); index > 0; --index)
        {
            const short swapIndex = (short)(tb_Rnd(1, index + 1) - 1);
            const short temp = sMusicShuffleBag[index];
            sMusicShuffleBag[index] = sMusicShuffleBag[swapIndex];
            sMusicShuffleBag[swapIndex] = temp;
        }

        if (kMusicTrackCount > 1 && sMusicShuffleBag[0] == sLastMusicTrackId)
        {
            const short temp = sMusicShuffleBag[0];
            sMusicShuffleBag[0] = sMusicShuffleBag[1];
            sMusicShuffleBag[1] = temp;
        }

        sMusicShuffleRemaining = kMusicTrackCount;
    }

    const short trackId = sMusicShuffleBag[kMusicTrackCount - sMusicShuffleRemaining];
    sMusicShuffleRemaining--;
    sLastMusicTrackId = trackId;


    return trackId;
}


static bool IsStrictResourceCheckEnabled(void)
{
    const char* strict = getenv("OBERIN_STRICT_RESOURCE_CHECKS");
    if (!strict)
    {
        return false;
    }

    return strcmp(strict, "1") == 0 ||
           strcmp(strict, "true") == 0 ||
           strcmp(strict, "TRUE") == 0 ||
           strcmp(strict, "yes") == 0 ||
           strcmp(strict, "on") == 0;
}

static void HandleMissingStartupResource(bool strictMode, const char* warningMessage)
{
    printf("%s\n", warningMessage);

    if (strictMode)
    {
        printf("Fatal: OBERIN_STRICT_RESOURCE_CHECKS is enabled; aborting startup.\n");
        ExitToShell();
    }
}

// ----------------------------------------------------------------- //
void Initialize(void)
// ----------------------------------------------------------------- //
{
    // SysEnvRec                            thisWorld;
    OSErr e;
    long theDirID;
    TBoolean isDirectory;
    int i;
    long response = 0;
    CFStringRef locale = CFSTR("fr_FR");
    const bool strictResourceChecks = IsStrictResourceCheckEnabled();

    // Startup enters a neutral UI state before any gameplay cursor logic runs (cursor 0).
    tb_SetCursor(0);

    // Commenting out updater code
    // gUpdating = false;

    rs_InitCalendar();

    if (FileExists("OldOberin")) { // Auto-updater
        remove("OldOberin");
    }

    usingX = false;
    e = Gestalt(gestaltSystemVersion, &response);

    if (response >= 0x00001000)
        usingX = true;

#ifndef _SERVERONLY
    // ------------- system 7 version ------------- //
    // if (SysEnvirons(1, &thisWorld)==noErr)
    // if (thisWorld.systemVersion < 0x0700)
    // System7Dialog();

    // ------------- screen size ------------- //
    // if ((screenBounds.right<800) || (screenBounds.bottom<600)) // gs carbon
    // {
    // tb_DoDialog(133);
    // ExitToShell();
    // }

    // ------------- screen depth ------------- //
    // if ((SupportsDepth(GetMainDevice(),8)==false) && (SupportsDepth(GetMainDevice(),16)==false) && (SupportsDepth(GetMainDevice(),32)==false))
    // {
    // tb_DoDialog(166);   // gs carbon
    // ExitToShell();
    // }

    // ------------- system 8.5 version ------------- //
    // if (SysEnvirons(1, &thisWorld)==noErr)
    // if (thisWorld.systemVersion < 0x0850)
    // {
    // tb_DoDialog(167);
    // ExitToShell();
    // }

    gDragTrackingHandlerUPP = NewDragTrackingHandlerUPP(dragTrackingHandler);

    gDragReceiveHandlerUPP = NewDragReceiveHandlerUPP(dragReceiveHandler);

    // Shouldn't be necessary
    //if (NSpInitialize == nil)
    //{
    //    tb_DoDialog(129);
    //    ExitToShell();
    //}

#endif

#ifndef _SERVERONLY
    // EnterMovies();

#endif

    fflush(stdout);
    fflush(stdout);
    
    // Keep CoreAudio device probing output-only on macOS to avoid microphone
    // permission prompts when the game only needs playback.
#if defined(__APPLE__)
    SDL_SetHint("SDL_AUDIO_COREAUDIO_INCLUDE_RECORDING_DEVICES", "0");
#endif

    // Initialize SDL3 before Pomme and Toolbox
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        printf("SDL initialization failed: %s\n", SDL_GetError());
        ExitToShell();
    }


    // Keep runtime resource resolution stable across Finder/Xcode/Ninja launches.
    ConfigureStartupWorkingDirectory();

#ifdef _SERVER
    if (!rp_RunServerStartupMigration())
    {
        printf("Fatal: server startup migration failed; writable runtime state is unavailable.\n");
        ExitToShell();
    }
#endif

    
    // Initialize Pomme after SDL
    try {
        Pomme::Init();
    } catch (const std::exception& e) {
        printf("Pomme initialization failed: %s\n", e.what());
        ExitToShell();
    }

    tb_InitializeToolbox();
    
    // Initialize SDL3_TTF for Mac Classic font rendering
    if (!TTF_Init()) {
        printf("TTF_Init failed: %s\n", SDL_GetError());
        ExitToShell();
    }
    printf("SDL3_TTF initialized successfully\n");

    // Simplified: Skip directory lookup and use direct path for FSSpec
    // Since resource loading is disabled anyway, we just need valid FSSpec structures
    
    e = FSMakeFSSpec(AppFSSpec.vRefNum, 0, "Oberin Graphics:General.pxt", &GraphicsFSSpec);

    // Test: Try to re-enable POMME resource loading for .pxt files  
    theGraphRes = FSpOpenResFile(&GraphicsFSSpec, fsRdPerm);

    if (theGraphRes == -1)
    {
        HandleMissingStartupResource(
            strictResourceChecks,
            "Warning: Can't open graphics data. 'General.pxt' should be in the Oberin Graphics folder."
        );
    }

#ifndef _SERVERONLY
    e = FSMakeFSSpec(AppFSSpec.vRefNum, 0, "Oberin Graphics:Emblems.pxt", &EmblemsFSSpec);
    
    // Test: Try to re-enable POMME resource loading for .pxt files
    theEmblemsRes = FSpOpenResFile(&EmblemsFSSpec, fsRdPerm);
    
    if (theEmblemsRes == -1)
    {
        HandleMissingStartupResource(
            strictResourceChecks,
            "Warning: Can't open graphics data. 'Emblems.pxt' should be in the Oberin Graphics folder."
        );
    }
    
    // Open classic client resource file that contains assorted UI PICTs (e.g., minimap 22xx)
    {
        FSSpec ClientResourceFSSpec;
        short theClientRes;
        e = FSMakeFSSpec(AppFSSpec.vRefNum, 0, "OberinClient.rsrc", &ClientResourceFSSpec);
        theClientRes = FSpOpenResFile(&ClientResourceFSSpec, fsRdPerm);
        if (theClientRes == -1)
        {
            HandleMissingStartupResource(
                strictResourceChecks,
                "Warning: Can't open client resource file 'OberinClient.rsrc'. Minimap and other UI PICTs may be missing."
            );
        }
        else
        {
            printf("Client: Loaded OberinClient.rsrc resource file (refNum: %d)\n", theClientRes);
        }
    }
    
    e = FSMakeFSSpec(AppFSSpec.vRefNum, 0, "Oberin Sounds:Sounds.sds", &SoundFSSpec);
    // Pomme can handle .sds resource files - re-enabling
    theSoundRes = FSpOpenResFile(&SoundFSSpec, fsRdPerm);
    if (theSoundRes == -1) {
        HandleMissingStartupResource(
            strictResourceChecks,
            "Warning: Could not open Sounds.sds resource file"
        );
    }
    e = HSetVol(NULL, AppFSSpec.vRefNum, AppFSSpec.parID);
#endif

#ifdef _SERVER
    // Server-specific resource loading: OberinServer.rsrc contains Picture 10000 for server background
    FSSpec ServerResourceFSSpec;
    short theServerRes;
    
    e = FSMakeFSSpec(AppFSSpec.vRefNum, 0, "OberinServer.rsrc", &ServerResourceFSSpec);
    theServerRes = FSpOpenResFile(&ServerResourceFSSpec, fsRdPerm);
    
    if (theServerRes == -1)
    {
        HandleMissingStartupResource(
            strictResourceChecks,
            "Warning: Can't open server graphics data. 'OberinServer.rsrc' should be in the server directory."
        );
    }
    else
    {
        printf("Server: Loaded OberinServer.rsrc resource file (refNum: %d)\n", theServerRes);
    }
#endif

    // GetDateTime((unsigned long*) &qd.randSeed); // gs carbon

#ifdef _DEBUGGING
    tb_GetPicture(5128, true);
    tb_GetPicture(5129, true);
    tb_GetPicture(5144, true);
    tb_GetPicture(5145, true);
    tb_GetPicture(5148, true);
    tb_GetPicture(5149, true);
    tb_GetPicture(5150, true);
    tb_GetPicture(5151, true);
    tb_GetPicture(5173, true);
    tb_GetPicture(5174, true);
    tb_GetPicture(5180, true);
    tb_GetPicture(5181, true);
    tb_GetPicture(5182, true);
    tb_GetPicture(5183, true);
    tb_GetPicture(5184, true);
    tb_GetPicture(5185, true);
    tb_GetPicture(5217, true);
    tb_GetPicture(5218, true);
    tb_GetPicture(5219, true);
    tb_GetPicture(5221, true);
    tb_GetPicture(5225, true);
    tb_GetPicture(5226, true);
    tb_GetPicture(5222, true);
    tb_GetPicture(5152, true);
    tb_GetPicture(5153, true);
    tb_GetPicture(5224, true);
    tb_GetPicture(5235, true);
    tb_GetPicture(5236, true);
    tb_GetPicture(5227, true);
    tb_GetPicture(5228, true);
    tb_GetPicture(5231, true);
    tb_GetPicture(5232, true);
    tb_GetPicture(5233, true);
    tb_GetPicture(5234, true);
    tb_GetPicture(5237, true);
    tb_GetPicture(5238, true);
    tb_GetPicture(5300, true);
    tb_GetPicture(5301, true);
    tb_GetPicture(5500, true);
    tb_GetPicture(5501, true);
    tb_GetPicture(5550, true);
    tb_GetPicture(5551, true);
    // tb_GetPicture(5600, true);
    // tb_GetPicture(5601, true);
#endif

    // Error = AEInstallEventHandler(kCoreEventClass, kAEOpenApplication, NewAEEventHandlerProc(MyHandleOApp), 0, false);
    // Error = AEInstallEventHandler(kCoreEventClass, kAEOp}ocuments,   NewAEEventHandlerProc(MyHandleODoc), 0, false);
    // Error = AEInstallEventHandler(kCoreEventClass, kAEPrintDocuments,  NewAEEventHandlerProc(MyHandlePDoc), 0, false);
    // Error = AEInstallEventHandler(kCoreEventClass, kAEQuitApplication, NewAEEventHandlerProc(MyHandleQuit), 0, false);

    // NewRoutineDescriptor((ProcPtr)(QuitAppleEventHandler),uppAEEventHandlerProcInfo, GetCurrentArchitecture());
    // err = AEInstallEventHandler( kCoreEventClass, kAEQuitApplication, NewAEEventHandlerUPP(QuitAppleEventHandler), 0, false );

    Error = AEInstallEventHandler(kCoreEventClass, kAEOpenApplication, NewAEEventHandlerUPP(MyHandleOApp), 0, false);
    Error = AEInstallEventHandler(kCoreEventClass, kAEOpenDocuments, NewAEEventHandlerUPP(MyHandleODoc), 0, false);
    Error = AEInstallEventHandler(kCoreEventClass, kAEPrintDocuments, NewAEEventHandlerUPP(MyHandlePDoc), 0, false);
    Error = AEInstallEventHandler(kCoreEventClass, kAEQuitApplication, NewAEEventHandlerUPP(MyHandleQuit), 0, false);

    // AEEventHandlerUPP myUPP

    //=NewRoutineDescriptor((ProcPtr)(QuitAppleEventHandler),uppAEEventHandlerProcInfo, GetCurrentArchitecture());

    // err = AEInstallEventHandler( kCoreEventClass, kAEQuitApplication, NewAEEventHandlerUPP(QuitAppleEventHandler), 0, false );

    // myGenericFilter  = (UniversalProcPtr)NewRoutineDescriptor((ProcPtr)&GenericFilter, uppModalFilterProcInfo, GetCurrentISA());

    // myGenericFilter = (UniversalProcPtr)NewModalFilterUPP((ProcPtr)&GenericFilter, uppModalFilterProcInfo, GetCurrentISA());

    // myGenericFilter = NewModalFilterUPP((ProcPtr)&GenericFilter);
    myGenericFilter = NewModalFilterUPP(GenericFilter);

    InitMLTE();

    Done = false;
    onLine = false;

#ifndef _SERVERONLY
    sp_InitSplash();
#endif

    for (i = 0; i < kMaxWindows; i++)
        windowVisible[i] = false;

    gotFirstRefresh = false;

    nextKeyCheck = 0;

    strcpy(buildString, __DATE__);

    strcat(buildString, " at ");

    strcat(buildString, __TIME__);
}
/*
// ----------------------------------------------------------------- //
void startMusic(void)
// ----------------------------------------------------------------- //

{
    int track;
    Str255 name = {0}; // Initialize to prevent crashes from garbage length byte
    OSErr err;
    long theDirID;
    TBoolean isDirectory;

    // if (musicOn==false)
    // return;

    if (gMusicVolume == 0)
        return;

    track = tb_Rnd(1, 5);

    if (track == 1)
        tb_CtoPStr255("music 1", name);

    if (track == 2)
        tb_CtoPStr255("music 2", name);

    if (track == 3)
        tb_CtoPStr255("music 3", name);

    if (track == 4)
        tb_CtoPStr255("music 4", name);

    if (track == 5)
        tb_CtoPStr255("music 5", name);

    // Build direct path for sound file
    char soundPath[256];
    snprintf(soundPath, sizeof(soundPath), "Oberin Sounds:%.*s", name[0], name+1);
    
    err = FSMakeFSSpec(AppFSSpec.vRefNum, 0, soundPath, &MusicFSSpec);

    if (err != noErr)
        return;

    err = OpenMovieFile(&MusicFSSpec, &musicRefNum, fsRdPerm);

    if (err != noErr)
        return;

    if (theMusic != NULL)
        DisposeMovie(theMusic);

    theMusic = NULL;

    err = NewMovieFromFile(&theMusic, musicRefNum, 0, 0, 0, 0);

    if (err != noErr)
        return;

    CloseMovieFile(musicRefNum);

    if (theMusic != NULL)
    {
        SetMovieVolume(theMusic, mv_GetMusicAmplitude(gMusicVolume));
        StartMovie(theMusic);
    }
}*/

// ----------------------------------------------------------------- //
void startMusic(void)
// ----------------------------------------------------------------- //

{
    OSErr err;
    short trackToPlay;

    if (gMusicVolume == 0)
    {
        StopAsyncLoop();
        return;
    }

    trackToPlay = ChooseNextMusicTrackId(0);

    // All authored music tracks now flow through the same POMME file->sampled
    // sound resource loader, including the legacy Standard MIDI track 6.
    err = PlayAsyncLoop(trackToPlay);
    if (err != noErr)
    {
        printf("startMusic: PlayAsyncLoop failed with error %d\n", err);
        return;
    }


    SetMusicAmp();
#if !defined(_SERVERONLY)
    sh_RequestMusicVolumeResync();
#endif
}

// ----------------------------------------------------------------- //
void MyQTModelessCallbackCallback(EventRecord *theEvent, DialogPtr theDialog, SInt16 *itemHit)
// ----------------------------------------------------------------- //

{
}

// ----------------------------------------------------------------- //
TBoolean EventFilter(EventRecord *theEvent, WindowPtr theFrontWindow)
// ----------------------------------------------------------------- //

{
    // Handle       editFieldHandle;
    // short        aType;
    Point tempPt;
    Rect editFieldRect;
    char theKey;
    // short        theHiliteCode;

    // if ( ((WindowRecord *)theFrontWindow)->windowKind == dialogKind )
    // GetDialogItem((DialogPtr)theFrontWindow, 1, &aType, &editFieldHandle, &editFieldRect);

    switch (theEvent->what)
    {
    case mouseDown:
    case mouseUp:
        tempPt = theEvent->where;
        GlobalToLocal(&tempPt);

        /* Check if the mouseDown was in the editText field         */
        /* (like for text selection or cursor placement.  If        */
        /* the checkbox isn't checked, do nothing and return        */
        /* false so DialogSelect doesn't mess with it.              */

        if (PtInRect(tempPt, &editFieldRect))
            return false;

        break;

    case keyDown:
    case autoKey:
        theKey = theEvent->message & charCodeMask;

        if ((theEvent->modifiers & cmdKey) != 0)
        {
            long menuResult;

            // AdjustMenus();
            menuResult = MenuKey(theKey);

            // if ( (menuResult  >> 16) != 0 )
            ///{
            // Boolean editOpPerformed = MenuCommand(menuResult);

            // if ( editOpPerformed == true )
            /* You may ask yourself, "Why are we exiting when an    */
            /* edit operation is performed?"  Well, DialogSelect    */
            /* performs some automatic handling for any editText    */
            /* items that may be in the Dialog, and since we've     */
            /* already handled them in MenuCommand() we don't       */
            /* want  DialogSelect to do anything                    */
            // return false;
            //}
        }
        else if (((theEvent->message) & charCodeMask) == 0x1B)
        {
            /* Was Cancel hit?  We could also check for Return  */
            /* or Enter being hit, but in this example the edit */
            /* text field is multi-lined, so I'm quitting on    */
            /* return.  You get the idea..                      */
            // FakeButtonHilite((DialogPtr)theFrontWindow, kCancelButton);
            // DisposeDialog((DialogPtr)theFrontWindow);
            // return false;
        }

        // if ( (((DialogPeek)theFrontWindow)->editField + 1 == kEditTextField)
        // && (GetControlValue(GetCtlHandle((DialogPtr)theFrontWindow, 1)) == false) )
        /* Finally, if any non-command keystrokes were      */
        /* entered and the edit field is disabled, exit.    */
        return false;

        break;

    case activateEvt:
        /* This is where we take care of hiliting the       */
        /* controls according to whether or not the dialog  */
        /* is frontmost.                                    */
        // theFrontWindow = (WindowPtr)theEvent->message;
        // if ( (theEvent->modifiers & activeFlag) == true )
        // theHiliteCode = 0;
        // else
        // theHiliteCode = 255;

        // HiliteAllControls((WindowPtr)theFrontWindow, theHiliteCode);
        // InvalThisItemRect(theDialog, kEditTextField);

        return false;
    }

    /* If we haven't returned false by now, go ahead    */
    /* and return true so DialogSelect can do its       */
    /* thing, like update the window, deal with an      */
    /* item hit, etc.                                   */
    return true;
}

// ----------------------------------------------------------------- //
void DoDialogEvent(EventRecord *theEvent)
// ----------------------------------------------------------------- //

{
    // DialogPtr        theDialog = (DialogPtr)FrontWindow();
    // short             theItem;
    // GrafPtr          origPort;

    // GetPort(&origPort);
    // SetPortWindowPort(GetDialogWindow(chatDialog));

    // if ( EventFilter(theEvent, GetDialogWindow(chatDialog)) != false )
    //{
    // if ( DialogSelect(theEvent, &chatDialog, &theItem) == true )
    // {
    // if ( theDialog != nil )
    //{
    // ControlHandle       tempHandle;
    // short                   newTEItem = 1;
    // Boolean               newControlVal = true;

    // switch ( theItem )
    // {

    // case 1:
    // break;

    // }
    //}
    //}
    // }

    // SetPort(origPort);
    // return;

    // BailOut:
    // DebugStr((StringPtr)"GetCtlHandle in DoDialogEvent failed");
}

/*
// ----------------------------------------------------------------- //
TBoolean GenericFilter (DialogPtr theDialog, EventRecord *theEvent, SInt16 *itemHit)
// ----------------------------------------------------------------- //

{ // gs carbon

    char                        theChar;
    short                       kind;
    Handle                  item;
    TRect                       box;

    switch (theEvent->what)
        {
            case keyDown:
                theChar=(char)(theEvent->message & charCodeMask);
                if ((((theEvent->modifiers & cmdKey) !=0) && (theChar=='.')) || (theChar==(char)27))
                    {
                        *itemHit=kCancelButton;
                        GetDialogItem(theDialog, kCancelButton, &kind, &item, &box);
                        HiliteControl((ControlHandle)item, 1);
                        return true;
                    };
                if ((theChar==(char)13) || (theChar==(char)3))
                    {
                        *itemHit=kOKButton;
                        GetDialogItem(theDialog, 1, &kind, &item, &box);
                        HiliteControl((ControlHandle)item, kOKButton);
                        return true;
                    };
                break;
            case updateEvt:

                {Update(GetDialogWindow(theDialog));
                SetPortWindowPort(GetDialogWindow(theDialog));
                //PenPat(&qd.black);
                DrawDialog(theDialog);
                //GetDialogItem(theDialog, kOKButton, &kind, &item, &box);
                //tb_InsetRect(&box, -4, -4);
                //PenSize(3,3);
                //FrameRoundRect(&box, 15, 15);
                }Update(GetDialogWindow(theDialog));
                //if (Window!=nil)
                //  {
                //      SetPortWindowPort(Window);
                    //  InvalRect(&Window->portRect); // gs carbon
                //      {Update(Window);
                //      UpdateEvent(tbWindow);
                //      }Update(Window);
                //  }
                SetPortWindowPort(GetDialogWindow(theDialog));

                break;
        }
        return false;

}
*/
// ----------------------------------------------------------------- //
TBoolean GenericFilter(DialogPtr theDialog, EventRecord *theEvent, SInt16 *itemHit)
// ----------------------------------------------------------------- //

{
    char theChar;
    short kind;
    Handle item;
    TRect box;
    BitMap screenBits;
    short windowPart;
    Point globalPt = theEvent->where;
    WindowPtr wp;
    Pattern black;

    GetQDGlobalsScreenBits(&screenBits);
    GetQDGlobalsBlack(&black);

    switch (theEvent->what)
    {
    case mouseDown:
        windowPart = FindWindow(globalPt, &wp);

        if (windowPart == inDrag)
        {
            InitCursor();
            SetPortWindowPort(wp);
            DragWindow(wp, theEvent->where, &screenBits.bounds);
            return (true);
        }

        if (windowPart == inGoAway)
        {
            SetPortWindowPort(wp);

            if (TrackGoAway(wp, globalPt))
                *itemHit = kCancelButton;

            return (true);
        }

        break;

    case keyDown:
        theChar = (char)(theEvent->message & charCodeMask);

        if ((((theEvent->modifiers & cmdKey) != 0) && (theChar == '.')) || (theChar == (char)27))
        {
            *itemHit = kCancelButton;
            GetDialogItem(theDialog, kCancelButton, &kind, &item, &box);
            HiliteControl((ControlHandle)item, 1);
            return true;
        };

        if ((theChar == (char)13) || (theChar == (char)3))
        {
            *itemHit = kOKButton;
            GetDialogItem(theDialog, 1, &kind, &item, &box);
            HiliteControl((ControlHandle)item, kOKButton);
            return true;
        };

        break;

    case updateEvt:
        BeginUpdate(GetDialogWindow(theDialog));

        SetPortDialogPort(theDialog);

        DrawDialog(theDialog);

        EndUpdate(GetDialogWindow(theDialog));

        // if (Window!=nil)
        // {
        // SetPortWindowPort(Window);
        // {Update(Window);
        // UpdateEvent(tbWindow);
        // }Update(Window);
        // }
        SetPortDialogPort(theDialog);

        break;
    }

    return false;
}

// ----------------------------------------------------------------- //
void SetUpMenus(void)
// ----------------------------------------------------------------- //

{
    // OSErr     e;
    short Index;

    myMenus[kAppleM] = GetMenu(kAppleID);
    // App}ResMenu(myMenus[kAppleM], 'DRVR');

    myMenus[kFileM] = GetMenu(kFileID);
    myMenus[kEditM] = GetMenu(kEditID);
    myMenus[kActionM] = GetMenu(kActionID);
    myMenus[kViewM] = GetMenu(kViewID);
    myMenus[kPrefsM] = GetMenu(kPrefsID);

    myMenus[kSoundM] = GetMenu(kSoundID);
    myMenus[kMusicM] = GetMenu(kMusicID);

    for (Index = kAppleM; Index <= kPrefsM; Index++)
        InsertMenu(myMenus[Index], 0);

    InsertMenu(myMenus[kSoundM], -1);

    InsertMenu(myMenus[kMusicM], -1);

    gSpeechFontMenu = NewMenu(kSpeechFontMenuID, (ConstStr255Param)"Chat/Speech Font");
    if (gSpeechFontMenu != NULL)
    {
        AppendMenuItemText(gSpeechFontMenu, "Classic Script");
        AppendMenuItemText(gSpeechFontMenu, "Readable Sans (JP)");
        AppendMenuItemText(gSpeechFontMenu, GetClassicInterfaceFontName());
        AppendMenuItemText(gSpeechFontMenu, "-");
        AppendMenuItemText(gSpeechFontMenu, "Weight: Normal");
        AppendMenuItemText(gSpeechFontMenu, "Weight: Bold");
        AppendMenuItemText(gSpeechFontMenu, "-");
        AppendMenuItemText(gSpeechFontMenu, "Size: Normal");
        AppendMenuItemText(gSpeechFontMenu, "Size: Bigger");

        AppendMenuItemText(myMenus[kPrefsM], "-");
        AppendMenuItemText(myMenus[kPrefsM], "Chat/Speech Font");
        SetMenuItemSubmenu(myMenus[kPrefsM], CountMenuItems(myMenus[kPrefsM]), gSpeechFontMenu);
    }

#if defined(DEBUG) && !defined(_SERVER)
    // Add debug menu items (client debug builds only)
    AppendMenuItemText(myMenus[kViewM], "Tile Info");
    AppendMenuItemText(myMenus[kPrefsM], "-");
    AppendMenuItemText(myMenus[kPrefsM], "Show Tile Highlight");
    gTileHighlightMenuItem = CountMenuItems(myMenus[kPrefsM]);
    CheckMenuItem(myMenus[kPrefsM], gTileHighlightMenuItem, true);
#endif

    gAppleQuitMenuItem = 0;

    if (usingX)
    {
        // Modern builds render the app menu inside our custom menu bar.
        // Add a classic "Quit" entry under About so native users have an
        // in-menu quit path even without platform-global app menus.
        AppendMenuItemText(myMenus[kAppleM], "Quit");
        gAppleQuitMenuItem = CountMenuItems(myMenus[kAppleM]);
        SetItemCmd(myMenus[kAppleM], gAppleQuitMenuItem, 'Q');
    }

    if (usingX == false)
    {
        AppendMenuItemText(myMenus[kFileM], "-");
        AppendMenuItemText(myMenus[kFileM], "Quit");
        SetItemCmd(myMenus[kFileM], 5, 'Q');
    }

    // MENU resource 130 starts with Edit items disabled; explicitly enable
    // Paste so Cmd/Ctrl+V can route through standard menu handling.
    EnableMenuItem(myMenus[kEditM], kEditPasteItem);

    // e=HMGetHelpMenuHandle(&theHelpMenu);
    // origHelpItems=CountMenuItems(theHelpMenu);
    // App}Menu(theHelpMenu, "Call Game Master");
    // App}Menu(theHelpMenu, "Oberin Website...");
    // callGMItem=origHelpItems+1;
    // oberinWebsiteItem=origHelpItems+2;
    DrawMenuBar();
}

static void sh_HandlePasteMenuItem(void)
{
#ifndef _SERVERONLY
    char *clipboardText;

    clipboardText = SDL_GetClipboardText();
    if (clipboardText == NULL || clipboardText[0] == '\0')
    {
        if (clipboardText != NULL)
            SDL_free(clipboardText);
        return;
    }

    if (onLine)
        cm_PasteText(clipboardText);
    else
        sp_PasteText(clipboardText);

    SDL_free(clipboardText);
#endif
}

void sh_RequestGracefulQuit(void)
{
    Done = true;
}

// ----------------------------------------------------------------- //
void DoMenus(int32_t menuResult)
// ----------------------------------------------------------------- //

{
    int16 theMenu = (menuResult >> 16);
    int16 theItem = (menuResult & 0x0000FFFF);
    Str255 name = {0}; // Initialize to prevent crashes from garbage length byte
    // int                  playerIndex;
    int top;
    // int                  temp;
    Str255 quitTitle = "Update in process", quitString = "Do you really want to abort the update process?";
    short itemHit = 0;

    // Menu navigation should always present the default arrow cursor (cursor 0).
    tb_SetCursor(0);

    switch (theMenu)
    {

    case kAppleID:
    {
        GetMenuItemText(myMenus[kAppleM], theItem, name);
        // if (theItem>1)
        // Op}eskAcc(name);
        // else

        if (theItem == kAppleAboutItem)
        {
            // tb_DoDialog(134);
#ifndef _SERVERONLY
            // Toggle About window visibility
            if (windowVisible[kAboutWindow]) {
                gr_CloseFloatingWindow(tbAboutWindow);
            } else {
                gr_OpenFloatingWindow(tbAboutWindow);
                windowVisible[kAboutWindow] = true;
                UpdateEvent(tbAboutWindow);
            }
#endif
            // gr_AddText("--------------------------",true,true);
            // gr_AddText("Oberin version 0.1.7b2.",true,true);
            // gr_AddText("--------------------------",true,true);
        }
        else if (gAppleQuitMenuItem > 0 && theItem == gAppleQuitMenuItem)
        {
#ifdef _SERVERONLY
            svctl_RequestImmediateShutdown();
#else
            sh_RequestGracefulQuit();
#endif
        }
    }

    break;

    case kFileID:

        switch (theItem)
        {

        case kCloseItem:
        {
            top = gr_TopOfWindowStack();

            if (top > 0)
                gr_CloseFloatingWindowID(top);
        }

        break;

        case kLogOffItem:
        {
#ifndef _SERVERONLY

            sh_ClearShopContents();
            sh_ClearSellList();
            ct_ClearClientContents();
            gr_CloseFloatingWindow(tbShopContentsWindow);
            gr_CloseFloatingWindow(tbSellListWindow);
            ClearPlayerAction();

            fi_FlushTextLog();
            sh_ClearNextEndSessionDialog();
            sp_OnLogout();
            nw_SendAction(kLogOff, kHighPriority, kSendNow, true);
            nw_ShutdownNetworking();
            onLine = false;
            // Preserve saved window visibility preferences across logout.
            // We only want to hide windows for the session transition, not clear
            // the user's persisted reopen-on-login state.
            gr_TempHideAllWindows();
            sp_InitSplash();
            UpdateEvent(tbLogOnWindow);
            ShowWindow(logonWindow);

#endif
        }

        break;

        case kQuit:
#ifdef _SERVERONLY
            svctl_RequestImmediateShutdown();
#else
            sh_RequestGracefulQuit();
#endif
            break;
        }

        break;

    case kEditID:
        switch (theItem)
        {
        case kEditPasteItem:
            sh_HandlePasteMenuItem();
            break;
        default:
            break;
        }
        break;

    case kActionID:
    {
#ifndef _SERVERONLY

        if (theItem == kPickUpItem && !playerDead) //----------------------------
        {
            if (!in_AnythingInPickUpList())
                nw_SendAction(kGetContainerContents, kHighPriority, kSendNow, true);

            gr_OpenFloatingWindow(tbPackContentsWindow);

            windowVisible[kPackContentsWindow] = true;

            UpdateEvent(tbPackContentsWindow);
        }

        if (theItem == kTrade && !playerDead)
        {
            nw_SendAction(kGetCustomTradeContent, kHighPriority, kSendNow, true);
            gr_OpenFloatingWindow(tbTradeWindow);
            windowVisible[kTradeWindow] = true;
            UpdateEvent(tbTradeWindow);
        }

        if (theItem == kPickUpAll && !playerDead) //----------------------------
        {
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
        }

        if (theItem == kBuyItem) //----------------------------
        {
            if (!sh_AnythingInShopList())
                nw_SendAction(kGetShopContents, kHighPriority, kSendNow, true);

            gr_OpenFloatingWindow(tbShopContentsWindow);

            windowVisible[kShopContentsWindow] = true;

            UpdateEvent(tbShopContentsWindow);
        }

        if (theItem == kSellItem) //----------------------------
        {
            if (!sh_AnythingInSellList())
                nw_SendAction(kGetSellList, kHighPriority, kSendNow, true);

            gr_OpenFloatingWindow(tbSellListWindow);

            windowVisible[kSellListWindow] = true;

            UpdateEvent(tbSellListWindow);
        }

        if (theItem == kChessItem) //----------------------------
        {
            if (!ac_AnythingInActionDisplay())
                nw_SendAction(kGetActionUpdate, kHighPriority, kSendNow, true);

            gr_OpenFloatingWindow(tbChessWindow);

            windowVisible[kChessWindow] = true;

            UpdateEvent(tbChessWindow);
        }

        if (theItem == kIdentifyItem) //----------------------------
        {
            targetMode = kIDTarget;
        }

        if (theItem == kRepairItem) //----------------------------
        {
            ClearPlayerAction();
            gr_OpenFloatingWindow(tbInventoryWindow);
            windowVisible[kInventoryWindow] = true;
            gr_RenderInventoryWindow();
            gr_AddText((char *)"Target an item in your inventory for repair...", false, false);
            targetMode = kInventoryTarget;
        }

#endif
    }

    break;

    case kViewID:
    {
#ifndef _SERVERONLY

        if (theItem == kMapItem) //----------------------------
        {
            if (windowVisible[kMapWindow]) {
                gr_CloseFloatingWindow(tbMapWindow);
            } else {
                gr_OpenFloatingWindow(tbMapWindow);
                windowVisible[kMapWindow] = true;
                UpdateEvent(tbMapWindow);
            }
        }

        if (theItem == kInventoryItem) //----------------------------
        {
            if (windowVisible[kInventoryWindow]) {
                gr_CloseFloatingWindow(tbInventoryWindow);
            } else {
                gr_OpenFloatingWindow(tbInventoryWindow);
                windowVisible[kInventoryWindow] = true;
                UpdateEvent(tbInventoryWindow);
            }
        }

        if (theItem == kCalendarItem) //----------------------------
        {
            if (windowVisible[kCalendarWindow]) {
                gr_CloseFloatingWindow(tbCalendarWindow);
            } else {
                gr_OpenFloatingWindow(tbCalendarWindow);
                windowVisible[kCalendarWindow] = true;
                UpdateEvent(tbCalendarWindow);
            }
        }

        if (theItem == kSkillsItem) //----------------------------
        {
            if (windowVisible[kSkillsWindow]) {
                gr_CloseFloatingWindow(tbSkillsWindow);
            } else {
                gr_OpenFloatingWindow(tbSkillsWindow);
                windowVisible[kSkillsWindow] = true;
                UpdateEvent(tbSkillsWindow);
            }
        }

        if (theItem == kStatsItem) //----------------------------
        {
            if (windowVisible[kStatsWindow]) {
                gr_CloseFloatingWindow(tbStatsWindow);
            } else {
                gr_OpenFloatingWindow(tbStatsWindow);
                windowVisible[kStatsWindow] = true;
                UpdateEvent(tbStatsWindow);
            }
        }

        if (theItem == kTextLogItem) //----------------------------
        {
            if (windowVisible[kChatWindow]) {
                gr_CloseFloatingWindow(tbChatWindow);
            } else {
                gr_OpenFloatingWindow(tbChatWindow);
                windowVisible[kChatWindow] = true;
                UpdateEvent(tbChatWindow);
            }
        }

        if (theItem == kCharacterItem) //----------------------------
        {
            if (windowVisible[kCharacterWindow]) {
                gr_CloseFloatingWindow(tbCharacterWindow);
            } else {
                gr_OpenFloatingWindow(tbCharacterWindow);
                windowVisible[kCharacterWindow] = true;
                UpdateEvent(tbCharacterWindow);
            }
        }

        if (theItem == kBankAccountItem) //----------------------------
        {
            if (windowVisible[kBankWindow]) {
                gr_CloseFloatingWindow(tbBankWindow);
            } else {
                if (!in_AnythingInBankList())
                    nw_SendAction(kGetBankContents, kHighPriority, kSendNow, true);

                gr_OpenFloatingWindow(tbBankWindow);
                windowVisible[kBankWindow] = true;
                UpdateEvent(tbBankWindow);
            }
        }

        if (theItem == kHealthBarsItem) //----------------------------
            drawHealthBars = !drawHealthBars;

        if (theItem == kPartyItem) //----------------------------
        {
            if (windowVisible[kPartyWindow]) {
                gr_CloseFloatingWindow(tbPartyWindow);
            } else {
                gr_OpenFloatingWindow(tbPartyWindow);
                windowVisible[kPartyWindow] = true;
                UpdateEvent(tbPartyWindow);
            }
        }

        if (theItem == kPetsItem) //----------------------------
        {
            if (windowVisible[kPetsWindow]) {
                gr_CloseFloatingWindow(tbPetsWindow);
            } else {
                gr_OpenFloatingWindow(tbPetsWindow);
                windowVisible[kPetsWindow] = true;
                UpdateEvent(tbPetsWindow);
            }
        }

#if defined(DEBUG) && !defined(_SERVER)
        if (theItem == kTileInfoItem) //----------------------------
        {
            if (windowVisible[kTileInfoWindow]) {
                gr_CloseFloatingWindow(tbTileInfoWindow);
            } else {
                gr_OpenFloatingWindow(tbTileInfoWindow);
                windowVisible[kTileInfoWindow] = true;
                UpdateEvent(tbTileInfoWindow);
            }
        }
#endif

#endif
    }

    break;

    case kPrefsID:
    {
#ifndef _SERVERONLY
        switch (theItem)
        {
        case kPathModeItem:
            pathFind = !pathFind;
            break;
        case kLogTextItem:
            if (logText)
                fi_FlushTextLog();
            logText = !logText;
            break;
        case kKeyPadItem:
            keyPadControl = !keyPadControl;
            break;
        case kTextBacksItem:
            darkTextBacks = !darkTextBacks;
            break;
        case kBgNoteItem:
            backgroundnotification = !backgroundnotification;
            break;
        case kColorOwnNameItem:
            colorOwnName = !colorOwnName;
            break;
        case kDisplayFeedbackItem:
            displayFeedback = !displayFeedback;
            break;
        case kUseHotkeysItem:
            useHotkeys = !useHotkeys;
            break;
        default:
            break;
        }
#if defined(DEBUG) && !defined(_SERVER)
        if (gTileHighlightMenuItem > 0 && theItem == gTileHighlightMenuItem)
        {
            // Toggle tile highlighting (debug mode only)
            extern void ToggleTileHighlight(void);
            ToggleTileHighlight();
        }
#endif
#endif
    }

    break;

    case kSpeechFontMenuID:
    {
#ifndef _SERVERONLY
        GrSpeechFontPreference preference = gr_GetSpeechFontPreference();
        GrSpeechFontWeightPreference weightPreference = gr_GetSpeechFontWeightPreference();
        GrSpeechFontSizePreference sizePreference = gr_GetSpeechFontSizePreference();

        switch (theItem)
        {
        case kSpeechFontClassicItem:
            preference = kGrSpeechFontClassicScript;
            break;
        case kSpeechFontReadableSansJPItem:
            preference = kGrSpeechFontReadableSansJP;
            break;
        case kSpeechFontGenevaItem:
            preference = kGrSpeechFontGeneva;
            break;
        case kSpeechFontWeightNormalItem:
            weightPreference = kGrSpeechFontWeightNormal;
            break;
        case kSpeechFontWeightBoldItem:
            weightPreference = kGrSpeechFontWeightBold;
            break;
        case kSpeechFontSizeNormalItem:
            sizePreference = kGrSpeechFontSizeNormal;
            break;
        case kSpeechFontSizeBiggerItem:
            sizePreference = kGrSpeechFontSizeBigger;
            break;
        default:
            break;
        }

        gr_SetSpeechFontPreference(preference);
        gr_SetSpeechFontWeightPreference(weightPreference);
        gr_SetSpeechFontSizePreference(sizePreference);
        cm_WritePrefs();
#endif
    }

    break;

    case kSoundID:
    {
#ifndef _SERVERONLY
        gSoundVolume = theItem - 1;
        tb_PlaySound(9999);
        cm_WritePrefs();
#endif
    }

    break;

    case kMusicID:
    {
#ifndef _SERVERONLY

        if ((gMusicVolume == 0) && (theItem > 1))
        {
            gMusicVolume = theItem - 1;
            if (!IsMusicPlaying())
                startMusic();
            else
                SetMusicAmp();

            cm_WritePrefs();
        }
        else if ((gMusicVolume > 0) && (theItem == 1))
        {
            gMusicVolume = theItem - 1;
            StopAsyncLoop();

            cm_WritePrefs();
        }
        else
        {
            gMusicVolume = theItem - 1;
            if (!IsMusicPlaying())
                startMusic();
            else
                SetMusicAmp();

            cm_WritePrefs();
        }

#endif
    }

    break;

    case kHelpID:
    {
#ifndef _SERVERONLY

        if (theItem == callGMItem)
        {
            nw_SendAction(kHelp, kHighPriority, kSendNow, false);
        }

        if (theItem == oberinWebsiteItem)
        {
            tb_LaunchURL("http://www.oberin.com/");
        }

#endif
    }

    break;
    }

    HiliteMenu(0);
}

// ----------------------------------------------------------------- //
void DoMouseDown(EventRecord *theEvent)
// ----------------------------------------------------------------- //

{
    Point globalPt = theEvent->where;
    short windowPart;
    WindowPtr wp;
    int match = -1;
    int hitWindowMatch = -1;
    WindowClass windowClass;
    // TRect                                    r;

    gMouseDownEventSnapshot = *theEvent;
    gMouseDownRef = &gMouseDownEventSnapshot;

    // if (flag)
    // SystemTask();

    // HiliteWindowFrameForDrag(mapWindow,false);

    flag = true;

    windowPart = FindWindow(globalPt, &wp);
    hitWindowMatch = tb_GetWindowMatch(wp);

#ifndef _SERVERONLY
    if (sh_HandleMainWindowDialogMouseDown(windowPart, wp, &globalPt))
    {
        flag = false;
        return;
    }
#endif


    switch (windowPart)
    {
    case inMenuBar:
    {
        // Clicking the menu bar exits directional/target affordances and restores cursor 0.
        tb_SetCursor(0);
        int32_t menuResult = (int32_t)MenuSelect(globalPt);
        // MenuSelect() legitimately returns 0 on the opening press while the menu is only
        // transitioning into tracking. Do not forward that through DoMenus(0):
        // DoMenus() always finishes with HiliteMenu(0), which tears down menu capture too
        // early and lets the idle CheckKeys() path leak gameplay movement during a held
        // menu interaction.
        if (menuResult != 0)
        {
            DoMenus(menuResult);
        }
    }

    break;

        // case inSysWindow:
        // SystemClick(theEvent, wp);
        // break;

    case inDrag:
    {
        SetPortWindowPort(wp);
#ifndef _SERVERONLY
        GetWindowClass(wp, &windowClass);

        if (windowClass == kFloatingWindowClass)
        {
            match = tb_GetWindowMatch(wp);
            gr_HiliteToolboxWindow(match);
            SelectWindow(wp);
            // HiliteWindow(wp,true);
        }

#endif
        DragWindow(wp, theEvent->where, &screenBounds);

#ifndef _SERVERONLY
        gr_SaveWindowPrefs();

#endif
    }

    break;

    case inGoAway:
    {
        SetPortWindowPort(wp);
        // GlobalToLocal(&globalPt);

        if (TrackGoAway(wp, globalPt))
        {
            match = tb_GetWindowMatch(wp);
            gr_CloseFloatingWindow(match);
            // HideWindow(wp);
            // if (match==tbMapWindow)
            // windowVisible[kMapWindow]=false;
            // if (match==tbInventoryWindow)
            // windowVisible[kInventoryWindow]=false;
            // if (match==tbPackContentsWindow)
            // windowVisible[kPackContentsWindow]=false;
            gr_SaveWindowPrefs();
        }
    }

    break;

    case inContent:
    {
        SetPortWindowPort(wp);
        GetWindowClass(wp, &windowClass);
        // if (wp==Window)
        // {
        // TXNClick(textObject,theEvent);
        // }

        if (windowClass == kFloatingWindowClass)
        {
            match = tb_GetWindowMatch(wp);
            gr_HiliteToolboxWindow(match);
            GlobalToLocal(&globalPt);

            // Keep hit-routing semantics consistent for overlapping floating windows:
            // the clicked floating window becomes front before dispatch, but the click
            // is still delivered immediately (no first-click swallow).
            if (FrontWindow() != wp)
                SelectWindow(wp);

            if (applicationSuspended == false)
            {

#ifndef _SERVERONLY

                if ((match == tbInventoryWindow) && (!playerDead))
                {
                    MouseDownEventInventoryWindow(globalPt);
                }

                if ((match == tbPackContentsWindow) && (!playerDead))
                {
                    MouseDownEventPackContentsWindow(globalPt);
                }

                if ((match == tbShopContentsWindow) && (!playerDead))
                {
                    MouseDownEventShopContentsWindow(globalPt);
                }

                if (match == tbTradeWindow && !playerDead)
                {
                    MouseDownEventTradeWindow(globalPt);
                }

                if ((match == tbSellListWindow) && (!playerDead))
                {
                    MouseDownEventSellListWindow(globalPt);
                }

                if ((match == tbSkillsWindow) && (!playerDead))
                {
                    MouseDownEventSkillsWindow(globalPt);
                }

                if ((match == tbChessWindow) && (!playerDead))
                {
                    MouseDownEventChessWindow(globalPt);
                }

                if ((match == tbBankWindow) && (!playerDead))
                {
                    MouseDownEventBankWindow(globalPt);
                }

                if ((match == tbMakeWindow) && (!playerDead))
                {
                    MouseDownEventMakeWindow(globalPt);
                }

                if (match == tbChatWindow)
                {
                    if (gr_CheckMouseOnUpButton(globalPt))
                    {
                        tb_Idle();
                    }
                    else if (gr_CheckMouseOnDownButton(globalPt))
                    {
                        tb_Idle();
                    }
                    else if (gr_DragThumb(globalPt))
                    {
                        tb_Idle();
                    }
                    else if (gr_CheckMouseOnPageUpButton(globalPt))
                    {
                        tb_Idle();
                    }
                    else if (gr_CheckMouseOnPageDownButton(globalPt))
                    {
                        tb_Idle();
                    }
                }

#endif
                tb_FlushMouseEvents();

                // Always return for floating windows - never fall through to main window
                return;
            }
        }
        else
        {
            GlobalToLocal(&globalPt);

            if (applicationSuspended == false)
            {
                match = tb_GetWindowMatch(wp);

                if (match == tbWindow)
                {
                    MouseDownEvent(tbWindow, globalPt);
                    tb_FlushMouseEvents();
                }

#ifndef _SERVERONLY
                if (match == tbLogOnWindow)
                {
                    sp_SplashMouseDownEvent(tbLogOnWindow, globalPt);
                    tb_FlushMouseEvents();
                }

#endif
            }
        }
    }

    break;
    }

    flag = false;
}


// ----------------------------------------------------------------- //
void DoKey(EventRecord *theEvent, TBoolean repeatKey)
// ----------------------------------------------------------------- //

{

    char charPressed = (theEvent->message & charCodeMask);
    UInt16 keyPressed = (UInt16)((theEvent->message & keyCodeMask) >> 8);
    TBoolean menuShortcutDown = false;

#if defined(__APPLE__)
    menuShortcutDown = ((theEvent->modifiers & cmdKey) != 0);
#else
    menuShortcutDown = (((theEvent->modifiers & cmdKey) != 0) || ((theEvent->modifiers & macControlKey) != 0));
#endif

#ifndef _SERVERONLY
    if (sh_HandleMainWindowDialogKeyDown(charPressed, keyPressed))
        return;
#endif

    if (menuShortcutDown)
    {
        if (charPressed == 'v' || charPressed == 'V')
        {
            sh_HandlePasteMenuItem();
            return;
        }

        DoMenus((int32_t)MenuKey(charPressed));
    }
    else
        KeyDownEvent(charPressed, repeatKey, keyPressed);
}

// ----------------------------------------------------------------- //
void DoActivate(EventRecord *theEvent)
// ----------------------------------------------------------------- //

{

    WindowPtr wp = (WindowPtr)theEvent->message;
    Boolean activeFlag = theEvent->modifiers & 1;

    SetPortWindowPort(wp);
}

// ----------------------------------------------------------------- //
void DoSuspendResume(Boolean InForeground)
// ----------------------------------------------------------------- //

{
    // OSErr       e;
    // int                  top;

    if (InForeground) // resume
    {
        applicationSuspended = false;
// gr_Resume(); // 11/18
// gr_CloseFloatingWindow(0);  // activates top floating window
// gr_SelectFrontWindow();
#ifndef _SERVERONLY

        if (gMusicVolume > 0)
        {
            if (!IsMusicPlaying())
                startMusic();
            else
                SetMusicAmp();
        }

#endif
        FlushEvents(mDownMask + mUpMask, 0);
    }
    else // Suspend
    {
        applicationSuspended = true;
#ifndef _SERVERONLY

        if (gMusicVolume > 0)
            StopAsyncLoop();

#endif
    }
}

// ----------------------------------------------------------------- //
void SetWindowMenuChecks(void)
// ----------------------------------------------------------------- //

{
    BeginMenuBarRedrawBatch();

    int i;
    int c;

    GetKeyEvents();

    if (onLine == false)
    {
        DisableMenuItem(myMenus[kFileM], kCloseItem);
        DisableMenuItem(myMenus[kFileM], kLogOffItem);
        c = CountMenuItems(myMenus[kActionM]);

        for (i = 1; i <= c; i++)
            DisableMenuItem(myMenus[kActionM], i);

        c = CountMenuItems(myMenus[kViewM]);

        for (i = 1; i <= c; i++)
            DisableMenuItem(myMenus[kViewM], i);

        if (theHelpMenu) {
            DisableMenuItem(theHelpMenu, callGMItem);
        }
    }
    else
    {
        if (gr_TopOfWindowStack() > 0)
            EnableMenuItem(myMenus[kFileM], kCloseItem);
        else
            DisableMenuItem(myMenus[kFileM], kCloseItem);

        EnableMenuItem(myMenus[kFileM], kLogOffItem);

        c = CountMenuItems(myMenus[kActionM]);

        for (i = 1; i <= c; i++)
            EnableMenuItem(myMenus[kActionM], i);

        c = CountMenuItems(myMenus[kViewM]);

        for (i = 1; i <= c; i++)
            EnableMenuItem(myMenus[kViewM], i);

        if (theHelpMenu) {
            EnableMenuItem(theHelpMenu, callGMItem);
        }
    }

    for (i = 1; i <= CountMenuItems(myMenus[kSoundM]); i++)
        CheckMenuItem(myMenus[kSoundM], i, false);

    CheckMenuItem(myMenus[kSoundM], gSoundVolume + 1, true);

    for (i = 1; i <= CountMenuItems(myMenus[kMusicM]); i++)
        CheckMenuItem(myMenus[kMusicM], i, false);

    CheckMenuItem(myMenus[kMusicM], gMusicVolume + 1, true);
    
    // About window checkmark (Apple menu item 1)
    // Syncs with windowVisible state (updated by gr_HideAllWindows on logout)
    CheckMenuItem(myMenus[kAppleM], 1, windowVisible[kAboutWindow]);

    // CheckMenuItem(myMenus[kPrefsM],kSoundItem,tb_SoundOn);
    // CheckMenuItem(myMenus[kPrefsM],kMusicItem,musicOn);
    CheckMenuItem(myMenus[kPrefsM], kPathModeItem, pathFind);
    CheckMenuItem(myMenus[kPrefsM], kLogTextItem, logText);
    CheckMenuItem(myMenus[kPrefsM], kKeyPadItem, keyPadControl);
    CheckMenuItem(myMenus[kPrefsM], kTextBacksItem, !darkTextBacks);
    CheckMenuItem(myMenus[kPrefsM], kBgNoteItem, backgroundnotification);
    CheckMenuItem(myMenus[kPrefsM], kColorOwnNameItem, colorOwnName);
    CheckMenuItem(myMenus[kPrefsM], kDisplayFeedbackItem, displayFeedback);
    CheckMenuItem(myMenus[kPrefsM], kUseHotkeysItem, useHotkeys);
    if (gSpeechFontMenu != NULL)
    {
        int speechFontItemIndex;

        for (speechFontItemIndex = 1; speechFontItemIndex <= CountMenuItems(gSpeechFontMenu); speechFontItemIndex++)
            CheckMenuItem(gSpeechFontMenu, speechFontItemIndex, false);

        switch (gr_GetSpeechFontPreference())
        {
        case kGrSpeechFontReadableSansJP:
            CheckMenuItem(gSpeechFontMenu, kSpeechFontReadableSansJPItem, true);
            break;
        case kGrSpeechFontGeneva:
            CheckMenuItem(gSpeechFontMenu, kSpeechFontGenevaItem, true);
            break;
        case kGrSpeechFontClassicScript:
        default:
            CheckMenuItem(gSpeechFontMenu, kSpeechFontClassicItem, true);
            break;
        }

        switch (gr_GetSpeechFontWeightPreference())
        {
        case kGrSpeechFontWeightBold:
            CheckMenuItem(gSpeechFontMenu, kSpeechFontWeightBoldItem, true);
            break;
        case kGrSpeechFontWeightNormal:
        default:
            CheckMenuItem(gSpeechFontMenu, kSpeechFontWeightNormalItem, true);
            break;
        }

        switch (gr_GetSpeechFontSizePreference())
        {
        case kGrSpeechFontSizeBigger:
            CheckMenuItem(gSpeechFontMenu, kSpeechFontSizeBiggerItem, true);
            break;
        case kGrSpeechFontSizeNormal:
        default:
            CheckMenuItem(gSpeechFontMenu, kSpeechFontSizeNormalItem, true);
            break;
        }
    }

#if defined(DEBUG) && !defined(_SERVER)
    // Update tile highlight menu checkmark
    extern TBoolean IsTileHighlightEnabled(void);
    if (gTileHighlightMenuItem > 0)
        CheckMenuItem(myMenus[kPrefsM], gTileHighlightMenuItem, IsTileHighlightEnabled());
#endif

    // CheckMenuItem(myMenus[kPrefsM],kSkipMessagesItem,skipOldMessages);

    CheckMenuItem(myMenus[kViewM], kHealthBarsItem, drawHealthBars);
    CheckMenuItem(myMenus[kViewM], kInventoryItem, windowVisible[kInventoryWindow]);
    CheckMenuItem(myMenus[kViewM], kSkillsItem, windowVisible[kSkillsWindow]);
    CheckMenuItem(myMenus[kViewM], kMapItem, windowVisible[kMapWindow]);
    CheckMenuItem(myMenus[kViewM], kStatsItem, windowVisible[kStatsWindow]);
    CheckMenuItem(myMenus[kViewM], kTextLogItem, windowVisible[kChatWindow]);
    CheckMenuItem(myMenus[kViewM], kCalendarItem, windowVisible[kCalendarWindow]);
    CheckMenuItem(myMenus[kViewM], kCharacterItem, windowVisible[kCharacterWindow]);
    CheckMenuItem(myMenus[kViewM], kPartyItem, windowVisible[kPartyWindow]);
    CheckMenuItem(myMenus[kViewM], kPetsItem, windowVisible[kPetsWindow]);

#if defined(DEBUG) && !defined(_SERVER)
    CheckMenuItem(myMenus[kViewM], kTileInfoItem, windowVisible[kTileInfoWindow]);
#endif

    if (standingOnContainer)
    {
        EnableMenuItem(myMenus[kActionM], kPickUpItem);
        EnableMenuItem(myMenus[kActionM], kPickUpAll);
    }
    else
    {
        DisableMenuItem(myMenus[kActionM], kPickUpItem);
        DisableMenuItem(myMenus[kActionM], kPickUpAll);
    }

    if (standingInShop)
    {
        EnableMenuItem(myMenus[kActionM], kBuyItem);
        EnableMenuItem(myMenus[kActionM], kSellItem);
    }
    else
    {
        DisableMenuItem(myMenus[kActionM], kBuyItem);
        DisableMenuItem(myMenus[kActionM], kSellItem);
    }

    if (standingInCustomTrade)
    {
        EnableMenuItem(myMenus[kActionM], kTrade);
    }
    else
    {
        DisableMenuItem(myMenus[kActionM], kTrade);
    }

    if (standingOnActionSpot)
        EnableMenuItem(myMenus[kActionM], kChessItem);
    else
        DisableMenuItem(myMenus[kActionM], kChessItem);

    if (standingInBank)
        EnableMenuItem(myMenus[kViewM], kBankAccountItem);
    else
        DisableMenuItem(myMenus[kViewM], kBankAccountItem);

    /* 11/18
      if (playerDead)
        {
          DisableMenuItem(myMenus[kActionM],kPickUpItem);
          DisableMenuItem(myMenus[kActionM],kPickUpAll);
          DisableMenuItem(myMenus[kActionM],kBuyItem);
          DisableMenuItem(myMenus[kActionM],kSellItem);
          DisableMenuItem(myMenus[kActionM],kIdentifyItem);
          DisableMenuItem(myMenus[kActionM],kChessItem);
          DisableMenuItem(myMenus[kActionM],kRepairItem);

          DisableMenuItem(myMenus[kViewM],kInventoryItem);
          DisableMenuItem(myMenus[kViewM],kSkillsItem);
          DisableMenuItem(myMenus[kViewM],kStatsItem);
          DisableMenuItem(myMenus[kViewM],kCharacterItem);
          DisableMenuItem(myMenus[kViewM],kBankAccountItem);
          DisableMenuItem(myMenus[kViewM],kPetsItem);
        }
    */
    EndMenuBarRedrawBatch();
}

// ----------------------------------------------------------------- //
void GetKeyEvents(void)
// ----------------------------------------------------------------- //

{
    EventRecord theEvent;
    static long sleepTime = 0L;


    // if (!usingX)

    if (TickCount() < nextKeyCheck)
        return;

    if (WaitNextEvent(keyDownMask + autoKeyMask, &theEvent, (unsigned int) sleepTime, NULL))
    {
        switch (theEvent.what)
        {
        case keyDown:
        {
            DoKey(&theEvent, false);
        }

        break;

        case autoKey:
        {
            DoKey(&theEvent, true);
        }

        break;
        }
    }

    if (usingX)
        nextKeyCheck = TickCount() + 2;
    else
        nextKeyCheck = TickCount() + 15;
}

#ifdef _SERVERONLY
static void sh_MaybePersistServerUiState(void)
{
    static unsigned long nextWindowPersistCheckTick = 0;
    static unsigned long nextRecentPlayersPersistTick = 0;

    if (Window != nil && tbWindow != 0)
    {
        if (TickCount() >= nextWindowPersistCheckTick)
        {
            TRect serverWindowRect;

            nextWindowPersistCheckTick = TickCount() + 30;

            tb_GetWindowRect(tbWindow, &serverWindowRect);
            if (serverMainWindowPosition.h != serverWindowRect.left || serverMainWindowPosition.v != serverWindowRect.top)
            {
                serverMainWindowPosition.h = serverWindowRect.left;
                serverMainWindowPosition.v = serverWindowRect.top;
                cm_WritePrefs();
            }
        }
    }

    if (!gr_ServerRecentPlayersNeedPersistence())
    {
        return;
    }

    if (TickCount() < nextRecentPlayersPersistTick)
    {
        return;
    }

    // The recent-history column changes on login/logout churn; throttle disk
    // flushes so the UI work stays memory-only on the hot path.
    nextRecentPlayersPersistTick = TickCount() + (60 * 5);
    gr_SaveServerRecentPlayersIfDirty();
}
#endif

// ----------------------------------------------------------------- //
void MainLoop()
// ----------------------------------------------------------------- //

{
    EventRecord theEvent;
    // Dedicated servers need WaitNextEvent to yield between loop iterations.
    // The client keeps its non-blocking native behavior, but the
    // server should not run the full gameplay loop as a tight poll when idle.
#ifdef _SERVERONLY
    static long sleepTime = 1L;
#else
    static long sleepTime = 0L;
#endif
    int match = -1;
    TBoolean hiEvent = false;
#ifdef _SERVERONLY
    unsigned long temp;
#endif
    // int                                      i;
    // short                 chatItemHit;
    // unsigned long            nextQuarter;

#ifdef _SERVERONLY
    unsigned long statTime;

#endif

#ifdef _SERVERONLY
    maxMessageSize = 0;
    maxPlayersOnline = 0;
    numberOfLogoffs = 0;
    gracefulLogoffs = 0;
    failedLogons = 0;
    serverFull = 0;
    exceededNT = 0;
    skillGain = 0;
#endif

#ifdef _SERVERONLY
    temp = TickCount();
    decayTime = 0;
    resourceTime = 0;
    refreshTime = 0;
    monsterTime = 0;
    rotateShopTime = 0;
    serverFXTime = 0;
    messagesReceived = 0;
    messagesSent = 0;
    bytesSent = 0;
    bytesReceived = 0;
    cycles = 0;
#endif
    UpdateEvent(0);

#ifdef _SERVERONLY
    statTime = TickCount() + 60;
    cycles = 0;
#endif

    fi_WriteToTraceLog("Entering Main Loop-");

    while (!Done)
    {
#ifdef OBERIN_MULTIPLAYER_TEST
        mp_PumpSessionDriver();
#endif
        sh_ProcessPendingGracefulQuitSignal();
#if !defined(_SERVERONLY)
        if (Done)
            break;
        sh_PaceNativeClientMainLoop();
        sh_ApplyPendingDefaultWindowLayout();
#endif
        oberin_RecordMainLoopHeartbeat();

#ifndef _SERVERONLY
        SetWindowMenuChecks();

        // if (gMusicVolume > 0)
        //     if (theMusic != NULL)
        //     {
        //         MoviesTask(theMusic, 0);
        //         if (IsMovieDone(theMusic))
        //             startMusic();
        //     }

#endif

#ifdef _SERVERONLY
        fi_WriteToTraceLog("A");

        svctl_Pump();
        sh_MaybePersistServerUiState();
        in_CheckContainerDecay();

        nw_GetMessages();

        fi_WriteToTraceLog("B");

        rs_RefreshResources();

        //anub commenting out all these nw_GetMessages because it is not a valid optimization
        //this pattern most likely exists because on ancient hardware some of these calls were costly
        //nw_GetMessages();

        fi_WriteToTraceLog("C");

        sh_RotateShopInventory();

        //nw_GetMessages();

        fi_WriteToTraceLog("D");

        cr_CheckCreaturePopulation();

        //nw_GetMessages();

        fi_WriteToTraceLog("E");

        nw_SendRefreshToAllPlayers();

        nw_GetMessages();

        fi_WriteToTraceLog("F");

        cr_MoveCreatures();

        //nw_GetMessages();

        fi_WriteToTraceLog("G");

        fx_ServiceFX();

        //nw_GetMessages();

        fi_WriteToTraceLog("H");

        cm_HouseKeeping();

        //nw_GetMessages();

        cycles++;

        if (TickCount() >= statTime)
        {
            gr_ShowServerStats();
            messagesReceived = 0;
            messagesSent = 0;
            bytesSent = 0;
            bytesReceived = 0;
            cycles = 0;
            statTime = TickCount() + 60;
        }

#endif

#ifndef _SERVERONLY
        NullEvent();
        sh_ApplyPendingMusicVolumeResync();

        if (onLine)
        {
            GetKeyEvents();
            nw_GetMessages();
            GetKeyEvents();
            SyncCurrentPortToMouseWindow();
            CheckKeys(false, 0);
        }

        if (sh_IsMainWindowDialogActive())
            sh_EnsureMainWindowDialogForeground();

#endif

        rs_GetCurrentCalendar();

        if (WaitNextEvent(everyEvent, &theEvent, (unsigned int)sleepTime, NULL))
        {
            /* Commenting out updater code
            #ifndef _SERVER

                        if (gUpdating)
                        {
                            DrawControls(GetDialogWindow(gProgressWindow));

                            if (IsDialogEvent(&theEvent) == true)
                                if (theEvent.what == mouseDown)
                                {
                                    up_DialogEvent(&theEvent);
                                    // continue;
                                }
                        }

            #endif
            */
            switch (theEvent.what)
            {

            case mouseDown:
            {
                DoMouseDown(&theEvent);
                hiEvent = true;
            }

            break;

            case keyDown:
            {
                DoKey(&theEvent, false);
                hiEvent = true;
            }

            break;

            case autoKey:
            {
                DoKey(&theEvent, true);
                hiEvent = true;
            }

            break;

            case activateEvt:
            {
                DoActivate(&theEvent);
                hiEvent = true;
            }

            break;

            case updateEvt:
            {
#ifndef _SERVERONLY
                if (sh_IsMainWindowDialogWindowPtr((WindowPtr)theEvent.message))
                {
                    BeginUpdate((WindowPtr)theEvent.message);
                    EndUpdate((WindowPtr)theEvent.message);
                    sh_DrawMainWindowDialogWindow();
                    hiEvent = true;
                    break;
                }
#endif

                match = tb_GetWindowMatch((WindowPtr)theEvent.message);

                if (match != -1)
                {
                    BeginUpdate((WindowPtr)theEvent.message);
                    EndUpdate((WindowPtr)theEvent.message);

                    if ((screenRect.right != screenBounds.right) || (screenRect.bottom != screenBounds.bottom))
                    {
                    }

                    UpdateEvent(match);
                }

                hiEvent = true;
            }

            break;

            case osEvt:
            {
                if ((theEvent.message >> 24) & suspendResumeMessage)
                    DoSuspendResume((theEvent.message & resumeFlag) != 0);

                hiEvent = true;
            }

            break;

            case kHighLevelEvent:
            {
                (void)AEProcessAppleEvent(&theEvent);
                hiEvent = true;
            }
            }
        }

        // DoIdle();

        // gr_ShowDebugLocation(9); // server only
        // fi_WriteToDebuggerLog("}");
    }
}

// ----------------------------------------------------------------- //
void tb_DrawSplashPictureToDialog(void)
// ----------------------------------------------------------------- //

{
    TRect r;

    SetRect(&r, 0, 0, 0, 0);
    PHandle = GetPictureCached(175);

    if (PHandle != nil)
    {
        HLock((Handle)PHandle);
        r.right = r.left + ((**(PHandle)).picFrame.right - (**(PHandle)).picFrame.left);
        r.bottom = r.top + ((**(PHandle)).picFrame.bottom - (**(PHandle)).picFrame.top);
        OffsetRect(&r, (screenBounds.right - r.right) / 2, (screenBounds.bottom - r.bottom) / 2);
        SetPortWindowPort(GetDialogWindow(theDialog));
        
        DrawPicture(PHandle, &r);
        
        HUnlock((Handle)PHandle);
        ReleaseResource((Handle)PHandle);
    }
}

// ----------------------------------------------------------------- //
void sh_CloseResFiles(void)
// ----------------------------------------------------------------- //
{
    CloseResFile(theGraphRes);
#ifndef _SERVERONLY
    CloseResFile(theSoundRes);
    CloseResFile(theEmblemsRes);
#endif
}

/*
// ----------------------------------------------------------------- //
void sh_CheatCheck(void)
// ----------------------------------------------------------------- //

{
    int                                 i;
    int                                 j;
    int                                 button = -2;
    TBitmap                         tmp;
    TRect                               tr;
    TRGBColor                       c;
    TRect                               nr;
    char                                buf[tb_StringLength];
    TPoint                          mpt;
    TRect                               destRect;
    TRect                               r;
    OSErr                               err;
    FInfo                               fileInfo;
  short                                     actItemCount;
  short                                     itemIndex;
  long                                      theDirID;
  TBoolean                              isDirectory;
    char                                name[64];

    itemIndex=1;
    err=GetDirectoryID(AppFSSpec.vRefNum,AppFSSpec.parID,"Accounts Check",&theDirID,&isDirectory);
    err=GetDirItems(AppFSSpec.vRefNum, AppFSSpec.parID, "Accounts Check", true, false, &items[0], 5000, &actItemCount, &itemIndex);
    j=0;
  checkCount=0;
  checkCount1=0;
  checkCount2=0;
  checkCount3=0;
  checkCount4=0;
  checkCount5=0;
  checkCount6=0;
  checkCount7=0;
  checkCount8=0;
  checkCount9=0;
  checkCount10=0;
  checkCount11=0;
  checkCount12=0;
  checkCount13=0;
  checkCount14=0;
  checkCount15=0;
  checkGold=0;
  checkMaxGold=0;
    for (i=0;i<actItemCount;i++)
        {
            FSpGetFInfo(&items[i],&fileInfo);
            tb_PascaltoCStr(items[i].name,name);
      fi_ScanFile(name);
        }
  tb_Halt();

}
*/
#ifdef __cplusplus
}
#endif

// ----------------------------------------------------------------- //
#ifndef OBERIN_DISABLE_SHELL_MAIN
int main(int argc, char **argv)
// ----------------------------------------------------------------- //
{

    // char                                 testStr[kStringLength];
    // long                                 num;
    // Handle                               ipHandle;
    // int                                  i;
    // char                             ipStr[256];
    // int                                  len;

    LaunchParamBlockRec serverWatcher;
    FSSpec theWatcher;
    Str255 watcherLoc = ":Oberin Server Watcher";
    OSStatus theErr;
    AppleEvent someAE;
    ProcessSerialNumber watcherPid = kNoProcess;
    AEAddressDesc theTarget;

    CFStringRef theName, desiredName = CFSTR("Oberin Server Watcher");
    int found = false;
    char nativeAutoLoginName[kStringLength] = "";
    char nativeAutoLoginPassword[kStringLength] = "";
    char nativeAutoLoginServer[kStringLength] = "";
    TBoolean nativeAutoConnect = false;
    int argIndex = 0;

#if defined(__APPLE__)
    sh_DisableMacWindowRestore();
#endif

    for (argIndex = 1; argIndex < argc; ++argIndex)
    {
        if (strcmp(argv[argIndex], "--autologin-name") == 0 && (argIndex + 1) < argc)
        {
            snprintf(nativeAutoLoginName, sizeof(nativeAutoLoginName), "%s", argv[++argIndex]);
        }
        else if (strcmp(argv[argIndex], "--autologin-password") == 0 && (argIndex + 1) < argc)
        {
            snprintf(nativeAutoLoginPassword, sizeof(nativeAutoLoginPassword), "%s", argv[++argIndex]);
        }
        else if (strcmp(argv[argIndex], "--autologin-server") == 0 && (argIndex + 1) < argc)
        {
            snprintf(nativeAutoLoginServer, sizeof(nativeAutoLoginServer), "%s", argv[++argIndex]);
        }
        else if (strcmp(argv[argIndex], "--autoconnect") == 0)
        {
            nativeAutoConnect = true;
        }
    }

#ifndef _SERVERONLY
    sp_SetNativeAutoLoginConfig(
        nativeAutoLoginName,
        nativeAutoLoginPassword,
        nativeAutoLoginServer,
        nativeAutoConnect);
#endif


    Initialize();

    SetUpMenus();

    /*
        ipHandle=NewHandle(0);
        if (URLSimpleDownload ("http://www.net.nih.gov/cgi-bin/wwwhoami",NULL,ipHandle,0,NULL,NULL)==noErr)
            {
                len = GetHandleSize( ipHandle );
                if (len>256) len=256;
            BlockMoveData( *ipHandle, ipStr, len );
                ipStr[len-1]='\0';
            }
    */

    // dummyStream = fopen("Oberin Error Log", "w+");

    // if (dummyStream == NULL)
    //{
    //     fclose(dummyStream);
    //     fi_WriteToErrorLog((char *)"----------------------------------------------------------");
    // }
    // else
    //     fclose(dummyStream);

#ifdef _SERVER
    serverruntimeconfig_Start();
    fi_LoadBanFile();
    fi_ApplyConfiguredLoginMessage();
    fi_LoadCharacterCreatorStatus();

    // fi_OpenConversationLog();
    fi_OpenGMLog();
    notifysvc_Start();
    ccsvc_Start();
    svctl_Start();
    notifysvc_EmitServerStarted();
#endif
    // Process termination on the main thread even with SDL's dummy video driver.
    sh_InstallGracefulQuitSignalHandlers();

    fi_WriteToErrorLog((char *)" ");

    fi_WriteToErrorLog((char *)"New session ----------------------------------------------");

#ifdef _SERVERONLY
    fi_WriteToErrorLog((char *)"Start Oberin Server Version " kOberinAppVersion);
#else
    fi_WriteToErrorLog((char *)"Start Oberin Client Version " kOberinAppVersion);
#endif

    // fi_WriteToCSLog("New session ----------------------------------------------\n");

    nextSwitch = TickCount() + (60 * 30);

#ifdef _SERVERONLY
    cm_ReadPrefs();
    gr_LoadServerRecentPlayers();
#endif
#ifndef _SERVERONLY
    currentSkillDisplay = 99;

    currentCategory = 99;

    cm_ReadPrefs();
    sh_RequestMusicVolumeResync();

#endif

    try
    {
#ifdef _SERVERONLY
        // Server: Create window before BeginEvent so it's visible during network initialization
        OpenWindow();
        BeginEvent();
#else
        if (fxsnap_ShouldRunClientRuntimeSnapshotMode())
        {
            return fxsnap_RunClientRuntimeSnapshotMode();
        }
        BeginEvent();
        OpenWindow();
#endif


    //{Event();

#ifndef _SERVERONLY
    // ------------- music ------------- //
    if (gMusicVolume > 0)
    {
        if (!IsMusicPlaying())
            startMusic();
        else
            SetMusicAmp();
    }

#endif

    tb_FlushMouseEvents();

    FlushEvents(updateMask, 0);

#ifdef _SERVER

    /* Load server watcher */

    theErr = FSMakeFSSpec(0, 0, watcherLoc, &theWatcher);

    if (theErr == noErr)
    {
        serverWatcher.launchBlockID = extendedBlock;
        serverWatcher.launchEPBLength = extendedBlockLen;
        serverWatcher.launchControlFlags = launchContinue;
        serverWatcher.launchAppSpec = theWatcher;
        serverWatcher.launchAppParameters = NULL;

        theErr = LaunchApplication(&serverWatcher);

        if (theErr == noErr)
            watcherPid = serverWatcher.launchProcessSN;
        else
        {
            // Server restarted the watcher, find me plzkthxbye

            theErr = GetNextProcess(&watcherPid);

            while (theErr != procNotFound && !found)
            {
                CopyProcessName(&watcherPid, &theName);

                if (CFStringCompare(theName, desiredName, 0) == 0)
                    found = true;

                if (!found)
                    theErr = GetNextProcess(&watcherPid);
            }
        }
    }

    /***********************/

#endif

    MainLoop();

#ifndef _SERVERONLY
    fi_FlushTextLog();
    fi_CloseMapFile();

    if (gNetGame)
        nw_SendAction(kLogOff, kHighPriority, kSendNow, true);

    StopAsyncLoop();

#endif


#ifdef _SERVERONLY
    fi_CloseGMLog();

    // fi_CloseConversationLog();
    nw_DrainActivePlayersForShutdown();

#endif

#ifdef _SERVER
#ifdef _SERVERONLY
    gr_SaveServerRecentPlayersIfDirty();
#endif
    if (Window != nil)
    {
        TRect serverWindowRect;
        tb_GetWindowRect(tbWindow, &serverWindowRect);
        serverMainWindowPosition.h = serverWindowRect.left;
        serverMainWindowPosition.v = serverWindowRect.top;
        cm_WritePrefs();
    }
    fi_SaveAllContainers();
    sh_StopServerRuntimeServices();

    // fi_SaveContainer(2294,1919);
    // fi_SaveContainer(2294,1934);
    // fi_SaveContainer(2285,1924);
    // fi_SaveContainer(2285,1923);
    // fi_SaveContainer(2285,1922);
    // fi_SaveContainer(2285,1921);
    // fi_SaveContainer(2285,1920);
    // fi_SaveContainer(2285,1919);
    // fi_SaveContainer(2283,1921);
    // fi_SaveContainer(2283,1922);
    // fi_SaveContainer(2283,1923);

    /* Quit Server Watcher */

    AECreateDesc(typeProcessSerialNumber, &watcherPid, sizeof(watcherPid), &theTarget);

    AECreateAppleEvent(kCoreEventClass, kAEQuitApplication, &theTarget, kAutoGenerateReturnID, kAnyTransactionID, &someAE);

    AESend(&someAE, NULL, kAENoReply | kAECanInteract, kAENormalPriority, kAEDefaultTimeout, NULL, NULL);

    /***********************/

#endif

        EndEvent();

        tb_CloseToolbox();

#ifndef _SERVER
        //}FullScreen(restoreState,nil);
        // ExitMovies();

#endif
    }
    catch (const Pomme::QuitRequest&)
    {
#ifndef _SERVERONLY
        fi_FlushTextLog();
#endif
        sh_StopServerRuntimeServices();
        printf("Application quit requested - exiting normally\n");
    }
    catch (const std::exception& e)
    {
        sh_StopServerRuntimeServices();
        printf("Unhandled exception in main(): %s\n", e.what());
        return 1;
    }
    catch (...)
    {
        sh_StopServerRuntimeServices();
        printf("Unknown exception in main()\n");
        return 1;
    }
    
    return 0;
}
#endif
