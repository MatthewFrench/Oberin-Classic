#include <catch2/catch_test_macros.hpp>

extern "C"
{
#include "CreatureTargetSpellTrainingPolicy.h"
}

TEST_CASE("Beneficial creature-target spells train immediately instead of waiting for target death",
          "[oberin][skills][training]")
{
    constexpr int targetCreatureIndex = 1234;

    CHECK(sk_GetCreatureTargetSpellSkillGainTarget(kLesserHealTarget, targetCreatureIndex) == 0);
    CHECK(sk_GetCreatureTargetSpellSkillGainTarget(kGreaterHealTarget, targetCreatureIndex) == 0);
    CHECK(sk_GetCreatureTargetSpellSkillGainTarget(kRemoveCurseTarget, targetCreatureIndex) == 0);
    CHECK(sk_GetCreatureTargetSpellSkillGainTarget(kResurrectTarget, targetCreatureIndex) == 0);
    CHECK(sk_GetCreatureTargetSpellSkillGainTarget(kReflectiveArmorTarget, targetCreatureIndex) == 0);
    CHECK(sk_GetCreatureTargetSpellSkillGainTarget(kMagicReflectionTarget, targetCreatureIndex) == 0);
    CHECK(sk_GetCreatureTargetSpellSkillGainTarget(kStrengthSpellTarget, targetCreatureIndex) == 0);
    CHECK(sk_GetCreatureTargetSpellSkillGainTarget(kElevateMindTarget, targetCreatureIndex) == 0);
}

TEST_CASE("Harmful creature-target spells keep target-bound delayed training payout",
          "[oberin][skills][training]")
{
    constexpr int targetCreatureIndex = 4321;

    CHECK(sk_GetCreatureTargetSpellSkillGainTarget(kLightningBoltTarget, targetCreatureIndex) == targetCreatureIndex);
    CHECK(sk_GetCreatureTargetSpellSkillGainTarget(kSmiteTarget, targetCreatureIndex) == targetCreatureIndex);
    CHECK(sk_GetCreatureTargetSpellSkillGainTarget(kPoisonTarget, targetCreatureIndex) == targetCreatureIndex);
    CHECK(sk_GetCreatureTargetSpellSkillGainTarget(kParalyzeTarget, targetCreatureIndex) == targetCreatureIndex);
    CHECK(sk_GetCreatureTargetSpellSkillGainTarget(kFireballTarget, targetCreatureIndex) == targetCreatureIndex);
    CHECK(sk_GetCreatureTargetSpellSkillGainTarget(kMagicMissileTarget, targetCreatureIndex) == targetCreatureIndex);
}

TEST_CASE("Unknown creature-target spell modes preserve the conservative delayed path",
          "[oberin][skills][training]")
{
    constexpr int targetCreatureIndex = 77;

    CHECK(sk_GetCreatureTargetSpellSkillGainTarget(-1, targetCreatureIndex) == targetCreatureIndex);
}
