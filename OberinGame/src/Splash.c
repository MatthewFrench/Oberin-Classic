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
#include "SelectedServerConnectionInfo.h"
#include "Skills.h"
#include "Items.h"
#include "Npc.h"
#include "Shops.h"
#include "Splash.h"
#include "OberinPasswordInput.h"
#include "SplashServerSelector.h"
#include "SelectedServerState.h"
#include "GameText.h"
#include "ServerRuntimeLocalSupport.h"
#include "ServerDirectoryBootstrapService.h"
#if !defined(_SERVERONLY)
#include "NativeCharacterCreator.h"
#endif
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

extern TBoolean gotFirstDrawMessage;
extern TBoolean thisIsFirstRefresh;
extern int frame;
extern char playerText[kStringLength];
extern UInt16 playerRow;
extern UInt16 playerCol;
extern UInt16 previousPlayerRow;
extern UInt16 previousPlayerCol;
extern int targetMode;
extern int currentInfoDisplay;
extern Boolean Done;
extern int displayAreaButtonCurrent[11];
extern int currentDialog;
extern int tbLogOnWindow;

extern WindowPtr logonWindow;
extern WindowPtr aboutWindow;
extern WindowPtr statsWindow;
extern WindowPtr characterWindow;
extern WindowPtr mapWindow;
extern int tbMapWindow;
extern int tbCharacterWindow;
extern int tbStatsWindow;
extern void sh_DrawMainWindowDialogForWindow(int targetWindow);
extern void sh_ClearNextEndSessionDialog(void);
extern void sh_ShowMainWindowDialog(const char *title, const char *message, const char *buttonText);

// Forward declaration for window parent management
extern void SetFloatingWindowParents(WindowPtr parentWindow);

static TBoolean sp_ResolveSelectedServerIdValue(const char *selectedServerId,
                                                   char *destination,
                                                   size_t destinationSize,
                                                   UInt16 *resolvedTcpPort,
                                                   void *context);
static void sp_RefreshSelectedServerDisplayStateFromRuntime(void);
static void sp_ReconcileSelectedServerSelectorFromRuntime(void);
static void sp_CommitCurrentDisplaySelectionToRuntime(void);
static void sp_RebuildServerOptions(void);
static void sp_SyncServerSelectionFromCurrentValue(void);
char spName[kStringLength];
char spPassword[kStringLength];
char spIP[kStringLength];
char partyFilename[kStringLength];

int typingOn;
unsigned long nextSwitch; // beta

extern char playerNames[kMaxPlayers][kStringLength];
extern UInt32 playerIDs[kMaxPlayers];
extern TBoolean windowVisible[kMaxWindows];
extern TBoolean attemptingReconnect;

#ifndef _SERVER
    extern PlayerHotkeyArray localHotkeys;
#endif

#ifndef _SERVERONLY

static void sp_DrawSplashButtonVisualSnapshot(void);

enum
{
    kSplashFieldName = 1,
    kSplashFieldPassword = 2,
    kSplashFieldServerSelect = 3,
    kSplashFieldServerHost = 4,
    kSplashServerControlOffsetX = 96,
    kSplashServerControlOffsetY = 2
};

static SplashServerSelectorControl gSpServerSelector;
static TBoolean gSpSplashNeedsRedraw = true;
static int gSpServerDirectoryVersion = -1;


static void sp_RequestSplashRedraw(void)
{
    gSpSplashNeedsRedraw = true;
}

static void sp_ClearSplashRedrawRequest(void)
{
    gSpSplashNeedsRedraw = false;
}

void sp_DrawSplashIfNeeded(void)
{
    if (!gSpSplashNeedsRedraw)
        return;

    sp_DrawSplash();
}

static void sp_RequestAndDrawSplashFullRedraw(void)
{
    sp_RequestSplashRedraw();
    sp_DrawSplashIfNeeded();
}

TBoolean sp_IsSplashVisualDirty(void)
{
    return gSpSplashNeedsRedraw;
}

static void sp_GetServerDropdownRect(TRect *dropdownRect)
{
    splashServerSelector_GetDropdownRect(&gSpServerSelector, dropdownRect);
}

static void sp_GetServerHostRect(TRect *hostRect)
{
    splashServerSelector_GetHostRect(&gSpServerSelector, hostRect);
}

static TBoolean sp_ServerSelectionUsesCustomHost(void)
{
    return splashServerSelector_IsUsingCustomHost(&gSpServerSelector);
}

static void sp_GetServerDropdownMenuRect(TRect *menuRect)
{
    splashServerSelector_GetDropdownMenuRect(&gSpServerSelector, menuRect);
}

static void sp_GetServerDropdownItemRect(int optionIndex, TRect *itemRect)
{
    splashServerSelector_GetDropdownItemRect(&gSpServerSelector, optionIndex, itemRect);
}

static TBoolean sp_SelectedServerStateMatchesDisplayState(const SelectedServerState *state)
{
    if (state == NULL)
    {
        return false;
    }

    if (state->isCustom)
    {
        return sp_ServerSelectionUsesCustomHost()
            && splashServerSelector_GetCurrentSelectedServerId(&gSpServerSelector)[0] == '\0'
            && strcmp(splashServerSelector_GetCustomServerHost(&gSpServerSelector), state->customConnectionText) == 0
            && strcmp(spIP, state->customConnectionText) == 0;
    }

    if (state->selectedServerId[0] != '\0')
    {
        return !sp_ServerSelectionUsesCustomHost()
            && strcmp(splashServerSelector_GetCurrentSelectedServerId(&gSpServerSelector), state->selectedServerId) == 0;
    }

    return !sp_ServerSelectionUsesCustomHost()
        && splashServerSelector_GetCurrentSelectedServerId(&gSpServerSelector)[0] == '\0'
        && strcmp(spIP, OBERIN_LOCAL_SERVER_HOST) == 0;
}

static void sp_RefreshSelectedServerDisplayStateFromRuntime(void)
{
    SelectedServerState selectedServerState;

    ss_GetSelectedServerState(&selectedServerState);
    if (sp_SelectedServerStateMatchesDisplayState(&selectedServerState))
    {
        return;
    }

    splashServerSelector_RefreshDisplayStateFromRuntime(&gSpServerSelector,
                                                        &selectedServerState,
                                                        (SplashServerSelectorResolveNamedSelectionFn)sp_ResolveSelectedServerIdValue,
                                                        NULL);
    sp_RequestSplashRedraw();
}

