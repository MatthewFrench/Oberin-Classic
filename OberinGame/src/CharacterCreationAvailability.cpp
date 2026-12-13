// Keeps Character Creator availability as a live process-owned state while
// persisting changes to the historical "CC Status" file for restart restore.

#include "CharacterCreationAvailability.h"

#include "RuntimePaths.h"

#include <atomic>
#include <cerrno>
#include <cstdio>
#include <mutex>

namespace
{

constexpr const char* kCharacterCreatorStatusPath = "CC Status";

std::atomic<bool> gCharacterCreatorEnabled(false);
std::atomic<bool> gCharacterCreatorStateLoaded(false);
std::mutex gCharacterCreatorStateMutex;

bool ccavail_ReadPersistedState(void)
{
    FILE* stream = rp_FOpen(kCharacterCreatorStatusPath, "r", __func__);
    if (stream == nullptr)
    {
        return false;
    }

    fclose(stream);
    return true;
}

void ccavail_SetLoadedState(bool enabled)
{
    gCharacterCreatorEnabled.store(enabled, std::memory_order_release);
    gCharacterCreatorStateLoaded.store(true, std::memory_order_release);
}

void ccavail_EnsureLoaded(void)
{
    if (gCharacterCreatorStateLoaded.load(std::memory_order_acquire))
    {
        return;
    }

    std::lock_guard<std::mutex> guard(gCharacterCreatorStateMutex);
    if (!gCharacterCreatorStateLoaded.load(std::memory_order_relaxed))
    {
        ccavail_SetLoadedState(ccavail_ReadPersistedState());
    }
}

int ccavail_PersistState(bool enabled)
{
    if (enabled)
    {
        FILE* stream = rp_FOpen(kCharacterCreatorStatusPath, "w", __func__);
        if (stream == nullptr)
        {
            return 1;
        }

        if (fputs("On", stream) == EOF)
        {
            fclose(stream);
            return 1;
        }

        if (fclose(stream) != 0)
        {
            return 1;
        }

        return 0;
    }

    if (rp_Remove(kCharacterCreatorStatusPath, __func__) != 0 && errno != ENOENT)
    {
        return 1;
    }

    return 0;
}

} // namespace

extern "C" void ccavail_LoadPersistedState(void)
{
    std::lock_guard<std::mutex> guard(gCharacterCreatorStateMutex);
    ccavail_SetLoadedState(ccavail_ReadPersistedState());
}

extern "C" int ccavail_IsEnabled(void)
{
    ccavail_EnsureLoaded();
    return gCharacterCreatorEnabled.load(std::memory_order_acquire) ? 1 : 0;
}

extern "C" int ccavail_SetEnabled(int enabled)
{
    const bool enabledBool = enabled != 0;

    ccavail_EnsureLoaded();

    std::lock_guard<std::mutex> guard(gCharacterCreatorStateMutex);
    if (ccavail_PersistState(enabledBool) != 0)
    {
        return 1;
    }

    ccavail_SetLoadedState(enabledBool);
    return 0;
}
