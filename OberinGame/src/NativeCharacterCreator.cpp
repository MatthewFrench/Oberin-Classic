#include "NativeCharacterCreator.h"

#include "CharacterCreationClient.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include "imgui.h"
#include "imgui_internal.h"
namespace ImStb
{
#include "imstb_textedit.h"
}
#include "SelectedServerConnectionInfo.h"
#ifdef end
#undef end
#endif

extern "C" {
extern int tbLogOnWindow;
extern TBoolean onLine;
}

namespace
{
namespace creator = OberinCharacterCreationClient;
enum class Page { Server, Loading, Identity, Skills, Submitting };
struct CreatorUI
{
    bool open = false;
    bool keyboardNavigationWasEnabled = false;
    Page page = Page::Server;
    Page renderedPage = Page::Server;
    bool resetBodyScroll = true;
    creator::Request request;
    creator::Options options;
    creator::PendingLogin pendingLogin;
    ImFont* headingFont = nullptr; // Owned by the login window's font atlas.
    char endpoint[320] = {};
    char name[64] = {};
    char email[256] = {};
    char password[128] = {};
    char confirmation[128] = {};
    size_t classIndex = 0;
    size_t sexIndex = 0;
    std::vector<int> levels;
    std::string creationPassword;
    std::string error;
    std::string notice;
    std::string checkedEndpoint;
    std::string gameServer;
    std::string loginEndpoint;
};
CreatorUI gCreator;
const ImVec4 kInk(0.20f, 0.14f, 0.09f, 1.0f);
const ImVec4 kMutedInk(0.40f, 0.32f, 0.22f, 1.0f);
const ImVec4 kWine(0.39f, 0.10f, 0.08f, 1.0f);
const ImVec4 kCream(0.98f, 0.92f, 0.76f, 1.0f);
constexpr float kContentWidth = 440.0f;
constexpr float kBodyTop = 110.0f;
constexpr float kBodyBottom = 415.0f;
constexpr float kMessageTop = 364.0f;
constexpr float kSkillRowHeight = 28.0f;

void ClearBytes(char* bytes, size_t size)
{
    volatile char* target = bytes;
    for (size_t i = 0; i < size; ++i) { target[i] = 0; }
}
void ClearPasswords()
{
    ClearBytes(gCreator.password, sizeof(gCreator.password));
    ClearBytes(gCreator.confirmation, sizeof(gCreator.confirmation));
    // ImGui retains edit/revert history even with NoUndoRedo. Wipe capacities,
    // including after focus moved from a password to a shorter nonsecret field.
    if (ImGui::GetCurrentContext())
    {
        auto& state = ImGui::GetCurrentContext()->InputTextState;
        ImGui::ClearActiveID();
        ClearBytes(state.TextA.Data, static_cast<size_t>(state.TextA.Capacity));
        ClearBytes(state.TextToRevertTo.Data, static_cast<size_t>(state.TextToRevertTo.Capacity));
        ClearBytes(state.CallbackTextBackup.Data, static_cast<size_t>(state.CallbackTextBackup.Capacity));
        ClearBytes(reinterpret_cast<char*>(state.Stb), sizeof(*state.Stb));
        state.ClearFreeMemory();
        state.CallbackTextBackup.clear();
        state.ID = 0;
        state.TextLen = 0;
        auto& deactivated = ImGui::GetCurrentContext()->InputTextDeactivatedState;
        ClearBytes(deactivated.TextA.Data, static_cast<size_t>(deactivated.TextA.Capacity));
        deactivated.ClearFreeMemory();
    }
}
creator::Form CurrentForm()
{
    creator::Form form;
    form.name = gCreator.name;
    form.email = gCreator.email;
    form.password = gCreator.password;
    form.confirmation = gCreator.confirmation;
    form.classIndex = gCreator.classIndex;
    form.sexIndex = gCreator.sexIndex;
    form.levels = gCreator.levels;
    return form;
}
void CloseCreator(bool canceled)
{
    if (canceled && gCreator.page == Page::Submitting)
    {
        gCreator.notice = "Stopped waiting. Your character may exist; try logging in before creating it again.";
    }
    if (canceled) { gCreator.pendingLogin.Clear(); }
    gCreator.request.Cancel();
    ClearPasswords();
    creator::EraseSecret(gCreator.creationPassword);
    ClearBytes(gCreator.email, sizeof(gCreator.email));
    ClearBytes(gCreator.name, sizeof(gCreator.name));
    if (gCreator.open && ImGui::GetCurrentContext() && !gCreator.keyboardNavigationWasEnabled)
    {
        ImGui::GetIO().ConfigFlags &= ~ImGuiConfigFlags_NavEnableKeyboard;
    }
    gCreator.open = false;
    gCreator.error.clear();
    gCreator.options = {};
    gCreator.levels.clear();
}
void CheckServer()
{
    gCreator.error.clear();
    if (!creator::Request::Available())
    {
        gCreator.error = "This client needs libcurl support to create characters. Install a client with account-service support.";
        return;
    }
    if (gCreator.request.Busy())
    {
        gCreator.error = "The previous connection is finishing. Please try again in a moment.";
        return;
    }
    if (!creator::NormalizeEndpoint(gCreator.endpoint, gCreator.checkedEndpoint, gCreator.error)) { return; }
    if (gCreator.request.Start(creator::Operation::Options, gCreator.checkedEndpoint))
    {
        gCreator.page = Page::Loading;
    }
    else { gCreator.error = "Unable to start the account connection."; }
}
void UseLoginConnection()
{
    SelectedServerConnectionInfo connection{};
    std::string endpoint;
    gCreator.gameServer.clear();
    if (obconn_ResolveCurrentSelectedServerConnectionInfo(&connection))
    {
        endpoint = creator::DefaultEndpointForHost(connection.resolvedTcpHost);
        gCreator.gameServer = connection.resolvedTcpHost;
        const std::string port = ":" + std::to_string(connection.resolvedTcpPort);
        if (!gCreator.gameServer.ends_with(port))
        {
            gCreator.gameServer += port;
        }
    }
    gCreator.loginEndpoint = endpoint;
    std::snprintf(gCreator.endpoint, sizeof(gCreator.endpoint), "%s", endpoint.c_str());
}
void OpenCreator()
{
    gCreator.page = Page::Server;
    gCreator.resetBodyScroll = true;
    gCreator.error.clear();
    gCreator.notice.clear();
    gCreator.checkedEndpoint.clear();
    gCreator.pendingLogin.Clear();
    gCreator.classIndex = 0;
    gCreator.sexIndex = 0;
    UseLoginConnection();
    gCreator.keyboardNavigationWasEnabled = (ImGui::GetIO().ConfigFlags & ImGuiConfigFlags_NavEnableKeyboard) != 0;
    ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    gCreator.open = true;
    ImGui::OpenPopup("Create a character");
    if (!gCreator.loginEndpoint.empty()) { CheckServer(); }
    else { gCreator.error = "Choose a server at login or enter its account address."; }
}
void PollRequest()
{
    creator::Response response;
    if (!gCreator.request.Poll(response) || !gCreator.open) { return; }
    if (!response.success)
    {
        creator::EraseSecret(gCreator.creationPassword);
        gCreator.error = response.error;
        if (response.outcomeUncertain)
        {
            gCreator.error += " Your character may already exist. Return to login and try signing in before retrying.";
        }
        gCreator.page = response.operation == creator::Operation::Create ? Page::Identity : Page::Server;
        return;
    }
    if (response.operation == creator::Operation::Options)
    {
        gCreator.options = std::move(response.options);
        gCreator.classIndex = 0;
        gCreator.sexIndex = 0;
        gCreator.levels = creator::RecommendedLevels(gCreator.options, 0);
        gCreator.page = Page::Identity;
    }
    else
    {
        gCreator.pendingLogin.Stage(gCreator.name, gCreator.creationPassword);
        gCreator.notice = "Character created. If disconnected, sign in here.";
        CloseCreator(false);
    }
}

void PushTheme()
{
    ImGui::PushStyleColor(ImGuiCol_Text, kInk);
    ImGui::PushStyleColor(ImGuiCol_TextDisabled, kMutedInk);
    ImGui::PushStyleColor(ImGuiCol_PopupBg, ImVec4(1.0f, 0.975f, 0.91f, 1));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.91f, 0.84f, 0.68f, 1));
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(1.0f, 0.96f, 0.85f, 0.72f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.53f, 0.37f, 0.16f, 0.72f));
    ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(1.0f, 0.975f, 0.91f, 1));
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, ImVec4(1.0f, 0.97f, 0.88f, 1));
    ImGui::PushStyleColor(ImGuiCol_FrameBgActive, ImVec4(1.0f, 0.97f, 0.88f, 1));
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.75f, 0.64f, 0.43f, 0.6f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.83f, 0.71f, 0.48f, 0.85f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.65f, 0.51f, 0.30f, 1));
    ImGui::PushStyleColor(ImGuiCol_Header, ImVec4(0.73f, 0.60f, 0.36f, 0.75f));
    ImGui::PushStyleColor(ImGuiCol_HeaderHovered, ImVec4(0.80f, 0.68f, 0.44f, 0.85f));
    ImGui::PushStyleColor(ImGuiCol_HeaderActive, ImVec4(0.73f, 0.60f, 0.36f, 1));
    ImGui::PushStyleColor(ImGuiCol_CheckMark, kWine);
    ImGui::PushStyleColor(ImGuiCol_ScrollbarBg, ImVec4(0.82f, 0.74f, 0.57f, 0.6f));
    ImGui::PushStyleColor(ImGuiCol_ScrollbarGrab, ImVec4(0.48f, 0.35f, 0.17f, 0.6f));
    ImGui::PushStyleColor(ImGuiCol_NavCursor, kWine);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(22, 16));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(10, 6));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(10, 8));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 3.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 4.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.0f);
    ImGui::PushFont(nullptr, 15.0f);
}
void PopTheme()
{
    ImGui::PopFont();
    ImGui::PopStyleVar(6);
    ImGui::PopStyleColor(19);
}
// Everything in the creator uses the login window's 512-point coordinate
// system. Draw the landscape directly at its displayed size, with no extra
// textures or dependencies on the installed game artwork.
void Diamond(ImDrawList* draw, ImVec2 c, float r, ImU32 color)
{
    draw->AddQuadFilled({c.x, c.y - r}, {c.x + r, c.y}, {c.x, c.y + r}, {c.x - r, c.y}, color);
}