static void sp_CommitCurrentDisplaySelectionToRuntime(void)
{
    SelectedServerState selectedServerState = {};
    splashServerSelector_CopySemanticSelection(&gSpServerSelector, &selectedServerState);
    ss_SetSelectedServerState(selectedServerState.isCustom,
                              selectedServerState.selectedServerId,
                              selectedServerState.customConnectionText);
}

static void sp_ReconcileSelectedServerSelectorFromRuntime(void)
{
    sp_RefreshSelectedServerDisplayStateFromRuntime();
    sp_SyncServerSelectionFromCurrentValue();
}


static TBoolean sp_ResolveSelectedServerIdValue(const char *selectedServerId,
                                                   char *destination,
                                                   size_t destinationSize,
                                                   UInt16 *resolvedTcpPort,
                                                   void *context)
{
    (void)context;

    if (destination == NULL || destinationSize == 0 || selectedServerId == NULL || selectedServerId[0] == '\0')
    {
        return false;
    }

    destination[0] = '\0';
    {
        SelectedServerConnectionInfo connectionInfo;
        if (!obconn_ResolveSelectedServerConnectionInfoForId(selectedServerId, &connectionInfo))
        {
            return false;
        }

        snprintf(destination, destinationSize, "%s", connectionInfo.openPlayAddress);
        if (resolvedTcpPort != NULL)
        {
            *resolvedTcpPort = connectionInfo.resolvedTcpPort;
        }
        return destination[0] != '\0';
    }
}

static void sp_ApplySelectedServerValueToSpIP(void)
{
    splashServerSelector_ApplySelectedOptionToConnectionValue(&gSpServerSelector);
}

static void sp_SelectServerOptionIndex(int optionIndex)
{
    if (optionIndex < 0 || optionIndex >= splashServerSelector_GetOptionCount(&gSpServerSelector))
    {
        return;
    }

    splashServerSelector_SelectOptionIndex(&gSpServerSelector, optionIndex);

    typingOn = sp_ServerSelectionUsesCustomHost() ? kSplashFieldServerHost : kSplashFieldServerSelect;
    sp_CommitCurrentDisplaySelectionToRuntime();
}

static void sp_SyncServerSelectionFromCurrentValue(void)
{
    char previousSelectedServerId[kStringLength];
    snprintf(previousSelectedServerId,
             sizeof(previousSelectedServerId),
             "%s",
             splashServerSelector_GetCurrentSelectedServerId(&gSpServerSelector));
    splashServerSelector_SyncSelectionFromCurrentValue(&gSpServerSelector);

    if (previousSelectedServerId[0] != '\0'
        && strcmp(previousSelectedServerId,
                  splashServerSelector_GetCurrentSelectedServerId(&gSpServerSelector)) != 0)
    {
        sp_CommitCurrentDisplaySelectionToRuntime();
    }
}

static void sp_RebuildServerOptions(void)
{
    sdbsvcSplashServerOption published[kSplashPublishedServerCapacity];
    const int count = sdbsvc_CopySplashServerOptions(published, kSplashPublishedServerCapacity);
    splashServerSelector_SetLoginOptions(&gSpServerSelector, published, count);
    sp_ReconcileSelectedServerSelectorFromRuntime();
    splashServerSelector_SetOptionsInitialized(&gSpServerSelector, true);
}

static void sp_DrawSplashFieldRect(const TRect *fieldRect, TBoolean isFocused)
{
    TRect innerRect;

    if (fieldRect == NULL)
    {
        return;
    }

    innerRect = *fieldRect;
    tb_SetForeColor(osBMP, 5000, 7000, 9000);
    tb_PaintRect(osBMP, &innerRect);

    tb_SetForeColor(osBMP, 47000, 36000, 18000);
    tb_FrameRect(osBMP, &innerRect);

    if (isFocused)
    {
        innerRect.left += 1;
        innerRect.top += 1;
        innerRect.right -= 1;
        innerRect.bottom -= 1;
        tb_SetForeColor(osBMP, 62000, 52000, 22000);
        tb_FrameRect(osBMP, &innerRect);
    }
}

static void sp_DrawSplashTransparentFieldFrame(const TRect *fieldRect, TBoolean isFocused)
{
    TRect innerRect;

    if (fieldRect == NULL)
    {
        return;
    }

    innerRect = *fieldRect;
    if (isFocused || sp_ServerSelectionUsesCustomHost())
    {
        tb_SetForeColor(osBMP, 47000, 36000, 18000);
        tb_FrameRect(osBMP, &innerRect);
    }

    if (isFocused)
    {
        innerRect.left += 1;
        innerRect.top += 1;
        innerRect.right -= 1;
        innerRect.bottom -= 1;
        tb_SetForeColor(osBMP, 62000, 52000, 22000);
        tb_FrameRect(osBMP, &innerRect);
    }
}

static void sp_DrawSplashServerControls(TBoolean onScreen)
{
    sdbsvc_RefreshIfStaleForSplash();
    {
        const int nextServerDirectoryVersion = sdbsvc_GetVersion();
        if (nextServerDirectoryVersion != gSpServerDirectoryVersion)
        {
            gSpServerDirectoryVersion = nextServerDirectoryVersion;
            splashServerSelector_SetOptionsInitialized(&gSpServerSelector, false);
        }
    }

    if (!splashServerSelector_AreOptionsInitialized(&gSpServerSelector))
    {
        sp_RebuildServerOptions();
    }

    splashServerSelector_Draw(&gSpServerSelector,
                              osBMP,
                              tbLogOnWindow,
                              onScreen,
                              typingOn == kSplashFieldServerSelect,
                              typingOn == kSplashFieldServerHost);
}

static void sp_DrawSplashVersionLabel(void)
{
    char versionLabel[kStringLength];
    const int versionRight = (461 - 12) + 8;
    const int versionBaseline = 203 + 3;
    int versionX;

    snprintf(versionLabel, sizeof(versionLabel), "v%s", kBuildVersion);

    tb_SetFont(osBMP, kFontIDGeneva);
    tb_SetFontSize(osBMP, 16);
    tb_SetFontStyle(osBMP, tb_Italic);

    versionX = versionRight - tb_StringWidth(osBMP, versionLabel) - 1;
    if (versionX < 48)
    {
        versionX = 48;
    }

    tb_SetForeColor(osBMP, 65535, 64500, 59000);
    tb_DrawString(osBMP, versionX - 1, versionBaseline, versionLabel);
    tb_DrawString(osBMP, versionX, versionBaseline + 1, versionLabel);
    tb_DrawString(osBMP, versionX + 2, versionBaseline + 1, versionLabel);

    tb_SetForeColor(osBMP, 18000, 9500, 3500);
    tb_DrawString(osBMP, versionX, versionBaseline, versionLabel);
    tb_DrawString(osBMP, versionX + 1, versionBaseline, versionLabel);
    tb_DrawString(osBMP, versionX + 1, versionBaseline + 1, versionLabel);
}


