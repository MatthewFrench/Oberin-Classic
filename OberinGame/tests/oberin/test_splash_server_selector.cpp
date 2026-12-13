#include <catch2/catch_test_macros.hpp>

#include <cstdio>
#include <string>

#include "SplashServerSelector.h"

namespace
{

SplashServerSelectorControl MakeSelector(char *resolvedConnectionValue, size_t resolvedConnectionValueSize)
{
    SplashServerSelectorControl control = {};
    splashServerSelector_Init(&control, resolvedConnectionValue, resolvedConnectionValueSize, 96, 2);
    return control;
}

} // namespace

TEST_CASE("Pending named splash selection stays visible while placeholder options are still present",
          "[oberin][splash][server_selector]")
{
    char resolvedConnectionValue[kStringLength] = "";
    SplashServerSelectorControl control = MakeSelector(resolvedConnectionValue, sizeof(resolvedConnectionValue));
    char label[kStringLength] = "";
    char selectedServerId[kStringLength] = "";

    splashServerSelector_AddOption(&control, "Loading server list...", "", "", "", 44777, false);
    splashServerSelector_AddOption(&control, "Other", "", "", "", 44777, true);
    splashServerSelector_SetCurrentSelectedServerId(&control, "development");
    splashServerSelector_SyncSelectionFromCurrentValue(&control);
    splashServerSelector_CopyDisplayedSelectionForTelemetry(&control,
                                                           label,
                                                           sizeof(label),
                                                           selectedServerId,
                                                           sizeof(selectedServerId));

    CHECK(splashServerSelector_GetSelectedOptionIndex(&control) == 0);
    CHECK(splashServerSelector_HasPendingSelectedServerResolution(&control) == true);
    CHECK(std::string(label) == "development");
    CHECK(std::string(selectedServerId) == "development");
}

TEST_CASE("Published named splash selection binds to the matching option and resolved host",
          "[oberin][splash][server_selector]")
{
    char resolvedConnectionValue[kStringLength] = "";
    SplashServerSelectorControl control = MakeSelector(resolvedConnectionValue, sizeof(resolvedConnectionValue));
    char label[kStringLength] = "";
    char selectedServerId[kStringLength] = "";

    splashServerSelector_AddOption(&control, "Development", "", "development", "ws://localhost:3000/server/development", 44777, false);
    splashServerSelector_AddOption(&control, "Other", "", "", "", 44777, true);
    splashServerSelector_SetCurrentSelectedServerId(&control, "development");
    splashServerSelector_SyncSelectionFromCurrentValue(&control);
    splashServerSelector_CopyDisplayedSelectionForTelemetry(&control,
                                                           label,
                                                           sizeof(label),
                                                           selectedServerId,
                                                           sizeof(selectedServerId));

    CHECK(splashServerSelector_GetSelectedOptionIndex(&control) == 0);
    CHECK(std::string(splashServerSelector_GetResolvedConnectionValue(&control)) == "ws://localhost:3000/server/development");
    CHECK(splashServerSelector_GetSelectedServerTcpPort(&control) == 44777);
    CHECK(std::string(label) == "Development");
    CHECK(std::string(selectedServerId) == "development");
}

TEST_CASE("Unresolved named splash selection resets to the first published option",
          "[oberin][splash][server_selector]")
{
    char resolvedConnectionValue[kStringLength] = "";
    SplashServerSelectorControl control = MakeSelector(resolvedConnectionValue, sizeof(resolvedConnectionValue));

    splashServerSelector_AddOption(&control, "Development", "", "development", "ws://localhost:3000/server/development", 44777, false);
    splashServerSelector_AddOption(&control, "Classic", "", "classic", "ws://localhost:3000/server/classic", 43777, false);
    splashServerSelector_AddOption(&control, "Other", "", "", "", 44777, true);
    splashServerSelector_SetCurrentSelectedServerId(&control, "missing-server");
    splashServerSelector_SyncSelectionFromCurrentValue(&control);

    CHECK(std::string(splashServerSelector_GetCurrentSelectedServerId(&control)) == "development");
    CHECK(splashServerSelector_GetSelectedOptionIndex(&control) == 0);
    CHECK(std::string(splashServerSelector_GetResolvedConnectionValue(&control)) == "ws://localhost:3000/server/development");
}