void DrawLandscape(ImDrawList* draw, ImVec2 pos)
{
    auto p = [pos](float x, float y) { return ImVec2(pos.x + x, pos.y + y); };
    const ImU32 night = IM_COL32(16, 45, 51, 255);
    const ImU32 light = IM_COL32(159, 144, 98, 255);
    const ImU32 dark = IM_COL32(15, 40, 43, 255);
    draw->AddRectFilledMultiColor(p(7, 7), p(481, 93), night, IM_COL32(37, 80, 86, 255),
                                  light, IM_COL32(32, 76, 75, 255));
    draw->PushClipRect(p(7, 7), p(481, 93), true);
    for (int i = 0; i < 19; ++i)
        Diamond(draw, p(262 + i * 11, 14 + (i * 31) % 41), i % 4 ? 0.9f : 1.7f, IM_COL32(255, 234, 173, 185));
    const auto moon = p(391, 43);
    for (int radius : {38, 29, 24})
        draw->AddCircleFilled(moon, static_cast<float>(radius), IM_COL32(255, 209, 118, 19));
    draw->AddCircleFilled(moon, 19, IM_COL32(255, 223, 153, 255), 44);
    auto peak = [&](int x, int top, int halfWidth) {
        draw->AddTriangleFilled(p(x - halfWidth, 93), p(x, top), p(x + halfWidth, 93), IM_COL32(57, 93, 91, 255));
        draw->AddTriangleFilled(p(x, top), p(x + halfWidth, 93), p(x - 6, 93), IM_COL32(44, 77, 80, 255));
    };
    peak(325, 41, 74);
    peak(369, 52, 57);
    peak(482, 35, 57);
    draw->AddTriangleFilled(p(304, 93), p(436, 56), p(517, 93), IM_COL32(31, 64, 65, 255));
    // The torchlit keep on the far ridge.
    for (int x : {399, 413, 426})
    {
        const int y = x == 413 ? 34 : (x == 399 ? 51 : 45);
        draw->AddRectFilled(p(x, y), p(x + 10, 76), dark);
        draw->AddTriangleFilled(p(x - 2, y), p(x + 5, y - 13), p(x + 12, y), dark);
        draw->AddRectFilled(p(x + 4, y + 3), p(x + 6, y + 7), IM_COL32(255, 209, 119, 255));
    }
    draw->AddRectFilled(p(400, 60), p(430, 79), dark);
    draw->AddLine(p(418, 22), p(418, 13), dark);
    draw->AddTriangleFilled(p(418, 13), p(430, 15), p(418, 18), IM_COL32(150, 55, 32, 255));
    for (int i = 0; i < 33; ++i)
    {
        const int x = 225 + i * 8;
        const int base = 91 - (i * 3) % 6 - (i > 15 ? (i - 15) : 0);
        const int height = 5 + i * 19 % 15 + (i >= 29 ? (i - 28) * 7 : 0);
        draw->AddRectFilled(p(x - 5, base), p(x + 5, 94), dark);
        for (int branch = 0; branch < 3; ++branch)
        {
            const float y = base - height + branch * height / 4.0f;
            const float width = 2.0f + branch + 0.09f * height;
            draw->AddTriangleFilled(p(x - width, y + height / 2 + 2), p(x, y),
                                    p(x + width, y + height / 2 + 2), dark);
        }
    }
    draw->PopClipRect();
}