static void sp_AttemptConnect(void)
{
    TRect r;
    int joinResult = 0;
    char connectFailureMessage[kStringLength];
    char connectDisplayTarget[kStringLength];

    connectDisplayTarget[0] = '\0';
    sh_ClearNextEndSessionDialog();
    if (sp_ServerSelectionUsesCustomHost() && !spIP[0])
    {
        typingOn = kSplashFieldServerHost;
        sh_ShowMainWindowDialog("Server Address", "Enter a server address or choose Local Server.", "Okay");
        return;
    }

    onLine = true;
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
    displayAreaButtonState[0] = kDimButton;
    displayAreaButtonState[1] = kDimButton;
    displayAreaButtonState[2] = kDimButton;
    displayAreaButtonState[3] = kDimButton;
    displayAreaButtonState[4] = kDimButton;
    displayAreaButtonState[5] = kDimButton;
    displayAreaButtonState[6] = kDimButton;
    displayAreaButtonState[7] = kDimButton;
    displayAreaButtonState[8] = kDimButton;
    displayAreaButtonState[9] = kDimButton;
    displayAreaButtonState[10] = kDimButton;
    gotFirstDrawMessage = false;
    thisIsFirstRefresh = true;
    frame = 0;
    strcpy(playerText, "");
    playerRow = 0;
    playerCol = 0;
    previousPlayerRow = 0;
    previousPlayerCol = 0;
    currentInfoDisplay = kCharacterDisplay;
    targetMode = kNoTarget;
    currentDialog = 0;
    gr_InitializeRectangles();

    pl_InitPlayers();
    in_ClearLocalInventory();

    tb_DrawPictureToBitmap(tbLogOnWindow, 198, 0, 0, &r);

    tb_CtoPStr31((char *)spName, (unsigned char*)playerName);
    strcpy(partyFilename, spName);
    strcat(partyFilename, " party list");
    strcpy(myPassword, spPassword);

    it_InitializeItems();
    cr_CreatureControls();
    pl_InitPlayers();
    in_InitializeContainers();
    sh_InitializeShops();
    nw_InitNetworkingVariables();

#ifndef _SERVER
    plh_Free(&localHotkeys);
    plh_Initialize(&localHotkeys);
#endif

    attemptingReconnect = false;

    joinResult = nw_DoJoin();

    if (joinResult != 0)
    {
        if (connectDisplayTarget[0] == '\0' && spIP[0] != '\0')
        {
            snprintf(connectDisplayTarget, sizeof(connectDisplayTarget), "%s", spIP);
        }

        if (connectDisplayTarget[0] != '\0')
        {
            snprintf(connectFailureMessage,
                     sizeof(connectFailureMessage),
                     "Could not connect to \"%s\". Verify the server address and that it is online.",
                     connectDisplayTarget);
        }
        else
        {
            snprintf(connectFailureMessage,
                     sizeof(connectFailureMessage),
                     "%s",
                     "Could not connect to the server. Verify it is online and try again.");
        }
        nw_ShutdownNetworking();
        onLine = false;
        sp_InitSplash();
        UpdateEvent(tbLogOnWindow);
        sh_ShowMainWindowDialog("Connection Failed",
                                connectFailureMessage,
                                "Okay");
    }
    else
    {
        // Keep the transition/login window visible until first world refresh.
        // The first-refresh branch in Network.c performs the actual window swap.
        onLine = true;
        tx_AddText(kWelcomeMsg);
        gr_AddText((char *)"----------------------", false, true);
        tb_FlushMouseEvents();
        cm_ReadParty();
    }
}


// Native autologin bootstrap is consumed by the native startup path in Shell.c,
// so keep this symbol emitted with C linkage even though Splash.c is compiled as C++.
static TBoolean gNativeSplashBootstrapConfigured = false;
static TBoolean gNativeSplashBootstrapApplied = false;
static TBoolean gNativeSplashAutoConnectRequested = false;
static char gNativeAutoLoginName[kStringLength] = "";
static char gNativeAutoLoginPassword[kStringLength] = "";
static char gNativeAutoLoginServerValue[kStringLength] = "";

static void sp_ResetSplashButtonState(void);
static void sp_ResetSplashButtonClip(void);

extern "C" void sp_SetNativeAutoLoginConfig(const char *name, const char *password, const char *server, TBoolean autoconnect)
{
    gNativeSplashBootstrapConfigured = false;
    gNativeSplashBootstrapApplied = false;
    gNativeSplashAutoConnectRequested = autoconnect ? true : false;
    snprintf(gNativeAutoLoginName, sizeof(gNativeAutoLoginName), "%s", name ? name : "");
    snprintf(gNativeAutoLoginPassword, sizeof(gNativeAutoLoginPassword), "%s", password ? password : "");
    snprintf(gNativeAutoLoginServerValue, sizeof(gNativeAutoLoginServerValue), "%s", server ? server : "");

    if (gNativeAutoLoginName[0] != '\0' || gNativeAutoLoginPassword[0] != '\0' ||
        gNativeAutoLoginServerValue[0] != '\0' || gNativeSplashAutoConnectRequested)
    {
        gNativeSplashBootstrapConfigured = true;
    }
}

static void sp_ApplyNativeSplashBootstrap(void)
{
    if (gNativeSplashBootstrapApplied || !gNativeSplashBootstrapConfigured)
    {
        return;
    }

    gNativeSplashBootstrapApplied = true;

    snprintf(spName, sizeof(spName), "%s", gNativeAutoLoginName);
    snprintf(spPassword, sizeof(spPassword), "%s", gNativeAutoLoginPassword);
    if (strncmp(gNativeAutoLoginServerValue, "server:", 7) == 0)
    {
        ss_ApplyPersistedSelectedServerState(false, gNativeAutoLoginServerValue + 7, "");
    }
    else
    {
        ss_ApplyPersistedSelectedServerState(gNativeAutoLoginServerValue[0] != '\0',
                                             "",
                                             gNativeAutoLoginServerValue);
    }
    sp_ReconcileSelectedServerSelectorFromRuntime();
    sp_RebuildServerOptions();

    printf("Native autologin args detected (name/server preset, autoconnect=%s)\n",
           gNativeSplashAutoConnectRequested ? "1" : "0");

    if (spName[0] != '\0'
        || spPassword[0] != '\0'
        || spIP[0] != '\0'
        || splashServerSelector_GetCurrentSelectedServerId(&gSpServerSelector)[0] != '\0')
    {
        sp_DrawSplashText(true);
    }
}

