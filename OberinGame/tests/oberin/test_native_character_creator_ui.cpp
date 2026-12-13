#include <catch2/catch_test_macros.hpp>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

// Exercise the production immediate-mode UI, including its private lifecycle,
// rather than maintaining a second renderer or asserting implementation text.
// The only game dependencies replaced below are the login-window identity and
// saved selection and directory lookup. Use the real connection resolver.
#include "../../src/NativeCharacterCreator.cpp"
#include "SelectedServerState.h"
#include "ServerDirectoryBootstrapService.h"

namespace
{
SelectedServerState testSelection{0, "unresolved", ""};
}

extern "C" {
int tbLogOnWindow = 1;
TBoolean onLine = false;
// No selected address in a harness must never start a real network request.
void ss_GetSelectedServerState(SelectedServerState* selection)
{
    *selection = testSelection;
}
TBoolean sdbsvc_ResolveNativeServerId(const char*, char*, size_t, UInt16*)
{
    return false;
}
}

namespace
{
struct RecordedItem
{
    ImGuiID id = 0;
    ImRect bounds;
    ImRect clip;
    std::string label;
    std::string window;
    bool disabled = false;
};
std::map<ImGuiID, RecordedItem> gRecordedItems;
}

// Dear ImGui's item hooks provide the actual production widget bounds and IDs.
// Compile the vendored ImGui sources for this target with its test hooks enabled.
void ImGuiTestEngineHook_ItemAdd(ImGuiContext* context, ImGuiID id, const ImRect& bounds,
    const ImGuiLastItemData*)
{
    if (id == 0 || context->CurrentWindow == nullptr) { return; }
    auto& item = gRecordedItems[id];
    item.id = id;
    item.bounds = bounds;
    item.clip = context->CurrentWindow->ClipRect;
    item.window = context->CurrentWindow->Name;
    item.disabled = (context->CurrentItemFlags & ImGuiItemFlags_Disabled) != 0;
}
void ImGuiTestEngineHook_ItemInfo(ImGuiContext*, ImGuiID id, const char* label, ImGuiItemStatusFlags)
{
    gRecordedItems[id].label = label ? label : "";
}
void ImGuiTestEngineHook_Log(ImGuiContext*, const char*, ...) {}
const char* ImGuiTestEngine_FindItemDebugLabel(ImGuiContext*, ImGuiID id)
{
    const auto item = gRecordedItems.find(id);
    return item == gRecordedItems.end() ? nullptr : item->second.label.c_str();
}