void DrawHeader()
{
    auto* draw = ImGui::GetWindowDrawList();
    const ImVec2 origin = ImGui::GetWindowPos();
    auto p = [origin](float x, float y) { return ImVec2(origin.x + x, origin.y + y); };
    const ImU32 gold = IM_COL32(186, 145, 75, 255);
    const ImU32 paper = IM_COL32(249, 239, 210, 255);
    const ImU32 shade = IM_COL32(231, 213, 174, 255);
    draw->AddRectFilled(origin, p(488, 488), IM_COL32(64, 41, 23, 255), 3);
    draw->AddRectFilledMultiColor(p(6, 6), p(482, 482), paper, paper, shade, shade);
    DrawLandscape(draw, origin);
    draw->AddRect(p(3, 3), p(485, 485), gold);
    draw->AddRect(p(6, 6), p(482, 482), IM_COL32(119, 83, 42, 255));
    draw->AddLine(p(7, 93), p(481, 93), gold, 2);
    draw->AddLine(p(24, 424), p(464, 424), IM_COL32(150, 117, 63, 146));
    Diamond(draw, p(244, 424), 4, IM_COL32(157, 112, 52, 255));
    Diamond(draw, p(244, 424), 2, paper);
    const bool skills = gCreator.page == Page::Skills || gCreator.page == Page::Submitting;
    const bool setup = gCreator.page == Page::Server || gCreator.page == Page::Loading;
    const char* heading = setup ? "Connection" : skills ? "Choose your class" : "Create a character";
    ImGui::PushFont(nullptr, 13);
    draw->AddText(p(26, 21), IM_COL32(244, 205, 132, 255), setup ? "OBERIN" : skills ? "STEP 2 OF 2" : "STEP 1 OF 2");
    ImGui::PopFont();
    constexpr float headingSize = 39.0f;
    ImGui::PushFont(gCreator.headingFont, headingSize);
    const float size = headingSize * std::min(1.0f, 288 / ImGui::CalcTextSize(heading).x);
    draw->AddText(ImGui::GetFont(), size, p(26, 40), IM_COL32(255, 242, 203, 255), heading);
    ImGui::PopFont();
}

