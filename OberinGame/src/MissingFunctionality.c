#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <SDL3/SDL.h>

// Undefine Mac Classic macros that conflict with SDL headers
#ifdef outline
#undef outline
#endif

#include <SDL3_ttf/SDL_ttf.h>

// Handle Dear ImGui includes with macro conflict resolution
#ifdef end
#define TEMP_END_MACRO end
#undef end
#endif

#include "imgui.h"
#include "imgui_internal.h"
#include "imgui_impl_sdl3.h"
#include "imgui_impl_sdlrenderer3.h"

// Restore Mac Classic macros after Dear ImGui headers
#ifdef TEMP_END_MACRO
#define end TEMP_END_MACRO
#undef TEMP_END_MACRO
#endif

// Redefine Mac Classic constants after SDL headers
#define outline 4

#include "MissingFunctionality.h"
#include "OberinLogging.h"
#include "OberinVersion.h"
#include "PommeGraphics.h"
#include "Keys.h"
#include "WindowPlacementBatchPlanner.h"
#include "WindowPlacementSolver.h"
#include "embedded/oberin_menu_icon_png.h"
#if !defined(_SERVERONLY) && !defined(OBERIN_DISABLE_SHELL_MAIN) && !defined(OBERIN_FX_RUNTIME_CONTEXT_NO_LEGACY_GLOBALS)
#include "NativeCharacterCreator.h"
#define OBERIN_NATIVE_CHARACTER_CREATOR_UI 1
#endif
#include "../lib/stb_image.h"


#ifdef __cplusplus
extern "C" {
#endif

static bool gDeterministicRandomEnabled = false;
static uint32_t gDeterministicRandomState = 0x4D595DF4u;
static unsigned long gMainLoopHeartbeatTick = 0;
#if defined(OBERIN_FX_RUNTIME_CONTEXT_NO_LEGACY_GLOBALS)
// FX runtime harnesses do not link the full client globals from Common/Splash.
// Keep the windowing helpers link-safe by providing neutral stand-ins here.
static TBoolean onLine = false;
static TBoolean sp_IsSplashVisualDirty(void)
{
    return false;
}
static TWindow tbWindow = 0;
#else
extern TBoolean onLine;
extern TBoolean sp_IsSplashVisualDirty(void);
extern TWindow tbWindow;
#ifdef OBERIN_NATIVE_CHARACTER_CREATOR_UI
extern int tbLogOnWindow;
extern TBoolean sp_HandleNativePasswordTextInput(const char* text);
#endif
#endif

static uint32_t oberin_NextDeterministicRandom(void)
{
    uint32_t x = gDeterministicRandomState;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    gDeterministicRandomState = x;
    return x;
}

void oberin_SetDeterministicRandomSeed(unsigned int seed)
{
    gDeterministicRandomEnabled = true;
    gDeterministicRandomState = (seed == 0u) ? 0x4D595DF4u : static_cast<uint32_t>(seed);
}

void oberin_ClearDeterministicRandomSeed(void)
{
    gDeterministicRandomEnabled = false;
}

unsigned int oberin_Random(void)
{
    if (gDeterministicRandomEnabled)
    {
        return oberin_NextDeterministicRandom();
    }

#ifdef __APPLE__
    return arc4random();
#else
    return (unsigned int)rand();
#endif
}

void oberin_RecordMainLoopHeartbeat(void)
{
    gMainLoopHeartbeatTick = TickCount();
}

unsigned long oberin_GetMainLoopHeartbeatTick(void)
{
    if (gMainLoopHeartbeatTick == 0)
    {
        gMainLoopHeartbeatTick = TickCount();
    }
    return gMainLoopHeartbeatTick;
}

void oberin_ResetLoopGuardState(OberinLoopGuardState *state)
{
    if (!state)
    {
        return;
    }

    state->nextCheckIteration = 0;
    state->lastLogTick = 0;
    state->firstStallTick = 0;
}

Boolean oberin_CheckLoopGuardAndMaybeLog(
    OberinLoopGuardState *state,
    const char *loopTag,
    unsigned long iteration,
    unsigned long checkEveryIterations,
    unsigned long stallThresholdTicks,
    unsigned long logIntervalTicks
)
{
    unsigned long effectiveCheckEvery;
    const char *tag;

    if (!state)
    {
        return false;
    }

    effectiveCheckEvery = (checkEveryIterations == 0) ? 1 : checkEveryIterations;
    if (iteration < state->nextCheckIteration)
    {
        return false;
    }
    state->nextCheckIteration = iteration + effectiveCheckEvery;

    tag = (loopTag && loopTag[0] != '\0') ? loopTag : "unnamed-loop";

    {
        unsigned long nowTicks = TickCount();
        unsigned long heartbeatTicks = oberin_GetMainLoopHeartbeatTick();
        unsigned long sinceHeartbeatTicks = nowTicks - heartbeatTicks;

        if (sinceHeartbeatTicks < stallThresholdTicks)
        {
            state->firstStallTick = 0;
            return false;
        }

        if (state->firstStallTick == 0)
        {
            state->firstStallTick = nowTicks;
        }

        if (logIntervalTicks == 0 ||
            state->lastLogTick == 0 ||
            (nowTicks - state->lastLogTick) >= logIntervalTicks)
        {
            unsigned long stalledForTicks = nowTicks - state->firstStallTick;
            LOG_WARN("Loop guard '%s' tripped: iteration=%lu stalledForTicks=%lu sinceMainLoopTicks=%lu thresholdTicks=%lu",
                     tag,
                     iteration,
                     stalledForTicks,
                     sinceHeartbeatTicks,
                     stallThresholdTicks);
            state->lastLogTick = nowTicks;
        }

        return true;
    }
}

// External references to global variables from Shell.c
extern Boolean Done;  // Main application quit flag

#if defined(OBERIN_FX_RUNTIME_CONTEXT_NO_LEGACY_GLOBALS)
// FX runtime harnesses intentionally avoid full client startup globals.
// Keep drag-overlay logic link-safe by falling back to neutral destination state.
static int DragSort_GetCurrentDestinationRank(void)
{
    return 0;
}

static int DragSort_GetCurrentDestinationGapLine(void)
{
    return 0;
}
#else
extern int currentDragDest;
extern int currentDragDestGapLine;

static int DragSort_GetCurrentDestinationRank(void)
{
    return currentDragDest;
}

static int DragSort_GetCurrentDestinationGapLine(void)
{
    return currentDragDestGapLine;
}
#endif

// External function references
extern int tb_GetWindowMatch(WindowPtr wp);
extern void gr_CloseFloatingWindow(int theWindow);
extern void gr_SaveWindowPrefs(void);

// Menu bar configuration
#if defined(__APPLE__)
static constexpr SDL_WindowFlags kOberinWindowFlags = SDL_WINDOW_HIDDEN | SDL_WINDOW_HIGH_PIXEL_DENSITY;
#else
static constexpr SDL_WindowFlags kOberinWindowFlags = SDL_WINDOW_HIDDEN;
#endif

#define MENU_BAR_HEIGHT 24  // Match ImGui's actual menu bar height (measured at runtime)
#define VIRTUAL_WINDOW_CLOSEBOX_SIZE 18
#define VIRTUAL_WINDOW_CLOSEBOX_LEFT_OFFSET 1

// Note: Text state is now stored per-graphics-port in POMME (authentic Mac Classic behavior)
// No global text state needed - each port maintains its own txFont/txSize/txFace/txMode

// Font Cache System - prevents repeated font loading
#define MAX_CACHED_FONTS 16
typedef struct {
    short fontID;
    short fontSize;
    short fontFace;
    TTF_Font* font;
    bool inUse;
} FontCacheEntry;

static FontCacheEntry gFontCache[MAX_CACHED_FONTS] = {0};
static int gFontCacheCount = 0;


// Forward declarations for font cache functions
static TTF_Font* FindCachedFont(short fontID, short fontSize, short fontFace);
static void CacheFont(short fontID, short fontSize, short fontFace, TTF_Font* font);
static void LogRendererBackend(const char* label, SDL_Renderer* renderer);
static int FindWindowIndex(GWorldPtr gworld);

// Forward declarations for font loading functions
static const char* const* GetFontBasePaths(void);
static int BuildFontFileNameCandidates(short fontID, const char** fontFileNames, int maxNames);
static const char* FindFontPath(short fontID, char* pathBuffer, size_t bufferSize);
TTF_Font* LoadMacClassicFont(short fontID, int pointSize);

// Region coalescing system for QDFlushPortBuffer optimization (mimics Mac OS X Carbon)
static struct {
    GWorldPtr queuedPort;
    Rect queuedRegions[8];  // Multiple pending regions per port
    int regionCount;
    Uint64 queueStartTime;
} flushQueue = {0};

// Forward declaration
static void FlushCoalescedRegions(void);
static bool DragManager_WindowHasTrackingHandler(WindowPtr window);
static bool DragManager_WindowHasReceiveHandler(WindowPtr window);
static void DragManager_InvokeTracking(WindowPtr window, DragTrackingMessage message, DragRef dragRef);
static void DragManager_InvokeReceive(WindowPtr window, DragRef dragRef);
static WindowPtr DragManager_ResolveTrackedWindowAtPoint(Point globalPoint);
static void DragManager_UpdateTrackingAtPoint(Point globalPoint);
static void DragManager_EndActiveSession(bool cancelled);
static Point DragManager_GetCurrentGlobalMousePoint(void);
static void DragManager_HandleSDLEvent(const SDL_Event* sdlEvent);


// Window mapping system - associate POMME GWorlds with SDL windows
//
// ARCHITECTURE EXPLANATION:
// Each Oberin window needs TWO objects to work properly:
//
// 1. GWorldPtr (POMME) - Mac Classic graphics compatibility
//    - Provides portRect field that Mac code accesses directly (Dialog->portRect.top)
//    - Used for SetPortWindowPort, CopyBits, DrawPicture, text rendering
//    - What Mac Classic code expects to receive from window creation functions
//    - Has POMME graphics context for Mac Classic API calls
//
// 2. SDL_Window* (Modern) - Platform window management
//    - Actual window that appears on screen and receives events
//    - Used for SDL_ShowWindow, SDL_SetWindowPosition, SDL_SetWindowSize
//    - Receives mouse clicks, keyboard input, close button events
//    - Platform-native window decorations (title bar, close button)
//
// RETURN VALUE PATTERN:
// - Window creation functions (GetNewCWindow, NewCWindow) return GWorldPtr as WindowPtr
// - Mac Classic code works with the GWorldPtr for graphics operations
// - Our window management functions find the corresponding SDL_Window for platform operations
//
// WHY NOT RETURN SDL_Window*:
// - Mac Classic code expects WindowPtr to have portRect field and work with POMME
// - SDL_Window* is implementation detail, not part of Mac Classic API
// - SetPortWindowPort(windowPtr) must work with POMME graphics system
//
#define MAX_WINDOWS 30  // Increased for Oberin's many floating UI windows
static struct {
    GWorldPtr gworld;              // Mac Classic graphics context
    SDL_Window* sdlWindow;         // Platform window
    bool hasMenuBar;               // Show menu bar
    WindowClass windowClass;       // Window type (kDocumentWindowClass, kFloatingWindowClass, etc.)
    short windowAttributes;        // Carbon-style window attribute bits
    char title[256];               // Window title used for chrome/caption rendering
    DragTrackingHandlerUPP dragTrackingHandler;
    void* dragTrackingRefCon;
    DragReceiveHandlerUPP dragReceiveHandler;
    void* dragReceiveRefCon;
    
    // Clean renderer resources (all windows use renderers)
    SDL_Renderer* renderer;        // Window renderer (always present)
    SDL_Surface* pommeSurface;     // Independent surface for POMME rendering
    SDL_Texture* surfaceTexture;   // Cached GPU texture for pommeSurface content
    int surfaceTextureWidth;
    int surfaceTextureHeight;
    bool surfaceTextureDirty;
    ImGuiContext* imguiContext;    // ImGui context (menu windows only)
    
    // Simple state tracking
    bool initialized;              // Window setup complete
} windowMap[MAX_WINDOWS];
static int windowCount = 0;

// Window z-order tracking (front to back order)
// windowZOrder[0] = frontmost window, windowZOrder[windowCount-1] = backmost window
static int windowZOrder[MAX_WINDOWS];  // Indices into windowMap array


// Mac Classic Menu System Implementation
// Storage for menu data structures that Mac Classic APIs return
typedef struct MacMenuItemData {
    char text[256];              // Item text
    char shortcut;               // Keyboard shortcut character (0 = none)
    Boolean enabled;             // Current enable/disable state
    Boolean checked;             // Current checkmark state
    Boolean isSubmenu;           // Has submenu
    short submenuID;             // Submenu reference
} MacMenuItemData;

typedef struct MacMenuData {
    short menuID;                    // MENU resource ID (128-135)
    char title[256];                 // Menu title
    int itemCount;                   // Number of items
    uint32_t enableFlags;            // Original enable flags from resource
    MacMenuItemData items[32];       // Menu items (max 32 per menu)
    Boolean isSubmenu;               // True if this menu is referenced as a submenu by another menu
} MacMenuData;

#define kMaxLoadedMenus 16
#define kMaxMenuBarMenus 8

// Global menu storage keeps room for inserted menu-bar menus plus runtime-only
// hierarchical submenus such as Options -> Chat/Speech Font.
static MacMenuData gMenuData[kMaxLoadedMenus];
static int gMenuCount = 0;

// Menu bar storage (tracks which menus are inserted and their order)
static MenuHandle gMenuBar[kMaxMenuBarMenus];
static short gMenuBarIDs[kMaxMenuBarMenus];
static int gMenuBarCount = 0;        // Number of menus in menu bar
static short gHilitedMenuID = 0;     // Active HiliteMenu() menu ID (0 = none)

// (Dear ImGui context management moved to per-window storage)

// Menu selection storage (for MenuSelect() to return)
static short gLastMenuSelection = 0;     // Menu ID of last selection (high 16 bits)
static short gLastItemSelection = 0;     // Item number of last selection (low 16 bits)
static short gLastMenuItemID = 0;        // Alias for gLastItemSelection (for compatibility)
static bool gHasMenuSelection = false;   // True if there's a pending selection

// State management for traditional Mac Classic event flow
static bool gSimulateMenuBarClick = false;  // True if next FindWindow() should return inMenuBar
static Point gOriginalMenuClickPoint = {0, 0};  // Preserve original click coordinates

// ImGui mouse capture state (prevents gameplay input during UI interaction)
static bool gImGuiMouseCaptured = false;
static bool gImGuiMenuInteractionActive = false;
static int gMenuBarRedrawBatchDepth = 0;
static bool gMenuBarRedrawPending = false;

// Left-button tracking for Button()/tb_IsButtonDown() polling loops. This is
// updated by an SDL event watch so release transitions are visible even when
// higher-level code is not dequeueing events in that frame.
static bool gTrackedLeftButtonDown = false;
static bool gLeftButtonEventWatchInstalled = false;

#ifndef _SERVERONLY
// Shell-owned runtime dialog state queried by low-level ImGui overlay rendering.
extern TBoolean sh_GetMainWindowDialogImGuiDataForWindow(int targetWindow,
                                                          const char **title,
                                                          const char **message,
                                                          const char **buttonText) __attribute__((weak));
extern void sh_DismissMainWindowDialog(void) __attribute__((weak));
#endif

typedef struct DialogRecord {
    uint32_t magic;
    short dialogID;
    WindowPtr window;
    Boolean disposed;
    Boolean hasCancelButton;
    short defaultButton;
    short cancelButton;
    char title[128];
    char messageText[512];
    char informativeText[512];
    char paramText[4][256];
    char okButtonLabel[32];
    char cancelButtonLabel[32];
    Rect okButtonRect;
    Rect cancelButtonRect;
} DialogRecord;

static const uint32_t kDialogRuntimeMagic = 0x4F425247u;  // 'OBRG'
static DialogRecord* gActiveModalDialog = NULL;
static char gDialogParamText[4][256] = {{0}};

typedef struct CCRsrRecord {
    short cursorID; // Original Oberin 'crsr' resource ID (e.g., 138/139/140/228).
    SDL_SystemCursor systemCursorID;
    SDL_Cursor* sdlCursor;
    bool usesSystemCursorFallback;
} CCRsrRecord;

typedef struct OberinPixPatRecord {
    short patternID;
    uint8_t rows[8];
} OberinPixPatRecord;

static short gCurrentColorCursorID = 0;
static SDL_Cursor* gCurrentColorSDLCursor = NULL;
static short gCursorGeneralResRefNum = -1;
static short gCursorClientResRefNum = -1;
static bool gCursorResourceProbeAttempted = false;

struct OpaqueDragRef {
    uint32_t dragId;
    bool deferredDispose;
    bool hasImage;
    PixMapHandle imagePixMap;
    RgnHandle imageRgn;
    Point imageOffset;
    DragImageFlags imageFlags;
};
typedef struct OpaqueDragRef OpaqueDragRef;

typedef struct DragSessionState {
    bool active;
    DragRef dragRef;
    WindowPtr sourceWindow;
    WindowPtr hoverWindow;
    Point startGlobalPoint;
    Point currentGlobalPoint;
} DragSessionState;

static uint32_t gNextDragId = 1;
static DragSessionState gDragSession = {false, NULL, NULL, NULL, {0, 0}, {0, 0}};


typedef struct {
    SDL_Texture* texture;
    SDL_Renderer* renderer;
    int width;
    int height;
} MenuBarAppIconCache;

static MenuBarAppIconCache gMenuBarAppIconCache = {NULL, NULL, 0, 0};

static void InvalidateMenuBarAppIconCacheForRenderer(SDL_Renderer* renderer)
{
    if (!renderer) {
        return;
    }
    if (gMenuBarAppIconCache.texture && gMenuBarAppIconCache.renderer == renderer) {
        SDL_DestroyTexture(gMenuBarAppIconCache.texture);
        gMenuBarAppIconCache.texture = NULL;
        gMenuBarAppIconCache.renderer = NULL;
        gMenuBarAppIconCache.width = 0;
        gMenuBarAppIconCache.height = 0;
    }
}

static SDL_Texture* GetMenuBarAppIconTexture(SDL_Renderer* renderer, int* outWidth, int* outHeight)
{
    if (outWidth) {
        *outWidth = 0;
    }
    if (outHeight) {
        *outHeight = 0;
    }
    if (!renderer) {
        return NULL;
    }

    if (gMenuBarAppIconCache.texture && gMenuBarAppIconCache.renderer == renderer) {
        if (outWidth) {
            *outWidth = gMenuBarAppIconCache.width;
        }
        if (outHeight) {
            *outHeight = gMenuBarAppIconCache.height;
        }
        return gMenuBarAppIconCache.texture;
    }

    if (gMenuBarAppIconCache.texture) {
        SDL_DestroyTexture(gMenuBarAppIconCache.texture);
        gMenuBarAppIconCache.texture = NULL;
    }
    gMenuBarAppIconCache.renderer = NULL;
    gMenuBarAppIconCache.width = 0;
    gMenuBarAppIconCache.height = 0;

    int iconWidth = 0;
    int iconHeight = 0;
    int iconChannels = 0;
    unsigned char* iconPixels = stbi_load_from_memory(
        (const stbi_uc*)kOberinMenuIconPngData,
        (int)kOberinMenuIconPngDataLen,
        &iconWidth,
        &iconHeight,
        &iconChannels,
        4);
    if (!iconPixels || iconWidth <= 0 || iconHeight <= 0) {
        if (iconPixels) {
            stbi_image_free(iconPixels);
        }
        return NULL;
    }

    SDL_Surface* iconSurface = SDL_CreateSurface(iconWidth, iconHeight, SDL_PIXELFORMAT_RGBA32);
    if (!iconSurface) {
        stbi_image_free(iconPixels);
        return NULL;
    }

    const size_t sourceRowBytes = (size_t)iconWidth * 4u;
    for (int row = 0; row < iconHeight; row++) {
        const unsigned char* sourceRow = iconPixels + ((size_t)row * sourceRowBytes);
        unsigned char* destRow = (unsigned char*)iconSurface->pixels + ((size_t)row * (size_t)iconSurface->pitch);
        memcpy(destRow, sourceRow, sourceRowBytes);
    }
    stbi_image_free(iconPixels);

    SDL_Texture* iconTexture = SDL_CreateTextureFromSurface(renderer, iconSurface);
    SDL_DestroySurface(iconSurface);
    if (!iconTexture) {
        return NULL;
    }

    SDL_SetTextureScaleMode(iconTexture, SDL_SCALEMODE_LINEAR);
    gMenuBarAppIconCache.texture = iconTexture;
    gMenuBarAppIconCache.renderer = renderer;
    gMenuBarAppIconCache.width = iconWidth;
    gMenuBarAppIconCache.height = iconHeight;

    if (outWidth) {
        *outWidth = iconWidth;
    }
    if (outHeight) {
        *outHeight = iconHeight;
    }
    return iconTexture;
}

static void LogRendererBackend(const char* label, SDL_Renderer* renderer)
{
    const char* resolvedLabel = label ? label : "Renderer";
    if (!renderer)
    {
        printf("%s: renderer unavailable\n", resolvedLabel);
        return;
    }

    const char* backend = SDL_GetRendererName(renderer);
    if (backend && backend[0] != '\0')
    {
        printf("%s: SDL renderer backend '%s'\n", resolvedLabel, backend);
    }
    else
    {
        printf("%s: SDL renderer backend unknown\n", resolvedLabel);
    }
}

static void QueueMenuBarRedraw(void);
void BeginMenuBarRedrawBatch(void);
void EndMenuBarRedrawBatch(void);

// UI_IsMouseCaptured: Check if ImGui UI is currently capturing mouse input
//
// This function allows gameplay code to check if ImGui (menus, dialogs, etc.) is
// currently using the mouse, so it can suppress gameplay mouse handling to prevent
// menu clicks from triggering player movement or other game actions.
//
// Return Value:
//   bool - true if UI is capturing mouse, false if mouse is available for gameplay
//
bool UI_IsMouseCaptured(void)
{
    return gImGuiMouseCaptured || gImGuiMenuInteractionActive;
}

// MENU resource hex data
// NOTE: We hardcode this data directly instead of reading from RSRC files for simplicity.
// This avoids the complexity of RSRC file parsing and resource fork management.
// The hex data is extracted from OberinClient.json and OberinServer.json for reliable access.
static const char* GetMenuResourceHex(short resourceID) {
    // Both client and server use identical MENU resource data
    // No conditional compilation needed since menus are the same
    switch (resourceID) {
        case 128: return "00800000000000000000FFFFFFFF01140F41626F7574204F626572696E2E2E2E00000000012D0000000000";  // Apple menu
        case 129: return "00810000000000000000FFFFFFFB0446696C6505436C6F736500570000012D00000000074C6F67204F66660000000000";  // File menu
        case 130: return "00820000000000000000FFFFFFE10445646974034375740058000004436F7079004300000550617374650056000005436C6561720000000000";  // Edit menu
        case 131: return "00830000000000000000FFFFFFFF06416374696F6E064765742E2E2E004700000747657420416C6C00410000064275792E2E2E004200000753656C6C2E2E2E005300000B4964656E746966792E2E2E004400000843686573732E2E2E00000000095265706169722E2E2E005200000854726164652E2E2E0055000000";  // Action menu
        case 132: return "00840000000000000000FFFFFFFF045669657709496E76656E746F72790049000006536B696C6C73004B0000034D6170004D000006537461747300005400000854657874204C6F67004C00000843616C656E6461720043000009436861726163746572004800000C42616E6B204163636F756E74004E0000055061727479005000000450657473004500000B4865616C74682042617273004A000000";  // View menu
        case 133: return "00850000000000000000FFFFFFFF074F7074696F6E7305536F756E64001B8600054D75736963001B87000D50617468204D6F76656D656E7400000000084C6F672054657874000000000E4B657970616420436F6E74726F6C0000000016436C6561722054657874204261636B67726F756E647300000000174261636B67726F756E64204E6F74696669636174696F6E000000000E436F6C6F72204F776E204E616D6500000000124F6E2D53637265656E20466565646261636B0000000007486F746B6579730000000000";  // Options menu
        case 134: return "00860000000000000000FFFFFFFF05536F756E640730202D204F6666000000000731202D204C6F77000000000132000000000133000000000134000000000135000000000136000000000837202D20486967680000000000";  // Sound submenu
        case 135: return "00870000000000000000FFFFFFFF054D757369630730202D204F6666000000000731202D204C6F77000000000132000000000133000000000134000000000135000000000136000000000837202D20486967680000000000";  // Music submenu
        default: return NULL;
    }
}

// Build left-aligned label and right-aligned shortcut text for ImGui::MenuItem.
// Keep shortcut text ASCII-only (Cmd/Ctrl) to avoid glyph fallback issues.
static void BuildMenuItemDisplayStrings(
    char* label,
    size_t labelSize,
    char* shortcut,
    size_t shortcutSize,
    const MacMenuItemData* item)
{
    if (!label || labelSize == 0) {
        return;
    }

    label[0] = '\0';
    if (shortcut && shortcutSize > 0) {
        shortcut[0] = '\0';
    }

    if (!item) {
        return;
    }

    snprintf(label, labelSize, "%s", item->text);

    if (!shortcut || shortcutSize == 0 || item->shortcut <= 0x20) {
        return;
    }

    char shortcutKey = item->shortcut;
    if (shortcutKey >= 'a' && shortcutKey <= 'z') {
        shortcutKey = (char)(shortcutKey - ('a' - 'A'));
    }

#ifdef __APPLE__
    snprintf(shortcut, shortcutSize, "Cmd+%c", shortcutKey);
#else
    snprintf(shortcut, shortcutSize, "Ctrl+%c", shortcutKey);
#endif
}

// Simple hex parser for MENU resource data
static unsigned char ParseHexByte(const char* hex, int* pos) {
    char hexPair[3] = {hex[*pos], hex[*pos + 1], 0};
    *pos += 2;
    return (unsigned char)strtol(hexPair, NULL, 16);
}

static short ParseHexShort(const char* hex, int* pos) {
    unsigned char high = ParseHexByte(hex, pos);
    unsigned char low = ParseHexByte(hex, pos);
    return (short)((high << 8) | low);
}

static uint32_t ParseHexLong(const char* hex, int* pos) {
    short high = ParseHexShort(hex, pos);
    short low = ParseHexShort(hex, pos);
    return (uint32_t)((high << 16) | low);
}

static void ShutdownAndDestroyImGuiContext(ImGuiContext* imguiContext)
{
    if (!imguiContext) {
        return;
    }

    ImGuiContext* previousContext = ImGui::GetCurrentContext();
    ImGui::SetCurrentContext(imguiContext);

    ImGuiIO& io = ImGui::GetIO();
    if (io.BackendRendererUserData != NULL) {
        ImGui_ImplSDLRenderer3_Shutdown();
    }
    if (io.BackendPlatformUserData != NULL) {
        ImGui_ImplSDL3_Shutdown();
    }
    ImGui::DestroyContext(imguiContext);

    if (previousContext && previousContext != imguiContext) {
        ImGui::SetCurrentContext(previousContext);
    } else {
        ImGui::SetCurrentContext(NULL);
    }
}

static void ConfigureImGuiContext(ImGuiContext* imguiContext)
{
    if (!imguiContext)
    {
        return;
    }

    ImGuiContext* previousContext = ImGui::GetCurrentContext();
    if (previousContext != imguiContext)
    {
        ImGui::SetCurrentContext(imguiContext);
    }

    // Oberin owns SDL cursor selection for gameplay and classic UI states.
    // Letting the SDL3 ImGui backend update the OS cursor every NewFrame()
    // overrides native directional/target/path cursors back to ImGui's arrow.
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
    // The game saves its own window preferences. ImGui's default relative
    // imgui.ini would modify the signed app's Resources directory on macOS.
    io.IniFilename = nullptr;

    if (previousContext != imguiContext)
    {
        ImGui::SetCurrentContext(previousContext);
    }
}

static void CopyMacStringToCString(ConstStr255Param src, char* dst, size_t dstSize)
{
    if (!dst || dstSize == 0) {
        return;
    }

    dst[0] = '\0';
    if (!src) {
        return;
    }

    const unsigned char lengthByte = (unsigned char)src[0];
    const size_t tailLength = strnlen(src + 1, 255);
    if (lengthByte > 0 && lengthByte < 128 && (size_t)lengthByte <= tailLength) {
        size_t len = (size_t)lengthByte;
        if (len >= dstSize) {
            len = dstSize - 1;
        }
        memcpy(dst, src + 1, len);
        dst[len] = '\0';
        return;
    }

    snprintf(dst, dstSize, "%s", src);
}

static void CopyCStringToMacStr255(const char* src, Str255 dst)
{
    if (!dst) {
        return;
    }

    if (!src) {
        dst[0] = 0;
        return;
    }

    size_t len = strlen(src);
    if (len > 255) {
        len = 255;
    }

    dst[0] = (unsigned char)len;
    if (len > 0) {
        memcpy(&dst[1], src, len);
    }
}

static int FindMenuBarIndexForID(short menuID)
{
    for (int i = 0; i < gMenuBarCount; i++) {
        if (gMenuBarIDs[i] == menuID) {
            return i;
        }
    }
    return -1;
}

// Helper function to find SDL window for a GWorldPtr
// Given a Mac Classic window (GWorldPtr), find the corresponding platform window (SDL_Window*)
// This enables our window management functions to operate on the platform window
// while Mac Classic code continues to work with the POMME graphics context
static SDL_Window* FindSDLWindow(GWorldPtr gworld) {
    for (int i = 0; i < windowCount; i++) {
        if (windowMap[i].gworld == gworld) {
            return windowMap[i].sdlWindow;  // Return platform window for SDL operations
        }
    }
    return NULL;  // GWorldPtr not associated with any window in our tracking system
}

// Public wrapper for FindSDLWindow (for use in other files like Splash.c)
SDL_Window* GetSDLWindowForGWorld(GWorldPtr gworld) {
    return FindSDLWindow(gworld);
}

// Helper function to check if a GWorld has a menu bar
static bool WindowHasMenuBar(GWorldPtr gworld) {
    for (int i = 0; i < windowCount; i++) {
        if (windowMap[i].gworld == gworld) {
            return windowMap[i].hasMenuBar;
        }
    }
    return false;  // Not found or no menu bar
}

// Helper function to check if an SDL window has a menu bar
static bool SDLWindowHasMenuBar(SDL_Window* sdlWindow) {
    for (int i = 0; i < windowCount; i++) {
        if (windowMap[i].sdlWindow == sdlWindow) {
            return windowMap[i].hasMenuBar;
        }
    }
    return false;  // Not found or no menu bar
}

// Window z-order management
static void BringWindowToFront(GWorldPtr gworld) {
    // Find this window's index in windowMap
    int windowIndex = -1;
    for (int i = 0; i < windowCount; i++) {
        if (windowMap[i].gworld == gworld) {
            windowIndex = i;
            break;
        }
    }
    
    if (windowIndex == -1) {
        printf("BringWindowToFront: Window not found\n");
        return;
    }
    
    // Don't call SDL_RaiseWindow here - causes EXC_BAD_ACCESS crashes
    // SDL manages window z-order automatically, we just track it for FindWindow
    
    // Remove this window from current z-order position
    int oldZPos = -1;
    for (int i = 0; i < windowCount; i++) {
        if (windowZOrder[i] == windowIndex) {
            oldZPos = i;
            break;
        }
    }
    
    if (oldZPos == -1) {
        // Window not in z-order yet - add it to front (first time shown)
        // Shift all existing windows back
        for (int i = windowCount - 1; i > 0; i--) {
            windowZOrder[i] = windowZOrder[i - 1];
        }
        windowZOrder[0] = windowIndex;
        printf("BringWindowToFront: Added new window %d to front of z-order\n", windowIndex);
        return;
    }
    
    // Shift all windows behind this one forward in z-order
    for (int i = oldZPos; i > 0; i--) {
        windowZOrder[i] = windowZOrder[i - 1];
    }
    
    // Place this window at front (index 0)
    windowZOrder[0] = windowIndex;
    
    printf("BringWindowToFront: Moved window %d to front\n", windowIndex);
}

// Menu bar aware local coordinate function
// Returns local coordinates relative to current port's drawing area (Mac Classic behavior)
static void GetWindowGlobalOriginForInput(SDL_Window* sdlWindow, int* outX, int* outY);

void GetMouseWithMenuBarCorrection(Point* mouseLoc) {
    if (!mouseLoc) {
        return;
    }

    // Always start from global coordinates so mouse mapping does not depend on
    // whichever SDL window currently has focus.
    float localX = 0.0f;
    float localY = 0.0f;
    SDL_GetMouseState(&localX, &localY);

    int globalX = (int)localX;
    int globalY = (int)localY;
    SDL_Window* focusWindow = SDL_GetMouseFocus();
    if (focusWindow) {
        int focusWindowX = 0;
        int focusWindowY = 0;
        GetWindowGlobalOriginForInput(focusWindow, &focusWindowX, &focusWindowY);
        globalX += focusWindowX;
        globalY += focusWindowY;
    }

    mouseLoc->h = globalX;
    mouseLoc->v = globalY;

    // Get current graphics port from POMME.
    CGrafPtr currentPort;
    GDHandle device;
    GetGWorld(&currentPort, &device);

    if (currentPort) {

        // Convert global coordinates into the current port's local coordinates.
        SDL_Window* window = FindSDLWindow((GWorldPtr)currentPort);
        if (window) {
            int windowX = 0;
            int windowY = 0;
            GetWindowGlobalOriginForInput(window, &windowX, &windowY);
            mouseLoc->h = globalX - windowX;
            mouseLoc->v = globalY - windowY;
        }

        // Check if current port's window has a menu bar
        if (WindowHasMenuBar((GWorldPtr)currentPort)) {
            // Adjust coordinates for menu bar offset
            // Application graphics area starts at y=MENU_BAR_HEIGHT, so subtract offset
            if (mouseLoc->v >= MENU_BAR_HEIGHT) {
                mouseLoc->v -= MENU_BAR_HEIGHT;
            }
        }
    }
}

// SyncCurrentPortToMouseWindow: Sets current graphics port to match window mouse is over
// Ensures GetMouse/LocalToGlobal use correct window for coordinate conversion
// Call before operations that need accurate mouse window tracking (like CheckKeys)
void SyncCurrentPortToMouseWindow(void) {
    SDL_Window* mouseWindow = SDL_GetMouseFocus();
    if (mouseWindow) {
        // Find the GWorld for the window mouse is over
        for (int i = 0; i < windowCount; i++) {
            if (windowMap[i].sdlWindow == mouseWindow) {
                SetGWorld(windowMap[i].gworld, NULL);
                break;
            }
        }
    }
}

// Helper function to find window index by GWorld pointer
static int FindWindowIndex(GWorldPtr gworld) {
    for (int i = 0; i < windowCount; i++) {
        if (windowMap[i].gworld == gworld) {
            return i;
        }
    }
    return -1;
}

// Helper function to find window index by SDL window ID
static int FindWindowIndexBySDL(uint32_t windowID) {
    for (int i = 0; i < windowCount; i++) {
        if (SDL_GetWindowID(windowMap[i].sdlWindow) == windowID) {
            return i;
        }
    }
    return -1;
}

static void GetWindowGlobalOriginForInput(SDL_Window* sdlWindow, int* outX, int* outY)
{
    if (!outX || !outY) {
        return;
    }

    *outX = 0;
    *outY = 0;
    if (!sdlWindow) {
        return;
    }


    SDL_GetWindowPosition(sdlWindow, outX, outY);
}

static int FindFrontVisibleWindowIndex(void)
{
    for (int z = 0; z < windowCount; z++) {
        int index = windowZOrder[z];
        if (index < 0 || index >= windowCount || !windowMap[index].initialized) {
            continue;
        }
        SDL_Window* sdlWindow = windowMap[index].sdlWindow;
        if (sdlWindow && !(SDL_GetWindowFlags(sdlWindow) & SDL_WINDOW_HIDDEN)) {
            return index;
        }
    }
    return -1;
}

static int FindFrontVisibleMenuWindowIndex(void)
{
    for (int z = 0; z < windowCount; z++) {
        int index = windowZOrder[z];
        if (index < 0 || index >= windowCount || !windowMap[index].initialized || !windowMap[index].hasMenuBar) {
            continue;
        }
        SDL_Window* sdlWindow = windowMap[index].sdlWindow;
        if (sdlWindow && !(SDL_GetWindowFlags(sdlWindow) & SDL_WINDOW_HIDDEN)) {
            return index;
        }
    }
    return -1;
}

static bool HasVisibleNonDocumentWindowExcluding(int excludedWindowIndex)
{
    for (int z = 0; z < windowCount; z++) {
        int index = windowZOrder[z];
        if (index < 0 || index >= windowCount || index == excludedWindowIndex || !windowMap[index].initialized) {
            continue;
        }

        if (windowMap[index].hasMenuBar) {
            continue;
        }


        SDL_Window* sdlWindow = windowMap[index].sdlWindow;
        if (sdlWindow && !(SDL_GetWindowFlags(sdlWindow) & SDL_WINDOW_HIDDEN)) {
            return true;
        }
    }

    return false;
}

static void DismissActiveImGuiMenuInteraction(int menuWindowIndex)
{
    if (menuWindowIndex >= 0 &&
        menuWindowIndex < windowCount &&
        windowMap[menuWindowIndex].initialized &&
        windowMap[menuWindowIndex].imguiContext != NULL) {
        ImGui::SetCurrentContext(windowMap[menuWindowIndex].imguiContext);
        ImGui::ClosePopupsOverWindow(NULL, true);
    }

    gImGuiMenuInteractionActive = false;
    gImGuiMouseCaptured = false;
}

static bool GetEventLocalCoordinates(const SDL_Event* sdlEvent, float* outX, float* outY)
{
    if (!sdlEvent || !outX || !outY) {
        return false;
    }

    const SDL_Event* coordinateEvent = sdlEvent;
    SDL_Event convertedEvent;

    SDL_Window* eventWindow = SDL_GetWindowFromEvent(sdlEvent);
    if (eventWindow) {
        int eventWindowIndex = FindWindowIndexBySDL(SDL_GetWindowID(eventWindow));
        bool shouldConvertToRendererCoordinates = (eventWindowIndex >= 0 && windowMap[eventWindowIndex].renderer != NULL);
        if (shouldConvertToRendererCoordinates) {
            convertedEvent = *sdlEvent;
            if (SDL_ConvertEventToRenderCoordinates(windowMap[eventWindowIndex].renderer, &convertedEvent)) {
                coordinateEvent = &convertedEvent;
            }
        }
    }

    switch (coordinateEvent->type) {
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
            *outX = coordinateEvent->button.x;
            *outY = coordinateEvent->button.y;
            return true;
        case SDL_EVENT_MOUSE_MOTION:
            *outX = coordinateEvent->motion.x;
            *outY = coordinateEvent->motion.y;
            return true;
        default:
            return false;
    }
}

static bool IsEventInWindowMenuBarRow(const SDL_Event* sdlEvent, int windowIndex)
{
    if (!sdlEvent || windowIndex < 0 || windowIndex >= windowCount) {
        return false;
    }
    if (!windowMap[windowIndex].initialized || !windowMap[windowIndex].hasMenuBar) {
        return false;
    }

    float localX = 0.0f;
    float localY = 0.0f;
    if (!GetEventLocalCoordinates(sdlEvent, &localX, &localY)) {
        return false;
    }
    (void)localX;

    return localY >= 0.0f && localY < (float)MENU_BAR_HEIGHT;
}


static int FindWindowIndexForEventWindow(SDL_Window* eventWindow, const SDL_Event* sdlEvent)
{
    if (!eventWindow) {
        return -1;
    }


    return FindWindowIndexBySDL(SDL_GetWindowID(eventWindow));
}


static SDL_Texture* EnsureWindowSurfaceTexture(
    SDL_Renderer* renderer,
    SDL_Surface* surface,
    SDL_Texture** textureSlot,
    int* textureWidthSlot,
    int* textureHeightSlot,
    bool* textureDirtySlot,
    const char* debugLabel)
{
    if (!renderer || !surface || !textureSlot || !textureWidthSlot || !textureHeightSlot || !textureDirtySlot) {
        return NULL;
    }

    const int requiredWidth = surface->w;
    const int requiredHeight = surface->h;
    if (requiredWidth <= 0 || requiredHeight <= 0) {
        return NULL;
    }

    SDL_Texture* texture = *textureSlot;
    const bool requiresRecreate =
        (texture == NULL) ||
        (*textureWidthSlot != requiredWidth) ||
        (*textureHeightSlot != requiredHeight);
    if (requiresRecreate) {
        if (texture) {
            SDL_DestroyTexture(texture);
            texture = NULL;
        }

        texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING,
                                    requiredWidth, requiredHeight);
        if (!texture) {
            printf("%s: Failed to create texture (%dx%d): %s\n",
                   debugLabel, requiredWidth, requiredHeight, SDL_GetError());
            *textureSlot = NULL;
            *textureWidthSlot = 0;
            *textureHeightSlot = 0;
            return NULL;
        }

        SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST);
        *textureSlot = texture;
        *textureWidthSlot = requiredWidth;
        *textureHeightSlot = requiredHeight;
        *textureDirtySlot = true;
    }

    if (*textureDirtySlot) {
        if (!SDL_UpdateTexture(texture, NULL, surface->pixels, surface->pitch)) {
            printf("%s: Failed to upload texture data: %s\n", debugLabel, SDL_GetError());
            SDL_DestroyTexture(texture);
            *textureSlot = NULL;
            *textureWidthSlot = 0;
            *textureHeightSlot = 0;
            return NULL;
        }
        *textureDirtySlot = false;
    }

    return texture;
}

static void MarkWindowSurfaceDirty(int windowIndex)
{
    if (windowIndex < 0 || windowIndex >= windowCount)
        return;

    windowMap[windowIndex].surfaceTextureDirty = true;
}

// Pre-create renderer-side caches so first visible window frame avoids synchronous
// texture allocation/upload work during intro transitions.
static void PrewarmWindowRenderCaches(int windowIndex)
{
    if (windowIndex < 0 || windowIndex >= windowCount || !windowMap[windowIndex].initialized) {
        return;
    }

    SDL_Renderer* renderer = windowMap[windowIndex].renderer;
    SDL_Surface* surface = windowMap[windowIndex].pommeSurface;
    if (!renderer || !surface) {
        return;
    }

    {
        (void)EnsureWindowSurfaceTexture(
            renderer,
            surface,
            &windowMap[windowIndex].surfaceTexture,
            &windowMap[windowIndex].surfaceTextureWidth,
            &windowMap[windowIndex].surfaceTextureHeight,
            &windowMap[windowIndex].surfaceTextureDirty,
            "PrewarmWindowRenderCaches");
    }

}

// Copy pixel data from graphics buffer to independent surface
static void CopyPixelDataToSurface(int windowIndex, GWorldPtr gworld, const Rect* updateRect) {
    if (windowIndex < 0 || windowIndex >= windowCount) return;
    
    // Get pixel data from graphics buffer
    PixMapHandle pixMapHandle = GetGWorldPixMap(gworld);
    if (!pixMapHandle || !*pixMapHandle) return;
    
    PixMapPtr pixMap = *pixMapHandle;
    Ptr pixelData = GetPixBaseAddr(pixMapHandle);
    if (!pixelData) return;
    
    int gwWidth = pixMap->bounds.right - pixMap->bounds.left;
    int gwHeight = pixMap->bounds.bottom - pixMap->bounds.top;
    
    SDL_Surface* surface = windowMap[windowIndex].pommeSurface;
    if (!surface) return;
    
    // Debug: Check for dimension mismatch
    if (gwWidth != surface->w || gwHeight != surface->h) {
        printf("WARNING: GWorld size (%dx%d) != Surface size (%dx%d) for window %d\n",
               gwWidth, gwHeight, surface->w, surface->h, windowIndex);
    }
    
    int maxCopyWidth = (gwWidth < surface->w) ? gwWidth : surface->w;
    int maxCopyHeight = (gwHeight < surface->h) ? gwHeight : surface->h;
    if (maxCopyWidth <= 0 || maxCopyHeight <= 0) {
        return;
    }

    bool copiedPixels = false;
    if (updateRect) {
        // Partial update - clamp to valid source/destination bounds instead of dropping
        // the entire update when damage regions include slight edge overrun.
        int rectLeft = updateRect->left;
        int rectTop = updateRect->top;
        int rectRight = updateRect->right;
        int rectBottom = updateRect->bottom;

        if (rectLeft < 0) {
            rectLeft = 0;
        }
        if (rectTop < 0) {
            rectTop = 0;
        }
        if (rectRight > maxCopyWidth) {
            rectRight = maxCopyWidth;
        }
        if (rectBottom > maxCopyHeight) {
            rectBottom = maxCopyHeight;
        }

        int rectWidth = rectRight - rectLeft;
        int rectHeight = rectBottom - rectTop;
        if (rectWidth <= 0 || rectHeight <= 0) {
            return;
        }

        // Copy rectangle row by row
        uint32_t* srcPixels = (uint32_t*)pixelData;
        uint32_t* dstPixels = (uint32_t*)surface->pixels;
        int surfacePitch = surface->pitch / 4;  // Convert bytes to pixels

        for (int y = 0; y < rectHeight; y++) {
            uint32_t* srcRow = srcPixels + (rectTop + y) * gwWidth + rectLeft;
            uint32_t* dstRow = dstPixels + (rectTop + y) * surfacePitch + rectLeft;
            memcpy(dstRow, srcRow, rectWidth * 4);
        }
        copiedPixels = true;
    } else {
        // Full update - copy entire buffer respecting surface pitch and size limits
        uint32_t* srcPixels = (uint32_t*)pixelData;
        uint32_t* dstPixels = (uint32_t*)surface->pixels;
        int surfacePitch = surface->pitch / 4;

        for (int y = 0; y < maxCopyHeight; y++) {
            uint32_t* srcRow = srcPixels + y * gwWidth;
            uint32_t* dstRow = dstPixels + y * surfacePitch;
            memcpy(dstRow, srcRow, maxCopyWidth * 4);
        }
        copiedPixels = true;
    }

    if (copiedPixels) {
        MarkWindowSurfaceDirty(windowIndex);
    }
}

static const char* ResolveMenuBarTitle(const MacMenuData* menuData)
{
    if (!menuData) {
        return "";
    }

    if (menuData->menuID != 128) {
        return menuData->title;
    }

    // Preserve classic Apple menu glyph fallback when title data is empty/legacy encoded.
    if ((strlen(menuData->title) == 1 && (unsigned char)menuData->title[0] == 0x14) ||
        strlen(menuData->title) == 0) {
        return "\xEF\xA3\xBF";
    }

    return menuData->title;
}

static bool MenuSupportsCheckmarks(short menuID)
{
    switch (menuID) {
        case 128: // Apple
        case 132: // View
        case 133: // Options
        case 134: // Sound submenu
        case 135: // Music submenu
        case 230: // Chat/Speech Font submenu
            return true;
        default:
            return false;
    }
}


static bool RenderMainWindowDialogOverlayForWindow(int windowIndex, SDL_Renderer* renderer)
{
    if (windowIndex < 0 || windowIndex >= windowCount || !windowMap[windowIndex].initialized ||
        !windowMap[windowIndex].imguiContext || !renderer) {
        return false;
    }

#ifdef _SERVERONLY
    return false;
#else
    const int targetWindow = tb_GetWindowMatch((WindowPtr)windowMap[windowIndex].gworld);
    const char* dialogTitle = NULL;
    const char* dialogMessage = NULL;
    const char* dialogButton = NULL;
    if (!sh_GetMainWindowDialogImGuiDataForWindow ||
        !sh_GetMainWindowDialogImGuiDataForWindow(targetWindow, &dialogTitle, &dialogMessage, &dialogButton)) {
        return false;
    }

    int renderOriginX = 0;
    int renderOriginY = 0;
    int renderWidth = 0;
    int renderHeight = 0;
    {
        SDL_GetWindowSize(windowMap[windowIndex].sdlWindow, &renderWidth, &renderHeight);
    }

    if (renderWidth <= 0 || renderHeight <= 0) {
        return false;
    }

    if (!dialogTitle || dialogTitle[0] == '\0') {
        dialogTitle = "Notice";
    }
    if (!dialogMessage || dialogMessage[0] == '\0') {
        dialogMessage = "Could not complete request. Please try again.";
    }
    if (!dialogButton || dialogButton[0] == '\0') {
        dialogButton = "Okay";
    }

    ImGui::SetCurrentContext(windowMap[windowIndex].imguiContext);
    ImGui_ImplSDLRenderer3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();

    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.06f, 0.06f, 0.06f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 5.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(8.0f, 8.0f));

    char overlayID[64];
    snprintf(overlayID, sizeof(overlayID), "##oberin_main_dialog_overlay_%d", windowIndex);
    ImGui::SetNextWindowPos(ImVec2((float)renderOriginX, (float)renderOriginY), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2((float)renderWidth, (float)renderHeight), ImGuiCond_Always);
    ImGuiWindowFlags overlayFlags = ImGuiWindowFlags_NoDecoration |
                                    ImGuiWindowFlags_NoBackground |
                                    ImGuiWindowFlags_NoMove |
                                    ImGuiWindowFlags_NoSavedSettings |
                                    ImGuiWindowFlags_NoBringToFrontOnFocus |
                                    ImGuiWindowFlags_NoCollapse |
                                    ImGuiWindowFlags_NoScrollWithMouse |
                                    ImGuiWindowFlags_NoScrollbar;
    bool dismissRequested = false;
    if (ImGui::Begin(overlayID, NULL, overlayFlags)) {
        const float backgroundPadding = 10.0f;
        const float cardPadding = 16.0f;
        const float titleBarHeight = 34.0f;
        const float buttonHeight = 28.0f;
        const float cardMaxWidth = 520.0f;
        const float cardMinWidth = 260.0f;
        const float cardMinHeight = 138.0f;
        float cardWidth = ImClamp((float)renderWidth - (backgroundPadding * 2.0f), cardMinWidth, cardMaxWidth);
        float cardHeight = ImClamp((float)renderHeight - (backgroundPadding * 2.0f), cardMinHeight, 280.0f);
        float cardX = ((float)renderWidth - cardWidth) * 0.5f;
        float cardY = ((float)renderHeight - cardHeight) * 0.5f;

        if (cardX < 6.0f) {
            cardX = 6.0f;
        }
        if (cardY < 6.0f) {
            cardY = 6.0f;
        }

        ImVec2 cardMin((float)renderOriginX + cardX, (float)renderOriginY + cardY);
        ImVec2 cardMax(cardMin.x + cardWidth, cardMin.y + cardHeight);

        ImDrawList* drawList = ImGui::GetWindowDrawList();
        ImVec2 overlayMin((float)renderOriginX, (float)renderOriginY);
        ImVec2 overlayMax((float)(renderOriginX + renderWidth), (float)(renderOriginY + renderHeight));
        drawList->AddRectFilled(overlayMin, overlayMax, IM_COL32(232, 236, 242, 245));
        drawList->AddRectFilled(ImVec2(cardMin.x + 3.0f, cardMin.y + 3.0f),
                                ImVec2(cardMax.x + 3.0f, cardMax.y + 3.0f),
                                IM_COL32(0, 0, 0, 28),
                                8.0f);
        drawList->AddRectFilled(cardMin, cardMax, IM_COL32(255, 255, 255, 255), 8.0f);
        drawList->AddRect(cardMin, cardMax, IM_COL32(28, 28, 28, 255), 8.0f, ImDrawFlags_RoundCornersAll, 1.0f);
        drawList->AddRectFilled(cardMin,
                                ImVec2(cardMax.x, cardMin.y + titleBarHeight),
                                IM_COL32(243, 247, 252, 255),
                                8.0f,
                                ImDrawFlags_RoundCornersTop);
        drawList->AddLine(ImVec2(cardMin.x, cardMin.y + titleBarHeight),
                          ImVec2(cardMax.x, cardMin.y + titleBarHeight),
                          IM_COL32(28, 28, 28, 140),
                          1.0f);

        ImVec2 titleSize = ImGui::CalcTextSize(dialogTitle);
        float titleX = cardX + ((cardWidth - titleSize.x) * 0.5f);
        if (titleX < cardX + cardPadding) {
            titleX = cardX + cardPadding;
        }
        ImGui::SetCursorPos(ImVec2(titleX, cardY + 9.0f));
        ImGui::TextUnformatted(dialogTitle);

        ImGui::SetCursorPos(ImVec2(cardX + cardPadding, cardY + titleBarHeight + 14.0f));
        ImGui::PushTextWrapPos(cardX + cardWidth - cardPadding);
        ImGui::TextUnformatted(dialogMessage);
        ImGui::PopTextWrapPos();

        const float buttonWidth = ImClamp(cardWidth * 0.40f, 120.0f, 190.0f);
        float buttonY = cardY + cardHeight - (buttonHeight + 14.0f);
        if (buttonY < cardY + titleBarHeight + 34.0f) {
            buttonY = cardY + titleBarHeight + 34.0f;
        }

        // Keep a distinct, high-contrast pressed state so hold-to-press feedback is
        // obvious and matches the legacy "highlighted while held" expectation.
        ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.5f);
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.86f, 0.90f, 0.96f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.66f, 0.72f, 0.81f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.05f, 0.05f, 0.05f, 1.0f));
        ImGui::SetCursorPos(ImVec2(cardX + ((cardWidth - buttonWidth) * 0.5f), buttonY));
        if (ImGui::Button(dialogButton, ImVec2(buttonWidth, buttonHeight))) {
            dismissRequested = true;
        }
        if (ImGui::IsItemActive()) {
            ImVec2 buttonMin = ImGui::GetItemRectMin();
            ImVec2 buttonMax = ImGui::GetItemRectMax();
            drawList->AddRect(buttonMin, buttonMax, IM_COL32(8, 8, 8, 255), 5.0f, ImDrawFlags_RoundCornersAll, 2.0f);
        }
        ImGui::PopStyleColor(4);
        ImGui::PopStyleVar();
    }
    ImGui::End();

    ImGui::PopStyleVar(6);
    ImGui::PopStyleColor(3);

    ImGui::Render();
    ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer);

    if (dismissRequested && sh_DismissMainWindowDialog) {
        sh_DismissMainWindowDialog();
    }
    return true;
#endif
}

static bool WindowHasActiveMainWindowDialogOverlay(int windowIndex)
{
    if (windowIndex < 0 || windowIndex >= windowCount || !windowMap[windowIndex].initialized ||
        !windowMap[windowIndex].imguiContext) {
        return false;
    }

#ifdef _SERVERONLY
    return false;
#else
    const int targetWindow = tb_GetWindowMatch((WindowPtr)windowMap[windowIndex].gworld);
    if (!sh_GetMainWindowDialogImGuiDataForWindow) {
        return false;
    }
    return sh_GetMainWindowDialogImGuiDataForWindow(targetWindow, NULL, NULL, NULL);
#endif
}

static void RenderMenuBarOverlayForWindow(int windowIndex, SDL_Renderer* renderer)
{
    if (windowIndex < 0 || windowIndex >= windowCount || !windowMap[windowIndex].initialized ||
        !windowMap[windowIndex].hasMenuBar || !windowMap[windowIndex].imguiContext || !renderer) {
        gImGuiMenuInteractionActive = false;
        return;
    }

    ImGui::SetCurrentContext(windowMap[windowIndex].imguiContext);

    ImGui_ImplSDLRenderer3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();

    bool menuInteractionActive = false;
    if (ImGui::BeginMainMenuBar()) {

        MenuHandle visibleMenus[8];
        const char* visibleMenuRenderLabels[8];
        const char* visibleMenuWidthLabels[8];
        bool visibleMenuUsesAppIcon[8];
        int visibleMenuCount = 0;
        float totalMenuWidth = 0.0f;
        const ImGuiStyle& style = ImGui::GetStyle();
        int appMenuIconWidth = 0;
        int appMenuIconHeight = 0;
        SDL_Texture* appMenuIconTexture = GetMenuBarAppIconTexture(renderer, &appMenuIconWidth, &appMenuIconHeight);
        const bool appMenuIconReady = appMenuIconTexture && appMenuIconWidth > 0 && appMenuIconHeight > 0;
        const char* appMenuRenderLabel = "   ##oberin_app_menu";
        const char* appMenuWidthLabel = "   ";

        for (int i = 0; i < gMenuBarCount; i++) {
            MenuHandle menu = gMenuBar[i];
            if (!menu) {
                continue;
            }

            MacMenuData* menuData = (MacMenuData*)menu;
            if (menuData->isSubmenu || visibleMenuCount >= kMaxMenuBarMenus) {
                continue;
            }

            const char* menuTitle = ResolveMenuBarTitle(menuData);
            const bool useAppIcon = appMenuIconReady && menuData->menuID == 128;
            visibleMenus[visibleMenuCount] = menu;
            visibleMenuRenderLabels[visibleMenuCount] = useAppIcon ? appMenuRenderLabel : menuTitle;
            visibleMenuWidthLabels[visibleMenuCount] = useAppIcon ? appMenuWidthLabel : menuTitle;
            visibleMenuUsesAppIcon[visibleMenuCount] = useAppIcon;

            float menuWidth = ImGui::CalcTextSize(visibleMenuWidthLabels[visibleMenuCount]).x + (style.FramePadding.x * 2.0f);
            if (useAppIcon) {
                float iconHeight = ImGui::GetFrameHeight() - 4.0f;
                if (iconHeight < 8.0f) {
                    iconHeight = 8.0f;
                }
                if (menuWidth < iconHeight + (style.FramePadding.x * 2.0f)) {
                    menuWidth = iconHeight + (style.FramePadding.x * 2.0f);
                }
            }
            if (visibleMenuCount > 0) {
                totalMenuWidth += style.ItemSpacing.x;
            }
            totalMenuWidth += menuWidth;
            visibleMenuCount++;
        }

        const float contentMinX = ImGui::GetWindowContentRegionMin().x;
        const float contentMaxX = ImGui::GetWindowContentRegionMax().x;
        const float availableWidth = contentMaxX - contentMinX;
        const float centeredStartX = contentMinX + ((availableWidth - totalMenuWidth) * 0.5f);
        const float defaultCursorX = ImGui::GetCursorPosX();
        if (centeredStartX > defaultCursorX) {
            ImGui::SetCursorPosX(centeredStartX);
        }

        for (int i = 0; i < visibleMenuCount; i++) {
            MenuHandle menu = visibleMenus[i];
            MacMenuData* menuData = (MacMenuData*)menu;
            const char* menuTitle = visibleMenuRenderLabels[i];
            const bool menuUsesAppIcon = visibleMenuUsesAppIcon[i];
            ImDrawList* const menuBarDrawList = ImGui::GetWindowDrawList();

            const bool menuOpen = ImGui::BeginMenu(menuTitle);
            if (menuUsesAppIcon && appMenuIconTexture && menuBarDrawList) {
                const ImVec2 itemMin = ImGui::GetItemRectMin();
                const ImVec2 itemMax = ImGui::GetItemRectMax();
                const float itemWidth = itemMax.x - itemMin.x;
                const float itemHeight = itemMax.y - itemMin.y;

                float drawHeight = itemHeight - 4.0f;
                if (drawHeight < 1.0f) {
                    drawHeight = 1.0f;
                }

                const float iconAspect = (float)appMenuIconWidth / (float)appMenuIconHeight;
                float drawWidth = drawHeight * iconAspect;
                if (drawWidth > itemWidth - 4.0f) {
                    drawWidth = itemWidth - 4.0f;
                    drawHeight = drawWidth / iconAspect;
                }

                if (drawWidth > 1.0f && drawHeight > 1.0f) {
                    const float drawX = itemMin.x + ((itemWidth - drawWidth) * 0.5f);
                    const float drawY = itemMin.y + ((itemHeight - drawHeight) * 0.5f);
                    // Keep the app icon anchored to the menu bar draw list even while
                    // BeginMenu() has switched current context to the popup window.
                    menuBarDrawList->AddImage(
                        (ImTextureID)appMenuIconTexture,
                        ImVec2(drawX, drawY),
                        ImVec2(drawX + drawWidth, drawY + drawHeight));
                }
            }

            if (menuOpen) {
                menuInteractionActive = true;

                for (int j = 0; j < menuData->itemCount; j++) {
                    MacMenuItemData* item = &menuData->items[j];

                    if (strcmp(item->text, "-") == 0) {
                        ImGui::Separator();
                    } else if (item->isSubmenu && item->submenuID > 0) {
                        if (ImGui::BeginMenu(item->text)) {
                            const bool submenuSupportsCheckmarks = MenuSupportsCheckmarks(item->submenuID);
                            for (int sm = 0; sm < gMenuCount; sm++) {
                                if (gMenuData[sm].menuID == item->submenuID) {
                                    for (int sk = 0; sk < gMenuData[sm].itemCount; sk++) {
                                        MacMenuItemData* subitem = &gMenuData[sm].items[sk];
                                        if (strcmp(subitem->text, "-") == 0) {
                                            ImGui::Separator();
                                        } else {
                                            char sublabel[256];
                                            char subshortcut[32];
                                            BuildMenuItemDisplayStrings(
                                                sublabel,
                                                sizeof(sublabel),
                                                subshortcut,
                                                sizeof(subshortcut),
                                                subitem);

                                            const bool subitemChecked = submenuSupportsCheckmarks && subitem->checked;
                                            if (ImGui::MenuItem(
                                                    sublabel,
                                                    subshortcut[0] ? subshortcut : NULL,
                                                    subitemChecked,
                                                    subitem->enabled)) {
                                                gLastMenuSelection = item->submenuID;
                                                gLastItemSelection = sk + 1;
                                                gLastMenuItemID = sk + 1;
                                                gHasMenuSelection = true;
                                                gSimulateMenuBarClick = true;
                                            }
                                        }
                                    }
                                    break;
                                }
                            }
                            ImGui::EndMenu();
                        }
                    } else {
                        char itemLabel[256];
                        char itemShortcut[32];
                        BuildMenuItemDisplayStrings(
                            itemLabel,
                            sizeof(itemLabel),
                            itemShortcut,
                            sizeof(itemShortcut),
                            item);

                        const bool itemChecked = MenuSupportsCheckmarks(menuData->menuID) && item->checked;
                        if (ImGui::MenuItem(
                                itemLabel,
                                itemShortcut[0] ? itemShortcut : NULL,
                                itemChecked,
                                item->enabled)) {
                            gLastMenuSelection = menuData->menuID;
                            gLastItemSelection = j + 1;
                            gLastMenuItemID = j + 1;
                            gHasMenuSelection = true;
                            gSimulateMenuBarClick = true;
                        }
                    }
                }
                ImGui::EndMenu();
            }
        }
        ImGui::EndMainMenuBar();
    }

    gImGuiMenuInteractionActive = menuInteractionActive;

#ifdef OBERIN_NATIVE_CHARACTER_CREATOR_UI
    ncc_DrawForWindow(tb_GetWindowMatch((WindowPtr)windowMap[windowIndex].gworld), MENU_BAR_HEIGHT);
#endif
    ImGui::Render();
    ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer);
}


static void RenderNativeDragSortOverlayForWindow(
    SDL_Renderer* renderer,
    int windowIndex,
    int logicalWidth,
    int topInset)
{
    if (!renderer || !gDragSession.active)
    {
        return;
    }

    WindowPtr previewWindow = gDragSession.hoverWindow ? gDragSession.hoverWindow : gDragSession.sourceWindow;
    if (!previewWindow)
    {
        return;
    }

    const int previewWindowIndex = FindWindowIndex((GWorldPtr)previewWindow);
    if (previewWindowIndex != windowIndex ||
        windowIndex < 0 || windowIndex >= windowCount ||
        !windowMap[windowIndex].initialized)
    {
        return;
    }

    const int rowLeft = (553 - 547);
    const int rowWidth = logicalWidth - ((553 - 547) + 8);
    if (rowWidth <= 0)
    {
        return;
    }

    int windowGlobalX = 0;
    int windowGlobalY = 0;
    GetWindowGlobalOriginForInput(windowMap[windowIndex].sdlWindow, &windowGlobalX, &windowGlobalY);

    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);

    // Keep the dragged-row affordance visible near the cursor in native window mode.
    {
        const int ghostWidth = 176;
        const int ghostHeight = 16;
        const int ghostX = (gDragSession.currentGlobalPoint.h - windowGlobalX) + 10;
        const int ghostY = (gDragSession.currentGlobalPoint.v - windowGlobalY) + 10;
        SDL_FRect ghostRect = {
            (float)ghostX,
            (float)ghostY,
            (float)ghostWidth,
            (float)ghostHeight
        };
        SDL_FRect ghostInnerLine = {
            (float)(ghostX + 6),
            (float)(ghostY + (ghostHeight / 2)),
            (float)(ghostWidth - 12),
            1.0f
        };

        SDL_SetRenderDrawColor(renderer, 24, 36, 54, 220);
        SDL_RenderFillRect(renderer, &ghostRect);
        SDL_SetRenderDrawColor(renderer, 226, 236, 248, 245);
        SDL_RenderRect(renderer, &ghostRect);
        SDL_SetRenderDrawColor(renderer, 226, 236, 248, 235);
        SDL_RenderFillRect(renderer, &ghostInnerLine);
    }

    int sourceLine = -1;
    if (gDragSession.sourceWindow == previewWindow)
    {
        const int sourceLocalY = gDragSession.startGlobalPoint.v - (windowGlobalY + topInset);
        sourceLine = sourceLocalY;
        sourceLine -= 42;
        sourceLine /= 13;
    }

    if (sourceLine >= 0)
    {
        const int sourceRowTop = topInset + 42 + (sourceLine * 13);
        SDL_FRect sourceFill = {
            (float)rowLeft,
            (float)sourceRowTop,
            (float)rowWidth,
            12.0f
        };
        SDL_SetRenderDrawColor(renderer, 74, 110, 156, 135);
        SDL_RenderFillRect(renderer, &sourceFill);
        SDL_SetRenderDrawColor(renderer, 198, 221, 247, 235);
        SDL_RenderRect(renderer, &sourceFill);
    }

    int destinationGapLine = DragSort_GetCurrentDestinationGapLine();
    const int destinationRank = DragSort_GetCurrentDestinationRank();
    if (destinationGapLine <= 0 && destinationRank > 0)
    {
        destinationGapLine = destinationRank;
    }

    if (destinationGapLine <= 0)
    {
        const int currentLocalY = gDragSession.currentGlobalPoint.v - (windowGlobalY + topInset);
        int lineUnits = currentLocalY - 42;
        int rowLine = 0;
        int rowOffset = 0;
        if (lineUnits > 0)
        {
            rowLine = lineUnits / 13;
            rowOffset = lineUnits % 13;
        }
        destinationGapLine = rowLine;
        if (rowOffset >= 7)
            destinationGapLine++;
    }

    if (destinationGapLine < 0)
    {
        return;
    }

    const int insertionY = topInset + 42 + (destinationGapLine * 13);
    SDL_FRect insertionBand = {
        (float)rowLeft,
        (float)(insertionY - 2),
        (float)rowWidth,
        4.0f
    };
    SDL_FRect insertionCore = {
        (float)rowLeft,
        (float)(insertionY - 1),
        (float)rowWidth,
        2.0f
    };
    SDL_FRect insertionCapLeft = {
        (float)(rowLeft - 3),
        (float)(insertionY - 4),
        3.0f,
        8.0f
    };
    SDL_FRect insertionCapRight = {
        (float)(rowLeft + rowWidth),
        (float)(insertionY - 4),
        3.0f,
        8.0f
    };

    SDL_SetRenderDrawColor(renderer, 160, 214, 160, 190);
    SDL_RenderFillRect(renderer, &insertionBand);
    SDL_SetRenderDrawColor(renderer, 34, 112, 34, 245);
    SDL_RenderFillRect(renderer, &insertionCore);
    SDL_RenderFillRect(renderer, &insertionCapLeft);
    SDL_RenderFillRect(renderer, &insertionCapRight);
}

// Render window content using independent surface + renderer pipeline
static void RenderWindowContent(int windowIndex)
{
    if (windowIndex < 0 || windowIndex >= windowCount || !windowMap[windowIndex].initialized) {
        return;
    }


    SDL_Renderer* renderer = windowMap[windowIndex].renderer;
    SDL_Surface* surface = windowMap[windowIndex].pommeSurface;
    bool hasMenuBar = windowMap[windowIndex].hasMenuBar;
    int logicalWidth = 0;
    int logicalHeight = 0;

    if (!renderer || !surface) {
        printf("ERROR: Missing renderer or surface for window %d\n", windowIndex);
        return;
    }

    SDL_SetRenderDrawColor(renderer, 240, 240, 240, 255);
    SDL_RenderClear(renderer);

    SDL_Texture* texture = EnsureWindowSurfaceTexture(
        renderer,
        surface,
        &windowMap[windowIndex].surfaceTexture,
        &windowMap[windowIndex].surfaceTextureWidth,
        &windowMap[windowIndex].surfaceTextureHeight,
        &windowMap[windowIndex].surfaceTextureDirty,
        "RenderWindowContent");
    if (!texture) {
        return;
    }

    SDL_GetWindowSize(windowMap[windowIndex].sdlWindow, &logicalWidth, &logicalHeight);

    if (logicalWidth <= 0 || logicalHeight <= 0) {
        return;
    }
#if defined(__APPLE__)
    // Coordinates and the game bitmap stay in classic points. Present the
    // nearest-filtered bitmap and the ImGui overlays at the display density.
    const float density = SDL_GetWindowPixelDensity(windowMap[windowIndex].sdlWindow);
    if (density > 0.0f)
        SDL_SetRenderScale(renderer, density, density);
#endif

    int drawWidth = (surface->w < logicalWidth) ? surface->w : logicalWidth;
    int destinationTop = hasMenuBar ? MENU_BAR_HEIGHT : 0;
    int destinationHeightLimit = logicalHeight - destinationTop;
    if (destinationHeightLimit < 0) {
        destinationHeightLimit = 0;
    }
    int drawHeight = (surface->h < destinationHeightLimit) ? surface->h : destinationHeightLimit;

    SDL_FRect srcRect = {0, 0, (float)drawWidth, (float)drawHeight};
    SDL_FRect dstRect = {0, (float)destinationTop, (float)drawWidth, (float)drawHeight};
    SDL_RenderTexture(renderer, texture, &srcRect, &dstRect);

    RenderNativeDragSortOverlayForWindow(renderer, windowIndex, logicalWidth, destinationTop);

    RenderMenuBarOverlayForWindow(windowIndex, renderer);
    RenderMainWindowDialogOverlayForWindow(windowIndex, renderer);
    SDL_RenderPresent(renderer);
}

// Clean function to update SDL window from POMME GWorld using independent surface approach
void UpdateSDLWindowFromGWorld(GWorldPtr gworld, const Rect* dstRect) {
    int windowIndex = FindWindowIndex(gworld);
    if (windowIndex < 0 || !windowMap[windowIndex].initialized) {
        return;
    }
    
    // 1. Copy pixel data to independent surface
    CopyPixelDataToSurface(windowIndex, gworld, dstRect);
    
    // 2. Render surface + ImGui to window
    RenderWindowContent(windowIndex);
}

void UpdateSDLWindowSurfaceFromSourceGWorld(GWorldPtr sourceGWorld,
                                            WindowPtr targetWindow,
                                            const Rect* sourceRect,
                                            const Rect* targetRect)
{
    int windowIndex;
    PixMapHandle sourcePixMapHandle;
    PixMapPtr sourcePixMap;
    Ptr sourcePixelData;
    SDL_Surface* targetSurface;
    int sourceWidth;
    int sourceHeight;
    int targetWidth;
    int targetHeight;
    int sourceLeft;
    int sourceTop;
    int targetLeft;
    int targetTop;
    int copyWidth;
    int copyHeight;
    uint32_t* sourcePixels;
    uint32_t* targetPixels;
    int targetPitchPixels;
    int y;

    if (sourceGWorld == NULL || targetWindow == NULL)
        return;

    windowIndex = FindWindowIndex((GWorldPtr)targetWindow);
    if (windowIndex < 0 || windowIndex >= windowCount || !windowMap[windowIndex].initialized)
        return;

    targetSurface = windowMap[windowIndex].pommeSurface;
    if (targetSurface == NULL)
        return;

    sourcePixMapHandle = GetGWorldPixMap(sourceGWorld);
    if (sourcePixMapHandle == NULL || *sourcePixMapHandle == NULL)
        return;

    sourcePixMap = *sourcePixMapHandle;
    sourcePixelData = GetPixBaseAddr(sourcePixMapHandle);
    if (sourcePixelData == NULL)
        return;

    sourceWidth = sourcePixMap->bounds.right - sourcePixMap->bounds.left;
    sourceHeight = sourcePixMap->bounds.bottom - sourcePixMap->bounds.top;
    targetWidth = targetSurface->w;
    targetHeight = targetSurface->h;
    if (sourceWidth <= 0 || sourceHeight <= 0 || targetWidth <= 0 || targetHeight <= 0)
        return;

    sourceLeft = (sourceRect != NULL) ? sourceRect->left : 0;
    sourceTop = (sourceRect != NULL) ? sourceRect->top : 0;
    targetLeft = (targetRect != NULL) ? targetRect->left : 0;
    targetTop = (targetRect != NULL) ? targetRect->top : 0;

    if (sourceRect != NULL && targetRect != NULL)
    {
        copyWidth = (sourceRect->right - sourceRect->left);
        copyHeight = (sourceRect->bottom - sourceRect->top);
        if ((targetRect->right - targetRect->left) < copyWidth)
            copyWidth = (targetRect->right - targetRect->left);
        if ((targetRect->bottom - targetRect->top) < copyHeight)
            copyHeight = (targetRect->bottom - targetRect->top);
    }
    else if (sourceRect != NULL)
    {
        copyWidth = sourceRect->right - sourceRect->left;
        copyHeight = sourceRect->bottom - sourceRect->top;
    }
    else if (targetRect != NULL)
    {
        copyWidth = targetRect->right - targetRect->left;
        copyHeight = targetRect->bottom - targetRect->top;
    }
    else
    {
        copyWidth = sourceWidth;
        copyHeight = sourceHeight;
    }

    if (sourceLeft < 0)
    {
        targetLeft -= sourceLeft;
        copyWidth += sourceLeft;
        sourceLeft = 0;
    }
    if (sourceTop < 0)
    {
        targetTop -= sourceTop;
        copyHeight += sourceTop;
        sourceTop = 0;
    }
    if (targetLeft < 0)
    {
        sourceLeft -= targetLeft;
        copyWidth += targetLeft;
        targetLeft = 0;
    }
    if (targetTop < 0)
    {
        sourceTop -= targetTop;
        copyHeight += targetTop;
        targetTop = 0;
    }

    if ((sourceLeft + copyWidth) > sourceWidth)
        copyWidth = sourceWidth - sourceLeft;
    if ((sourceTop + copyHeight) > sourceHeight)
        copyHeight = sourceHeight - sourceTop;
    if ((targetLeft + copyWidth) > targetWidth)
        copyWidth = targetWidth - targetLeft;
    if ((targetTop + copyHeight) > targetHeight)
        copyHeight = targetHeight - targetTop;

    if (copyWidth <= 0 || copyHeight <= 0)
        return;

    sourcePixels = (uint32_t*)sourcePixelData;
    targetPixels = (uint32_t*)targetSurface->pixels;
    targetPitchPixels = targetSurface->pitch / 4;

    for (y = 0; y < copyHeight; y++)
    {
        uint32_t* sourceRow = sourcePixels + ((sourceTop + y) * sourceWidth) + sourceLeft;
        uint32_t* targetRow = targetPixels + ((targetTop + y) * targetPitchPixels) + targetLeft;
        memcpy(targetRow, sourceRow, (size_t)copyWidth * sizeof(uint32_t));
    }

    MarkWindowSurfaceDirty(windowIndex);


    RenderWindowContent(windowIndex);
}


// Proper POMME rendering function - uses POMME's built-in damage tracking system
// 
// This function implements the authentic Mac Classic graphics update approach:
// 1. Check each window's POMME GWorld for damage using IsPortDamaged()
// 2. If damaged, get the specific region that needs updating via GetPortDamageRegion()
// 3. Copy only the damaged region to SDL for efficient rendering
// 4. Clear the damage state with ClearPortDamage()
//
// This approach is much more efficient than manual SDL updates after every drawing operation,
// and follows the intended POMME design pattern for graphics updates.
//
void RenderDamagedPommeWindows(void) {
    // Check each window to see if its POMME GWorld has damage
    for (int i = 0; i < windowCount; i++) {
        GWorldPtr gworld = windowMap[i].gworld;
        SDL_Window* sdlWindow = windowMap[i].sdlWindow;
        
        if (!gworld || !sdlWindow) {
            continue;
        }
        
        // Skip windows that are not currently visible.
        {
            SDL_WindowFlags flags = SDL_GetWindowFlags(sdlWindow);
            if (flags & (SDL_WINDOW_HIDDEN | SDL_WINDOW_MINIMIZED)) {
                continue;
            }
        }
        
        // Set this GWorld as current port to check its damage
        CGrafPtr savedPort;
        GDHandle savedDevice;
        GetGWorld(&savedPort, &savedDevice);
        SetGWorld(gworld, NULL);
        
        // Check if this port has damage
        Boolean isDamaged = IsPortDamaged();
        if (isDamaged) {
            Rect damageRect;
            GetPortDamageRegion(&damageRect);
            
            // Update SDL window with the damaged region.
            {
                UpdateSDLWindowFromGWorld(gworld, &damageRect);
            }
            
            // Clear the damage since we've updated the display
            ClearPortDamage();
        }
        
        // Restore previous port (always, even if no damage)
        SetGWorld(savedPort, savedDevice);
    }

}

// No region recording system needed - tb_CreateRegion handles this directly

/*
WaitMouseMoved

https://www.ioi-xd.net/os9docs/Drag_8h.html#a5c85af739803eddd2605780879cc162f

Potential implementation:
#include <MacTypes.h>
#include <QuickDraw.h>
#include <Events.h>

Boolean WaitMouseMoved(Point startPt) {
    Point currentPt;

    while (StillDown()) {
        GetMouse(&currentPt);
        if (!EqualPt(startPt, currentPt)) {
            return true; // Mouse moved while still down
        }
        Delay(1, NULL); // Optional: yield CPU for ~1/60th second
    }

    // Mouse was released without moving
    return false;
}
*/

// WaitMouseMoved: Monitors mouse movement while button is pressed for drag detection
//
// Mac Classic API Specification:
// Boolean WaitMouseMoved(Point startPt);
//
// Parameters:
//   startPt - Initial mouse position when button was pressed (global coordinates)
//
// Return Value:
//   Boolean - true if mouse moved while button down (drag operation)
//             false if button released without movement (click operation)
//
// Behavior (modernized for non-blocking input flow):
//   - Checks current button/mouse snapshot without entering a wait loop
//   - Returns true only when button is down and the pointer has moved from startPt
//   - Returns false when button is up or pointer has not moved yet
//   - Intended for per-frame polling in interaction state machines
//
// Typical Usage:
//   if (WaitMouseMoved(theEvent->where)) {
//       // Begin drag operation
//       StartDrag(theEvent);
//   } else {
//       // Handle as simple click
//       HandleClick(theEvent);
//   }
//
// Version Compatibility: Mac Classic, Carbon
bool WaitMouseMoved(TPoint startPt)
{
    Point currentPt;

    // Non-blocking modernization: report movement using the current input snapshot.
    // Callers should poll this per frame instead of spinning a nested wait loop.
    if (!Button())
        return false;

    GetMouse(&currentPt);
    return (currentPt.h != startPt.h || currentPt.v != startPt.v);
}

// ShowWindow: Makes specified window visible on screen
//
// Mac Classic API Specification:
// extern pascal void ShowWindow(WindowPtr theWindow);
//
// Parameters:
//   theWindow - Pointer to window record to be made visible
//               Must be valid window pointer from NewWindow/GetNewWindow/NewCWindow
//               Cannot be NULL - behavior undefined if NULL pointer passed
//
// Return Value:
//   void - No return value
//
// Behavior (from Mac OS X Carbon Framework Headers and Inside Macintosh):
//   - Makes specified window visible on screen
//   - Sets window's visible flag to true in window record
//   - Window content becomes visible at its current location
//   - Does NOT change window layer order - window appears at current depth
//   - Does NOT make window active or bring to front automatically
//
// Detailed Operation:
//   1. Sets window's visibility bit in window record
//   2. Triggers window drawing if window content needs refresh
//   3. Window becomes responsive to mouse events within its bounds
//   4. Window appears with current content (may be empty if never drawn)
//
// Focus Management:
//   - Window visibility independent of activation state
//   - Use SelectWindow() separately to bring window to front and activate
//   - ShowWindow() only controls visibility, not z-order or focus
//
// Error Conditions:
//   - Invalid WindowPtr: Undefined behavior, may cause system crash
//   - Disposed Window: Undefined behavior if window already disposed
//   - System Resources: May fail silently if insufficient video memory
//
// Threading: Not thread safe - must be called from main thread only
// Version Compatibility: Mac System 7, Carbon, Mac OS X Carbon.framework
void ShowWindow(WindowPtr theWindow)
{
    if (theWindow) {
        // Find the SDL window associated with this GWorldPtr
        GWorldPtr gworld = (GWorldPtr)theWindow;
        SDL_Window* sdlWindow = FindSDLWindow(gworld);
        int windowIndex = FindWindowIndex(gworld);
        
        if (sdlWindow) {
            SDL_ShowWindow(sdlWindow);
            
            // Add to z-order when window becomes visible (bring to front)
            BringWindowToFront(gworld);
            
            // Mac Classic behavior: Showing a window immediately displays current buffer content
            // Find window index and copy POMME buffer to SDL surface
            if (windowIndex >= 0) {
                // Copy current POMME buffer content to SDL surface (even if just grey background)
                CopyPixelDataToSurface(windowIndex, gworld, NULL);
                RenderWindowContent(windowIndex);
            }
        } else {
            printf("ShowWindow: Could not find SDL window for GWorld\n");
        }
    }
}

// HideWindow: Makes specified window invisible on screen
//
// Mac Classic API Specification:
// extern pascal void HideWindow(WindowPtr theWindow);
//
// Parameters:
//   theWindow - Pointer to window record to be hidden
//               Must be valid window pointer
//               Cannot be NULL - behavior undefined if NULL pointer passed
//
// Return Value:
//   void - No return value
//
// Behavior (from Mac OS X Carbon Framework Headers and Inside Macintosh):
//   - Makes specified window invisible on screen
//   - Sets window's visible flag to false in window record
//   - Window disappears from screen, content preserved in memory
//   - Window maintains its position in window layer order
//   - If hidden window was active, system may activate next window in z-order
//
// Detailed Operation:
//   1. Clears window's visibility bit in window record
//   2. Removes window from screen display immediately
//   3. Window becomes non-responsive to mouse events
//   4. Window content preserved in memory for later ShowWindow() call
//   5. If window was frontmost, desktop or next window becomes visible
//
// Focus Management:
//   - If hidden window was active (frontmost) window:
//     - System automatically selects next visible window in z-order
//     - May result in application switching if no other windows visible
//     - Desktop becomes active if all application windows hidden
//
// Error Conditions:
//   - Invalid WindowPtr: Undefined behavior, may cause system crash
//   - Already Hidden: Safe to call multiple times, no effect if already hidden
//   - Disposed Window: Undefined behavior if window already disposed
//
// Threading: Not thread safe - must be called from main thread only
// Version Compatibility: Mac System 7, Carbon, Mac OS X Carbon.framework
void HideWindow(WindowPtr theWindow)
{
    if (theWindow) {
        // Find the SDL window associated with this GWorldPtr
        GWorldPtr gworld = (GWorldPtr)theWindow;
        SDL_Window* sdlWindow = FindSDLWindow(gworld);
        int windowIndex = FindWindowIndex(gworld);
        
        if (sdlWindow) {
#ifdef __APPLE__
            // CRITICAL macOS-ONLY WORKAROUND: Unparent floating windows before hiding
            // macOS Cocoa backend doesn't properly hide child utility windows - they remain
            // visible even though SDL reports them as hidden (SDL_WINDOW_HIDDEN flag is set).
            // Root cause: macOS removes child windows from parent hierarchy when hidden, but
            // the window remains rendered on screen. Unparenting first allows SDL_HideWindow
            // to actually make the window disappear. Window will be re-parented when shown
            // again via ParentWindowTo() in gr_OpenFloatingWindow/gr_OpenFloatingWindowID.
            // See: https://github.com/libsdl-org/SDL/issues/8216 and related macOS child window issues
            //
            // Only apply to floating windows - document windows should not be unparented
            WindowClass winClass;
            if (GetWindowClass(theWindow, &winClass) == noErr && 
                winClass == kFloatingWindowClass &&
                SDL_GetWindowParent(sdlWindow) != NULL) {
                SDL_SetWindowParent(sdlWindow, NULL);
            }
#endif
            SDL_HideWindow(sdlWindow);
        }
    }
}

// KillPicture: Disposes picture handle memory allocated by GetPicture
// Mac Classic API: Essential for preventing memory leaks in picture management
// Called after finished using picture loaded with GetPicture from resources
// Frees both picture data and handle structure, handle becomes invalid after call
// Should be called for every GetPicture to match Mac Classic memory management
// Does not affect original resource data, only disposes the loaded copy
void KillPicture(PicHandle picHandle) {
    if (!picHandle) {
        printf("KillPicture: NULL picture handle\n");
        return;
    }
    
    printf("KillPicture: Disposing picture handle\n");
    
    // In Mac Classic, KillPicture releases the memory associated with a picture handle
    // This is equivalent to ReleaseResource() for picture handles loaded via GetPicture()
    // or DisposeHandle() for picture handles created manually
    
    // Use ReleaseResource since pictures are typically loaded from resources
    ReleaseResource((Handle)picHandle);
}

// SectRect: Calculates intersection of two rectangles
// Mac Classic API: Returns TRUE if rectangles intersect, FALSE if no overlap
// Intersection calculation: Sets rResult to overlapping area of r1 and r2
// Empty result: If no intersection, rResult may contain invalid rectangle (bottom <= top, right <= left)
// Coordinate system: Uses QuickDraw coordinates, all rectangles in same coordinate space
// Usage: if (SectRect(&rect1, &rect2, &result)) { /* rectangles overlap */ }
Boolean SectRect(
                 const Rect *r1,
                 const Rect *r2,
                 Rect       *rResult
                 ) {
    // Calculate intersection of two rectangles
    rResult->top    = (r1->top    > r2->top)    ? r1->top    : r2->top;
    rResult->left   = (r1->left   > r2->left)   ? r1->left   : r2->left;
    rResult->bottom = (r1->bottom < r2->bottom) ? r1->bottom : r2->bottom;
    rResult->right  = (r1->right  < r2->right)  ? r1->right  : r2->right;
    return (rResult->left < rResult->right && rResult->top < rResult->bottom);
}

// SetRectRgn: Set region to contain specified rectangle
// Creates a region containing exactly the rectangular area defined by coordinates
// Used extensively for graphics clipping and update regions
void SetRectRgn(
                RgnHandle rgn,
                short     left,
                short     top,
                short     right,
                short     bottom
                ) {
    if (rgn == NULL || *rgn == NULL) return;
    
    Rect r;
    r.left   = left;
    r.top    = top;
    r.right  = right;
    r.bottom = bottom;
    
    // RectRgn is the classic QuickDraw routine that resets *rgn to r
    RectRgn(rgn, &r);
}

// RectRgn: Set region to contain specified rectangle (internal implementation)
// Called by SetRectRgn to actually modify the region data structure
// Implements Mac Classic region format with bounding box and span data
void RectRgn(RgnHandle rgn, const Rect *r) {
    if (rgn == NULL || *rgn == NULL) return;
    
    RgnPtr rp = *rgn;
    
    // 1) Update the bounding box
    rp->rgnBBox = *r;
    
    // 2) Compute and set rgnSize:
    //    bytes up through rgnData, plus 6 shorts of span data.
    rp->rgnSize = (short)(
                          offsetof(RgnRecord, rgnData)      // bytes before rgnData[]
                          + 6 * sizeof(short)               // 6 entries: span + terminator
                          );
    
    // 3) Fill in the single‐span table:
    //    [0]=yMin,  [1]=yMax,  [2]=xMin,  [3]=xMax
    //    [4]=0,     [5]=0    (terminator)
    rp->rgnData[0] = r->top;
    rp->rgnData[1] = r->bottom;
    rp->rgnData[2] = r->left;
    rp->rgnData[3] = r->right;
    rp->rgnData[4] = 0;
    rp->rgnData[5] = 0;
}

SndCallBackUPP NewSndCallBackUPP(SndCallBackProcPtr userRoutine)
{
    // POMME expects the function pointer directly as SndCallBackUPP
    return (SndCallBackUPP)userRoutine;
}

// SndPlay: Play sound on specified channel
//
// Mac Classic API Specification:
// OSErr SndPlay(SndChannelPtr chan, SndListHandle sndHdl, Boolean async);
//
// Parameters:
//   chan - Sound channel to play sound on
//   sndHdl - Handle to sound resource ('snd ' resource)
//   async - true for asynchronous playback, false to block until complete
//
// Return Value:
//   OSErr - noErr if successful, paramErr if invalid parameters
//
// Implementation:
//   Uses POMME sound system which integrates SDL3 audio and cmixer
//   Decodes Mac 'snd ' resources on-the-fly (MACE, IMA4, raw PCM)
//   For async playback (typical), returns immediately while sound plays
//   For sync playback, polls SndChannelStatus until playback completes
//
OSErr SndPlay(SndChannelPtr chan, SndListHandle sndHdl, bool async)
{
    if (!chan || !sndHdl || !*sndHdl) {
        return paramErr;
    }
    
    // Get offset to sound header within the 'snd ' resource
    long offset = 0;
    OSErr err = GetSoundHeaderOffset(sndHdl, &offset);
    if (err != noErr) {
        printf("SndPlay: GetSoundHeaderOffset failed: %d\n", err);
        return err;
    }
    
    // Install sound data in channel and start playback
    SndCommand cmd = { soundCmd, 0, 0 };
    cmd.ptr = ((Ptr)*sndHdl) + offset;
    err = SndDoImmediate(chan, &cmd);
    if (err != noErr) {
        printf("SndPlay: SndDoImmediate failed: %d\n", err);
        return err;
    }
    
    // Asynchronous playback (typical) - return immediately
    if (async) {
        return noErr;
    }
    
    // Synchronous playback - wait for sound to finish
    SCStatus status;
    do {
        SndChannelStatus(chan, sizeof(status), &status);
        SDL_Delay(1);
    } while (status.scChannelBusy);
    
    return noErr;
}

// MoveWindowStructure: Moves window structure to specified global coordinates
//
// Mac Classic API Specification:
// OSStatus MoveWindowStructure(WindowPtr window, short hGlobal, short vGlobal);
//
// Parameters:
//   window - Pointer to window to be moved
//   hGlobal - Horizontal position for window structure (global coordinates)
//   vGlobal - Vertical position for window structure (global coordinates)
//
// Return Value:
//   OSStatus - noErr if successful, paramErr if invalid parameters
//
// Behavior (from Carbon documentation):
//   - Moves entire window structure (including frame) to specified coordinates
//   - Similar to MoveWindow but with validation and Carbon error handling
//   - Coordinates specify window structure position, not content area
//   - Window size remains unchanged, only position modified
//
// Error Conditions:
//   - paramErr: Invalid window pointer
//   - noErr: Successful operation
//
// Version Compatibility: Carbon only (Mac OS 8.5+, Mac OS X)
OSStatus MoveWindowStructure(WindowPtr window, short hGlobal, short vGlobal)
{
    if (!window) {
        printf("MoveWindowStructure: NULL window pointer\n");
        return paramErr;
    }
    
    // Find the SDL window associated with this GWorldPtr
    GWorldPtr gworld = (GWorldPtr)window;
    SDL_Window* sdlWindow = FindSDLWindow(gworld);
    
    if (!sdlWindow) {
        printf("MoveWindowStructure: Could not find SDL window for GWorld\n");
        return paramErr;
    }

    
    int currentX = 0;
    int currentY = 0;
    SDL_GetWindowPosition(sdlWindow, &currentX, &currentY);
    if (currentX == hGlobal && currentY == vGlobal) {
        return noErr;
    }

    // Move window to specified position
    SDL_SetWindowPosition(sdlWindow, hGlobal, vGlobal);
    printf("MoveWindowStructure: Window moved to (%d, %d)\n", hGlobal, vGlobal);
    
    return noErr;
}

// SetWindowBounds: Sets window bounds for specified region
//
// Mac Classic API Specification:
// OSStatus SetWindowBounds(WindowRef window, WindowRegionCode regionCode, const Rect *globalBounds);
//
// Parameters:
//   window - Window reference to modify
//   regionCode - Specifies which region to set bounds for
//   globalBounds - Rectangle specifying new bounds (global coordinates)
//
// Return Value:
//   OSStatus - noErr if successful, paramErr if invalid parameters
//
// Behavior (from Carbon documentation):
//   - Sets bounds for specified window region to given rectangle
//   - Different region codes affect different parts of window
//   - Coordinates in global screen coordinate system
//   - May resize and/or reposition window depending on region code
//
// Version Compatibility: Carbon only (Mac OS 8.5+, Mac OS X)
OSStatus SetWindowBounds(WindowRef window, WindowRegionCode regionCode, const Rect *globalBounds)
{
    if (!window || !globalBounds) {
        printf("SetWindowBounds: Invalid parameters (window=%p, globalBounds=%p)\n", window, globalBounds);
        return paramErr;
    }
    
    // Find the SDL window associated with this GWorldPtr
    GWorldPtr gworld = (GWorldPtr)window;
    SDL_Window* sdlWindow = FindSDLWindow(gworld);
    
    if (!sdlWindow) {
        printf("SetWindowBounds: Could not find SDL window for GWorld\n");
        return paramErr;
    }
    
    // Calculate position and size from bounds rectangle
    int x = globalBounds->left;
    int y = globalBounds->top;
    int w = globalBounds->right - globalBounds->left;
    int h = globalBounds->bottom - globalBounds->top;
    
    printf("SetWindowBounds: Setting bounds to (%d,%d) size %dx%d for region %d\n", x, y, w, h, regionCode);
    
    // Apply bounds based on region code
    int newWidth = w;
    int newHeight = h;
    int structureX = x;
    int structureY = y;
    
    switch (regionCode) {
        case kWindowContentRgn:
            // Content bounds are inside menu/title chrome.
            newWidth = w;
            newHeight = h;
            break;
            
        case kWindowStructureRgn:
            newWidth = w;
            newHeight = h;
            break;
            
        default:
            // For other region codes, treat as content region
            newWidth = w;
            newHeight = h;
            printf("SetWindowBounds: Unknown region code %d, treating as content region\n", regionCode);
            break;
    }

    if (newWidth <= 0) {
        newWidth = 1;
    }
    if (newHeight <= 0) {
        newHeight = 1;
    }


    SDL_SetWindowPosition(sdlWindow, structureX, structureY);
    SDL_SetWindowSize(sdlWindow, newWidth, newHeight);
    
    // NOTE: We do NOT resize POMME GWorld or SDL surface
    // - GWorld: Cannot resize (caller holds pointer we can't change)
    // - Surface: Stays matched to GWorld size for 1:1 pixel copy
    // - Rendering: Will clip to window size without scaling
    // This matches Mac Classic where window resize doesn't recreate graphics buffers

    
    return noErr;
}

/*
 https://dev.os9.ca/techpubs/mac/pdf/Operating_System_Utilities/DT_And_M_Utilities.pdf
 FUNCTION ReadDateTime (VAR time: LongInt): OSErr;
 time On return, the current time expressed as the number of seconds elapsed
 since midnight, January 1, 1904.
 */
// ReadDateTime: Gets current system date and time as seconds since Mac Classic epoch
//
// Mac Classic API Specification:
// OSErr ReadDateTime(unsigned long *time);
//
// Parameters:
//   time - Pointer to unsigned long to receive current time value
//
// Return Value:
//   OSErr - noErr if successful, error code if system call fails
//
// Behavior (from Mac Classic Date & Time Utilities):
//   - Returns seconds elapsed since midnight, January 1, 1904 (Mac Classic epoch)
//   - Uses system clock for current date/time reading
//   - Compatible with SecondsToDate() for conversion to readable format
//   - Time value increases by 1 every second
//   - Essential for file timestamps, save games, logging systems
//
// Mac Classic Epoch:
//   - January 1, 1904 00:00:00 GMT = 0 seconds
//   - Different from Unix epoch (January 1, 1970)
//   - Conversion: Unix time + 2,082,844,800 = Mac time
//
// Typical Usage:
//   unsigned long currentTime;
//   OSErr err = ReadDateTime(&currentTime);
//   SecondsToDate(currentTime, &dateRec);
//
// Version Compatibility: Mac Classic, Date & Time Utilities
OSErr ReadDateTime(unsigned long *time)
{
    if (!time) {
        printf("ReadDateTime: NULL time pointer\n");
        return paramErr;
    }
    
    // Get current Unix timestamp  
    time_t unixTime;
    ::time(&unixTime);
    
    // Convert Unix epoch (1970) to Mac Classic epoch (1904)
    // Difference: 66 years = 2,082,844,800 seconds
    const unsigned long MAC_UNIX_EPOCH_DIFF = 2082844800UL;
    *time = (unsigned long)unixTime + MAC_UNIX_EPOCH_DIFF;
    return noErr;
}

// SecondsToDate: Converts Mac Classic time value to readable date/time structure
//
// Mac Classic API Specification:
// void SecondsToDate(UInt32 secs, DateTimeRec *d);
//
// Parameters:
//   secs - Seconds elapsed since midnight, January 1, 1904 (Mac Classic epoch)
//   d - Pointer to DateTimeRec structure to receive converted date/time
//
// Return Value:
//   void - No return value, results returned via DateTimeRec structure
//
// Behavior (from Mac Classic Date & Time Utilities):
//   - Converts seconds since Jan 1, 1904 to year/month/day/hour/minute/second
//   - Handles leap years correctly including century rules
//   - Sets dayOfWeek field (1=Sunday, 7=Saturday in Mac convention)
//   - DateTimeRec structure must be valid (not NULL)
//   - Time zone handling depends on system settings
//
// DateTimeRec Fields:
//   year - Full 4-digit year (1904-2040+ range)
//   month - 1=January through 12=December  
//   day - Day of month (1-31)
//   hour - Hour in 24-hour format (0-23)
//   minute - Minutes (0-59)
//   second - Seconds (0-59)
//   dayOfWeek - Day of week (1=Sunday, 7=Saturday)
//
// Typical Usage:
//   ReadDateTime(&currentTime);
//   SecondsToDate(currentTime, &dateRec);
//   printf("%d/%d/%d", dateRec.month, dateRec.day, dateRec.year);
//
// Version Compatibility: Mac Classic, Date & Time Utilities, Carbon
void SecondsToDate(UInt32 secs, DateTimeRec *d)
{
    if (!d) {
        printf("SecondsToDate: NULL DateTimeRec pointer\n");
        return;
    }
    
    // Convert Mac Classic time (1904 epoch) to Unix time (1970 epoch)
    const unsigned long MAC_UNIX_EPOCH_DIFF = 2082844800UL;
    time_t unixTime = (time_t)(secs - MAC_UNIX_EPOCH_DIFF);
    
    // Convert to broken-down time structure
    struct tm *timeInfo = localtime(&unixTime);
    if (!timeInfo) {
        printf("SecondsToDate: Invalid time value\n");
        memset(d, 0, sizeof(DateTimeRec));
        return;
    }
    
    // Fill DateTimeRec with converted values
    d->year = timeInfo->tm_year + 1900;    // tm_year is years since 1900
    d->month = timeInfo->tm_mon + 1;       // tm_mon is 0-11, Mac Classic uses 1-12
    d->day = timeInfo->tm_mday;            // Day of month (1-31)
    d->hour = timeInfo->tm_hour;           // Hour (0-23)
    d->minute = timeInfo->tm_min;          // Minutes (0-59)
    d->second = timeInfo->tm_sec;          // Seconds (0-59)
    d->dayOfWeek = timeInfo->tm_wday + 1;  // tm_wday is 0-6, Mac Classic uses 1-7
}

// SelectWindow: Brings window to front and makes it active
//
// Mac Classic API Specification:
// extern pascal void SelectWindow(WindowPtr window);
//
// Parameters:
//   window - Pointer to window record to be selected and activated
//            Must be valid window pointer
//            Cannot be NULL - behavior undefined if NULL pointer passed
//
// Return Value:
//   void - No return value
//
// Behavior (from Mac OS X Carbon Framework Headers and Inside Macintosh):
//   - Brings specified window to front of all windows (changes z-order)
//   - Makes window active (focused) for keyboard input
//   - Makes window visible if currently hidden
//   - Updates window's highlighting and appearance to show active state
//   - Deactivates previously active window
//
// Detailed Operation:
//   1. Moves window to front of window layer order (topmost z-order)
//   2. Sets window as active/focused window for application
//   3. Updates window appearance (title bar highlighting, etc.)
//   4. Makes window visible if currently hidden (implicit ShowWindow)
//   5. Sends activate/deactivate events to affected windows
//   6. Updates keyboard focus to selected window
//
// Z-Order Management:
//   - Window moved to front of all other windows
//   - Previously frontmost window moved behind selected window
//   - Window layering maintained consistently across system
//
// Focus and Events:
//   - Selected window receives keyboard events
//   - Window receives activate event
//   - Previously active window receives deactivate event
//   - Mouse events directed to window when cursor is over window
//
// Error Conditions:
//   - Invalid WindowPtr: Undefined behavior, may cause system crash
//   - Disposed Window: Undefined behavior if window already disposed
//   - Already Selected: Safe to call on already-active window
//
// Threading: Not thread safe - must be called from main thread only
// Version Compatibility: Mac System 7, Carbon, Mac OS X Carbon.framework
void SelectWindow(WindowPtr window)
{
    if (window) {
        // Find the SDL window associated with this GWorldPtr
        GWorldPtr gworld = (GWorldPtr)window;
        SDL_Window* sdlWindow = FindSDLWindow(gworld);
        int windowIndex = FindWindowIndex(gworld);
        
        if (sdlWindow) {
            SDL_RaiseWindow(sdlWindow);
            
            // Update z-order: move this window to front
            BringWindowToFront(gworld);
            
            printf("SelectWindow: SDL window raised and focused\n");
        } else {
            printf("SelectWindow: Could not find SDL window for GWorld\n");
        }
    } else {
        printf("SelectWindow: NULL window pointer\n");
    }
}

// Preserve document-window selection through the native window focus path.
void SelectDocumentWindowWithoutRaise(WindowPtr window)
{
    if (!window) {
        printf("SelectDocumentWindowWithoutRaise: NULL window pointer\n");
        return;
    }


    SelectWindow(window);
}

// MoveWindow: Moves window to specified screen coordinates
//
// Mac Classic API Specification:
// pascal void MoveWindow(WindowPtr window, short h, short v, Boolean front);
//
// Parameters:
//   window - Pointer to window to be moved
//   h - Horizontal position for window's left edge (global coordinates)
//   v - Vertical position for window's top edge (global coordinates)
//   front - Boolean flag: true brings window to front, false maintains current z-order
//
// Return Value:
//   void - No return value
//
// Behavior (from Macintosh Game Programming Techniques and Apple documentation):
//   - Moves window to specified global screen coordinates (h,v)
//   - Coordinates specify position of window's top-left corner
//   - Uses global coordinate system: (0,0) is top-left of main screen
//   - Window content and size remain unchanged
//   - Only position is modified
//
// Coordinate System:
//   - Global coordinates: Screen-based, (0,0) at screen top-left
//   - h (horizontal): Positive values move window right
//   - v (vertical): Positive values move window down
//   - Multi-monitor: Coordinates can be negative or exceed main screen bounds
//
// Front Parameter:
//   - true: Window moved to specified position AND brought to front (like SelectWindow)
//   - false: Window moved to position but maintains current z-order
//   - Affects window layering and focus behavior
//
// Window Updates:
//   - Window position updated immediately
//   - Window content preserved during move
//   - No automatic redraw unless window moves into different screen region
//   - System handles window refresh as needed
//
// Error Conditions:
//   - Invalid WindowPtr: Undefined behavior, may cause system crash
//   - Coordinates off-screen: Window may be positioned outside visible area
//   - Disposed Window: Undefined behavior if window already disposed
//
// Threading: Not thread safe - must be called from main thread only
// Version Compatibility: Mac System 7, Carbon, Mac OS X Carbon.framework
void MoveWindow(WindowPtr window, short h, short v, Boolean front)
{
    if (window) {
        // Find the SDL window associated with this GWorldPtr
        GWorldPtr gworld = (GWorldPtr)window;
        SDL_Window* sdlWindow = FindSDLWindow(gworld);
        int windowIndex = FindWindowIndex(gworld);
        
        if (sdlWindow) {
            // Move window to specified position
            SDL_SetWindowPosition(sdlWindow, h, v);
            printf("MoveWindow: SDL window moved to (%d, %d)\n", h, v);
            
            // Handle 'front' parameter - bring to front if requested
            if (front) {
                SDL_RaiseWindow(sdlWindow);
                printf("MoveWindow: SDL window raised to front\n");
            }
        } else {
            printf("MoveWindow: Could not find SDL window for GWorld\n");
        }
    } else {
        printf("MoveWindow: NULL window pointer\n");
    }
}

// SizeWindow: Changes window size to specified dimensions
//
// Mac Classic API Specification:
// pascal void SizeWindow(WindowPtr window, short w, short h, Boolean update);
//
// Parameters:
//   window - Pointer to window to be resized
//   w - New width for window (in pixels)
//   h - New height for window (in pixels)
//   update - Boolean flag: true triggers immediate window redraw, false defers updates
//
// Return Value:
//   void - No return value
//
// Behavior (from Mac Classic programming documentation):
//   - Changes window size to specified width and height
//   - Window position (top-left corner) remains unchanged
//   - Content area resized, may require application to redraw content
//   - Window structure updated to reflect new dimensions
//
// Coordinate System:
//   - w, h are positive pixel dimensions
//   - Minimum size typically constrained by window type and title bar
//   - Maximum size may be limited by screen dimensions or system constraints
//   - Dimensions include window frame (title bar, borders)
//
// Update Parameter:
//   - true: Window immediately redrawn to show new size
//   - false: Window size changed but redraw deferred until later
//   - Applications typically use true for immediate visual feedback
//   - false useful when making multiple window changes in sequence
//
// Window Content:
//   - Application responsible for adjusting content to new window size
//   - May need to reposition controls, text, graphics within new dimensions
//   - Content outside new window bounds is clipped
//   - Growing window may reveal uninitialized content areas
//
// Error Conditions:
//   - Invalid WindowPtr: Undefined behavior, may cause system crash
//   - Zero or negative dimensions: Undefined behavior
//   - Excessive dimensions: May be clipped to screen or system limits
//   - Disposed Window: Undefined behavior if window already disposed
//
// Threading: Not thread safe - must be called from main thread only
// Version Compatibility: Mac System 7, Carbon, Mac OS X Carbon.framework
void SizeWindow(WindowPtr window, short w, short h, Boolean update)
{
    if (window) {
        // Find the SDL window associated with this GWorldPtr
        GWorldPtr gworld = (GWorldPtr)window;
        SDL_Window* sdlWindow = FindSDLWindow(gworld);
        int windowIndex = FindWindowIndex(gworld);
        
        if (sdlWindow) {
            // Resize the SDL window
            SDL_SetWindowSize(sdlWindow, w, h);
            printf("SizeWindow: SDL window resized to %dx%d\n", w, h);

            
            // Handle 'update' parameter - force immediate redraw if requested
            if (update) {
                // Force immediate window surface update
                SDL_Surface* surface = SDL_GetWindowSurface(sdlWindow);
                if (surface) {
                    SDL_UpdateWindowSurface(sdlWindow);
                    printf("SizeWindow: Window surface updated immediately\n");
                }
            }
        } else {
            printf("SizeWindow: Could not find SDL window for GWorld\n");
        }
    } else {
        printf("SizeWindow: NULL window pointer\n");
    }
}

// LocalToGlobal: Converts point from current graphics port coordinates to global screen coordinates
// Mac Classic API: Essential for coordinate space conversion between windows and screen
// Coordinate system: Port local (0,0) at port's top-left → Global (0,0) at screen top-left
// Window positioning: Adds port's origin offset to convert local to global space
// Multi-monitor: On multi-monitor systems, global coordinates can be negative
// Usage: Point pt = {10, 20}; LocalToGlobal(&pt); // Convert port coords to screen coords
void LocalToGlobal(Point *pt)
{
    if (!pt) {
        printf("LocalToGlobal: NULL point parameter\n");
        return;
    }
    
    // Get current graphics port from POMME
    CGrafPtr currentPort;
    GDHandle device;
    GetGWorld(&currentPort, &device);
    
    if (!currentPort) {
        printf("LocalToGlobal: No current port set\n");
        return;
    }
    
    // Find SDL window for current graphics port
    SDL_Window* window = FindSDLWindow((GWorldPtr)currentPort);
    if (!window) {
        printf("LocalToGlobal: No SDL window found for current port\n");
        return;
    }
    
    // Get window's position on screen
    int windowX, windowY;
    {
    SDL_GetWindowPosition(window, &windowX, &windowY);
    }
    
    int topInset = WindowHasMenuBar((GWorldPtr)currentPort) ? MENU_BAR_HEIGHT : 0;
    
    // No printf - called very frequently
    // No printf - called very frequently
    
    // Convert to global coordinates
    pt->h += windowX;
    pt->v += windowY + topInset;
}

void SetPortWindowPort(WindowPtr window)
{
    if (window) {
        // CRITICAL FIX: This function was previously a no-op stub, causing major issues:
        // - POMME drawing operations worked in memory but used wrong graphics context
        // - Damage tracking operated on incorrect port, never detecting changes
        // - CopyBits operations failed with EXC_BAD_ACCESS due to invalid port structures
        //
        // SetPortWindowPort MUST properly set the window's GWorld as current graphics port
        // for POMME's graphics system to work correctly. This enables:
        // - Proper graphics context switching
        // - Correct damage tracking for window updates
        // - Valid port structures for CopyBits and other graphics operations
        //
        SetGWorld((GWorldPtr)window, NULL);
    }
}

short GetMBarHeight(void)
{
    return MENU_BAR_HEIGHT; // Returns 24px to match Dear ImGui menu bar height
}

// Text Rendering Function Stubs
// TextFont: Sets current graphics port's font ID for subsequent text operations
// Mac Classic API: Changes font used by DrawString, StringWidth, GetFontInfo
// Standard font IDs: 0=systemFont (Chicago), 1=applicationFont, 3=Geneva, 4=Monaco, 20=Times, 21=Helvetica
// Font 0 should map to system default, Font 1 to application default (Geneva equivalent)
// Invalid font IDs fall back to system font, persists until changed or port disposed
void TextFont(short font)
{
    // Set font ID for current graphics port (authentic Mac Classic behavior)
    SetPortTextFont(font);
}

// TextFace: Sets text style flags for current graphics port (Mac Classic QuickDraw API)
// Mac Classic API: Style constants combine with bitwise OR for multiple effects
// Oberin constants: bold=16, italic=1, underline=2, outline=4, shadow=8 (see MissingFunctionality.h)
// Multiple styles: bold+italic = 17, bold+underline = 18, etc.
// Style effects: outline/shadow are bitmap effects, underline drawn below baseline
// Face 0 (normal) clears all style flags, styles persist until port changed
// Implementation: Uses SDL3_TTF native styling support for authentic Mac Classic text effects
void TextFace(short face)
{
    // Set text style for current graphics port (authentic Mac Classic behavior)
    SetPortTextFace(face);
}

// TextSize: Sets point size for current graphics port font
// Mac Classic API: Measured in QuickDraw points (1/72 inch), typically 9-24pt range
// Size 0 means "system default size" (usually 12pt)
// Common sizes: 9, 10, 12, 14, 18, 24 points for readable text
// Font metrics (ascent, descent, leading) scale proportionally with size
// Minimum practical: 6pt, maximum: 127pt, affects StringWidth and GetFontInfo calculations
void TextSize(short size)
{
    // Set font size for current graphics port (authentic Mac Classic behavior)
    int newSize = (size == 0) ? 12 : size; // Size 0 = default 12pt
    SetPortTextSize(newSize);
}

// DrawString: Draws Pascal string at current graphics port pen position with baseline alignment
// Mac Classic API: Renders text using current font, size, face, and textMode settings
// Pen position: Text drawn with baseline at current pen position (set by MoveTo)
// Pen advancement: Automatically advances pen.h by StringWidth(s) after drawing
// Text modes: Respects textMode field - srcCopy (opaque) vs srcOr (transparent background)
// Coordinate system: Uses current graphics port's local coordinates and clipping region
// Pascal string: First byte = length, subsequent bytes = character data
void DrawString(ConstStr255Param s)
{
    // The Pascal length byte is unsigned even when ConstStr255Param uses char.
    if (s && s[0] != 0) {
        char cstr[256];
        const int len = static_cast<unsigned char>(s[0]);
        
        // Copy string data (skip length byte)
        for (int i = 0; i < len; i++) {
            cstr[i] = s[i + 1];
        }
        cstr[len] = '\0';  // Null terminate
        
        // Use SDL3_TTF to generate authentic Mac font surface, then POMME's API to display it
        // This leverages POMME's graphics management while using authentic Mac fonts
        
        // Get current font settings from graphics port (authentic Mac Classic behavior)
        short portFontID = GetPortTextFont();
        short portFontSize = GetPortTextSize();
        short portTextFace = GetPortTextFace();
        short portTextMode = GetPortTextMode();
        
        // Get font from cache using port-specific settings
        TTF_Font* font = FindCachedFont(portFontID, portFontSize, portTextFace);
        if (!font) {
            font = LoadMacClassicFont(portFontID, portFontSize);
            if (font) {
                CacheFont(portFontID, portFontSize, portTextFace, font);
            }
        }
        
        if (font) {
            // Get current foreground color from graphics port (authentic Mac Classic behavior)
            RGBColor currentColor;
            GetCurrentForegroundColor(&currentColor);
            SDL_Color textColor;
            textColor.r = (Uint8)(currentColor.red >> 8);     // Convert 16-bit to 8-bit
            textColor.g = (Uint8)(currentColor.green >> 8);   // Convert 16-bit to 8-bit
            textColor.b = (Uint8)(currentColor.blue >> 8);    // Convert 16-bit to 8-bit
            textColor.a = 255;                                 // Full opacity
            SDL_Surface* textSurface;

            // Use alpha-aware rendering for both srcCopy and srcOr in the SDL3/POMME path.
            // TTF solid surfaces are palette/colorkey based; when converted into ARGB upload
            // paths they can drop glyph alpha and make typed splash/login text invisible.
            // 0 = auto-calculate string length for proper UTF-8 handling.
            (void)portTextMode;
            textSurface = TTF_RenderText_Blended(font, cstr, 0, textColor);
            
            if (textSurface) {
                // Validate SDL surface before using it
                if (!textSurface->pixels || textSurface->w <= 0 || textSurface->h <= 0) {
                    SDL_DestroySurface(textSurface);
                    return;
                }
                
                // Convert surface to RGBA format if needed (SDL3_TTF may create single-channel surfaces)
                //int bytes_per_pixel = SDL_BYTESPERPIXEL(textSurface->format);
                SDL_Surface* rgbaSurface = textSurface;
                SDL_Surface* finalSurface = SDL_ConvertSurface(rgbaSurface, SDL_PIXELFORMAT_ARGB8888);
                SDL_DestroySurface(rgbaSurface);
                if (!finalSurface || !finalSurface->pixels) {
                    if (finalSurface) {
                        SDL_DestroySurface(finalSurface);
                    }
                    return;
                }
                
                // Get current pen position from POMME
                Point penPos;
                GetPenPosition(&penPos);
                
                // Calculate baseline adjustment for Mac Classic text positioning
                int baselineOffset = TTF_GetFontAscent(font);
                int textX = penPos.h;
                int textY = penPos.v - baselineOffset;
                
                // Copy SDL surface to POMME's pixel buffer using clean API
                SetPixelsFromSurface(finalSurface->pixels, finalSurface->w, finalSurface->h, textX, textY);
                
                // Advance pen position for next text (Mac Classic behavior)
                MoveTo(penPos.h + finalSurface->w, penPos.v);
                
                SDL_DestroySurface(finalSurface);
            }
        }
    }
}

// Region Management Function Stubs
// GetRegionBounds: Get bounding rectangle of a region
// Returns the smallest rectangle that completely contains the region
// Essential for determining update areas and clipping bounds
void GetRegionBounds(RgnHandle region, Rect *bounds)
{
    if (!bounds) return;
    
    if (!region) {
        // NULL region handle - return empty rectangle
        bounds->left = bounds->top = bounds->right = bounds->bottom = 0;
        return;
    }
    
    RgnPtr rgnPtr = *region;
    if (!rgnPtr) {
        // NULL region pointer - return empty rectangle
        bounds->left = bounds->top = bounds->right = bounds->bottom = 0;
        return;
    }
    
    // Validate region size to prevent reading garbage memory
    if (rgnPtr->rgnSize < sizeof(RgnRecord) || rgnPtr->rgnSize > 1000) {
        // Invalid region size - return empty rectangle
        bounds->left = bounds->top = bounds->right = bounds->bottom = 0;
        return;
    }
    
    // Get bounding box from region structure
    *bounds = rgnPtr->rgnBBox;
}

// CopyRgn: Copies region data from source region to destination region
//
// Mac Classic API Specification:
// void CopyRgn(RgnHandle srcRgn, RgnHandle dstRgn);
//
// Parameters:
//   srcRgn - Handle to source region to copy from
//   dstRgn - Handle to destination region to copy to (must be valid region handle)
//
// Return Value:
//   void - No return value
//
// Behavior (from Inside Macintosh QuickDraw and Apple Sample Code):
//   - Duplicates complete region geometry from source to destination
//   - Copies all scan line data including complex non-rectangular shapes
//   - Destination region handle may be resized to accommodate source data
//   - Preserves all geometric information and region complexity
//   - Both region handles must be valid before calling
//   - Does not affect source region
//
// Memory Management:
//   - Destination region automatically resized if needed
//   - No new region handle created (uses existing dstRgn)
//   - Performance expensive for complex regions with many scan lines
//
// Typical Usage:
//   CopyRgn(hiliteRgn, dragRegion);  // Copy selection region for dragging
//   CopyRgn(windowRgn, clipRgn);     // Copy window shape for clipping
//
// Version Compatibility: Mac Classic, QuickDraw, Carbon
void CopyRgn(RgnHandle srcRgn, RgnHandle dstRgn)
{
    if (!srcRgn || !dstRgn) {
        printf("CopyRgn: NULL source or destination region\n");
        return;
    }
    
    // Get source region bounds
    Rect srcBounds;
    GetRegionBounds(srcRgn, &srcBounds);
    
    // Copy region by setting destination to same bounds as source
    // This is a simplified implementation - full Mac Classic CopyRgn would
    // copy the complete region scan line data, but our regions are rectangular
    SetRectRgn(dstRgn, srcBounds.left, srcBounds.top, srcBounds.right, srcBounds.bottom);
}

// OffsetRgn: Translates region by specified horizontal/vertical offset
//
// Mac Classic API Specification:
// void OffsetRgn(RgnHandle rgn, short dh, short dv);
//
// Parameters:
//   rgn - Handle to region to be offset
//   dh - Horizontal offset in pixels (positive = right, negative = left)
//   dv - Vertical offset in pixels (positive = down, negative = up)
//
// Return Value:
//   void - No return value
//
// Behavior (from Inside Macintosh QuickDraw and Apple Sample Code):
//   - Translates all coordinates in region by specified offset
//   - Directly modifies region data structure in place
//   - Updates all scan line data for complex region shapes
//   - Preserves region geometry, only changes position
//   - Region handle may be resized if offset creates more complex shape
//
// Coordinate System:
//   - Uses standard QuickDraw coordinates (top-left origin)
//   - 16-bit signed coordinate values (-32768 to 32767)
//   - Overflow behavior undefined for coordinates exceeding range
//
// Typical Usage:
//   OffsetRgn(dragRegion, theLoc.h, theLoc.v);  // Move region to global coordinates
//   OffsetRgn(updateRgn, -mPortOrigin.h, -mPortOrigin.v);  // Convert to local coords
//
// Version Compatibility: Mac Classic, QuickDraw, Carbon
void OffsetRgn(RgnHandle rgn, short dh, short dv)
{
    if (!rgn) {
        printf("OffsetRgn: NULL region handle\n");
        return;
    }
    
    // Get current region bounds
    Rect bounds;
    GetRegionBounds(rgn, &bounds);
    
    // Apply offset to all coordinates
    bounds.left += dh;
    bounds.right += dh;
    bounds.top += dv;
    bounds.bottom += dv;
    
    // Update region with new bounds
    SetRectRgn(rgn, bounds.left, bounds.top, bounds.right, bounds.bottom);
    
    printf("OffsetRgn: New region bounds (%d,%d,%d,%d)\n", 
           bounds.left, bounds.top, bounds.right, bounds.bottom);
}

// DisposeRgn: Free memory allocated for a region
// Essential for preventing memory leaks in region-heavy graphics code
// Must match NewRgn() allocation pattern exactly
void DisposeRgn(RgnHandle rgn)
{
    if (!rgn) return;
    
    // Free the region data structure if it exists
    if (*rgn) {
        free(*rgn);
        *rgn = NULL;
    }
    
    // Free the handle itself
    free(rgn);
}

// SetPt: Initialize Point structure with h,v coordinates
// Mac Classic API: Convenience function for Point creation, equivalent to pt->h=h; pt->v=v;
// SetPt: Sets Point structure coordinates to specified values
//
// Mac Classic API Specification:
// void SetPt(Point *pt, short h, short v);
//
// Parameters:
//   pt - Pointer to Point structure to modify
//   h - Horizontal coordinate value to set
//   v - Vertical coordinate value to set
//
// Return Value:
//   void - No return value
//
// Behavior (from Inside Macintosh QuickDraw and Apple Sample Code):
//   - Simple assignment of coordinate values to Point structure
//   - No coordinate system conversion performed
//   - Point structure must be valid (not NULL)
//   - No memory allocation or deallocation
//   - Coordinate values can be negative or positive
//
// Typical Usage:
//   SetPt(&theLoc, 0, 0);              // Initialize point to origin
//   SetPt(&myPoint, 100, 200);         // Set specific coordinates
//   SetPt(&offset, draggedToPt.h, draggedToPt.v);  // Copy coordinates
//
// Version Compatibility: Mac Classic, QuickDraw, Carbon
void SetPt(Point *pt, short h, short v)
{
    if (!pt) {
        printf("SetPt: NULL point pointer\n");
        return;
    }
    
    pt->h = h;
    pt->v = v;
}

OSErr TrackDrag(DragRef theDrag, const EventRecord *theEvent, RgnHandle limitRect)
{
    (void)limitRect;

    if (!theDrag || !theEvent)
    {
        return paramErr;
    }

    if (gDragSession.active)
    {
        DragManager_EndActiveSession(true);
    }

    WindowPtr sourceWindow = NULL;
    short sourcePart = FindWindow(theEvent->where, &sourceWindow);
    if (!sourceWindow || (sourcePart != inContent && sourcePart != inDrag))
    {
        CGrafPtr currentPort = NULL;
        GDHandle currentDevice = NULL;
        GetGWorld(&currentPort, &currentDevice);
        if (currentPort)
        {
            sourceWindow = (WindowPtr)currentPort;
        }
    }

    if (!sourceWindow)
    {
        return paramErr;
    }

    if (!DragManager_WindowHasTrackingHandler(sourceWindow) &&
        !DragManager_WindowHasReceiveHandler(sourceWindow))
    {
        return paramErr;
    }

    gDragSession.active = true;
    gDragSession.dragRef = theDrag;
    gDragSession.sourceWindow = sourceWindow;
    gDragSession.hoverWindow = NULL;
    gDragSession.startGlobalPoint = theEvent->where;
    gDragSession.currentGlobalPoint = theEvent->where;

    if (DragManager_WindowHasTrackingHandler(sourceWindow))
    {
        DragManager_InvokeTracking(sourceWindow, kDragTrackingEnterHandler, theDrag);
    }

    DragManager_UpdateTrackingAtPoint(theEvent->where);
    gImGuiMouseCaptured = true;

    return noErr;
}

void DisposeDrag(DragRef theDrag)
{
    if (!theDrag)
    {
        return;
    }

    OpaqueDragRef* dragImpl = (OpaqueDragRef*)theDrag;
    if (gDragSession.active && gDragSession.dragRef == theDrag)
    {
        dragImpl->deferredDispose = true;
        return;
    }

    free(dragImpl);
}

OSErr SetDragImage(DragRef theDrag, PixMapHandle imagePixMap, RgnHandle imageRgn, Point imageOffset, DragImageFlags imageFlags)
{
    if (!theDrag)
    {
        return paramErr;
    }

    OpaqueDragRef* dragImpl = (OpaqueDragRef*)theDrag;
    dragImpl->hasImage = true;
    dragImpl->imagePixMap = imagePixMap;
    dragImpl->imageRgn = imageRgn;
    dragImpl->imageOffset = imageOffset;
    dragImpl->imageFlags = imageFlags;

    return noErr;
}

// File System Function Stubs
OSErr PBHGetVInfoSync(HParmBlkPtr paramBlock)
{
    printf("STUB: PBHGetVInfoSync called\n");
    return noErr;
}

OSErr PBGetCatInfoSync(CInfoPBPtr paramBlock)
{
    printf("STUB: PBGetCatInfoSync called\n");
    return noErr;
}

// Additional Function Stubs
// HiliteWindow: Sets window highlighting to indicate active/inactive state
// Mac Classic API: Visual feedback for window focus - highlights title bar and frame
// Highlight parameter: TRUE = activate appearance, FALSE = inactive/deactivated appearance
// Visual effect: Changes title bar color, window frame emphasis, scroll bar appearance
// Focus indication: Typically called when window becomes front/back window
// Usage: HiliteWindow(myWindow, true); // Highlight as active window
// HiliteWindow: Controls window highlighting to show active/inactive state
//
// Mac Classic API Specification:
// void HiliteWindow(WindowPtr window, Boolean highlight);
//
// Parameters:
//   window - Pointer to window to highlight/unhighlight
//   highlight - Boolean: true highlights window (active), false unhighlights (inactive)
//
// Return Value:
//   void - No return value
//
// Behavior (from Mac Classic programming documentation):
//   - Controls visual highlighting of window to indicate active/inactive state
//   - Changes window title bar appearance and frame emphasis
//   - Affects scroll bar appearance and window controls
//   - Provides immediate visual feedback for window activation
//
// Visual Effects:
//   - highlight = true: Window appears "active" (highlighted title bar, active controls)
//   - highlight = false: Window appears "inactive" (dimmed title bar, inactive controls)
//   - Title bar color changes between active and inactive states
//   - Window frame emphasis may change
//
// Usage Pattern:
//   HiliteWindow(myWindow, true);    // Make window appear active
//   HiliteWindow(myWindow, false);   // Make window appear inactive
//
// Error Conditions:
//   - Invalid WindowPtr: Undefined behavior, may crash
//   - Already highlighted/unhighlighted: Safe to call, no adverse effects
//
// Version Compatibility: Mac System 7, Carbon, Mac OS X Carbon.framework
void HiliteWindow(WindowPtr window, Boolean highlight)
{
    if (!window) {
        printf("HiliteWindow: NULL window pointer\n");
        return;
    }
    
    // SDL handles window highlighting automatically via native OS window manager
    // We just raise the window if highlighting is requested
    GWorldPtr gworld = (GWorldPtr)window;
    SDL_Window* sdlWindow = FindSDLWindow(gworld);
    
    if (sdlWindow && highlight) {
        // Only raise window for highlight=true, let OS handle visual appearance
        SDL_RaiseWindow(sdlWindow);
        printf("HiliteWindow: Window raised for highlighting\n");
    } else if (sdlWindow) {
        printf("HiliteWindow: Window unhighlighted (OS handles visual state)\n");
    } else {
        printf("HiliteWindow: Could not find SDL window for GWorld\n");
    }
}

// BitMapToRegion: Converts bitmap mask to region for hit testing and collision detection
//
// Mac Classic API Specification:
// OSErr BitMapToRegion(RgnHandle region, const BitMap *bMap);
//
// Parameters:
//   region - Handle to region that will receive the converted bitmap shape
//   bMap - Pointer to BitMap structure containing mask data to convert
//
// Return Value:
//   OSErr - noErr if successful, memFullErr if insufficient memory (void in some versions)
//
// Behavior (from Inside Macintosh QuickDraw and Apple Sample Code):
//   - Scans bitmap pixel data to find all non-zero (black) pixels
//   - Creates region geometry that matches bitmap's non-transparent areas
//   - Used for creating collision regions from sprite masks
//   - Essential for accurate hit testing on irregular shaped objects
//   - Region bounds match bitmap bounds initially
//   - Complex shapes result in multi-scan-line regions
//
// Bitmap Processing:
//   - Non-zero pixels become part of region (black = inside region)
//   - Zero pixels are excluded from region (white = outside region)
//   - Handles both 1-bit masks and color bitmaps (non-zero = inside)
//   - Bitmap must have valid baseAddr and bounds
//
// Performance:
//   - Expensive operation for large bitmaps
//   - Region complexity depends on bitmap shape complexity
//   - Often used with OffsetRgn() to position correctly
//
// Typical Usage:
//   BitMapToRegion(clickRegion, &spriteMask);    // Create collision region
//   OffsetRgn(clickRegion, sprite.x, sprite.y); // Position on screen
//   if (PtInRgn(mousePos, clickRegion)) { /* clicked on sprite */ }
//
// Version Compatibility: Mac Classic, QuickDraw, Carbon
void BitMapToRegion(RgnHandle region, const BitMap *bMap)
{
    if (!region || !bMap) {
        printf("BitMapToRegion: NULL region or bitmap pointer\n");
        return;
    }
    
    // For our simplified implementation, we'll convert the bitmap bounds to a rectangular region
    // This provides basic functionality for creature click detection
    // Full Mac Classic implementation would scan pixel data for complex shapes
    
    // Get bitmap bounds (from QuickDraw bitmap structure)
    Rect bitmapBounds = bMap->bounds;
    
    // Convert bitmap bounds to region
    // Note: Full implementation would scan bMap->baseAddr pixel data and create
    // complex region shapes, but rectangular regions work for basic hit testing
    SetRectRgn(region, bitmapBounds.left, bitmapBounds.top, 
               bitmapBounds.right, bitmapBounds.bottom);
}

// PtInRgn: Tests whether point is inside specified region
//
// Mac Classic API Specification:
// Boolean PtInRgn(Point pt, RgnHandle rgn);
//
// Parameters:
//   pt - Point to test (in same coordinate system as region)
//   rgn - Handle to region for testing
//
// Return Value:
//   Boolean - true if point is inside region, false if outside or error
//
// Behavior (from Inside Macintosh QuickDraw and Apple Sample Code):
//   - Tests point against complex region geometry including non-rectangular shapes
//   - Handles regions with multiple disconnected areas
//   - Point exactly on region boundary behavior is implementation-defined
//   - Invalid region handle returns false
//   - Coordinate systems must match between point and region
//
// Performance:
//   - Fast for simple rectangular regions
//   - More expensive for complex regions with many scan lines
//   - Optimized implementations check bounding box first
//
// Typical Usage:
//   if (PtInRgn(mouse, iBeamRgn)) {      // Cursor management
//       SetCursor(*GetCursor(iBeamCursor));
//   }
//   if (PtInRgn(theLoc, hiliteRgn)) {    // Hit testing for selections
//       HandleClick(theLoc);
//   }
//
// Version Compatibility: Mac Classic, QuickDraw, Carbon
Boolean PtInRgn(Point pt, RgnHandle rgn)
{
    if (!rgn) {
        printf("PtInRgn: NULL region handle\n");
        return false;
    }
    
    // Get region bounds for testing
    Rect regionBounds;
    GetRegionBounds(rgn, &regionBounds);
    
    // Test if point is within region bounds
    // This is a simplified implementation - full Mac Classic PtInRgn would
    // test against complex region scan line data, but our regions are rectangular
    Boolean inside = (pt.h >= regionBounds.left && pt.h < regionBounds.right &&
                      pt.v >= regionBounds.top && pt.v < regionBounds.bottom);
    
    return inside;
}

// GetFNum: Converts Pascal font name string to numeric font ID
// Mac Classic API: Font Manager function for name-to-ID mapping
// Standard mappings: "Chicago"→0, "Geneva"→3, "Monaco"→4, "Times"→20, "Helvetica"→21
// Case-insensitive matching typically supported, sets *familyID to font number
// Sets *familyID = 0 if font name not recognized, no return value (void function)
// Essential for dynamic font selection and font menu population
void GetFNum(ConstStr255Param name, short *familyID)
{
    // Convert Pascal font name to Mac Classic font ID with cross-platform availability check
    if (familyID) {
        *familyID = 0; // Default to not found
        
        if (name && name[0] > 0) {
            // Extract font name from Pascal string
            char fontName[256];
            int len = name[0];
            if (len > 255) len = 255;
            
            for (int i = 0; i < len; i++) {
                fontName[i] = name[i + 1];
            }
            fontName[len] = '\0';
            
            // Check for Apple Chancery specifically (important for Oberin's visual style)
            if (strcmp(fontName, "Apple Chancery") == 0) {
#if defined(__APPLE__)
                // On macOS, try to load actual Apple Chancery
                TTF_Font* testFont = TTF_OpenFont("/System/Library/Fonts/Supplemental/Apple Chancery.ttf", 12);
                if (testFont) {
                    TTF_CloseFont(testFont);
                    *familyID = kFontIDAppleChancery;
                }
#else
                // On non-Apple native targets we keep historical fallback behavior.
                *familyID = 0;
#endif
            }
            else if (strcmp(fontName, "Noto Sans JP") == 0 || strcmp(fontName, "NotoSansJP") == 0)
            {
                *familyID = kFontIDNotoSansJP;
            }
            // Add other font name mappings as needed
        }
    }
}

OSErr InstallTrackingHandler(DragTrackingHandlerUPP trackingHandler, WindowPtr window, void *handlerRefCon)
{
    if (!window)
    {
        return paramErr;
    }

    int windowIndex = FindWindowIndex((GWorldPtr)window);
    if (windowIndex < 0 || windowIndex >= windowCount || !windowMap[windowIndex].initialized)
    {
        return paramErr;
    }

    windowMap[windowIndex].dragTrackingHandler = trackingHandler;
    windowMap[windowIndex].dragTrackingRefCon = handlerRefCon;
    return noErr;
}

OSErr InstallReceiveHandler(DragReceiveHandlerUPP receiveHandler, WindowPtr window, void *handlerRefCon)
{
    if (!window)
    {
        return paramErr;
    }

    int windowIndex = FindWindowIndex((GWorldPtr)window);
    if (windowIndex < 0 || windowIndex >= windowCount || !windowMap[windowIndex].initialized)
    {
        return paramErr;
    }

    windowMap[windowIndex].dragReceiveHandler = receiveHandler;
    windowMap[windowIndex].dragReceiveRefCon = handlerRefCon;
    return noErr;
}

DragReceiveHandlerUPP NewDragReceiveHandlerUPP(DragReceiveHandlerProcPtr userRoutine)
{
    return userRoutine;
}

// More Function Stubs
// TETextBox: Renders text within rectangle with word wrapping and justification
//
// Mac Classic API Specification:
// void TETextBox(const void *text, long length, const Rect *box, short just);
//
// Parameters:
//   text - Pointer to text to be drawn (C string or Pascal string)
//   length - Number of bytes of text to draw (-1 for null-terminated C string)
//   box - Rectangle defining the text rendering area
//   just - Text justification constant
//
// Justification Constants (from Inside Macintosh Text):
//   teFlushDefault = 0 - Left alignment (default)
//   teCenter = 1 - Center alignment
//   teFlushRight = 2 - Right alignment  
//   teFlushLeft = 0 - Explicitly left aligned
//   teJustLeft = 0 - Left justified
//   teJustCenter = 1 - Center justified
//   teJustRight = 2 - Right justified
//
// Return Value:
//   void - No return value
//
// Behavior (from Apple Sample Code and Inside Macintosh):
//   - Renders text within specified rectangle using current font
//   - Performs automatic word wrapping at rectangle boundaries
//   - Respects current graphics port font settings (txFont, txSize, txFace)
//   - Text clipped to box rectangle and current clipRgn
//   - Does not modify graphics port font settings
//   - Handles both C strings (length specified) and Pascal strings
//
// Typical Usage:
//   TETextBox("Hello World", -1, &textRect, teCenter);
//   TETextBox(&pascalStr[1], pascalStr[0], &bounds, teFlushDefault);
//
// Version Compatibility: Mac Classic, TextEdit, Carbon
void TETextBox(const char *text, int textLength, const Rect *box, short just)
{
    if (!text || !box) {
        printf("TETextBox: NULL text or box parameter\n");
        return;
    }
    
    // In Mac Classic, TETextBox renders text within a rectangle with word wrapping
    // For our implementation, we'll use a simplified approach with DrawString
    
    // Calculate text position based on justification
    short textH = box->left;
    short textV = box->top + 12; // Offset down from top for baseline
    
    switch (just) {
        case 1:  // Center justification (teCenter = 1)
            {
                short textWidth = StringWidth(text);
                textH = box->left + ((box->right - box->left - textWidth) / 2);
            }
            break;
            
        case 2:  // Right justification (teFlushRight = 2)
            {
                short textWidth = StringWidth(text);
                textH = box->right - textWidth;
            }
            break;
            
        default:  // Left justification (teFlushLeft = 0)
            textH = box->left;
            break;
    }
    
    // Set pen position and draw the text
    MoveTo(textH, textV);
    DrawString(text);
    
    printf("TETextBox: Text rendered at (%d,%d)\n", textH, textV);
}

// GetQDGlobalsScreenBits: Returns pointer to main screen's bitmap structure
// Mac Classic API: Provides access to screen buffer for direct pixel manipulation
// BitMap contents: baseAddr (screen buffer), rowBytes (stride), bounds (screen rectangle)
// Color depth: Reflects current screen depth, baseAddr points to video memory/shadow buffer
// Coordinates: bounds uses global coordinate system, may be negative on multi-monitor
// Memory warning: Points to system structures, do not modify or dispose returned BitMap
// GetQDGlobalsScreenBits: Returns main screen's bitmap structure for bounds and properties
//
// Mac Classic API Specification:
// void GetQDGlobalsScreenBits(BitMap *screenBits);
//
// Parameters:
//   screenBits - Pointer to BitMap structure to receive screen information
//
// Return Value:
//   void - No return value, results filled into BitMap structure
//
// Behavior (from Mac Classic QuickDraw and usage analysis):
//   - Provides access to main screen's bitmap properties
//   - BitMap bounds field contains screen rectangle in global coordinates
//   - Used for window positioning, centering, and drag bounds
//   - baseAddr points to screen buffer (not typically used directly)
//   - rowBytes contains screen row stride information
//
// BitMap Fields Set:
//   bounds - Screen rectangle (typically (0,0,screenWidth,screenHeight))
//   baseAddr - Pointer to screen buffer (may be NULL for modern systems)
//   rowBytes - Bytes per row of screen data
//
// Typical Usage:
//   BitMap screenBits;
//   GetQDGlobalsScreenBits(&screenBits);
//   CenterWindow(window, &screenBits.bounds);
//   DragWindow(window, startPt, &screenBits.bounds);
//
// Version Compatibility: Mac Classic, QuickDraw, Carbon
void GetQDGlobalsScreenBits(BitMap *screenBits)
{
    if (!screenBits) {
        printf("GetQDGlobalsScreenBits: NULL BitMap pointer\n");
        return;
    }

    
    // Get main display dimensions using SDL
    SDL_DisplayID displayID = SDL_GetPrimaryDisplay();
    SDL_Rect displayBounds;
    
    if (SDL_GetDisplayUsableBounds(displayID, &displayBounds) == 0) {
        // Fill in screen bounds (in global coordinates)
        screenBits->bounds.left = displayBounds.x;
        screenBits->bounds.top = displayBounds.y;
        screenBits->bounds.right = displayBounds.x + displayBounds.w;
        screenBits->bounds.bottom = displayBounds.y + displayBounds.h;
        
        // Screen buffer properties
        screenBits->rowBytes = displayBounds.w * 4;  // Assume 32-bit color
        screenBits->pixelSize = 32;  // 32-bit color depth
        screenBits->_impl = NULL;    // POMME internal implementation pointer
    } else {
        // Fallback to reasonable defaults
        screenBits->bounds.left = 0;
        screenBits->bounds.top = 0;
        screenBits->bounds.right = 1440;   // Common macOS resolution width
        screenBits->bounds.bottom = 900;   // Common macOS resolution height
        screenBits->rowBytes = 1440 * 4;
        screenBits->pixelSize = 32;
        screenBits->_impl = NULL;
    }
}

WindowPtr GetNewCWindow(short windowID, void *wStorage, WindowPtr behind)
{
    
    // Create SDL window using exact dimensions from original WIND resources
    // Extracted from rsrc/OberinClient.rsrc.rsrc WIND resources
    int width = 800, height = 600;
    const char* title = "Oberin Window";
    
    // Use exact dimensions from original Mac WIND resources
    bool needsMenuBar = false;
    switch (windowID) {
        case 128: // Main game window - WIND 128: bounds (8,44,520,577)
            title = "Oberin";
            width = 512; height = 533;  // 512×533 from original resource
            needsMenuBar = true;  // Main windows get menu bars
            break;
        case 129: // Login window - WIND 129: bounds (57,64,569,576)
            title = "Log On";
            width = 512; height = 512;  // 512×512 from original resource
            needsMenuBar = true;  // Main windows get menu bars
            break;
        case 130: // Server window - WIND 130: bounds (7,47,794,608)
            title = "Oberin Server";
            width = 787; height = 561;  // 787×561 from original resource
            needsMenuBar = false;  // Server window - no menu bar
            break;
        default:
            title = "Oberin - Game Window";
            needsMenuBar = false;  // Floating windows - no menu bar
            break;
    }
    
    // Add menu bar space for main windows
    int displayHeight = height + (needsMenuBar ? MENU_BAR_HEIGHT : 0);

    SDL_Window* sdlWindow = NULL;
    SDL_Renderer* renderer = NULL;
    sdlWindow = SDL_CreateWindow(title, width, displayHeight, kOberinWindowFlags);
    if (!sdlWindow) {
        printf("GetNewCWindow: Failed to create SDL window: %s\n", SDL_GetError());
        return NULL;
    }
    
    // Create POMME-compatible GWorld for the window
    Rect windowRect;
    windowRect.left = 0;
    windowRect.top = 0;
    windowRect.right = width;
    windowRect.bottom = height;
    
    GWorldPtr gworld;
    OSErr err = NewGWorld(&gworld, 32, &windowRect, NULL, NULL, 0);
    if (err != noErr) {
        printf("GetNewCWindow: Failed to create POMME GWorld: %d\n", err);
        SDL_DestroyWindow(sdlWindow);
        return NULL;
    }
    
    printf("GetNewCWindow: Created SDL window '%s' (%dx%d) with POMME GWorld\n", title, width, height);

    // Create renderer for ALL windows (no conflicts with independent surfaces!)
    renderer = SDL_CreateRenderer(sdlWindow, NULL);
    if (!renderer) {
        printf("GetNewCWindow: Failed to create renderer: %s\n", SDL_GetError());
        DisposeGWorld(gworld);
        SDL_DestroyWindow(sdlWindow);
        return NULL;
    }

    int logicalWidth = width;
    int logicalHeight = displayHeight;
    
    // Initialize Dear ImGui for menu windows and get DPI info first
    ImGuiContext* imguiContext = NULL;
    //float displayScale = 1.0f;
    SDL_Surface* surface = NULL;
    
    if (needsMenuBar) {
        imguiContext = ImGui::CreateContext();
        ImGui::SetCurrentContext(imguiContext);
        
        // Use light theme for Mac Classic appearance
        ImGui::StyleColorsLight();
        
        // Customize for authentic Mac Classic menu bar appearance
        ImGuiStyle& style = ImGui::GetStyle();
        ImVec4* colors = style.Colors;
        
        // Mac Classic menu bar colors
        colors[ImGuiCol_MenuBarBg] = ImVec4(0.94f, 0.94f, 0.94f, 1.00f);      // Light gray background
        colors[ImGuiCol_Text] = ImVec4(0.00f, 0.00f, 0.00f, 1.00f);           // Black text
        colors[ImGuiCol_Header] = ImVec4(0.26f, 0.59f, 0.98f, 1.00f);         // Blue selection (Mac Classic highlight)
        colors[ImGuiCol_HeaderHovered] = ImVec4(0.26f, 0.59f, 0.98f, 0.80f);  // Blue hover
        colors[ImGuiCol_HeaderActive] = ImVec4(0.26f, 0.59f, 0.98f, 1.00f);   // Blue active
        colors[ImGuiCol_PopupBg] = ImVec4(0.98f, 0.98f, 0.98f, 0.98f);        // Light popup background
        colors[ImGuiCol_Border] = ImVec4(0.50f, 0.50f, 0.50f, 0.50f);         // Gray borders
        
        // Mac Classic menu bar dimensions (enlarged for better visibility)
        style.FramePadding = ImVec2(12.0f, 4.0f);                             // Larger padding
        style.ItemSpacing = ImVec2(12.0f, 6.0f);                              // More generous menu spacing
        style.WindowBorderSize = 1.0f;                                        // Thin borders
        style.PopupBorderSize = 1.0f;                                          // Thin popup borders
        
        // Keep font scale neutral; SDL logical presentation handles sizing.
        ImGuiIO& io = ImGui::GetIO();
        io.FontGlobalScale = 1.0f;
        ConfigureImGuiContext(imguiContext);
        
        ImFont* menuFont = NULL;
        char fontPath[512];
        const char* foundPath = FindFontPath(0, fontPath, sizeof(fontPath));
        
        if (foundPath) {
            float fontSize = 16.0f;  // Use normal font size - SDL logical presentation handles DPI scaling
            menuFont = io.Fonts->AddFontFromFileTTF(foundPath, fontSize);
        }
        
        if (!menuFont) {
            // Fallback to default font if no TTF fonts available
            io.Fonts->AddFontDefault();
        }
#ifdef OBERIN_NATIVE_CHARACTER_CREATOR_UI
        if (windowID == 129)
        {
            const char* headingPath = FindFontPath(kFontIDAppleChancery, fontPath, sizeof(fontPath));
            ncc_SetHeadingFont(headingPath ? io.Fonts->AddFontFromFileTTF(headingPath, 32.0f) : nullptr);
        }
#endif
        
        bool imguiInitOk = ImGui_ImplSDL3_InitForSDLRenderer(sdlWindow, renderer) &&
                           ImGui_ImplSDLRenderer3_Init(renderer);

        if (!imguiInitOk) {
            printf("GetNewCWindow: ImGui initialization failed - menus will be disabled\n");
            ShutdownAndDestroyImGuiContext(imguiContext);
            imguiContext = NULL;
        } else {
            printf("GetNewCWindow: Dear ImGui initialized for menu window\n");
        }
    }
    
    // Create independent surface for graphics content using logical dimensions
    // TODO: HiDPI disabled - see above comment about coordinate space issues
    int contentWidth = width;
    int contentHeight = height;  // Logical dimensions, no menu bar subtraction needed
    
    surface = SDL_CreateSurface(contentWidth, contentHeight, SDL_PIXELFORMAT_ARGB8888);
    if (!surface) {
        printf("GetNewCWindow: Failed to create independent surface (%dx%d): %s\n", 
               contentWidth, contentHeight, SDL_GetError());
        if (imguiContext) {
            ShutdownAndDestroyImGuiContext(imguiContext);
        }
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(sdlWindow);
        DisposeGWorld(gworld);
        return NULL;
    }
    
    // Store the clean window mapping
    if (windowCount < MAX_WINDOWS) {
        int mapIndex = windowCount;
        memset(&windowMap[mapIndex], 0, sizeof(windowMap[mapIndex]));

        windowMap[mapIndex].gworld = gworld;
        windowMap[mapIndex].sdlWindow = sdlWindow;
        windowMap[mapIndex].hasMenuBar = needsMenuBar;
        windowMap[mapIndex].windowClass = kDocumentWindowClass;
        windowMap[mapIndex].windowAttributes = kWindowStandardDocumentAttributes;
        windowMap[mapIndex].renderer = renderer;
        windowMap[mapIndex].pommeSurface = surface;
        windowMap[mapIndex].surfaceTexture = NULL;
        windowMap[mapIndex].surfaceTextureWidth = 0;
        windowMap[mapIndex].surfaceTextureHeight = 0;
        windowMap[mapIndex].surfaceTextureDirty = true;
        windowMap[mapIndex].imguiContext = imguiContext;
        snprintf(windowMap[mapIndex].title, sizeof(windowMap[mapIndex].title), "%s", title);
        windowMap[mapIndex].initialized = true;
        windowZOrder[mapIndex] = mapIndex;
        windowCount++;
        PrewarmWindowRenderCaches(mapIndex);
        printf("GetNewCWindow: Created window %d - Renderer: %s, Surface: %s, Menus: %s\n",
               windowCount, renderer ? "Yes" : "No", 
               surface ? "Yes" : "No", 
               imguiContext ? "Yes" : "No");
    } else {
        printf("GetNewCWindow: WARNING - Maximum window count exceeded!\n");
        // Cleanup resources
        if (imguiContext) {
            ShutdownAndDestroyImGuiContext(imguiContext);
        }
        SDL_DestroySurface(surface);
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(sdlWindow);
        DisposeGWorld(gworld);
        return NULL;
    }
    
    // Return the POMME GWorld as WindowPtr (Mac Classic compatibility)
    // Mac Classic code expects WindowPtr to have portRect field and work with POMME graphics
    // The SDL_Window* stays in our mapping for platform window management operations
    return (WindowPtr)gworld;
}

// CreateNewWindow: Creates new window with Carbon window class and attributes (Carbon API)
//
// Mac Classic API Specification:
// OSErr CreateNewWindow(WindowClass windowClass, WindowAttributes windowAttributes, 
//                       const Rect *contentBounds, WindowPtr *outWindow);
//
// Parameters:
//   windowClass - Window behavior type (kDocumentWindowClass, kFloatingWindowClass, etc.)
//   windowAttributes - Window feature flags (close box, resize, zoom, etc.)
//   contentBounds - Rectangle defining window content area size and position
//   outWindow - Pointer to receive new window reference
//
// Return Value:
//   OSErr - noErr if successful, memFullErr if insufficient memory
//
// Behavior (from Mac Carbon API and Apple Sample Code):
//   - Creates window with specified class and attributes (Carbon API)
//   - Window initially hidden (must call ShowWindow to display)
//   - No automatic resource loading (unlike GetNewCWindow with WIND resources)
//   - More flexible than GetNewCWindow - allows custom classes and attributes
//   - Supports modern Carbon window features (floating, toolbars, sheets, etc.)
//   - Used for programmatically created windows vs resource-based windows
//
// Key Differences from GetNewCWindow:
//   - GetNewCWindow: Loads from WIND resource, classic Mac OS window types
//   - CreateNewWindow: Programmatic creation, Carbon window classes/attributes
//   - GetNewCWindow: Limited to standard document/dialog window types
//   - CreateNewWindow: Supports floating windows, toolbars, sheets, drawers
//   - GetNewCWindow: Automatic window positioning from WIND resource
//   - CreateNewWindow: Manual positioning via contentBounds parameter
//
// Window Classes:
//   kDocumentWindowClass - Standard document window with title bar
//   kFloatingWindowClass - Floating palette/utility window
//   kModalDialogClass - Modal dialog window
//   kToolbarWindowClass - Toolbar window
//
// Typical Usage (from Apple Sample Code):
//   Rect boundsRect = {150, 110, 570, 730};
//   CreateNewWindow(kFloatingWindowClass, kWindowStandardFloatingAttributes, 
//                   &boundsRect, &myWindow);
//   ShowWindow(myWindow);
//
// Version Compatibility: Carbon, Mac OS 8.5+, Mac OS X
//
// Parameters:
//   windowClass - WindowClass value specifying window type and behavior
//   windowAttributes - Attribute flags for window features
//   contentBounds - Rectangle for window content area (global coordinates)
//   outWindow - Pointer to receive new window pointer
//
// Return Value:
//   OSErr - noErr if successful, paramErr if invalid parameters, memFullErr if insufficient memory
//
// Behavior (from Carbon documentation):
//   - Creates new window using Carbon window class system
//   - More flexible than NewCWindow with attribute-based configuration
//   - Window created but not automatically shown (use ShowWindow)
//   - Carbon-specific function with enhanced error handling
//
// Version Compatibility: Carbon only (Mac OS 8.5+, Mac OS X)
OSErr CreateNewWindow(short windowClass, short windowAttributes, const Rect *contentBounds, WindowPtr *outWindow)
{
    bool shouldCreateNonFocusable = false;
    const bool hasCloseBox = (windowAttributes & kWindowCloseBoxAttribute) != 0;

    if (!contentBounds || !outWindow) {
        printf("CreateNewWindow: Invalid parameters\n");
        return paramErr;
    }
    
    *outWindow = NULL;
    
    // Calculate window dimensions from content bounds
    int x = contentBounds->left;
    int y = contentBounds->top;
    int w = contentBounds->right - contentBounds->left;
    int h = contentBounds->bottom - contentBounds->top;
    int displayHeight = h;
    
    // WINDOW ATTRIBUTES DOCUMENTATION:
    // windowAttributes parameter controls window features via bit flags:
    // - kWindowCloseBoxAttribute (0x0001): Include close box/button
    // - kWindowHorizontalZoomAttribute (0x0002): Horizontal zoom box
    // - kWindowVerticalZoomAttribute (0x0004): Vertical zoom box
    // - kWindowResizableAttribute (0x0008): Resize capability
    // - kWindowCollapseBoxAttribute (0x0010): Collapse box (minimize button)
    // - kWindowNoActivatesAttribute (0x0020): Don't activate on click
    // - kWindowNoUpdatesAttribute (0x0040): Don't send update events
    // - kWindowOpaqueForEventsAttribute (0x0080): Opaque for mouse events
    // - kWindowNoShadowAttribute (0x0200): No drop shadow
    //
    // Common combinations:
    // - kWindowStandardFloatingAttributes (9) = kWindowCloseBoxAttribute | kWindowCollapseBoxAttribute
    // - kWindowStandardDocumentAttributes = close | collapse | resize | zoom boxes
    //
    // Current attribute support:
    // - kWindowCloseBoxAttribute: respected for virtual close-box rendering/hit-testing
    //   and close-request handling.
    //
    // Remaining gaps:
    // - kWindowResizableAttribute: Should enable/disable SDL_WINDOW_RESIZABLE flag
    // - kWindowCollapseBoxAttribute: Should enable minimize button (SDL doesn't have direct equivalent)
    // - kWindowNoActivatesAttribute: Should create non-activating windows
    // - kWindowNoUpdatesAttribute: Should disable update events
    // - kWindowOpaqueForEventsAttribute: Should affect event handling behavior
    // - kWindowNoShadowAttribute: Should disable window drop shadows
    //
    // Oberin floating windows use kWindowStandardFloatingAttributes (0x09) =
    // kWindowCloseBoxAttribute | kWindowResizableAttribute
    //
    // Future enhancement: map Mac attributes to SDL window flags where possible
    
    printf("CreateNewWindow: Creating window class=%d, attributes=0x%x, bounds=(%d,%d,%d,%d)\n",
           windowClass, windowAttributes, x, y, x+w, y+h);
    
    // Build SDL window flags based on window class
    SDL_WindowFlags sdlFlags = kOberinWindowFlags;

    // Palette-style floating windows should stay mouse-interactive without
    // stealing keyboard focus from the main document window.
    // Dialog-style floating windows (no close-box attribute) need focus so
    // callers can capture dismissal clicks.
    shouldCreateNonFocusable =
        ((windowClass == kFloatingWindowClass) && hasCloseBox) ||
        ((windowAttributes & kWindowNoActivatesAttribute) != 0);

    // Floating windows use SDL_WINDOW_UTILITY to match Mac Classic palette behavior:
    // - Prevents dimming when unfocused (stays bright like Mac Classic palettes)
    // - Hides from Dock and Cmd+Tab switcher (not document windows)
    // - Marks as utility/tool window in macOS window management
    if (windowClass == kFloatingWindowClass) {
        sdlFlags |= SDL_WINDOW_UTILITY;
    }

    if (shouldCreateNonFocusable) {
        sdlFlags |= SDL_WINDOW_NOT_FOCUSABLE;
    }
    
    // Create SDL window (initially hidden)
    // Note: CreateNewWindow doesn't take a title parameter - titles set later with SetWindowTitleWithCFString
    const char* title = "";  // Empty title initially, set by application later
    SDL_Window* sdlWindow = NULL;
    SDL_Renderer* renderer = NULL;
    sdlWindow = SDL_CreateWindow(title, w, h, sdlFlags);
    if (!sdlWindow) {
        printf("CreateNewWindow: Failed to create SDL window: %s\n", SDL_GetError());
        return memFullErr;
    }
    SDL_SetWindowPosition(sdlWindow, x, y);

    if (shouldCreateNonFocusable) {
        if (!SDL_SetWindowFocusable(sdlWindow, false)) {
            printf("CreateNewWindow: Failed to set non-focusable flag: %s\n", SDL_GetError());
        }
    }
    
    // Create POMME-compatible GWorld for the window
    Rect windowRect;
    windowRect.top = 0;
    windowRect.left = 0;
    windowRect.bottom = (short)h;
    windowRect.right = (short)w;
    
    GWorldPtr gworld;
    OSErr err = NewGWorld(&gworld, 32, &windowRect, NULL, NULL, 0);
    if (err != noErr) {
        printf("CreateNewWindow: Failed to create POMME GWorld: %d\n", err);
        SDL_DestroyWindow(sdlWindow);
        return memFullErr;
    }
    
    // IDENTICAL GRAPHICS SETUP AS GetNewCWindow (without menu bar)
    // Create renderer for ALL windows (no conflicts with independent surfaces!)
    renderer = SDL_CreateRenderer(sdlWindow, NULL);
    if (!renderer) {
        printf("CreateNewWindow: Failed to create renderer: %s\n", SDL_GetError());
        DisposeGWorld(gworld);
        SDL_DestroyWindow(sdlWindow);
        return memFullErr;
    }
    
    // Keep content sizes aligned for consistent render space.
    int logicalWidth = w;
    int logicalHeight = displayHeight;

    ImGuiContext* imguiContext = NULL;
    const bool needsImGuiOverlayContext =
        (windowClass == kFloatingWindowClass) && !hasCloseBox;
    if (needsImGuiOverlayContext) {
        imguiContext = ImGui::CreateContext();
        if (imguiContext) {
            ImGui::SetCurrentContext(imguiContext);
            ImGui::StyleColorsLight();
            ConfigureImGuiContext(imguiContext);

            bool imguiInitOk = ImGui_ImplSDL3_InitForSDLRenderer(sdlWindow, renderer) &&
                               ImGui_ImplSDLRenderer3_Init(renderer);
            if (!imguiInitOk) {
                printf("CreateNewWindow: ImGui overlay initialization failed - falling back to custom rendering\n");
                ShutdownAndDestroyImGuiContext(imguiContext);
                imguiContext = NULL;
            }
        }
    }
    
    // Create independent surface for graphics content using logical dimensions (identical to GetNewCWindow)
    int contentWidth = w;
    int contentHeight = h;  // Logical dimensions
    
    SDL_Surface* surface = SDL_CreateSurface(contentWidth, contentHeight, SDL_PIXELFORMAT_ARGB8888);
    if (!surface) {
        printf("CreateNewWindow: Failed to create independent surface (%dx%d): %s\n", 
               contentWidth, contentHeight, SDL_GetError());
        if (imguiContext) {
            ShutdownAndDestroyImGuiContext(imguiContext);
        }
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(sdlWindow);
        DisposeGWorld(gworld);
        return memFullErr;
    }
    
    // Store the clean window mapping (identical to GetNewCWindow except no menu bar)
    if (windowCount < MAX_WINDOWS) {
        int mapIndex = windowCount;
        memset(&windowMap[mapIndex], 0, sizeof(windowMap[mapIndex]));

        windowMap[mapIndex].gworld = gworld;
        windowMap[mapIndex].sdlWindow = sdlWindow;
        windowMap[mapIndex].hasMenuBar = false;
        windowMap[mapIndex].windowClass = windowClass;
        windowMap[mapIndex].windowAttributes = windowAttributes;
        windowMap[mapIndex].renderer = renderer;
        windowMap[mapIndex].pommeSurface = surface;
        windowMap[mapIndex].surfaceTexture = NULL;
        windowMap[mapIndex].surfaceTextureWidth = 0;
        windowMap[mapIndex].surfaceTextureHeight = 0;
        windowMap[mapIndex].surfaceTextureDirty = true;
        windowMap[mapIndex].imguiContext = imguiContext;
        snprintf(windowMap[mapIndex].title, sizeof(windowMap[mapIndex].title), "%s", title);
        windowMap[mapIndex].initialized = true;
        windowZOrder[mapIndex] = mapIndex;
        windowCount++;
        PrewarmWindowRenderCaches(mapIndex);
        printf("CreateNewWindow: Created floating window %d - Renderer: Yes, Surface: Yes, Menus: No, ImGui: %s\n",
               windowCount,
               imguiContext ? "Yes" : "No");
    } else {
        printf("CreateNewWindow: Maximum window count exceeded\n");
        if (imguiContext) {
            ShutdownAndDestroyImGuiContext(imguiContext);
        }
        SDL_DestroySurface(surface);
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(sdlWindow);
        DisposeGWorld(gworld);
        return memFullErr;
    }
    
    *outWindow = (WindowPtr)gworld;
    return noErr;
}

DragTrackingHandlerUPP NewDragTrackingHandlerUPP(DragTrackingHandlerProcPtr userRoutine)
{
    return userRoutine;
}

// HSetVol: Sets default volume and directory for file operations
//
// Mac Classic API Specification:
// OSErr HSetVol(ConstStr255Param volName, short vRefNum, long dirID);
//
// Parameters:
//   volName - Volume name (Pascal string, can be NULL to use vRefNum)
//   vRefNum - Volume reference number
//   dirID - Directory ID within the volume
//
// Return Value:
//   OSErr - noErr if successful, nsvErr if volume not found
//
// Behavior (from Mac Classic File Manager):
//   - Sets the default volume and directory for subsequent file operations
//   - Functions like FSOpen, FSCreate use this as default location
//   - Equivalent to "cd" command but for Mac file system
//   - Used to establish working directory context
//   - NULL volName means use vRefNum to identify volume
//
// Typical Usage:
//   HSetVol(NULL, AppFSSpec.vRefNum, AppFSSpec.parID);  // Set to app directory
//   HSetVol(NULL, newVRefNum, newDirID);               // Change working directory
//
// Version Compatibility: Mac Classic, File Manager, Carbon
OSErr HSetVol(ConstStr255Param volName, short vRefNum, long dirID)
{
    // In our modern implementation, we don't need to track default volumes
    // since POMME handles file system operations differently.
    // This function serves as a no-op for compatibility but could be enhanced
    // to work with POMME's directory registration system if needed.
    
    return noErr;
}

// NewAEEventHandlerUPP: Creates Universal Procedure Pointer for Apple Event handler
//
// Mac Classic API Specification:
// AEEventHandlerUPP NewAEEventHandlerUPP(AEEventHandlerProcPtr userRoutine);
//
// Parameters:
//   userRoutine - Pointer to Apple Event handler function
//
// Return Value:
//   AEEventHandlerUPP - Universal Procedure Pointer for use with AEInstallEventHandler
//                       NULL if allocation fails
//
// Behavior (from Mac Classic Apple Event Manager):
//   - Creates UPP wrapper around user's Apple Event handler function
//   - Required for AEInstallEventHandler() in Carbon and PowerPC systems
//   - Handles calling convention differences between architectures
//   - UPP must be disposed with DisposeAEEventHandlerUPP() when done
//   - Essential for application lifecycle event handling (quit, open, etc.)
//
// Apple Event Types Typically Handled:
//   - kAEOpenApplication - Application startup
//   - kAEOpenDocuments - Document opening  
//   - kAEPrintDocuments - Document printing
//   - kAEQuitApplication - Application quit
//
// Typical Usage:
//   AEEventHandlerUPP quitUPP = NewAEEventHandlerUPP(MyHandleQuit);
//   AEInstallEventHandler(kCoreEventClass, kAEQuitApplication, quitUPP, 0, false);
//
// Version Compatibility: Mac Classic, Apple Event Manager, Carbon
AEEventHandlerUPP NewAEEventHandlerUPP(AEEventHandlerProcPtr userRoutine)
{
    if (!userRoutine) {
        printf("NewAEEventHandlerUPP: NULL user routine pointer\n");
        return NULL;
    }
    
    printf("NewAEEventHandlerUPP: Creating UPP for Apple Event handler\n");
    
    // In our modern implementation, we can directly return the function pointer
    // since we don't need PowerPC/68K calling convention conversion
    // The function pointer serves as its own UPP in modern systems
    return (AEEventHandlerUPP)userRoutine;
}

// AEInstallEventHandler: Installs Apple Event handler in application's dispatch table
//
// Mac Classic API Specification:
// OSErr AEInstallEventHandler(OSType theAEEventClass, OSType theAEEventID, 
//                             AEEventHandlerUPP handler, long handlerRefcon, 
//                             Boolean isSysHandler);
//
// Parameters:
//   theAEEventClass - Apple Event class (e.g., kCoreEventClass)
//   theAEEventID - Apple Event ID (e.g., kAEQuitApplication, kAEOpenApplication)
//   handler - Universal Procedure Pointer to handler function
//   handlerRefcon - Reference constant passed to handler (application data)
//   isSysHandler - true for system handlers, false for application handlers
//
// Return Value:
//   OSErr - noErr if successful, error code if installation fails
//
// Behavior (from Apple Event Manager):
//   - Adds handler entry to application's Apple Event dispatch table
//   - Handler called when matching Apple Event received
//   - Replaces any existing handler for same class/ID combination
//   - Essential for application lifecycle event handling
//   - Handlers must be UPPs created with NewAEEventHandlerUPP()
//
// Common Event Types Installed:
//   kAEOpenApplication - Application startup without documents
//   kAEOpenDocuments - Open document files
//   kAEPrintDocuments - Print document files  
//   kAEQuitApplication - Application quit request
//
// Typical Usage:
//   AEEventHandlerUPP quitUPP = NewAEEventHandlerUPP(MyQuitHandler);
//   AEInstallEventHandler(kCoreEventClass, kAEQuitApplication, quitUPP, 0, false);
//
// Version Compatibility: Mac Classic, Apple Event Manager, Carbon
OSErr AEInstallEventHandler(OSType theAEEventClass, OSType theAEEventID, AEEventHandlerUPP handler, long handlerRefcon, Boolean isSysHandler)
{
    printf("AEInstallEventHandler: Installing handler for class='%c%c%c%c' ID='%c%c%c%c'\n",
           (char)(theAEEventClass >> 24), (char)(theAEEventClass >> 16), 
           (char)(theAEEventClass >> 8), (char)(theAEEventClass),
           (char)(theAEEventID >> 24), (char)(theAEEventID >> 16),
           (char)(theAEEventID >> 8), (char)(theAEEventID));
    
    if (!handler) {
        printf("AEInstallEventHandler: NULL handler UPP\n");
        return paramErr;
    }
    
    // In our modern implementation, we don't need to maintain an Apple Event dispatch table
    // since our AEProcessAppleEvent() function in MissingFunctionality.c already handles
    // the core application lifecycle events (quit, open, etc.) directly.
    // 
    // This function serves as a registration mechanism for compatibility,
    // but the actual event handling is done by our existing AEProcessAppleEvent() implementation.
    
    return noErr;
}

// Gestalt: Provides information about system capabilities and features
//
// Mac Classic API Specification:
// OSErr Gestalt(OSType selector, long *response);
//
// Parameters:
//   selector - Four-character code identifying information to query
//   response - Pointer to long to receive response value
//
// Return Value:
//   OSErr - noErr if successful, gestaltUnknownErr if selector not supported
//
// Behavior (from Mac Classic Gestalt Manager and Apple Sample Code):
//   - Returns system capability information based on selector
//   - Different selectors return different types of information
//   - Essential for feature detection and compatibility checking
//   - Applications use results to enable/disable features
//
// Common Selectors:
//   gestaltSystemVersion - System version in BCD format
//   gestaltQuickdrawVersion - QuickDraw version and features
//   gestaltAppleEventsAttr - Apple Events availability
//   gestaltMenuMgrAttr - Menu Manager features
//
// System Version Format (gestaltSystemVersion):
//   - BCD encoded: 0x1040 = System 10.4.0 (Mac OS X 10.4)
//   - Pre-X versions: 0x0902 = Mac OS 9.0.2
//   - Threshold: 0x1000 = Mac OS X 10.0.0 (usingX = true)
//
// Typical Usage:
//   long version;
//   if (Gestalt(gestaltSystemVersion, &version) == noErr) {
//       if (version >= 0x1000) { /* Mac OS X features available */ }
//   }
//
// Version Compatibility: Mac Classic, Gestalt Manager, Carbon
OSErr Gestalt(OSType selector, long *response)
{
    if (!response) {
        printf("Gestalt: NULL response pointer\n");
        return paramErr;
    }
    
    printf("Gestalt: Querying selector '%c%c%c%c'\n",
           (char)(selector >> 24), (char)(selector >> 16), 
           (char)(selector >> 8), (char)(selector));
    
    switch (selector) {
        case 'sysv':  // gestaltSystemVersion - System version detection
            // Return modern macOS version to ensure we're detected as Mac OS X
            // Format: BCD encoded version number
            // We'll return 0x1520 representing macOS 15.2.0 (modern enough for all features)
            *response = 0x1520;  // macOS 15.2.0 in BCD format
            printf("Gestalt: gestaltSystemVersion = 0x%04lX (macOS 15.2.0)\n", *response);
            break;
            
        case 'qdcd':  // gestaltQuickdrawVersion - QuickDraw capabilities
            *response = 0x0200;  // QuickDraw 2.0 (Color QuickDraw)
            printf("Gestalt: gestaltQuickdrawVersion = 0x%04lX\n", *response);
            break;
            
        case 'aevt':  // gestaltAppleEventsAttr - Apple Events support
            *response = (1L << 0);  // gestaltAppleEventsPresent bit set
            printf("Gestalt: gestaltAppleEventsAttr = 0x%08lX (Apple Events present)\n", *response);
            break;
            
        case 'menu':  // gestaltMenuMgrAttr - Menu Manager features  
            *response = (1L << 1);  // gestaltMenuMgrAquaLayoutMask bit set
            printf("Gestalt: gestaltMenuMgrAttr = 0x%08lX (Aqua layout)\n", *response);
            break;
            
        default:
            printf("Gestalt: Unknown selector '%c%c%c%c', returning 0\n",
                   (char)(selector >> 24), (char)(selector >> 16), 
                   (char)(selector >> 8), (char)(selector));
            *response = 0;
            return -5550;  // gestaltUnknownErr constant
    }
    
    return noErr;
}

// NewModalFilterUPP: Creates Universal Procedure Pointer for modal dialog filter
//
// Mac Classic API Specification:
// ModalFilterUPP NewModalFilterUPP(ModalFilterProcPtr userRoutine);
//
// Parameters:
//   userRoutine - Pointer to modal dialog filter function
//
// Return Value:
//   ModalFilterUPP - Universal Procedure Pointer for use with ModalDialog()
//                    NULL if userRoutine is NULL
//
// Behavior (from Mac Classic Dialog Manager):
//   - Creates UPP wrapper around user's modal dialog filter function
//   - Required for ModalDialog() calls in Carbon and PowerPC systems
//   - Filter function called for each event during modal dialog display
//   - Allows application to handle special keys, shortcuts, or custom behavior
//   - UPP should be disposed with DisposeModalFilterUPP() when done
//
// Filter Function Signature:
//   Boolean filter(DialogPtr dialog, EventRecord *event, short *itemHit)
//   - Returns true if event was handled by filter
//   - Returns false to let dialog handle event normally
//   - Can modify itemHit to simulate button clicks
//
// Typical Usage:
//   ModalFilterUPP filterUPP = NewModalFilterUPP(MyDialogFilter);
//   ModalDialog(filterUPP, &itemHit);
//   // Handle dialog result based on itemHit
//
// Version Compatibility: Mac Classic, Dialog Manager, Carbon
ModalFilterUPP NewModalFilterUPP(ModalFilterProcPtr userRoutine)
{
    if (!userRoutine) {
        printf("NewModalFilterUPP: NULL user routine pointer\n");
        return NULL;
    }
    
    // In our modern implementation, we can directly return the function pointer
    // since we don't need PowerPC/68K calling convention conversion
    // The function pointer serves as its own UPP in modern systems
    return (ModalFilterUPP)userRoutine;
}

// Event and Window Function Stubs
void GlobalToLocal(Point *pt)
{
    if (!pt) {
        printf("GlobalToLocal: NULL point parameter\n");
        return;
    }
    
    // Get current graphics port from POMME
    CGrafPtr currentPort;
    GDHandle device;
    GetGWorld(&currentPort, &device);
    
    if (!currentPort) {
        printf("GlobalToLocal: No current port set\n");
        return;
    }
    
    // Find SDL window for current graphics port
    SDL_Window* window = FindSDLWindow((GWorldPtr)currentPort);
    if (!window) {
        printf("GlobalToLocal: No SDL window found for current port\n");
        return;
    }
    
    // Get window's position on screen
    int windowX, windowY;
    {
        SDL_GetWindowPosition(window, &windowX, &windowY);
    }
    
    int topInset = WindowHasMenuBar((GWorldPtr)currentPort) ? MENU_BAR_HEIGHT : 0;
    
    // Convert to local coordinates (reverse of LocalToGlobal)
    pt->h -= windowX;
    pt->v -= windowY + topInset;
}

// FindWindow: Hit-test global screen coordinates against all windows
// Returns window part code (inContent, inDrag, inGoAway, etc.) and sets *window
// Used for routing mouse clicks to appropriate window regions and handlers
short FindWindow(Point thePoint, WindowPtr *window)
{
    // Initialize output parameter
    if (window) {
        *window = NULL;
    }
    
    if (gSimulateMenuBarClick && gHasMenuSelection) {
        gSimulateMenuBarClick = false;  // Reset flag after use
        return inMenuBar;  // Traditional Mac Classic code will call MenuSelect()
    }

    if (gSimulateMenuBarClick && !gHasMenuSelection) {
        // Defensive cleanup: never force inMenuBar without an actual pending selection.
        gSimulateMenuBarClick = false;
    }

    
    // Test windows in proper z-order (frontmost first)
    for (int z = 0; z < windowCount; z++) {
        int i = windowZOrder[z];  // Get window index from z-order
        if (i < 0 || i >= windowCount || !windowMap[i].initialized) {
            continue;
        }
        SDL_Window* sdlWindow = windowMap[i].sdlWindow;
        if (!sdlWindow) continue;
        
        // Get window position and size
        int winX, winY, winW, winH;
        {
            unsigned long long windowFlags = SDL_GetWindowFlags(sdlWindow);
            if (windowFlags & SDL_WINDOW_HIDDEN) {
                continue;
            }
            SDL_GetWindowPosition(sdlWindow, &winX, &winY);
            SDL_GetWindowSize(sdlWindow, &winW, &winH);
        }
        
        // Test if global coordinates are within this window's screen bounds
        if (thePoint.h >= winX && thePoint.h < winX + winW &&
            thePoint.v >= winY && thePoint.v < winY + winH) {
            
            // Set the window output parameter
            if (window) {
                *window = (WindowPtr)windowMap[i].gworld;
            }
            
            // Convert global coordinates to window-relative for hit region testing
            int localX = thePoint.h - winX;
            int localY = thePoint.v - winY;
            
            bool hasMenuBar = windowMap[i].hasMenuBar;
            int topInset = hasMenuBar ? MENU_BAR_HEIGHT : 0;
            int titleBarHeight = 0;
            int dragRegionTop = 0;
            int dragRegionHeight = 0;
            if (dragRegionHeight <= 0 && titleBarHeight > 0) {
                dragRegionTop = 0;
                dragRegionHeight = titleBarHeight;
            }
            
            // Menu bar region (for main windows only)
            bool localMenuBarHit = hasMenuBar && localY >= 0 && localY < MENU_BAR_HEIGHT;
            if (localMenuBarHit) {
                return inMenuBar;  // TODO: Define inMenuBar constant
            }
            
            bool hasVirtualCloseBox = false;
            if (titleBarHeight > 0 && hasVirtualCloseBox) {
                int closeBoxTop = (titleBarHeight - VIRTUAL_WINDOW_CLOSEBOX_SIZE) / 2;
                if (closeBoxTop < 0) {
                    closeBoxTop = 0;
                }
                int closeBoxBottom = closeBoxTop + VIRTUAL_WINDOW_CLOSEBOX_SIZE;

                if (localX >= VIRTUAL_WINDOW_CLOSEBOX_LEFT_OFFSET &&
                    localX < VIRTUAL_WINDOW_CLOSEBOX_LEFT_OFFSET + VIRTUAL_WINDOW_CLOSEBOX_SIZE &&
                    localY >= closeBoxTop && localY < closeBoxBottom) {
                    return inGoAway;
                }
            }

            if (dragRegionHeight > 0 &&
                localY >= dragRegionTop &&
                localY < dragRegionTop + dragRegionHeight) {
                return inDrag;
            }
            
            if (localY >= topInset) {
                // Oberin does not currently implement inGrow resize tracking in
                // DoMouseDown(). Returning inGrow here drops lower-right content clicks
                // (for example the chat/text-log down arrow), so route these hits
                // through content dispatch until resize behavior is explicitly wired.
                return inContent;
            }
        }
    }
    
    // No window found at the specified point
    
// No window hit - clicked on desktop
    return inDesk;
}

static bool DragManager_WindowHasTrackingHandler(WindowPtr window)
{
    if (!window)
    {
        return false;
    }

    int windowIndex = FindWindowIndex((GWorldPtr)window);
    if (windowIndex < 0 || windowIndex >= windowCount || !windowMap[windowIndex].initialized)
    {
        return false;
    }

    return windowMap[windowIndex].dragTrackingHandler != NULL;
}

static bool DragManager_WindowHasReceiveHandler(WindowPtr window)
{
    if (!window)
    {
        return false;
    }

    int windowIndex = FindWindowIndex((GWorldPtr)window);
    if (windowIndex < 0 || windowIndex >= windowCount || !windowMap[windowIndex].initialized)
    {
        return false;
    }

    return windowMap[windowIndex].dragReceiveHandler != NULL;
}

static void DragManager_InvokeTracking(WindowPtr window, DragTrackingMessage message, DragRef dragRef)
{
    if (!window)
    {
        return;
    }

    int windowIndex = FindWindowIndex((GWorldPtr)window);
    if (windowIndex < 0 || windowIndex >= windowCount || !windowMap[windowIndex].initialized)
    {
        return;
    }

    DragTrackingHandlerUPP trackingHandler = windowMap[windowIndex].dragTrackingHandler;
    if (!trackingHandler)
    {
        return;
    }

    (void)trackingHandler(message, window, windowMap[windowIndex].dragTrackingRefCon, dragRef);
}

static void DragManager_InvokeReceive(WindowPtr window, DragRef dragRef)
{
    if (!window)
    {
        return;
    }

    int windowIndex = FindWindowIndex((GWorldPtr)window);
    if (windowIndex < 0 || windowIndex >= windowCount || !windowMap[windowIndex].initialized)
    {
        return;
    }

    DragReceiveHandlerUPP receiveHandler = windowMap[windowIndex].dragReceiveHandler;
    if (!receiveHandler)
    {
        return;
    }

    (void)receiveHandler(window, windowMap[windowIndex].dragReceiveRefCon, dragRef);
}

static WindowPtr DragManager_ResolveTrackedWindowAtPoint(Point globalPoint)
{
    WindowPtr hitWindow = NULL;
    short hitPart = FindWindow(globalPoint, &hitWindow);

    if (hitPart != inContent && hitPart != inDrag)
    {
        return NULL;
    }

    if (!hitWindow)
    {
        return NULL;
    }

    if (!DragManager_WindowHasTrackingHandler(hitWindow) && !DragManager_WindowHasReceiveHandler(hitWindow))
    {
        return NULL;
    }

    return hitWindow;
}

static void DragManager_UpdateTrackingAtPoint(Point globalPoint)
{
    if (!gDragSession.active)
    {
        return;
    }

    gDragSession.currentGlobalPoint = globalPoint;

    WindowPtr nextHoverWindow = DragManager_ResolveTrackedWindowAtPoint(globalPoint);
    WindowPtr previousHoverWindow = gDragSession.hoverWindow;

    if (previousHoverWindow != nextHoverWindow)
    {
        if (previousHoverWindow && DragManager_WindowHasTrackingHandler(previousHoverWindow))
        {
            DragManager_InvokeTracking(previousHoverWindow, kDragTrackingLeaveWindow, gDragSession.dragRef);
        }

        if (nextHoverWindow && DragManager_WindowHasTrackingHandler(nextHoverWindow))
        {
            DragManager_InvokeTracking(nextHoverWindow, kDragTrackingEnterWindow, gDragSession.dragRef);
        }
    }

    gDragSession.hoverWindow = nextHoverWindow;

    if (gDragSession.hoverWindow && DragManager_WindowHasTrackingHandler(gDragSession.hoverWindow))
    {
        DragManager_InvokeTracking(gDragSession.hoverWindow, kDragTrackingInWindow, gDragSession.dragRef);
    }
}

static void DragManager_EndActiveSession(bool cancelled)
{
    if (!gDragSession.active)
    {
        return;
    }

    WindowPtr sourceWindow = gDragSession.sourceWindow;
    WindowPtr hoverWindow = gDragSession.hoverWindow;
    DragRef dragRef = gDragSession.dragRef;
    int sourceWindowIndexForRepaint = -1;
    int hoverWindowIndexForRepaint = -1;
    if (sourceWindow)
    {
        sourceWindowIndexForRepaint = FindWindowIndex((GWorldPtr)sourceWindow);
    }
    if (hoverWindow)
    {
        hoverWindowIndexForRepaint = FindWindowIndex((GWorldPtr)hoverWindow);
    }

    if (hoverWindow && DragManager_WindowHasTrackingHandler(hoverWindow))
    {
        DragManager_InvokeTracking(hoverWindow, kDragTrackingLeaveWindow, dragRef);
    }

    if (!cancelled && hoverWindow && DragManager_WindowHasReceiveHandler(hoverWindow))
    {
        DragManager_InvokeReceive(hoverWindow, dragRef);
    }

    if (sourceWindow && DragManager_WindowHasTrackingHandler(sourceWindow))
    {
        DragManager_InvokeTracking(sourceWindow, kDragTrackingLeaveHandler, dragRef);
    }

    gDragSession.active = false;
    gDragSession.sourceWindow = NULL;
    gDragSession.hoverWindow = NULL;
    gDragSession.startGlobalPoint.h = 0;
    gDragSession.startGlobalPoint.v = 0;
    gDragSession.currentGlobalPoint.h = 0;
    gDragSession.currentGlobalPoint.v = 0;
    gDragSession.dragRef = NULL;

    if (dragRef)
    {
        OpaqueDragRef* dragImpl = (OpaqueDragRef*)dragRef;
        if (dragImpl->deferredDispose)
        {
            free(dragImpl);
        }
    }

    if (!gImGuiMenuInteractionActive)
    {
        gImGuiMouseCaptured = false;
    }

    if (sourceWindowIndexForRepaint >= 0 &&
        sourceWindowIndexForRepaint < windowCount &&
        windowMap[sourceWindowIndexForRepaint].initialized)
    {
        RenderWindowContent(sourceWindowIndexForRepaint);
    }
    if (hoverWindowIndexForRepaint >= 0 &&
        hoverWindowIndexForRepaint != sourceWindowIndexForRepaint &&
        hoverWindowIndexForRepaint < windowCount &&
        windowMap[hoverWindowIndexForRepaint].initialized)
    {
        RenderWindowContent(hoverWindowIndexForRepaint);
    }
}

static Point DragManager_GetCurrentGlobalMousePoint(void)
{
    Point globalPoint = {0, 0};
    float localX = 0.0f;
    float localY = 0.0f;
    SDL_Window* mouseWindow = SDL_GetMouseFocus();

    if (!mouseWindow)
    {
        mouseWindow = SDL_GetKeyboardFocus();
    }

    SDL_GetMouseState(&localX, &localY);

    if (mouseWindow)
    {
        int windowX = 0;
        int windowY = 0;
        GetWindowGlobalOriginForInput(mouseWindow, &windowX, &windowY);
        globalPoint.h = (short)(windowX + localX);
        globalPoint.v = (short)(windowY + localY);
    }
    else
    {
        globalPoint.h = (short)localX;
        globalPoint.v = (short)localY;
    }

    return globalPoint;
}

static bool DragManager_GetGlobalPointForSDLEvent(const SDL_Event* sdlEvent, Point* outGlobalPoint)
{
    if (!sdlEvent || !outGlobalPoint)
    {
        return false;
    }

    float localX = 0.0f;
    float localY = 0.0f;
    if (!GetEventLocalCoordinates(sdlEvent, &localX, &localY))
    {
        return false;
    }

    SDL_Window* eventWindow = SDL_GetWindowFromEvent(sdlEvent);
    if (!eventWindow)
    {
        switch (sdlEvent->type)
        {
            case SDL_EVENT_MOUSE_BUTTON_DOWN:
            case SDL_EVENT_MOUSE_BUTTON_UP:
                eventWindow = SDL_GetWindowFromID(sdlEvent->button.windowID);
                break;
            case SDL_EVENT_MOUSE_MOTION:
                eventWindow = SDL_GetWindowFromID(sdlEvent->motion.windowID);
                break;
            case SDL_EVENT_MOUSE_WHEEL:
                eventWindow = SDL_GetWindowFromID(sdlEvent->wheel.windowID);
                break;
            default:
                break;
        }
    }

    if (eventWindow)
    {
        int windowX = 0;
        int windowY = 0;
        GetWindowGlobalOriginForInput(eventWindow, &windowX, &windowY);
        outGlobalPoint->h = (short)(windowX + localX);
        outGlobalPoint->v = (short)(windowY + localY);
    }
    else
    {
        outGlobalPoint->h = (short)localX;
        outGlobalPoint->v = (short)localY;
    }

    return true;
}

static void DragManager_HandleSDLEvent(const SDL_Event* sdlEvent)
{
    if (!gDragSession.active || !sdlEvent)
    {
        return;
    }

    Point eventGlobalPoint = gDragSession.currentGlobalPoint;
    (void)DragManager_GetGlobalPointForSDLEvent(sdlEvent, &eventGlobalPoint);

    switch (sdlEvent->type)
    {
        case SDL_EVENT_MOUSE_MOTION:
            DragManager_UpdateTrackingAtPoint(eventGlobalPoint);
            break;

        case SDL_EVENT_MOUSE_BUTTON_DOWN:
            if (sdlEvent->button.button == SDL_BUTTON_LEFT)
            {
                DragManager_UpdateTrackingAtPoint(eventGlobalPoint);
            }
            break;

        case SDL_EVENT_MOUSE_BUTTON_UP:
            if (sdlEvent->button.button == SDL_BUTTON_LEFT)
            {
                DragManager_UpdateTrackingAtPoint(eventGlobalPoint);
                DragManager_EndActiveSession(false);
            }
            break;

        case SDL_EVENT_WINDOW_FOCUS_LOST:
        case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
        case SDL_EVENT_QUIT:
            DragManager_EndActiveSession(true);
            break;

        default:
            break;
    }
}

void DragManager_ServiceFrame(void)
{
    if (!gDragSession.active)
    {
        return;
    }

    Point currentGlobalPoint = DragManager_GetCurrentGlobalMousePoint();
    DragManager_UpdateTrackingAtPoint(currentGlobalPoint);

    if (!Button())
    {
        DragManager_EndActiveSession(false);
        return;
    }

    // Drive drag affordance animation even when no toolbox ports are damaged.
    int sourceWindowIndex = -1;
    int hoverWindowIndex = -1;
    if (gDragSession.sourceWindow)
    {
        sourceWindowIndex = FindWindowIndex((GWorldPtr)gDragSession.sourceWindow);
    }
    if (gDragSession.hoverWindow)
    {
        hoverWindowIndex = FindWindowIndex((GWorldPtr)gDragSession.hoverWindow);
    }

    if (sourceWindowIndex >= 0 &&
        sourceWindowIndex < windowCount &&
        windowMap[sourceWindowIndex].initialized)
    {
        RenderWindowContent(sourceWindowIndex);
    }
    if (hoverWindowIndex >= 0 &&
        hoverWindowIndex != sourceWindowIndex &&
        hoverWindowIndex < windowCount &&
        windowMap[hoverWindowIndex].initialized)
    {
        RenderWindowContent(hoverWindowIndex);
    }
}

void DragManager_HandleCancel(void)
{
    DragManager_EndActiveSession(true);
}

Boolean DragManager_GetActiveGlobalPoint(Point *outPoint)
{
    if (!outPoint || !gDragSession.active)
    {
        return false;
    }

    *outPoint = gDragSession.currentGlobalPoint;
    return true;
}

static bool TrackLeftButtonEventWatch(void* userdata, SDL_Event* event)
{
    (void)userdata;

    if (event == NULL)
    {
        return true;
    }

    switch (event->type)
    {
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
            if (event->button.button == SDL_BUTTON_LEFT)
            {
                gTrackedLeftButtonDown = true;
            }
            break;

        case SDL_EVENT_MOUSE_BUTTON_UP:
            if (event->button.button == SDL_BUTTON_LEFT)
            {
                gTrackedLeftButtonDown = false;
            }
            break;

        case SDL_EVENT_WINDOW_FOCUS_LOST:
            // Prevent stale "stuck down" state when pointer-up happens off-window.
            gTrackedLeftButtonDown = false;
            break;

        default:
            break;
    }

    return true;
}

static void EnsureLeftButtonEventWatchInstalled(void)
{
    if (gLeftButtonEventWatchInstalled)
    {
        return;
    }

    SDL_AddEventWatch(TrackLeftButtonEventWatch, NULL);
    gLeftButtonEventWatchInstalled = true;
}

// tb_Button: Returns immediate mouse button state (Mac Classic API compatible)
// Mimics hardware-level polling behavior exactly like original Mac Classic Button()
// Returns true if any mouse button is currently pressed, false otherwise
// Can be used in tight loops without consuming events from main event loop
Boolean tb_Button(void)
{
    EnsureLeftButtonEventWatchInstalled();

    // Pump current device state without dequeuing SDL events. This preserves
    // WaitNextEvent queue semantics and avoids click loss in nested loops.
    SDL_PumpEvents();

    const bool hardwareLeftDown = (SDL_GetMouseState(NULL, NULL) & SDL_BUTTON_LMASK) != 0;
    if (!hardwareLeftDown)
    {
        // Hardware-up should always win to avoid stale held-loop states.
        gTrackedLeftButtonDown = false;
    }

    return (hardwareLeftDown || gTrackedLeftButtonDown) ? true : false;
}

// MenuKey: Maps keyboard characters to menu items with keyboard equivalents
//
// Mac Classic API Specification:
// FUNCTION MenuKey(ch: CHAR): LONGINT;
// pascal long MenuKey(short ch);
//
// Parameters:
//   ch - The character code from a key-down event (usually Command-key combinations)
//        Character should be the actual character, not the key code
//
// Return Value:
//   long - Same format as MenuSelect return value
//          High 16 bits: Menu ID of matching menu (0 if no match)
//          Low 16 bits: Item number of matching menu item (0 if no match)
//          Returns 0 if no menu item matches the character
//
// Behavior (from Mac Toolbox Essentials and Inside Macintosh):
//   - Maps keyboard characters to menu items that have keyboard equivalents
//   - Searches through all menus in the current menu bar
//   - Compares input character with keyboard equivalent of each menu item
//   - Returns first matching menu item found
//   - Does NOT execute menu command - only identifies it
//   - Handles Command-key combinations (menu shortcuts)
//   - Matches are case-insensitive for alphabetic characters
//
// Typical Usage:
//   case keyDown:
//       if ((theEvent.modifiers & cmdKey) != 0) {
//           menuResult = MenuKey(theChar);
//           if (menuResult != 0) {
//               HandleMenuChoice(menuResult);
//           }
//       }
//
// Version Compatibility: Mac System 1+, Carbon, Mac OS X
long MenuKey(CharParameter ch)
{
    // Convert to lowercase for case-insensitive matching (Mac Classic behavior)
    char searchChar = (ch >= 'A' && ch <= 'Z') ? (ch + 32) : ch;
    
    // Search through all loaded menus
    for (int menuIndex = 0; menuIndex < gMenuCount; menuIndex++) {
        MacMenuData* menuData = &gMenuData[menuIndex];
        
        // Search through all items in this menu
        for (int itemIndex = 0; itemIndex < menuData->itemCount; itemIndex++) {
            MacMenuItemData* item = &menuData->items[itemIndex];
            
            // Skip disabled items (Mac Classic behavior - only enabled items respond to shortcuts)
            if (!item->enabled) {
                continue;
            }
            
            // Skip items without shortcuts
            if (item->shortcut == 0) {
                continue;
            }
            
            // Convert shortcut to lowercase for case-insensitive comparison
            char itemShortcut = (item->shortcut >= 'A' && item->shortcut <= 'Z') ? 
                               (item->shortcut + 32) : item->shortcut;
            
            // Check for match
            if (itemShortcut == searchChar) {
                // Found a match! Return Mac Classic format: (menuID << 16) | itemNumber
                // Item numbers are 1-based in Mac Classic
                long result = (((long)menuData->menuID) << 16) | ((long)(itemIndex + 1));
                return result;
            }
        }
    }
    
    // Check submenus as well (for completeness)
    for (int menuIndex = 0; menuIndex < gMenuCount; menuIndex++) {
        MacMenuData* menuData = &gMenuData[menuIndex];
        
        if (menuData->isSubmenu) {
            for (int itemIndex = 0; itemIndex < menuData->itemCount; itemIndex++) {
                MacMenuItemData* item = &menuData->items[itemIndex];
                
                // Skip disabled items
                if (!item->enabled) {
                    continue;
                }
                
                // Skip items without shortcuts
                if (item->shortcut == 0) {
                    continue;
                }
                
                // Convert shortcut to lowercase for case-insensitive comparison
                char itemShortcut = (item->shortcut >= 'A' && item->shortcut <= 'Z') ? 
                                   (item->shortcut + 32) : item->shortcut;
                
                // Check for match
                if (itemShortcut == searchChar) {
                    // Found match in submenu
                    long result = (((long)menuData->menuID) << 16) | ((long)(itemIndex + 1));
                    return result;
                }
            }
        }
    }
    
    // No match found
    return 0;
}

// GetMenu: Loads a menu from a MENU resource
//
// Mac Classic API Specification:
// FUNCTION GetMenu(resourceID: INTEGER): MenuHandle;
// MenuHandle GetMenu(short resourceID);
//
// Parameters:
//   resourceID - The resource ID of the menu resource ('MENU') to retrieve
//
// Return Value:
//   MenuHandle - Handle to the menu data structure
//   Returns NULL if menu resource cannot be found or loaded
//
// Behavior (from Inside Macintosh Volume III and Mac Toolbox Essentials):
//   - Loads a menu resource ('MENU') from current resource file chain
//   - Creates a menu data structure in memory from resource template
//   - Menu is loaded but NOT inserted into menu bar automatically
//   - Applications must call InsertMenu() to add menu to menu bar
//   - Returned handle can be used with other Menu Manager functions
//
// Error Conditions:
//   - Returns NULL if menu resource with specified ID does not exist
//   - Returns NULL if insufficient memory to load menu resource
//   - Returns NULL if resource file cannot be accessed
//
// Implementation Requirements:
//   - Menu resource must be of type 'MENU'
//   - Resource must be accessible in current resource search path
//   - Caller responsible for memory management of returned handle
//
// Version Compatibility: Mac System 7+, Carbon, Mac OS X
MenuHandle GetMenu(short resourceID)
{
    printf("GetMenu: Loading MENU resource %d\n", resourceID);
    
    // Check if already loaded
    for (int i = 0; i < gMenuCount; i++) {
        if (gMenuData[i].menuID == resourceID) {
            printf("GetMenu: Menu %d already loaded\n", resourceID);
            return (MenuHandle)&gMenuData[i];
        }
    }
    
    // Get hex data for this resource
    const char* hexData = GetMenuResourceHex(resourceID);
    if (!hexData) {
        printf("GetMenu: No hex data for MENU resource %d\n", resourceID);
        return NULL;
    }
    
    // Parse the hex data into menu structure
    if (gMenuCount >= kMaxLoadedMenus) {
        printf("GetMenu: Too many menus loaded (max %d)\n", kMaxLoadedMenus);
        return NULL;
    }
    
    MacMenuData* menu = &gMenuData[gMenuCount];
    int pos = 0;
    
    // Parse menu header
    menu->menuID = ParseHexShort(hexData, &pos);         // Bytes 0-1: Menu ID
    pos += 16;  // Skip bytes 2-9 (attributes)           // Bytes 2-9: Menu attributes
    menu->enableFlags = ParseHexLong(hexData, &pos);     // Bytes 10-13: Enable flags
    
    // Parse menu title
    int titleLen = ParseHexByte(hexData, &pos);
    for (int i = 0; i < titleLen && i < 255; i++) {
        menu->title[i] = (char)ParseHexByte(hexData, &pos);
    }
    menu->title[titleLen] = '\0';
    
    // Parse menu items
    menu->itemCount = 0;
    while (pos < (int)strlen(hexData) && menu->itemCount < 32) {
        // Check if we have enough hex data for an item
        if (pos + 2 >= (int)strlen(hexData)) break;
        
        int itemLen = ParseHexByte(hexData, &pos);
        if (itemLen == 0) break;  // End of items
        
        // Parse item text
        for (int i = 0; i < itemLen && i < 255; i++) {
            menu->items[menu->itemCount].text[i] = (char)ParseHexByte(hexData, &pos);
        }
        menu->items[menu->itemCount].text[itemLen] = '\0';
        
        // Parse Mac Classic MENU item format (4 bytes after Pascal title):
        // iconOrScript + keyEqOrKind + markOrSubmenuID + style
        unsigned char iconOrScript = ParseHexByte(hexData, &pos);     // Icon number or script code
        unsigned char keyEqOrKind = ParseHexByte(hexData, &pos);      // Key equivalent or 0x1B for submenu
        unsigned char markOrSubmenuID = ParseHexByte(hexData, &pos);  // Mark character or submenu ID
        unsigned char style = ParseHexByte(hexData, &pos);            // Text style flags
        
        // Detect hierarchical menu items: keyEqOrKind 0x1B indicates submenu
        if (keyEqOrKind == 0x1B) {
            menu->items[menu->itemCount].isSubmenu = true;
            menu->items[menu->itemCount].submenuID = markOrSubmenuID;  // Submenu ID is in mark field
            menu->items[menu->itemCount].shortcut = 0;  // No keyboard shortcut for submenu items
        } else {
            // Regular menu item with keyboard shortcut
            menu->items[menu->itemCount].isSubmenu = false;
            menu->items[menu->itemCount].submenuID = 0;
            menu->items[menu->itemCount].shortcut = keyEqOrKind > 0x20 ? keyEqOrKind : 0;  // Only printable chars are shortcuts
        }
        
        // Set initial enabled state from enable flags
        menu->items[menu->itemCount].enabled = (menu->enableFlags & (1 << menu->itemCount)) != 0;
        menu->items[menu->itemCount].checked = false;  // Initially unchecked
        
        menu->itemCount++;
    }
    
    // Check if this menu is referenced as a submenu by any previously loaded menu
    menu->isSubmenu = false;
    for (int i = 0; i < gMenuCount; i++) {
        for (int j = 0; j < gMenuData[i].itemCount; j++) {
            if (gMenuData[i].items[j].isSubmenu && gMenuData[i].items[j].submenuID == menu->menuID) {
                menu->isSubmenu = true;
                break;
            }
        }
        if (menu->isSubmenu) break;
    }
    
    gMenuCount++;
    printf("GetMenu: Loaded menu %d '%s' with %d items\n",
           menu->menuID, menu->title, menu->itemCount);
    
    return (MenuHandle)menu;
}

// More System Function Stubs
// GetQDGlobalsBlack: Returns standard solid black 8×8 pattern for drawing operations
//
// Mac Classic API Specification:
// void GetQDGlobalsBlack(Pattern *black);
//
// Parameters:
//   black - Pointer to Pattern structure to receive black pattern data
//
// Return Value:
//   void - No return value, pattern data copied to provided structure
//
// Behavior (from Mac Classic QuickDraw):
//   - Fills Pattern structure with standard solid black pattern
//   - Pattern used for filling regions, drawing backgrounds, etc.
//   - Standard QuickDraw global pattern accessible throughout system
//   - Essential for graphics operations requiring solid black fill
//
// Pattern Format:
//   - 8 bytes representing 8×8 pixel bitmap
//   - Each byte represents one row of 8 pixels
//   - Bit value: 1 = foreground color, 0 = background color
//   - Black pattern: All bits set (0xFF for each byte)
//
// Typical Usage:
//   Pattern blackPat;
//   GetQDGlobalsBlack(&blackPat);
//   FillRect(&myRect, &blackPat);  // Fill rectangle with black pattern
//
// Version Compatibility: Mac Classic, QuickDraw, Carbon
void GetQDGlobalsBlack(Pattern *black)
{
    if (!black) {
        printf("GetQDGlobalsBlack: NULL pattern pointer\n");
        return;
    }
    
    // Fill pattern with solid black (all bits set)
    // Pattern is 8 bytes: {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF}
    memset(black, 0xFF, sizeof(Pattern));
}

// TrackGoAway: Handles user interaction with window close button
//
// Mac Classic API Specification:
// Boolean TrackGoAway(WindowPtr window, Point thePt);
//
// Parameters:
//   window - Pointer to window containing the close button
//   thePt - Point where mouse was pressed (global coordinates)
//
// Return Value:
//   Boolean - true if user completed close action, false if cancelled
//
// Behavior (from Mac Classic Window Management documentation):
//   - Handles complete user interaction with window's close button
//   - Provides visual feedback during mouse tracking
//   - Returns true only if user presses and releases mouse within close button
//   - Handles mouse tracking from press through release
//
// User Interaction:
//   - Mouse press: Highlights close button (visual feedback)
//   - Mouse drag: Tracks mouse movement, highlights/unhighlights button
//   - Mouse release inside button: Returns true (user wants to close)
//   - Mouse release outside button: Returns false (user cancelled)
//   - Escape key: Cancels operation and returns false
//
// Visual Feedback:
//   - Close button highlighted when mouse pressed and within button bounds
//   - Close button unhighlighted when mouse drags outside button area
//   - Normal appearance restored when tracking completes
//
// Coordinate System:
//   - thePt in global screen coordinates
//   - Function handles conversion to window-local coordinates
//   - Close button position determined by window type and title bar layout
//
// Typical Usage:
//   case mouseDown:
//       if (FindWindow(event.where, &window) == inGoAway) {
//           if (TrackGoAway(window, event.where)) {
//               CloseWindow(window);  // User confirmed close
//           }
//       }
//
// Error Conditions:
//   - Invalid WindowPtr: Undefined behavior, may crash
//   - Point outside window: Returns false (no close button at that location)
//   - Window without close button: Returns false
//
// Version Compatibility: Mac System 7, Carbon, Mac OS X Carbon.framework
Boolean TrackGoAway(WindowPtr window, Point thePt)
{
    if (!window) {
        printf("TrackGoAway: NULL window pointer\n");
        return false;
    }
    
    // In Mac Classic, TrackGoAway returns true if user clicked and held in close box
    // The CALLER (Shell.c inGoAway handler) then decides what to do based on window type
    // For document windows: typically quit application or close document
    // For floating windows: typically just hide the window
    //
    // HOWEVER, looking at Shell.c code, it treats ALL windows the same way.
    // In Mac Classic, the OS behavior may have differed based on window class.
    //
    // Solution: Implement Mac Classic automatic close behavior HERE based on window class
    // - kDocumentWindowClass (main window): Trigger quit by setting Done = true
    // - kFloatingWindowClass (palettes): Just return true, let caller handle via gr_CloseFloatingWindow
    
    GWorldPtr gworld = (GWorldPtr)window;
    SDL_Window* sdlWindow = FindSDLWindow(gworld);
    
    if (!sdlWindow) {
        printf("TrackGoAway: Could not find SDL window for GWorld\n");
        return false;
    }
    
    // Get window class to determine proper close behavior
    WindowClass winClass;
    OSErr err = GetWindowClass(window, &winClass);
    if (err != noErr) {
        printf("TrackGoAway: Could not get window class, defaulting to close\n");
        return true;
    }
    
    printf("TrackGoAway: Window class = %d (kDocumentWindowClass=%d, kFloatingWindowClass=%d)\n", 
           winClass, kDocumentWindowClass, kFloatingWindowClass);


    // Mac Classic behavior: Document window close button triggers application quit
    if (winClass == kDocumentWindowClass) {
        printf("TrackGoAway: Document window close button - triggering application quit\n");
        
        // Declare external variables from Shell.c
        extern Boolean Done;
        
        // The main loop flushes pending chat on exit.
        Done = true;
        
        return false;  // Return false so caller doesn't try to close again
    }
    
    // Floating window - return true so caller can call gr_CloseFloatingWindow
    printf("TrackGoAway: Floating window close button - letting caller handle close\n");
    return true;
}

// GetDialogItem: Retrieves information about dialog item (button, text field, etc.)
//
// Mac Classic API Specification:
// void GetDialogItem(DialogPtr theDialog, short itemNo, short *itemType, Handle *item, Rect *box);
//
// Parameters:
//   theDialog - Dialog containing the item
//   itemNo - Item number (1-based indexing)
//   itemType - Pointer to receive item type (button, text, etc.)
//   item - Pointer to receive item handle
//   box - Pointer to receive item bounds rectangle
//
// Return Value:
//   void - No return value, information returned via pointer parameters
//
// Behavior (from Mac Classic Dialog Manager):
//   - Returns item properties for specified dialog item
//   - Item numbers use 1-based indexing (first item = 1)
//   - Item types: buttons, text fields, pictures, user items, etc.
//   - Item bounds in dialog's local coordinate system
//   - Essential for dialog item manipulation and event handling
//
// Item Types (common values):
//   4 = button item
//   8 = text field (editable)
//   16 = checkbox/radio button
//   32 = picture item
//
// Typical Usage:
//   short itemType;
//   Handle itemHandle;
//   Rect itemBox;
//   GetDialogItem(dialog, 1, &itemType, &itemHandle, &itemBox);
//
// Version Compatibility: Mac Classic, Dialog Manager, Carbon
void GetDialogItem(DialogPtr theDialog, short itemNo, short *itemType, Handle *item, Rect *box)
{
    if (!theDialog) {
        printf("GetDialogItem: NULL dialog pointer\n");
        if (itemType) *itemType = 0;
        if (item) *item = NULL;
        if (box) memset(box, 0, sizeof(Rect));
        return;
    }
    
    // For our simplified implementation, we'll provide basic item information
    // Full implementation would maintain dialog item list and return actual items
    
    // Set default/safe values for dialog items
    if (itemType) {
        *itemType = 4;  // Default to button item type
    }
    
    if (item) {
        *item = NULL;  // No actual item handle in simplified implementation
    }
    
    if (box) {
        // Provide reasonable default bounds for dialog items
        box->left = 10;
        box->top = 10 + (itemNo - 1) * 30;  // Stack items vertically
        box->right = 100;
        box->bottom = box->top + 20;
    }
}

// DragWindow: Handles interactive window dragging by user
//
// Mac Classic API Specification:
// pascal void DragWindow(WindowPtr window, Point startPt, const Rect *boundsRect);
//
// Parameters:
//   window - Pointer to window to be dragged
//   startPt - Point where mouse was initially pressed (global coordinates)
//   boundsRect - Rectangle constraining where window can be moved (global coordinates)
//                Can be NULL for no constraints
//
// Return Value:
//   void - No return value
//
// Behavior (from Mac Classic Window Management documentation):
//   - Handles complete interactive window dragging from mouse press to release
//   - Tracks mouse movement and moves window accordingly
//   - Provides real-time visual feedback during drag operation
//   - Constrains window movement to specified bounding rectangle
//   - Completes when user releases mouse button
//
// User Interaction:
//   - Continuously tracks mouse movement while button held down
//   - Moves window in real-time to follow mouse cursor
//   - Window outline or full window moved based on system preferences
//   - Drag operation ends when mouse button released
//
// Coordinate System:
//   - startPt: Initial mouse position in global screen coordinates
//   - boundsRect: Constraint area in global screen coordinates
//   - Window moved within boundsRect boundaries (if specified)
//   - Typical boundsRect: Screen bounds minus menu bar height
//
// Bounds Constraint:
//   - NULL boundsRect: No movement constraints (can drag anywhere)
//   - Valid boundsRect: Window top-left constrained to stay within rectangle
//   - Screen bounds: Typically GetGrayRgn() bounds minus menu bar
//   - Multi-monitor: Bounds may span multiple screens
//
// Typical Usage:
//   case mouseDown:
//       if (FindWindow(event.where, &window) == inDrag) {
//           Rect screenBounds;
//           GetRegionBounds(GetGrayRgn(), &screenBounds);
//           DragWindow(window, event.where, &screenBounds);
//       }
//
// Error Conditions:
//   - Invalid WindowPtr: Undefined behavior, may crash
//   - Point outside window: May produce unexpected drag behavior
//   - Invalid boundsRect: May ignore constraints
//
// Version Compatibility: Mac System 7, Carbon, Mac OS X Carbon.framework
void DragWindow(WindowPtr window, Point startPt, const Rect *boundsRect)
{
    if (!window) {
        printf("DragWindow: NULL window pointer\n");
        return;
    }
    
    // SDL handles window dragging automatically via native OS window manager
    // We just apply bounds constraints if needed and let the OS handle the rest
    GWorldPtr gworld = (GWorldPtr)window;
    SDL_Window* sdlWindow = FindSDLWindow(gworld);
    
    if (!sdlWindow) {
        printf("DragWindow: Could not find SDL window for GWorld\n");
        return;
    }

    
    printf("DragWindow: OS handles dragging automatically, startPt=(%d,%d)\n", startPt.h, startPt.v);
    
    // Apply bounds constraints if specified (after any OS-managed dragging)
    if (boundsRect) {
        int x, y;
        SDL_GetWindowPosition(sdlWindow, &x, &y);
        
        // Constrain window position to specified bounds
        Boolean moved = false;
        if (x < boundsRect->left) {
            x = boundsRect->left;
            moved = true;
        }
        if (y < boundsRect->top) {
            y = boundsRect->top;
            moved = true;
        }
        if (x > boundsRect->right - 100) {  // Leave room for window content
            x = boundsRect->right - 100;
            moved = true;
        }
        if (y > boundsRect->bottom - 50) {
            y = boundsRect->bottom - 50;
            moved = true;
        }
        
        if (moved) {
            SDL_SetWindowPosition(sdlWindow, x, y);
            printf("DragWindow: Applied bounds constraints, moved to (%d,%d)\n", x, y);
        }
    }
}

// GetDialogWindow: Returns window pointer associated with dialog
//
// Mac Classic API Specification:
// WindowPtr GetDialogWindow(DialogPtr dialog);
//
// Parameters:
//   dialog - Dialog pointer to get associated window from
//
// Return Value:
//   WindowPtr - Window pointer for the dialog, or NULL if invalid dialog
//
// Behavior (from Mac Classic programming documentation):
//   - Returns window that underlies the specified dialog
//   - Every dialog is based on a window for display and event handling
//   - Allows access to window-level operations on dialogs
//   - Essential for dialog drawing and event management
//
// Usage Pattern:
//   DialogPtr myDialog = GetNewDialog(128, NULL, (WindowPtr)-1);
//   WindowPtr dialogWindow = GetDialogWindow(myDialog);
//   SetPortWindowPort(dialogWindow);  // Set up for drawing
//
// Error Conditions:
//   - Returns NULL if dialog is NULL or invalid
//   - Returns NULL if dialog is not properly initialized
//
// Version Compatibility: Mac System 7, Carbon, Mac OS X Carbon.framework
// GetDialogWindow: Extracts window pointer from dialog structure
//
// Mac Classic API Specification:
// WindowPtr GetDialogWindow(DialogPtr dialog);
//
// Parameters:
//   dialog - Pointer to dialog from which to extract window
//
// Return Value:
//   WindowPtr - Pointer to window underlying the dialog, NULL if invalid dialog
//
// Behavior (from Mac Classic Dialog Manager):
//   - Every dialog is built on top of a window structure
//   - Returns the window pointer for use with window management functions
//   - Allows treating dialogs as windows for drawing, positioning, etc.
//   - Essential for mixed window/dialog operations
//
// Typical Usage:
//   WindowPtr dialogWindow = GetDialogWindow(myDialog);
//   SetPortWindowPort(dialogWindow);
//   ShowWindow(dialogWindow);
//
// Version Compatibility: Mac Classic, Dialog Manager, Carbon
static DialogRecord* GetRuntimeDialog(DialogPtr dialog)
{
    if (!dialog) {
        return NULL;
    }

    DialogRecord* runtime = (DialogRecord*)dialog;
    if (runtime->magic != kDialogRuntimeMagic) {
        return NULL;
    }
    return runtime;
}

static void DialogUpdateButtonRects(DialogRecord* dialog, const Rect* bounds)
{
    if (!dialog || !bounds) {
        return;
    }

    const short buttonWidth = 90;
    const short buttonHeight = 24;
    const short bottomMargin = 14;
    const short sideMargin = 16;
    const short buttonGap = 10;
    const short top = bounds->bottom - bottomMargin - buttonHeight;

    if (dialog->hasCancelButton) {
        dialog->cancelButtonRect.right = bounds->right - sideMargin;
        dialog->cancelButtonRect.left = dialog->cancelButtonRect.right - buttonWidth;
        dialog->cancelButtonRect.top = top;
        dialog->cancelButtonRect.bottom = top + buttonHeight;

        dialog->okButtonRect.right = dialog->cancelButtonRect.left - buttonGap;
        dialog->okButtonRect.left = dialog->okButtonRect.right - buttonWidth;
        dialog->okButtonRect.top = top;
        dialog->okButtonRect.bottom = top + buttonHeight;
    } else {
        const short center = (short)((bounds->left + bounds->right) / 2);
        dialog->okButtonRect.left = center - (buttonWidth / 2);
        dialog->okButtonRect.right = dialog->okButtonRect.left + buttonWidth;
        dialog->okButtonRect.top = top;
        dialog->okButtonRect.bottom = top + buttonHeight;
        memset(&dialog->cancelButtonRect, 0, sizeof(dialog->cancelButtonRect));
    }
}

static void DrawDialogButtonLabel(const Rect* buttonRect, const char* label)
{
    if (!buttonRect || !label || !label[0]) {
        return;
    }

    Str255 pascalLabel;
    CopyCStringToMacStr255(label, pascalLabel);
    const short textWidth = StringWidth(pascalLabel);
    const short textX = (short)(buttonRect->left + ((buttonRect->right - buttonRect->left - textWidth) / 2));
    const short textY = (short)(buttonRect->top + 16);
    MoveTo(textX, textY);
    DrawString(pascalLabel);
}

static void DrawDialogWrappedText(const char* text, short left, short right, short* baseline)
{
    if (!text || !text[0] || !baseline || right <= left) {
        return;
    }

    const size_t maxWidth = (size_t)(right - left);
    const size_t textLen = strlen(text);
    size_t offset = 0;
    char lineBuffer[256];

    while (offset < textLen) {
        while (offset < textLen && text[offset] == ' ') {
            offset++;
        }
        if (offset >= textLen) {
            break;
        }

        size_t bestEnd = offset;
        size_t probe = offset;
        bool fitFound = false;

        while (probe < textLen) {
            while (probe < textLen && text[probe] != ' ') {
                probe++;
            }

            size_t candidateEnd = probe;
            size_t candidateLen = candidateEnd - offset;
            if (candidateLen == 0) {
                break;
            }
            if (candidateLen > 255) {
                candidateLen = 255;
            }

            memcpy(lineBuffer, text + offset, candidateLen);
            lineBuffer[candidateLen] = '\0';

            Str255 pascalLine;
            CopyCStringToMacStr255(lineBuffer, pascalLine);
            if ((size_t)StringWidth(pascalLine) <= maxWidth) {
                bestEnd = candidateEnd;
                fitFound = true;
            } else {
                break;
            }

            while (probe < textLen && text[probe] == ' ') {
                probe++;
            }
        }

        if (!fitFound) {
            size_t candidateLen = (textLen - offset > 48) ? 48 : (textLen - offset);
            bestEnd = offset + candidateLen;
            if (bestEnd < textLen) {
                while (bestEnd > offset && text[bestEnd] != ' ') {
                    bestEnd--;
                }
                if (bestEnd == offset) {
                    bestEnd = offset + candidateLen;
                }
            }
        }

        while (bestEnd > offset && text[bestEnd - 1] == ' ') {
            bestEnd--;
        }

        size_t drawLen = bestEnd - offset;
        if (drawLen > 255) {
            drawLen = 255;
        }

        memcpy(lineBuffer, text + offset, drawLen);
        lineBuffer[drawLen] = '\0';

        Str255 pascalLine;
        CopyCStringToMacStr255(lineBuffer, pascalLine);
        MoveTo(left, *baseline);
        DrawString(pascalLine);
        *baseline += 15;

        offset = bestEnd;
        while (offset < textLen && text[offset] == ' ') {
            offset++;
        }
    }
}

WindowPtr GetDialogWindow(DialogPtr dialog)
{
    if (!dialog) {
        return NULL;
    }

    DialogRecord* runtime = GetRuntimeDialog(dialog);
    if (runtime) {
        return runtime->window;
    }

    // Compatibility fallback for any legacy paths still treating DialogPtr as WindowPtr.
    return (WindowPtr)dialog;
}

// SetPortDialogPort: Sets current graphics port to dialog's window port
//
// Mac Classic API Specification:
// void SetPortDialogPort(DialogPtr dialog);
//
// Parameters:
//   dialog - Dialog whose graphics port to set as current
//
// Return Value:
//   void - No return value
//
// Behavior (from Mac Classic Dialog Manager):
//   - Sets dialog's underlying window as current graphics port
//   - All subsequent drawing operations target the dialog window
//   - Equivalent to SetPortWindowPort(GetDialogWindow(dialog))
//   - Essential for drawing custom dialog content
//
// Typical Usage:
//   SetPortDialogPort(myDialog);
//   DrawString("Custom text");  // Draws in dialog window
//
// Version Compatibility: Mac Classic, Dialog Manager, Carbon
void SetPortDialogPort(DialogPtr dialog)
{
    if (!dialog) {
        return;
    }

    WindowPtr dialogWindow = GetDialogWindow(dialog);
    if (dialogWindow) {
        SetPortWindowPort(dialogWindow);
    }
}

void DrawDialog(DialogPtr dialog)
{
    DialogRecord* runtime = GetRuntimeDialog(dialog);
    WindowPtr dialogWindow = GetDialogWindow(dialog);
    if (!dialogWindow) {
        return;
    }

    SetPortWindowPort(dialogWindow);

    Rect bounds;
    GetPortBounds((CGrafPtr)dialogWindow, &bounds);

    EraseRect(&bounds);
    FrameRect(&bounds);

    if (!runtime) {
        DamagePortRegion(&bounds);
        QDFlushPortBuffer((CGrafPtr)dialogWindow, NULL);
        return;
    }

    DialogUpdateButtonRects(runtime, &bounds);

    short baseline = (short)(bounds.top + 20);
    if (runtime->title[0] != '\0') {
        Str255 titleText;
        CopyCStringToMacStr255(runtime->title, titleText);
        MoveTo((short)(bounds.left + 12), baseline);
        DrawString(titleText);
        baseline += 18;
    }

    if (runtime->messageText[0] == '\0' && runtime->paramText[0][0] != '\0') {
        snprintf(runtime->messageText, sizeof(runtime->messageText), "%s", runtime->paramText[0]);
    }
    if (runtime->informativeText[0] == '\0' && runtime->paramText[1][0] != '\0') {
        snprintf(runtime->informativeText, sizeof(runtime->informativeText), "%s", runtime->paramText[1]);
    }

    const short contentLeft = (short)(bounds.left + 12);
    const short contentRight = (short)(bounds.right - 12);
    DrawDialogWrappedText(runtime->messageText, contentLeft, contentRight, &baseline);
    DrawDialogWrappedText(runtime->informativeText, contentLeft, contentRight, &baseline);

    if (runtime->paramText[2][0] != '\0') {
        DrawDialogWrappedText(runtime->paramText[2], contentLeft, contentRight, &baseline);
    }
    if (runtime->paramText[3][0] != '\0') {
        DrawDialogWrappedText(runtime->paramText[3], contentLeft, contentRight, &baseline);
    }

    FrameRect(&runtime->okButtonRect);
    DrawDialogButtonLabel(&runtime->okButtonRect, runtime->okButtonLabel);
    if (runtime->hasCancelButton) {
        FrameRect(&runtime->cancelButtonRect);
        DrawDialogButtonLabel(&runtime->cancelButtonRect, runtime->cancelButtonLabel);
    }

    DamagePortRegion(&bounds);
    QDFlushPortBuffer((CGrafPtr)dialogWindow, NULL);
}

// Volume Function Stubs
OSErr HGetVol(StringPtr volName, short *vRefNum, long *dirID)
{
    printf("STUB: HGetVol called\n");
    return noErr;
}

// Control Function Stubs
void HiliteControl(ControlHandle control, short hiliteState)
{
    printf("STUB: HiliteControl called\n");
}

// Update Function Stubs
// BeginUpdate: Modifies window's graphics port for update region drawing
// Mac Classic API: Sets port's visRgn to intersection of visRgn and update region
// Window updating: Restricts drawing to only the damaged/invalid areas of window
// Graphics state: Saves original visRgn, sets port to window, prepares for drawing
// Must pair with EndUpdate: BeginUpdate saves state, EndUpdate restores original state
// Usage: BeginUpdate(myWindow); /* draw only in update region */ EndUpdate(myWindow);
void BeginUpdate(WindowPtr window)
{
    if (!window) {
        printf("BeginUpdate: NULL window pointer\n");
        return;
    }
    
    // In Mac Classic, BeginUpdate sets up the graphics port for drawing only
    // in the update region. In our implementation with POMME damage tracking,
    // we just ensure the port is set correctly for drawing.
    
    GWorldPtr gworld = (GWorldPtr)window;
    SetGWorld(gworld, NULL);
}

// EndUpdate: Restores window's original graphics port state after update region drawing
// Mac Classic API: Restores original visRgn saved by BeginUpdate, clears update region
// Window updating: Marks update region as complete, restores normal drawing area
// Graphics state: Must follow BeginUpdate call, restores port's visRgn to original state
// Update completion: Tells Window Manager that window damage has been repaired
// Usage: BeginUpdate(myWindow); /* draw damaged areas */ EndUpdate(myWindow);
void EndUpdate(WindowPtr window)
{
    if (!window) {
        printf("EndUpdate: NULL window pointer\n");
        return;
    }
    
    // In Mac Classic, EndUpdate clears the update region and restores
    // the original visible region. In our POMME implementation, we
    // clear the damage region to indicate drawing is complete.
    
    GWorldPtr gworld = (GWorldPtr)window;
    SetGWorld(gworld, NULL);  // Set current graphics port
    ClearPortDamage();        // Clear damage for current port
}

// InsertMenu: Inserts a menu into the menu bar at specified position
//
// Mac Classic API Specification:
// pascal void InsertMenu(MenuHandle theMenu, short beforeID);
//
// Parameters:
//   MenuHandle theMenu - Handle to menu to be inserted into menu bar
//   short beforeID - Menu ID of menu before which to insert new menu, or 0 to append
//
// Return Value:
//   void - No return value
//
// Behavior (from Inside Macintosh Toolbox Essentials):
//   - Inserts specified menu into current menu list at specified position
//   - Does NOT automatically redraw menu bar (must call DrawMenuBar() afterward)
//   - Establishes menu's position in menu hierarchy
//
// Parameter Details:
//   theMenu (MenuHandle):
//     - Must be valid handle to menu created with NewMenu() or GetMenu()
//     - Menu must have unique menu ID that doesn't conflict with existing menus
//     - Menu handle must not be disposed or invalid
//   beforeID (short):
//     - 0 (zero): Appends menu to end of menu bar (rightmost position)
//     - Positive ID: Inserts menu immediately before menu with specified ID
//     - Invalid ID: If beforeID doesn't match existing menu, behavior undefined
//
// Common Usage Pattern:
//   MenuHandle myMenu = GetMenu(128);        // Load from resource
//   InsertMenu(myMenu, 0);                   // Append to end
//   DrawMenuBar();                           // Make visible
//
// Error Conditions:
//   - Invalid MenuHandle: Undefined behavior, may crash
//   - Duplicate Menu ID: May cause menu conflicts and unpredictable behavior
//   - Memory Issues: If theMenu handle is disposed, results are undefined
//
// Version Compatibility: Mac System 7, Carbon, Classic Mac OS
void InsertMenu(MenuHandle menu, short beforeID)
{
    if (!menu) {
        printf("InsertMenu: NULL menu handle\n");
        return;
    }
    
    MacMenuData* menuData = (MacMenuData*)menu;
    
    if (gMenuBarCount >= kMaxMenuBarMenus) {
        printf("InsertMenu: Menu bar full (max %d menus)\n", kMaxMenuBarMenus);
        return;
    }
    
    int insertPosition = gMenuBarCount;  // Default: append to end
    
    // Find insertion position if beforeID specified
    if (beforeID != 0) {
        for (int i = 0; i < gMenuBarCount; i++) {
            if (gMenuBarIDs[i] == beforeID) {
                insertPosition = i;
                break;
            }
        }
    }
    
    // Shift existing menus to make room (if inserting in middle)
    for (int i = gMenuBarCount; i > insertPosition; i--) {
        gMenuBar[i] = gMenuBar[i - 1];
        gMenuBarIDs[i] = gMenuBarIDs[i - 1];
    }
    
    // Insert new menu
    gMenuBar[insertPosition] = menu;
    gMenuBarIDs[insertPosition] = menuData->menuID;
    gMenuBarCount++;
    
    printf("InsertMenu: Added menu %d '%s' at position %d (total: %d menus)\n", 
           menuData->menuID, menuData->title, insertPosition, gMenuBarCount);
}

// AppendMenuItemText: Adds new menu item to end of existing menu item list
//
// Mac Classic API Specification:
// pascal void AppendMenuItemText(MenuHandle menu, ConstStr255Param text);
//
// Parameters:
//   menu - Handle to menu to receive new item (must be valid MenuHandle from NewMenu or GetMenu)
//   text - Pascal string containing menu item text (format: length byte + text, max 255 characters)
//
// Return Value:
//   void - No return value, function operates by side effect on menu structure
//
// Behavior (from Mac Classic API documentation):
//   - Adds new menu item to end of existing menu item list
//   - Menu item receives next sequential item number (1-based indexing)
//   - Item is enabled by default unless disabled through separate API calls
//   - Menu display updates automatically when menu is next drawn
//
// Memory Management:
//   - Function extends existing menu data structure
//   - MenuHandle may be relocated during item addition
//   - No separate disposal required - items disposed with parent menu
//
// Menu Item Properties:
//   - New item added at end of current item list
//   - Item number = (current item count) + 1
//   - Default state: enabled, unchecked, no keyboard shortcut
//   - Text displayed exactly as provided in Pascal string
//
// Error Conditions:
//   - Invalid MenuHandle: Undefined behavior, may crash
//   - NULL text parameter: Undefined behavior
//   - Memory allocation failure: May silently fail
//
// Usage Pattern:
//   MenuHandle myMenu = NewMenu(128, "\pFile");
//   AppendMenuItemText(myMenu, "\pOpen...");
//   AppendMenuItemText(myMenu, "\pSave");
//   InsertMenu(myMenu, 0);
//
// Version Compatibility: Mac OS Classic, Carbon
void AppendMenuItemText(MenuHandle menu, ConstStr255Param text)
{
    if (!menu) {
        printf("AppendMenuItemText: NULL menu handle\n");
        return;
    }
    
    if (!text) {
        printf("AppendMenuItemText: NULL text parameter\n");
        return;
    }
    
    MacMenuData* menuData = (MacMenuData*)menu;
    
    // Check if menu is full
    if (menuData->itemCount >= 32) {
        printf("AppendMenuItemText: Menu %d is full (max 32 items)\n", menuData->menuID);
        return;
    }
    
    // Get new item index
    int newIndex = menuData->itemCount;
    MacMenuItemData* newItem = &menuData->items[newIndex];
    
    // Copy text (handling both C strings and Pascal strings)
    // If first character is a plausible Pascal length byte, convert.
    const unsigned char lengthByte = (unsigned char)text[0];
    const size_t tailLength = strnlen(text + 1, 255);
    if (lengthByte > 0 && lengthByte < 128 && (size_t)lengthByte <= tailLength) {
        // Likely Pascal string - first byte is length
        int len = lengthByte;
        strncpy(newItem->text, text + 1, len);
        newItem->text[len] = '\0';
    } else {
        // C string
        strncpy(newItem->text, text, 255);
        newItem->text[255] = '\0';
    }
    
    // Initialize new item properties
    newItem->shortcut = 0;          // No keyboard shortcut by default
    newItem->enabled = true;         // Enabled by default
    newItem->checked = false;        // Not checked by default
    newItem->isSubmenu = false;      // Not a submenu by default
    newItem->submenuID = 0;          // No submenu
    
    // Increment item count
    menuData->itemCount++;
    
    printf("AppendMenuItemText: Added item '%s' to menu %d (now %d items)\n", 
           newItem->text, menuData->menuID, menuData->itemCount);
}

void SetMenuItemSubmenu(MenuHandle menu, short item, MenuHandle submenu)
{
    if (menu == NULL || submenu == NULL)
    {
        printf("SetMenuItemSubmenu: invalid parameters (menu=%p submenu=%p)\n", menu, submenu);
        return;
    }

    MacMenuData* menuData = (MacMenuData*)menu;
    MacMenuData* submenuData = (MacMenuData*)submenu;
    const int itemIndex = item - 1;

    if (itemIndex < 0 || itemIndex >= menuData->itemCount)
    {
        printf("SetMenuItemSubmenu: Invalid item %d for menu %d (has %d items)\n",
               item,
               menuData->menuID,
               menuData->itemCount);
        return;
    }

    menuData->items[itemIndex].isSubmenu = true;
    menuData->items[itemIndex].submenuID = submenuData->menuID;
    menuData->items[itemIndex].shortcut = 0;
    submenuData->isSubmenu = true;
}

// SetItemCmd: Sets keyboard command character for menu item shortcut
//
// Mac Classic API Specification:
// void SetItemCmd(MenuHandle menu, short item, CharParameter cmdChar)
//
// Parameters:
//   menu - Handle to menu containing the item
//   item - Menu item number to modify (1-based indexing)
//   cmdChar - Keyboard command character to assign (ASCII character)
//
// Return Value:
//   void - No return value
//
// Behavior (from Apple Sample Code Analysis):
//   - Sets keyboard command character that triggers menu item when pressed with Command key
//   - Creates keyboard shortcut mapping for MenuKey() function
//   - Command character displayed in menu next to item text
//
// Character Mapping (from Apple documentation):
//   - Standard ASCII letters: 'A'-'Z', 'a'-'z' (case insensitive matching)
//   - Numbers: '0'-'9' for numeric shortcuts
//   - Special characters: Various punctuation and symbols
//   - Special codes: 0x08 for delete/backspace, others for function keys
//
// Visual Display:
//   - Command character appears in right margin of menu item
//   - Displayed as plain text shortcut label by renderer ("Cmd+W"/"Ctrl+W")
//   - Example: "Close    Cmd+W" for cmdChar = 'W'
//
// MenuKey Integration:
//   - MenuKey() scans all menu items for matching command characters
//   - Returns menu/item combination when keyboard shortcut pressed
//   - Case-insensitive matching for alphabetic characters
//
// Error Conditions (INFERRED):
//   - Invalid MenuHandle: Undefined behavior
//   - Invalid item number: No effect, may be ignored
//   - cmdChar = 0: Removes keyboard shortcut from menu item
//
// Version Compatibility: Mac OS Classic, Carbon
void SetItemCmd(MenuHandle menu, short item, CharParameter cmdChar)
{
    if (!menu) {
        printf("SetItemCmd: NULL menu handle\n");
        return;
    }

    MacMenuData* menuData = (MacMenuData*)menu;
    int itemIndex = item - 1;  // Mac menus are 1-based
    if (itemIndex < 0 || itemIndex >= menuData->itemCount) {
        printf("SetItemCmd: Invalid item %d for menu %d (has %d items)\n",
               item, menuData->menuID, menuData->itemCount);
        return;
    }

    menuData->items[itemIndex].shortcut = (char)cmdChar;
}

// DrawMenuBar: Redraws the entire menu bar with all installed menus
//
// Mac Classic API Specification:
// pascal void DrawMenuBar(void);
//
// Parameters:
//   None - This function takes no parameters
//
// Return Value:
//   void - No return value
//
// Behavior (from Programming Starter Kit for Macintosh 1995, Apple Computer Inc.):
//   - Redraws entire menu bar in accordance with current menu list
//   - Updates visual representation of all menus currently installed in menu bar
//   - Must be called after any changes to menu bar structure to make changes visible
//
// Visual Behavior:
//   - Completely redraws menu bar from scratch
//   - Displays all menu titles from current menu list in order
//   - Uses current menu bar appearance settings (fonts, spacing, etc.)
//   - Erases previous menu bar content before redrawing
//
// When to Call:
//   - After calling InsertMenu() to add new menus
//   - After calling DeleteMenu() to remove menus
//   - After changing menu titles or menu bar structure
//   - During window activation when menu bar content changes
//   - After loading menus from resources during application startup
//
// Menu Manager Integration:
//   - Accesses global menu list maintained by Menu Manager
//   - Respects hierarchical order established by previous InsertMenu() calls
//   - Does not affect menu highlighting state (use HiliteMenu() separately)
//
// Error Conditions:
//   - No error conditions documented - function always attempts to redraw
//   - Will display empty menu bar if no menus are installed
//
// Version Compatibility: Mac System 7, Carbon, Classic Mac OS
void DrawMenuBar(void)
{
    if (gMenuBarRedrawBatchDepth > 0)
    {
        gMenuBarRedrawPending = true;
        return;
    }

    // In our implementation, menu bar drawing is handled automatically by Dear ImGui
    // during the render loop in RenderWindowContent(). This function serves as a
    // trigger to mark all menu windows for redraw.
    
    // Mark all windows with menu bars as needing refresh
    for (int i = 0; i < windowCount; i++) {
        if (windowMap[i].hasMenuBar && windowMap[i].gworld) {
            // Get the port bounds to damage the entire window
            Rect portBounds;
            SetGWorld(windowMap[i].gworld, NULL);
            GetPortBounds(windowMap[i].gworld, &portBounds);
            
            // Damage the entire port bounds to trigger redraw
            DamagePortRegion(&portBounds);
        }
    }
}

static void QueueMenuBarRedraw(void)
{
    DrawMenuBar();
}

void BeginMenuBarRedrawBatch(void)
{
    gMenuBarRedrawBatchDepth++;
}

void EndMenuBarRedrawBatch(void)
{
    if (gMenuBarRedrawBatchDepth > 0)
    {
        gMenuBarRedrawBatchDepth--;
    }

    if (gMenuBarRedrawBatchDepth == 0 && gMenuBarRedrawPending)
    {
        gMenuBarRedrawPending = false;
        DrawMenuBar();
    }
}

// GetMenuItemText: Retrieves text string from specified menu item
//
// Mac Classic API Specification:
// void GetMenuItemText(MenuHandle menu, short item, Str255 itemString)
//
// Parameters:
//   menu - Handle to menu containing the item
//   item - Menu item number to retrieve text from (1-based indexing)
//   itemString - Pascal string buffer to receive item text (Str255 format)
//
// Return Value:
//   void - No return value, text returned via itemString parameter
//
// Behavior (confirmed from Apple Sample Code Analysis):
//   - Menu items use 1-based indexing - first menu item is item #1, not #0
//   - itemString parameter expects Str255 Pascal string buffer
//   - Function fills buffer with menu item's display text
//   - Pascal strings have length byte at offset 0, followed by text characters
//   - Maximum text length: 255 characters
//
// Evidence from Apple AppearanceSample.c:
//   for (i = 1; i <= numItems; i++) {  // Loop starts at 1, not 0
//       GetMenuItemText(gFontMenu, i, fontName);
//   }
//
// String Encoding:
//   - Classic Mac OS: Text stored in Mac Roman encoding
//   - Carbon: Unicode text possible, but Pascal string interface limits to single-byte
//
// Error Conditions (INFERRED):
//   - Invalid menu handle: Undefined behavior, likely system crash
//   - Invalid item number: If item < 1 or item > CountMenuItems(menu), returns empty string
//   - NULL itemString: Undefined behavior, likely system crash
//
// Version Compatibility: Mac OS Classic, Carbon
void GetMenuItemText(MenuHandle menu, short item, Str255 itemString)
{
    if (!itemString) {
        return;
    }

    itemString[0] = 0;  // Default empty string for invalid references
    if (!menu) {
        return;
    }

    MacMenuData* menuData = (MacMenuData*)menu;
    int itemIndex = item - 1;  // 1-based to 0-based
    if (itemIndex < 0 || itemIndex >= menuData->itemCount) {
        return;
    }

    CopyCStringToMacStr255(menuData->items[itemIndex].text, itemString);
}

// HiliteMenu: Controls visual highlighting of menu titles in menu bar
//
// Mac Classic API Specification:
// pascal void HiliteMenu(short menuID);
//
// Parameters:
//   short menuID - Menu ID of menu to highlight, or 0 to remove all highlighting
//
// Return Value:
//   void - No return value
//
// Behavior (from Inside Macintosh Volume III 1985, Apple Computer Inc.):
//   - Controls visual highlighting of menu titles in menu bar
//   - Provides immediate visual feedback during menu selection operations
//   - Manages highlighted state independently of menu content
//
// Parameter Details:
//   menuID (short):
//     - 0 (zero): Removes highlighting from ALL menu titles (unhighlight all)
//     - Positive ID: Highlights menu title with specified menu ID
//     - Invalid ID: If menuID doesn't exist, no highlighting occurs (safe operation)
//
// Visual Behavior:
//   - Highlighting: Menu title appears with inverted colors (white text on black background)
//   - Unhighlighting: Menu title returns to normal appearance (black text on white background)
//   - Exclusive: Only one menu can be highlighted at time; highlighting new menu unhighlights previous
//
// Interaction with Menu Selection:
//   - MenuSelect() and MenuKey() automatically call HiliteMenu() during menu tracking
//   - Applications should call HiliteMenu(0) after processing menu commands to remove highlighting
//   - Essential for proper menu selection feedback
//
// Common Usage Pattern:
//   // During menu selection (automatic)
//   long result = MenuSelect(event.where);
//   if (result != 0) {
//       DoMenuCommand(result);
//       HiliteMenu(0);                       // Remove highlighting when done
//   }
//
// State Management:
//   - Highlighting state persists until explicitly changed
//   - No automatic timeout or removal
//   - Visual change is immediate (no DrawMenuBar() call needed)
//
// Error Conditions:
//   - Invalid Menu ID: Safe operation - no highlighting occurs, no error
//   - Menu Not in Menu Bar: Safe operation - no highlighting occurs
//
// Version Compatibility: Mac System 7, Carbon, Classic Mac OS
void HiliteMenu(short menuID)
{
    if (menuID == 0) {
        gHilitedMenuID = 0;
        gImGuiMenuInteractionActive = false;
        gImGuiMouseCaptured = false;
        return;
    }

    if (FindMenuBarIndexForID(menuID) >= 0) {
        gHilitedMenuID = menuID;
    }
}

// MenuSelect: Handles complete menu tracking when user clicks on menu bar
//
// Mac Classic API Specification:
// FUNCTION MenuSelect(startPt: Point): LONGINT;
// pascal long MenuSelect(Point startPt);
//
// Parameters:
//   startPt - The starting point where user pressed mouse button
//             Usually obtained from 'where' field of mouse-down event
//             Point is in global coordinates (screen coordinates)
//
// Return Value:
//   long - 32-bit value encoding menu and item selection
//          High 16 bits: Menu ID of selected menu (0 if no selection)
//          Low 16 bits: Item number within menu (0 if no selection)
//          Returns 0 if no menu item was selected (user cancelled)
//
// Decoding return value:
//   long menuResult = MenuSelect(startPt);
//   short menuID = HiWord(menuResult);    // Extract menu ID
//   short menuItem = LoWord(menuResult);  // Extract item number
//
// Behavior (from Inside Macintosh Volume III and Mac Toolbox Essentials):
//   - Handles complete menu tracking behavior when user clicks on menu bar
//   - Highlights menu titles as user drags mouse across them
//   - Displays menu when user drags into a menu area
//   - Tracks mouse movement within menus, highlighting items
//   - Handles scrolling for menus that don't fit on screen
//   - Returns selection when user releases mouse button
//   - Automatically handles menu bar restoration when interaction ends
//
// Typical Usage:
//   case mouseDown:
//       windowPart = FindWindow(theEvent.where, &whichWindow);
//       if (windowPart == inMenuBar) {
//           menuResult = MenuSelect(theEvent.where);
//           HandleMenuChoice(menuResult);
//       }
//
// Error Conditions:
//   - Returns 0 if user clicks outside menu areas
//   - Returns 0 if user drags away from menu and releases
//   - Returns 0 if no menus are installed in menu bar
//   - Returns 0 if menu tracking is cancelled
//
// Version Compatibility: Mac System 1+, Carbon, Mac OS X
long MenuSelect(Point startPt)
{
    // Check if there's a pending menu selection from Dear ImGui interaction
    if (gHasMenuSelection) {
        long result = (((long)gLastMenuSelection) << 16) | ((long)gLastMenuItemID);
        
        // Clear the pending selection
        gHasMenuSelection = false;
        gImGuiMenuInteractionActive = false;
        gImGuiMouseCaptured = false;
        gSimulateMenuBarClick = false;
        gLastMenuSelection = 0;
        gLastItemSelection = 0;
        gLastMenuItemID = 0;
        
        return result;
    }
    
    // No pending selection
    return 0;
}

// GetWindowClass: Retrieves window type classification
//
// Mac Classic API Specification:
// OSErr GetWindowClass(WindowPtr window, WindowClass *outClass);
//
// Parameters:
//   window - Pointer to window to query
//   outClass - Pointer to WindowClass variable to receive window class
//
// Return Value:
//   OSErr - Error code (noErr if successful, paramErr if invalid parameters)
//
// Behavior (from Carbon Framework documentation):
//   - Retrieves window type classification for specified window
//   - WindowClass indicates window behavior and appearance type
//   - Carbon-specific function (not available in Classic Mac OS)
//   - Used for window management and event handling
//
// WindowClass Values (from Carbon headers):
//   - kDocumentWindowClass: Standard document windows
//   - kMovableModalWindowClass: Modal dialogs that can be moved
//   - kModalWindowClass: Fixed modal dialogs
//   - kFloatingWindowClass: Floating palette windows
//   - kHelpWindowClass: Help/tooltip windows
//   - kSheetWindowClass: Sheet dialogs (Mac OS X)
//   - kToolbarWindowClass: Toolbar windows
//   - kPlainWindowClass: Windows without decorations
//   - kOverlayWindowClass: Overlay windows
//   - kSheetAlertWindowClass: Alert sheets
//   - kAltPlainWindowClass: Alternative plain windows
//   - kSimpleWindowClass: Simple window type
//   - kDrawerWindowClass: Drawer windows (Mac OS X)
//   - kUtilityWindowClass: Utility windows
//   - kPopupWindowClass: Popup windows
//   - kDesktopWindowClass: Desktop-level windows
//
// Error Conditions:
//   - paramErr: Invalid window pointer or NULL outClass
//   - noErr: Successful operation
//   - May return system-specific error codes for unusual conditions
//
// Version Compatibility: Carbon only (Mac OS 8.5+, Mac OS X)
OSErr GetWindowClass(WindowPtr window, WindowClass *outClass)
{
    if (!window || !outClass) {
        LOG_WARN("GetWindowClass: invalid parameters (window=%p outClass=%p)", window, outClass);
        return paramErr;
    }
    
    // Look up window class from our tracking system
    GWorldPtr gworld = (GWorldPtr)window;
    for (int i = 0; i < windowCount; i++) {
        if (windowMap[i].gworld == gworld) {
            *outClass = windowMap[i].windowClass;
            return noErr;
        }
    }
    
    // Window not found - default to document window
    LOG_WARN("GetWindowClass: window %p not found in tracking; defaulting to document class", window);
    *outClass = kDocumentWindowClass;
    
    return noErr;
}

// FrontWindow: Returns pointer to frontmost (active) window
//
// Mac Classic API Specification:
// extern pascal WindowPtr FrontWindow(void);
//
// Parameters:
//   None - This function takes no parameters
//
// Return Value:
//   WindowPtr - Pointer to frontmost window, or NULL if no windows visible
//               Returns the window that is currently at front of z-order
//
// Behavior (from Mac OS X Carbon Framework Headers and Inside Macintosh):
//   - Returns pointer to window currently at front of window layer order
//   - Frontmost window is typically the active window receiving user input
//   - Window must be visible to be considered "front"
//   - Hidden windows are not considered in frontmost determination
//
// Z-Order Management:
//   - Scans window list from front to back
//   - Returns first visible window found in z-order
//   - Window order maintained by Window Manager through SelectWindow calls
//   - Multiple applications: Returns frontmost window of current application
//
// Return Value Details:
//   - Valid WindowPtr: Frontmost visible window found
//   - NULL: No visible windows in current application
//   - NULL: All windows are hidden
//   - NULL: No windows have been created
//
// Usage Patterns:
//   WindowPtr activeWindow = FrontWindow();
//   if (activeWindow != NULL) {
//       // Process events for active window
//       SetPortWindowPort(activeWindow);
//   }
//
// Application Context:
//   - Function returns frontmost window of CURRENT application only
//   - Does not return windows from other applications
//   - System-managed application window list used
//
// Error Conditions:
//   - No error conditions - always returns valid result
//   - Safe to call when no windows exist (returns NULL)
//   - Thread-safe limitations: Must call from main thread only
//
// Version Compatibility:
//   - Mac System 7: Available
//   - Carbon: Available but deprecated in favor of GetFrontWindowOfClass
//   - Mac OS X: Available in Carbon.framework
//
// Threading: Not thread safe - must be called from main thread only
WindowPtr FrontWindow(void)
{
    int frontIndex = FindFrontVisibleWindowIndex();
    if (frontIndex >= 0 && frontIndex < windowCount) {
        return (WindowPtr)windowMap[frontIndex].gworld;
    }
    
    // No front window or front window is hidden
    printf("FrontWindow: No visible front window\n");
    return NULL;
}

OSErr PBGetFCBInfoSync(FCBPBRec *paramBlock)
{
    printf("STUB: PBGetFCBInfoSync called\n");
    return noErr;
}

// DisableMenuItem: Disables specified menu item, making it non-selectable
//
// Mac Classic API Specification:
// void DisableMenuItem(MenuHandle menu, short item);
//
// Parameters:
//   menu - Handle to menu containing the item
//   item - Menu item number to disable (1-based indexing)
//          Items numbered 1, 2, 3... for individual menu items
//          Item 0 may affect entire menu disable state (INFERRED)
//
// Return Value:
//   void - No return value, no error handling mechanism (INFERRED)
//
// Behavior (from Mac Classic programming documentation):
//   - Disables specified menu item, making it non-selectable by user
//   - Visual Effect: Grays out menu item text to indicate unavailable state
//   - State Management: Sets disable bit flag in menu item's state information
//   - Menu Interaction: Disabled items ignored by MenuSelect() and cannot be clicked
//
// Visual Appearance:
//   - Disabled State: Grayed/dimmed text appearance (typically 50% opacity)
//   - Transition: Immediate visual update when called
//   - Checkmarks: Checkmarks remain visible but grayed when item disabled (INFERRED)
//
// Menu Selection Behavior:
//   - MenuSelect(): Disabled items skipped during keyboard navigation
//   - Mouse Clicks: Disabled items do not respond to mouse clicks
//   - Visual Feedback: No highlight or selection feedback when hovered
//
// Special Cases (INFERRED):
//   - Item 0: May disable entire menu (all items) or menu title
//   - Already Disabled: Safe to call multiple times - no adverse effects
//   - Invalid Item: No error handling for out-of-range item numbers
//
// Version Compatibility: Mac OS Classic, Carbon
void DisableMenuItem(MenuHandle menu, short item)
{
    if (!menu) {
        return;
    }
    
    MacMenuData* menuData = (MacMenuData*)menu;
    
    // Convert from 1-based to 0-based indexing
    int itemIndex = item - 1;
    
    if (itemIndex < 0 || itemIndex >= menuData->itemCount) {
        printf("DisableMenuItem: Invalid item %d for menu %d (has %d items)\n", 
               item, menuData->menuID, menuData->itemCount);
        return;
    }

    if (menuData->items[itemIndex].enabled == false) {
        return;
    }
    
    menuData->items[itemIndex].enabled = false;
    
    // Trigger menu bar redraw to show the change.
    QueueMenuBarRedraw();
}

// EnableMenuItem: Enables specified menu item, making it selectable
//
// Mac Classic API Specification:
// void EnableMenuItem(MenuHandle menu, short item);
//
// Parameters:
//   menu - Handle to menu containing the item
//   item - Menu item number to enable (1-based indexing)
//          Items numbered 1, 2, 3... for individual menu items
//          Item 0 may affect entire menu enable state (INFERRED)
//
// Return Value:
//   void - No return value, no error handling mechanism (INFERRED)
//
// Behavior (from Mac Classic programming documentation):
//   - Enables specified menu item, making it selectable by user
//   - Visual Effect: Removes graying from disabled items, restores normal text appearance
//   - State Management: Clears disable bit flag in menu item's state information
//   - Menu Interaction: Enabled items become selectable via MenuSelect() and respond to clicks
//
// Visual Appearance:
//   - Enabled State: Normal black text on menu background
//   - Transition: Immediate visual update when called
//   - Menu Bar Update: May require menu bar redraw for visible changes (INFERRED)
//
// Menu Selection Integration:
//   - MenuSelect(): Enabled items become selectable and respond to mouse clicks
//   - MenuKey(): Enabled items with keyboard shortcuts respond to Command-key combinations
//   - Visual Feedback: Enabled items highlight when hovered during menu tracking
//
// Special Cases (INFERRED):
//   - Item 0: May enable entire menu (all items)
//   - Already Enabled: Safe to call multiple times - no adverse effects
//   - Invalid Item: No error handling for out-of-range item numbers
//   - NULL MenuHandle: Undefined behavior
//
// Version Compatibility: Mac OS Classic, Carbon
void EnableMenuItem(MenuHandle menu, short item)
{
    if (!menu) {
        return;
    }
    
    MacMenuData* menuData = (MacMenuData*)menu;
    
    // Convert from 1-based to 0-based indexing
    int itemIndex = item - 1;
    
    if (itemIndex < 0 || itemIndex >= menuData->itemCount) {
        printf("EnableMenuItem: Invalid item %d for menu %d (has %d items)\n", 
               item, menuData->menuID, menuData->itemCount);
        return;
    }

    if (menuData->items[itemIndex].enabled == true) {
        return;
    }
    
    menuData->items[itemIndex].enabled = true;
    
    // Trigger menu bar redraw to show the change.
    QueueMenuBarRedraw();
}

// CountMenuItems: Returns number of items in specified menu
//
// Mac Classic API Specification:
// short CountMenuItems(MenuHandle menu);
//
// Parameters:
//   menu - Handle to menu to count items from
//
// Return Value:
//   short - Number of items in the menu (0 or positive integer)
//           Returns 0 if menu is empty or invalid
//
// Behavior (from Apple Sample Code Analysis):
//   - Returns current count of menu items in specified menu
//   - Count includes all items: enabled, disabled, checked, unchecked
//   - Does not include menu title in count (title is not an item)
//   - Uses 1-based item numbering: if count = N, items are numbered 1 to N
//
// Evidence from Apple AppearanceSample.c:
//   numItems = CountMenuItems(gFontMenu);
//   for (i = 1; i <= numItems; i++) {  // Loop from 1 to numItems
//       GetMenuItemText(gFontMenu, i, fontName);
//   }
//
// Item Counting Rules:
//   - Regular menu items: Counted
//   - Separator lines: May or may not be counted (INFERRED - needs verification)
//   - Hidden items: Likely counted if they exist in menu structure
//   - Hierarchical submenu indicators: Counted as single items
//
// Return Value Details:
//   - Empty menu: Returns 0
//   - Menu with N items: Returns N (items numbered 1, 2, ..., N)
//   - Invalid MenuHandle: Returns 0 (INFERRED - no error indication)
//
// Usage Pattern:
//   short itemCount = CountMenuItems(myMenu);
//   for (short i = 1; i <= itemCount; i++) {
//       // Process each menu item
//   }
//
// Error Conditions (INFERRED):
//   - Invalid MenuHandle: Returns 0, no error indication
//   - Disposed menu: Undefined behavior, may crash
//
// Version Compatibility: Mac OS Classic, Carbon
short CountMenuItems(MenuHandle menu)
{
    if (!menu) {
        printf("CountMenuItems: NULL menu handle\n");
        return 0;
    }
    
    MacMenuData* menuData = (MacMenuData*)menu;
    return menuData->itemCount;
}

// CheckMenuItem: Controls checkmark display state for specified menu item
//
// Mac Classic API Specification:
// void CheckMenuItem(MenuHandle menu, short item, Boolean checked);
//
// Parameters:
//   menu - Handle to menu containing the item
//   item - Menu item number to modify (1-based indexing)
//   checked - Boolean: true (non-zero) displays checkmark, false (zero) removes checkmark
//
// Return Value:
//   void - No return value, no error handling mechanism (INFERRED)
//
// Behavior (from Mac Classic programming documentation):
//   - Controls checkmark display state for specified menu item
//   - Visual Effect: Shows or hides checkmark symbol (✓) next to menu item text
//   - State Independence: Checkmark state independent of enable/disable state
//   - Toggle Support: Can be called repeatedly to toggle checkmark on/off
//
// Visual Appearance:
//   - Checked State: Checkmark symbol (✓) displayed to left of menu item text
//   - Unchecked State: No checkmark symbol, normal menu item appearance
//   - Disabled + Checked: Checkmark appears grayed when item is disabled (INFERRED)
//   - Character: Uses standard Mac checkmark character (U+2713) (INFERRED)
//
// Checkmark Display Rules:
//   - Position: Checkmark appears in left margin of menu item
//   - Size: Matches menu font size and style
//   - Color: Normal text color when enabled, grayed when disabled
//   - Spacing: Does not affect menu item text positioning
//
// Boolean Parameter Behavior:
//   - True Values: Any non-zero value displays checkmark
//   - False Values: Zero value removes checkmark
//   - Typical Usage: Use true/false constants for clarity
//
// Radio Button Groups (INFERRED):
//   - Application must manually manage mutually exclusive checkmarks
//   - CheckMenuItem does not automatically uncheck other items
//   - For radio button behavior, app must uncheck others explicitly
//
// Special Cases (INFERRED):
//   - Item 0: Behavior undefined - likely no effect
//   - Invalid Item: No error handling for out-of-range item numbers
//   - Already Checked/Unchecked: Safe to call multiple times
//
// Version Compatibility: Mac OS Classic, Carbon
void CheckMenuItem(MenuHandle menu, short item, Boolean checked)
{
    if (!menu) {
        printf("CheckMenuItem: NULL menu handle\n");
        return;
    }
    
    MacMenuData* menuData = (MacMenuData*)menu;
    
    // Convert from 1-based to 0-based indexing
    int itemIndex = item - 1;
    
    if (itemIndex < 0 || itemIndex >= menuData->itemCount) {
        printf("CheckMenuItem: Invalid item %d for menu %d (has %d items)\n", 
               item, menuData->menuID, menuData->itemCount);
        return;
    }

    const Boolean nextChecked = checked ? true : false;
    if (menuData->items[itemIndex].checked == nextChecked) {
        return;
    }

    menuData->items[itemIndex].checked = nextChecked;
    QueueMenuBarRedraw();
}

// StringToNum: Converts Pascal string containing decimal number to long integer
// Mac Classic API: Parses decimal number from string, stops at first non-digit character
// String format: Pascal string with decimal digits, optional leading minus sign
// Error handling: Sets *theNum = 0 if string is empty or contains no valid digits
// Number range: Converts to long integer (-2,147,483,648 to 2,147,483,647)
// Usage: StringToNum("12345", &result); // Sets result = 12345
void StringToNum(const char* theString, SInt32 *theNum)
{
    (*(theNum) = (SInt32)strtol((char *)(theString), NULL, 10));
}

static void DialogApplyTemplate(short dialogID, DialogRecord* dialog)
{
    if (!dialog) {
        return;
    }

    switch (dialogID) {
        case 128:
            snprintf(dialog->title, sizeof(dialog->title), "Error");
            break;
        case 129:
            snprintf(dialog->title, sizeof(dialog->title), "Networking");
            snprintf(dialog->messageText, sizeof(dialog->messageText),
                     "Sorry, but Oberin requires NetSprocket 1.7.1.");
            break;
        case 130:
            snprintf(dialog->title, sizeof(dialog->title), "Oberin Auto-Updater");
            dialog->hasCancelButton = true;
            break;
        case 131:
            snprintf(dialog->title, sizeof(dialog->title), "Update in process");
            snprintf(dialog->messageText, sizeof(dialog->messageText),
                     "Do you really want to abort the Updating process?");
            dialog->hasCancelButton = true;
            break;
        case 132:
            snprintf(dialog->title, sizeof(dialog->title), "Alert");
            break;
        case 133:
            snprintf(dialog->title, sizeof(dialog->title), "Monitor");
            snprintf(dialog->messageText, sizeof(dialog->messageText),
                     "Sorry, but Oberin requires a monitor resolution of at least 800x600.");
            break;
        case 166:
            snprintf(dialog->title, sizeof(dialog->title), "1000 Colors");
            snprintf(dialog->messageText, sizeof(dialog->messageText),
                     "Sorry, but Oberin requires at least thousands of colors.");
            break;
        case 167:
            snprintf(dialog->title, sizeof(dialog->title), "System 8.5");
            snprintf(dialog->messageText, sizeof(dialog->messageText),
                     "Sorry, but this version of Oberin requires Mac OS X.");
            break;
        default:
            snprintf(dialog->title, sizeof(dialog->title), "Dialog");
            break;
    }
}

static short NormalizeDialogItemHit(const DialogRecord* dialog, short rawHit)
{
    if (rawHit <= 0 || !dialog) {
        return 0;
    }

    if (rawHit == dialog->cancelButton && !dialog->hasCancelButton) {
        return dialog->defaultButton;
    }
    return rawHit;
}

DialogPtr GetNewDialog(short dialogID, void *dStorage, WindowPtr behind)
{
    (void)dStorage;
    (void)behind;

    DialogRecord* dialog = (DialogRecord*)calloc(1, sizeof(DialogRecord));
    if (!dialog) {
        printf("GetNewDialog: Out of memory\n");
        return NULL;
    }

    dialog->magic = kDialogRuntimeMagic;
    dialog->dialogID = dialogID;
    dialog->window = NULL;
    dialog->disposed = false;
    dialog->hasCancelButton = false;
    dialog->defaultButton = 1;
    dialog->cancelButton = 2;
    snprintf(dialog->okButtonLabel, sizeof(dialog->okButtonLabel), "OK");
    snprintf(dialog->cancelButtonLabel, sizeof(dialog->cancelButtonLabel), "Cancel");
    DialogApplyTemplate(dialogID, dialog);

    for (int i = 0; i < 4; i++) {
        snprintf(dialog->paramText[i], sizeof(dialog->paramText[i]), "%s", gDialogParamText[i]);
    }
    if (dialog->paramText[0][0] != '\0') {
        snprintf(dialog->messageText, sizeof(dialog->messageText), "%s", dialog->paramText[0]);
    }
    if (dialog->paramText[1][0] != '\0') {
        snprintf(dialog->informativeText, sizeof(dialog->informativeText), "%s", dialog->paramText[1]);
    }

    Rect contentBounds;
    contentBounds.top = 120;
    contentBounds.left = 140;
    contentBounds.bottom = 320;
    contentBounds.right = 560;

    WindowPtr dialogWindow = NULL;
    OSErr err = CreateNewWindow(kModalWindowClass, kWindowCloseBoxAttribute, &contentBounds, &dialogWindow);
    if (err != noErr || !dialogWindow) {
        printf("GetNewDialog: failed to create window for dialog %d (err=%d)\n", dialogID, err);
        free(dialog);
        return NULL;
    }

    dialog->window = dialogWindow;

    Str255 title;
    CopyCStringToMacStr255(dialog->title, title);
    SetWTitle(dialogWindow, title);

    gActiveModalDialog = dialog;
    DrawDialog((DialogPtr)dialog);
    return (DialogPtr)dialog;
}

void ParamText(ConstStr255Param param0, ConstStr255Param param1, ConstStr255Param param2, ConstStr255Param param3)
{
    CopyMacStringToCString(param0, gDialogParamText[0], sizeof(gDialogParamText[0]));
    CopyMacStringToCString(param1, gDialogParamText[1], sizeof(gDialogParamText[1]));
    CopyMacStringToCString(param2, gDialogParamText[2], sizeof(gDialogParamText[2]));
    CopyMacStringToCString(param3, gDialogParamText[3], sizeof(gDialogParamText[3]));

    if (gActiveModalDialog && !gActiveModalDialog->disposed) {
        for (int i = 0; i < 4; i++) {
            snprintf(gActiveModalDialog->paramText[i],
                     sizeof(gActiveModalDialog->paramText[i]),
                     "%s",
                     gDialogParamText[i]);
        }

        if (gDialogParamText[0][0] != '\0') {
            snprintf(gActiveModalDialog->messageText,
                     sizeof(gActiveModalDialog->messageText),
                     "%s",
                     gDialogParamText[0]);
        }
        if (gDialogParamText[1][0] != '\0') {
            snprintf(gActiveModalDialog->informativeText,
                     sizeof(gActiveModalDialog->informativeText),
                     "%s",
                     gDialogParamText[1]);
        }

        DrawDialog((DialogPtr)gActiveModalDialog);
    }
}

void ModalDialog(ModalFilterUPP modalFilter, short *itemHit)
{
    if (itemHit) {
        *itemHit = 0;
    }

    DialogRecord* dialog = gActiveModalDialog;
    if (!dialog || dialog->disposed || !dialog->window) {
        if (itemHit) {
            *itemHit = 1;
        }
        return;
    }

    short resolvedHit = 0;
    DrawDialog((DialogPtr)dialog);


    while (resolvedHit <= 0) {
        EventRecord event;
        if (!WaitNextEvent(everyEvent, &event, 2, NULL)) {
            continue;
        }

        DialogItemIndex filterHit = 0;
        Boolean handledByFilter = false;
        if (modalFilter) {
            handledByFilter = modalFilter((DialogPtr)dialog, &event, &filterHit);
            if (filterHit > 0) {
                resolvedHit = (short)filterHit;
            }
        }

        if (resolvedHit <= 0 && !handledByFilter) {
            switch (event.what) {
                case mouseDown:
                {
                    WindowPtr hitWindow = NULL;
                    short windowPart = FindWindow(event.where, &hitWindow);
                    if (hitWindow != dialog->window) {
                        break;
                    }

                    if (windowPart == inDrag) {
                        Rect dragBounds;
                        if (GetWindowBounds(dialog->window, kWindowStructureRgn, &dragBounds) == noErr) {
                            DragWindow(dialog->window, event.where, &dragBounds);
                        } else {
                            DragWindow(dialog->window, event.where, NULL);
                        }
                        break;
                    }

                    if (windowPart == inGoAway) {
                        resolvedHit = dialog->hasCancelButton ? dialog->cancelButton : dialog->defaultButton;
                        break;
                    }

                    if (windowPart == inContent) {
                        Point local = event.where;
                        SetPortWindowPort(dialog->window);
                        GlobalToLocal(&local);

                        if (PtInRect(local, &dialog->okButtonRect)) {
                            resolvedHit = dialog->defaultButton;
                        } else if (dialog->hasCancelButton && PtInRect(local, &dialog->cancelButtonRect)) {
                            resolvedHit = dialog->cancelButton;
                        }
                    }
                    break;
                }

                case keyDown:
                case autoKey:
                {
                    const char theChar = (char)(event.message & charCodeMask);
                    if ((((event.modifiers & cmdKey) != 0) && (theChar == '.')) || theChar == (char)27) {
                        resolvedHit = dialog->hasCancelButton ? dialog->cancelButton : dialog->defaultButton;
                    } else if (theChar == (char)13 || theChar == (char)3) {
                        resolvedHit = dialog->defaultButton;
                    }
                    break;
                }

                case updateEvt:
                {
                    BeginUpdate(dialog->window);
                    DrawDialog((DialogPtr)dialog);
                    EndUpdate(dialog->window);
                    break;
                }

                default:
                    break;
            }
        }

        resolvedHit = NormalizeDialogItemHit(dialog, resolvedHit);
    }

    if (itemHit) {
        *itemHit = resolvedHit;
    }
}

void DisposeDialog(DialogPtr theDialog)
{
    DialogRecord* dialog = GetRuntimeDialog(theDialog);
    if (!dialog) {
        return;
    }

    if (gActiveModalDialog == dialog) {
        gActiveModalDialog = NULL;
    }

    if (dialog->window) {
        DisposeWindow(dialog->window);
        dialog->window = NULL;
    }

    dialog->disposed = true;
    dialog->magic = 0;
    free(dialog);
}

// PaintRgn: Fills region with current pattern and foreground color using transfer mode
// Mac Classic API: Uses GrafPort's fillPat (8×8 monochrome) or fillPixPat (color pattern)
// Transfer mode: Respects current pnMode (srcCopy, srcXor, srcBic, etc.)
// Clipping: Automatically clipped to port's clipRgn and visRgn intersection
// Region format: Complex compressed scan line data, can be non-rectangular/non-contiguous
// Memory: Region handle must be locked during operation, region data read-only
void PaintRgn(RgnHandle rgn)
{
    if (!rgn) {
        printf("PaintRgn: NULL region handle\n");
        return;
    }
    
    // Get the region bounds to paint
    Rect regionBounds;
    GetRegionBounds(rgn, &regionBounds);
    
    // In Mac Classic, PaintRgn fills the region with the current pattern and foreground color
    // For our implementation, we'll paint a simple filled rectangle using POMME's PaintRect
    PaintRect(&regionBounds);
    
    // Note: This is a simplified implementation. Full Mac Classic PaintRgn would:
    // - Support complex region shapes (not just rectangles)
    // - Use the current pattern (not just solid fill)
    // - Respect the current transfer mode (srcCopy, srcXor, etc.)
}

void OpenRgn(void)
{
    printf("STUB: OpenRgn called (no-op - region creation handled in tb_CreateRegion)\n");
}

void CloseRgn(RgnHandle rgn)
{
    printf("STUB: CloseRgn called (no-op - region creation handled in tb_CreateRegion)\n");
}

static bool IsModifierOnlyKeycode(SDL_Keycode keycode)
{
    switch (keycode) {
        case SDLK_LSHIFT:
        case SDLK_RSHIFT:
        case SDLK_LCTRL:
        case SDLK_RCTRL:
        case SDLK_LALT:
        case SDLK_RALT:
        case SDLK_LGUI:
        case SDLK_RGUI:
        case SDLK_MODE:
        case SDLK_CAPSLOCK:
            return true;
        default:
            return false;
    }
}

static bool TranslateSpecialKeycodeToMacChar(SDL_Keycode keycode, unsigned char* macChar)
{
    if (!macChar) {
        return false;
    }

    switch (keycode) {
        case SDLK_BACKSPACE:
            *macChar = 0x08;
            return true;
        case SDLK_TAB:
            *macChar = 0x09;
            return true;
        case SDLK_RETURN:
        case SDLK_KP_ENTER:
            *macChar = 0x0D;
            return true;
        case SDLK_ESCAPE:
            *macChar = 0x1B;
            return true;
        default:
            return false;
    }
}

static bool TranslateSpecialKeycodeToMacKeyCode(SDL_Keycode keycode, UInt16* macKeyCode)
{
    if (!macKeyCode) {
        return false;
    }

    switch (keycode) {
        case SDLK_BACKSPACE:
            *macKeyCode = DeleteKey;
            return true;
        case SDLK_TAB:
            *macKeyCode = TabKey;
            return true;
        case SDLK_RETURN:
        case SDLK_KP_ENTER:
            *macKeyCode = ReturnKey;
            return true;
        case SDLK_ESCAPE:
            *macKeyCode = EscKey;
            return true;
        case SDLK_SPACE:
            *macKeyCode = SpaceBar;
            return true;
        case SDLK_LEFT:
            *macKeyCode = ArrowLeftKey;
            return true;
        case SDLK_RIGHT:
            *macKeyCode = ArrowRightKey;
            return true;
        case SDLK_UP:
            *macKeyCode = ArrowUpKey;
            return true;
        case SDLK_DOWN:
            *macKeyCode = ArrowDownKey;
            return true;
        case SDLK_HOME:
            *macKeyCode = HomeKey;
            return true;
        case SDLK_END:
            *macKeyCode = EndKey;
            return true;
        case SDLK_PAGEUP:
            *macKeyCode = PageUpKey;
            return true;
        case SDLK_PAGEDOWN:
            *macKeyCode = PageDownKey;
            return true;
        case SDLK_DELETE:
            *macKeyCode = DelKey;
            return true;
        case SDLK_INSERT:
            *macKeyCode = HelpKey;
            return true;
        case SDLK_F1:
            *macKeyCode = Function1Key;
            return true;
        case SDLK_F2:
            *macKeyCode = Function2Key;
            return true;
        case SDLK_F3:
            *macKeyCode = Function3Key;
            return true;
        case SDLK_F4:
            *macKeyCode = Function4Key;
            return true;
        case SDLK_F5:
            *macKeyCode = Function5Key;
            return true;
        case SDLK_F6:
            *macKeyCode = Function6Key;
            return true;
        case SDLK_F7:
            *macKeyCode = Function7Key;
            return true;
        case SDLK_F8:
            *macKeyCode = Function8Key;
            return true;
        case SDLK_F9:
            *macKeyCode = Function9Key;
            return true;
        case SDLK_F10:
            *macKeyCode = Function10Key;
            return true;
        case SDLK_F11:
            *macKeyCode = Function11Key;
            return true;
        case SDLK_F12:
            *macKeyCode = Function12Key;
            return true;
        case SDLK_F13:
            *macKeyCode = Function13Key;
            return true;
        case SDLK_F14:
            *macKeyCode = Function14Key;
            return true;
        case SDLK_F15:
            *macKeyCode = Function15Key;
            return true;
        case SDLK_KP_0:
            *macKeyCode = KeyPad0Key;
            return true;
        case SDLK_KP_1:
            *macKeyCode = KeyPad1Key;
            return true;
        case SDLK_KP_2:
            *macKeyCode = KeyPad2Key;
            return true;
        case SDLK_KP_3:
            *macKeyCode = KeyPad3Key;
            return true;
        case SDLK_KP_4:
            *macKeyCode = KeyPad4Key;
            return true;
        case SDLK_KP_5:
            *macKeyCode = KeyPad5Key;
            return true;
        case SDLK_KP_6:
            *macKeyCode = KeyPad6Key;
            return true;
        case SDLK_KP_7:
            *macKeyCode = KeyPad7Key;
            return true;
        case SDLK_KP_8:
            *macKeyCode = KeyPad8Key;
            return true;
        case SDLK_KP_9:
            *macKeyCode = KeyPad9Key;
            return true;
        case SDLK_KP_PERIOD:
            *macKeyCode = KeyPadDecimalKey;
            return true;
        case SDLK_KP_PLUS:
            *macKeyCode = KeyPadPlusKey;
            return true;
        case SDLK_KP_MINUS:
            *macKeyCode = KeyPadMinusKey;
            return true;
        case SDLK_KP_MULTIPLY:
            *macKeyCode = KeyPadAsteriskKey;
            return true;
        case SDLK_KP_DIVIDE:
            *macKeyCode = KeyPadDivideKey;
            return true;
        case SDLK_KP_EQUALS:
            *macKeyCode = KeyPadEqualKey;
            return true;
        case SDLK_NUMLOCKCLEAR:
            *macKeyCode = KeyPadClearKey;
            return true;
        default:
            return false;
    }
}

static bool ShouldDeferPrintableKeycodeToTextInput(SDL_Keycode keycode, SDL_Keymod mods)
{
    // Let text composition (layout, shift, caps lock, IME) come from SDL text events,
    // except when shortcut modifiers are active.
    if (mods & (SDL_KMOD_GUI | SDL_KMOD_CTRL)) {
        return false;
    }

    return (keycode >= 0x20 && keycode <= 0x7E);
}

static void EnsureTextInputActiveForWindow(SDL_Window *window)
{
    if (window == NULL)
    {
        return;
    }

    if (!SDL_TextInputActive(window))
    {
        (void)SDL_StartTextInput(window);
    }
}

static void EnsureTextInputEnabledForKnownWindows(void)
{
    SDL_Window *targetWindow = SDL_GetKeyboardFocus();

    if (targetWindow == NULL)
    {
        targetWindow = SDL_GetMouseFocus();
    }

    if (targetWindow == NULL)
    {
        int frontVisibleWindowIndex = FindFrontVisibleWindowIndex();
        if (frontVisibleWindowIndex >= 0 &&
            frontVisibleWindowIndex < windowCount &&
            windowMap[frontVisibleWindowIndex].initialized)
        {
            targetWindow = windowMap[frontVisibleWindowIndex].sdlWindow;
        }
    }

    EnsureTextInputActiveForWindow(targetWindow);
}

// Preserve mask-mismatched events across WaitNextEvent() calls so key-only polling
// cannot steal mouse clicks from the main everyEvent loop.
#define WAIT_NEXT_EVENT_DEFERRED_CAPACITY 512
static SDL_Event gWaitNextEventDeferredEvents[WAIT_NEXT_EVENT_DEFERRED_CAPACITY];
static int gWaitNextEventDeferredCount = 0;


static bool WaitNextEventMatchesMask(const SDL_Event* event, short eventMask)
{
    if (event == NULL)
    {
        return false;
    }

    switch (event->type)
    {
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
            return (eventMask & mDownMask) != 0;
        case SDL_EVENT_MOUSE_BUTTON_UP:
            return (eventMask & mUpMask) != 0;
        case SDL_EVENT_KEY_DOWN:
            return (eventMask & (keyDownMask | autoKeyMask)) != 0;
        case SDL_EVENT_TEXT_INPUT:
            return (eventMask & keyDownMask) != 0;
        case SDL_EVENT_WINDOW_EXPOSED:
        case SDL_EVENT_WINDOW_SHOWN:
        case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
            return (eventMask & updateMask) != 0;
        case SDL_EVENT_WINDOW_FOCUS_GAINED:
        case SDL_EVENT_WINDOW_FOCUS_LOST:
            return (eventMask & (1 << activateEvt)) != 0;
        case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
        case SDL_EVENT_QUIT:
            return true;
        default:
            return false;
    }
}

static bool WaitNextEventCanBeDeferred(const SDL_Event* event)
{
    if (event == NULL)
    {
        return false;
    }

    switch (event->type)
    {
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_TEXT_INPUT:
        case SDL_EVENT_WINDOW_EXPOSED:
        case SDL_EVENT_WINDOW_SHOWN:
        case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
        case SDL_EVENT_WINDOW_FOCUS_GAINED:
        case SDL_EVENT_WINDOW_FOCUS_LOST:
            return true;
        default:
            return false;
    }
}

static void WaitNextEventQueueDeferredEvent(const SDL_Event* event)
{
    if (!WaitNextEventCanBeDeferred(event))
    {
        return;
    }

    if (gWaitNextEventDeferredCount >= WAIT_NEXT_EVENT_DEFERRED_CAPACITY)
    {
        SDL_memmove(&gWaitNextEventDeferredEvents[0],
                    &gWaitNextEventDeferredEvents[1],
                    sizeof(SDL_Event) * (WAIT_NEXT_EVENT_DEFERRED_CAPACITY - 1));
        gWaitNextEventDeferredCount = WAIT_NEXT_EVENT_DEFERRED_CAPACITY - 1;
        LOG_WARN("WaitNextEvent: deferred SDL event queue full; dropping oldest deferred event");
    }

    gWaitNextEventDeferredEvents[gWaitNextEventDeferredCount++] = *event;
}

static bool WaitNextEventTakeDeferredEvent(short eventMask, SDL_Event* outEvent)
{
    if (outEvent == NULL)
    {
        return false;
    }

    for (int i = 0; i < gWaitNextEventDeferredCount; i++)
    {
        if (!WaitNextEventMatchesMask(&gWaitNextEventDeferredEvents[i], eventMask))
        {
            continue;
        }

        *outEvent = gWaitNextEventDeferredEvents[i];
        if (i + 1 < gWaitNextEventDeferredCount)
        {
            SDL_memmove(&gWaitNextEventDeferredEvents[i],
                        &gWaitNextEventDeferredEvents[i + 1],
                        sizeof(SDL_Event) * (gWaitNextEventDeferredCount - i - 1));
        }
        gWaitNextEventDeferredCount--;
        return true;
    }

    return false;
}


static bool ShouldRenderOnWaitNextEventReturn(bool shouldRenderOnReturn, bool returnedEvent)
{
    if (!shouldRenderOnReturn)
        return false;


    return true;
}


// WaitNextEvent: Primary event retrieval function for Mac Classic API compatibility
// Waits for events matching eventMask, yields CPU during sleep period for cooperative multitasking
// Returns true if matching event found, false if timeout expired with no matching events
Boolean WaitNextEvent(short eventMask, EventRecord *theEvent, UInt32 sleep, RgnHandle mouseRgn)
{
    // CRITICAL: Mac Classic WaitNextEvent() returned GLOBAL screen coordinates in theEvent->where
    // Research confirmed: "WaitNextEvent reports the location of the cursor's hot spot in global coordinates"
    // Current issue: We provide window-relative coordinates, breaking FindWindow() and window interactions
    // Solution needed: Convert SDL window-relative → global screen coordinates
    
    // Key-only polls (used by legacy key-repeat paths) can be called multiple times per
    // main-loop iteration. Rendering on each early return multiplies compositor work and
    // can cause visible frame spikes. Keep render-on-return for all other masks.
    const short keyMaskOnly = (short)(keyDownMask + autoKeyMask);
    const bool isKeyOnlyPoll = ((eventMask & keyMaskOnly) != 0) && ((eventMask & ~keyMaskOnly) == 0);
    const bool shouldRenderOnReturn = !isKeyOnlyPoll;

    // Keep rendering responsive even when this function exits early on handled events.
#define RETURN_WAIT_NEXT_EVENT(value) \
    do { \
        if (ShouldRenderOnWaitNextEventReturn(shouldRenderOnReturn, (value))) { \
            RenderDamagedPommeWindows(); \
        } \
        return (value); \
    } while (0)

    // Validate parameters
    if (!theEvent) {
        RETURN_WAIT_NEXT_EVENT(false);
    }

    EnsureTextInputEnabledForKnownWindows();

    // PRE-CHECK: Handle pending menu selections BEFORE waiting for new SDL events
    // This ensures menu selections are delivered immediately and deterministically
    // (ImGui sets gHasMenuSelection during rendering, not during event processing)
    if (gHasMenuSelection && (eventMask & mDownMask)) {
        gImGuiMenuInteractionActive = false;
        gImGuiMouseCaptured = false;
        // Preserve classic handoff semantics: synthesized menu clicks must route
        // through FindWindow()->inMenuBar so DoMouseDown invokes MenuSelect().
        gSimulateMenuBarClick = true;
        theEvent->what = mouseDown;
        theEvent->where = gOriginalMenuClickPoint;  // Use persisted global coordinates
        theEvent->message = 0;
        theEvent->when = TickCount();
        
        // Set current modifier key state
        SDL_Keymod mods = SDL_GetModState();
        theEvent->modifiers = 0;
        if (mods & SDL_KMOD_GUI) theEvent->modifiers |= cmdKey;
#if !defined(__APPLE__)
        if (mods & SDL_KMOD_CTRL) theEvent->modifiers |= cmdKey;
#endif
        if (mods & SDL_KMOD_SHIFT) theEvent->modifiers |= macShiftKey;
        if (mods & SDL_KMOD_ALT) theEvent->modifiers |= macOptionKey;
        if (mods & SDL_KMOD_CTRL) theEvent->modifiers |= macControlKey;
        
        RETURN_WAIT_NEXT_EVENT(true);
    }
    
    // Initialize event record to default state
    theEvent->what = nullEvent;
    theEvent->message = 0;
    theEvent->when = TickCount();
    theEvent->where.h = 0;
    theEvent->where.v = 0;
    theEvent->modifiers = 0;
    
    // Convert Mac Classic sleep (1/60 second units) to SDL milliseconds
    UInt32 timeoutMs;
    if (sleep == 0) {
        timeoutMs = 0;                    // Immediate polling - no wait
    } else if (sleep == 0xFFFFFFFF) {
        timeoutMs = 0xFFFFFFFF;           // Wait indefinitely (large timeout)
    } else {
        timeoutMs = (sleep * 1000) / 60;  // Convert ticks to milliseconds
    }


    const UInt32 kWaitNextEventInfiniteTimeout = 0xFFFFFFFFu;
    const Uint64 waitStartTicks = SDL_GetTicks();
    UInt32 remainingTimeoutMs = timeoutMs;

    // Pull deferred mask-mismatched events first, then SDL's live queue.
    for (;;) {
        SDL_Event sdlEvent;
        bool haveEvent = WaitNextEventTakeDeferredEvent(eventMask, &sdlEvent);
        if (!haveEvent) {
            if (!SDL_WaitEventTimeout(&sdlEvent, remainingTimeoutMs)) {
                break;
            }
        }


        if (isKeyOnlyPoll) {
            const bool isKeyLikeEvent =
                (sdlEvent.type == SDL_EVENT_KEY_DOWN) ||
#ifdef OBERIN_NATIVE_CHARACTER_CREATOR_UI
                // Native text widgets need releases even after their dialog was
                // dismissed by key-down. Dropping them leaves Tab/Ctrl latched.
                // The classic path below still emits no key-up event.
                (sdlEvent.type == SDL_EVENT_KEY_UP) ||
#endif
                (sdlEvent.type == SDL_EVENT_TEXT_INPUT);
            if (!isKeyLikeEvent) {
                // Key-repeat polling runs multiple times per loop. Let the normal
                // everyEvent pass process non-key events to avoid draining large
                // queues (mouse/window) inside key-only polls.
                WaitNextEventQueueDeferredEvent(&sdlEvent);
                break;
            }
        }

        
        // STEP 1: Capture and persist original coordinates BEFORE ImGui processing
        if (sdlEvent.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
            // Capture and PERSIST original mouse coordinates for menu processing
            // Store globally so synthetic mouseDown can use correct coordinates even when
            // the menu selection completes on a later mouseUp event
            SDL_Window* eventWindow = SDL_GetWindowFromEvent(&sdlEvent);
            if (eventWindow) {
                int winX, winY;
                GetWindowGlobalOriginForInput(eventWindow, &winX, &winY);

                // Convert to global coordinates and persist
                gOriginalMenuClickPoint.h = (short)(winX + sdlEvent.button.x);
                gOriginalMenuClickPoint.v = (short)(winY + sdlEvent.button.y);
            }
        }


        DragManager_HandleSDLEvent(&sdlEvent);

        // STEP 2: Let ImGui process the event (after capturing coordinates)
        bool imguiWantsEvent = false;
        SDL_Window* eventWindow = SDL_GetWindowFromEvent(&sdlEvent);
        int eventWindowIndex = FindWindowIndexForEventWindow(eventWindow, &sdlEvent);
        bool forceImGuiMenuCapture = false;
        bool forceImGuiDialogCapture = false;
        const bool isMouseLikeEvent =
            (sdlEvent.type == SDL_EVENT_MOUSE_BUTTON_DOWN ||
             sdlEvent.type == SDL_EVENT_MOUSE_BUTTON_UP ||
             sdlEvent.type == SDL_EVENT_MOUSE_MOTION ||
             sdlEvent.type == SDL_EVENT_MOUSE_WHEEL);
        const bool menuWasActiveAtEventStart = gImGuiMenuInteractionActive;
        const int menuWindowIndex = FindFrontVisibleMenuWindowIndex();
        const int sourceEventWindowIndex = eventWindowIndex;
        const bool menuWindowReady =
            (menuWindowIndex >= 0 &&
             menuWindowIndex < windowCount &&
             windowMap[menuWindowIndex].initialized &&
             windowMap[menuWindowIndex].imguiContext != NULL);

        if (menuWasActiveAtEventStart &&
            sdlEvent.type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
            sdlEvent.button.button == SDL_BUTTON_LEFT) {
            if (!menuWindowReady) {
                DismissActiveImGuiMenuInteraction(menuWindowIndex);
            }
            // While a menu popup is active, the click that resolves or dismisses it
            // must never leak into gameplay/world input.
            forceImGuiMenuCapture = true;
        }

        if (isMouseLikeEvent && menuWindowReady) {
            if (menuWasActiveAtEventStart) {
                const bool eventTargetsMenuWindow = (sourceEventWindowIndex == menuWindowIndex);
                const bool isPrimaryMouseDown =
                    (sdlEvent.type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
                     sdlEvent.button.button == SDL_BUTTON_LEFT);
                if (!eventTargetsMenuWindow && isPrimaryMouseDown) {
                    // Native menu windows are separate SDL windows. If the click lands in a
                    // different window, dismiss the menu immediately and let the target
                    // window receive the same classic mouseDown instead of rerouting it
                    // through the menu context with mismatched local coordinates.
                    DismissActiveImGuiMenuInteraction(menuWindowIndex);
                    RenderWindowContent(menuWindowIndex);
                } else
                {
                    // Keep active menu interaction bound to the menu window context across
                    // all windows so popup hits still resolve even when geometrically
                    // overlapping another window.
                    eventWindowIndex = menuWindowIndex;
                    forceImGuiMenuCapture = true;
                }
            }

            if (IsEventInWindowMenuBarRow(&sdlEvent, menuWindowIndex)) {
                if (eventWindowIndex == menuWindowIndex) {
                    // Native first-click capture: menu-row clicks should never
                    // propagate into world input before ImGui opens the menu.
                    forceImGuiMenuCapture = true;
                }
            }
        }

        if (forceImGuiMenuCapture) {
            gImGuiMouseCaptured = true;
        }

        if (isMouseLikeEvent && WindowHasActiveMainWindowDialogOverlay(eventWindowIndex)) {
            // Dialog overlays use Dear ImGui controls; consume pointer events that
            // hit that window so first-click button activation is reliable.
            forceImGuiDialogCapture = true;
            gImGuiMouseCaptured = true;
        }

#ifdef OBERIN_NATIVE_CHARACTER_CREATOR_UI
        // Creator text must never also reach the legacy login fields or shortcuts.
        const bool creatorCapturesInput = eventWindowIndex >= 0 &&
            ncc_IsActiveForWindow(tb_GetWindowMatch((WindowPtr)windowMap[eventWindowIndex].gworld));
        if (creatorCapturesInput && (isMouseLikeEvent || sdlEvent.type == SDL_EVENT_KEY_DOWN ||
            sdlEvent.type == SDL_EVENT_KEY_UP || sdlEvent.type == SDL_EVENT_TEXT_INPUT))
        {
            forceImGuiDialogCapture = true;
        }
#endif

        if (eventWindowIndex >= 0 && windowMap[eventWindowIndex].imguiContext) {
            ImGui::SetCurrentContext(windowMap[eventWindowIndex].imguiContext);
            // SDL can deliver a click without a preceding motion event. The
            // ImGui backend forwards button state only, so supply the actual
            // local position before the click, never a different window's.
            if (eventWindowIndex == sourceEventWindowIndex &&
                (sdlEvent.type == SDL_EVENT_MOUSE_BUTTON_DOWN || sdlEvent.type == SDL_EVENT_MOUSE_BUTTON_UP)) {
                ImGui::GetIO().AddMousePosEvent(sdlEvent.button.x, sdlEvent.button.y);
            }
            ImGui_ImplSDL3_ProcessEvent(&sdlEvent);  // Always call this to update ImGui state

            // Check if ImGui actually wants this specific event type
            ImGuiIO& io = ImGui::GetIO();

            // Update global mouse capture state (for gameplay input suppression)
            gImGuiMouseCaptured = io.WantCaptureMouse || forceImGuiMenuCapture || forceImGuiDialogCapture
                ;

            switch (sdlEvent.type) {
                case SDL_EVENT_MOUSE_BUTTON_DOWN:
                case SDL_EVENT_MOUSE_BUTTON_UP:
                case SDL_EVENT_MOUSE_MOTION:
                case SDL_EVENT_MOUSE_WHEEL:
                    imguiWantsEvent = io.WantCaptureMouse || forceImGuiMenuCapture || forceImGuiDialogCapture;
                    break;
                case SDL_EVENT_KEY_DOWN:
                case SDL_EVENT_KEY_UP:
                case SDL_EVENT_TEXT_INPUT:
                    // Oberin uses ImGui for menu bars only. Let ImGui consume keyboard
                    // events strictly while a menu interaction is active.
                    imguiWantsEvent = io.WantCaptureKeyboard && gImGuiMenuInteractionActive;
                    break;
                default:
                    imguiWantsEvent = false;  // ImGui doesn't care about other events
                    break;
            }
        }
        if (forceImGuiMenuCapture || forceImGuiDialogCapture) {
            // Ensure forced menu-captured events are swallowed even when no ImGui
            // context is associated with the originating event window.
            imguiWantsEvent = true;
        }
        
        // STEP 2: Handle ImGui events while preserving Mac Classic event flow
        // When ImGui captures an event, render its frame immediately so MenuItem() can set gHasMenuSelection
        if (imguiWantsEvent) {
            // Find which window captured the event and render its ImGui frame now
            if (eventWindowIndex >= 0) {
                // Render ImGui frame immediately to process menu selection
                RenderWindowContent(eventWindowIndex);
            }

            
            // If a menu selection was made, synthesize a mouseDown event and return immediately
            if (gHasMenuSelection) {
                // Synthesize mouseDown event with captured coordinates
                // Ensure FindWindow routes this synthetic click to menu handling.
                gSimulateMenuBarClick = true;
                theEvent->what = mouseDown;
                theEvent->where = gOriginalMenuClickPoint;
                
                // Set modifiers from current SDL state
                SDL_Keymod mods = SDL_GetModState();
                if (mods & SDL_KMOD_GUI) theEvent->modifiers |= cmdKey;
#if !defined(__APPLE__)
                if (mods & SDL_KMOD_CTRL) theEvent->modifiers |= cmdKey;
#endif
                if (mods & SDL_KMOD_SHIFT) theEvent->modifiers |= macShiftKey;
                if (mods & SDL_KMOD_ALT) theEvent->modifiers |= macOptionKey;
                if (mods & SDL_KMOD_CTRL) theEvent->modifiers |= macControlKey;
                
                theEvent->when = TickCount();
                
                RETURN_WAIT_NEXT_EVENT(true);  // Menu selection made - dispatch mouseDown event immediately
            }

            {
                if (menuWasActiveAtEventStart &&
                    forceImGuiMenuCapture &&
                    !forceImGuiDialogCapture &&
                    !gHasMenuSelection &&
                    !gImGuiMenuInteractionActive) {
                    // Native should match the classic one-click dismissal behavior: a click
                    // that merely closes an open menu still dispatches to the window under it.
                    gImGuiMouseCaptured = false;
                } else
                {
                    // No menu selection - block the event
                    RETURN_WAIT_NEXT_EVENT(false);
                }
            }
        }

        
        // STEP 3: Convert to Mac Classic event as normal (ImGui didn't want it)
        // A fast chord can be released before we dequeue the key press.
        // Keep the modifier snapshot attached to that key, even when a
        // preceding modifier-only event was skipped in this polling loop.
        SDL_Keymod mods = (sdlEvent.type == SDL_EVENT_KEY_DOWN || sdlEvent.type == SDL_EVENT_KEY_UP)
            ? sdlEvent.key.mod : SDL_GetModState();
        theEvent->modifiers = 0;
        if (mods & SDL_KMOD_GUI) theEvent->modifiers |= cmdKey;
#if !defined(__APPLE__)
        if (mods & SDL_KMOD_CTRL) theEvent->modifiers |= cmdKey;
#endif
        if (mods & SDL_KMOD_SHIFT) theEvent->modifiers |= macShiftKey;
        if (mods & SDL_KMOD_ALT) theEvent->modifiers |= macOptionKey;
        if (mods & SDL_KMOD_CTRL) theEvent->modifiers |= macControlKey;
        
        // Set event timestamp
        theEvent->when = TickCount();
        
        // Get mouse position and convert to GLOBAL coordinates (Mac Classic behavior)
        float localX, localY;
        SDL_Window* currentWindow = NULL;
        
        if (sdlEvent.type == SDL_EVENT_MOUSE_BUTTON_DOWN ||
            sdlEvent.type == SDL_EVENT_MOUSE_BUTTON_UP) {
            localX = sdlEvent.button.x;
            localY = sdlEvent.button.y;
            currentWindow = SDL_GetWindowFromID(sdlEvent.button.windowID);
        } else if (sdlEvent.type == SDL_EVENT_MOUSE_MOTION) {
            localX = sdlEvent.motion.x;
            localY = sdlEvent.motion.y;
            currentWindow = SDL_GetWindowFromID(sdlEvent.motion.windowID);
        } else {
            SDL_GetMouseState(&localX, &localY);
            currentWindow = SDL_GetMouseFocus();
        }
        
        // Convert SDL window-relative coordinates to Mac Classic global coordinates
        if (currentWindow) {
            int windowX, windowY;
            GetWindowGlobalOriginForInput(currentWindow, &windowX, &windowY);
            
            // Convert to global screen coordinates
            theEvent->where.h = (short)(localX + windowX);
            theEvent->where.v = (short)(localY + windowY);
        } else {
            // No window - use coordinates as-is (might be desktop click)
            theEvent->where.h = (short)localX;
            theEvent->where.v = (short)localY;
        }

        
        // Convert SDL event to Mac Classic event with proper mask filtering.
        // Unmatched mask events are deferred after ImGui/drag side effects run.
        bool shouldDeferForMaskMismatch = false;
        switch (sdlEvent.type) {
            case SDL_EVENT_MOUSE_BUTTON_DOWN:
                if (eventMask & mDownMask) {
                    theEvent->what = mouseDown;
                    RETURN_WAIT_NEXT_EVENT(true);
                }
                shouldDeferForMaskMismatch = true;
                break;
                
            case SDL_EVENT_MOUSE_BUTTON_UP:
                if (eventMask & mUpMask) {
                    theEvent->what = mouseUp;
                    RETURN_WAIT_NEXT_EVENT(true);
                }
                shouldDeferForMaskMismatch = true;
                break;
                
            case SDL_EVENT_KEY_DOWN:
                if (eventMask & keyDownMask) {
                    // Check for special key combinations first
                    if ((mods & SDL_KMOD_GUI) && sdlEvent.key.key == SDLK_Q) {
                        // Cmd+Q always generates quit event regardless of mask
                        theEvent->what = kHighLevelEvent;
                        theEvent->message = kAEQuitApplication;
                        RETURN_WAIT_NEXT_EVENT(true);
                    }

                    if (IsModifierOnlyKeycode(sdlEvent.key.key)) {
                        break;
                    }

                    if (ShouldDeferPrintableKeycodeToTextInput(sdlEvent.key.key, mods)) {
                        break;
                    }

                    unsigned char macChar = 0;
                    UInt16 macKeyCode = 0;
                    const bool hasMacSpecialChar = TranslateSpecialKeycodeToMacChar(sdlEvent.key.key, &macChar);
                    (void)TranslateSpecialKeycodeToMacKeyCode(sdlEvent.key.key, &macKeyCode);
                    if (!hasMacSpecialChar) {
                        // Mac events carry keyCode for navigation/function keys and reserve
                        // charCode for actual text/control characters.
                        if (macKeyCode != 0) {
                            macChar = 0;
                        } else if ((sdlEvent.key.key >= 0x20) && (sdlEvent.key.key <= 0x7E)) {
                            macChar = (unsigned char)(sdlEvent.key.key & charCodeMask);
                        } else {
                            macChar = 0;
                        }
                    }

                    // Generate keyDown for initial press, autoKey for repeats
                    theEvent->what = sdlEvent.key.repeat ? autoKey : keyDown;
                    theEvent->message = (intptr_t)((((UInt32)macKeyCode) << 8) | (UInt32)macChar);
                    RETURN_WAIT_NEXT_EVENT(true);
                }
                
                // Handle autoKey events separately if only autoKey mask is set
                if ((eventMask & autoKeyMask) && sdlEvent.key.repeat) {
                    if (IsModifierOnlyKeycode(sdlEvent.key.key)) {
                        break;
                    }

                    if (ShouldDeferPrintableKeycodeToTextInput(sdlEvent.key.key, mods)) {
                        break;
                    }

                    unsigned char macChar = 0;
                    UInt16 macKeyCode = 0;
                    const bool hasMacSpecialChar = TranslateSpecialKeycodeToMacChar(sdlEvent.key.key, &macChar);
                    (void)TranslateSpecialKeycodeToMacKeyCode(sdlEvent.key.key, &macKeyCode);
                    if (!hasMacSpecialChar) {
                        if (macKeyCode != 0) {
                            macChar = 0;
                        } else if ((sdlEvent.key.key >= 0x20) && (sdlEvent.key.key <= 0x7E)) {
                            macChar = (unsigned char)(sdlEvent.key.key & charCodeMask);
                        } else {
                            macChar = 0;
                        }
                    }

                    theEvent->what = autoKey;
                    theEvent->message = (intptr_t)((((UInt32)macKeyCode) << 8) | (UInt32)macChar);
                    RETURN_WAIT_NEXT_EVENT(true);
                }
                if (!(eventMask & keyDownMask) &&
                    !((eventMask & autoKeyMask) && sdlEvent.key.repeat)) {
                    shouldDeferForMaskMismatch = true;
                }
                break;

            case SDL_EVENT_TEXT_INPUT:
                if ((mods & (SDL_KMOD_GUI | SDL_KMOD_CTRL)) != 0) {
                    // Shortcut chords can produce a printable text event after the
                    // keyDown menu accelerator path has already fired. Swallow it so
                    // commands like Cmd/Ctrl+A do not execute twice.
                    break;
                }
#if !defined(_SERVERONLY) && !defined(OBERIN_DISABLE_SHELL_MAIN) && !defined(OBERIN_FX_RUNTIME_CONTEXT_NO_LEGACY_GLOBALS)
                // Classic key events carry one byte. Preserve complete native
                // UTF-8 text only for the active offline login password field.
                if ((eventMask & keyDownMask) && !onLine && eventWindowIndex >= 0
                    && tb_GetWindowMatch((WindowPtr)windowMap[eventWindowIndex].gworld) == tbLogOnWindow
                    && sp_HandleNativePasswordTextInput(sdlEvent.text.text))
                {
                    theEvent->what = nullEvent;
                    theEvent->message = 0;
                    RETURN_WAIT_NEXT_EVENT(true);
                }
#endif
                if ((eventMask & keyDownMask) &&
                    sdlEvent.text.text[0] != '\0' &&
                    (unsigned char)sdlEvent.text.text[0] >= 0x20 &&
                    (unsigned char)sdlEvent.text.text[0] <= 0x7E) {
                    theEvent->what = keyDown;
                    theEvent->message = (unsigned char)sdlEvent.text.text[0];
                    RETURN_WAIT_NEXT_EVENT(true);
                }
                if (!(eventMask & keyDownMask)) {
                    shouldDeferForMaskMismatch = true;
                }
                break;
                
            case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
                // Window close button clicked - check window class to determine behavior
                {
                    SDL_Window* closedWindow = SDL_GetWindowFromEvent(&sdlEvent);
                    if (closedWindow) {
                        WindowPtr macWindow = NULL;
                        WindowClass winClass = kFloatingWindowClass;
                        short winAttributes = kWindowNoAttributes;
                        int windowIndex = -1;

                        for (int i = 0; i < windowCount; i++) {
                            if (windowMap[i].sdlWindow == closedWindow) {
                                windowIndex = i;
                                macWindow = (WindowPtr)windowMap[i].gworld;
                                winClass = windowMap[i].windowClass;
                                winAttributes = windowMap[i].windowAttributes;
                                break;
                            }
                        }

                        if (windowIndex < 0 || macWindow == NULL) {
                            printf("WaitNextEvent: Window close requested for unknown window - ignoring\n");
                            theEvent->what = nullEvent;
                            theEvent->message = 0;
                            RETURN_WAIT_NEXT_EVENT(true);
                        }

                        if ((winAttributes & kWindowCloseBoxAttribute) == 0) {
                            // Explicitly non-closable windows (for example forced-dismiss
                            // dialogs) stay alive until app code dismisses them.
                            theEvent->what = nullEvent;
                            theEvent->message = 0;
                            RETURN_WAIT_NEXT_EVENT(true);
                        }

                        if (winClass == kDocumentWindowClass) {
#ifdef OBERIN_NATIVE_CHARACTER_CREATOR_UI
                            if (ncc_IsActiveForWindow(tb_GetWindowMatch(macWindow)))
                            {
                                ncc_Cancel();
                            }
#endif
                            printf("WaitNextEvent: Document window close -> quit application\n");
                            theEvent->what = kHighLevelEvent;
                            theEvent->message = kAEQuitApplication;
                            RETURN_WAIT_NEXT_EVENT(true);
                        } else {
                            if (macWindow != NULL) {
                                int match = tb_GetWindowMatch(macWindow);
                                if (match != -1) {
                                    gr_CloseFloatingWindow(match);
                                    gr_SaveWindowPrefs();
                                }
                            }

                            theEvent->what = nullEvent;
                            theEvent->message = 0;
                            RETURN_WAIT_NEXT_EVENT(true);
                        }
                    }
                }
                break;
                
            case SDL_EVENT_QUIT:
                // System quit (Cmd+Q, Force Quit, etc.) - always quit
                theEvent->what = kHighLevelEvent;
                theEvent->message = kAEQuitApplication;
                RETURN_WAIT_NEXT_EVENT(true);
                
            case SDL_EVENT_WINDOW_EXPOSED:
            case SDL_EVENT_WINDOW_SHOWN:
            case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
                // Window needs redrawing
                if (eventMask & updateMask) {
                    // CRITICAL: Must pass WindowPtr (GWorldPtr), not SDL window ID
                    // Shell's updateEvt handler expects Mac WindowPtr in message field
                    SDL_Window* exposed = SDL_GetWindowFromEvent(&sdlEvent);
                    WindowPtr macWindow = NULL;
                    for (int i = 0; i < windowCount; i++) {
                        if (windowMap[i].sdlWindow == exposed) {
                            macWindow = (WindowPtr)windowMap[i].gworld;
                            break;
                        }
                    }
                    if (macWindow) {
                        theEvent->what = updateEvt;
                        theEvent->message = (intptr_t)macWindow;  // WindowPtr expected by game
                        RETURN_WAIT_NEXT_EVENT(true);
                    }
                }
                if (!(eventMask & updateMask)) {
                    shouldDeferForMaskMismatch = true;
                }
                break;

            case SDL_EVENT_WINDOW_FOCUS_GAINED:
            case SDL_EVENT_WINDOW_FOCUS_LOST:
                // Window activation events
                if (eventMask & (1 << activateEvt)) {
                    SDL_Window* focusWindow = SDL_GetWindowFromEvent(&sdlEvent);

                    // Some SDL paths populate windowID but not event window pointer.
                    if (focusWindow == NULL && sdlEvent.window.windowID != 0) {
                        focusWindow = SDL_GetWindowFromID(sdlEvent.window.windowID);
                    }

                    int mappedWindowIndex = FindWindowIndexForEventWindow(focusWindow, &sdlEvent);
                    if (mappedWindowIndex < 0 || mappedWindowIndex >= windowCount) {
                        RETURN_WAIT_NEXT_EVENT(false);
                    }

                    if (!windowMap[mappedWindowIndex].initialized || windowMap[mappedWindowIndex].gworld == NULL) {
                        RETURN_WAIT_NEXT_EVENT(false);
                    }

                    WindowPtr macWindow = (WindowPtr)windowMap[mappedWindowIndex].gworld;
                    theEvent->what = activateEvt;
                    theEvent->message = (intptr_t)macWindow;
                    if (sdlEvent.type == SDL_EVENT_WINDOW_FOCUS_GAINED) {
                        EnsureTextInputActiveForWindow(focusWindow);
                        theEvent->modifiers |= 0x0001;
                    } else {
                        theEvent->modifiers &= ~0x0001;
                    }

                    RETURN_WAIT_NEXT_EVENT(true);
                }
                if (!(eventMask & (1 << activateEvt))) {
                    shouldDeferForMaskMismatch = true;
                }
                break;
                
            default:
                // Unhandled SDL event type - will return false
                break;
        }

        if (shouldDeferForMaskMismatch) {
            WaitNextEventQueueDeferredEvent(&sdlEvent);
        }

        if (timeoutMs == 0) {
            break;
        }

        if (timeoutMs != kWaitNextEventInfiniteTimeout) {
            const Uint64 elapsed = SDL_GetTicks() - waitStartTicks;
            if (elapsed >= timeoutMs) {
                break;
            }
            remainingTimeoutMs = (UInt32)(timeoutMs - elapsed);
        }
    }
    
    // No matching event found within timeout period - allow background processing.
    RETURN_WAIT_NEXT_EVENT(false);
#undef RETURN_WAIT_NEXT_EVENT
}

OSErr AEProcessAppleEvent(const EventRecord *theEventRecord)
{
    printf("STUB: AEProcessAppleEvent called with event type=%d, message=%lld\n",
           theEventRecord->what, (long long)theEventRecord->message);
    
    // AEProcessAppleEvent should handle high level events (Apple Events)
    if (theEventRecord->what != kHighLevelEvent) {
        printf("AEProcessAppleEvent: Not a high level event, ignoring\n");
        return noErr;
    }
    
    // Handle the four required Apple Events based on message content
    switch (theEventRecord->message) {
        case kAEOpenApplication:
            printf("AEProcessAppleEvent: Handling Open Application event\n");
            // Application was launched without documents - no special action needed
            return noErr;
            
        case kAEOpenDocuments:
            printf("AEProcessAppleEvent: Handling Open Documents event\n");
            // Documents were dragged onto app or opened via Finder
            // For Oberin, this might be save files or character files
            // TODO: Implement document opening when file handling is needed:
            // 1. Parse document list from Apple Event
            // 2. Validate file types (character files, save games, etc.)
            // 3. Load documents into appropriate game systems
            // 4. Handle multiple documents if needed
            return noErr;
            
        case kAEPrintDocuments:
            printf("AEProcessAppleEvent: Handling Print Documents event\n");
            // Print request - not applicable for Oberin game
            return errAEEventNotHandled;
            
        case kAEQuitApplication:
            // Set Done flag for graceful shutdown instead of immediate exit
            // This allows the main loop to exit cleanly and run proper cleanup
            Done = true;
            return noErr;
            
        default:
            printf("AEProcessAppleEvent: Unknown Apple Event message: %lld\n", (long long)theEventRecord->message);
            return errAEEventNotHandled;
    }
}

// Process Constants
const ProcessSerialNumber kNoProcess = {0, 0};

// Font Function Stubs
// GetFontInfo: Returns font metrics for current graphics port's font/size combination
// Mac Classic API: FontInfo structure contains ascent, descent, widMax, leading (all short values)
// ascent: pixels from baseline to top of tallest character (positive upward)
// descent: pixels from baseline to bottom of lowest character (positive downward)
// widMax: width in pixels of widest character in font
// leading: recommended line spacing between baselines for readability
// All values scale proportionally with TextSize setting, essential for text layout
void GetFontInfo(FontInfo *info)
{
    // Return font metrics for current graphics port's font/size combination
    if (!info) return;
    
    // Get font from current graphics port (authentic Mac Classic behavior)
    short portFontID = GetPortTextFont();
    short portFontSize = GetPortTextSize();
    short portTextFace = GetPortTextFace();
    
    // Get font from cache using port-specific settings
    TTF_Font* font = FindCachedFont(portFontID, portFontSize, portTextFace);
    if (!font) {
        font = LoadMacClassicFont(portFontID, portFontSize);
        if (font) {
            CacheFont(portFontID, portFontSize, portTextFace, font);
        }
    }
    
    if (font) {
        // Get SDL3_TTF font metrics
        info->ascent = TTF_GetFontAscent(font);
        info->descent = -TTF_GetFontDescent(font); // SDL returns negative, Mac wants positive
        info->widMax = TTF_GetFontHeight(font); // Approximation
        info->leading = TTF_GetFontLineSkip(font) - TTF_GetFontHeight(font);
        
        // Ensure minimum values
        if (info->ascent < 1) info->ascent = 1;
        if (info->descent < 1) info->descent = 1;
        if (info->leading < 1) info->leading = 1;
    } else {
        // Safe default values if font loading failed
        info->ascent = 10;
        info->descent = 3;
        info->widMax = 12;
        info->leading = 2;
    }
}

// StringWidth: Returns pixel width of Pascal string in current font/size/face
// Mac Classic API: Essential for text layout and centering calculations
// Uses current graphics port's txFont, txSize, txFace settings
// Includes character spacing and kerning adjustments, does not include leading
// Returns 0 for empty string (s[0] = 0), maximum width limited by font design
// Used for: text centering, dialog sizing, line breaking, cursor positioning
short StringWidth(ConstStr255Param s)
{
    // Calculate pixel width of Pascal string using current font settings
    if (!s || s[0] == 0) {
        return 0; // Empty string
    }
    
    // Get font from current graphics port (authentic Mac Classic behavior)
    short portFontID = GetPortTextFont();
    short portFontSize = GetPortTextSize();
    short portTextFace = GetPortTextFace();
    
    // Get font from cache using port-specific settings
    TTF_Font* font = FindCachedFont(portFontID, portFontSize, portTextFace);
    if (!font) {
        font = LoadMacClassicFont(portFontID, portFontSize);
        if (font) {
            CacheFont(portFontID, portFontSize, portTextFace, font);
        }
    }
    
    if (font) {
        // Convert Pascal string to C string
        char cstr[256];
        const int len = static_cast<unsigned char>(s[0]);
        
        for (int i = 0; i < len; i++) {
            cstr[i] = s[i + 1];
        }
        cstr[len] = '\0';
        
        // Get text width using SDL3_TTF (supports UTF-8)
        int width, height;
        // 0 = auto-calculate string length for proper UTF-8 handling
        if (TTF_GetStringSize(font, cstr, 0, &width, &height)) {
            return (short)width;
        }
    }
    
    return 0; // Fallback if font loading failed
}

// Font Cache Management Functions
static TTF_Font* FindCachedFont(short fontID, short fontSize, short fontFace) {
    for (int i = 0; i < gFontCacheCount; i++) {
        if (gFontCache[i].inUse &&
            gFontCache[i].fontID == fontID &&
            gFontCache[i].fontSize == fontSize &&
            gFontCache[i].fontFace == fontFace) {
            return gFontCache[i].font;
        }
    }
    return NULL; // Not found in cache
}

static void CacheFont(short fontID, short fontSize, short fontFace, TTF_Font* font) {
    // Width and metrics queries can populate the cache before the first draw.
    // Apply the port face once, before any caller measures or renders this font.
    int style = TTF_STYLE_NORMAL;
    if (fontFace & bold) style |= TTF_STYLE_BOLD;
    if (fontFace & italic) style |= TTF_STYLE_ITALIC;
    if (fontFace & underline) style |= TTF_STYLE_UNDERLINE;
    TTF_SetFontStyle(font, style);
    if (gFontCacheCount < MAX_CACHED_FONTS) {
        gFontCache[gFontCacheCount].fontID = fontID;
        gFontCache[gFontCacheCount].fontSize = fontSize;
        gFontCache[gFontCacheCount].fontFace = fontFace;
        gFontCache[gFontCacheCount].font = font;
        gFontCache[gFontCacheCount].inUse = true;
        gFontCacheCount++;
    } else {
        // Cache full - replace oldest entry (simple FIFO)
        int replaceIndex = 0;
        if (gFontCache[replaceIndex].font) {
            TTF_CloseFont(gFontCache[replaceIndex].font);
        }
        gFontCache[replaceIndex].fontID = fontID;
        gFontCache[replaceIndex].fontSize = fontSize;
        gFontCache[replaceIndex].fontFace = fontFace;
        gFontCache[replaceIndex].font = font;
        gFontCache[replaceIndex].inUse = true;
    }
}

void CleanupFontCache(void) {
    // Clean up all cached fonts to prevent memory leaks
    for (int i = 0; i < gFontCacheCount; i++) {
        if (gFontCache[i].inUse && gFontCache[i].font) {
            TTF_CloseFont(gFontCache[i].font);
            gFontCache[i].font = NULL;
            gFontCache[i].inUse = false;
        }
    }
    gFontCacheCount = 0;
    // No global font state to clean up - using per-port state now
}

static int BuildReadableSansJPCandidatePaths(char candidatePaths[][512], int maxCandidates)
{
    int candidateCount = 0;

    if (candidatePaths == NULL || maxCandidates <= 0)
    {
        return 0;
    }

#define PUSH_PATH_LITERAL(pathLiteral)                                                \
    do {                                                                              \
        if (candidateCount < maxCandidates) {                                         \
            snprintf(candidatePaths[candidateCount], sizeof(candidatePaths[0]), "%s", \
                     (pathLiteral));                                                   \
            candidateCount++;                                                         \
        }                                                                             \
    } while (0)

#define PUSH_PATH_FORMAT(formatLiteral, valueText)                                        \
    do {                                                                                  \
        if (candidateCount < maxCandidates) {                                             \
            snprintf(candidatePaths[candidateCount], sizeof(candidatePaths[0]),           \
                     (formatLiteral),                                                     \
                     (valueText));                                                        \
            candidateCount++;                                                             \
        }                                                                                 \
    } while (0)

    const char* basePath = SDL_GetBasePath();
    if (basePath != NULL)
    {
        PUSH_PATH_FORMAT("%sfonts/NotoSansJP-Variable.ttf", basePath);
        PUSH_PATH_FORMAT("%sfonts/NotoSansJP-Regular.otf", basePath);
        PUSH_PATH_FORMAT("%s../Resources/fonts/NotoSansJP-Variable.ttf", basePath);
        PUSH_PATH_FORMAT("%s../Resources/fonts/NotoSansJP-Regular.otf", basePath);
        PUSH_PATH_FORMAT("%sNotoSansJP-Variable.ttf", basePath);
        PUSH_PATH_FORMAT("%sNotoSansJP-Regular.otf", basePath);
        // SDL3 owns and caches this pointer; do not free SDL_GetBasePath().
    }

#if defined(__APPLE__)
    PUSH_PATH_LITERAL("/Library/Fonts/Arial Unicode.ttf");
    PUSH_PATH_LITERAL("/System/Library/Fonts/Supplemental/Arial Unicode.ttf");
#elif defined(_WIN32)
    PUSH_PATH_LITERAL("C:/Windows/Fonts/BIZ-UDGothicR.ttc");
    PUSH_PATH_LITERAL("C:/Windows/Fonts/Meiryo.ttc");
    PUSH_PATH_LITERAL("C:/Windows/Fonts/Msgothic.ttc");
#elif defined(__linux__)
    PUSH_PATH_LITERAL("/usr/share/fonts/opentype/noto/NotoSansJP-Regular.otf");
    PUSH_PATH_LITERAL("/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc");
    PUSH_PATH_LITERAL("/usr/share/fonts/opentype/noto/NotoSansCJKjp-Regular.otf");
    PUSH_PATH_LITERAL("/usr/share/fonts/truetype/noto/NotoSansJP-Regular.ttf");
#endif

    PUSH_PATH_LITERAL("./fonts/NotoSansJP-Regular.otf");
    PUSH_PATH_LITERAL("./fonts/NotoSansJP-Variable.ttf");
    PUSH_PATH_LITERAL("NotoSansJP-Regular.otf");
    PUSH_PATH_LITERAL("NotoSansJP-Variable.ttf");

#undef PUSH_PATH_FORMAT
#undef PUSH_PATH_LITERAL

    return candidateCount;
}

static const char* const* GetFontBasePaths(void) {
    // Smart font discovery: try system fonts first on macOS for authenticity.
    static const char* fontBasePaths[] = {
#if defined(__APPLE__)
        "/System/Library/Fonts/",             // Prefer authentic Mac fonts first
        "/System/Library/Fonts/Supplemental/",
#elif defined(_WIN32)
        "C:/Windows/Fonts/",
#elif defined(__linux__)
        "/usr/share/fonts/truetype/dejavu/",
        "/usr/share/fonts/TTF/",
#endif
        "./fonts/",                           // Application fonts directory (cross-platform fallback)
        "",                                   // Current directory (for testing)
        NULL
    };

    return fontBasePaths;
}

static int BuildFontFileNameCandidates(short fontID, const char** fontFileNames, int maxNames) {
    int nameCount = 0;

    if (!fontFileNames || maxNames <= 0) {
        return 0;
    }

#define PUSH_FONT_NAME(nameLiteral)               \
    do {                                          \
        if (nameCount < maxNames) {               \
            fontFileNames[nameCount++] = (nameLiteral); \
        }                                         \
    } while (0)

    if (fontID == kFontIDAppleChancery) {
        PUSH_FONT_NAME("Apple Chancery.ttf");          // Authentic name (macOS system)
        PUSH_FONT_NAME("AppleChancery.ttf");           // Alternate system/bundled naming
        PUSH_FONT_NAME("TeXGyreChorus-Regular.otf");   // Primary replacement
        PUSH_FONT_NAME("Tangerine-Regular.ttf");       // Script fallback
        PUSH_FONT_NAME("BlackChancery-Regular.ttf");   // Script fallback
        PUSH_FONT_NAME("DancingScript-Regular.ttf");   // Script fallback
    } else {
        switch (fontID) {
            case 4:  // Monaco equivalents
                PUSH_FONT_NAME("FiraMono-Regular.ttf"); // Bundled open-source equivalent
                PUSH_FONT_NAME("Monaco.ttf");           // macOS system font
                PUSH_FONT_NAME("consola.ttf");          // Windows
                PUSH_FONT_NAME("DejaVuSansMono.ttf");   // Linux
                break;
            default:
                break;
        }
    }

#undef PUSH_FONT_NAME
    return nameCount;
}

static bool FontHasRequiredGlyphCoverage(short fontID, TTF_Font* font)
{
    static const Uint32 kAppleChanceryProbeGlyphs[] = {
        'A', 'B', 'Q', 'a', 'g', 'y', 'z', '0', '9', '?', '!'
    };
    static const Uint32 kReadableSansJPProbeGlyphs[] = {
        'A', '0', '?', 0x65E5, 0x672C, 0x8A9E, 0x30C6, 0x30AD, 0x30B9, 0x30C8
    };
    static const char kReadableSansJPSample[] =
        "\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E\xE3\x83\x86\xE3\x82\xAD\xE3\x82\xB9\xE3\x83\x88";
    int sampleWidth = 0;
    int sampleHeight = 0;
    int japaneseSampleWidth = 0;
    int japaneseSampleHeight = 0;

    if (!font)
    {
        return false;
    }

    if (fontID == kFontIDAppleChancery)
    {
        for (size_t i = 0; i < (sizeof(kAppleChanceryProbeGlyphs) / sizeof(kAppleChanceryProbeGlyphs[0])); ++i)
        {
            if (!TTF_FontHasGlyph(font, kAppleChanceryProbeGlyphs[i]))
            {
                return false;
            }
        }

        if (!TTF_GetStringSize(font, "Remember login", 0, &sampleWidth, &sampleHeight))
        {
            return false;
        }

        return sampleWidth > 0 && sampleHeight > 0;
    }

    if (fontID == kFontIDNotoSansJP)
    {
        for (size_t i = 0; i < (sizeof(kReadableSansJPProbeGlyphs) / sizeof(kReadableSansJPProbeGlyphs[0])); ++i)
        {
            if (!TTF_FontHasGlyph(font, kReadableSansJPProbeGlyphs[i]))
            {
                return false;
            }
        }

        if (!TTF_GetStringSize(font, "Remember login", 0, &sampleWidth, &sampleHeight))
        {
            return false;
        }

        if (!TTF_GetStringSize(font,
                               kReadableSansJPSample,
                               0,
                               &japaneseSampleWidth,
                               &japaneseSampleHeight))
        {
            return false;
        }

        return sampleWidth > 0 && sampleHeight > 0 &&
               japaneseSampleWidth > 0 && japaneseSampleHeight > 0;
    }

    return true;
}

static bool IsClassicInterfaceFont(short fontID)
{
    return fontID == 0 || fontID == 1 || fontID == kFontIDGeneva;
}

// Both ImGui and QuickDraw must use the same proportional typeface. Resolve
// the installed Mac font independently of what is allowed in the package.
static const char* FindClassicInterfaceFont(char* path, size_t capacity, const char** family)
{
#ifdef OBERIN_SYSTEM_GENEVA_PATH
    if (SDL_GetPathInfo(OBERIN_SYSTEM_GENEVA_PATH, NULL))
    {
        *family = "Geneva";
        return OBERIN_SYSTEM_GENEVA_PATH;
    }
#endif
#ifdef OBERIN_COMMUNITY_FONTS
    const char* filename = "NotoSansJP-Regular.otf";
    *family = "Noto Sans JP";
#else
    const char* filename = "Geneva.ttf";
    *family = "Geneva";
#endif
    const char* base = SDL_GetBasePath();
    const char* roots[] = {base, "./"};
    for (const char* root : roots)
    {
        if (!root) continue;
        for (const char* folder : {"fonts/", "../Resources/fonts/"})
        {
            const int n = snprintf(path, capacity, "%s%s%s", root, folder, filename);
            if (n > 0 && (size_t)n < capacity && SDL_GetPathInfo(path, NULL))
                return path;
        }
    }
    return NULL;
}

const char* GetClassicInterfaceFontName(void)
{
    char path[512];
    const char* family = NULL;
    return FindClassicInterfaceFont(path, sizeof(path), &family) ? family : "Interface Font";
}

// Reusable font path discovery - returns path to first available font file
static const char* FindFontPath(short fontID, char* pathBuffer, size_t bufferSize) {
    if (IsClassicInterfaceFont(fontID))
    {
        const char* family = NULL;
        return FindClassicInterfaceFont(pathBuffer, bufferSize, &family);
    }
    if (fontID == kFontIDNotoSansJP)
    {
        char candidatePaths[16][512];
        const int candidateCount = BuildReadableSansJPCandidatePaths(candidatePaths, 16);

        if (!pathBuffer || bufferSize == 0)
        {
            return NULL;
        }

        for (int candidateIndex = 0; candidateIndex < candidateCount; candidateIndex++)
        {
            FILE* testFile = fopen(candidatePaths[candidateIndex], "r");
            if (testFile)
            {
                fclose(testFile);
                snprintf(pathBuffer, bufferSize, "%s", candidatePaths[candidateIndex]);
                return pathBuffer;
            }
        }

        return NULL;
    }

    const char* const* fontBasePaths = GetFontBasePaths();
    const char* fontFileNames[8] = { NULL }; // Support multiple font alternatives
    int nameCount = BuildFontFileNameCandidates(fontID, fontFileNames, 8);

    if (!pathBuffer || bufferSize == 0 || nameCount <= 0) {
        return NULL;
    }

    // Try each base path + font name combination
    for (int p = 0; fontBasePaths[p] != NULL; p++) {
        for (int n = 0; n < nameCount; n++) {
            snprintf(pathBuffer, bufferSize, "%s%s", fontBasePaths[p], fontFileNames[n]);

            // Check if file exists by trying to open it
            FILE* testFile = fopen(pathBuffer, "r");
            if (testFile) {
                fclose(testFile);
                return pathBuffer;  // Return first available font path
            }
        }
    }

    return NULL;  // No font found
}

// Font Management System for Mac Classic API Implementation  
TTF_Font* LoadMacClassicFont(short fontID, int pointSize) {
    char fontPath[512];
    const char* const* fontBasePaths = GetFontBasePaths();
    const char* fontFileNames[8] = { NULL };
    int nameCount = BuildFontFileNameCandidates(fontID, fontFileNames, 8);
    TTF_Font* font = NULL;

    if (IsClassicInterfaceFont(fontID))
    {
        const char* expectedFamily = NULL;
        const char* path = FindClassicInterfaceFont(fontPath, sizeof(fontPath), &expectedFamily);
        if (!path) return NULL;
        font = TTF_OpenFont(path, pointSize);
        const char* family = font ? TTF_GetFontFamilyName(font) : NULL;
        if (!family || strcmp(family, expectedFamily) != 0)
        {
            if (font) TTF_CloseFont(font);
            return NULL;
        }
        return font;
    }

    if (nameCount <= 0) {
        if (fontID != kFontIDNotoSansJP)
        {
            return NULL;
        }
    }

    if (fontID == kFontIDNotoSansJP)
    {
        char candidatePaths[16][512];
        const int candidateCount = BuildReadableSansJPCandidatePaths(candidatePaths, 16);

        for (int candidateIndex = 0; candidateIndex < candidateCount; candidateIndex++)
        {
            font = TTF_OpenFont(candidatePaths[candidateIndex], pointSize);
            if (font)
            {
                if (!FontHasRequiredGlyphCoverage(fontID, font))
                {
                    TTF_CloseFont(font);
                    font = NULL;
                    continue;
                }

                return font;
            }

        }

        return NULL;
    }

    // Try each candidate directly with TTF_OpenFont so we can continue across files
    // even when one existing file fails to parse on a given target/runtime.
    for (int p = 0; fontBasePaths[p] != NULL; p++) {
        for (int n = 0; n < nameCount; n++) {
            snprintf(fontPath, sizeof(fontPath), "%s%s", fontBasePaths[p], fontFileNames[n]);
            font = TTF_OpenFont(fontPath, pointSize);
            if (font) {
                if (!FontHasRequiredGlyphCoverage(fontID, font)) {
                    TTF_CloseFont(font);
                    font = NULL;
                    continue;
                }

                return font;
            }

        }
    }


    // Note: Font styling is now applied in calling functions using per-port text state.
    // LoadMacClassicFont just loads the base font, styling is applied by caller.
    return NULL;
}


// TextMode: Sets text transfer mode for current graphics port (Mac Classic QuickDraw API)
// Mac Classic API: Controls how text interacts with existing background pixels
// Mode constants: srcCopy (0) = opaque text with solid background, srcOr (1) = transparent text
// Graphics state: Stored in port's textMode field, affects DrawString background rendering
// Background behavior: srcCopy draws text background, srcOr leaves background unchanged
// Usage: TextMode(srcCopy); DrawString("Opaque text"); TextMode(srcOr); DrawString("Transparent");
void TextMode(short mode)
{
    // Set text mode for current graphics port (authentic Mac Classic behavior)
    // Based on Inside Macintosh: Imaging With QuickDraw - textMode field controls text rendering
    SetPortTextMode(mode);
}

// GetWindowFromPort: Returns window associated with specified graphics port
//
// Mac Classic API Specification:
// WindowPtr GetWindowFromPort(GrafPtr port);
//
// Parameters:
//   port - Graphics port (GrafPtr) to find associated window for
//
// Return Value:
//   WindowPtr - Pointer to window associated with the port, or NULL if not found
//
// Behavior (from Mac Classic programming documentation):
//   - Returns window that owns the specified graphics port
//   - Each window has associated graphics port for drawing operations
//   - Reverse lookup from port to window (opposite of GetWindowPort)
//   - Used to determine which window graphics operations affect
//
// Implementation Strategy:
//   - Search window mapping array for matching GWorldPtr
//   - GWorldPtr serves as both WindowPtr and GrafPtr in POMME architecture
//   - Return matching window from our window tracking system
//
// Error Conditions:
//   - Returns NULL if port not associated with any window
//   - Returns NULL if port is NULL or invalid
//   - Returns NULL if port is not a window port (e.g., bitmap port)
//
// Version Compatibility: Mac System 7, Carbon, Mac OS X Carbon.framework
WindowPtr GetWindowFromPort(GrafPtr port)
{
    if (!port) {
        printf("GetWindowFromPort: NULL port pointer\n");
        return NULL;
    }
    
    // In POMME architecture, GWorldPtr/WindowPtr/GrafPtr are all aliases for GrafPort*
    // In our implementation, all graphics ports are windows (no standalone offscreen ports)
    // So we can simply cast the port to WindowPtr since they're the same object
    return (WindowPtr)port;
}

static void GetPen(Point *pt)
{
    // Get current pen position directly from POMME's graphics system
    // POMME already tracks pen position internally, no need for duplicated tracking
    GetPenPosition(pt);
}

OSErr NMInstall(NMRec *nmReqPtr)
{
    printf("STUB: NMInstall called\n");
    return noErr;
}

OSErr NMRemove(NMRec *nmReqPtr)
{
    printf("STUB: NMRemove called\n");
    return noErr;
}

static void ResolvePixPatRows(short patID, uint8_t outRows[8])
{
    if (!outRows) {
        return;
    }

    static const uint8_t kPatterns[][8] = {
        {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF}, // Solid
        {0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55}, // 50% checker
        {0xFF, 0x00, 0xFF, 0x00, 0xFF, 0x00, 0xFF, 0x00}, // Horizontal stripes
        {0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0xF0}, // Vertical stripes
        {0x88, 0x44, 0x22, 0x11, 0x88, 0x44, 0x22, 0x11}, // Diagonal sparse
        {0xCC, 0x66, 0x33, 0x99, 0xCC, 0x66, 0x33, 0x99}  // Mixed dither
    };

    int patternIndex = patID;
    if (patternIndex < 0) {
        patternIndex = 0;
    }
    patternIndex %= (int)(sizeof(kPatterns) / sizeof(kPatterns[0]));
    memcpy(outRows, kPatterns[patternIndex], 8);
}

// GetPixPat: Loads 'ppat' pixel pattern resource from resource file
// Mac Classic API: Returns handle to PixPat structure containing color pattern data
// Resource: Loads 'ppat' resource with specified ID from current resource file
// PixPat structure: Contains patData (8×8 pattern), patMap (ColorTable), patType (pattern format)
// Memory: Allocates handle memory, must call DisposePixPat when finished to prevent leaks
// Usage: PixPatHandle pat = GetPixPat(128); FillCRect(&rect, pat); DisposePixPat(pat);
PixPatHandle GetPixPat(short patID)
{
    OberinPixPatRecord* pattern = (OberinPixPatRecord*)malloc(sizeof(OberinPixPatRecord));
    if (!pattern) {
        printf("GetPixPat: failed to allocate pattern %d\n", patID);
        return NULL;
    }

    pattern->patternID = patID;
    ResolvePixPatRows(patID, pattern->rows);
    return (PixPatHandle)pattern;
}

// FillCRect: Fills rectangle with color pixel pattern using current transfer mode
// Mac Classic API: PixPatHandle contains RGB color data and 8×8 pattern for tiled filling
// Coordinates: Rect in local port coordinates, includes top-left excludes bottom-right
// Pattern format: PixPat structure with patData (8×8 pattern), patMap (color lookup), patType
// Transfer modes: Respects current port's pnMode (srcCopy, srcOr, srcXor, etc.)
// Memory: PixPatHandle must be valid and locked, pattern data copied not referenced
void FillCRect(const Rect *rect, PixPatHandle pixPat)
{
    if (!rect) {
        return;
    }

    OberinPixPatRecord* pattern = (OberinPixPatRecord*)pixPat;
    if (!pattern) {
        PaintRect(rect);
        return;
    }

    int width = 0;
    int height = 0;
    int rowBytes = 0;
    UInt32* pixels = (UInt32*)GetCurrentPortPixelBuffer(&width, &height, &rowBytes);
    if (!pixels || width <= 0 || height <= 0 || rowBytes <= 0) {
        PaintRect(rect);
        return;
    }

    const int left = rect->left < 0 ? 0 : rect->left;
    const int top = rect->top < 0 ? 0 : rect->top;
    const int right = rect->right > width ? width : rect->right;
    const int bottom = rect->bottom > height ? height : rect->bottom;
    if (right <= left || bottom <= top) {
        return;
    }

    RGBColor foreColor;
    GetForeColor(&foreColor);
    const UInt32 forePixel = 0xFF000000u
                           | ((UInt32)(foreColor.red >> 8) << 16)
                           | ((UInt32)(foreColor.green >> 8) << 8)
                           | ((UInt32)(foreColor.blue >> 8));
    const UInt32 backPixel = 0xFFFFFFFFu;
    const int pitchPixels = rowBytes / 4;

    for (int y = top; y < bottom; y++) {
        const uint8_t rowMask = pattern->rows[y & 7];
        UInt32* row = pixels + (y * pitchPixels);
        for (int x = left; x < right; x++) {
            const bool useFore = (rowMask & (0x80 >> (x & 7))) != 0;
            row[x] = useFore ? forePixel : backPixel;
        }
    }

    Rect damageRect;
    damageRect.left = (short)left;
    damageRect.top = (short)top;
    damageRect.right = (short)right;
    damageRect.bottom = (short)bottom;
    DamagePortRegion(&damageRect);
}

// Window Title Function Stubs
// GetWTitle: Retrieves window title as Pascal string
//
// Mac Classic API Specification:
// void GetWTitle(WindowPtr window, Str255 title);
//
// Parameters:
//   window - Pointer to window whose title to retrieve
//   title - Pascal string buffer (Str255) to receive window title
//
// Return Value:
//   void - No return value, title returned via Pascal string parameter
//
// Behavior (from Mac Classic Window Manager):
//   - Copies window's current title into provided Pascal string buffer
//   - Pascal string format: title[0] = length, title[1..n] = characters
//   - Maximum title length is 255 characters (Str255 format)
//   - Empty title results in Pascal string with length 0
//   - Window parameter must be valid (not NULL)
//
// Typical Usage:
//   Str255 currentTitle;
//   GetWTitle(myWindow, currentTitle);
//   if (currentTitle[0] > 0) { /* window has title */ }
//
// Version Compatibility: Mac Classic, Window Manager, Carbon (deprecated)
void GetWTitle(WindowPtr window, Str255 title)
{
    if (!window || !title) {
        printf("GetWTitle: NULL window or title parameter\n");
        if (title) {
            title[0] = 0;
        }
        return;
    }
    
    // Find the SDL window associated with this GWorldPtr
    GWorldPtr gworld = (GWorldPtr)window;
    SDL_Window* sdlWindow = FindSDLWindow(gworld);

    int windowIndex = FindWindowIndex(gworld);
    const char* resolvedTitle = NULL;
    if (windowIndex >= 0 && windowMap[windowIndex].title[0] != '\0') {
        resolvedTitle = windowMap[windowIndex].title;
    }

    if (!resolvedTitle && sdlWindow) {
        const char* sdlTitle = SDL_GetWindowTitle(sdlWindow);
        if (sdlTitle && sdlTitle[0] != '\0') {
            resolvedTitle = sdlTitle;
        }
    }

    if (resolvedTitle) {
        size_t len = strlen(resolvedTitle);
        if (len > 255) {
            len = 255;
        }

        title[0] = (unsigned char)len;
        memcpy(&title[1], resolvedTitle, len);
    } else {
        title[0] = 0;
        printf("GetWTitle: Window has no title\n");
    }
}

// SetWTitle: Sets window title from Pascal string
//
// Mac Classic API Specification:
// void SetWTitle(WindowPtr window, ConstStr255Param title);
//
// Parameters:
//   window - Pointer to window whose title to set
//   title - Pascal string containing new window title
//
// Return Value:
//   void - No return value
//
// Behavior (from Mac Classic Window Manager):
//   - Sets window's title bar text to specified Pascal string
//   - Pascal string format: title[0] = length, title[1..n] = characters
//   - Title immediately updates in window's title bar
//   - Empty Pascal string (length 0) results in window with no title
//   - Window parameter must be valid (not NULL)
//   - Title string truncated if longer than system maximum
//
// Typical Usage:
//   Str255 newTitle = "\pMy Window Title";  // Pascal string literal
//   SetWTitle(myWindow, newTitle);
//   SetWTitle(myWindow, "\p");              // Empty title
//
// Version Compatibility: Mac Classic, Window Manager, Carbon (deprecated)
void SetWTitle(WindowPtr window, ConstStr255Param title)
{
    if (!window || !title) {
        printf("SetWTitle: NULL window or title parameter\n");
        return;
    }
    
    // Find the SDL window associated with this GWorldPtr
    GWorldPtr gworld = (GWorldPtr)window;
    SDL_Window* sdlWindow = FindSDLWindow(gworld);

    int windowIndex = FindWindowIndex(gworld);
    if (!sdlWindow && windowIndex < 0) {
        printf("SetWTitle: Could not find SDL window for GWorld\n");
        return;
    }

    char cTitle[256];
    size_t len = title[0];
    if (len > 255) {
        len = 255;
    }

    if (len > 0) {
        memcpy(cTitle, &title[1], len);
    }
    cTitle[len] = '\0';

    if (windowIndex >= 0) {
        snprintf(windowMap[windowIndex].title, sizeof(windowMap[windowIndex].title), "%s", cTitle);
    }

    bool shouldSetSDLTitle = true;

    if (sdlWindow && shouldSetSDLTitle) {
        SDL_SetWindowTitle(sdlWindow, cTitle);
    }


    if (cTitle[0] != '\0') {
        printf("SetWTitle: Set window title to '%s'\n", cTitle);
    } else {
        printf("SetWTitle: Set empty window title\n");
    }
}

// File System Function Stubs
OSErr Mac_FSWrite(short refNum, long *count, const void *buffPtr)
{
printf("STUB: Mac_FSWrite called\n");
    return noErr;
}

// Timing Function Stubs
void Delay(long numTicks, unsigned long *finalTicks)
{
    unsigned long startTicks;
    unsigned long targetTicks;
    unsigned long nowTicks;

    if (numTicks <= 0)
    {
        if (finalTicks)
            *finalTicks = TickCount();
        return;
    }

    startTicks = TickCount();
    targetTicks = startTicks + (unsigned long)numTicks;

    for (;;)
    {
        unsigned long remainingTicks;
        unsigned long remainingMs;

        nowTicks = TickCount();
        if (nowTicks >= targetTicks)
            break;

        remainingTicks = targetTicks - nowTicks;
        remainingMs = (remainingTicks * 1000UL) / 60UL;
        if (remainingMs == 0)
            remainingMs = 1;

        // Yield CPU while preserving classic Mac tick-based wait semantics.
        SDL_Delay((Uint32)remainingMs);
    }

    if (finalTicks)
        *finalTicks = TickCount();
}

// Graphics Function Stubs
// ClipRect: Sets clipping region of current graphics port to rectangular boundary
// Mac Classic API: All subsequent drawing operations clipped to this rectangle
// Coordinates: Rect in local port coordinates, intersects with port's visible region
// Behavior: Original clipping region replaced (not combined), persists until changed
// Memory: Modifies existing clipRgn field in GrafPort, no allocation required
// Usage: ClipRect(&myRect); // All drawing clipped to myRect boundaries
void ClipRect(const Rect *r)
{
    if (!r) {
        printf("ClipRect: NULL rectangle\n");
        return;
    }

    // Route ClipRect to POMME's per-port clipping state.
    Pomme::Graphics::SetPortClipRect(r);
}

// SetCPixel: Sets a single pixel at coordinates (h,v) to specified color
// Mac Classic API: Immediate pixel drawing in current GrafPort coordinate system
// Coordinates: (h,v) where h=horizontal, v=vertical, origin at port's top-left (0,0)
// Color format: RGBColor struct with 16-bit red, green, blue components (0-65535)
// Transfer mode: Respects current port's pnMode (srcCopy, srcXor, etc.)
// Clipping: Pixel drawn only if within current clipRgn, used for direct pixel manipulation
void SetCPixel(short h, short v, const RGBColor *cPix)
{
    // Set single pixel at coordinates using direct POMME pixel buffer access
    if (cPix) {
        // Get direct access to POMME's pixel buffer for efficient single pixel setting
        int width, height, rowBytes;
        UInt32* pixelBuffer = (UInt32*)GetCurrentPortPixelBuffer(&width, &height, &rowBytes);
        
        if (pixelBuffer && h >= 0 && h < width && v >= 0 && v < height) {
            // Convert Mac Classic RGBColor (16-bit components) to 32-bit ARGB
            UInt32 pixel = 0xFF000000 |  // Full alpha
            ((UInt32)(cPix->red >> 8) << 16) |    // Red
            ((UInt32)(cPix->green >> 8) << 8) |   // Green
            ((UInt32)(cPix->blue >> 8));          // Blue
            
            // Set pixel directly in POMME's buffer
            pixelBuffer[v * (rowBytes / 4) + h] = pixel;
        }
    }
}

// QDIsPortBuffered: Check if graphics port uses buffered rendering
// Returns true for POMME windows (which require explicit flushing like Mac OS X)
// Returns false for direct rendering ports (like original Mac Classic)
Boolean QDIsPortBuffered(CGrafPtr port)
{
    // POMME windows are buffered and require QDFlushPortBuffer() to display graphics
    // This matches Mac OS X behavior where all windows are buffered
    return true;
}

// QDFlushPortBuffer: Flush buffered graphics to screen immediately
// Forces immediate display of graphics in specified region (like Mac OS X)
// Uses region coalescing to mimic Mac OS X Carbon's optimized buffered rendering
void QDFlushPortBuffer(CGrafPtr port, RgnHandle region)
{
    if (!port) return;
    
    
    
    Uint64 currentTime = SDL_GetTicks();
    
    // Get region bounds for this flush request
    Rect newRect = {0, 0, 0, 0};
    if (region) {
        GetRegionBounds(region, &newRect);
    } else {
        // Flush entire window if no region specified
        SDL_Window* sdlWindow = FindSDLWindow((GWorldPtr)port);
        if (sdlWindow) {
            int winW, winH;
            int windowIndex = FindWindowIndex((GWorldPtr)port);
            if (windowIndex >= 0 && windowMap[windowIndex].pommeSurface) {
                winW = windowMap[windowIndex].pommeSurface->w;
                winH = windowMap[windowIndex].pommeSurface->h;
            } else
            {
                SDL_GetWindowSize(sdlWindow, &winW, &winH);
            }
            newRect.left = 0;
            newRect.top = 0;
            newRect.right = winW;
            newRect.bottom = winH;
        }
    }
    
    // Add to region queue for coalescing (like Mac OS X Carbon did)
    if (flushQueue.queuedPort == port && flushQueue.regionCount < 8) {
        // Same port - add region to queue for merging
        flushQueue.queuedRegions[flushQueue.regionCount] = newRect;
        flushQueue.regionCount++;
    } else {
        // Different port or queue full - flush existing queue first
        if (flushQueue.regionCount > 0) {
            FlushCoalescedRegions();
        }
        
        // Start new queue with this region
        flushQueue.queuedPort = (GWorldPtr)port;
        flushQueue.queuedRegions[0] = newRect;
        flushQueue.regionCount = 1;
        flushQueue.queueStartTime = currentTime;
    }
    
    // Flush queue if it's been pending too long (16ms max) or if it's full
    // This ensures graphics appear immediately like Mac Classic while optimizing performance
    if (currentTime - flushQueue.queueStartTime >= 16 || flushQueue.regionCount >= 8) {
        FlushCoalescedRegions();
    }
}

// Helper function to perform actual coalesced region update (mimics Mac OS X Carbon optimization)
static void FlushCoalescedRegions(void)
{
    if (flushQueue.regionCount == 0) return;
    
    // Find SDL window for the queued port
    SDL_Window* sdlWindow = FindSDLWindow(flushQueue.queuedPort);
    if (!sdlWindow) {
        flushQueue.regionCount = 0;  // Clear invalid queue
        return;
    }
    
    // Intelligent region merging - eliminates redundant regions before pixel copying
    // This is more sophisticated than Mac OS X which just used bounding box union
    
    // First pass: Remove regions that are completely contained within other regions
    for (int i = 0; i < flushQueue.regionCount; i++) {
        if (flushQueue.queuedRegions[i].left == -1) continue; // Already marked as removed
        
        for (int j = i + 1; j < flushQueue.regionCount; j++) {
            if (flushQueue.queuedRegions[j].left == -1) continue; // Already marked as removed
            
            Rect* regionA = &flushQueue.queuedRegions[i];
            Rect* regionB = &flushQueue.queuedRegions[j];
            
            // Check if regionB is completely contained within regionA
            if (regionB->left >= regionA->left && regionB->top >= regionA->top &&
                regionB->right <= regionA->right && regionB->bottom <= regionA->bottom) {
                // regionB is inside regionA - mark regionB for removal
                regionB->left = -1;  // Mark as removed
                continue;
            }
            
            // Check if regionA is completely contained within regionB
            if (regionA->left >= regionB->left && regionA->top >= regionB->top &&
                regionA->right <= regionB->right && regionA->bottom <= regionB->bottom) {
                // regionA is inside regionB - mark regionA for removal
                regionA->left = -1;  // Mark as removed
                break;  // Exit inner loop since regionA is removed
            }
            
            // Check if regions are identical
            if (regionA->left == regionB->left && regionA->top == regionB->top &&
                regionA->right == regionB->right && regionA->bottom == regionB->bottom) {
                // Identical regions - remove duplicate
                regionB->left = -1;  // Mark as removed
            }
        }
    }
    
    // Second pass: Collect remaining regions and merge their bounding boxes
    Rect mergedRect = {0, 0, 0, 0};
    Boolean firstValidRegion = true;
    int validRegions = 0;
    
    for (int i = 0; i < flushQueue.regionCount; i++) {
        Rect* r = &flushQueue.queuedRegions[i];
        if (r->left == -1) continue;  // Skip removed regions
        
        validRegions++;
        if (firstValidRegion) {
            mergedRect = *r;
            firstValidRegion = false;
        } else {
            // Expand bounding box to include this region
            if (r->left < mergedRect.left) mergedRect.left = r->left;
            if (r->top < mergedRect.top) mergedRect.top = r->top;
            if (r->right > mergedRect.right) mergedRect.right = r->right;
            if (r->bottom > mergedRect.bottom) mergedRect.bottom = r->bottom;
        }
    }
    
    if (validRegions == 0) {
        flushQueue.regionCount = 0;
        return;  // No regions to update
    }
    
    // Perform single optimized update for the merged region
    UpdateSDLWindowFromGWorld(flushQueue.queuedPort, &mergedRect);
    
    // Clear the queue
    flushQueue.regionCount = 0;
}

// QDGetPictureBounds: Extracts bounding rectangle from PICT resource handle
// Mac Classic API: Returns picture's original canvas dimensions in rect parameter
// Rect format: {top, left, bottom, right} in QuickDraw coordinates (top-left origin)
// Essential for: sizing windows to pictures, scaling calculations, layout positioning
// Should extract from PICT header (bytes 2-9): top(2), left(2), bottom(2), right(2)
// Used heavily by Oberin for UI element sizing and picture positioning
void QDGetPictureBounds(PicHandle myPicture, Rect *rect)
{
    // ⚠️ PARTIALLY IMPLEMENTED: Extracts picFrame from handle but still prints debug stub
    if (rect && myPicture && *myPicture) {
        // Copy the picture frame from the PicHandle
        *rect = (*myPicture)->picFrame;
    } else {
        // Check if rect pointer is valid (not NULL) before writing to it
        // This prevents crashes if a NULL pointer was passed as the output parameter
        if (rect) {
            // Initialize the Rect structure to all zeros (left=0, top=0, right=0, bottom=0)
            // memset fills the entire Rect structure (16 bytes) with zero bytes
            memset(rect, 0, sizeof(Rect));
        }
    }
}

// Dynamic PICT Cache - Grows automatically to handle any number of images
// Uses dynamic array of cache entries that can expand as needed
typedef struct {
    short pictureID;
    PicHandle cachedHandle;
} PictCacheEntry;

static PictCacheEntry* dynamicPictCache = nil;
static int cacheSize = 0;
static int cacheCapacity = 0;
static int getPictureCachedMissCount = 0;

// FindCacheEntry: Searches for a picture ID in the dynamic cache
// Returns pointer to cache entry if found, nil if not found
static PictCacheEntry* FindCacheEntry(short PICTresourceID)
{
    for (int i = 0; i < cacheSize; i++) {
        if (dynamicPictCache[i].pictureID == PICTresourceID) {
            return &dynamicPictCache[i];
        }
    }
    return nil;
}

// AddPictureToCache: Adds a picture to the cache, expanding capacity if needed
// Handles both cache growth and entry addition in a single operation
// Returns true if successfully added to cache, false if cache is full or expansion failed
static Boolean AddPictureToCache(short PICTresourceID, PicHandle cachedHandle)
{
    // Ensure we have capacity for the new entry
    if (cacheSize >= cacheCapacity) {
        // Initial capacity or double current capacity
        int newCapacity = (cacheCapacity == 0) ? 16 : (cacheCapacity * 2);
        
        // realloc() automatically deallocates old memory when successful
        PictCacheEntry* newCache = (PictCacheEntry*)realloc(dynamicPictCache,
                                                            newCapacity * sizeof(PictCacheEntry));
        if (newCache != nil) {
            // Success: old memory automatically freed by realloc()
            dynamicPictCache = newCache;
            cacheCapacity = newCapacity;
        } else {
            // Failure: original memory block remains valid and unchanged
            printf("GetPictureCached: Warning - failed to expand cache from %d to %d entries\n",
                   cacheCapacity, newCapacity);
            // Continue without caching this picture
            return false;
        }
    }
    
    // Add the new entry to the cache
    dynamicPictCache[cacheSize].pictureID = PICTresourceID;
    dynamicPictCache[cacheSize].cachedHandle = cachedHandle;
    cacheSize++;
    
    return true;
}

// FreePictureCache: Deallocates all cached pictures and cache memory
// Call during application shutdown to prevent memory leaks
// Note: Cached picture handles are not disposed - they may still be in use
static void FreePictureCache(void)
{
    if (dynamicPictCache != nil) {
        // Dispose all cached picture handles to prevent memory leaks
        for (int i = 0; i < cacheSize; i++) {
            if (dynamicPictCache[i].cachedHandle != nil) {
                ReleaseResource((Handle)dynamicPictCache[i].cachedHandle);
            }
        }
        
        // Free the cache array itself
        free(dynamicPictCache);
        dynamicPictCache = nil;
        cacheSize = 0;
        cacheCapacity = 0;
    }
}

// GetPictureCached: Cached wrapper around POMME's GetPicture for better performance
// Mac Classic API: Caches loaded PICT resources to avoid repeated disk I/O
// Memory: Returns cached PicHandle or loads from disk if not cached
// Cache management: Dynamic cache grows automatically, no size limits
// Thread safety: Not thread-safe, call from main thread only
PicHandle GetPictureCached(short PICTresourceID)
{
    // Search existing cache
    PictCacheEntry* entry = FindCacheEntry(PICTresourceID);
    if (entry != nil) {
        // Cache hit - return a clone so original stays safe
        return ClonePicture(entry->cachedHandle);
    }
    
    // Cache miss - load original picture
    PicHandle originalHandle = GetPicture(PICTresourceID);
    if (originalHandle != nil) {
        PicHandle clonedForCaller = nil;
        // Try to add to cache (handles capacity expansion automatically)
        PicHandle clonedForCache = ClonePicture(originalHandle);
        if (clonedForCache != nil) {
            Boolean cached = AddPictureToCache(PICTresourceID, clonedForCache);
            if (!cached) {
                // Failed to cache - dispose the clone we made for caching
                ReleaseResource((Handle)clonedForCache);
            }
        }

        // Return a clone for actual use (caller can dispose this safely).
        // The original handle was only a temporary load used to seed the cache.
        clonedForCaller = ClonePicture(originalHandle);
        ReleaseResource((Handle)originalHandle);
        return clonedForCaller;
    } else {
        getPictureCachedMissCount++;
        printf("GetPictureCached: Failed to load picture %d\n", PICTresourceID);
        return nil;
    }
}

void ResetGetPictureCachedMissCount(void)
{
    getPictureCachedMissCount = 0;
}

int GetGetPictureCachedMissCount(void)
{
    return getPictureCachedMissCount;
}

static bool TryOpenCursorResourceForkCandidate(const char* path, short* outRefNum)
{
    if (!path || path[0] == '\0' || !outRefNum)
    {
        return false;
    }

    if (*outRefNum != -1)
    {
        return true;
    }

    FSSpec spec;
    if (FSMakeFSSpec(0, 0, path, &spec) != noErr)
    {
        return false;
    }

    const short refNum = FSpOpenResFile(&spec, fsRdPerm);
    if (refNum == -1)
    {
        return false;
    }

    *outRefNum = refNum;
    return true;
}

// Cursor resources live in General.pxt (128..140) and OberinClient.rsrc (228).
// Opening them lazily keeps cursor loading resilient even if startup ordering or
// cwd differences prevented those forks from being active earlier.
static void EnsureCursorResourceForksOpen(void)
{
    if (gCursorResourceProbeAttempted)
    {
        return;
    }

    gCursorResourceProbeAttempted = true;

#ifdef OBERIN_SOURCE_DIR
    {
        char absoluteGeneralPath[1024];
        char absoluteClientPath[1024];
        snprintf(absoluteGeneralPath,
                 sizeof(absoluteGeneralPath),
                 "%s/assets/Oberin Graphics/General.pxt",
                 OBERIN_SOURCE_DIR);
        snprintf(absoluteClientPath,
                 sizeof(absoluteClientPath),
                 "%s/rsrc/OberinClient.rsrc",
                 OBERIN_SOURCE_DIR);
        (void)TryOpenCursorResourceForkCandidate(absoluteGeneralPath, &gCursorGeneralResRefNum);
        (void)TryOpenCursorResourceForkCandidate(absoluteClientPath, &gCursorClientResRefNum);
    }
#endif

    (void)TryOpenCursorResourceForkCandidate("Oberin Graphics:General.pxt", &gCursorGeneralResRefNum);
    (void)TryOpenCursorResourceForkCandidate("OberinClient.rsrc", &gCursorClientResRefNum);
    (void)TryOpenCursorResourceForkCandidate("client:debug:Oberin Graphics:General.pxt", &gCursorGeneralResRefNum);
    (void)TryOpenCursorResourceForkCandidate("client:debug:OberinClient.rsrc", &gCursorClientResRefNum);
    (void)TryOpenCursorResourceForkCandidate("client/debug/Oberin Graphics/General.pxt", &gCursorGeneralResRefNum);
    (void)TryOpenCursorResourceForkCandidate("client/debug/OberinClient.rsrc", &gCursorClientResRefNum);
    (void)TryOpenCursorResourceForkCandidate("client/release/Oberin Graphics/General.pxt", &gCursorGeneralResRefNum);
    (void)TryOpenCursorResourceForkCandidate("client/release/OberinClient.rsrc", &gCursorClientResRefNum);
    (void)TryOpenCursorResourceForkCandidate("client/asan/Oberin Graphics/General.pxt", &gCursorGeneralResRefNum);
    (void)TryOpenCursorResourceForkCandidate("client/asan/OberinClient.rsrc", &gCursorClientResRefNum);
    (void)TryOpenCursorResourceForkCandidate("../assets/Oberin Graphics/General.pxt", &gCursorGeneralResRefNum);
    (void)TryOpenCursorResourceForkCandidate("../rsrc/OberinClient.rsrc", &gCursorClientResRefNum);
}

static SDL_SystemCursor ResolveSystemCursorForID(short cursorID)
{
    switch (cursorID) {
        case 140:
            // Pathfinding mode cursor while click-to-path is enabled.
            return SDL_SYSTEM_CURSOR_WAIT;
        case 228:
            // Login/join-in-progress cursor during async session connect.
            return SDL_SYSTEM_CURSOR_PROGRESS;
        case 138:
            // Target-selection cursor while targetMode is active.
            return SDL_SYSTEM_CURSOR_POINTER;
        case 139:
            // Legacy Option sword/attack override cursor; SDL move is the closest semantic fallback.
            return SDL_SYSTEM_CURSOR_MOVE;
        default:
            // Any unmapped cursor ID falls back to neutral arrow.
            return SDL_SYSTEM_CURSOR_DEFAULT;
    }
}

// Convert a big-endian 16-bit value from classic resource bytes.
static short ReadBE16(const uint8_t* bytes)
{
    return (short)(((uint16_t)bytes[0] << 8) | (uint16_t)bytes[1]);
}

// Convert a big-endian 32-bit value from classic resource bytes.
static uint32_t ReadBE32(const uint8_t* bytes)
{
    return ((uint32_t)bytes[0] << 24) | ((uint32_t)bytes[1] << 16) | ((uint32_t)bytes[2] << 8) | (uint32_t)bytes[3];
}

typedef struct DecodedCCursorImage
{
    int width;
    int height;
    int hotX;
    int hotY;
    bool usesMonochromeFallback;
    Uint8 monoDataBits[32];
    Uint8 monoMaskBits[32];
    uint8_t* rgbaPixels;
    size_t rgbaByteCount;
} DecodedCCursorImage;

static void FreeDecodedCCursorImage(DecodedCCursorImage* image)
{
    if (!image)
    {
        return;
    }

    if (image->rgbaPixels)
    {
        free(image->rgbaPixels);
        image->rgbaPixels = NULL;
    }
    image->rgbaByteCount = 0;
}

static void ApplyCursorHotspotNudge(short cursorID, int* hotX, int* hotY)
{
    if (!hotX || !hotY)
    {
        return;
    }

    // Cursor-specific click-point tuning requested by gameplay verification.
    switch (cursorID)
    {
        case 128:
            *hotX -= 3;
            break;
        case 130:
            *hotX += 8;
            *hotY += 1;
            break;
        case 131:
            *hotX += 8;
            *hotY += 14;
            break;
        case 132:
            *hotX += 1;
            *hotY += 8;
            break;
        case 133:
            *hotX += 14;
            *hotY += 8;
            break;
        case 134:
            *hotX += 2;
            *hotY += 13;
            break;
        case 135:
            *hotX += 13;
            *hotY += 13;
            break;
        case 136:
            *hotX += 2;
            *hotY += 2;
            break;
        case 137:
            *hotX += 13;
            *hotY += 2;
            break;
        case 228:
            *hotX += 8;
            *hotY += 8;
            break;
        default:
            break;
    }
}

static bool TryDecodeColorCursorFromCCrsrBytes(
    const uint8_t* bytes,
    size_t resourceSize,
    uint32_t pixMapOffset,
    uint32_t pixelDataOffset,
    int hotX,
    int hotY,
    DecodedCCursorImage* outImage)
{
    static const size_t kPixMapSize = 0x32;
    static const size_t kMonoMaskOffset = 0x34;

    if (!bytes || !outImage)
    {
        return false;
    }

    if ((size_t)pixMapOffset + kPixMapSize > resourceSize)
    {
        return false;
    }

    const uint8_t* pixMap = bytes + pixMapOffset;
    const uint16_t rowBytesWithFlags = (uint16_t)ReadBE16(pixMap + 0x04);
    const int rowBytes = (int)(rowBytesWithFlags & 0x3FFF);
    const int top = (int)ReadBE16(pixMap + 0x06);
    const int left = (int)ReadBE16(pixMap + 0x08);
    const int bottom = (int)ReadBE16(pixMap + 0x0A);
    const int right = (int)ReadBE16(pixMap + 0x0C);
    const int pixelSize = (int)ReadBE16(pixMap + 0x20);
    const int cmpCount = (int)ReadBE16(pixMap + 0x22);
    const uint32_t colorTableOffset = ReadBE32(pixMap + 0x2A);

    const int width = right - left;
    const int height = bottom - top;
    const bool supportedDepth = (pixelSize == 1 || pixelSize == 2 || pixelSize == 4 || pixelSize == 8);

    if (!(width > 0 && height > 0 && rowBytes > 0 && cmpCount == 1 && supportedDepth))
    {
        return false;
    }

    if ((size_t)pixelDataOffset + (size_t)rowBytes * (size_t)height > resourceSize)
    {
        return false;
    }

    if ((size_t)colorTableOffset + 8 > resourceSize)
    {
        return false;
    }

    uint8_t paletteR[256];
    uint8_t paletteG[256];
    uint8_t paletteB[256];
    bool paletteSet[256];
    memset(paletteR, 0, sizeof(paletteR));
    memset(paletteG, 0, sizeof(paletteG));
    memset(paletteB, 0, sizeof(paletteB));
    memset(paletteSet, 0, sizeof(paletteSet));

    const uint8_t* ctab = bytes + colorTableOffset;
    const int ctSize = (int)ReadBE16(ctab + 0x06);
    if (ctSize < 0)
    {
        return false;
    }

    const int entryCount = ctSize + 1;
    const size_t ctabEnd = (size_t)colorTableOffset + 8 + (size_t)entryCount * 8;
    if (ctabEnd > resourceSize)
    {
        return false;
    }

    for (int i = 0; i < entryCount; i++)
    {
        const uint8_t* spec = ctab + 8 + i * 8;
        const int index = (int)ReadBE16(spec + 0x00);
        if (index < 0 || index > 255)
        {
            continue;
        }

        const uint16_t r16 = (uint16_t)ReadBE16(spec + 0x02);
        const uint16_t g16 = (uint16_t)ReadBE16(spec + 0x04);
        const uint16_t b16 = (uint16_t)ReadBE16(spec + 0x06);
        paletteR[index] = (uint8_t)(r16 >> 8);
        paletteG[index] = (uint8_t)(g16 >> 8);
        paletteB[index] = (uint8_t)(b16 >> 8);
        paletteSet[index] = true;
    }

    const size_t pixelCount = (size_t)width * (size_t)height;
    if (pixelCount == 0 || pixelCount > (SIZE_MAX / 4))
    {
        return false;
    }

    uint8_t* rgbaPixels = (uint8_t*)malloc(pixelCount * 4);
    if (!rgbaPixels)
    {
        return false;
    }

    const uint8_t* pixelData = bytes + pixelDataOffset;
    const int maskWidth = 16;
    const int maskHeight = 16;
    for (int y = 0; y < height; y++)
    {
        const uint8_t* row = pixelData + y * rowBytes;
        for (int x = 0; x < width; x++)
        {
            int colorIndex = 0;
            switch (pixelSize)
            {
                case 1:
                    colorIndex = (row[x >> 3] >> (7 - (x & 7))) & 0x01;
                    break;
                case 2:
                    colorIndex = (row[x >> 2] >> (6 - ((x & 3) * 2))) & 0x03;
                    break;
                case 4:
                    colorIndex = (row[x >> 1] >> (4 - ((x & 1) * 4))) & 0x0F;
                    break;
                case 8:
                    colorIndex = row[x];
                    break;
            }

            uint8_t r = 0;
            uint8_t g = 0;
            uint8_t b = 0;
            if (colorIndex >= 0 && colorIndex <= 255 && paletteSet[colorIndex])
            {
                r = paletteR[colorIndex];
                g = paletteG[colorIndex];
                b = paletteB[colorIndex];
            }

            uint8_t a = 255;
            if (x < maskWidth && y < maskHeight)
            {
                const uint8_t maskByte = bytes[kMonoMaskOffset + y * 2 + (x >> 3)];
                const int bit = (maskByte >> (7 - (x & 7))) & 0x01;
                a = bit ? 255 : 0;
            }

            const size_t pixelIndex = ((size_t)y * (size_t)width + (size_t)x) * 4;
            rgbaPixels[pixelIndex + 0] = r;
            rgbaPixels[pixelIndex + 1] = g;
            rgbaPixels[pixelIndex + 2] = b;
            rgbaPixels[pixelIndex + 3] = a;
        }
    }

    if (hotX < 0)
        hotX = 0;
    else if (hotX >= width)
        hotX = width - 1;
    if (hotY < 0)
        hotY = 0;
    else if (hotY >= height)
        hotY = height - 1;

    outImage->width = width;
    outImage->height = height;
    outImage->hotX = hotX;
    outImage->hotY = hotY;
    outImage->usesMonochromeFallback = false;
    outImage->rgbaPixels = rgbaPixels;
    outImage->rgbaByteCount = pixelCount * 4;
    return true;
}

static bool TryDecodeMonochromeCursorFromCCrsrBytes(
    const uint8_t* bytes,
    size_t resourceSize,
    int hotX,
    int hotY,
    DecodedCCursorImage* outImage)
{
    static const size_t kMonoDataOffset = 0x14;
    static const size_t kMonoMaskOffset = 0x34;
    static const size_t kMonoPlaneByteCount = 32; // 16x16 @ 1bpp
    const int width = 16;
    const int height = 16;

    if (!bytes || !outImage)
    {
        return false;
    }

    if (kMonoMaskOffset + kMonoPlaneByteCount > resourceSize)
    {
        return false;
    }

    const size_t pixelCount = (size_t)width * (size_t)height;
    uint8_t* rgbaPixels = (uint8_t*)malloc(pixelCount * 4);
    if (!rgbaPixels)
    {
        return false;
    }

    memcpy(outImage->monoDataBits, bytes + kMonoDataOffset, kMonoPlaneByteCount);
    memcpy(outImage->monoMaskBits, bytes + kMonoMaskOffset, kMonoPlaneByteCount);

    for (int y = 0; y < height; ++y)
    {
        for (int x = 0; x < width; ++x)
        {
            const int byteIndex = y * 2 + (x >> 3);
            const int shift = 7 - (x & 7);
            const int dataBit = (outImage->monoDataBits[byteIndex] >> shift) & 0x01;
            const int maskBit = (outImage->monoMaskBits[byteIndex] >> shift) & 0x01;

            uint8_t r = 0;
            uint8_t g = 0;
            uint8_t b = 0;
            uint8_t a = 0;

            if (maskBit)
            {
                a = 255;
                if (dataBit)
                {
                    r = 0;
                    g = 0;
                    b = 0;
                }
                else
                {
                    r = 255;
                    g = 255;
                    b = 255;
                }
            }

            const size_t pixelIndex = ((size_t)y * (size_t)width + (size_t)x) * 4;
            rgbaPixels[pixelIndex + 0] = r;
            rgbaPixels[pixelIndex + 1] = g;
            rgbaPixels[pixelIndex + 2] = b;
            rgbaPixels[pixelIndex + 3] = a;
        }
    }

    if (hotX < 0)
        hotX = 0;
    else if (hotX >= width)
        hotX = width - 1;
    if (hotY < 0)
        hotY = 0;
    else if (hotY >= height)
        hotY = height - 1;

    outImage->width = width;
    outImage->height = height;
    outImage->hotX = hotX;
    outImage->hotY = hotY;
    outImage->usesMonochromeFallback = true;
    outImage->rgbaPixels = rgbaPixels;
    outImage->rgbaByteCount = pixelCount * 4;
    return true;
}

static bool TryDecodeCCrsrResourceImage(Handle crsrResource, DecodedCCursorImage* outImage)
{
    static const size_t kOffsetMap = 0x02;
    static const size_t kOffsetPixelData = 0x06;
    static const size_t kHotspotOffset = 0x54;
    static const size_t kMinimumHeaderSize = 0x60;

    if (!crsrResource || !outImage || !(*crsrResource))
    {
        return false;
    }

    memset(outImage, 0, sizeof(*outImage));

    const Size resourceSizeValue = GetHandleSize(crsrResource);
    if ((size_t)resourceSizeValue < kMinimumHeaderSize)
    {
        return false;
    }

    const size_t resourceSize = (size_t)resourceSizeValue;
    short cursorID = 0;
    ResType cursorType = 0;
    GetResInfo(crsrResource, &cursorID, &cursorType, NULL);

    const uint8_t* bytes = (const uint8_t*)*crsrResource;
    const uint32_t pixMapOffset = ReadBE32(bytes + kOffsetMap);
    const uint32_t pixelDataOffset = ReadBE32(bytes + kOffsetPixelData);
    // QuickDraw Point is serialized as {v, h}; hotspot stores y first, then x.
    int hotY = (int)ReadBE16(bytes + kHotspotOffset);
    int hotX = (int)ReadBE16(bytes + kHotspotOffset + 2);
    ApplyCursorHotspotNudge(cursorID, &hotX, &hotY);

    if (TryDecodeColorCursorFromCCrsrBytes(
            bytes,
            resourceSize,
            pixMapOffset,
            pixelDataOffset,
            hotX,
            hotY,
            outImage))
    {
        return true;
    }

    return TryDecodeMonochromeCursorFromCCrsrBytes(bytes, resourceSize, hotX, hotY, outImage);
}

Boolean oberin_LoadCCursorImage(short crsrID, OberinCursorImage* outImage)
{
    if (!outImage)
    {
        return FALSE;
    }

    memset(outImage, 0, sizeof(*outImage));

    Handle resourceCursor = GetResource('crsr', crsrID);
    if (!resourceCursor)
    {
        return FALSE;
    }

    DecodedCCursorImage decodedImage;
    const bool decodeSuccess = TryDecodeCCrsrResourceImage(resourceCursor, &decodedImage);
    ReleaseResource(resourceCursor);
    if (!decodeSuccess || !decodedImage.rgbaPixels)
    {
        FreeDecodedCCursorImage(&decodedImage);
        return FALSE;
    }

    outImage->width = decodedImage.width;
    outImage->height = decodedImage.height;
    outImage->hotX = decodedImage.hotX;
    outImage->hotY = decodedImage.hotY;
    outImage->usedMonochromeFallback = decodedImage.usesMonochromeFallback ? 1 : 0;
    outImage->rgba = decodedImage.rgbaPixels;
    decodedImage.rgbaPixels = NULL;
    FreeDecodedCCursorImage(&decodedImage);
    return TRUE;
}

void oberin_FreeCursorImage(OberinCursorImage* image)
{
    if (!image)
    {
        return;
    }

    if (image->rgba)
    {
        free(image->rgba);
        image->rgba = NULL;
    }
    image->width = 0;
    image->height = 0;
    image->hotX = 0;
    image->hotY = 0;
    image->usedMonochromeFallback = 0;
}

// Decode a classic 'crsr' resource into an SDL cursor.
// Prefer full-color PixMap + ColorTable decoding, then fall back to the
// monochrome cursor/mask planes embedded in the resource header.
static bool TryCreateCursorFromCCrsrResource(Handle crsrResource, SDL_Cursor** outCursor)
{
    if (!crsrResource || !outCursor || !(*crsrResource))
    {
        return false;
    }

    DecodedCCursorImage decodedImage;
    if (!TryDecodeCCrsrResourceImage(crsrResource, &decodedImage))
    {
        return false;
    }

    if (decodedImage.usesMonochromeFallback)
    {
        const int monoWidth = 16;
        const int monoHeight = 16;
        Uint8 dataBits[32];
        Uint8 maskBits[32];
        memcpy(dataBits, decodedImage.monoDataBits, sizeof(dataBits));
        memcpy(maskBits, decodedImage.monoMaskBits, sizeof(maskBits));

        SDL_Cursor* monoCursor = SDL_CreateCursor(dataBits, maskBits, monoWidth, monoHeight, decodedImage.hotX, decodedImage.hotY);
        FreeDecodedCCursorImage(&decodedImage);
        if (!monoCursor)
        {
            return false;
        }

        *outCursor = monoCursor;
        return true;
    }

    SDL_Surface* colorSurface = SDL_CreateSurface(decodedImage.width, decodedImage.height, SDL_PIXELFORMAT_RGBA32);
    if (!colorSurface)
    {
        FreeDecodedCCursorImage(&decodedImage);
        return false;
    }

    for (int y = 0; y < decodedImage.height; ++y)
    {
        uint8_t* destinationRow = (uint8_t*)colorSurface->pixels + (size_t)y * (size_t)colorSurface->pitch;
        const uint8_t* sourceRow = decodedImage.rgbaPixels + (size_t)y * (size_t)decodedImage.width * 4;
        memcpy(destinationRow, sourceRow, (size_t)decodedImage.width * 4);
    }

    SDL_Cursor* colorCursor = SDL_CreateColorCursor(colorSurface, decodedImage.hotX, decodedImage.hotY);
    SDL_DestroySurface(colorSurface);
    if (colorCursor)
    {
        FreeDecodedCCursorImage(&decodedImage);
        *outCursor = colorCursor;
        return true;
    }

    // If color cursor creation fails on a platform/runtime, drop back to
    // classic mono planes before giving up.
    const Size resourceSizeValue = GetHandleSize(crsrResource);
    const uint8_t* resourceBytes = (const uint8_t*)*crsrResource;
    DecodedCCursorImage monoDecodedImage;
    const bool decodedMonoFallback = TryDecodeMonochromeCursorFromCCrsrBytes(
        resourceBytes,
        (size_t)resourceSizeValue,
        decodedImage.hotX,
        decodedImage.hotY,
        &monoDecodedImage);
    FreeDecodedCCursorImage(&decodedImage);
    if (!decodedMonoFallback)
    {
        return false;
    }

    const int monoWidth = 16;
    const int monoHeight = 16;
    Uint8 dataBits[32];
    Uint8 maskBits[32];
    memcpy(dataBits, monoDecodedImage.monoDataBits, sizeof(dataBits));
    memcpy(maskBits, monoDecodedImage.monoMaskBits, sizeof(maskBits));
    SDL_Cursor* monoCursor = SDL_CreateCursor(dataBits, maskBits, monoWidth, monoHeight, monoDecodedImage.hotX, monoDecodedImage.hotY);
    FreeDecodedCCursorImage(&monoDecodedImage);
    if (!monoCursor)
    {
        return false;
    }

    *outCursor = monoCursor;
    return true;
}

// DisposePixPat: Disposes pixel pattern handle memory allocated by GetPixPat
// Mac Classic API: Essential for preventing memory leaks in pattern management
// Memory: Frees both pattern data and handle structure, handle becomes invalid after call
// Should be called for every GetPixPat to match Mac Classic memory management
// Pattern usage: Must dispose after finished using pattern in drawing operations
// Thread safety: Not thread-safe, dispose from same thread that allocated pattern
void DisposePixPat(PixPatHandle pixPat)
{
    if (!pixPat) {
        return;
    }
    free((void*)pixPat);
}

// SetCCursor: Sets current cursor to color cursor resource
// Mac Classic API: Changes mouse cursor appearance using color cursor handle
// Cursor format: CCrsr resource contains 16×16 color bitmap data + mask + hotspot
// Hotspot: Point within cursor that represents exact mouse position for clicking
// Visibility: Cursor change is immediate and visible until changed or application quits
// Memory: Cursor handle must remain valid while cursor is active
void SetCCursor(CCrsrHandle cCrsr)
{
    if (!cCrsr) {
        // NULL means "restore default cursor now" for reset paths.
        InitCursor();
        gCurrentColorCursorID = 0;
        gCurrentColorSDLCursor = NULL;
        return;
    }

    CCRsrRecord* cursor = (CCRsrRecord*)cCrsr;
    if (cursor->sdlCursor) {
        // Always re-apply the requested cursor. Other subsystems can restore the
        // default arrow without clearing Oberin's cached cursor bookkeeping.
        (void)SDL_SetCursor(NULL);
        (void)SDL_SetCursor(cursor->sdlCursor);
        SDL_ShowCursor();
        gCurrentColorCursorID = cursor->cursorID;
        gCurrentColorSDLCursor = cursor->sdlCursor;
    } else {
        // Hard fallback when decoded/system cursor creation failed.
        InitCursor();
        gCurrentColorCursorID = 0;
        gCurrentColorSDLCursor = NULL;
    }

}

Boolean oberin_CCursorUsesSystemFallback(CCrsrHandle cCrsr)
{
    if (!cCrsr)
    {
        return true;
    }

    const CCRsrRecord* cursor = (const CCRsrRecord*)cCrsr;
    return cursor->usesSystemCursorFallback ? true : false;
}

// GetCCursor: Loads 'CCrsr' color cursor resource from resource file
// Mac Classic API: Returns handle to color cursor structure for use with SetCCursor
// Resource: Loads 'CCrsr' resource with specified ID from current resource file
// CCrsr format: Contains crsrData (color bitmap), crsrMask (transparency), crsrHotSpot (click point)
// Memory: Allocates handle memory, must call DisposeCCursor when finished
// Usage: CCrsrHandle cursor = GetCCursor(128); SetCCursor(cursor); // Use color cursor
CCrsrHandle GetCCursor(short crsrID)
{
    CCRsrRecord* cursor = (CCRsrRecord*)calloc(1, sizeof(CCRsrRecord));
    if (!cursor) {
        printf("GetCCursor: failed to allocate cursor %d\n", crsrID);
        return NULL;
    }

    cursor->cursorID = crsrID;
    cursor->systemCursorID = ResolveSystemCursorForID(crsrID);
    cursor->usesSystemCursorFallback = true;

    Handle resourceCursor = GetResource('crsr', crsrID);
    if (!resourceCursor)
    {
        EnsureCursorResourceForksOpen();
        resourceCursor = GetResource('crsr', crsrID);
    }

    if (resourceCursor) {
        if (TryCreateCursorFromCCrsrResource(resourceCursor, &cursor->sdlCursor)) {
            cursor->usesSystemCursorFallback = false;
        }
        ReleaseResource(resourceCursor);
    }

    if (!cursor->sdlCursor) {
        // SDL system cursor fallback preserves intent if classic payload decode fails.
        cursor->sdlCursor = SDL_CreateSystemCursor(cursor->systemCursorID);
    }

    if (!cursor->sdlCursor) {
        printf("GetCCursor: SDL_CreateSystemCursor failed for %d (%s)\n", crsrID, SDL_GetError());
    }

    return (CCrsrHandle)cursor;
}

// NewMenu: Creates a new empty menu with specified ID and title
//
// Mac Classic API Specification:
// pascal MenuHandle NewMenu(short menuID, const Str255 menuTitle);
//
// Parameters:
//   menuID - Unique identifier for the menu (1-32767, typically 1-255 for app menus)
//   menuTitle - Pascal string containing menu title (max 255 characters, Mac Roman encoding)
//
// Return Value:
//   MenuHandle - Handle to newly created menu data structure
//   Returns NULL if menu creation fails (insufficient memory or invalid menuID)
//
// Behavior (from Inside Macintosh: Macintosh Toolbox Essentials):
//   - Creates new menu data structure in memory and returns handle to it
//   - Allocates memory for menu record and initializes default values
//   - Menu is created but NOT automatically inserted into menu bar
//   - Menu initially contains no menu items (empty menu)
//   - Menu title appears in menu bar when menu is inserted with InsertMenu()
//
// Memory Management:
//   - NewMenu allocates relocatable block in heap
//   - Use DisposeMenu(MenuHandle) to release memory
//   - MenuHandle may move in memory during heap compaction
//   - Application responsible for disposing of created menus
//
// Error Conditions:
//   - Returns NULL if insufficient memory for menu allocation
//   - May fail if invalid menu ID specified (negative values)
//   - System may reject duplicate menu IDs in same application
//
// Usage Pattern:
//   MenuHandle myMenu = NewMenu(128, "\pFile");
//   InsertMenu(myMenu, 0);          // Append to menu bar
//   DrawMenuBar();                  // Make visible
//
// Version Compatibility: Mac OS Classic, Carbon (supplemented by CreateNewMenu)
MenuHandle NewMenu(short menuID, ConstStr255Param menuTitle)
{
    // Reuse existing menu when requested repeatedly (classic code often does this).
    for (int i = 0; i < gMenuCount; i++) {
        if (gMenuData[i].menuID == menuID) {
            return (MenuHandle)&gMenuData[i];
        }
    }

    if (gMenuCount >= kMaxLoadedMenus) {
        printf("NewMenu: menu storage full (max %d)\n", kMaxLoadedMenus);
        return NULL;
    }

    MacMenuData* menu = &gMenuData[gMenuCount];
    memset(menu, 0, sizeof(*menu));
    menu->menuID = menuID;
    menu->enableFlags = 0xFFFFFFFFu;
    menu->itemCount = 0;
    menu->isSubmenu = false;

    CopyMacStringToCString(menuTitle, menu->title, sizeof(menu->title));
    gMenuCount++;
    return (MenuHandle)menu;
}

// InsertMenuItem: Inserts new menu item at specified position within menu
//
// Mac Classic API Specification:
// pascal void InsertMenuItem(MenuHandle theMenu, ConstStr255Param itemString, short afterItem);
//
// Parameters:
//   theMenu - Handle to target menu (valid MenuHandle from menu creation function)
//   itemString - Pascal string for new menu item text (length + text format)
//   afterItem - Position indicator for item insertion:
//             - 0: Insert at beginning of menu (before item 1)
//             - N: Insert after existing item N
//             - Range: 0 to current item count
//
// Return Value:
//   void - Side effect operation that modifies menu structure directly
//
// Behavior (from Mac Classic API documentation):
//   - Inserts new menu item at specified position within menu
//   - Existing items at and after insertion point renumbered
//   - Item numbering remains sequential (1, 2, 3, etc.)
//   - Menu structure automatically updated to reflect new organization
//
// Memory Management:
//   - Menu data structure expanded to accommodate new item
//   - MenuHandle may relocate during insertion operation
//   - Item disposal handled automatically when parent menu is disposed
//
// Item Positioning:
//   - afterItem = 0: New item becomes item #1, others shift down
//   - afterItem = N: New item inserted after item N, becomes item N+1
//   - All subsequent items renumbered automatically
//
// Error Conditions:
//   - Invalid MenuHandle: Undefined behavior, may crash
//   - afterItem out of range: Undefined behavior
//   - NULL itemString: Undefined behavior
//
// Version Compatibility: Mac OS Classic, Carbon
void InsertMenuItem(MenuHandle menu, ConstStr255Param itemString, short afterItem)
{
    if (!menu || !itemString) {
        printf("InsertMenuItem: invalid parameters (menu=%p itemString=%p)\n", menu, itemString);
        return;
    }

    MacMenuData* menuData = (MacMenuData*)menu;
    if (menuData->itemCount >= 32) {
        printf("InsertMenuItem: menu %d is full (max 32 items)\n", menuData->menuID);
        return;
    }

    int insertIndex;
    if (afterItem <= 0) {
        insertIndex = 0;
    } else if (afterItem >= menuData->itemCount) {
        insertIndex = menuData->itemCount;
    } else {
        insertIndex = afterItem;
    }

    for (int i = menuData->itemCount; i > insertIndex; i--) {
        menuData->items[i] = menuData->items[i - 1];
    }

    MacMenuItemData* inserted = &menuData->items[insertIndex];
    memset(inserted, 0, sizeof(*inserted));
    CopyMacStringToCString(itemString, inserted->text, sizeof(inserted->text));
    inserted->enabled = true;
    inserted->checked = false;
    inserted->shortcut = 0;
    inserted->isSubmenu = false;
    inserted->submenuID = 0;

    menuData->itemCount++;
}

// GetWindowBounds: Retrieves window region bounds in global coordinates
//
// Mac Classic API Specification:
// OSErr GetWindowBounds(WindowPtr window, WindowRegionCode regionCode, Rect *globalBounds);
//
// Parameters:
//   window - Pointer to window to query
//   regionCode - Specifies which region of window to get bounds for
//   globalBounds - Pointer to Rect to receive bounds (global coordinates)
//
// Return Value:
//   OSErr - noErr if successful, paramErr if invalid parameters
//
// Behavior (from Carbon Framework documentation):
//   - Retrieves bounds rectangle for specified region of window
//   - Returns bounds in global screen coordinates
//   - Different regions provide different measurements of window
//   - Carbon-specific function (not available in Classic Mac OS)
//
// WindowRegionCode Values (from Carbon headers):
//   - kWindowTitleBarRgn: Title bar region bounds
//   - kWindowTitleTextRgn: Title text area bounds
//   - kWindowCloseBoxRgn: Close button region bounds
//   - kWindowZoomBoxRgn: Zoom button region bounds
//   - kWindowDragRgn: Draggable area bounds
//   - kWindowGrowRgn: Resize handle region bounds
//   - kWindowCollapseBoxRgn: Collapse button bounds
//   - kWindowContentRgn: Content area bounds (inside frame)
//   - kWindowStructureRgn: Entire window including frame
//   - kWindowUpdateRgn: Areas needing redraw
//   - kWindowOpaqueRgn: Opaque (non-transparent) areas
//   - kWindowGlobalPortRgn: Global port region bounds
//
// Coordinate System:
//   - globalBounds returned in global screen coordinates
//   - (0,0) represents top-left of main screen
//   - Multi-monitor: Coordinates may be negative or exceed main screen
//   - Rect format: {top, left, bottom, right}
//
// Error Conditions:
//   - paramErr: Invalid window pointer or NULL globalBounds
//   - paramErr: Invalid regionCode value
//   - noErr: Successful operation
//
// Usage Pattern:
//   Rect contentBounds;
//   GetWindowBounds(window, kWindowContentRgn, &contentBounds);
//   // Use contentBounds for content area positioning
//
// Version Compatibility: Carbon only (Mac OS 8.5+, Mac OS X)
OSErr GetWindowBounds(WindowPtr window, WindowRegionCode regionCode, Rect *globalBounds)
{
    if (!window || !globalBounds) {
        printf("GetWindowBounds: Invalid parameters (window=%p, globalBounds=%p)\n", window, globalBounds);
        return paramErr;
    }
    
    // Find the SDL window associated with this GWorldPtr
    GWorldPtr gworld = (GWorldPtr)window;
    SDL_Window* sdlWindow = FindSDLWindow(gworld);
    
    if (!sdlWindow) {
        printf("GetWindowBounds: Could not find SDL window for GWorld\n");
        memset(globalBounds, 0, sizeof(Rect));
        return paramErr;
    }
    
    // Get SDL window position and size
    int x, y, w, h;
    {
        SDL_GetWindowPosition(sdlWindow, &x, &y);
        SDL_GetWindowSize(sdlWindow, &w, &h);
    }
    
    // Handle different region codes
    switch (regionCode) {
        case kWindowContentRgn:  // Content area (inside frame)
            globalBounds->left = x;
            globalBounds->top = y;
            globalBounds->right = x + w;
            globalBounds->bottom = y + h;
            break;
            
        case kWindowStructureRgn:  // Entire window including frame
            globalBounds->left = x;
            globalBounds->top = y - 22;  // Title bar height
            globalBounds->right = x + w;
            globalBounds->bottom = y + h;
            break;
            
        case kWindowTitleBarRgn:  // Title bar area
            globalBounds->left = x;
            globalBounds->top = y - 22;
            globalBounds->right = x + w;
            globalBounds->bottom = y;
            break;
            
        case kWindowDragRgn:  // Draggable area (same as title bar for most windows)
            globalBounds->left = x;
            globalBounds->top = y - 22;
            globalBounds->right = x + w;
            globalBounds->bottom = y;
            break;
            
        default:
            // For unhandled region codes, return content region
            globalBounds->left = x;
            globalBounds->top = y;
            globalBounds->right = x + w;
            globalBounds->bottom = y + h;
            printf("GetWindowBounds: Unknown region code %d, returning content region\n", regionCode);
            break;
    }
    
    return noErr;
}

// NewCWindow: Creates new color window with specified parameters
//
// Mac Classic API Specification:
// pascal WindowPtr NewCWindow(void *wStorage, const Rect *boundsRect, ConstStr255Param title, Boolean visible, short procID, WindowPtr behind, Boolean goAwayFlag, long refCon);
//
// Parameters:
//   wStorage - Window storage pointer (NULL for automatic allocation)
//   boundsRect - Window bounds rectangle (global coordinates)
//   title - Pascal string for window title (displayed in title bar)
//   visible - Boolean: true makes window visible immediately, false creates hidden
//   procID - Window definition procedure ID (controls window appearance/behavior)
//   behind - Window to place new window behind (NULL/-1 for frontmost)
//   goAwayFlag - Boolean: true adds close button, false no close button
//   refCon - Application reference value (stored with window for app use)
//
// Return Value:
//   WindowPtr - Pointer to new window record, or NULL if creation failed
//
// Behavior (from Inside Macintosh and Carbon documentation):
//   - Creates new color window with full Mac Classic window features
//   - Allocates window record and associates with Window Manager
//   - Creates graphics port for window drawing operations
//   - Handles color graphics (vs black-and-white NewWindow)
//   - Window added to system window list for management
//
// ProcID Values (from Mac Classic documentation):
//   - documentProc (0): Standard document window with title bar
//   - dBoxProc (1): Dialog box appearance
//   - plainDBox (2): Plain dialog (no frame)
//   - altDBoxProc (3): Alternative dialog appearance
//   - noGrowDocProc (4): Document window without grow box
//   - movableDBoxProc (5): Movable dialog box
//   - zoomDocProc (8): Document with zoom box
//   - zoomNoGrow (12): Zoom box but no grow box
//   - rDocProc (16): Rounded corner document
//
// Window Storage:
//   - wStorage = NULL: System allocates window record automatically
//   - wStorage = pointer: Use provided memory block for window record
//   - Most applications use NULL for automatic allocation
//
// Error Conditions:
//   - Returns NULL: Insufficient memory for window creation
//   - Returns NULL: Invalid parameters (bad boundsRect, invalid procID)
//   - Memory exhaustion: System unable to allocate window structures
//
// Version Compatibility: Mac System 7, Carbon, Mac OS X Carbon.framework
WindowPtr NewCWindow(void *wStorage, const Rect *boundsRect, ConstStr255Param title, Boolean visible, short procID, WindowPtr behind, Boolean goAwayFlag, long refCon)
{
    printf("STUB: NewCWindow called\n");
    return NULL;
}

// DisposeWindow: Releases window memory and removes from system
//
// Mac Classic API Specification:
// pascal void DisposeWindow(WindowPtr window);
//
// Parameters:
//   window - Pointer to window to be disposed
//            Must be valid window pointer
//            Becomes invalid after function call
//
// Return Value:
//   void - No return value
//
// Behavior (from Mac Classic Window Management documentation):
//   - Completely removes window from system and releases all associated memory
//   - Window becomes invisible immediately (implicit HideWindow)
//   - Removes window from Window Manager's window list
//   - Releases window record memory and associated data structures
//   - Window pointer becomes invalid after call
//
// Memory Management:
//   - Releases window record memory allocated by NewWindow/NewCWindow/GetNewWindow
//   - Frees associated graphics ports and drawing contexts
//   - Releases any window-specific data structures
//   - Handles nested data structure cleanup automatically
//
// Focus and Z-Order:
//   - If disposed window was frontmost, next window becomes active
//   - Window removed from z-order list maintained by Window Manager
//   - May trigger activate events for remaining windows
//   - Desktop becomes active if all application windows disposed
//
// Graphics Resources:
//   - Associated graphics port (GrafPtr) becomes invalid
//   - Window's drawing context released
//   - Any cached pixel data or offscreen buffers freed
//   - Application should not attempt further drawing to window
//
// Proper Disposal Sequence:
//   1. Hide window first (HideWindow) - optional but good practice
//   2. Save any window-specific data before disposal
//   3. Call DisposeWindow to release memory
//   4. Set window pointer to NULL to prevent accidental reuse
//
// Error Conditions:
//   - Invalid WindowPtr: Undefined behavior, may cause system crash
//   - Already Disposed: Undefined behavior, may cause memory corruption
//   - NULL pointer: Generally safe (no operation performed)
//
// Threading: Not thread safe - must be called from main thread only
// Version Compatibility: Mac System 7, Carbon, Mac OS X Carbon.framework
void DisposeWindow(WindowPtr window)
{
    if (window) {
        GWorldPtr gworld = (GWorldPtr)window;
        int removedIndex = FindWindowIndex(gworld);
        if (removedIndex < 0) {
            DisposeGWorld(gworld);
            printf("DisposeWindow: Window not tracked, disposed GWorld only\n");
            return;
        }

        SDL_Window* sdlWindow = windowMap[removedIndex].sdlWindow;
        SDL_Renderer* renderer = windowMap[removedIndex].renderer;
        SDL_Surface* surface = windowMap[removedIndex].pommeSurface;
        SDL_Texture* surfaceTexture = windowMap[removedIndex].surfaceTexture;
        ImGuiContext* imguiContext = windowMap[removedIndex].imguiContext;

        if (surface) {
            SDL_DestroySurface(surface);
            windowMap[removedIndex].pommeSurface = NULL;
        }
        if (surfaceTexture) {
            SDL_DestroyTexture(surfaceTexture);
            windowMap[removedIndex].surfaceTexture = NULL;
        }
        windowMap[removedIndex].surfaceTextureWidth = 0;
        windowMap[removedIndex].surfaceTextureHeight = 0;
        windowMap[removedIndex].surfaceTextureDirty = false;

        if (imguiContext) {
            ShutdownAndDestroyImGuiContext(imguiContext);
            windowMap[removedIndex].imguiContext = NULL;
        }

        {
            if (renderer) {
                InvalidateMenuBarAppIconCacheForRenderer(renderer);
                SDL_DestroyRenderer(renderer);
            }
            if (sdlWindow) {
                SDL_DestroyWindow(sdlWindow);
            }
        }

        DisposeGWorld(gworld);

        for (int z = 0; z < windowCount; z++) {
            if (windowZOrder[z] == removedIndex) {
                for (int j = z; j < windowCount - 1; j++) {
                    windowZOrder[j] = windowZOrder[j + 1];
                }
                break;
            }
        }

        for (int z = 0; z < windowCount; z++) {
            if (windowZOrder[z] > removedIndex) {
                windowZOrder[z]--;
            }
        }


        for (int i = removedIndex; i < windowCount - 1; i++) {
            windowMap[i] = windowMap[i + 1];
        }
        windowCount--;
        printf("DisposeWindow: Window mapping removed (count=%d)\n", windowCount);
    } else {
        printf("DisposeWindow: NULL window pointer\n");
    }
}

// UnlockPixels: Unlocks pixel map handle allowing memory to be moved/purged
// Mac Classic API: Balances LockPixels call, essential for proper memory management
// Memory: Makes PixMap handle relocatable again after LockPixels made it fixed
// Performance: Allows Memory Manager to compact heap and reduce fragmentation
// Nesting: Must call same number of UnlockPixels as LockPixels calls
// Usage: LockPixels(pm); /* access pixel data */ UnlockPixels(pm);
void UnlockPixels(PixMapHandle pm)
{
    // POMME pixmaps are always directly accessible; lock/unlock is compatibility-only.
    (void)pm;
}

void MoveHHi(Handle h)
{
    // Modern allocators don't expose movable handles; this is a compatibility no-op.
    (void)h;
}

GDHandle GetGDevice(void)
{
    printf("STUB: GetGDevice called\n");
    return NULL;
}

void SetGDevice(GDHandle device)
{
    printf("STUB: SetGDevice called\n");
}

Boolean HasDepth(GDHandle device, short depth, short whichFlags, short flags)
{
    printf("STUB: HasDepth called\n");
    return false;
}

OSErr SetDepth(GDHandle device, short depth, short whichFlags, short flags)
{
    printf("STUB: SetDepth called\n");
    return noErr;
}

Boolean TestDeviceAttribute(GDHandle device, short attribute)
{
    printf("STUB: TestDeviceAttribute called\n");
    return false;
}

// NewRgn: Allocate memory for a new region
// Creates empty rectangular region initialized to (0,0,0,0)
// Must be balanced with DisposeRgn() to prevent memory leaks
RgnHandle NewRgn(void)
{
    RgnHandle rgn = (RgnHandle)malloc(sizeof(RgnPtr));
    if (!rgn) {
        printf("ERROR: NewRgn failed to allocate handle\n");
        return NULL;
    }
    
    // Allocate enough space for RgnRecord plus 6 shorts of region data
    // sizeof(RgnRecord) includes 1 short, we need 6 shorts total, so +5 more
    size_t regionSize = sizeof(RgnRecord) + 5 * sizeof(short);
    *rgn = (RgnPtr)malloc(regionSize);
    if (!*rgn) {
        printf("ERROR: NewRgn failed to allocate region data\n");
        free(rgn);
        return NULL;
    }
    
    // Initialize region data
    (*rgn)->rgnSize = (short)(sizeof(RgnRecord) + 5 * sizeof(short));  // Total allocated size
    (*rgn)->rgnBBox.left = (*rgn)->rgnBBox.top = 0;
    (*rgn)->rgnBBox.right = (*rgn)->rgnBBox.bottom = 0;
    
    
    return rgn;
}

OSStatus NewDrag(DragReference *newDrag)
{
    if (!newDrag)
    {
        return paramErr;
    }

    OpaqueDragRef* dragRef = (OpaqueDragRef*)calloc(1, sizeof(OpaqueDragRef));
    if (!dragRef)
    {
        return memFullErr;
    }

    dragRef->dragId = gNextDragId++;
    dragRef->deferredDispose = false;
    dragRef->hasImage = false;
    dragRef->imagePixMap = NULL;
    dragRef->imageRgn = NULL;
    dragRef->imageOffset.h = 0;
    dragRef->imageOffset.v = 0;
    dragRef->imageFlags = 0;

    *newDrag = (DragReference)dragRef;
    return noErr;
}

OSStatus StandardAlert(
                       AlertType                      inAlertType,
                       ConstStr255Param               inAlertStdText,
                       ConstStr255Param               inInformativeText,
                       const AlertStdAlertParamRec *  inAlertParam,
                       short *                        outItemHit
                       )
{
    DialogRecord* previousActiveDialog = gActiveModalDialog;
    DialogRecord* alertDialog = (DialogRecord*)calloc(1, sizeof(DialogRecord));
    if (!alertDialog) {
        return memFullErr;
    }

    alertDialog->magic = kDialogRuntimeMagic;
    alertDialog->dialogID = -1;
    alertDialog->defaultButton = 1;
    alertDialog->cancelButton = 2;
    alertDialog->hasCancelButton = false;
    snprintf(alertDialog->okButtonLabel, sizeof(alertDialog->okButtonLabel), "OK");
    snprintf(alertDialog->cancelButtonLabel, sizeof(alertDialog->cancelButtonLabel), "Cancel");

    switch (inAlertType) {
        case kAlertStopAlert:
            snprintf(alertDialog->title, sizeof(alertDialog->title), "Stop");
            break;
        case kAlertCautionAlert:
            snprintf(alertDialog->title, sizeof(alertDialog->title), "Caution");
            break;
        case kAlertNoteAlert:
            snprintf(alertDialog->title, sizeof(alertDialog->title), "Notice");
            break;
        case kAlertPlainAlert:
        default:
            snprintf(alertDialog->title, sizeof(alertDialog->title), "Alert");
            break;
    }

    CopyMacStringToCString(inAlertStdText, alertDialog->messageText, sizeof(alertDialog->messageText));
    CopyMacStringToCString(inInformativeText, alertDialog->informativeText, sizeof(alertDialog->informativeText));

    if (inAlertParam) {
        if (inAlertParam->defaultButton > 0) {
            alertDialog->defaultButton = inAlertParam->defaultButton;
        }
        if (inAlertParam->cancelButton > 0) {
            alertDialog->cancelButton = inAlertParam->cancelButton;
            alertDialog->hasCancelButton = true;
        }
        if (inAlertParam->defaultText[0] > 0) {
            CopyMacStringToCString((ConstStr255Param)inAlertParam->defaultText,
                                   alertDialog->okButtonLabel,
                                   sizeof(alertDialog->okButtonLabel));
        }
        if (inAlertParam->cancelText[0] > 0) {
            CopyMacStringToCString((ConstStr255Param)inAlertParam->cancelText,
                                   alertDialog->cancelButtonLabel,
                                   sizeof(alertDialog->cancelButtonLabel));
        }
    }

    Rect contentBounds;
    contentBounds.top = 130;
    contentBounds.left = 140;
    contentBounds.bottom = 350;
    contentBounds.right = 580;

    WindowPtr alertWindow = NULL;
    OSErr err = CreateNewWindow(kModalWindowClass, kWindowCloseBoxAttribute, &contentBounds, &alertWindow);
    if (err != noErr || !alertWindow) {
        free(alertDialog);
        return err != noErr ? err : memFullErr;
    }

    alertDialog->window = alertWindow;
    Str255 title;
    CopyCStringToMacStr255(alertDialog->title, title);
    SetWTitle(alertWindow, title);
    ShowWindow(alertWindow);

    gActiveModalDialog = alertDialog;
    DrawDialog((DialogPtr)alertDialog);

    short localItemHit = 0;
    ModalDialog(inAlertParam ? inAlertParam->filterProc : NULL, &localItemHit);
    localItemHit = NormalizeDialogItemHit(alertDialog, localItemHit);
    if (outItemHit) {
        *outItemHit = localItemHit > 0 ? localItemHit : alertDialog->defaultButton;
    }

    DisposeDialog((DialogPtr)alertDialog);

    if (previousActiveDialog && !previousActiveDialog->disposed) {
        gActiveModalDialog = previousActiveDialog;
    }

    return noErr;
}

// Process Manager Functions
OSErr LaunchApplication(LaunchParamBlockRec *launchParams)
{
    printf("STUB: LaunchApplication called\n");
    return noErr;
}

OSErr GetNextProcess(ProcessSerialNumber *psn)
{
    printf("STUB: GetNextProcess called\n");
    return procNotFound; // No more processes
}

OSErr CopyProcessName(ProcessSerialNumber *psn, CFStringRef *name)
{
    printf("STUB: CopyProcessName called\n");
    *name = CFSTR("Unknown Process");
    return noErr;
}

OSErr Mac_GetProcessInformation(ProcessSerialNumber *psn, ProcessInfoRec *info)
{
printf("STUB: Mac_GetProcessInformation called\n");
    return noErr;
}

long CFStringCompare(CFStringRef str1, CFStringRef str2, long options)
{
    printf("STUB: CFStringCompare called\n");
    return 0; // Equal
}

// Apple Event Functions
OSErr AECreateDesc(DescType typeCode, const void *dataPtr, Size dataSize, AEAddressDesc *result)
{
    printf("STUB: AECreateDesc called\n");
    return noErr;
}

OSErr AECreateAppleEvent(AEEventClass theAEEventClass, AEEventID theAEEventID, const AEAddressDesc *target, short returnID, long transactionID, AppleEvent *result)
{
    printf("STUB: AECreateAppleEvent called\n");
    return noErr;
}

OSErr AESend(const AppleEvent *theAppleEvent, AppleEvent *reply, long sendMode, long sendPriority, long timeOutInTicks, void *replyFilter, void *universalProcPtr)
{
    printf("STUB: AESend called\n");
    return noErr;
}

#ifdef __cplusplus
}
#endif
