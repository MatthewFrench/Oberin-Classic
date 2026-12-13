#include "NetworkThrottlePolicy.h"
#include <stddef.h>

static int nwth_NormalizePlayerSlot(int slot, int maxPlayers)
{
    if (maxPlayers <= 1)
        return 0;

    if (slot <= 0 || slot >= maxPlayers)
        return 1;

    return slot;
}

uint64_t nwth_ComputePerPlayerSliceBudgetUs(uint64_t messagePumpBudgetUs,
                                            int connectedPlayerCount,
                                            uint64_t minSliceBudgetUs)
{
    const uint64_t safeConnectedCount = connectedPlayerCount > 0 ? (uint64_t)connectedPlayerCount : 1ULL;
    uint64_t sliceBudgetUs = messagePumpBudgetUs / safeConnectedCount;

    if (sliceBudgetUs < minSliceBudgetUs)
        sliceBudgetUs = minSliceBudgetUs;

    return sliceBudgetUs;
}

bool nwth_RecordOverflowStrikeAndShouldKick(NetworkThrottleOverflowTracker *tracker,
                                            unsigned long nowTick,
                                            unsigned long overflowWindowTicks,
                                            int overflowKickThreshold)
{
    if (tracker == NULL || overflowKickThreshold <= 0)
        return false;

    if (tracker->lastOverflowTick == 0 || (nowTick - tracker->lastOverflowTick) > overflowWindowTicks)
    {
        tracker->overflowStrikes = 1;
    }
    else if (tracker->overflowStrikes < 255)
    {
        tracker->overflowStrikes++;
    }

    tracker->lastOverflowTick = nowTick;
    return tracker->overflowStrikes >= overflowKickThreshold;
}

bool nwth_QueueHasFatalAge(uint16_t queuedCount,
                           unsigned long oldestQueuedTick,
                           unsigned long nowTick,
                           unsigned long maxAgeTicks,
                           uint16_t queueCapacityPerPlayer)
{
    if (queuedCount == 0 || oldestQueuedTick == 0)
        return false;

    if ((nowTick - oldestQueuedTick) < maxAgeTicks)
        return false;

    return queuedCount >= (queueCapacityPerPlayer / 2);
}

bool nwth_ShouldDeferIncomingMessage(uint16_t queuedCount,
                                     uint64_t playerSpentUs,
                                     bool overloadMode,
                                     uint64_t perPlayerSliceBudgetUs)
{
    const bool playerAlreadyQueued = queuedCount > 0;
    const bool playerExceededSlice = overloadMode && playerSpentUs >= perPlayerSliceBudgetUs;
    return playerAlreadyQueued || playerExceededSlice;
}

bool nwth_UpdateOverloadMode(bool overloadMode,
                             uint64_t averagePumpDurationUs,
                             int sampleCount,
                             uint64_t messagePumpBudgetUs,
                             uint32_t backlog,
                             int backlogEnableThreshold,
                             int backlogDisableThreshold)
{
    const uint64_t enableThresholdUs = (messagePumpBudgetUs * 85ULL) / 100ULL;
    const uint64_t disableThresholdUs = (messagePumpBudgetUs * 60ULL) / 100ULL;

    if (!overloadMode)
    {
        if ((sampleCount >= 4 && averagePumpDurationUs >= enableThresholdUs) ||
            backlog >= (uint32_t)backlogEnableThreshold)
        {
            return true;
        }

        return false;
    }

    if ((averagePumpDurationUs <= disableThresholdUs || sampleCount < 4) &&
        backlog <= (uint32_t)backlogDisableThreshold)
    {
        return false;
    }

    return true;
}

void nwth_InitRoundRobinCursor(NetworkThrottleRoundRobinCursor *cursor,
                               int roundRobinStartSlot,
                               int maxPlayers)
{
    if (cursor == NULL)
        return;

    cursor->maxPlayers = maxPlayers;
    cursor->nextPlayerSlot = nwth_NormalizePlayerSlot(roundRobinStartSlot, maxPlayers);
    cursor->scannedWithoutProgress = 0;
}

bool nwth_SelectDeferredPlayerSlot(NetworkThrottleRoundRobinCursor *cursor,
                                   const uint16_t *queuedCounts,
                                   const uint64_t *playerSpentUs,
                                   bool overloadMode,
                                   uint64_t perPlayerSliceBudgetUs,
                                   int *outPlayerSlot,
                                   bool *outCanProcess)
{
    const int maxPlayers = (cursor != NULL) ? cursor->maxPlayers : 0;

    if (cursor == NULL || queuedCounts == NULL || playerSpentUs == NULL ||
        outPlayerSlot == NULL || outCanProcess == NULL || maxPlayers <= 1)
    {
        return false;
    }

    while (cursor->scannedWithoutProgress < (maxPlayers - 1))
    {
        const int playerSlot = nwth_NormalizePlayerSlot(cursor->nextPlayerSlot, maxPlayers);
        cursor->nextPlayerSlot = playerSlot + 1;
        if (cursor->nextPlayerSlot >= maxPlayers)
            cursor->nextPlayerSlot = 1;

        if (queuedCounts[playerSlot] == 0)
        {
            cursor->scannedWithoutProgress++;
            continue;
        }

        *outPlayerSlot = playerSlot;

        if (!overloadMode || playerSpentUs[playerSlot] < perPlayerSliceBudgetUs)
        {
            *outCanProcess = true;
            cursor->scannedWithoutProgress = 0;
        }
        else
        {
            *outCanProcess = false;
            cursor->scannedWithoutProgress++;
        }

        return true;
    }

    return false;
}

int nwth_GetRoundRobinStart(const NetworkThrottleRoundRobinCursor *cursor)
{
    if (cursor == NULL)
        return 1;

    return nwth_NormalizePlayerSlot(cursor->nextPlayerSlot, cursor->maxPlayers);
}
