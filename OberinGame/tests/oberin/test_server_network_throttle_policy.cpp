#include <chrono>
#include <cstdint>
#include <vector>

#include <catch2/catch_test_macros.hpp>

extern "C"
{
#include "NetworkThrottlePolicy.h"
}

TEST_CASE("Per-player slice budget is average-share with 1ms floor and no max clamp", "[oberin][network][throttle][harness]")
{
    const uint64_t budgetUs = 50001ULL;

    CHECK(nwth_ComputePerPlayerSliceBudgetUs(budgetUs, 1, 1000ULL) == budgetUs);
    CHECK(nwth_ComputePerPlayerSliceBudgetUs(budgetUs, 5, 1000ULL) == (budgetUs / 5ULL));
    CHECK(nwth_ComputePerPlayerSliceBudgetUs(500ULL, 300, 1000ULL) == 1000ULL);
    CHECK(nwth_ComputePerPlayerSliceBudgetUs(30000ULL, 0, 1000ULL) == 30000ULL);
}

TEST_CASE("Overflow strikes accumulate in-window and reset outside window", "[oberin][network][throttle][harness]")
{
    NetworkThrottleOverflowTracker tracker = {};

    CHECK_FALSE(nwth_RecordOverflowStrikeAndShouldKick(&tracker, 100, 120, 5));
    CHECK(tracker.overflowStrikes == 1);
    CHECK(tracker.lastOverflowTick == 100);

    CHECK_FALSE(nwth_RecordOverflowStrikeAndShouldKick(&tracker, 150, 120, 5));
    CHECK(tracker.overflowStrikes == 2);

    CHECK_FALSE(nwth_RecordOverflowStrikeAndShouldKick(&tracker, 200, 120, 5));
    CHECK_FALSE(nwth_RecordOverflowStrikeAndShouldKick(&tracker, 250, 120, 5));
    CHECK(nwth_RecordOverflowStrikeAndShouldKick(&tracker, 300, 120, 5));
    CHECK(tracker.overflowStrikes == 5);

    CHECK_FALSE(nwth_RecordOverflowStrikeAndShouldKick(&tracker, 500, 120, 5));
    CHECK(tracker.overflowStrikes == 1);
}

TEST_CASE("Deferred queue fatal-age guard requires both age and backlog depth", "[oberin][network][throttle][harness]")
{
    const uint16_t capacity = 96;
    const unsigned long maxAgeTicks = 60 * 5;

    CHECK_FALSE(nwth_QueueHasFatalAge(0, 100, 600, maxAgeTicks, capacity));
    CHECK_FALSE(nwth_QueueHasFatalAge(10, 0, 600, maxAgeTicks, capacity));
    CHECK_FALSE(nwth_QueueHasFatalAge(10, 100, 350, maxAgeTicks, capacity));
    CHECK_FALSE(nwth_QueueHasFatalAge((capacity / 2) - 1, 100, 500, maxAgeTicks, capacity));
    CHECK(nwth_QueueHasFatalAge(capacity / 2, 100, 500, maxAgeTicks, capacity));
}

TEST_CASE("Incoming-message defer policy gates queued and over-slice players", "[oberin][network][throttle][harness]")
{
    const uint64_t sliceUs = 1000ULL;

    CHECK_FALSE(nwth_ShouldDeferIncomingMessage(0, sliceUs - 1, true, sliceUs));
    CHECK(nwth_ShouldDeferIncomingMessage(1, 0, true, sliceUs));
    CHECK(nwth_ShouldDeferIncomingMessage(0, sliceUs, true, sliceUs));
    CHECK_FALSE(nwth_ShouldDeferIncomingMessage(0, sliceUs * 10, false, sliceUs));
}

TEST_CASE("Overload mode toggles with hysteresis from average duration and backlog", "[oberin][network][throttle][harness]")
{
    const uint64_t budgetUs = 50001ULL;
    const uint64_t enableThresholdUs = (budgetUs * 85ULL) / 100ULL;
    const uint64_t disableThresholdUs = (budgetUs * 60ULL) / 100ULL;

    CHECK_FALSE(nwth_UpdateOverloadMode(false, enableThresholdUs - 1, 4, budgetUs, 127, 128, 32));
    CHECK(nwth_UpdateOverloadMode(false, enableThresholdUs, 4, budgetUs, 0, 128, 32));
    CHECK(nwth_UpdateOverloadMode(false, 0, 1, budgetUs, 128, 128, 32));

    CHECK(nwth_UpdateOverloadMode(true, disableThresholdUs + 1, 4, budgetUs, 32, 128, 32));
    CHECK(nwth_UpdateOverloadMode(true, disableThresholdUs, 4, budgetUs, 33, 128, 32));
    CHECK_FALSE(nwth_UpdateOverloadMode(true, disableThresholdUs, 4, budgetUs, 32, 128, 32));
}

