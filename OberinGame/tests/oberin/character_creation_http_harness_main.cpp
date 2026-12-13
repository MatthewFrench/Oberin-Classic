#include <atomic>
#include <csignal>
#include <chrono>
#include <thread>

extern "C" {
#include "CharacterCreationHttpService.h"
#include "CharacterCreationAvailability.h"
}

namespace
{

std::atomic<bool> gKeepRunning(true);

void HandleSignal(int)
{
    gKeepRunning.store(false);
}

} // namespace

extern "C" int fi_IsCharacterCreatorUp(void)
{
    return ccavail_IsEnabled();
}

extern "C" int pl_GetOnlinePlayerCount(void)
{
    return 0;
}

int main()
{
    std::signal(SIGINT, HandleSignal);
    std::signal(SIGTERM, HandleSignal);

    // Mirror the real server startup contract for Character Creator
    // availability without booting the full world/runtime stack.
    ccavail_LoadPersistedState();
    ccsvc_Start();

    while (gKeepRunning.load())
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    ccsvc_Stop();
    return 0;
}