// ----------------------------------------------------------------- //
void sp_InitSplash(void)
// ----------------------------------------------------------------- //
{
    int i;

    gNativeSplashBootstrapApplied = false;
    sp_RequestSplashRedraw();
    sp_ResetSplashButtonState();

    nextSwitch = TickCount() + (60 * 10);
    // Splash/login UI always uses the neutral arrow cursor.
    tb_SetCursor(kPointerCursor);
    typingOn = kSplashFieldName;
    strcpy(spName, "");
    strcpy(spPassword, "");
    strcpy(spIP, "");
    splashServerSelector_Init(&gSpServerSelector,
                              spIP,
                              sizeof(spIP),
                              kSplashServerControlOffsetX,
                              kSplashServerControlOffsetY);
    sp_RebuildServerOptions();

    strcpy(partyFilename, "");

    for (i = 0; i < kMaxPlayers; i++)
    {
        strcpy(playerNames[i], "");
        playerIDs[i] = 0;
    }
}

// ----------------------------------------------------------------- //
void sp_DrawSplashText(TBoolean onScreen)
// ----------------------------------------------------------------- //

{
    TRect r;
    TRect s;
    char xspName[kStringLength];
    char xspPassword[kStringLength];
    size_t i;

    if (typingOn == 0)
        return;

    strcpy(xspName, spName);

    const size_t passwordCharacters = opi_CountCodepoints(spPassword, sizeof(spPassword));
    for (i = 0; i < passwordCharacters && i < sizeof(xspPassword) - 2; i++)
    {
        xspPassword[i] = 42;
    }
    xspPassword[i] = '\0';

    if (typingOn == kSplashFieldName)
        strcat(xspName, "_");
    else if (typingOn == kSplashFieldPassword)
        strcat(xspPassword, "_");

    // tb_DrawPictureToBitmap(osBMP, 203, 193, 264, &r);
    // Picture 203: Login text fields background (username, password, server)
    tb_DrawPictureToBitmap(osBMP, 203, 48, 210, &r);
    sp_DrawSplashVersionLabel();

    tb_SetFont(osBMP, kFontIDGeneva);

    tb_SetFontSize(osBMP, 18);

    tb_SetFontStyle(osBMP, tb_Bold);

    tb_SetForeColor(osBMP, 65535, 65535, 65535);

    // b_DrawString(osBMP, 334-144, 287-37, xspName);
    // tb_DrawString(osBMP, 334-144, 328-37, xspPassword);

    tb_DrawString(osBMP, 191, 234, xspName);

    tb_SetFont(osBMP, kFontIDGeneva);
    tb_SetFontSize(osBMP, 18);
    tb_SetFontStyle(osBMP, tb_Bold);
    tb_SetForeColor(osBMP, 65535, 65535, 65535);
    tb_DrawString(osBMP, 191, 275, xspPassword);


    sp_DrawSplashServerControls(false);

    // Keep splash footer font/color state for compatibility after drawing the version badge.
    tb_SetFontSize(osBMP, 12);
    tb_SetFontStyle(osBMP, tb_Plain);
    tb_SetForeColor(osBMP, 0000, 0000, 0000);

    if (onScreen)
    {
        // Keep the version badge in the incremental redraw region so focus and
        // typing updates do not erase the label above the username field.
        tb_SetRect(&s, 48, 186, 461, kSplashServerSelectorHintBottom);
        if (splashServerSelector_IsDropdownOpen(&gSpServerSelector))
        {
            TRect menuRect;
            sp_GetServerDropdownMenuRect(&menuRect);
            if (menuRect.top < s.top)
            {
                s.top = menuRect.top;
            }
            if (menuRect.bottom > s.bottom)
            {
                s.bottom = menuRect.bottom;
            }
        }
        // r=s;
        // tb_OffsetRect(&r,horizontalOffset,verticalOffset);
        tb_CopyBitmap(osBMP, tbLogOnWindow, &s, &s, false);

    }


    // tb_SetForeColor(osBMP,0, 0, 0);
    // tb_SetFontSize(osBMP, 10);
    // tb_SetFontStyle(osBMP, tb_Plain);
    // tb_DrawString(osBMP, 9, 20, kBuildString);
    // tb_SetRect(&s,0,0,100,20);
    // tb_CopyBitmap(osBMP,tbLogOnWindow,&s,&s,false);
}

// ----------------------------------------------------------------- //
void sp_DrawSplash(void)
// ----------------------------------------------------------------- //

{
    TRect r;
    TRect s;
    // TRect                            b;

    // TEMPORARY WORKAROUND: POMME's PICT parser doesn't support all QuickDraw opcodes
    // (specifically opcode 50 causes "unsupported PICT opcode" crashes)
    // This try-catch prevents app termination when drawing pictures with unsupported opcodes
    // TODO: Remove when either:
    //   1. POMME's PICT parser is extended to support more opcodes, or
    //   2. All pictures are converted to standalone .pxt files (bypassing GetPicture)
    //   3. Picture 243 is extracted as proper standalone file with correct colors
    //
    // Picture 243: Complete login screen with all fields and buttons
    tb_DrawPictureToBitmap(osBMP, 243, 0, 0, &r);
    sp_ApplyNativeSplashBootstrap();
    sp_DrawSplashText(false);
    // Compose active splash-button state into osBMP before the full-window copy so
    // redraw paths never present an intermediate idle frame while held.
    sp_DrawSplashButtonVisualSnapshot();
    tb_SetRect(&s, 0, 0, 512, 512);
    r = s;
    tb_CopyBitmap(osBMP, tbLogOnWindow, &s, &r, false);
    sh_DrawMainWindowDialogForWindow(tbLogOnWindow);
    tb_SetForeColor(tbLogOnWindow, 0, 0, 0);
    sp_ClearSplashRedrawRequest();
}

// ----------------------------------------------------------------- //
void sp_AutoLogon(void) // beta
// ----------------------------------------------------------------- //