namespace
{
bool Contains(const ImRect& outer, const ImRect& inner, float tolerance = 1.0f)
{
    return inner.Min.x >= outer.Min.x - tolerance && inner.Min.y >= outer.Min.y - tolerance &&
        inner.Max.x <= outer.Max.x + tolerance && inner.Max.y <= outer.Max.y + tolerance;
}
bool ZeroBytes(const void* data, size_t size)
{
    const auto* bytes = static_cast<const unsigned char*>(data);
    return size == 0 || (bytes && std::all_of(bytes, bytes + size, [](unsigned char byte) { return byte == 0; }));
}
RecordedItem Item(const char* label)
{
    for (const auto& [id, item] : gRecordedItems)
    {
        if (item.label == label) { return item; }
    }
    FAIL("Production widget was not submitted: " << label);
    return {};
}
ImGuiWindow* WindowContaining(const char* name)
{
    for (auto* window : ImGui::GetCurrentContext()->Windows)
    {
        if (window->Active && std::strstr(window->Name, name)) { return window; }
    }
    FAIL("Production window was not submitted: " << name);
    return nullptr;
}

// Explicit metadata fixture: ample rows, a capped skill, all description variants,
// and the longest accepted label. Core/HTTP tests independently cover server tables.
creator::Options FixtureOptions()
{
    creator::Options options;
    options.skillPointBudget = 10;
    options.sexes = {"Male", "Female"};
    for (const char* name : {"Fighter", "Ranger", "Rogue", "Wizard", "Cleric", "Druid"})
    {
        creator::ClassOption option;
        option.name = name;
        for (int index = 0; index < 18; ++index)
        {
            option.skills.push_back({std::string("Skill ") + static_cast<char>('A' + index), index == 1 ? 1 : 4, index < 5});
        }
        option.skills.back().name = std::string(64, 'W');
        options.classes.push_back(std::move(option));
    }
    return options;
}

class CreatorHarness
{
public:
    CreatorHarness(const char* headingFontFile = "BlackChancery-Regular.ttf", bool dynamicFonts = false)
    {
        const auto fonts = std::filesystem::path(OBERIN_SOURCE_DIR) / "assets" / "fonts";
#if defined(OBERIN_SYSTEM_GENEVA_PATH)
        const auto bodyFont = std::filesystem::path(OBERIN_SYSTEM_GENEVA_PATH);
#elif defined(OBERIN_COMMUNITY_FONTS)
        const auto bodyFont = fonts / "NotoSansJP-Regular.otf";
#else
        const auto bodyFont = fonts / "Geneva.ttf";
#endif
        REQUIRE(std::filesystem::is_regular_file(bodyFont));
        ImGui::CreateContext();
        auto& io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.DisplaySize = ImVec2(512, 536);
        io.DeltaTime = 1.0f / 60.0f;
        if (dynamicFonts) { io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures; }
        ImFont* body = io.Fonts->AddFontFromFileTTF(bodyFont.string().c_str(), 16.0f);
        REQUIRE(body != nullptr);
#if defined(OBERIN_COMMUNITY_FONTS) && !defined(OBERIN_SYSTEM_GENEVA_PATH)
        REQUIRE(body->Sources.Size == 1);
        const auto* source = body->Sources[0];
        // Pin the actual bundled Noto Sans JP Regular bytes, including its family metadata.
        // Checking only the filename could silently exercise a renamed font.
        unsigned long long bodyHash = 14695981039346656037ULL;
        const auto* bytes = static_cast<const unsigned char*>(source->FontData);
        REQUIRE(bytes != nullptr);
        REQUIRE(source->FontDataSize > 0);
        for (int index = 0; index < source->FontDataSize; ++index)
        {
            bodyHash ^= bytes[index];
            bodyHash *= 1099511628211ULL;
        }
        REQUIRE(bodyHash == 0x33b25c1fc58f4946ULL);
#endif
        ImFont* heading = nullptr;
        if (headingFontFile)
        {
            const auto headingFont = fonts / headingFontFile;
            REQUIRE(std::filesystem::is_regular_file(headingFont));
            heading = io.Fonts->AddFontFromFileTTF(headingFont.string().c_str(), 32.0f);
            REQUIRE(heading != nullptr);
        }
        ImGui::GetCurrentContext()->TestEngineHookItems = true;
        if (!dynamicFonts)
        {
            unsigned char* pixels = nullptr;
            int width = 0;
            int height = 0;
            io.Fonts->GetTexDataAsRGBA32(&pixels, &width, &height);
        }
        ncc_SetHeadingFont(heading);
        onLine = false;
        ncc_Cancel();
        ncc_ClearLoginNotice();
    }
    ~CreatorHarness()
    {
        ncc_Cancel();
        ncc_SetHeadingFont(nullptr);
        ImGui::DestroyContext();
        gRecordedItems.clear();
    }
    void Frame()
    {
        gRecordedItems.clear();
        ImGui::NewFrame();
        ncc_DrawForWindow(tbLogOnWindow, 24);
        ImGui::Render();
    }
    void Frames(int count = 3)
    {
        for (int index = 0; index < count; ++index) { Frame(); }
    }
    void Open(Page page = Page::Identity)
    {
        ImGui::NewFrame();
        OpenCreator();
        gCreator.options = FixtureOptions();
        gCreator.classIndex = 0;
        gCreator.sexIndex = 0;
        gCreator.levels = creator::RecommendedLevels(gCreator.options, 0);
        gCreator.gameServer = "127.0.0.1:44777";
        gCreator.loginEndpoint = creator::DefaultEndpointForHost(gCreator.gameServer);
        gCreator.checkedEndpoint = gCreator.loginEndpoint;
        std::snprintf(gCreator.endpoint, sizeof(gCreator.endpoint), "%s", gCreator.loginEndpoint.c_str());
        gCreator.page = page;
        gCreator.error.clear();
        ncc_DrawForWindow(tbLogOnWindow, 24);
        ImGui::Render();
        Frames();
    }
    void Focus(const char* label)
    {
        ImGui::ActivateItemByID(Item(label).id);
        Frames();
    }
    void Key(ImGuiKey key)
    {
        ImGui::GetIO().AddKeyEvent(key, true);
        ImGui::GetIO().AddKeyEvent(key, false);
    }
    void Click(const RecordedItem& item)
    {
        const auto center = item.bounds.GetCenter();
        auto& io = ImGui::GetIO();
        io.AddMousePosEvent(center.x, center.y);
        Frames();
        io.AddMouseButtonEvent(0, true);
        Frames();
        io.AddMouseButtonEvent(0, false);
        Frames();
    }
};
}