// Fit the visible ink rather than the font's asymmetric Chancery line box.
void GildedLabel(const char* text, const ImVec2 center, float available)
{
    auto* font = ImGui::GetFontBaked();
    float top = font->Size, bottom = 0;
    for (const char* c = text; *c; ++c)
    {
        const auto* glyph = font->FindGlyph(static_cast<ImWchar>(*c));
        if (glyph && glyph->Visible)
        {
            top = std::min(top, glyph->Y0);
            bottom = std::max(bottom, glyph->Y1);
        }
    }
    const float width = ImGui::CalcTextSize(text).x;
    const float scale = std::min(1.0f, available / width);
    const float size = ImGui::GetFontSize() * scale;
    const ImVec2 at(center.x - width * scale * 0.5f, center.y - (top + bottom) * size / font->Size * 0.5f);
    auto* draw = ImGui::GetWindowDrawList();
    draw->AddText(ImGui::GetFont(), size, ImVec2(at.x, at.y + 1), ImGui::GetColorU32(ImVec4(0.13f, 0.02f, 0.01f, .8f)), text);
    draw->AddText(ImGui::GetFont(), size, at, ImGui::GetColorU32(kCream), text);
}

bool PrimaryButton(const char* text, const ImVec2& size, bool entry = false)
{
    const bool pressed = ImGui::InvisibleButton(text, size, ImGuiButtonFlags_EnableNav);
    const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
    auto* draw = ImGui::GetWindowDrawList();
    const bool held = ImGui::IsItemActive();
    const bool hot = ImGui::IsItemHovered() || (ImGui::IsItemFocused() && ImGui::GetCurrentContext()->NavCursorVisible);
    const auto edge = ImGui::GetColorU32(ImVec4(.27f, .14f, .07f, 1));
    const auto gold = ImGui::GetColorU32(hot ? ImVec4(1, .9f, .53f, 1) : ImVec4(.85f, .67f, .35f, 1));
    const auto high = ImGui::GetColorU32(hot ? ImVec4(.66f,.22f,.13f,1) : ImVec4(.54f,.16f,.11f,1));
    const auto low = ImGui::GetColorU32(ImVec4(.32f,.055f,.045f,1));
    draw->AddRectFilled(a, b, edge, 5);
    draw->AddRectFilledMultiColor({a.x+2,a.y+2}, {b.x-2,b.y-2}, held ? low : high, held ? low : high,
                                  held ? high : low, held ? high : low);
    draw->AddRect({a.x+2,a.y+2}, {b.x-2,b.y-2}, gold, 3);
    const ImVec2 center((a.x+b.x)*.5f, (a.y+b.y)*.5f);
    if (entry)
    {
        for (int sign : {-1,1})
        {
            const float x = center.x + sign * (size.x * .5f - 16);
            Diamond(draw, {x, center.y}, 5, gold);
            Diamond(draw, {x, center.y}, 2.5f, low);
            draw->AddLine({x - sign*6, center.y}, {x - sign*18, center.y}, gold);
        }
        ImGui::PushFont(gCreator.headingFont, 30.0f);
    }
    GildedLabel(text, center, size.x - (entry ? 76 : 24));
    if (entry) ImGui::PopFont();
    return pressed;
}

void Field(const char* id, const char* hint, char* buffer, size_t capacity, float width, bool password = false)
{
    ImGui::SetNextItemWidth(width);
    const auto flags = password ? ImGuiInputTextFlags_Password | ImGuiInputTextFlags_NoUndoRedo : 0;
    ImGui::InputTextWithHint(id, hint, buffer, capacity, flags);
}