{
    TRect r;
    // char                             dummy[kStringLength];

    // Picture 199: Enter button highlighted
    tb_DrawPictureToBitmap(tbLogOnWindow, 199, 461 + horizontalOffset, 371 + verticalOffset, &r);
    onLine = true;
    gotFirstDrawMessage = false;
    thisIsFirstRefresh = true;
    frame = 0;
    strcpy(playerText, "");
    playerRow = 0;
    playerCol = 0;
    previousPlayerRow = 0;
    previousPlayerCol = 0;
    currentInfoDisplay = kCharacterDisplay;
    targetMode = kNoTarget;
    pl_InitPlayers();
    in_ClearLocalInventory();
    nw_InitNetworkingVariables();
    UpdateEvent(tbLogOnWindow);
    // Picture 198: Login swirl screen image
    tb_DrawPictureToBitmap(tbLogOnWindow, 198, horizontalOffset + 130, verticalOffset + 300, &r);

    tb_CtoPStr31((char *)"MyName", (unsigned char*)playerName);
    strcpy(myPassword, "password");

    cr_CreatureControls();
    pl_InitPlayers();
    it_InitializeItems();
    in_InitializeContainers();
    sh_InitializeShops();
	#ifndef _SERVER
    plh_Free(&localHotkeys);
    plh_Initialize(&localHotkeys);
	#endif

    if (nw_DoJoin() != 0)
    {
        nw_ShutdownNetworking();
        onLine = false;
        sp_InitSplash();
        UpdateEvent(tbLogOnWindow);
        sh_ShowMainWindowDialog("Connection Failed",
                                "Could not connect to the server. Verify it is online and try again.",
                                "Okay");
    }
    else
    {
        tx_AddText(kWelcomeMsg);
        tb_FlushMouseEvents();
        // sh_ClearShopContents();
    }

    nextSwitch = TickCount() + (60 * 5);
}

// ----------------------------------------------------------------- //
void sp_AutoLogoff(void) // beta
// ----------------------------------------------------------------- //

{
    // TRect                                r;
    // char                             dummy[kStringLength];

    sp_OnLogout();
    nw_SendAction(kLogOff, kHighPriority, kSendNow, true);
    nw_ShutdownNetworking();
    onLine = false;
    sp_InitSplash();
    UpdateEvent(0);
    nextSwitch = TickCount() + (60 * tb_Rnd(0, 45)); // 30);
}

// ----------------------------------------------------------------- //

// ----------------------------------------------------------------- //

// ----------------------------------------------------------------- //
void sp_OnLogout(void)
// ----------------------------------------------------------------- //
{
    ncc_ClearLoginNotice();
}

static TBoolean sp_IsAsciiAlphaNumeric(unsigned char c)
{
    return (((c >= '0') && (c <= '9')) ||
            ((c >= 'A') && (c <= 'Z')) ||
            ((c >= 'a') && (c <= 'z')));
}

static TBoolean sp_IsAllowedUsernamePasteChar(unsigned char c)
{
    return (sp_IsAsciiAlphaNumeric(c) ||
            c == ' ' ||
            c == '_' ||
            c == '-' ||
            c == '\'' ||
            c == '.');
}

static TBoolean sp_IsAllowedServerPasteChar(unsigned char c)
{
    return (sp_IsAsciiAlphaNumeric(c) ||
            c == '.' ||
            c == '-' ||
            c == '_' ||
            c == ':' ||
            c == '[' ||
            c == ']');
}

static int sp_FilterPasteTextForField(const char *source, char *filtered, int filteredCapacity, int field)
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
        TBoolean allowed = false;

        if (current == '\r' || current == '\n' || current == '\t')
        {
            continue;
        }

        if (field == 1)
        {
            allowed = sp_IsAllowedUsernamePasteChar(current);
        }
        else if (field == 3)
        {
            allowed = sp_IsAllowedServerPasteChar(current);
        }

        if (!allowed)
        {
            continue;
        }

        filtered[filteredLength++] = (char)current;
    }

    filtered[filteredLength] = '\0';
    return filteredLength;
}

TBoolean sp_HandleNativePasswordTextInput(const char* text)
{
#ifndef _SERVERONLY
    if (typingOn != kSplashFieldPassword)
    {
        return false;
    }
    const OberinPasswordInputResult result = opi_AppendUtf8(spPassword, sizeof(spPassword), text);
    if (result.changed)
    {
        sp_DrawSplashText(true);
    }
    if (result.truncated || result.invalidUtf8)
    {
        tb_Beep(0);
    }
    return true;
#else
    (void)text;
    return false;
#endif
}

void sp_PasteText(const char *text)
{
#ifndef _SERVERONLY
    char *target = NULL;
    char filtered[kStringLength];
    char editableCustomHost[kStringLength];
    int field = 0;
    int maxLength = 0;
    int currentLength;
    int filteredLength;
    int copied;
    int i;

    if (text == NULL || text[0] == '\0')
    {
        return;
    }

    if (typingOn == kSplashFieldName)
    {
        target = spName;
        maxLength = 18;
        field = 1;
    }
    else if (typingOn == kSplashFieldPassword)
    {
        (void)sp_HandleNativePasswordTextInput(text);
        return;
    }
    else if (typingOn == kSplashFieldServerHost)
    {
        snprintf(editableCustomHost, sizeof(editableCustomHost), "%s", splashServerSelector_GetCustomServerHost(&gSpServerSelector));
        target = editableCustomHost;
        maxLength = kStringLength - 1;
        field = 3;
    }
    else
    {
        return;
    }

    currentLength = (int)strlen(target);
    if (currentLength >= maxLength)
    {
        tb_Beep(0);
        return;
    }

    filteredLength = sp_FilterPasteTextForField(text, filtered, kStringLength, field);
    if (filteredLength <= 0)
    {
        return;
    }

    copied = filteredLength;
    if ((currentLength + copied) > maxLength)
    {
        copied = maxLength - currentLength;
    }

    for (i = 0; i < copied; i++)
    {
        target[currentLength + i] = filtered[i];
    }

    target[currentLength + copied] = '\0';
    if (typingOn == kSplashFieldServerHost)
    {
        splashServerSelector_SetCustomServerHost(&gSpServerSelector, target);
        sp_ApplySelectedServerValueToSpIP();
        sp_CommitCurrentDisplaySelectionToRuntime();
    }
    sp_DrawSplashText(true);

    if (copied < filteredLength)
    {
        tb_Beep(0);
    }
#else
    (void)text;
#endif
}

// ----------------------------------------------------------------- //
void sp_SplashKeyDownEvent(char key)
// ----------------------------------------------------------------- //