TEST_CASE("The creator derives the account address from the login selection", "[oberin][character_creation][ui]")
{
    testSelection = {};
    UseLoginConnection();
    CHECK(gCreator.loginEndpoint == "http://127.0.0.1:44779");

    CHECK(gCreator.gameServer == "127.0.0.1:44777");

    testSelection = {1, "", "localhost:45777"};
    UseLoginConnection();
    CHECK(gCreator.gameServer == "localhost:45777");
    CHECK(gCreator.loginEndpoint == "http://127.0.0.1:44779");

    testSelection = {1, "", "world.example:45777"};
    UseLoginConnection();
    CHECK(gCreator.gameServer == "world.example:45777");
    CHECK(gCreator.loginEndpoint == "https://world.example");
    CHECK(gCreator.loginEndpoint == gCreator.endpoint);

    testSelection = {1, "", ""};
    UseLoginConnection();
    CHECK(gCreator.loginEndpoint.empty());

    testSelection = {0, "unresolved", ""};
    UseLoginConnection();
    CHECK(gCreator.loginEndpoint.empty());
    CHECK(gCreator.endpoint[0] == 0);
}

TEST_CASE("Class choices use suggested skills and keep the chosen appearance", "[oberin][character_creation][ui]")
{
    CreatorHarness ui;
    ui.Open();
    const auto* body = WindowContaining("/Creator body_");
    ui.Click(gRecordedItems.at(ImHashStr("##Appearance", 0, body->ID)));
    ui.Click(Item("Female"));
    REQUIRE(gCreator.sexIndex == 1);
    std::strcpy(gCreator.name, "Riverfern");
    std::strcpy(gCreator.email, "river@example.invalid");
    std::strcpy(gCreator.password, "testing");
    std::strcpy(gCreator.confirmation, "testing");
    ui.Click(Item("Choose class"));
    REQUIRE(gCreator.page == Page::Skills);
    for (size_t i = 1; i < gCreator.options.classes.size(); ++i)
    {
        ui.Click(Item("Reset"));
        REQUIRE(PointsRemaining() == 10);
        ui.Click(Item(gCreator.options.classes[i].name.c_str()));
        CHECK(gCreator.classIndex == i);
        CHECK(gCreator.levels == creator::RecommendedLevels(gCreator.options, i));
        CHECK_FALSE(Item("Create & play").disabled);
    }
    std::string payload, error;
    REQUIRE(creator::BuildPayload(gCreator.options, CurrentForm(), payload, error));
    CHECK(payload.find(R"("characterClass":"Druid")") != std::string::npos);
    CHECK(payload.find(R"("characterSex":"Female")") != std::string::npos);
    ui.Click(Item("Back"));
    REQUIRE(gCreator.page == Page::Identity);
    CHECK(gCreator.sexIndex == 1);
    ui.Click(Item("Advanced"));
    REQUIRE(gCreator.page == Page::Server);
    CHECK(ZeroBytes(gCreator.password, sizeof(gCreator.password)));
    CHECK(ZeroBytes(gCreator.confirmation, sizeof(gCreator.confirmation)));
    std::strcpy(gCreator.endpoint, "https://accounts.example");
    ui.Click(Item("Use login server"));
    CHECK(gCreator.loginEndpoint == gCreator.endpoint);
}