void DrawIdentityPage()
{
    const bool compact = !gCreator.error.empty();
    const float width = ImGui::GetContentRegionAvail().x;
    const float half = (width - 14) / 2;
    const float gap = compact ? 5 : 12;
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {10, compact ? 6.0f : 9.0f});
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {14, 4});
    ImGui::TextUnformatted("Name");
    Field("##creator_Name", "3-14 letters", gCreator.name, sizeof(gCreator.name), width);
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + gap);
    ImGui::TextUnformatted("Email");
    Field("##creator_Email", "you@example.com", gCreator.email, sizeof(gCreator.email), width);
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + gap);
    ImGui::TextUnformatted("Password");
    ImGui::SameLine(half + 14);
    ImGui::TextUnformatted("Confirm");
    Field("##creator_Password", "Choose a password", gCreator.password, sizeof(gCreator.password), half, true);
    ImGui::SameLine();
    Field("##creator_Confirm", "Repeat password", gCreator.confirmation, sizeof(gCreator.confirmation), half, true);
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + gap);
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Appearance");
    ImGui::SameLine(half + 14);
    ImGui::SetNextItemWidth(half);
    if (ImGui::BeginCombo("##Appearance", gCreator.options.sexes[gCreator.sexIndex].c_str()))
    {
        for (size_t i = 0; i < gCreator.options.sexes.size(); ++i)
        {
            if (ImGui::Selectable(gCreator.options.sexes[i].c_str(), i == gCreator.sexIndex))
                gCreator.sexIndex = i;
        }
        ImGui::EndCombo();
    }
    ImGui::PopStyleVar(2);

    // Most players never need connection settings. Show alternate credential
    // destinations explicitly so a custom account service is never hidden.
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (compact ? 0 : 16));
    ImGui::PushFont(nullptr, 13);
    ImGui::PushStyleColor(ImGuiCol_Text, kMutedInk);
    const auto at = ImGui::GetCursorScreenPos();
    const bool custom = !gCreator.checkedEndpoint.empty() && gCreator.checkedEndpoint != gCreator.loginEndpoint;
    const std::string& server = custom ? gCreator.checkedEndpoint : gCreator.gameServer;
    // NormalizeEndpoint only permits plain HTTP for a loopback host.
    const char* caption = !custom && gCreator.loginEndpoint.starts_with("http://") ? "Local world" : server.c_str();
    const float maxX = at.x + width - 112;
    ImGui::RenderTextEllipsis(ImGui::GetWindowDrawList(), {at.x,at.y+6}, {maxX,at.y+23},
                              maxX, caption, nullptr, nullptr);
    ImGui::Dummy({width - 112, 26});
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", server.c_str());
    ImGui::PopStyleColor();
    ImGui::SameLine(width - 98);
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0,0,0,0));
    ImGui::PushStyleColor(ImGuiCol_Text, kWine);
    if (ImGui::Button("Advanced", {98, 26}))
    {
        ClearPasswords();
        gCreator.page = Page::Server;
        gCreator.error.clear();
    }
    ImGui::PopStyleColor(2);
    ImGui::PopFont();
}

const char* ClassDescription(const std::string& name)
{
    if (name == "Fighter") { return "Melee combat, parrying and martial techniques."; }
    if (name == "Ranger") { return "Archery, tracking and techniques of the wilds."; }
    if (name == "Rogue") { return "Anatomy, stealth and resourceful combat."; }
    if (name == "Wizard") { return "Enchanting, wizardry and meditation."; }
    if (name == "Cleric") { return "Healing, alchemy and clerical magic."; }
    if (name == "Druid") { return "Druidic magic, alchemy and animal taming."; }
    return "Choose the starting skills for your adventure.";
}
int PointsRemaining()
{
    int remaining = gCreator.options.skillPointBudget;
    for (int level : gCreator.levels) { remaining -= level - 1; }
    return remaining;
}
// Small class emblems, independent of platform-specific symbol fonts.
void DrawClassMark(const std::string& name, ImVec2 center, ImU32 ink)
{
    auto* draw = ImGui::GetWindowDrawList();
    auto p = [center](float x, float y) { return ImVec2(center.x+x, center.y+y); };
    auto stroke = [&](float x, float y, float x2, float y2) {
        draw->AddLine(p(x,y), p(x2,y2), ink, 1.6f);
    };
    if (name == "Fighter")
    {
        const ImVec2 shield[] = {p(-7,-6),p(0,-9),p(7,-6),p(6,3),p(0,9),p(-6,3)};
        draw->AddPolyline(shield, 6, ink, ImDrawFlags_Closed, 1.5f);
        stroke(0,-8,0,8); stroke(-6,-2,6,-2);
    }
    else if (name == "Ranger")
    {
        draw->AddCircle(p(0,0), 7, ink, 20, 1.5f);
        draw->AddCircle(p(0,0), 3, ink, 12, 1.4f);
        stroke(0,0,8,-8); stroke(8,-8,4,-8); stroke(8,-8,8,-4);
    }
    else if (name == "Rogue")
    {
        draw->AddBezierCubic(p(-9,-3),p(-7,8),p(-3,7),p(0,2),ink,1.5f);
        draw->AddBezierCubic(p(9,-3),p(7,8),p(3,7),p(0,2),ink,1.5f);
        stroke(-9,-3,0,-1); stroke(9,-3,0,-1);
        stroke(-6,0,-3,1); stroke(6,0,3,1);
    }
    else if (name == "Cleric")
    {
        stroke(0,-8,0,9); stroke(-7,-3,7,-3);
        draw->AddCircle(p(0,-3), 4.5f, ink, 16, 1.5f);
    }
    else if (name == "Druid")
    {
        draw->AddBezierCubic(p(-5,6),p(-12,-4),p(2,-6),p(7,-8),ink,1.6f);
        draw->AddBezierCubic(p(7,-8),p(6,3),p(4,8),p(-5,6),ink,1.6f);
        stroke(-8,9,3,-3); stroke(-2,3,2,3);
    }
    else
    {
        for (int i=0; i<4; ++i)
        {
            const int x = i == 0 ? 1 : i == 2 ? -1 : 0;
            const int y = i == 1 ? 1 : i == 3 ? -1 : 0;
            draw->AddTriangleFilled(p(9*x,9*y), p(-3*y,3*x), p(3*y,-3*x), ink);
        }
        Diamond(draw,p(-6,-6),1.5f,ink);
        Diamond(draw,p(6,6),1.5f,ink);
    }
}