{
    TRect r;
    char dummy[kStringLength];

    if ((int)key == 8)
    {
        if (typingOn == kSplashFieldName)
        {
            if (strlen(spName) > 0)
            {
                spName[strlen(spName) - 1] = '\0';
                sp_DrawSplashText(true);
            }
        }
        else if (typingOn == kSplashFieldPassword)
        {
            if (opi_BackspaceUtf8(spPassword, sizeof(spPassword)))
            {
                sp_DrawSplashText(true);
            }
        }
        else if (typingOn == kSplashFieldServerHost)
        {
            if (splashServerSelector_BackspaceCustomHost(&gSpServerSelector))
            {
                sp_CommitCurrentDisplaySelectionToRuntime();
                sp_DrawSplashText(true);
            }
        }

        return;
    }

    if ((int)key == 9)
    {
        if (typingOn == kSplashFieldName)
            typingOn = kSplashFieldPassword;
        else if (typingOn == kSplashFieldPassword)
            typingOn = kSplashFieldServerSelect;
        else if (typingOn == kSplashFieldServerSelect && sp_ServerSelectionUsesCustomHost())
            typingOn = kSplashFieldServerHost;
        else
            typingOn = kSplashFieldName;

        sp_DrawSplashText(true);

        return;
    }

    if (((int)key == 13) || ((int)key == 3))
    {
        if (splashServerSelector_IsDropdownOpen(&gSpServerSelector))
        {
            const int hoveredOptionIndex = splashServerSelector_GetHoveredOptionIndex(&gSpServerSelector);
            if (hoveredOptionIndex >= 0 && hoveredOptionIndex < splashServerSelector_GetOptionCount(&gSpServerSelector))
            {
                sp_SelectServerOptionIndex(hoveredOptionIndex);
            }
            else
            {
                splashServerSelector_SetDropdownOpen(&gSpServerSelector, false);
            }
            sp_RequestAndDrawSplashFullRedraw();
            return;
        }

        // Picture 199: Enter button highlighted (triggered by Enter key or Ctrl+C)
        tb_DrawPictureToBitmap(tbLogOnWindow, 199, 316, 352, &r);
        sp_AttemptConnect();
        return;
    }

    // Ignore non-printable control/navigation characters for login text entry.
    if (((unsigned char)key < 0x20) || ((unsigned char)key > 0x7E))
    {
        return;
    }

    strcpy(dummy, "");

    dummy[0] = key;
    dummy[1] = '\0';

    if (typingOn == kSplashFieldName)
    {
        if (strlen(spName) < 18)
            strcat(spName, dummy);
        else
            return;
    }
    else if (typingOn == kSplashFieldPassword)
    {
        if (strlen(spPassword) < kOberinPasswordMaxLength)
            strcat(spPassword, dummy);
        else
            return;
    }
    else if (typingOn == kSplashFieldServerSelect)
    {
        if (splashServerSelector_SelectCustomHostAndSeedText(&gSpServerSelector, key))
        {
            typingOn = kSplashFieldServerHost;
            sp_CommitCurrentDisplaySelectionToRuntime();
            sp_DrawSplashText(true);
        }
        return;
    }
    else if (typingOn == kSplashFieldServerHost)
    {
        if (!splashServerSelector_AppendCustomHostCharacter(&gSpServerSelector, key))
        {
            return;
        }
        sp_CommitCurrentDisplaySelectionToRuntime();
    }

    sp_DrawSplashText(true);
}

typedef enum spSplashButtonType
{
    kSpSplashButtonNone = 0,
    kSpSplashButtonQuit = 1,
    kSpSplashButtonConnect = 2
} spSplashButtonType;

typedef struct spSplashButtonState
{
    TBoolean active;
    spSplashButtonType type;
    TBoolean hoverInside;
    TBoolean releasePending;
    TBoolean releaseInside;
    unsigned long minReleaseTick;
} spSplashButtonState;

static spSplashButtonState gSpSplashButtonState = { false, kSpSplashButtonNone, false, false, false, 0 };
// Keep splash-button press feedback visible long enough to read as a real down-state
// even on quick click/release sequences.
static const unsigned long kSpSplashMinPressedVisualTicks = 6;

static void sp_PresentSplashButtonVisual(const TRect *buttonRect)
{
    if (logonWindow == NULL || buttonRect == NULL)
        return;

    UpdateSDLWindowFromGWorld((GWorldPtr)logonWindow, (const Rect *)buttonRect);
}

static void sp_ResetSplashButtonClip(void)
{
    TRect fullRect;

    if (tbLogOnWindow <= 0 || osBMP <= 0)
        return;

    // Splash button highlights must never inherit stale text-field clip bounds.
    tb_SetRect(&fullRect, 0, 0, 512, 512);
    tb_SetClip(osBMP, &fullRect);
    tb_SetClip(tbLogOnWindow, &fullRect);
}

static void sp_DrawSplashButtonVisualToSource(int pictureID, const TRect *buttonRect)
{
    TRect dirtyRect;

    if (buttonRect == NULL)
        return;

    sp_ResetSplashButtonClip();
    tb_DrawPictureToBitmap(osBMP, pictureID, buttonRect->left, buttonRect->top, &dirtyRect);
}

static void sp_CopySplashButtonSourceToWindow(const TRect *buttonRect)
{
    TRect copyRect;

    if (buttonRect == NULL)
        return;

    copyRect = *buttonRect;
    tb_CopyBitmap(osBMP, tbLogOnWindow, &copyRect, &copyRect, false);
}

static void sp_DrawSplashButtonVisualToWindow(int pictureID, const TRect *buttonRect)
{
    if (buttonRect == NULL)
        return;

    sp_DrawSplashButtonVisualToSource(pictureID, buttonRect);
    sp_CopySplashButtonSourceToWindow(buttonRect);
}

static void sp_ResetSplashButtonState(void)
{
    gSpSplashButtonState.active = false;
    gSpSplashButtonState.type = kSpSplashButtonNone;
    gSpSplashButtonState.hoverInside = false;
    gSpSplashButtonState.releasePending = false;
    gSpSplashButtonState.releaseInside = false;
    gSpSplashButtonState.minReleaseTick = 0;
}

static void sp_GetSplashButtonRect(spSplashButtonType type, TRect *buttonRect)
{
    if (type == kSpSplashButtonConnect)
        tb_SetRect(buttonRect, 316, 352, 451, 394);
    else
        tb_SetRect(buttonRect, 59, 352, 194, 394);
}

static int sp_GetSplashPressedPicture(spSplashButtonType type)
{
    return (type == kSpSplashButtonConnect) ? 199 : 200;
}