TEST_CASE("Login creator button centers visible label and retains its click target", "[oberin][character_creation][ui][layout]")
{
    bool dynamicFonts = false;
    SECTION("legacy atlas scales baked glyphs") {}
    SECTION("native renderer bakes glyphs at the requested size") { dynamicFonts = true; }
    for (const char* font : {"TeXGyreChorus-Regular.otf", "Tangerine-Regular.ttf",
        "BlackChancery-Regular.ttf", "DancingScript-Regular.ttf", static_cast<const char*>(nullptr)})
    {
        INFO("heading font: " << (font ? font : "body fallback"));
        CreatorHarness ui(font, dynamicFonts);
        ui.Frames();
        const auto button = Item("Create a Character");
        CHECK(button.bounds.GetWidth() == 272.0f);
        CHECK(button.bounds.GetHeight() == 34.0f);
        CHECK(Contains(button.clip, button.bounds));
        auto& io = ImGui::GetIO();
        for (int state = 0; state < 3; ++state)
        {
            if (state > 0) { io.AddMousePosEvent(button.bounds.Min.x + 2, button.bounds.Min.y + 2); }
            if (state == 2) { io.AddMouseButtonEvent(0, true); }
            ui.Frames();
            ImRect ink(FLT_MAX, FLT_MAX, -FLT_MAX, -FLT_MAX);
            int textVertices = 0;
            const ImU32 textColor = ImGui::ColorConvertFloat4ToU32(kCream);
            for (const auto& vertex : WindowContaining("##NativeCreatorEntry")->DrawList->VtxBuffer)
            {
                if (vertex.col == textColor)
                {
                    ink.Add(vertex.pos);
                    ++textVertices;
                }
            }
            INFO("button state: " << state << "; label Y: " << ink.Min.y << ".." << ink.Max.y <<
                "; button center Y: " << button.bounds.GetCenter().y);
            REQUIRE(textVertices == 64); // Sixteen visible characters, four vertices per glyph.
            CHECK(Contains(button.bounds, ink));
            CHECK(std::abs(ink.GetCenter().y - button.bounds.GetCenter().y) <= 1.0f);
            CHECK_FALSE(gCreator.open);
        }
        io.AddMouseButtonEvent(0, false);
        ui.Frames();
        CHECK(gCreator.open); // The full button remains clickable, including outside the label.
        ncc_Cancel();
        ui.Frames();
        ui.Click(Item("Create a Character"));
        CHECK(gCreator.open);
        ncc_Cancel();
        ui.Frames();
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
        ui.Key(ImGuiKey_Tab);
        ui.Frames();
        CHECK(ImGui::GetCurrentContext()->NavId == Item("Create a Character").id);
        CHECK(ImGui::GetCurrentContext()->NavCursorVisible);
        ui.Key(ImGuiKey_Enter);
        ui.Frames();
        CHECK(gCreator.open);
    }
}

TEST_CASE("Native creator routes rapid and paced UTF-8 input through real text widgets", "[oberin][character_creation][ui]")
{
    bool paced = false;
    SECTION("one frame per input event") {}
    SECTION("paced input") { paced = true; }
    CreatorHarness ui;
    ui.Open();
    ui.Focus("##creator_Name");
    const char* values[] = {"Alphatest", "alpha@example.invalid", "caf\xc3\xa9" "123", "caf\xc3\xa9" "123"};
    for (int index = 0; index < 4; ++index)
    {
        ImGui::GetIO().AddInputCharactersUTF8(values[index]);
        ui.Frames(paced ? 3 : 1);
        if (index != 3)
        {
            // The production SDL bridge renders after each captured event,
            // including key releases. Match that cadence even in the rapid case.
            ImGui::GetIO().AddKeyEvent(ImGuiKey_Tab, true);
            ui.Frames(paced ? 3 : 1);
            ImGui::GetIO().AddKeyEvent(ImGuiKey_Tab, false);
            ui.Frames(paced ? 3 : 1);
        }
    }
    ui.Frames(24);
    INFO("paced input: " << paced);
    CHECK(std::string(gCreator.name) == values[0]);
    CHECK(std::string(gCreator.email) == values[1]);
    CHECK(std::string(gCreator.password) == values[2]);
    CHECK(std::string(gCreator.confirmation) == values[3]);
    CHECK_FALSE(ImGui::IsKeyDown(ImGuiKey_Tab));
}