bool ClassTile(const std::string& name, bool selected, float width)
{
    const bool clicked = ImGui::InvisibleButton(name.c_str(), {width, 34}, ImGuiButtonFlags_EnableNav);
    const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
    auto* draw = ImGui::GetWindowDrawList();
    const bool hovered = ImGui::IsItemHovered();
    const ImU32 face = selected ? IM_COL32(31,77,76,255) :
        hovered ? IM_COL32(255,246,215,255) : IM_COL32(244,228,190,255);
    draw->AddRectFilled(a,b,face,4);
    draw->AddRect(a,b,selected ? IM_COL32(16,54,52,255) : IM_COL32(170,134,76,225),4);
    if (selected)
        draw->AddRect({a.x+2,a.y+2},{b.x-2,b.y-2},IM_COL32(216,181,107,235),2);
    DrawClassMark(name, {a.x+19,a.y+17}, selected ? IM_COL32(255,217,137,255) : IM_COL32(123,68,39,255));
    const float right = b.x-6;
    ImGui::PushStyleColor(ImGuiCol_Text, selected ? kCream : kInk);
    ImGui::RenderTextEllipsis(draw, {a.x+36,a.y+9},{right,b.y-4},right,name.c_str(),nullptr,nullptr);
    ImGui::PopStyleColor();
    if (hovered && ImGui::CalcTextSize(name.c_str()).x > width-42) ImGui::SetTooltip("%s",name.c_str());
    return clicked;
}

