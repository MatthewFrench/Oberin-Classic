#include <catch2/catch_test_macros.hpp>
#include "CreatureTimers.h"

TEST_CASE("Fresh speech survives startup and expires after eight seconds", "[unit][creatures]")
{
    CHECK_FALSE(cr_SpeechExpired(20, 15));
    CHECK_FALSE(cr_SpeechExpired(900, 0));
    CHECK_FALSE(cr_SpeechExpired(600, 120));
    CHECK(cr_SpeechExpired(601, 120));
    CHECK_FALSE(cr_SpeechExpired(2, UINT32_MAX - 1));
    CHECK(cr_SpeechExpired(480, UINT32_MAX));
}

TEST_CASE("Combat training retains ten minutes of credit across startup and rollover", "[unit][creatures]")
{
    CHECK(cr_RecentTrainingSuccess(20, 15));
    CHECK(cr_RecentTrainingSuccess(36000, 1));
    CHECK_FALSE(cr_RecentTrainingSuccess(36001, 1));
    CHECK(cr_RecentTrainingSuccess(2, UINT32_MAX - 1));
    CHECK_FALSE(cr_RecentTrainingSuccess(35999, UINT32_MAX));
}