TEST_CASE("Native creator keyboard navigation reaches actions and restores prior mode", "[oberin][character_creation][ui][input]")
{
    bool initiallyEnabled = false;
    SECTION("gameplay keyboard navigation was disabled") {}
    SECTION("keyboard navigation was already enabled") { initiallyEnabled = true; }
    CreatorHarness ui;
    if (initiallyEnabled) { ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard; }
    ui.Open();
    REQUIRE((ImGui::GetIO().ConfigFlags & ImGuiConfigFlags_NavEnableKeyboard) != 0);
    ui.Click(Item("Choose class"));
    REQUIRE_FALSE(gCreator.error.empty());
    ui.Focus("##creator_Name");
    const char* values[] = {"Alphatest", "alpha@example.invalid", "disposable", "disposable"};
    for (int index = 0; index < 4; ++index)
    {
        ImGui::GetIO().AddInputCharactersUTF8(values[index]);
        ui.Frames();
        if (index != 3)
        {
            ui.Key(ImGuiKey_Tab);
            ui.Frames();
        }
    }
    const ImGuiID forward = Item("Choose class").id;
    std::string navigation;
    for (int index = 0; index < 12 && ImGui::GetCurrentContext()->NavId != forward; ++index)
    {
        ui.Key(ImGuiKey_Tab);
        ui.Frames();
        const auto found = gRecordedItems.find(ImGui::GetCurrentContext()->NavId);
        navigation += (found == gRecordedItems.end() ? "<unrecorded>" : found->second.label) + std::string(" -> ");
    }
    INFO(navigation);
    CHECK(ImGui::GetCurrentContext()->NavId == forward);
    ui.Key(ImGuiKey_Enter);
    ui.Frames();
    CHECK(gCreator.page == Page::Skills);
    CHECK(ImGui::GetCurrentContext()->NavId == Item("Fighter").id);
    for (const char* label : {"Ranger", "Rogue", "Wizard", "Cleric", "Druid", "Reset", "Suggested"})
    {
        ui.Key(ImGuiKey_Tab);
        ui.Frames();
        const auto* context = ImGui::GetCurrentContext();
        const auto focused = gRecordedItems.find(context->NavId);
        INFO("Target: " << label);
        CHECK(context->NavIdIsAlive);
        CHECK(context->NavCursorVisible);
        CHECK(context->NavId == Item(label).id);
        REQUIRE(focused != gRecordedItems.end());
        CHECK(Contains(focused->second.clip, focused->second.bounds));
    }
    ncc_Cancel();
    ui.Frames();
    CHECK(((ImGui::GetIO().ConfigFlags & ImGuiConfigFlags_NavEnableKeyboard) != 0) == initiallyEnabled);
}