TEST_CASE("Custom host editing is owned by the selector instance",
          "[oberin][splash][server_selector]")
{
    char resolvedConnectionValue[kStringLength] = "";
    SplashServerSelectorControl control = MakeSelector(resolvedConnectionValue, sizeof(resolvedConnectionValue));
    SelectedServerState semanticSelection = {};

    splashServerSelector_AddOption(&control, "Development", "", "development", "ws://localhost:3000/server/development", 44777, false);
    splashServerSelector_AddOption(&control, "Other", "", "", "", 44777, true);
    splashServerSelector_SelectOptionIndex(&control, 1);

    REQUIRE(splashServerSelector_AppendCustomHostCharacter(&control, 'a') == true);
    REQUIRE(splashServerSelector_AppendCustomHostCharacter(&control, 'b') == true);
    splashServerSelector_CopySemanticSelection(&control, &semanticSelection);

    CHECK(splashServerSelector_IsUsingCustomHost(&control) == true);
    CHECK(std::string(splashServerSelector_GetCustomServerHost(&control)) == "ab");
    CHECK(std::string(splashServerSelector_GetResolvedConnectionValue(&control)) == "ab");
    CHECK(semanticSelection.isCustom == true);
    CHECK(std::string(semanticSelection.customConnectionText) == "ab");
    CHECK(std::string(semanticSelection.selectedServerId).empty());
}

TEST_CASE("Empty splash selection falls back to the first published option after rebuild",
          "[oberin][splash][server_selector]")
{
    char resolvedConnectionValue[kStringLength] = "";
    SplashServerSelectorControl control = MakeSelector(resolvedConnectionValue, sizeof(resolvedConnectionValue));

    splashServerSelector_AddOption(&control, "Development 1", "", "development", "ws://localhost:3000/server/development", 44777, false);
    splashServerSelector_AddOption(&control, "Development 2", "", "development-2", "ws://127.0.0.1:44778/", 44777, false);
    splashServerSelector_AddOption(&control, "Other", "", "", "", 44777, true);
    splashServerSelector_SyncSelectionFromCurrentValue(&control);

    CHECK(splashServerSelector_GetSelectedOptionIndex(&control) == 0);
    CHECK(std::string(splashServerSelector_GetCurrentSelectedServerId(&control)) == "development");
    CHECK(std::string(splashServerSelector_GetResolvedConnectionValue(&control)) == "ws://localhost:3000/server/development");
}

TEST_CASE("First launch offers Local Server and Other without a server directory",
          "[oberin][splash][server_selector]")
{
    char host[kStringLength] = "";
    auto selector = MakeSelector(host, sizeof(host));
    splashServerSelector_SetLoginOptions(&selector, nullptr, 0);
    splashServerSelector_SyncSelectionFromCurrentValue(&selector);
    REQUIRE(splashServerSelector_GetOptionCount(&selector) == 2);
    CHECK(std::string(selector.options[0].label) == "Local Server");
    CHECK(std::string(selector.options[1].label) == "Other");
    CHECK_FALSE(splashServerSelector_IsUsingCustomHost(&selector));
    CHECK(std::string(host) == "127.0.0.1");
    CHECK(splashServerSelector_GetSelectedServerTcpPort(&selector) == 44777);

    TRect full{}, compact{}, field{};
    splashServerSelector_GetDropdownRect(&selector, &full);
    splashServerSelector_SelectOptionIndex(&selector, 1);
    splashServerSelector_SyncSelectionFromCurrentValue(&selector);
    REQUIRE(splashServerSelector_IsUsingCustomHost(&selector));
    CHECK(std::string(host).empty());
    splashServerSelector_GetDropdownRect(&selector, &compact);
    splashServerSelector_GetHostRect(&selector, &field);
    CHECK(compact.right < field.left);
    CHECK(full.right == field.right);
    for (char c : std::string("world.example:45678"))
        REQUIRE(splashServerSelector_AppendCustomHostCharacter(&selector, c));
    CHECK(std::string(host) == "world.example:45678");

    splashServerSelector_SelectOptionIndex(&selector, 0);
    splashServerSelector_SyncSelectionFromCurrentValue(&selector);
    SelectedServerState selected{};
    splashServerSelector_CopySemanticSelection(&selector, &selected);
    CHECK_FALSE(selected.isCustom);
    CHECK(selected.customConnectionText[0] == 0);
    CHECK(selected.selectedServerId[0] == 0);
    CHECK(std::string(host) == "127.0.0.1");
    splashServerSelector_SelectOptionIndex(&selector, 1);
    CHECK(std::string(host) == "world.example:45678");
}

