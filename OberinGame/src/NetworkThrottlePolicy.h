#ifndef _NETWORK_THROTTLE_POLICY_H
#define _NETWORK_THROTTLE_POLICY_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Policy-only network throttle helpers shared by runtime code and isolated tests.
// This module intentionally contains no OpenPlay/game globals so harness tests can
// validate overload and abuse behavior without booting full server startup.

typedef struct NetworkThrottleOverflowTracker
{
    unsigned long lastOverflowTick;
    uint8_t overflowStrikes;
} NetworkThrottleOverflowTracker;

typedef struct NetworkThrottleRoundRobinCursor
{
    int nextPlayerSlot;
    int scannedWithoutProgress;
    int maxPlayers;
} NetworkThrottleRoundRobinCursor;

uint64_t nwth_ComputePerPlayerSliceBudgetUs(uint64_t messagePumpBudgetUs,
                                            int connectedPlayerCount,
                                            uint64_t minSliceBudgetUs);

bool nwth_RecordOverflowStrikeAndShouldKick(NetworkThrottleOverflowTracker *tracker,
                                            unsigned long nowTick,
                                            unsigned long overflowWindowTicks,
                                            int overflowKickThreshold);

bool nwth_QueueHasFatalAge(uint16_t queuedCount,
                           unsigned long oldestQueuedTick,
                           unsigned long nowTick,
                           unsigned long maxAgeTicks,
                           uint16_t queueCapacityPerPlayer);

bool nwth_ShouldDeferIncomingMessage(uint16_t queuedCount,
                                     uint64_t playerSpentUs,
                                     bool overloadMode,
                                     uint64_t perPlayerSliceBudgetUs);

bool nwth_UpdateOverloadMode(bool overloadMode,
                             uint64_t averagePumpDurationUs,
                             int sampleCount,
                             uint64_t messagePumpBudgetUs,
                             uint32_t backlog,
                             int backlogEnableThreshold,
                             int backlogDisableThreshold);

void nwth_InitRoundRobinCursor(NetworkThrottleRoundRobinCursor *cursor,
                               int roundRobinStartSlot,
                               int maxPlayers);

bool nwth_SelectDeferredPlayerSlot(NetworkThrottleRoundRobinCursor *cursor,
                                   const uint16_t *queuedCounts,
                                   const uint64_t *playerSpentUs,
                                   bool overloadMode,
                                   uint64_t perPlayerSliceBudgetUs,
                                   int *outPlayerSlot,
                                   bool *outCanProcess);

int nwth_GetRoundRobinStart(const NetworkThrottleRoundRobinCursor *cursor);

#ifdef __cplusplus
}
#endif

#endif