TEST_CASE("Round-robin selector alternates queued players and preserves fairness", "[oberin][network][throttle][harness]")
{
    constexpr int maxPlayers = 6;
    uint16_t queuedCounts[maxPlayers] = {};
    uint64_t playerSpentUs[maxPlayers] = {};
    NetworkThrottleRoundRobinCursor cursor = {};
    std::vector<int> servicedSlots;

    queuedCounts[1] = 2;
    queuedCounts[3] = 2;
    nwth_InitRoundRobinCursor(&cursor, 1, maxPlayers);

    for (int i = 0; i < 4; i++)
    {
        int playerSlot = 0;
        bool canProcess = false;
        REQUIRE(nwth_SelectDeferredPlayerSlot(&cursor,
                                              queuedCounts,
                                              playerSpentUs,
                                              false,
                                              1000ULL,
                                              &playerSlot,
                                              &canProcess));
        REQUIRE(canProcess);
        servicedSlots.push_back(playerSlot);
        queuedCounts[playerSlot]--;
    }

    CHECK(servicedSlots == std::vector<int>{1, 3, 1, 3});
    int noWorkSlot = 0;
    bool noWorkCanProcess = false;
    CHECK_FALSE(nwth_SelectDeferredPlayerSlot(&cursor,
                                              queuedCounts,
                                              playerSpentUs,
                                              false,
                                              1000ULL,
                                              &noWorkSlot,
                                              &noWorkCanProcess));
    CHECK(nwth_GetRoundRobinStart(&cursor) == 4);
}

TEST_CASE("Over-slice queued player is surfaced but does not block other players", "[oberin][network][throttle][harness]")
{
    constexpr int maxPlayers = 5;
    uint16_t queuedCounts[maxPlayers] = {};
    uint64_t playerSpentUs[maxPlayers] = {};
    NetworkThrottleRoundRobinCursor cursor = {};
    const uint64_t perPlayerSliceUs = 1000ULL;
    int playerSlot = 0;
    bool canProcess = false;

    queuedCounts[1] = 8;
    queuedCounts[2] = 1;
    playerSpentUs[1] = perPlayerSliceUs;
    nwth_InitRoundRobinCursor(&cursor, 1, maxPlayers);

    REQUIRE(nwth_SelectDeferredPlayerSlot(&cursor,
                                          queuedCounts,
                                          playerSpentUs,
                                          true,
                                          perPlayerSliceUs,
                                          &playerSlot,
                                          &canProcess));
    CHECK(playerSlot == 1);
    CHECK_FALSE(canProcess);

    REQUIRE(nwth_SelectDeferredPlayerSlot(&cursor,
                                          queuedCounts,
                                          playerSpentUs,
                                          true,
                                          perPlayerSliceUs,
                                          &playerSlot,
                                          &canProcess));
    CHECK(playerSlot == 2);
    CHECK(canProcess);
}

TEST_CASE("Round-robin scan stops when only over-slice traffic remains in a pass", "[oberin][network][throttle][harness]")
{
    constexpr int maxPlayers = 5;
    uint16_t queuedCounts[maxPlayers] = {};
    uint64_t playerSpentUs[maxPlayers] = {};
    NetworkThrottleRoundRobinCursor cursor = {};
    const uint64_t perPlayerSliceUs = 1000ULL;
    int playerSlot = 0;
    bool canProcess = false;

    queuedCounts[1] = 16;
    playerSpentUs[1] = perPlayerSliceUs;
    nwth_InitRoundRobinCursor(&cursor, 1, maxPlayers);

    REQUIRE(nwth_SelectDeferredPlayerSlot(&cursor,
                                          queuedCounts,
                                          playerSpentUs,
                                          true,
                                          perPlayerSliceUs,
                                          &playerSlot,
                                          &canProcess));
    CHECK(playerSlot == 1);
    CHECK_FALSE(canProcess);

    CHECK_FALSE(nwth_SelectDeferredPlayerSlot(&cursor,
                                              queuedCounts,
                                              playerSpentUs,
                                              true,
                                              perPlayerSliceUs,
                                              &playerSlot,
                                              &canProcess));
    CHECK(nwth_GetRoundRobinStart(&cursor) == 1);
}

