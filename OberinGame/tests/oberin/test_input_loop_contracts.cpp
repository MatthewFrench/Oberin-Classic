#include <filesystem>
#include <fstream>
#include <iterator>
#include <regex>
#include <set>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

namespace fs = std::filesystem;

namespace
{
enum class ParseState
{
    kCode,
    kLineComment,
    kBlockComment,
    kStringLiteral,
    kCharLiteral
};

std::string ReadTextFile(const fs::path& path)
{
    std::ifstream input(path, std::ios::binary);
    REQUIRE(input.is_open());

    return std::string((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
}

std::string ExtractFunctionBody(const std::string& sourceText, const std::string& signature)
{
    const size_t signaturePos = sourceText.find(signature);
    REQUIRE(signaturePos != std::string::npos);

    const size_t bodyStart = sourceText.find('{', signaturePos);
    REQUIRE(bodyStart != std::string::npos);

    ParseState state = ParseState::kCode;
    bool escaped = false;
    int braceDepth = 0;

    for (size_t i = bodyStart; i < sourceText.size(); i++)
    {
        const char ch = sourceText[i];
        const char nextCh = (i + 1 < sourceText.size()) ? sourceText[i + 1] : '\0';

        switch (state)
        {
        case ParseState::kCode:
            if (ch == '/' && nextCh == '/')
            {
                state = ParseState::kLineComment;
                i++;
                continue;
            }

            if (ch == '/' && nextCh == '*')
            {
                state = ParseState::kBlockComment;
                i++;
                continue;
            }

            if (ch == '"')
            {
                state = ParseState::kStringLiteral;
                escaped = false;
                continue;
            }

            if (ch == '\'')
            {
                state = ParseState::kCharLiteral;
                escaped = false;
                continue;
            }

            if (ch == '{')
            {
                braceDepth++;
                continue;
            }

            if (ch == '}')
            {
                braceDepth--;
                if (braceDepth == 0)
                {
                    return sourceText.substr(bodyStart + 1, i - bodyStart - 1);
                }
            }
            break;

        case ParseState::kLineComment:
            if (ch == '\n')
            {
                state = ParseState::kCode;
            }
            break;

        case ParseState::kBlockComment:
            if (ch == '*' && nextCh == '/')
            {
                state = ParseState::kCode;
                i++;
            }
            break;

        case ParseState::kStringLiteral:
            if (escaped)
            {
                escaped = false;
                continue;
            }

            if (ch == '\\')
            {
                escaped = true;
                continue;
            }

            if (ch == '"')
            {
                state = ParseState::kCode;
            }
            break;

        case ParseState::kCharLiteral:
            if (escaped)
            {
                escaped = false;
                continue;
            }

            if (ch == '\\')
            {
                escaped = true;
                continue;
            }

            if (ch == '\'')
            {
                state = ParseState::kCode;
            }
            break;
        }
    }

    FAIL("Failed to extract function body for signature: " << signature);
    return std::string();
}

bool ContainsBlockingHoldLoop(const std::string& functionBody)
{
    static const std::regex kBlockingHoldLoopPattern(R"(while\s*\(\s*tb_IsButtonDown\s*\(\s*\)\s*\))");
    return std::regex_search(functionBody, kBlockingHoldLoopPattern);
}

bool ContainsAnyWhileLoop(const std::string& functionBody)
{
    static const std::regex kAnyWhileLoopPattern(R"(while\s*\()");
    return std::regex_search(functionBody, kAnyWhileLoopPattern);
}

std::set<int> ExtractCursorResourceIDsFromJson(const std::string& jsonText)
{
    const size_t cursorSectionPos = jsonText.find("\"crsr\"");
    REQUIRE(cursorSectionPos != std::string::npos);

    const size_t sectionStart = jsonText.find('{', cursorSectionPos);
    REQUIRE(sectionStart != std::string::npos);

    int depth = 0;
    size_t sectionEnd = std::string::npos;
    for (size_t i = sectionStart; i < jsonText.size(); ++i)
    {
        const char ch = jsonText[i];
        if (ch == '{')
        {
            depth++;
        }
        else if (ch == '}')
        {
            depth--;
            if (depth == 0)
            {
                sectionEnd = i;
                break;
            }
        }
    }
    REQUIRE(sectionEnd != std::string::npos);

    const std::string sectionText = jsonText.substr(sectionStart + 1, sectionEnd - sectionStart - 1);
    static const std::regex kNumericObjectKeyPattern("\"([0-9]+)\"\\s*:");
    std::set<int> ids;
    for (std::sregex_iterator it(sectionText.begin(), sectionText.end(), kNumericObjectKeyPattern);
         it != std::sregex_iterator();
         ++it)
    {
        ids.insert(std::stoi((*it)[1].str()));
    }
    return ids;
}
} // namespace

TEST_CASE("Input handlers remain non-blocking and never spin on held mouse state", "[oberin][input][contracts]")
{
    const fs::path sourceRoot = fs::path(OBERIN_SOURCE_DIR) / "src";
    const std::string commonText = ReadTextFile(sourceRoot / "Common.c");
    const std::string graphicsText = ReadTextFile(sourceRoot / "Graphics.c");
    const std::string splashText = ReadTextFile(sourceRoot / "Splash.c");

    const std::vector<std::pair<std::string, std::string>> inputHandlers = {
        { "Common.c", ExtractFunctionBody(commonText, "TBoolean DoButton(TPoint pt, TRect r, int active, int pressed, TBoolean reversed, TBoolean sticky, int theButton)") },
        { "Common.c", ExtractFunctionBody(commonText, "TBoolean DoFloaterButton(TBitmap bmp, TPoint pt, TRect r, int active, int pressed, TBoolean reversed, TBoolean sticky, int theButton, TBoolean use)") },
        { "Common.c", ExtractFunctionBody(commonText, "void MouseDownEventSkillsWindow(TPoint pt)") },
        { "Graphics.c", ExtractFunctionBody(graphicsText, "TBoolean gr_CheckMouseOnUpButton(TPoint pt)") },
        { "Graphics.c", ExtractFunctionBody(graphicsText, "TBoolean gr_CheckMouseOnDownButton(TPoint pt)") },
        { "Graphics.c", ExtractFunctionBody(graphicsText, "TBoolean gr_DragThumb(TPoint pt)") },
        { "Graphics.c", ExtractFunctionBody(graphicsText, "TBoolean gr_CheckMouseOnPageUpButton(TPoint pt)") },
        { "Graphics.c", ExtractFunctionBody(graphicsText, "TBoolean gr_CheckMouseOnPageDownButton(TPoint pt)") },
        { "Splash.c", ExtractFunctionBody(splashText, "void sp_SplashMouseDownEvent(int theWindow, TPoint pt)") }
    };

    for (const auto& handler : inputHandlers)
    {
        CAPTURE(handler.first);
        CHECK_FALSE(ContainsBlockingHoldLoop(handler.second));
        CHECK_FALSE(ContainsAnyWhileLoop(handler.second));
        CHECK(handler.second.find("NullEvent(") == std::string::npos);
    }
}

TEST_CASE("Server quit paths stop runtime background services before process exit", "[oberin][input][contracts]")
{
    const fs::path sourceRoot = fs::path(OBERIN_SOURCE_DIR) / "src";
    const std::string shellText = ReadTextFile(sourceRoot / "Shell.c");
    const std::string mainBody = ExtractFunctionBody(shellText, "int main(int argc, char **argv)");

    REQUIRE(shellText.find("static void sh_StopServerRuntimeServices(void)") != std::string::npos);

    const size_t quitCatchPos = mainBody.find("catch (const Pomme::QuitRequest&)");
    REQUIRE(quitCatchPos != std::string::npos);
    CHECK(mainBody.find("sh_StopServerRuntimeServices();", quitCatchPos) != std::string::npos);

    const size_t stdExceptionCatchPos = mainBody.find("catch (const std::exception& e)");
    REQUIRE(stdExceptionCatchPos != std::string::npos);
    CHECK(mainBody.find("sh_StopServerRuntimeServices();", stdExceptionCatchPos) != std::string::npos);

    CHECK(mainBody.find("fi_SaveAllContainers();") != std::string::npos);
    CHECK(mainBody.find("sh_StopServerRuntimeServices();") != std::string::npos);
}

TEST_CASE("Creature click-region layout reuses shared body planner logic", "[oberin][input][contracts]")
{
    const fs::path sourceRoot = fs::path(OBERIN_SOURCE_DIR) / "src";
    const std::string graphicsText = ReadTextFile(sourceRoot / "Graphics.c");
    const std::string clickBody = ExtractFunctionBody(graphicsText, "TBoolean gr_ClickedOnCreatureRegion(TPoint pt, int i)");

    REQUIRE(clickBody.find("BuildCreatureBodyPlanForScreenIndex(") != std::string::npos);
    CHECK(clickBody.find("tb_OffsetRect(&d, -95, -78);") == std::string::npos);
    CHECK(clickBody.find("tb_OffsetRect(&d, -63, -80);") == std::string::npos);
    CHECK(clickBody.find("tb_OffsetRect(&d, -48, -80);") == std::string::npos);
    CHECK(clickBody.find("else if (creatureDirection[i] == 0)") == std::string::npos);
}

TEST_CASE("NullEvent frame tick includes pointer and chat interaction updates", "[oberin][input][contracts]")
{
    const fs::path sourceRoot = fs::path(OBERIN_SOURCE_DIR) / "src";
    const std::string commonText = ReadTextFile(sourceRoot / "Common.c");
    const std::string nullEventBody = ExtractFunctionBody(commonText, "void NullEvent(void)");

    const size_t pointerUpdatePos = nullEventBody.find("cm_UpdatePointerInteractions();");
    const size_t chatUpdatePos = nullEventBody.find("gr_UpdateChatInteractions();");
    const size_t dragServicePos = nullEventBody.find("DragManager_ServiceFrame();");

    REQUIRE(pointerUpdatePos != std::string::npos);
    REQUIRE(chatUpdatePos != std::string::npos);
    REQUIRE(dragServicePos != std::string::npos);
    CHECK(pointerUpdatePos < chatUpdatePos);
    CHECK(chatUpdatePos < dragServicePos);
    CHECK(nullEventBody.find("cm_ServiceHeldInputLoop(") == std::string::npos);
}

TEST_CASE("CheckKeys enforces neutral cursor over UI-captured surfaces without suppressing gameplay hover", "[oberin][input][contracts]")
{
    const fs::path sourceRoot = fs::path(OBERIN_SOURCE_DIR) / "src";
    const std::string commonText = ReadTextFile(sourceRoot / "Common.c");
    const std::string checkKeysBody = ExtractFunctionBody(commonText, "void CheckKeys(TBoolean mouseEvent, int keyCode)");

    static const std::regex kSuspendedBranchPattern(
        R"(if\s*\(\s*applicationSuspended\s*\)\s*\{\s*[\s\S]*?tb_SetCursor\s*\(\s*kPointerCursor\s*\)\s*;\s*[\s\S]*?return\s*;\s*\})");
    static const std::regex kUiCapturedBranchPattern(
        R"(if\s*\(\s*UI_IsMouseCaptured\s*\(\s*\)\s*\)\s*\{\s*[\s\S]*?tb_SetCursor\s*\(\s*kPointerCursor\s*\)\s*;\s*[\s\S]*?return\s*;\s*\})");

    REQUIRE(std::regex_search(checkKeysBody, kSuspendedBranchPattern));
    REQUIRE(std::regex_search(checkKeysBody, kUiCapturedBranchPattern));
    CHECK(checkKeysBody.find("reason=outside-main-content") == std::string::npos);

    // Legacy conditional cursor normalization allowed gameplay cursors to persist over
    // non-play-area surfaces while Control/target mode was active.
    CHECK(checkKeysBody.find("if (!tb_IsKeyDown(ControlKey) && targetMode == kNoTarget)") == std::string::npos);

    // Ensure gameplay cursor selection logic still exists when pointer returns to play area.
    REQUIRE(checkKeysBody.find("tb_SetCursor(kCursorTargetSelect);") != std::string::npos);
    REQUIRE(checkKeysBody.find("tb_SetCursor(kCursorForcedMove);") != std::string::npos);
    REQUIRE(checkKeysBody.find("tb_SetCursor(GetCursorForDirection(dir));") != std::string::npos);
}

TEST_CASE("Server metrics panel surfaces the running build version", "[oberin][input][contracts]")
{
    const fs::path sourceRoot = fs::path(OBERIN_SOURCE_DIR) / "src";
    const std::string graphicsText = ReadTextFile(sourceRoot / "Graphics.c");
    const std::string serverMainBody = ExtractFunctionBody(graphicsText, "void gr_ShowServerStats(void)");

    REQUIRE(serverMainBody.find("\"Version\"") != std::string::npos);
    REQUIRE(serverMainBody.find("kBuildVersion") != std::string::npos);
    REQUIRE(serverMainBody.find("GetWindowBounds(win[tbWindow - 5000], kWindowContentRgn, &contentBounds);") != std::string::npos);
    REQUIRE(serverMainBody.find("versionBaseline = (contentBounds.bottom - contentBounds.top) - versionBaselinePadding;") != std::string::npos);
}

TEST_CASE("tb_GetClientRect returns real port bounds instead of stubbed output", "[oberin][input][contracts]")
{
    const fs::path sourceRoot = fs::path(OBERIN_SOURCE_DIR) / "src";
    const std::string toolboxText = ReadTextFile(sourceRoot / "Toolbox.c");
    const std::string clientRectBody = ExtractFunctionBody(toolboxText, "void tb_GetClientRect(TWindow theWindow, TRect *crect)");

    REQUIRE(clientRectBody.find("GetPortBounds((CGrafPtr)win[theWindow - 5000], crect);") != std::string::npos);
    CHECK(clientRectBody.find("//*crect= win[theWindow-5000]->portRect;") == std::string::npos);
}

TEST_CASE("Queued shortcut keys keep their own modifier snapshot", "[oberin][input][contracts]")
{
    const fs::path sourceRoot = fs::path(OBERIN_SOURCE_DIR) / "src";
    const auto body = ExtractFunctionBody(ReadTextFile(sourceRoot / "MissingFunctionality.c"),
                                          "Boolean WaitNextEvent(short eventMask,");
    const auto keyMods = body.find("sdlEvent.key.mod");
    REQUIRE(keyMods != std::string::npos);
    const auto clear = body.find("theEvent->modifiers = 0;", keyMods);
    REQUIRE(clear != std::string::npos);
    const auto setCommand = body.find("theEvent->modifiers |= cmdKey", clear);
    REQUIRE(setCommand != std::string::npos);
    const auto defer = body.find("ShouldDeferPrintableKeycodeToTextInput(sdlEvent.key.key, mods)");
    REQUIRE(defer != std::string::npos);
    CHECK(setCommand < defer);
}

TEST_CASE("WaitMouseMoved is snapshot-based and non-blocking", "[oberin][input][contracts]")
{
    const fs::path sourceRoot = fs::path(OBERIN_SOURCE_DIR) / "src";
    const std::string missingFunctionalityText = ReadTextFile(sourceRoot / "MissingFunctionality.c");
    const std::string waitMouseMovedBody = ExtractFunctionBody(missingFunctionalityText, "bool WaitMouseMoved(TPoint startPt)");

    CHECK_FALSE(ContainsAnyWhileLoop(waitMouseMovedBody));
    CHECK(waitMouseMovedBody.find("StillDown(") == std::string::npos);
    REQUIRE(waitMouseMovedBody.find("Button()") != std::string::npos);
    REQUIRE(waitMouseMovedBody.find("GetMouse(") != std::string::npos);
    REQUIRE(waitMouseMovedBody.find("return false;") != std::string::npos);
}

TEST_CASE("Splash and chat interactions are serviced from per-frame update hooks", "[oberin][input][contracts]")
{
    const fs::path sourceRoot = fs::path(OBERIN_SOURCE_DIR) / "src";
    const std::string graphicsText = ReadTextFile(sourceRoot / "Graphics.c");
    const std::string splashText = ReadTextFile(sourceRoot / "Splash.c");

    const std::string chatUpdaterBody = ExtractFunctionBody(graphicsText, "void gr_UpdateChatInteractions(void)");
    const std::string splashNullEventBody = ExtractFunctionBody(splashText, "void sp_SplashNullEvent(void)");
    const std::string splashButtonUpdateBody = ExtractFunctionBody(splashText, "static void sp_UpdateSplashButtonInteraction(void)");
    const std::string splashDrawBody = ExtractFunctionBody(splashText, "void sp_DrawSplash(void)");

    REQUIRE(chatUpdaterBody.find("if (!tb_IsButtonDown())") != std::string::npos);
    REQUIRE(chatUpdaterBody.find("gr_ResetChatInteraction();") != std::string::npos);
    CHECK_FALSE(ContainsAnyWhileLoop(chatUpdaterBody));

    REQUIRE(splashNullEventBody.find("sp_UpdateSplashButtonInteraction();") != std::string::npos);
    REQUIRE(splashButtonUpdateBody.find("if (!gSpSplashButtonState.releasePending)") != std::string::npos);
    REQUIRE(splashButtonUpdateBody.find("inside ? pressedPicture : idlePicture") != std::string::npos);
    REQUIRE(splashDrawBody.find("sp_DrawSplashButtonVisualSnapshot();") != std::string::npos);
}

TEST_CASE("Splash button hold-hit testing samples local coordinates from the logon window", "[oberin][input][contracts]")
{
    const fs::path sourceRoot = fs::path(OBERIN_SOURCE_DIR) / "src";
    const std::string splashText = ReadTextFile(sourceRoot / "Splash.c");

    const size_t drawSnapshotDefinitionPos = splashText.rfind("static void sp_DrawSplashButtonVisualSnapshot(void)");
    REQUIRE(drawSnapshotDefinitionPos != std::string::npos);
    const std::string drawSnapshotTail = splashText.substr(drawSnapshotDefinitionPos);
    const std::string updateInteractionBody =
        ExtractFunctionBody(splashText, "static void sp_UpdateSplashButtonInteraction(void)");

    REQUIRE(drawSnapshotTail.find("tb_GetLocalMousePosition(tbLogOnWindow, &mpt);") != std::string::npos);
    REQUIRE(drawSnapshotTail.find("inside = tb_PointInRect(mpt, &buttonRect);") != std::string::npos);
    CHECK(drawSnapshotTail.find("tb_GetMousePosition(&mpt);") == std::string::npos);

    REQUIRE(updateInteractionBody.find("tb_GetLocalMousePosition(tbLogOnWindow, &mpt);") != std::string::npos);
    REQUIRE(updateInteractionBody.find("sampledInside = tb_PointInRect(mpt, &buttonRect);") != std::string::npos);
    REQUIRE(updateInteractionBody.find("buttonDown = tb_IsButtonDown();") != std::string::npos);
    REQUIRE(updateInteractionBody.find("inside = sampledInside;") != std::string::npos);
    REQUIRE(updateInteractionBody.find("gSpSplashButtonState.releaseInside = sampledInside;") != std::string::npos);
    CHECK(updateInteractionBody.find("tb_GetMousePosition(&mpt);") == std::string::npos);
}

TEST_CASE("FindWindow does not emit inGrow until resize tracking is implemented", "[oberin][input][contracts]")
{
    const fs::path sourceRoot = fs::path(OBERIN_SOURCE_DIR) / "src";
    const std::string missingFunctionalityText = ReadTextFile(sourceRoot / "MissingFunctionality.c");
    const std::string findWindowBody = ExtractFunctionBody(missingFunctionalityText, "short FindWindow(Point thePoint, WindowPtr *window)");

    CHECK(findWindowBody.find("return inGrow;") == std::string::npos);
    REQUIRE(findWindowBody.find("return inContent;") != std::string::npos);
}

TEST_CASE("Network host startup and message pump remain non-blocking", "[oberin][input][contracts]")
{
    const fs::path sourceRoot = fs::path(OBERIN_SOURCE_DIR) / "src";
    const std::string networkText = ReadTextFile(sourceRoot / "Network.c");

    const std::string doHostBody = ExtractFunctionBody(networkText, "OSStatus nw_DoHost(void)");
    CHECK(doHostBody.find("while (!hostRunning") == std::string::npos);
    CHECK(doHostBody.find("nw_GetMessages();") == std::string::npos);
    REQUIRE(doHostBody.find("nw_BeginHostStartupState();") != std::string::npos);

    const std::string getMessagesBody = ExtractFunctionBody(networkText, "void nw_GetMessages(void)");
    CHECK(getMessagesBody.find("TickCount() < timeExceeded") == std::string::npos);
    CHECK(getMessagesBody.find("while (!hostRunning") == std::string::npos);
    REQUIRE(getMessagesBody.find("kNetworkMessagePumpBudgetTicks") != std::string::npos);
    CHECK(getMessagesBody.find("kNetworkMessagePumpMaxMessagesPerPass") == std::string::npos);
    REQUIRE(getMessagesBody.find("nw_ServiceDeferredPlayerMessages") != std::string::npos);
    REQUIRE(getMessagesBody.find("nw_EnqueueDeferredPlayerMessage") != std::string::npos);
    REQUIRE(networkText.find("nwth_ComputePerPlayerSliceBudgetUs") != std::string::npos);
    REQUIRE(networkText.find("nwth_RecordOverflowStrikeAndShouldKick") != std::string::npos);
    REQUIRE(networkText.find("nwth_QueueHasFatalAge") != std::string::npos);
    REQUIRE(networkText.find("nwth_ShouldDeferIncomingMessage") != std::string::npos);
    REQUIRE(networkText.find("nwth_UpdateOverloadMode") != std::string::npos);
}

TEST_CASE("Drag manager APIs are implemented with non-blocking session startup", "[oberin][input][contracts]")
{
    const fs::path sourceRoot = fs::path(OBERIN_SOURCE_DIR) / "src";
    const std::string missingFunctionalityText = ReadTextFile(sourceRoot / "MissingFunctionality.c");

    const std::string trackDragBody =
        ExtractFunctionBody(missingFunctionalityText, "OSErr TrackDrag(DragRef theDrag, const EventRecord *theEvent, RgnHandle limitRect)");
    const std::string installTrackingBody =
        ExtractFunctionBody(missingFunctionalityText, "OSErr InstallTrackingHandler(DragTrackingHandlerUPP trackingHandler, WindowPtr window, void *handlerRefCon)");
    const std::string installReceiveBody =
        ExtractFunctionBody(missingFunctionalityText, "OSErr InstallReceiveHandler(DragReceiveHandlerUPP receiveHandler, WindowPtr window, void *handlerRefCon)");

    CHECK_FALSE(ContainsAnyWhileLoop(trackDragBody));
    CHECK(trackDragBody.find("gDragSession.active = true;") != std::string::npos);
    CHECK(trackDragBody.find("DragManager_UpdateTrackingAtPoint(") != std::string::npos);
    CHECK(missingFunctionalityText.find("STUB: TrackDrag called") == std::string::npos);
    CHECK(missingFunctionalityText.find("STUB: NewDrag called") == std::string::npos);

    CHECK(installTrackingBody.find("windowMap[windowIndex].dragTrackingHandler = trackingHandler;") != std::string::npos);
    CHECK(installReceiveBody.find("windowMap[windowIndex].dragReceiveHandler = receiveHandler;") != std::string::npos);
}

TEST_CASE("Drag callback ABI and mouse-down lifetime are stable for deferred drag", "[oberin][input][contracts]")
{
    const fs::path sourceRoot = fs::path(OBERIN_SOURCE_DIR) / "src";
    const std::string missingFunctionalityHeaderText = ReadTextFile(sourceRoot / "MissingFunctionality.h");
    const std::string shellText = ReadTextFile(sourceRoot / "Shell.c");

    CHECK(missingFunctionalityHeaderText.find("DragReference theDrag,\n    DragTrackingMessage message") == std::string::npos);
    CHECK(missingFunctionalityHeaderText.find("DragTrackingMessage message,\n    WindowRef theWindow,\n    void *handlerRefCon,\n    DragReference theDrag") != std::string::npos);

    CHECK(shellText.find("(DragTrackingHandlerProcPtr)dragTrackingHandler") == std::string::npos);
    CHECK(shellText.find("gMouseDownRef = theEvent;") == std::string::npos);
    CHECK(shellText.find("gMouseDownEventSnapshot = *theEvent;") != std::string::npos);
}

TEST_CASE("Offline mouse-down routing only dispatches splash handlers for the logon window", "[oberin][input][contracts]")
{
    const fs::path sourceRoot = fs::path(OBERIN_SOURCE_DIR) / "src";
    const std::string commonText = ReadTextFile(sourceRoot / "Common.c");
    const std::string mouseDownBody = ExtractFunctionBody(commonText, "void MouseDownEvent(int theWindow, TPoint pt)");

    REQUIRE(mouseDownBody.find("if (onLine == false)") != std::string::npos);
    REQUIRE(mouseDownBody.find("if (theWindow == tbLogOnWindow)") != std::string::npos);
    REQUIRE(mouseDownBody.find("sp_SplashMouseDownEvent(theWindow, pt);") != std::string::npos);

    static const std::regex kUnscopedSplashDispatch(
        R"(if\s*\(\s*onLine\s*==\s*false\s*\)\s*\{\s*sp_SplashMouseDownEvent\s*\(\s*theWindow\s*,\s*pt\s*\)\s*;\s*return\s*;)");
    CHECK_FALSE(std::regex_search(mouseDownBody, kUnscopedSplashDispatch));
}

TEST_CASE("Disconnect handling keeps an async modal dialog window across login and gameplay rendering", "[oberin][input][contracts]")
{
    const fs::path sourceRoot = fs::path(OBERIN_SOURCE_DIR) / "src";
    const std::string shellText = ReadTextFile(sourceRoot / "Shell.c");
    const std::string commonText = ReadTextFile(sourceRoot / "Common.c");
    const std::string splashText = ReadTextFile(sourceRoot / "Splash.c");

    const std::string endSessionBody = ExtractFunctionBody(shellText, "void sh_EndSession(void)");
    const std::string mouseDownBody = ExtractFunctionBody(shellText, "void DoMouseDown(EventRecord *theEvent)");
    const std::string doKeyBody = ExtractFunctionBody(shellText, "void DoKey(EventRecord *theEvent, TBoolean repeatKey)");
    const std::string showDialogBody = ExtractFunctionBody(shellText, "void sh_ShowMainWindowDialog(const char *title, const char *message, const char *buttonText)");
    const std::string createDialogWindowBody = ExtractFunctionBody(shellText, "static TBoolean sh_CreateMainWindowDialogWindow(void)");
    const std::string mainLoopBody = ExtractFunctionBody(shellText, "void MainLoop()");

    REQUIRE(endSessionBody.find("const char *dialogTitle = \"Disconnected\";") != std::string::npos);
    REQUIRE(endSessionBody.find("const char *dialogMessage = \"You were disconnected from the server.\";") != std::string::npos);
    REQUIRE(endSessionBody.find("if (gNextEndSessionDialogMessage[0] != '\\0')") != std::string::npos);
    REQUIRE(endSessionBody.find("sh_ShowMainWindowDialog(dialogTitle,") != std::string::npos);
    REQUIRE(endSessionBody.find("ShowWindow(logonWindow);") != std::string::npos);
    REQUIRE(endSessionBody.find("SelectDocumentWindowWithoutRaise(logonWindow);") != std::string::npos);
    CHECK(endSessionBody.find("SelectWindow(logonWindow);") == std::string::npos);
    REQUIRE(endSessionBody.find("sp_InitSplash();") != std::string::npos);
    CHECK(endSessionBody.find("sh_DrawMainWindowDialogForWindow(tbLogOnWindow);") == std::string::npos);
    CHECK(endSessionBody.find("tb_AlertMessage(") == std::string::npos);

    REQUIRE(mouseDownBody.find("sh_HandleMainWindowDialogMouseDown(windowPart, wp, &globalPt)") != std::string::npos);
    REQUIRE(doKeyBody.find("if (sh_HandleMainWindowDialogKeyDown(charPressed, keyPressed))") != std::string::npos);
    REQUIRE(mainLoopBody.find("if (sh_IsMainWindowDialogWindowPtr((WindowPtr)theEvent.message))") != std::string::npos);
    REQUIRE(mainLoopBody.find("sh_DrawMainWindowDialogWindow();") != std::string::npos);

    const std::string dialogLayoutBody =
        ExtractFunctionBody(shellText, "static TBoolean sh_ComputeMainWindowDialogLayout(sh_MainWindowDialogLayout *layout)");
    REQUIRE(dialogLayoutBody.find("tb_SetRect(&layout->frameRect, 0, 0, frameWidth, frameHeight);") != std::string::npos);
    REQUIRE(dialogLayoutBody.find("tb_SetRect(&layout->buttonRect, buttonLeft, buttonTop, buttonLeft + buttonWidth, buttonTop + 20);") != std::string::npos);

    const std::string dialogMouseDownBody =
        ExtractFunctionBody(shellText, "static TBoolean sh_HandleMainWindowDialogMouseDown(int windowPart, WindowPtr wp, const Point *globalPoint)");
    REQUIRE(dialogMouseDownBody.find("if (gMainWindowDialogWindow == NULL)") != std::string::npos);
    REQUIRE(dialogMouseDownBody.find("return false;") != std::string::npos);
    CHECK(dialogMouseDownBody.find("tb_PointInRect(localPoint, &layout.buttonRect)") == std::string::npos);

    REQUIRE(createDialogWindowBody.find("CreateNewWindow(kFloatingWindowClass,") != std::string::npos);
    REQUIRE(createDialogWindowBody.find("kWindowNoAttributes,") != std::string::npos);
    REQUIRE(showDialogBody.find("ShowWindow(gMainWindowDialogWindow);") != std::string::npos);
    REQUIRE(showDialogBody.find("SelectWindow(gMainWindowDialogWindow);") != std::string::npos);

    const std::string nullEventBody = ExtractFunctionBody(commonText, "void NullEvent(void)");
    REQUIRE(nullEventBody.find("sp_SplashNullEvent();") != std::string::npos);
    CHECK(nullEventBody.find("sh_RenderDisconnectOverlayFrame()") == std::string::npos);

    const std::string splashDrawBody = ExtractFunctionBody(splashText, "void sp_DrawSplash(void)");
    REQUIRE(splashDrawBody.find("sh_DrawMainWindowDialogForWindow(tbLogOnWindow);") != std::string::npos);
}

TEST_CASE("Native main loop keeps server yielding while client stays non-blocking", "[oberin][input][contracts]")
{
    const fs::path sourceRoot = fs::path(OBERIN_SOURCE_DIR) / "src";
    const std::string shellText = ReadTextFile(sourceRoot / "Shell.c");
    const std::string mainLoopBody = ExtractFunctionBody(shellText, "void MainLoop()");

    static const std::regex kServerSleepBranch(
        R"(#ifdef\s+_SERVERONLY\s+static\s+long\s+sleepTime\s*=\s*1L\s*;\s+#else\s+static\s+long\s+sleepTime\s*=\s*0L\s*;\s+#endif)");

    REQUIRE(std::regex_search(mainLoopBody, kServerSleepBranch));
    REQUIRE(mainLoopBody.find("WaitNextEvent(everyEvent, &theEvent, (unsigned int)sleepTime, NULL)") != std::string::npos);
}

TEST_CASE("Picture cache keeps clone-on-return semantics while releasing cache-miss seed handles", "[oberin][input][contracts]")
{
    const fs::path sourceRoot = fs::path(OBERIN_SOURCE_DIR) / "src";
    const std::string missingFunctionalityText = ReadTextFile(sourceRoot / "MissingFunctionality.c");
    const std::string shellText = ReadTextFile(sourceRoot / "Shell.c");
    const std::string toolboxText = ReadTextFile(sourceRoot / "Toolbox.c");

    const std::string getPictureCachedBody = ExtractFunctionBody(missingFunctionalityText, "PicHandle GetPictureCached(short PICTresourceID)");
    const std::string splashPictureBody = ExtractFunctionBody(shellText, "void tb_DrawSplashPictureToDialog(void)");
    const std::string drawPictureToBitmapBody =
        ExtractFunctionBody(toolboxText, "void tb_DrawPictureToBitmap(TBitmap dstBitmap, int Picture, int h, int v, TRect *r)");
    const std::string createBitmapBody =
        ExtractFunctionBody(toolboxText, "int tb_CreateBitmap(TRect *r, int Picture, int Depth)");

    REQUIRE(getPictureCachedBody.find("return ClonePicture(entry->cachedHandle);") != std::string::npos);
    REQUIRE(getPictureCachedBody.find("PicHandle clonedForCache = ClonePicture(originalHandle);") != std::string::npos);
    REQUIRE(getPictureCachedBody.find("clonedForCaller = ClonePicture(originalHandle);") != std::string::npos);
    REQUIRE(getPictureCachedBody.find("ReleaseResource((Handle)originalHandle);") != std::string::npos);

    REQUIRE(splashPictureBody.find("PHandle = GetPictureCached(175);") != std::string::npos);
    REQUIRE(splashPictureBody.find("ReleaseResource((Handle)PHandle);") != std::string::npos);

    REQUIRE(drawPictureToBitmapBody.find("PHandle = GetPictureCached(Picture);") != std::string::npos);
    REQUIRE(drawPictureToBitmapBody.find("KillPicture(PHandle);") != std::string::npos);
    REQUIRE(drawPictureToBitmapBody.find("ReleaseResource((Handle)PHandle);") != std::string::npos);

    REQUIRE(createBitmapBody.find("PHandle = GetPictureCached(Picture);") != std::string::npos);
    REQUIRE(createBitmapBody.find("ReleaseResource((Handle)PHandle);") != std::string::npos);
}

TEST_CASE("Login transition stays on splash until first world refresh", "[oberin][input][contracts]")
{
    const fs::path sourceRoot = fs::path(OBERIN_SOURCE_DIR) / "src";
    const std::string splashText = ReadTextFile(sourceRoot / "Splash.c");
    const std::string networkText = ReadTextFile(sourceRoot / "Network.c");

    const std::string initSplashBody = ExtractFunctionBody(splashText, "void sp_InitSplash(void)");

    const std::string attemptConnectBody = ExtractFunctionBody(splashText, "static void sp_AttemptConnect(void)");
    CHECK(attemptConnectBody.find("HideWindow(logonWindow);") == std::string::npos);
    CHECK(attemptConnectBody.find("ShowWindow(Window);") == std::string::npos);

    const std::string refreshBody = ExtractFunctionBody(networkText, "void nw_ParseRefresh(void)");
    REQUIRE(refreshBody.find("HideWindow(logonWindow);") != std::string::npos);
    REQUIRE(refreshBody.find("ShowWindow(Window);") != std::string::npos);
}

TEST_CASE("Login failures surface splash dialog messaging for connect and auth-denied paths", "[oberin][input][contracts]")
{
    const fs::path sourceRoot = fs::path(OBERIN_SOURCE_DIR) / "src";
    const std::string splashText = ReadTextFile(sourceRoot / "Splash.c");
    const std::string networkText = ReadTextFile(sourceRoot / "Network.c");

    const std::string attemptConnectBody = ExtractFunctionBody(splashText, "static void sp_AttemptConnect(void)");
    REQUIRE(attemptConnectBody.find("sh_ShowMainWindowDialog(\"Connection Failed\",") != std::string::npos);
    CHECK(splashText.find("gSplashLoginMessageDialogActive") == std::string::npos);
    CHECK(splashText.find("sp_ComputeLoginMessageDialogLayout(") == std::string::npos);

    const std::string returnToSplashBody =
        ExtractFunctionBody(networkText, "static void nw_ReturnToSplashWithLoginFailureMessage(const char *message)");
    REQUIRE(returnToSplashBody.find("nw_ShutdownNetworking();") != std::string::npos);
    REQUIRE(returnToSplashBody.find("sp_InitSplash();") != std::string::npos);
    REQUIRE(returnToSplashBody.find("ShowWindow(logonWindow);") != std::string::npos);
    REQUIRE(returnToSplashBody.find("sh_ShowMainWindowDialog(\"Login Failed\", displayMessage, \"Okay\");") != std::string::npos);
    CHECK(returnToSplashBody.find("SelectWindow(logonWindow);") == std::string::npos);

    const std::string alertBody = ExtractFunctionBody(networkText, "void nw_GetAlertMessage(NSpMessageHeader *inMessage)");
    REQUIRE(alertBody.find("if (onLine == false)") != std::string::npos);
    REQUIRE(alertBody.find("sh_ShowMainWindowDialog(\"Login Failed\", theMessage->text, \"Okay\");") != std::string::npos);
    REQUIRE(alertBody.find("if (gotFirstRefresh == false)") != std::string::npos);
    REQUIRE(alertBody.find("nw_ReturnToSplashWithLoginFailureMessage(theMessage->text);") != std::string::npos);

    const std::string handleMessageBody = ExtractFunctionBody(networkText, "void nw_DoHandleMessage(NSpMessageHeader *inMessage)");
    REQUIRE(handleMessageBody.find("const size_t joinDeniedHeaderSize = offsetof(NSpJoinDeniedMessage, reason);") != std::string::npos);
    REQUIRE(handleMessageBody.find("if ((size_t)inMessage->messageLen > joinDeniedHeaderSize)") != std::string::npos);
    REQUIRE(handleMessageBody.find("joinDeniedPayloadBytes = (size_t)inMessage->messageLen - joinDeniedHeaderSize;") != std::string::npos);
    REQUIRE(handleMessageBody.find("nw_CopyPascalReasonToCString(theMessage->reason, joinDeniedPayloadBytes, denyReason);") != std::string::npos);
    REQUIRE(handleMessageBody.find("nw_ReturnToSplashWithLoginFailureMessage(") != std::string::npos);
    REQUIRE(handleMessageBody.find("denyReason[0] != '\\0' ? denyReason : \"Login denied by server.\"") != std::string::npos);
    CHECK(handleMessageBody.find("SelectWindow(logonWindow);") == std::string::npos);

    static const std::regex kLeaveOfflineSplashReset(
        R"(case\s+kLeaveMessage:\s*\{[\s\S]*?if\s*\(\s*onLine\s*\|\|\s*attemptingReconnect\s*\)[\s\S]*?else\s*\{[\s\S]*?sp_InitSplash\s*\(\s*\)\s*;)");
    static const std::regex kTerminatedOfflineSplashReset(
        R"(case\s+kNSpGameTerminated:\s*\{[\s\S]*?if\s*\(\s*onLine\s*\|\|\s*attemptingReconnect\s*\)[\s\S]*?else\s*\{[\s\S]*?sp_InitSplash\s*\(\s*\)\s*;)");
    REQUIRE(std::regex_search(handleMessageBody, kLeaveOfflineSplashReset));
    REQUIRE(std::regex_search(handleMessageBody, kTerminatedOfflineSplashReset));

    CHECK(networkText.find("nw_SendAlertMessage(playerID, (char *)\"Server full.  Please try again later.\");") == std::string::npos);
    CHECK(networkText.find("nw_SendAlertMessage(playerID, (char *)\"Invalid user name or password.\");") == std::string::npos);
    CHECK(networkText.find("sp_ShowLoginMessageDialog(") == std::string::npos);
}

TEST_CASE("Modal dialog contract keeps native event-loop behavior", "[oberin][input][contracts]")
{
    const fs::path sourceRoot = fs::path(OBERIN_SOURCE_DIR) / "src";
    const std::string missingFunctionalityText = ReadTextFile(sourceRoot / "MissingFunctionality.c");
    const std::string modalBody = ExtractFunctionBody(missingFunctionalityText, "void ModalDialog(ModalFilterUPP modalFilter, short *itemHit)");
    const std::string standardAlertBody = ExtractFunctionBody(missingFunctionalityText, "OSStatus StandardAlert(");

    REQUIRE(modalBody.find("WaitNextEvent(everyEvent, &event, 2, NULL)") != std::string::npos);
    REQUIRE(standardAlertBody.find("ModalDialog(") != std::string::npos);
    REQUIRE(standardAlertBody.find("DisposeDialog(") != std::string::npos);
}


TEST_CASE("Menu API contracts keep item insertion, shortcut, text, and highlight behavior", "[oberin][input][contracts]")
{
    const fs::path sourceRoot = fs::path(OBERIN_SOURCE_DIR) / "src";
    const std::string missingFunctionalityText = ReadTextFile(sourceRoot / "MissingFunctionality.c");

    const std::string setItemCmdBody = ExtractFunctionBody(missingFunctionalityText, "void SetItemCmd(MenuHandle menu, short item, CharParameter cmdChar)");
    const std::string getMenuItemTextBody = ExtractFunctionBody(missingFunctionalityText, "void GetMenuItemText(MenuHandle menu, short item, Str255 itemString)");
    const std::string hiliteMenuBody = ExtractFunctionBody(missingFunctionalityText, "void HiliteMenu(short menuID)");
    const std::string newMenuBody = ExtractFunctionBody(missingFunctionalityText, "MenuHandle NewMenu(short menuID, ConstStr255Param menuTitle)");
    const std::string insertMenuItemBody = ExtractFunctionBody(missingFunctionalityText, "void InsertMenuItem(MenuHandle menu, ConstStr255Param itemString, short afterItem)");

    REQUIRE(setItemCmdBody.find("menuData->items[itemIndex].shortcut = (char)cmdChar;") != std::string::npos);
    REQUIRE(getMenuItemTextBody.find("itemString[0] = 0;") != std::string::npos);
    REQUIRE(getMenuItemTextBody.find("CopyCStringToMacStr255(menuData->items[itemIndex].text, itemString);") != std::string::npos);

    REQUIRE(hiliteMenuBody.find("gImGuiMenuInteractionActive = false;") != std::string::npos);
    REQUIRE(hiliteMenuBody.find("gImGuiMouseCaptured = false;") != std::string::npos);
    REQUIRE(hiliteMenuBody.find("gHilitedMenuID = menuID;") != std::string::npos);

    REQUIRE(newMenuBody.find("if (gMenuData[i].menuID == menuID)") != std::string::npos);
    REQUIRE(newMenuBody.find("CopyMacStringToCString(menuTitle, menu->title, sizeof(menu->title));") != std::string::npos);

    REQUIRE(insertMenuItemBody.find("inserted->enabled = true;") != std::string::npos);
    REQUIRE(insertMenuItemBody.find("inserted->shortcut = 0;") != std::string::npos);
    REQUIRE(insertMenuItemBody.find("menuData->itemCount++;") != std::string::npos);

    CHECK(missingFunctionalityText.find("STUB: SetItemCmd called") == std::string::npos);
    CHECK(missingFunctionalityText.find("STUB: GetMenuItemText called") == std::string::npos);
    CHECK(missingFunctionalityText.find("STUB: HiliteMenu called") == std::string::npos);
    CHECK(missingFunctionalityText.find("STUB: NewMenu called") == std::string::npos);
    CHECK(missingFunctionalityText.find("STUB: InsertMenuItem called") == std::string::npos);
}

TEST_CASE("Native ImGui menu dismissal keeps outside clicks bound to the clicked window", "[oberin][input][contracts]")
{
    const fs::path sourceRoot = fs::path(OBERIN_SOURCE_DIR) / "src";
    const std::string missingFunctionalityText = ReadTextFile(sourceRoot / "MissingFunctionality.c");
    const std::string waitNextEventBody =
        ExtractFunctionBody(missingFunctionalityText, "Boolean WaitNextEvent(short eventMask, EventRecord *theEvent, UInt32 sleep, RgnHandle mouseRgn)");

    REQUIRE(waitNextEventBody.find("const int sourceEventWindowIndex = eventWindowIndex;") != std::string::npos);
    REQUIRE(waitNextEventBody.find("if (!eventTargetsMenuWindow && isPrimaryMouseDown)") != std::string::npos);
    REQUIRE(waitNextEventBody.find("DismissActiveImGuiMenuInteraction(menuWindowIndex);") != std::string::npos);
    REQUIRE(waitNextEventBody.find("RenderWindowContent(menuWindowIndex);") != std::string::npos);
    REQUIRE(waitNextEventBody.find("!gImGuiMenuInteractionActive") != std::string::npos);
}

TEST_CASE("Menu-opening mouse-down does not route zero-selection through DoMenus", "[oberin][input][contracts]")
{
    const fs::path sourceRoot = fs::path(OBERIN_SOURCE_DIR) / "src";
    const std::string shellText = ReadTextFile(sourceRoot / "Shell.c");
    const std::string mouseDownBody = ExtractFunctionBody(shellText, "void DoMouseDown(EventRecord *theEvent)");

    REQUIRE(mouseDownBody.find("int32_t menuResult = (int32_t)MenuSelect(globalPt);") != std::string::npos);
    REQUIRE(mouseDownBody.find("Do not forward that through DoMenus(0):") != std::string::npos);
    REQUIRE(mouseDownBody.find("if (menuResult != 0)") != std::string::npos);
    REQUIRE(mouseDownBody.find("DoMenus(menuResult);") != std::string::npos);
}

TEST_CASE("Menu shortcuts stay one-shot across repeat and text-input SDL paths", "[oberin][input][contracts]")
{
    const fs::path sourceRoot = fs::path(OBERIN_SOURCE_DIR) / "src";
    const std::string missingFunctionalityText = ReadTextFile(sourceRoot / "MissingFunctionality.c");
    const std::string waitNextEventBody =
        ExtractFunctionBody(missingFunctionalityText, "Boolean WaitNextEvent(short eventMask, EventRecord *theEvent, UInt32 sleep, RgnHandle mouseRgn)");

    REQUIRE(waitNextEventBody.find("if ((mods & (SDL_KMOD_GUI | SDL_KMOD_CTRL)) != 0)") != std::string::npos);
    REQUIRE(waitNextEventBody.find("Cmd/Ctrl+A do not execute twice.") != std::string::npos);
}


TEST_CASE("PixPat fill and color cursor contracts keep deterministic native behavior", "[oberin][input][contracts]")
{
    const fs::path sourceRoot = fs::path(OBERIN_SOURCE_DIR) / "src";
    const std::string missingFunctionalityText = ReadTextFile(sourceRoot / "MissingFunctionality.c");

    const std::string pixPatRowsBody = ExtractFunctionBody(missingFunctionalityText, "static void ResolvePixPatRows(short patID, uint8_t outRows[8])");
    const std::string fillCRectBody = ExtractFunctionBody(missingFunctionalityText, "void FillCRect(const Rect *rect, PixPatHandle pixPat)");
    const std::string resolveSystemCursorBody = ExtractFunctionBody(missingFunctionalityText, "static SDL_SystemCursor ResolveSystemCursorForID(short cursorID)");
    const std::string applyCursorHotspotNudgeBody = ExtractFunctionBody(missingFunctionalityText, "static void ApplyCursorHotspotNudge(short cursorID, int* hotX, int* hotY)");
    const std::string decodeCCrsrResourceBody = ExtractFunctionBody(missingFunctionalityText, "static bool TryDecodeCCrsrResourceImage(Handle crsrResource, DecodedCCursorImage* outImage)");
    const std::string createCursorFromResourceBody = ExtractFunctionBody(missingFunctionalityText, "static bool TryCreateCursorFromCCrsrResource(Handle crsrResource, SDL_Cursor** outCursor)");
    const std::string setCCursorBody = ExtractFunctionBody(missingFunctionalityText, "void SetCCursor(CCrsrHandle cCrsr)");
    const std::string cursorFallbackStateBody = ExtractFunctionBody(missingFunctionalityText, "Boolean oberin_CCursorUsesSystemFallback(CCrsrHandle cCrsr)");
    const std::string getCCursorBody = ExtractFunctionBody(missingFunctionalityText, "CCrsrHandle GetCCursor(short crsrID)");

    REQUIRE(pixPatRowsBody.find("static const uint8_t kPatterns[][8]") != std::string::npos);
    REQUIRE(pixPatRowsBody.find("memcpy(outRows, kPatterns[patternIndex], 8);") != std::string::npos);

    REQUIRE(fillCRectBody.find("GetCurrentPortPixelBuffer") != std::string::npos);
    REQUIRE(fillCRectBody.find("const uint8_t rowMask = pattern->rows[y & 7];") != std::string::npos);
    REQUIRE(fillCRectBody.find("DamagePortRegion(&damageRect);") != std::string::npos);
    REQUIRE(fillCRectBody.find("PaintRect(rect);") != std::string::npos);

    REQUIRE(resolveSystemCursorBody.find("case 140:") != std::string::npos);
    REQUIRE(resolveSystemCursorBody.find("return SDL_SYSTEM_CURSOR_WAIT;") != std::string::npos);
    REQUIRE(resolveSystemCursorBody.find("case 228:") != std::string::npos);
    REQUIRE(resolveSystemCursorBody.find("return SDL_SYSTEM_CURSOR_PROGRESS;") != std::string::npos);
    REQUIRE(resolveSystemCursorBody.find("case 138:") != std::string::npos);
    REQUIRE(resolveSystemCursorBody.find("return SDL_SYSTEM_CURSOR_POINTER;") != std::string::npos);
    REQUIRE(resolveSystemCursorBody.find("case 139:") != std::string::npos);
    REQUIRE(resolveSystemCursorBody.find("return SDL_SYSTEM_CURSOR_MOVE;") != std::string::npos);

    REQUIRE(applyCursorHotspotNudgeBody.find("case 128:") != std::string::npos);
    REQUIRE(applyCursorHotspotNudgeBody.find("*hotX -= 3;") != std::string::npos);
    REQUIRE(applyCursorHotspotNudgeBody.find("case 130:") != std::string::npos);
    REQUIRE(applyCursorHotspotNudgeBody.find("*hotX += 8;") != std::string::npos);
    REQUIRE(applyCursorHotspotNudgeBody.find("*hotY += 1;") != std::string::npos);
    REQUIRE(applyCursorHotspotNudgeBody.find("case 131:") != std::string::npos);
    REQUIRE(applyCursorHotspotNudgeBody.find("*hotY += 14;") != std::string::npos);
    REQUIRE(applyCursorHotspotNudgeBody.find("case 228:") != std::string::npos);
    REQUIRE(applyCursorHotspotNudgeBody.find("*hotY += 8;") != std::string::npos);

    REQUIRE(decodeCCrsrResourceBody.find("int hotY = (int)ReadBE16(bytes + kHotspotOffset);") != std::string::npos);
    REQUIRE(decodeCCrsrResourceBody.find("int hotX = (int)ReadBE16(bytes + kHotspotOffset + 2);") != std::string::npos);
    REQUIRE(decodeCCrsrResourceBody.find("GetResInfo(crsrResource, &cursorID, &cursorType, NULL);") != std::string::npos);
    REQUIRE(decodeCCrsrResourceBody.find("ApplyCursorHotspotNudge(cursorID, &hotX, &hotY);") != std::string::npos);

    REQUIRE(createCursorFromResourceBody.find("GetHandleSize(crsrResource)") != std::string::npos);
    REQUIRE(createCursorFromResourceBody.find("SDL_CreateColorCursor(colorSurface, decodedImage.hotX, decodedImage.hotY)") != std::string::npos);
    REQUIRE(createCursorFromResourceBody.find("SDL_CreateCursor(dataBits, maskBits") != std::string::npos);

    REQUIRE(setCCursorBody.find("SDL_SetCursor(cursor->sdlCursor);") != std::string::npos);
    REQUIRE(cursorFallbackStateBody.find("cursor->usesSystemCursorFallback") != std::string::npos);
    REQUIRE(getCCursorBody.find("GetResource('crsr', crsrID);") != std::string::npos);
    REQUIRE(getCCursorBody.find("EnsureCursorResourceForksOpen();") != std::string::npos);
    REQUIRE(getCCursorBody.find("TryCreateCursorFromCCrsrResource(resourceCursor, &cursor->sdlCursor)") != std::string::npos);
    REQUIRE(getCCursorBody.find("SDL_CreateSystemCursor(cursor->systemCursorID);") != std::string::npos);

    CHECK(missingFunctionalityText.find("STUB: GetPixPat called") == std::string::npos);
    CHECK(missingFunctionalityText.find("STUB: FillCRect called") == std::string::npos);
    CHECK(missingFunctionalityText.find("STUB: SetCCursor called") == std::string::npos);
}

TEST_CASE("Neutral cursor reset clears active custom cursor cache state", "[oberin][input][contracts]")
{
    const fs::path sourceRoot = fs::path(OBERIN_SOURCE_DIR) / "src";
    const std::string toolboxText = ReadTextFile(sourceRoot / "Toolbox.c");
    const std::string setCursorBody = ExtractFunctionBody(toolboxText, "void tb_SetCursor(short id)");

    static const std::regex kNeutralBranchCacheResetPattern(
        R"(if\s*\(\s*id\s*==\s*0\s*\)\s*\{\s*[\s\S]*?SetCCursor\s*\(\s*(nil|NULL)\s*\)\s*;[\s\S]*?previousCursor\s*=\s*0\s*;[\s\S]*?return\s*;\s*\})");
    REQUIRE(std::regex_search(setCursorBody, kNeutralBranchCacheResetPattern));
}

TEST_CASE("Join-progress cursor is maintained non-blocking until first world refresh", "[oberin][input][contracts]")
{
    const fs::path sourceRoot = fs::path(OBERIN_SOURCE_DIR) / "src";
    const std::string commonText = ReadTextFile(sourceRoot / "Common.c");
    const std::string networkText = ReadTextFile(sourceRoot / "Network.c");
    const std::string checkKeysBody = ExtractFunctionBody(commonText, "void CheckKeys(TBoolean mouseEvent, int keyCode)");
    const std::string doJoinBody = ExtractFunctionBody(networkText, "OSStatus nw_DoJoin(void)");

    static const std::regex kPendingFirstRefreshJoinCursorPattern(
        R"(if\s*\(\s*onLine\s*&&\s*!gotFirstRefresh\s*\)\s*\{\s*[\s\S]*?tb_SetCursor\s*\(\s*kCursorJoinProgress\s*\)\s*;\s*[\s\S]*?return\s*;\s*\})");
    REQUIRE(std::regex_search(checkKeysBody, kPendingFirstRefreshJoinCursorPattern));

    CHECK(networkText.find("nw_EnsureJoinProgressCursorDwell") == std::string::npos);
    CHECK(doJoinBody.find("tb_Idle();") == std::string::npos);
    REQUIRE(doJoinBody.find("tb_SetCursor(kCursorJoinProgress);") != std::string::npos);
}


TEST_CASE("Splash draws the app version above the username field and keeps it in redraw bounds", "[oberin][input][contracts]")
{
    const fs::path sourceRoot = fs::path(OBERIN_SOURCE_DIR) / "src";
    const std::string splashText = ReadTextFile(sourceRoot / "Splash.c");
    const std::string splashVersionBody = ExtractFunctionBody(splashText, "static void sp_DrawSplashVersionLabel(void)");
    const std::string drawSplashTextBody = ExtractFunctionBody(splashText, "void sp_DrawSplashText(TBoolean onScreen)");

    REQUIRE(splashVersionBody.find("snprintf(versionLabel, sizeof(versionLabel), \"v%s\", kBuildVersion);") != std::string::npos);
    REQUIRE(splashVersionBody.find("const int versionRight = (461 - 12) + 8;") != std::string::npos);
    REQUIRE(splashVersionBody.find("const int versionBaseline = 203 + 3;") != std::string::npos);
    REQUIRE(splashVersionBody.find("versionX = versionRight - tb_StringWidth(osBMP, versionLabel) - 1;") != std::string::npos);
    REQUIRE(splashVersionBody.find("tb_SetFontStyle(osBMP, tb_Italic);") != std::string::npos);
    REQUIRE(splashVersionBody.find("tb_SetForeColor(osBMP, 65535, 64500, 59000);") < splashVersionBody.find("tb_SetForeColor(osBMP, 18000, 9500, 3500);"));
    REQUIRE(splashVersionBody.find("tb_DrawString(osBMP, versionX - 1, versionBaseline, versionLabel);") != std::string::npos);
    REQUIRE(splashVersionBody.find("tb_DrawString(osBMP, versionX + 2, versionBaseline + 1, versionLabel);") != std::string::npos);
    REQUIRE(splashVersionBody.find("tb_DrawString(osBMP, versionX, versionBaseline, versionLabel);") != std::string::npos);
    REQUIRE(splashVersionBody.find("tb_DrawString(osBMP, versionX + 1, versionBaseline + 1, versionLabel);") != std::string::npos);
    REQUIRE(drawSplashTextBody.find("sp_DrawSplashVersionLabel();") != std::string::npos);
    REQUIRE(drawSplashTextBody.find("tb_SetRect(&s, 48, 186, 461, kSplashServerSelectorHintBottom);") != std::string::npos);
}

TEST_CASE("Cursor snapshot lane covers all discovered resource-backed cursor IDs", "[oberin][input][contracts]")
{
    const fs::path sourceRoot = fs::path(OBERIN_SOURCE_DIR);
    const std::set<int> generalCursorIDs =
        ExtractCursorResourceIDsFromJson(ReadTextFile(sourceRoot / "assets" / "Oberin Graphics" / "General.pxt.json"));
    const std::set<int> clientCursorIDs =
        ExtractCursorResourceIDsFromJson(ReadTextFile(sourceRoot / "rsrc" / "OberinClient.json"));
    const std::set<int> expectedGeneralCursorIDs = {128, 129, 130, 131, 132, 133, 134, 135, 136, 137, 138, 139, 140};
    const std::set<int> expectedClientCursorIDs = {228};

    CHECK(generalCursorIDs == expectedGeneralCursorIDs);
    CHECK(clientCursorIDs == expectedClientCursorIDs);

    const std::string effectsSnapshotText = ReadTextFile(sourceRoot / "src" / "EffectsSnapshotRuntime.cpp");
    const std::string effectsSnapshotHeaderText = ReadTextFile(sourceRoot / "src" / "EffectsSnapshotRuntime.h");
    const std::string runtimeContractsText = ReadTextFile(sourceRoot / "src" / "EffectsRuntimeContracts.cpp");
    REQUIRE(effectsSnapshotHeaderText.find("size_t fxsnap_GetRuntimeCursorSnapshotCaseCount(void);") != std::string::npos);
    REQUIRE(effectsSnapshotHeaderText.find("Boolean fxsnap_GetRuntimeCursorSnapshotCase(size_t index, FxRuntimeCursorSnapshotCase *outCase);") != std::string::npos);
    REQUIRE(effectsSnapshotText.find("extern \"C\" size_t fxsnap_GetRuntimeCursorSnapshotCaseCount(void)") != std::string::npos);
    REQUIRE(effectsSnapshotText.find("extern \"C\" Boolean fxsnap_GetRuntimeCursorSnapshotCase(size_t index, FxRuntimeCursorSnapshotCase *outCase)") != std::string::npos);
    REQUIRE(effectsSnapshotText.find("constexpr std::array<RuntimeCursorSnapshotCase, 14> kRuntimeCursorSnapshotCases") != std::string::npos);
    REQUIRE(effectsSnapshotText.find("{228, \"crsr_228\"}") != std::string::npos);
    REQUIRE(effectsSnapshotText.find("ValidateRuntimeCursorSnapshotCoverage()") != std::string::npos);
    REQUIRE(effectsSnapshotText.find("resource-backed cursor IDs without snapshot coverage") != std::string::npos);
    REQUIRE(effectsSnapshotText.find("cursor_runtime_hotspots") != std::string::npos);
    REQUIRE(effectsSnapshotText.find("runtime_cursor_hotspot_markers.txt") != std::string::npos);
    REQUIRE(effectsSnapshotText.find("repoVisibleHotspotDir = baselineDir / \"hotspots\"") != std::string::npos);
    REQUIRE(effectsSnapshotText.find("repo hotspot overlays=") != std::string::npos);
    REQUIRE(effectsSnapshotText.find("DrawCursorHotspotMarker(&hotspotOverlayRgba") != std::string::npos);
    REQUIRE(runtimeContractsText.find("fxsnap_GetRuntimeCursorSnapshotCaseCount()") != std::string::npos);
    REQUIRE(runtimeContractsText.find("fxsnap_GetRuntimeCursorSnapshotCase(index, &cursorCase)") != std::string::npos);
    REQUIRE(runtimeContractsText.find("oberin_CCursorUsesSystemFallback(cursor) == false") != std::string::npos);
    REQUIRE(runtimeContractsText.find("oberin_LoadCCursorImage(cursorCase.cursorID, &decodedImage)") != std::string::npos);
    REQUIRE(runtimeContractsText.find("OberinClient.rsrc") != std::string::npos);
}

TEST_CASE("ImGui overlay contexts do not override Oberin cursor ownership", "[oberin][input][contracts]")
{
    const fs::path sourceRoot = fs::path(OBERIN_SOURCE_DIR) / "src";
    const std::string missingFunctionalityText = ReadTextFile(sourceRoot / "MissingFunctionality.c");

    const std::string configureImGuiContextBody =
        ExtractFunctionBody(missingFunctionalityText, "static void ConfigureImGuiContext(ImGuiContext* imguiContext)");
    const std::string getNewCWindowBody =
        ExtractFunctionBody(missingFunctionalityText, "WindowPtr GetNewCWindow(short windowID, void *wStorage, WindowPtr behind)");
    const std::string createNewWindowBody =
        ExtractFunctionBody(missingFunctionalityText, "OSErr CreateNewWindow(short windowClass, short windowAttributes, const Rect *contentBounds, WindowPtr *outWindow)");

    REQUIRE(configureImGuiContextBody.find("io.IniFilename = nullptr;") != std::string::npos);
    REQUIRE(configureImGuiContextBody.find("io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;") != std::string::npos);
    REQUIRE(getNewCWindowBody.find("ConfigureImGuiContext(imguiContext);") != std::string::npos);
    REQUIRE(createNewWindowBody.find("ConfigureImGuiContext(imguiContext);") != std::string::npos);
}

TEST_CASE("Main-window content hit gate only suppresses other windows and menu bar hits", "[oberin][input][contracts]")
{
    const fs::path sourceRoot = fs::path(OBERIN_SOURCE_DIR) / "src";
    const std::string toolboxText = ReadTextFile(sourceRoot / "Toolbox.c");
    const std::string localPointInContentBody = ExtractFunctionBody(toolboxText, "TBoolean tb_LocalPointInContent(TBitmap theWindow, TPoint pt)");

    REQUIRE(localPointInContentBody.find("windowPart == inDesk || windowPart == inMenuBar") != std::string::npos);
    CHECK(localPointInContentBody.find("windowPart == inContent") == std::string::npos);
    REQUIRE(localPointInContentBody.find("mouseInContent = true;") != std::string::npos);
}

TEST_CASE("Logout hides windows without clearing saved visibility preferences", "[oberin][input][contracts]")
{
    const fs::path sourceRoot = fs::path(OBERIN_SOURCE_DIR) / "src";
    const std::string shellText = ReadTextFile(sourceRoot / "Shell.c");
    REQUIRE(shellText.find("gr_TempHideAllWindows();") != std::string::npos);
    CHECK(shellText.find("gr_HideAllWindows();  // Hide all windows including About - sets all windowVisible to false") == std::string::npos);
}
