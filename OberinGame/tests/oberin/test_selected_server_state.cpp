#include <catch2/catch_test_macros.hpp>

#include <string>

extern "C" {
#include "SelectedServerState.h"
}

namespace
{

int gSelectedServerStateDidChangeCount = 0;
SelectedServerState gLastChangedSelectedServerState = {};

extern "C" void RecordSelectedServerStateChange(const SelectedServerState *state)
{
    ++gSelectedServerStateDidChangeCount;
    if (state == nullptr)
    {
        gLastChangedSelectedServerState = {};
        return;
    }

    gLastChangedSelectedServerState = *state;
}

struct ScopedSelectedServerStateDidChangeCallback
{
    ScopedSelectedServerStateDidChangeCallback()
    {
        gSelectedServerStateDidChangeCount = 0;
        gLastChangedSelectedServerState = {};
        ss_SetSelectedServerStateDidChangeCallback(RecordSelectedServerStateChange);
    }

    ~ScopedSelectedServerStateDidChangeCallback()
    {
        ss_SetSelectedServerStateDidChangeCallback(nullptr);
        gSelectedServerStateDidChangeCount = 0;
        gLastChangedSelectedServerState = {};
    }
};

SelectedServerState ReadCurrentSelectedServerState()
{
    SelectedServerState state = {};
    ss_GetSelectedServerState(&state);
    return state;
}

} // namespace

TEST_CASE("Selected server state setter clears custom state for named selections", "[oberin][selected_server][unit]")
{
    CHECK(sizeof(SelectedServerState) == (sizeof(int32_t) + (kStringLength * 2)));

    ss_SetSelectedServerState(true, "", "ws://127.0.0.1:44777/gateway");
    ss_SetSelectedServerState(false, "development", "");

    const SelectedServerState state = ReadCurrentSelectedServerState();
    CHECK(state.isCustom == false);
    CHECK(std::string(state.selectedServerId) == "development");
    CHECK(std::string(state.customConnectionText).empty());
}

TEST_CASE("Selected server state setter preserves the blank Other state", "[oberin][selected_server][unit]")
{
    ss_SetSelectedServerState(false, "development", "");
    ss_SetSelectedServerState(true, "", "");

    const SelectedServerState state = ReadCurrentSelectedServerState();
    CHECK(state.isCustom == true);
    CHECK(std::string(state.selectedServerId).empty());
    CHECK(std::string(state.customConnectionText).empty());
}

TEST_CASE("Selected server state setter preserves exact custom text", "[oberin][selected_server][unit]")
{
    ss_SetSelectedServerState(true, "", "ws://127.0.0.1:44777/gateway");

    const SelectedServerState state = ReadCurrentSelectedServerState();
    CHECK(state.isCustom == true);
    CHECK(std::string(state.selectedServerId).empty());
    CHECK(std::string(state.customConnectionText) == "ws://127.0.0.1:44777/gateway");
}

TEST_CASE("Persisted selected server helper maps explicit custom draft into runtime state", "[oberin][selected_server][unit]")
{
    ss_ApplyPersistedSelectedServerState(true, "", "");

    const SelectedServerState state = ReadCurrentSelectedServerState();
    CHECK(state.isCustom == true);
    CHECK(std::string(state.selectedServerId).empty());
    CHECK(std::string(state.customConnectionText).empty());
}

TEST_CASE("Persisted selected server helper keeps legacy flat custom values usable", "[oberin][selected_server][unit]")
{
    ss_ApplyPersistedSelectedServerState(false, "", "localhost");

    const SelectedServerState state = ReadCurrentSelectedServerState();
    CHECK(state.isCustom == true);
    CHECK(std::string(state.selectedServerId).empty());
    CHECK(std::string(state.customConnectionText) == "localhost");
}

TEST_CASE("Persisted selected server copies preserve runtime invariants", "[oberin][selected_server][unit]")
{
    int32_t isCustom = 0;
    char selectedServerId[kStringLength];
    char customConnectionText[kStringLength];

    ss_SetSelectedServerState(false, "modern", "");
    ss_CopyPersistedSelectedServerState(&isCustom,
                                        selectedServerId,
                                        sizeof(selectedServerId),
                                        customConnectionText,
                                        sizeof(customConnectionText));

    CHECK(isCustom == 0);
    CHECK(std::string(selectedServerId) == "modern");
    CHECK(std::string(customConnectionText).empty());

    ss_SetSelectedServerState(true, "", "");
    ss_CopyPersistedSelectedServerState(&isCustom,
                                        selectedServerId,
                                        sizeof(selectedServerId),
                                        customConnectionText,
                                        sizeof(customConnectionText));

    CHECK(isCustom == 1);
    CHECK(std::string(selectedServerId).empty());
    CHECK(std::string(customConnectionText).empty());
}

TEST_CASE("Selected server semantic setters notify the runtime-owned change callback", "[oberin][selected_server][unit]")
{
    ScopedSelectedServerStateDidChangeCallback scopedCallback;
    ss_ApplyPersistedSelectedServerState(false, "", "");

    ss_SetSelectedServerState(false, "modern", "");
    CHECK(gSelectedServerStateDidChangeCount == 1);
    CHECK(std::string(gLastChangedSelectedServerState.selectedServerId) == "modern");
    CHECK(std::string(gLastChangedSelectedServerState.customConnectionText).empty());

    ss_SetSelectedServerState(false, "modern", "");
    CHECK(gSelectedServerStateDidChangeCount == 1);

    ss_SetSelectedServerState(true, "", "ws://127.0.0.1:44777/gateway");
    CHECK(gSelectedServerStateDidChangeCount == 2);
    CHECK(gLastChangedSelectedServerState.isCustom == true);
    CHECK(std::string(gLastChangedSelectedServerState.selectedServerId).empty());
    CHECK(std::string(gLastChangedSelectedServerState.customConnectionText) == "ws://127.0.0.1:44777/gateway");
}

TEST_CASE("Persisted selected server apply helper does not notify the runtime-owned change callback", "[oberin][selected_server][unit]")
{
    ScopedSelectedServerStateDidChangeCallback scopedCallback;
    ss_ApplyPersistedSelectedServerState(false, "", "");

    ss_ApplyPersistedSelectedServerState(false, "development", "");
    CHECK(gSelectedServerStateDidChangeCount == 0);

    const SelectedServerState state = ReadCurrentSelectedServerState();
    CHECK(state.isCustom == false);
    CHECK(std::string(state.selectedServerId) == "development");
    CHECK(std::string(state.customConnectionText).empty());
}