TEST_CASE("Scripted boundary abuse escalates offender while preserving normal traffic", "[oberin][network][throttle][harness][integration]")
{
    constexpr int maxPlayers = 3;
    constexpr int offenderSlot = 1;
    constexpr int normalSlot = 2;
    constexpr uint16_t queueCapacity = 96;
    constexpr unsigned long maxAgeTicks = 60 * 5;
    constexpr unsigned long overflowWindowTicks = 60 * 2;
    constexpr int overflowKickThreshold = 5;
    constexpr uint64_t perPlayerSliceUs = 1000ULL;
    constexpr unsigned long tickStep = 60;

    uint16_t queuedCounts[maxPlayers] = {};
    uint64_t playerSpentUs[maxPlayers] = {};
    unsigned long oldestQueuedTick[maxPlayers] = {};
    NetworkThrottleOverflowTracker overflowTrackers[maxPlayers] = {};
    unsigned long nowTick = 100;
    int roundRobinStart = 1;
    int normalProcessed = 0;
    int offenderDenied = 0;
    bool kickedOffender = false;

    queuedCounts[offenderSlot] = (queueCapacity / 2) + 8;
    oldestQueuedTick[offenderSlot] = nowTick;
    queuedCounts[normalSlot] = 1;
    oldestQueuedTick[normalSlot] = nowTick;

    auto enqueueDeferredMessage = [&](int playerSlot) -> bool {
        if (queuedCounts[playerSlot] < queueCapacity)
        {
            if (queuedCounts[playerSlot] == 0)
                oldestQueuedTick[playerSlot] = nowTick;
            queuedCounts[playerSlot]++;
            return false;
        }

        return nwth_RecordOverflowStrikeAndShouldKick(
                   &overflowTrackers[playerSlot],
                   nowTick,
                   overflowWindowTicks,
                   overflowKickThreshold) ||
               nwth_QueueHasFatalAge(
                   queuedCounts[playerSlot],
                   oldestQueuedTick[playerSlot],
                   nowTick,
                   maxAgeTicks,
                   queueCapacity);
    };

    for (int pass = 0; pass < 20 && !kickedOffender; pass++)
    {
        playerSpentUs[offenderSlot] = perPlayerSliceUs;
        playerSpentUs[normalSlot] = 0;

        if (nwth_ShouldDeferIncomingMessage(
                queuedCounts[offenderSlot],
                playerSpentUs[offenderSlot],
                true,
                perPlayerSliceUs))
        {
            kickedOffender = enqueueDeferredMessage(offenderSlot);
            if (kickedOffender)
                break;
        }

        if (nwth_ShouldDeferIncomingMessage(
                queuedCounts[normalSlot],
                playerSpentUs[normalSlot],
                true,
                perPlayerSliceUs))
        {
            const bool kickedNormal = enqueueDeferredMessage(normalSlot);
            REQUIRE_FALSE(kickedNormal);
        }

        NetworkThrottleRoundRobinCursor cursor = {};
        nwth_InitRoundRobinCursor(&cursor, roundRobinStart, maxPlayers);

        int selectedSlot = 0;
        bool canProcess = false;
        while (nwth_SelectDeferredPlayerSlot(
            &cursor,
            queuedCounts,
            playerSpentUs,
            true,
            perPlayerSliceUs,
            &selectedSlot,
            &canProcess))
        {
            if (canProcess)
            {
                queuedCounts[selectedSlot]--;
                if (selectedSlot == normalSlot)
                    normalProcessed++;
                if (queuedCounts[selectedSlot] == 0)
                    oldestQueuedTick[selectedSlot] = 0;
            }
            else
            {
                if (selectedSlot == offenderSlot)
                    offenderDenied++;

                if (nwth_QueueHasFatalAge(
                        queuedCounts[selectedSlot],
                        oldestQueuedTick[selectedSlot],
                        nowTick,
                        maxAgeTicks,
                        queueCapacity))
                {
                    kickedOffender = (selectedSlot == offenderSlot);
                    break;
                }
            }
        }

        roundRobinStart = nwth_GetRoundRobinStart(&cursor);
        nowTick += tickStep;
    }

    CHECK(kickedOffender);
    CHECK(normalProcessed > 0);
    CHECK(offenderDenied > 0);
}

TEST_CASE("Round-robin selector micro-benchmark stays lightweight", "[oberin][network][throttle][harness][benchmark]")
{
    constexpr int maxPlayers = 200;
    constexpr uint64_t perPlayerSliceUs = 1000ULL;
    constexpr int iterations = 200000;
    uint16_t queuedCounts[maxPlayers] = {};
    uint64_t playerSpentUs[maxPlayers] = {};
    int roundRobinStart = 1;
    int selectedCount = 0;

    for (int slot = 1; slot < maxPlayers; slot++)
    {
        if ((slot % 5) == 0)
            queuedCounts[slot] = 4;
        if ((slot % 7) == 0)
            playerSpentUs[slot] = perPlayerSliceUs;
    }

    const auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < iterations; i++)
    {
        NetworkThrottleRoundRobinCursor cursor = {};
        int selectedSlot = 0;
        bool canProcess = false;
        nwth_InitRoundRobinCursor(&cursor, roundRobinStart, maxPlayers);
        if (nwth_SelectDeferredPlayerSlot(
                &cursor,
                queuedCounts,
                playerSpentUs,
                true,
                perPlayerSliceUs,
                &selectedSlot,
                &canProcess))
        {
            selectedCount += canProcess ? 1 : 0;
        }
        roundRobinStart = nwth_GetRoundRobinStart(&cursor);
    }
    const auto elapsedUs = std::chrono::duration_cast<std::chrono::microseconds>(
                               std::chrono::steady_clock::now() - start)
                               .count();
    const double avgUsPerIteration = static_cast<double>(elapsedUs) / static_cast<double>(iterations);

    INFO("iterations=" << iterations << " elapsed_us=" << elapsedUs << " avg_us_per_iteration=" << avgUsPerIteration);
    CHECK(selectedCount > 0);
    CHECK(elapsedUs < 1500000);
    CHECK(avgUsPerIteration < 8.0);
}