TEST_CASE("Saved Other addresses remain editable even when blank or identical to a listed host",
          "[oberin][splash][server_selector]")
{
    char host[kStringLength] = "";
    auto selector = MakeSelector(host, sizeof(host));
    const sdbsvcSplashServerOption published{"Example", "", "world", "world.example", 45678};
    for (const char* address : {"", "127.0.0.1", "localhost:45777", "world.example"})
    {
        SelectedServerState saved{1, "", ""};
        std::snprintf(saved.customConnectionText, sizeof(saved.customConnectionText), "%s", address);
        splashServerSelector_SetLoginOptions(&selector, &published, 1);
        splashServerSelector_RefreshDisplayStateFromRuntime(&selector, &saved, nullptr, nullptr);
        splashServerSelector_SyncSelectionFromCurrentValue(&selector);
        CHECK(splashServerSelector_IsUsingCustomHost(&selector));
        CHECK(std::string(host) == address);
        CHECK(splashServerSelector_GetSelectedServerTcpPort(&selector) == 44777);
    }
}

TEST_CASE("Local Server coexists with a full directory and never replaces pending named selections",
          "[oberin][splash][server_selector]")
{
    char host[kStringLength] = "";
    auto selector = MakeSelector(host, sizeof(host));
    sdbsvcSplashServerOption published[kSplashServerSelectorOptionCapacity]{};
    for (auto& entry : published)
        entry = {"Example", "", "world", "world.example", 45678};
    splashServerSelector_SetLoginOptions(&selector, published, kSplashServerSelectorOptionCapacity);
    splashServerSelector_SyncSelectionFromCurrentValue(&selector);
    REQUIRE(selector.optionCount == kSplashServerSelectorOptionCapacity);
    CHECK(selector.selectedOptionIndex == 0);
    CHECK(selector.options[selector.optionCount - 1].isOther);
    TRect menu{}, other{}, dropdown{};
    splashServerSelector_GetDropdownMenuRect(&selector, &menu);
    splashServerSelector_GetDropdownItemRect(&selector, selector.optionCount - 1, &other);
    splashServerSelector_GetDropdownRect(&selector, &dropdown);
    CHECK(menu.top >= 0);
    CHECK(other.bottom == menu.bottom);
    CHECK(menu.bottom < dropdown.top);
    CHECK(std::string(host) == "127.0.0.1");

    SelectedServerState saved{0, "world", ""};
    splashServerSelector_SetLoginOptions(&selector, nullptr, 0);
    splashServerSelector_RefreshDisplayStateFromRuntime(&selector, &saved, nullptr, nullptr);
    splashServerSelector_SyncSelectionFromCurrentValue(&selector);
    CHECK(splashServerSelector_HasPendingSelectedServerResolution(&selector));
    CHECK(std::string(host).empty());
    splashServerSelector_SetLoginOptions(&selector, published, 1);
    splashServerSelector_SyncSelectionFromCurrentValue(&selector);
    CHECK(selector.selectedOptionIndex == 1);
    CHECK(std::string(host) == "world.example");
    CHECK(splashServerSelector_GetSelectedServerTcpPort(&selector) == 45678);
}