TEST_CASE("Native creator cancellation erases active and deactivated secret state and reopens", "[oberin][character_creation][ui][password]")
{
    CreatorHarness ui;
    ui.Open();
    ui.Focus("##creator_Password");
    ImGui::GetIO().AddInputCharactersUTF8("disposable-secret");
    ui.Frames();
    REQUIRE(std::string(gCreator.password) == "disposable-secret");
    ui.Focus("##creator_Email");
    ImGui::GetIO().AddInputCharactersUTF8("x");
    ui.Frames();
    gCreator.creationPassword = "disposable-secret";
    gCreator.pendingLogin.Stage("Alphatest", "disposable-secret");
    ui.Key(ImGuiKey_Escape);
    ui.Frames();
    CHECK_FALSE(ncc_IsActiveForWindow(tbLogOnWindow));
    CHECK(ImGui::GetCurrentContext()->OpenPopupStack.empty());
    CHECK(ZeroBytes(gCreator.password, sizeof(gCreator.password)));
    CHECK(ZeroBytes(gCreator.confirmation, sizeof(gCreator.confirmation)));
    CHECK(ZeroBytes(gCreator.email, sizeof(gCreator.email)));
    CHECK(gCreator.creationPassword.empty());
    auto& state = ImGui::GetCurrentContext()->InputTextState;
    CHECK(state.ID == 0);
    CHECK(state.TextLen == 0);
    CHECK(ZeroBytes(state.TextA.Data, state.TextA.Capacity));
    CHECK(ZeroBytes(state.TextToRevertTo.Data, state.TextToRevertTo.Capacity));
    CHECK(ZeroBytes(state.CallbackTextBackup.Data, state.CallbackTextBackup.Capacity));
    auto& deactivated = ImGui::GetCurrentContext()->InputTextDeactivatedState;
    CHECK(ZeroBytes(deactivated.TextA.Data, deactivated.TextA.Capacity));
    char name[32] = {};
    char password[32] = {};
    CHECK_FALSE(ncc_TakeCreatedLogin(name, sizeof(name), password, sizeof(password)));
    ui.Open();
    ui.Focus("##creator_Name");
    ImGui::GetIO().AddInputCharactersUTF8("Freshname");
    ui.Frames();
    CHECK(std::string(gCreator.name) == "Freshname");
    CHECK(gCreator.password[0] == '\0');
}

TEST_CASE("Native creator successful close preserves one-shot login and cancel explains uncertainty", "[oberin][character_creation][ui]")
{
    CreatorHarness ui;
    ui.Open(Page::Submitting);
    gCreator.pendingLogin.Stage("Alphatest", "caf\xc3\xa9" "123456789012345");
    CloseCreator(false);
    ui.Frames();
    CHECK(ImGui::GetCurrentContext()->OpenPopupStack.empty());
    char name[15] = {};
    char password[21] = {};
    REQUIRE(ncc_TakeCreatedLogin(name, sizeof(name), password, sizeof(password)));
    CHECK(std::string(name) == "Alphatest");
    CHECK(std::strlen(password) == 20);
    CHECK_FALSE(ncc_TakeCreatedLogin(name, sizeof(name), password, sizeof(password)));
    ui.Open(Page::Submitting);
    ui.Click(Item("Back to login"));
    CHECK_FALSE(gCreator.open);
    CHECK_FALSE(gCreator.notice.empty());
    CHECK(ImGui::GetCurrentContext()->OpenPopupStack.empty());
    ui.Open();
    CHECK(gCreator.notice.empty());
}

TEST_CASE("Native creator identity and error regions stay inside the dialog with reachable navigation", "[oberin][character_creation][ui][layout]")
{
    CreatorHarness ui;
    ui.Open();
    for (bool error : {false, true})
    {
        gCreator.error = error ? std::string(500, 'W') + " Check the address and try again." : "";
        gCreator.gameServer = std::string(240, 'W') + ":44777";
        ui.Frames();
        const auto* modal = WindowContaining("Create a character");
        const auto* body = WindowContaining("/Creator body_");
        CHECK(Contains(modal->Rect(), body->Rect()));
        for (const char* label : {"##creator_Name", "##creator_Email", "##creator_Password", "##creator_Confirm"})
        {
            const auto field = Item(label);
            CHECK(field.bounds.Min.x >= body->InnerRect.Min.x - 1);
            CHECK(field.bounds.Max.x <= body->InnerRect.Max.x + 1);
            CHECK(field.bounds.GetHeight() >= 24.0f);
            CHECK(Contains(field.clip, field.bounds));
        }
        const auto back = Item("Back to login");
        const auto forward = Item("Choose class");
        CHECK(Contains(back.clip, back.bounds));
        CHECK(Contains(forward.clip, forward.bounds));
        CHECK(body->Rect().Max.y <= back.bounds.Min.y);
        CHECK(Item("##creator_Password").bounds.Min.y == Item("##creator_Confirm").bounds.Min.y);
        // BeginCombo registers its item ID and bounds without a test-engine label.
        const auto appearance = gRecordedItems.at(ImHashStr("##Appearance", 0, body->ID));
        CHECK(Contains(appearance.clip, appearance.bounds));
        const auto advanced = Item("Advanced");
        CHECK(advanced.bounds.GetHeight() >= 24.0f);
        CHECK(Contains(advanced.clip, advanced.bounds));
        if (error)
        {
            const auto* message = WindowContaining("/Creator message_");
            CHECK(Contains(modal->Rect(), message->Rect()));
            CHECK(body->Rect().Max.y < message->Rect().Min.y);
            CHECK(message->Rect().Max.y < back.bounds.Min.y);
            CHECK(message->ScrollMax.y > 0.0f);
        }
    }
}