static int sp_GetSplashIdlePicture(spSplashButtonType type)
{
    return (type == kSpSplashButtonConnect) ? 201 : 202;
}

static void sp_BeginSyntheticSplashButtonPress(spSplashButtonType type)
{
    TRect buttonRect;
    int pressedPicture;

    if (gSpSplashButtonState.active)
        return;

    gSpSplashButtonState.active = true;
    gSpSplashButtonState.type = type;
    gSpSplashButtonState.hoverInside = true;
    gSpSplashButtonState.releasePending = true;
    gSpSplashButtonState.releaseInside = true;

    pressedPicture = sp_GetSplashPressedPicture(type);
    sp_GetSplashButtonRect(type, &buttonRect);
    sp_DrawSplashButtonVisualToWindow(pressedPicture, &buttonRect);
    sp_PresentSplashButtonVisual(&buttonRect);
    gSpSplashButtonState.minReleaseTick = TickCount() + kSpSplashMinPressedVisualTicks;
}

static void sp_DrawSplashButtonVisualSnapshot(void)
{
    TRect buttonRect;
    TPoint mpt;
    TBoolean inside = false;
    int pressedPicture;
    int idlePicture;

    if (!gSpSplashButtonState.active)
        return;

    pressedPicture = sp_GetSplashPressedPicture(gSpSplashButtonState.type);
    idlePicture = sp_GetSplashIdlePicture(gSpSplashButtonState.type);
    sp_GetSplashButtonRect(gSpSplashButtonState.type, &buttonRect);

    tb_SetPort(tbLogOnWindow);

    if (gSpSplashButtonState.releasePending)
    {
        // Preserve minimum pressed dwell after release-in-rect while waiting for
        // deferred action dispatch.
        inside = gSpSplashButtonState.releaseInside;
    }
    else
    {
        // Track real hover position while held so drag-out clears highlight and
        // drag-back-in restores it before mouse-up (classic button behavior).
        tb_GetLocalMousePosition(tbLogOnWindow, &mpt);
        inside = tb_PointInRect(mpt, &buttonRect);
    }

    // Snapshot is composed into osBMP only. The caller decides when to copy/present
    // the full splash frame, preventing idle->pressed two-step flashes.
    sp_DrawSplashButtonVisualToSource(inside ? pressedPicture : idlePicture,
                                      &buttonRect);
}

static void sp_UpdateSplashButtonInteraction(void)
{
    TRect buttonRect;
    TPoint mpt;
    TBoolean inside;
    TBoolean sampledInside;
    TBoolean buttonDown;
    int pressedPicture;
    int idlePicture;
    TBoolean drewFrame = false;

    if (!gSpSplashButtonState.active)
        return;

    pressedPicture = sp_GetSplashPressedPicture(gSpSplashButtonState.type);
    idlePicture = sp_GetSplashIdlePicture(gSpSplashButtonState.type);
    sp_GetSplashButtonRect(gSpSplashButtonState.type, &buttonRect);

    tb_SetPort(tbLogOnWindow);
    tb_GetLocalMousePosition(tbLogOnWindow, &mpt);
    sampledInside = tb_PointInRect(mpt, &buttonRect);
    buttonDown = tb_IsButtonDown();
    // Keep highlight tied to live hover while held so pointer drag in/out updates
    // the visual state continuously instead of latching pressed forever.
    inside = sampledInside;

    if (!gSpSplashButtonState.releasePending)
    {
        // Only repaint on hover transitions while held. Redrawing every frame can
        // produce visible flicker when the window copy path runs at high
        // frequency.
        if (inside != gSpSplashButtonState.hoverInside)
        {
            sp_DrawSplashButtonVisualToWindow(inside ? pressedPicture : idlePicture,
                                              &buttonRect);
            drewFrame = true;
            gSpSplashButtonState.hoverInside = inside;
        }
    }

    if (!gSpSplashButtonState.releasePending && !buttonDown)
    {
        gSpSplashButtonState.releasePending = true;
        gSpSplashButtonState.releaseInside = sampledInside;

        if (!sampledInside)
        {
            sp_DrawSplashButtonVisualToWindow(idlePicture, &buttonRect);
            drewFrame = true;
            gSpSplashButtonState.hoverInside = false;
        }
    }

    if (gSpSplashButtonState.releasePending)
    {
        if (TickCount() < gSpSplashButtonState.minReleaseTick)
        {
            if (drewFrame)
                sp_PresentSplashButtonVisual(&buttonRect);
            return;
        }

        // Restore idle art once before dispatch. Skip redundant repaint if we are
        // already idle (for example, released after dragging off the button).
        if (gSpSplashButtonState.hoverInside)
        {
            sp_DrawSplashButtonVisualToWindow(idlePicture, &buttonRect);
            drewFrame = true;
        }
        gSpSplashButtonState.hoverInside = false;

        if (gSpSplashButtonState.releaseInside)
        {
            if (gSpSplashButtonState.type == kSpSplashButtonQuit)
                Done = true;
            else if (gSpSplashButtonState.type == kSpSplashButtonConnect)
                sp_AttemptConnect();
        }

        sp_ResetSplashButtonState();
    }

    if (drewFrame)
        sp_PresentSplashButtonVisual(&buttonRect);
}

// ----------------------------------------------------------------- //
void sp_SplashMouseDownEvent(int theWindow, TPoint pt)
// ----------------------------------------------------------------- //