void DrawSkillsPage()
{
    bool resetSkillScroll = false;
    const float width = ImGui::GetContentRegionAvail().x;
    const auto& classes = gCreator.options.classes;
    auto selectClass = [&](size_t index) {
        if (index == gCreator.classIndex) return;
        gCreator.classIndex = index;
        gCreator.levels = creator::RecommendedLevels(gCreator.options, index);
        gCreator.error.clear();
        resetSkillScroll = true;
    };
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(8, 6));
    if (classes.size() <= 6)
    {
        const int columns = std::min(3, static_cast<int>(classes.size()));
        const float tileWidth = (width - (columns - 1) * 8) / columns;
        for (size_t i=0; i<classes.size(); ++i)
        {
            if (i % columns) ImGui::SameLine();
            ImGui::PushID(static_cast<int>(i));
            if (ClassTile(classes[i].name, gCreator.classIndex == i, tileWidth)) selectClass(i);
            ImGui::PopID();
        }
    }
    else
    {
        // Custom worlds can offer more than the standard six.
        ImGui::SetNextItemWidth(width);
        if (ImGui::BeginCombo("##Class", classes[gCreator.classIndex].name.c_str()))
        {
            for (size_t i=0; i<classes.size(); ++i)
                if (ImGui::Selectable(classes[i].name.c_str(), i == gCreator.classIndex)) selectClass(i);
            ImGui::EndCombo();
        }
    }
    ImGui::PushFont(nullptr, 14.0f);
    ImGui::TextColored(kMutedInk, "%s", ClassDescription(classes[gCreator.classIndex].name));
    ImGui::PopFont();
    int remaining = PointsRemaining();
    ImGui::AlignTextToFramePadding();
    if (remaining > 0) ImGui::TextColored(kWine, "%d skill %s left", remaining, remaining == 1 ? "point" : "points");
    else ImGui::TextColored(kInk, "Starting skills");
    ImGui::SameLine(width - 170.0f);
    if (ImGui::Button("Reset", ImVec2(64, 28)))
    {
        std::fill(gCreator.levels.begin(), gCreator.levels.end(), 1);
        remaining = gCreator.options.skillPointBudget;
    }
    ImGui::SameLine();
    if (ImGui::Button("Suggested", ImVec2(98, 28)))
    {
        gCreator.levels = creator::RecommendedLevels(gCreator.options, gCreator.classIndex);
        remaining = 0;
    }
    // Reserve complete row slots, so the first view never cuts a control in half.
    const int visibleRows = std::max(1, static_cast<int>((ImGui::GetContentRegionAvail().y - 12.0f) / kSkillRowHeight));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8, 8));
    if (resetSkillScroll) { ImGui::SetNextWindowScroll(ImVec2(0, 0)); }
    ImGui::BeginChild("Starting skills", ImVec2(width, visibleRows * kSkillRowHeight + 12.0f),
        ImGuiChildFlags_Borders | ImGuiChildFlags_NavFlattened);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(5, 4));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(6, 4));
    const ImVec2 listPosition = ImGui::GetWindowPos();
    const ImVec2 listSize = ImGui::GetWindowSize();
    ImGui::PushClipRect(ImVec2(listPosition.x + 8, listPosition.y + 8),
        ImVec2(listPosition.x + listSize.x - 8, listPosition.y + listSize.y - 8), true);
    const auto& skills = gCreator.options.classes[gCreator.classIndex].skills;
    for (size_t i = 0; i < skills.size(); ++i)
    {
        ImGui::PushID(static_cast<int>(i));
        const float controlsX = ImGui::GetWindowContentRegionMax().x - 98.0f;
        const std::string& label = skills[i].name;
        const auto textPosition = ImGui::GetCursorScreenPos();
        const auto textSize = ImGui::CalcTextSize(label.c_str());
        ImGui::PushStyleColor(ImGuiCol_Text, skills[i].levelImpacting ? kWine : kInk);
        ImGui::RenderTextEllipsis(ImGui::GetWindowDrawList(), ImVec2(textPosition.x, textPosition.y + 4),
            ImVec2(ImGui::GetWindowPos().x + controlsX - 62, textPosition.y + 24),
            ImGui::GetWindowPos().x + controlsX - 62, label.c_str(), nullptr, &textSize);
        ImGui::PopStyleColor();
        for (int n=0; n<skills[i].maxLevel; ++n)
        {
            Diamond(ImGui::GetWindowDrawList(), {listPosition.x + controlsX - 50 + n * 11, textPosition.y + 12},
                    4.0f, n < gCreator.levels[i] ? IM_COL32(42,99,91,255) : IM_COL32(205,187,148,255));
        }
        ImGui::Dummy(ImVec2(controlsX - ImGui::GetCursorPosX() - 8, 24));
        if (ImGui::IsItemHovered()) { ImGui::SetTooltip("%s%s\nStarting limit: %d", label.c_str(), skills[i].levelImpacting ? " (class skill)" : "", skills[i].maxLevel); }
        ImGui::SameLine(controlsX);
        ImGui::BeginDisabled(gCreator.levels[i] <= 1);
        if (ImGui::Button("-", ImVec2(28, 24))) { --gCreator.levels[i]; ++remaining; }
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::SetCursorPosX(controlsX + 39);
        ImGui::Text("%d", gCreator.levels[i]);
        ImGui::SameLine();
        ImGui::SetCursorPosX(controlsX + 70);
        ImGui::BeginDisabled(remaining <= 0 || gCreator.levels[i] >= skills[i].maxLevel);
        if (ImGui::Button("+", ImVec2(28, 24))) { ++gCreator.levels[i]; --remaining; }
        ImGui::EndDisabled();
        ImGui::PopID();
    }
    ImGui::PopClipRect();
    ImGui::PopStyleVar(2);
    ImGui::EndChild();
    ImGui::PopStyleVar(2);
}
void DrawServerPage()
{
    if (!gCreator.gameServer.empty()) ImGui::TextWrapped("Game server  %s", gCreator.gameServer.c_str());
    ImGui::Spacing();
    ImGui::TextUnformatted("Account service");
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
    ImGui::InputTextWithHint("##account_endpoint", "https://your-server.example", gCreator.endpoint, sizeof(gCreator.endpoint));
    ImGui::PushFont(nullptr, 14);
    ImGui::TextWrapped("Only change this if your host gave you a separate HTTPS address.");
    ImGui::PopFont();
    if (!gCreator.loginEndpoint.empty() && ImGui::Button("Use login server"))
    {
        std::snprintf(gCreator.endpoint, sizeof(gCreator.endpoint), "%s", gCreator.loginEndpoint.c_str());
        gCreator.error.clear();
    }
    if (gCreator.request.Busy()) { ImGui::TextDisabled("Finishing the previous connection..."); }
}
void SubmitCharacter()
{
    const auto form = CurrentForm();
    std::string payload;
    if (creator::BuildPayload(gCreator.options, form, payload, gCreator.error))
    {
        if (gCreator.request.Start(creator::Operation::Create, gCreator.checkedEndpoint, std::move(payload)))
        {
            gCreator.creationPassword = form.password;
            ClearPasswords();
            gCreator.page = Page::Submitting;
        }
        else { gCreator.error = "Unable to start the account connection."; }
    }
    creator::EraseSecret(payload);
}
void DrawFooter()
{
    // Long messages scroll in a bounded region, keeping navigation reachable.
    if (!gCreator.error.empty())
    {
        ImGui::SetCursorPos(ImVec2(24, kMessageTop));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10, 8));
        ImGui::BeginChild("Creator message", ImVec2(kContentWidth, kBodyBottom - kMessageTop), ImGuiChildFlags_Borders);
        ImGui::PushFont(nullptr, 14.0f);
        ImGui::PushStyleColor(ImGuiCol_Text, kWine);
        ImGui::TextWrapped("%s", gCreator.error.c_str());
        ImGui::PopStyleColor();
        ImGui::PopFont();
        ImGui::EndChild();
        ImGui::PopStyleVar();
    }
    ImGui::SetCursorPos(ImVec2(24, 435));
    if (ImGui::Button(gCreator.page == Page::Skills ? "Back" : "Back to login", ImVec2(150, 36)))
    {
        if (gCreator.page == Page::Skills)
        {
            gCreator.page = Page::Identity;
            gCreator.error.clear();
        }
        else
        {
            CloseCreator(true);
            ImGui::CloseCurrentPopup();
        }
    }
    ImGui::SameLine(256);
    if (gCreator.page == Page::Identity)
    {
        if (PrimaryButton("Choose class", ImVec2(208, 36)))
        {
            gCreator.error = creator::ValidateIdentity(CurrentForm());
            if (gCreator.error.empty()) { gCreator.page = Page::Skills; }
        }
    }
    else if (gCreator.page == Page::Skills)
    {
        ImGui::BeginDisabled(PointsRemaining() != 0 || gCreator.request.Busy());
        if (PrimaryButton("Create & play", ImVec2(208, 36))) { SubmitCharacter(); }
        ImGui::EndDisabled();
    }
    else if (gCreator.page == Page::Server)
    {
        ImGui::BeginDisabled(gCreator.request.Busy());
        if (PrimaryButton("Connect", ImVec2(208, 36))) { CheckServer(); }
        ImGui::EndDisabled();
    }
}
}