TEST_CASE("Native creator skills retain whole controls and enforce allocation caps", "[oberin][character_creation][ui][layout]")
{
    CreatorHarness ui;
    ui.Open(Page::Skills);
    for (size_t index = 0; index < gCreator.options.classes.size(); ++index)
    {
        gCreator.classIndex = index;
        gCreator.levels = creator::RecommendedLevels(gCreator.options, index);
        for (bool error : {false, true})
        {
            gCreator.error = error ? "The account service could not complete the request." : "";
            ui.Frames();
            const auto* body = WindowContaining("/Creator body_");
            const auto* skills = WindowContaining("/Starting skills_");
            CHECK(Contains(body->InnerRect, skills->Rect()));
            CHECK(skills->ScrollMax.y > 0.0f);
            CHECK(Item("Reset").bounds.GetHeight() >= 24.0f);
            CHECK(Item("Suggested").bounds.GetHeight() >= 24.0f);
            CHECK(Contains(Item("Create & play").clip, Item("Create & play").bounds));
            int visibleControls = 0;
            for (const auto& [id, item] : gRecordedItems)
            {
                if ((item.label == "-" || item.label == "+") && item.clip.Overlaps(item.bounds))
                {
                    INFO("class=" << index << " error=" << error << " button=" << item.label <<
                        " bounds=" << item.bounds.Min.x << "," << item.bounds.Min.y << "-" <<
                        item.bounds.Max.x << "," << item.bounds.Max.y << " clip=" <<
                        item.clip.Min.x << "," << item.clip.Min.y << "-" << item.clip.Max.x << "," << item.clip.Max.y);
                    CHECK(item.bounds.GetHeight() >= 24.0f);
                    CHECK(Contains(item.clip, item.bounds));
                    ++visibleControls;
                }
            }
            CHECK(visibleControls >= 2);
        }
    }
    gCreator.error.clear();
    ui.Frames();
    ui.Click(Item("Reset"));
    CHECK(PointsRemaining() == 10);
    CHECK(Item("Create & play").disabled);
    std::vector<RecordedItem> plusButtons;
    for (const auto& [id, item] : gRecordedItems)
    {
        if (item.label == "+" && Contains(item.clip, item.bounds)) { plusButtons.push_back(item); }
    }
    std::sort(plusButtons.begin(), plusButtons.end(), [](const RecordedItem& left, const RecordedItem& right) {
        return left.bounds.Min.y < right.bounds.Min.y;
    });
    REQUIRE(plusButtons.size() >= 2);
    CHECK_FALSE(plusButtons[0].disabled);
    CHECK(plusButtons[1].disabled); // Fixture skill B has a starting cap of one.
    ui.Click(plusButtons[0]);
    CHECK(gCreator.levels[0] == 2);
    CHECK(PointsRemaining() == 9);
    ui.Click(plusButtons[1]);
    CHECK(gCreator.levels[1] == 1);
    CHECK(PointsRemaining() == 9);
    ui.Click(Item("Suggested"));
    CHECK(PointsRemaining() == 0);
    CHECK_FALSE(Item("Create & play").disabled);
}