{
    TRect connectRect;
    TRect quitRect;
    TRect nameRect;
    TRect passwordRect;
    TRect dropdownRect;
    TRect hostRect;
    TRect rememberRect;
    TRect autoLoginRect;
    int optionIndex;
    // TRect                 c;

    tb_SetRect(&nameRect, 48, 211, 461, 240);
    tb_SetRect(&passwordRect, 48, 252, 461, 281);
    sp_GetServerDropdownRect(&dropdownRect);
    sp_GetServerHostRect(&hostRect);

    tb_SetRect(&connectRect, 316, 352, 451, 394);
    tb_SetRect(&quitRect, 59, 352, 194, 394);

    if (splashServerSelector_IsDropdownOpen(&gSpServerSelector))
    {
        for (optionIndex = 0; optionIndex < splashServerSelector_GetOptionCount(&gSpServerSelector); optionIndex++)
        {
            TRect optionRect;
            sp_GetServerDropdownItemRect(optionIndex, &optionRect);
            if (tb_PointInRect(pt, &optionRect))
            {
                sp_SelectServerOptionIndex(optionIndex);
                sp_RequestAndDrawSplashFullRedraw();
                return;
            }
        }

        if (sp_ServerSelectionUsesCustomHost() && tb_PointInRect(pt, &hostRect))
        {
            typingOn = kSplashFieldServerHost;
            splashServerSelector_SetDropdownOpen(&gSpServerSelector, false);
            sp_RequestAndDrawSplashFullRedraw();
            return;
        }

        if (tb_PointInRect(pt, &dropdownRect))
        {
            splashServerSelector_SetDropdownOpen(&gSpServerSelector, false);
            typingOn = kSplashFieldServerSelect;
            sp_RequestAndDrawSplashFullRedraw();
            return;
        }

        splashServerSelector_SetDropdownOpen(&gSpServerSelector, false);
        splashServerSelector_SetHoveredOptionIndex(&gSpServerSelector, -1);
        sp_RequestAndDrawSplashFullRedraw();
        return;
    }

    if (tb_PointInRect(pt, &nameRect))
    {
        typingOn = kSplashFieldName;
        sp_DrawSplashText(true);
        return;
    }

    if (tb_PointInRect(pt, &passwordRect))
    {
        typingOn = kSplashFieldPassword;
        sp_DrawSplashText(true);
        return;
    }

    if (tb_PointInRect(pt, &dropdownRect))
    {
        typingOn = kSplashFieldServerSelect;
        splashServerSelector_SetDropdownOpen(&gSpServerSelector,
                                             !splashServerSelector_IsDropdownOpen(&gSpServerSelector));
        splashServerSelector_SetHoveredOptionIndex(&gSpServerSelector,
                                                   splashServerSelector_GetSelectedOptionIndex(&gSpServerSelector));
        sp_RequestAndDrawSplashFullRedraw();
        return;
    }

    if (sp_ServerSelectionUsesCustomHost() && tb_PointInRect(pt, &hostRect))
    {
        typingOn = kSplashFieldServerHost;
        sp_DrawSplashText(true);
        return;
    }


    if (tb_PointInRect(pt, &quitRect))
    {
        gSpSplashButtonState.active = true;
        gSpSplashButtonState.type = kSpSplashButtonQuit;
        gSpSplashButtonState.hoverInside = true;
        gSpSplashButtonState.releasePending = false;
        gSpSplashButtonState.releaseInside = false;
        sp_DrawSplashButtonVisualToWindow(200, &quitRect);
        sp_PresentSplashButtonVisual(&quitRect);
        // Start dwell timing after the pressed frame is actually presented.
        gSpSplashButtonState.minReleaseTick = TickCount() + kSpSplashMinPressedVisualTicks;
        return;
    }

    if (tb_PointInRect(pt, &connectRect))
    {
        gSpSplashButtonState.active = true;
        gSpSplashButtonState.type = kSpSplashButtonConnect;
        gSpSplashButtonState.hoverInside = true;
        gSpSplashButtonState.releasePending = false;
        gSpSplashButtonState.releaseInside = false;
        sp_DrawSplashButtonVisualToWindow(199, &connectRect);
        sp_PresentSplashButtonVisual(&connectRect);
        // Start dwell timing after the pressed frame is actually presented.
        gSpSplashButtonState.minReleaseTick = TickCount() + kSpSplashMinPressedVisualTicks;
        return;
    }
}

// ----------------------------------------------------------------- //
void sp_SplashNullEvent(void)
// ----------------------------------------------------------------- //

{
    // While offline on splash, force neutral arrow every frame to clear gameplay cursors.
    tb_SetCursor(kPointerCursor);
#if !defined(_SERVERONLY)
    {
        char createdName[kStringLength];
        char createdPassword[kStringLength];
        if (ncc_TakeCreatedLogin(createdName, sizeof(createdName), createdPassword, sizeof(createdPassword)))
        {
            snprintf(spName, sizeof(spName), "%s", createdName);
            snprintf(spPassword, sizeof(spPassword), "%s", createdPassword);
            {
                volatile char* secret = createdPassword;
                size_t index;
                for (index = 0; index < sizeof(createdPassword); ++index)
                {
                    secret[index] = 0;
                }
            }
            typingOn = kSplashFieldPassword;
            gNativeSplashAutoConnectRequested = false;
            sp_RequestAndDrawSplashFullRedraw();
            // Reuse the normal join path once. myPassword remains owned by the
            // networking layer until asynchronous authorization has completed.
            sp_AttemptConnect();
            memset(spPassword, 0, sizeof(spPassword));
            if (!onLine)
            {
                snprintf(spName, sizeof(spName), "%s", createdName);
                typingOn = kSplashFieldPassword;
                sp_RequestAndDrawSplashFullRedraw();
            }
            return;
        }
        if (ncc_IsActiveForWindow(tbLogOnWindow))
        {
            return;
        }
    }
#endif
    sp_ApplyNativeSplashBootstrap();
    sp_ReconcileSelectedServerSelectorFromRuntime();
    if (gNativeSplashAutoConnectRequested)
    {
        gNativeSplashAutoConnectRequested = false;
        sp_AttemptConnect();
    }
    /*
    Splash screen was not previously rendered in main loop but only on various events.
    This will fix it so that it is redrawn every time through the main loop.
    */
    if (!gSpSplashButtonState.active)
        sp_DrawSplashIfNeeded();

    if (splashServerSelector_IsDropdownOpen(&gSpServerSelector))
    {
        TPoint mpt;
        int hoveredIndex = -1;
        int optionIndex;

        tb_GetLocalMousePosition(tbLogOnWindow, &mpt);
        for (optionIndex = 0; optionIndex < splashServerSelector_GetOptionCount(&gSpServerSelector); optionIndex++)
        {
            TRect optionRect;
            sp_GetServerDropdownItemRect(optionIndex, &optionRect);
            if (tb_PointInRect(mpt, &optionRect))
            {
                hoveredIndex = optionIndex;
                break;
            }
        }

        if (hoveredIndex != splashServerSelector_GetHoveredOptionIndex(&gSpServerSelector))
        {
            splashServerSelector_SetHoveredOptionIndex(&gSpServerSelector, hoveredIndex);
            sp_DrawSplashText(true);
        }
    }

    sp_UpdateSplashButtonInteraction();
}

UInt16 sp_GetSelectedServerTcpPort(void)
{
    return splashServerSelector_GetSelectedServerTcpPort(&gSpServerSelector);
}

#endif

#ifdef __cplusplus
}
#endif