extern "C" void ncc_SetHeadingFont(void* font) { gCreator.headingFont = static_cast<ImFont*>(font); }
extern "C" int ncc_IsActiveForWindow(int targetWindow)
{
    return gCreator.open && !onLine && targetWindow == tbLogOnWindow;
}
extern "C" void ncc_Cancel(void) { CloseCreator(true); }
extern "C" void ncc_ClearLoginNotice(void) { gCreator.notice.clear(); }
extern "C" int ncc_TakeCreatedLogin(char* name, size_t nameCapacity, char* password, size_t passwordCapacity)
{
    return gCreator.pendingLogin.Take(name, nameCapacity, password, passwordCapacity) ? 1 : 0;
}
extern "C" void ncc_DrawForWindow(int targetWindow, int topInset)
{
    if (targetWindow != tbLogOnWindow || onLine) { return; }
    PollRequest();
    PushTheme();
    ImGui::SetNextWindowPos(ImVec2(20, static_cast<float>(topInset + 408)), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(472, 100), ImGuiCond_Always);
    const auto entryFlags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBackground;
    bool beginRequested = false;
    if (ImGui::Begin("##NativeCreatorEntry", nullptr, entryFlags))
    {
        ImGui::SetCursorPos(ImVec2(100, 2));
        beginRequested = PrimaryButton("Create a Character", {272, 34}, true);
        if (!gCreator.notice.empty())
        {
            const auto position = ImGui::GetWindowPos();
            auto* draw = ImGui::GetWindowDrawList();
            draw->AddRectFilled(ImVec2(position.x + 2, position.y + 39), ImVec2(position.x + 470, position.y + 98), IM_COL32(232, 214, 171, 255), 2.0f);
            draw->AddRect(ImVec2(position.x + 2, position.y + 39), ImVec2(position.x + 470, position.y + 98), IM_COL32(143, 109, 53, 255), 2.0f);
            ImGui::SetCursorPos(ImVec2(12, 45));
            ImGui::PushFont(nullptr, 13.0f);
            ImGui::TextWrapped("%s", gCreator.notice.c_str());
            ImGui::PopFont();
        }
    }
    ImGui::End();
    if (beginRequested) { OpenCreator(); }
    // The shared popup ID scope retains modal focus, while removing all dialog
    // chrome makes this the next game screen rather than a utility window.
    ImGui::SetNextWindowPos(ImVec2(12, static_cast<float>(topInset + 12)), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(488, 488), ImGuiCond_Always);
    if (ImGui::BeginPopupModal("Create a character", nullptr,
        ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings))
    {
        if (!gCreator.open) { ImGui::CloseCurrentPopup(); }
        else
        {
            if (gCreator.resetBodyScroll || gCreator.page != gCreator.renderedPage)
            {
                // Page actions replace widget IDs. Start navigation on a live
                // item rather than leaving Tab anchored to the vanished action.
                ImGui::FocusWindow(ImGui::GetCurrentWindow());
                ImGui::NavInitWindow(ImGui::GetCurrentWindow(), true);
            }
            DrawHeader();
            ImGui::SetCursorPos(ImVec2(24, kBodyTop));
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
            const float bodyBottom = gCreator.error.empty() ? kBodyBottom : kMessageTop - 8.0f;
            ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0, 0, 0, 0));
            if (gCreator.resetBodyScroll || gCreator.page != gCreator.renderedPage)
            {
                ImGui::SetNextWindowScroll(ImVec2(0, 0));
            }
            ImGui::BeginChild("Creator body", ImVec2(kContentWidth, bodyBottom - kBodyTop), ImGuiChildFlags_NavFlattened);
            ImGui::PopStyleColor();
            gCreator.renderedPage = gCreator.page;
            gCreator.resetBodyScroll = false;
            switch (gCreator.page)
            {
                case Page::Server: DrawServerPage(); break;
                case Page::Loading:
                    ImGui::PushFont(gCreator.headingFont, 26.0f);
                    ImGui::TextColored(kWine, "Connecting...");
                    ImGui::PopFont();
                    break;
                case Page::Identity: DrawIdentityPage(); break;
                case Page::Skills: DrawSkillsPage(); break;
                case Page::Submitting:
                    ImGui::PushFont(gCreator.headingFont, 26.0f);
                    ImGui::TextColored(kWine, "Creating your character...");
                    ImGui::PopFont();
                    ImGui::Spacing();
                    ImGui::TextWrapped("If interrupted, try signing in before creating again.");
                    break;
            }
            ImGui::EndChild();
            ImGui::PopStyleVar();
            DrawFooter();
            if (ImGui::IsKeyPressed(ImGuiKey_Escape))
            {
                CloseCreator(true);
                ImGui::CloseCurrentPopup();
            }
        }
        ImGui::EndPopup();
    }
    PopTheme();
}
