/*
 * Runtime compatibility contracts for Mac-classic compatibility shims.
 *
 * Scope:
 * - Runs inside the isolated FX runtime harness (native).
 * - Exercises real compiled implementations (not source-text parsing) for:
 *   menu behavior, modal dialog behavior, pixpat fill output, cursor APIs,
 *   and non-blocking input helper semantics.
 *
 * Why this exists:
 * - Catch behavior regressions in implemented MissingFunctionality paths while
 *   avoiding full client startup or gameplay loops.
 */

#include "EffectsSnapshotRuntime.h"

#include <SDL3/SDL.h>

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "Pomme.h"
#include "PommeFiles.h"
#include "PommeGraphics.h"

#ifdef outline
#undef outline
#define OBERIN_RESTORE_OUTLINE_MACRO 1
#endif
#include <SDL3_ttf/SDL_ttf.h>
#ifdef OBERIN_RESTORE_OUTLINE_MACRO
#define outline 4
#undef OBERIN_RESTORE_OUTLINE_MACRO
#endif
#include "Toolbox.h"

extern "C" TTF_Font* LoadMacClassicFont(short fontID, int pointSize);

namespace
{
constexpr short kRuntimeContractsMenuID = 731;
constexpr short kRuntimeContractsSubmenuID = 739;

void CToPascal(const char* source, Str255 destination)
{
    if (!destination)
    {
        return;
    }

    if (!source)
    {
        destination[0] = 0;
        return;
    }

    const size_t sourceLength = std::strlen(source);
    const size_t copyLength = sourceLength > 255 ? 255 : sourceLength;
    destination[0] = static_cast<unsigned char>(copyLength);
    if (copyLength > 0)
    {
        std::memcpy(&destination[1], source, copyLength);
    }
}

std::string PascalToC(ConstStr255Param source)
{
    if (!source)
    {
        return std::string();
    }
    const size_t copyLength = static_cast<unsigned char>(source[0]);
    return std::string(source + 1, source + 1 + copyLength);
}

bool Expect(bool condition, const char* message, int* failureCount)
{
    if (condition)
    {
        return true;
    }

    if (failureCount)
    {
        *failureCount += 1;
    }
    printf("[fx-runtime-contracts] FAIL: %s\n", message);
    return false;
}

bool TryOpenRuntimeCursorResourceFork(const std::vector<std::string> &candidates, short *outRefNum)
{
    if (outRefNum == nullptr)
    {
        return false;
    }

    if (*outRefNum != -1)
    {
        return true;
    }

    for (const std::string &candidate : candidates)
    {
        FSSpec spec{};
        if (FSMakeFSSpec(0, 0, candidate.c_str(), &spec) != noErr)
        {
            continue;
        }

        const short refNum = FSpOpenResFile(&spec, fsRdPerm);
        if (refNum != -1)
        {
            *outRefNum = refNum;
            return true;
        }
    }

    return false;
}

void EnsureRuntimeSubsystemsInitialized(void)
{
    if (!Pomme::Files::IsRefNumLegal(0))
    {
        Pomme::Files::Init();
        Pomme::Graphics::Init();
    }

    if (!TTF_WasInit())
    {
        const bool ttfInitOk = TTF_Init();
        if (!ttfInitOk)
        {
            printf("[fx-runtime-contracts] FAIL: TTF_Init failed: %s\n", SDL_GetError());
        }
    }
}

bool EnsureRuntimeCursorResourceForkOpen(void)
{
    static bool attempted = false;
    static bool ready = false;
    static short generalRefNum = -1;
    static short clientRefNum = -1;
    if (attempted)
    {
        return ready;
    }

    attempted = true;

    std::vector<std::string> generalCandidates;
    generalCandidates.reserve(5);
    std::vector<std::string> clientCandidates;
    clientCandidates.reserve(5);

#ifdef OBERIN_SOURCE_DIR
    generalCandidates.emplace_back(std::string(OBERIN_SOURCE_DIR) + "/assets/Oberin Graphics/General.pxt");
    clientCandidates.emplace_back(std::string(OBERIN_SOURCE_DIR) + "/rsrc/OberinClient.rsrc");
#endif
    generalCandidates.emplace_back("Oberin Graphics:General.pxt");
    generalCandidates.emplace_back("client:debug:Oberin Graphics:General.pxt");
    generalCandidates.emplace_back("client/debug/Oberin Graphics/General.pxt");
    generalCandidates.emplace_back("client/release/Oberin Graphics/General.pxt");
    generalCandidates.emplace_back("client/asan/Oberin Graphics/General.pxt");
    generalCandidates.emplace_back("../assets/Oberin Graphics/General.pxt");
    clientCandidates.emplace_back("OberinClient.rsrc");
    clientCandidates.emplace_back("client:debug:OberinClient.rsrc");
    clientCandidates.emplace_back("client/debug/OberinClient.rsrc");
    clientCandidates.emplace_back("client/release/OberinClient.rsrc");
    clientCandidates.emplace_back("client/asan/OberinClient.rsrc");
    clientCandidates.emplace_back("../rsrc/OberinClient.rsrc");

    const bool generalReady = TryOpenRuntimeCursorResourceFork(generalCandidates, &generalRefNum);
    const bool clientReady = TryOpenRuntimeCursorResourceFork(clientCandidates, &clientRefNum);
    ready = generalReady && clientReady;

    return ready;
}

Boolean RuntimeDialogImmediateFilter(DialogPtr theDialog, EventRecord* theEvent, DialogItemIndex* itemHit)
{
    (void)theDialog;
    (void)theEvent;
    if (itemHit)
    {
        *itemHit = 1;
    }
    return true;
}

void QueueWakeEvent(void)
{
    SDL_Event wakeEvent;
    SDL_zero(wakeEvent);
    wakeEvent.type = SDL_EVENT_USER;
    (void)SDL_PushEvent(&wakeEvent);
}

void RunMenuContracts(int* failureCount)
{
    Str255 menuTitle;
    CToPascal("Contracts", menuTitle);
    MenuHandle menu = NewMenu(kRuntimeContractsMenuID, menuTitle);
    if (!Expect(menu != NULL, "NewMenu returned NULL", failureCount))
    {
        return;
    }

    Str255 firstItem;
    Str255 secondItem;
    Str255 thirdItem;
    CToPascal("First", firstItem);
    CToPascal("Second", secondItem);
    CToPascal("Third", thirdItem);

    InsertMenuItem(menu, firstItem, 0);
    InsertMenuItem(menu, thirdItem, 1);
    InsertMenuItem(menu, secondItem, 1);

    Expect(CountMenuItems(menu) == 3, "CountMenuItems should report three inserted items", failureCount);

    Str255 fetchedItem;
    std::memset(fetchedItem, 0, sizeof(fetchedItem));
    GetMenuItemText(menu, 2, fetchedItem);
    Expect(PascalToC(fetchedItem) == "Second", "GetMenuItemText returned unexpected item text", failureCount);

    SetItemCmd(menu, 2, 'K');
    const long shortcutSelection = MenuKey('k');
    const short shortcutMenuID = static_cast<short>((shortcutSelection >> 16) & 0xFFFF);
    const short shortcutItem = static_cast<short>(shortcutSelection & 0xFFFF);
    Expect(shortcutMenuID == kRuntimeContractsMenuID, "MenuKey should resolve the configured menu ID", failureCount);
    Expect(shortcutItem == 2, "MenuKey should resolve item #2 for shortcut K", failureCount);

    for (short fillerMenuID = static_cast<short>(kRuntimeContractsMenuID + 1);
         fillerMenuID < kRuntimeContractsSubmenuID;
         fillerMenuID++)
    {
        Str255 fillerTitle;
        CToPascal("Filler", fillerTitle);
        MenuHandle fillerMenu = NewMenu(fillerMenuID, fillerTitle);
        Expect(fillerMenu != NULL, "NewMenu should allow loading extra menu records", failureCount);
    }

    Str255 submenuTitle;
    CToPascal("Speech", submenuTitle);
    MenuHandle submenu = NewMenu(kRuntimeContractsSubmenuID, submenuTitle);
    if (!Expect(submenu != NULL, "NewMenu should allow a submenu after eight loaded menus", failureCount))
    {
        return;
    }

    Str255 submenuLabel;
    Str255 submenuClassic;
    Str255 submenuReadable;
    CToPascal("Chat/Speech Font", submenuLabel);
    CToPascal("Classic Script", submenuClassic);
    CToPascal("Readable Sans (JP)", submenuReadable);

    AppendMenuItemText(submenu, submenuClassic);
    AppendMenuItemText(submenu, submenuReadable);
    SetItemCmd(submenu, 2, 'J');
    CheckMenuItem(submenu, 2, true);

    AppendMenuItemText(menu, submenuLabel);
    SetMenuItemSubmenu(menu, CountMenuItems(menu), submenu);

    const long submenuShortcutSelection = MenuKey('j');
    const short submenuShortcutMenuID = static_cast<short>((submenuShortcutSelection >> 16) & 0xFFFF);
    const short submenuShortcutItem = static_cast<short>(submenuShortcutSelection & 0xFFFF);
    Expect(submenuShortcutMenuID == kRuntimeContractsSubmenuID,
           "MenuKey should resolve shortcuts from runtime-created submenus",
           failureCount);
    Expect(submenuShortcutItem == 2,
           "MenuKey should resolve the readable-font submenu item",
           failureCount);

    // Should be safe and idempotent.
    HiliteMenu(kRuntimeContractsMenuID);
    HiliteMenu(0);
}

void RunSpeechFontContracts(int* failureCount)
{
    int englishWidth = 0;
    int englishHeight = 0;
    int japaneseWidth = 0;
    int japaneseHeight = 0;
    const char englishSample[] = "Remember login";
    const char japaneseSample[] =
        "\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E\xE3\x83\x86\xE3\x82\xAD\xE3\x82\xB9\xE3\x83\x88";
    TTF_Font* readableFont = LoadMacClassicFont(kFontIDNotoSansJP, 14);
    TTF_Font* genevaFont = nullptr;

    if (!Expect(readableFont != nullptr, "Readable Sans font should load from the runtime search path", failureCount))
    {
        return;
    }

    Expect(TTF_GetStringSize(readableFont, englishSample, 0, &englishWidth, &englishHeight) &&
               englishWidth > 0 && englishHeight > 0,
           "Readable Sans should measure Latin text",
           failureCount);
    Expect(TTF_GetStringSize(readableFont, japaneseSample, 0, &japaneseWidth, &japaneseHeight) &&
               japaneseWidth > 0 && japaneseHeight > 0,
           "Readable Sans should measure Japanese text",
           failureCount);

    genevaFont = LoadMacClassicFont(kFontIDGeneva, 14);
    Expect(genevaFont != nullptr, "Geneva should still resolve through the legacy loader", failureCount);

#if defined(OBERIN_COMMUNITY_FONTS) && !defined(OBERIN_SYSTEM_GENEVA_PATH)
    const char* expectedFamily = "Noto Sans JP";
#else
    const char* expectedFamily = "Geneva";
#endif
    Expect(std::strcmp(GetClassicInterfaceFontName(), expectedFamily) == 0,
           "Speech menu should name the selected interface font", failureCount);
    const short classicFontIDs[] = {0, 1, kFontIDGeneva};
    for (short fontID : classicFontIDs)
    {
        TTF_Font* classicFont = LoadMacClassicFont(fontID, 10);
        const char* family = classicFont ? TTF_GetFontFamilyName(classicFont) : nullptr;
        Expect(family && std::strcmp(family, expectedFamily) == 0,
               "Menus and game labels should resolve the expected interface family", failureCount);
        if (classicFont)
        {
            int narrow = 0, wide = 0, height = 0;
            Expect(TTF_GetStringSize(classicFont, "iiii", 0, &narrow, &height) &&
                   TTF_GetStringSize(classicFont, "WWWW", 0, &wide, &height) && wide > narrow,
                   "Classic interface text must be proportional", failureCount);
            // The inventory panel is 238 points wide. Names start at x=48.
            int labelWidth = 0;
            Expect(TTF_GetStringSize(classicFont, "Marali Moss Robe of Protection (+0)", 0,
                                     &labelWidth, &height) && labelWidth > 0 && labelWidth <= 238 - 48,
                   "A long inventory name and its suffix must fit the row", failureCount);
            TTF_CloseFont(classicFont);
        }
    }

    TTF_CloseFont(readableFont);
    if (genevaFont != nullptr)
    {
        TTF_CloseFont(genevaFont);
    }
}

void RunStyledTextContract(int* failureCount)
{
    CGrafPtr previousPort = nullptr;
    GDHandle previousDevice = nullptr;
    GetGWorld(&previousPort, &previousDevice);
    Rect bounds;
    SetRect(&bounds, 0, 0, 256, 40);
    GWorldPtr port = nullptr;
    if (!Expect(NewGWorld(&port, 32, &bounds, nullptr, nullptr, 0) == noErr && port,
                "NewGWorld failed for the text metrics test", failureCount))
        return;

    SetGWorld(port, nullptr);
    TextFont(kFontIDGeneva);
    TextSize(16);
    TextFace(bold);
    Str255 label;
    CToPascal("Local Server", label);
    // Measure before any drawing to exercise the cold style cache.
    const short width = StringWidth(label);
    MoveTo(0, 24);
    DrawString(label);
    Point pen{};
    GetPenPosition(&pen);
    Expect(width > 0 && width == pen.h && width == StringWidth(label),
           "Measuring bold text must match its first draw and later measurements", failureCount);
    SetGWorld(previousPort, previousDevice);
    DisposeGWorld(port);
}

void RunDialogContracts(int* failureCount)
{
    short fallbackHit = -1;
    ModalDialog(NULL, &fallbackHit);
    Expect(fallbackHit == 1, "ModalDialog should resolve to item 1 when no dialog is active", failureCount);

    // Native path validates StandardAlert + ModalDialog lifecycle with a filter
    // that resolves immediately, avoiding nested-loop hangs in automated runs.
    AlertStdAlertParamRec alertParams;
    std::memset(&alertParams, 0, sizeof(alertParams));
    alertParams.defaultButton = 1;
    alertParams.cancelButton = 2;
    alertParams.filterProc = RuntimeDialogImmediateFilter;

    Str255 alertText;
    Str255 informativeText;
    CToPascal("Runtime contracts alert", alertText);
    CToPascal("Immediate filter resolution", informativeText);

    short itemHit = 0;
    QueueWakeEvent();
    const OSStatus alertResult = StandardAlert(
        kAlertNoteAlert,
        alertText,
        informativeText,
        &alertParams,
        &itemHit);
    Expect(alertResult == noErr, "StandardAlert should succeed in runtime contracts", failureCount);
    Expect(itemHit == 1, "StandardAlert should resolve default button via immediate filter", failureCount);
}

void RunPixPatContracts(int* failureCount)
{
    CGrafPtr savedPort = NULL;
    GDHandle savedDevice = NULL;
    GetGWorld(&savedPort, &savedDevice);

    Rect portRect;
    SetRect(&portRect, 0, 0, 16, 16);

    GWorldPtr offscreenPort = NULL;
    const OSErr newWorldErr = NewGWorld(&offscreenPort, 32, &portRect, NULL, NULL, 0);
    if (!Expect(newWorldErr == noErr && offscreenPort != NULL, "NewGWorld failed for pixpat contract", failureCount))
    {
        SetGWorld(savedPort, savedDevice);
        return;
    }

    SetGWorld(offscreenPort, NULL);

    const RGBColor white = {65535, 65535, 65535};
    const RGBColor black = {0, 0, 0};
    RGBForeColor(&white);
    PaintRect(&portRect);
    RGBForeColor(&black);

    PixPatHandle pixPat = GetPixPat(0);
    if (Expect(pixPat != NULL, "GetPixPat returned NULL", failureCount))
    {
        Rect fillRect;
        SetRect(&fillRect, 2, 2, 10, 10);
        FillCRect(&fillRect, pixPat);

        int width = 0;
        int height = 0;
        int rowBytes = 0;
        UInt32* pixels = static_cast<UInt32*>(GetCurrentPortPixelBuffer(&width, &height, &rowBytes));
        if (Expect(pixels != NULL, "GetCurrentPortPixelBuffer returned NULL after FillCRect", failureCount) &&
            Expect(width >= 16 && height >= 16, "Unexpected offscreen port dimensions for pixpat contract", failureCount))
        {
            const int pitchPixels = rowBytes / 4;
            const UInt32 insidePixel = pixels[3 * pitchPixels + 3];
            const UInt32 outsidePixel = pixels[0];
            Expect(insidePixel == 0xFF000000u, "FillCRect should paint black foreground for solid pattern", failureCount);
            Expect(outsidePixel == 0xFFFFFFFFu, "FillCRect should preserve white background outside fill rect", failureCount);
        }

        DisposePixPat(pixPat);
    }

    SetGWorld(savedPort, savedDevice);
    DisposeGWorld(offscreenPort);
}

void RunCursorContracts(int* failureCount)
{
    const bool resourceForkReady = EnsureRuntimeCursorResourceForkOpen();
    if (!Expect(resourceForkReady,
                "Unable to open General.pxt and OberinClient.rsrc resource forks for cursor contracts",
                failureCount))
    {
        return;
    }

    SetCCursor(NULL);

    const size_t cursorCaseCount = fxsnap_GetRuntimeCursorSnapshotCaseCount();
    Expect(cursorCaseCount > 0, "No cursor snapshot cases are registered", failureCount);

    for (size_t index = 0; index < cursorCaseCount; ++index)
    {
        FxRuntimeCursorSnapshotCase cursorCase{};
        if (!fxsnap_GetRuntimeCursorSnapshotCase(index, &cursorCase))
        {
            Expect(false, "Failed to fetch runtime cursor snapshot case", failureCount);
            continue;
        }

        char message[192];
        std::snprintf(message, sizeof(message), "GetCCursor(%d) returned NULL", static_cast<int>(cursorCase.cursorID));
        CCrsrHandle cursor = GetCCursor(cursorCase.cursorID);
        if (!Expect(cursor != NULL, message, failureCount))
        {
            continue;
        }

        std::snprintf(message,
                      sizeof(message),
                      "GetCCursor(%d) fell back to system cursor",
                      static_cast<int>(cursorCase.cursorID));
        Expect(oberin_CCursorUsesSystemFallback(cursor) == false, message, failureCount);

        SetCCursor(cursor);

        OberinCursorImage decodedImage{};
        const Boolean decodeOk = oberin_LoadCCursorImage(cursorCase.cursorID, &decodedImage);
        std::snprintf(message,
                      sizeof(message),
                      "oberin_LoadCCursorImage(%d) failed",
                      static_cast<int>(cursorCase.cursorID));
        if (Expect(decodeOk == true, message, failureCount))
        {
            std::snprintf(message,
                          sizeof(message),
                          "Cursor %d decoded with invalid dimensions",
                          static_cast<int>(cursorCase.cursorID));
            const bool validDimensions = decodedImage.width > 0 && decodedImage.height > 0;
            Expect(validDimensions, message, failureCount);

            std::snprintf(message,
                          sizeof(message),
                          "Cursor %d decoded with null RGBA pixels",
                          static_cast<int>(cursorCase.cursorID));
            Expect(decodedImage.rgba != nullptr, message, failureCount);

            std::snprintf(message,
                          sizeof(message),
                          "Cursor %d decoded with out-of-bounds hotspot",
                          static_cast<int>(cursorCase.cursorID));
            const bool validHotspot =
                decodedImage.hotX >= 0 && decodedImage.hotX < decodedImage.width &&
                decodedImage.hotY >= 0 && decodedImage.hotY < decodedImage.height;
            Expect(validHotspot, message, failureCount);

            oberin_FreeCursorImage(&decodedImage);
        }
    }

    SetCCursor(NULL);
}

void RunInputContracts(int* failureCount)
{
    Point startPoint;
    startPoint.h = 12;
    startPoint.v = 24;
    Expect(WaitMouseMoved(startPoint) == false,
           "WaitMouseMoved should return false when button is not held",
           failureCount);
}
} // namespace

extern "C" int fxsnap_RunRuntimeCompatibilityContracts(void)
{
    printf("[fx-runtime-contracts] starting\n");

    EnsureRuntimeSubsystemsInitialized();

    int failureCount = 0;
    printf("[fx-runtime-contracts] case=menu begin\n");
    RunMenuContracts(&failureCount);
    printf("[fx-runtime-contracts] case=speech-font begin\n");
    RunSpeechFontContracts(&failureCount);
    RunStyledTextContract(&failureCount);
    printf("[fx-runtime-contracts] case=dialog begin\n");
    RunDialogContracts(&failureCount);
    printf("[fx-runtime-contracts] case=pixpat begin\n");
    RunPixPatContracts(&failureCount);
    printf("[fx-runtime-contracts] case=cursor begin\n");
    RunCursorContracts(&failureCount);
    printf("[fx-runtime-contracts] case=input begin\n");
    RunInputContracts(&failureCount);

    if (failureCount > 0)
    {
        printf("[fx-runtime-contracts] FAILED with %d assertion(s)\n", failureCount);
        return 1;
    }

    printf("[fx-runtime-contracts] passed\n");
    return 0;
}
