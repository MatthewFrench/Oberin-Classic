/*
PURPOSE: Centralize creature-target spell training policy.

Helpful creature-targeted spells should train immediately on a successful
effect. Harmful creature-targeted spells keep the legacy delayed payout path
that banks progress against the target until death.
*/

#include "CreatureTargetSpellTrainingPolicy.h"

int sk_GetCreatureTargetSpellSkillGainTarget(int spellTargetMode, int targetCreatureIndex)
{
    switch (spellTargetMode)
    {
    case kResurrectTarget:
    case kLesserHealTarget:
    case kGreaterHealTarget:
    case kRemoveCurseTarget:
    case kFullHealTarget:
    case kLesserDetoxifyTarget:
    case kGreaterDetoxifyTarget:
    case kFullDetoxifyTarget:
    case kInvisibilityTarget:
    case kOpportunityTarget:
    case kNightVisionTarget:
    case kReflectiveArmorTarget:
    case kMagicReflectionTarget:
    case kAgilitySpellTarget:
    case kStrengthSpellTarget:
    case kElevateMindTarget:
    case kSummonTarget:
        return 0;
    case kLightningBoltTarget:
    case kSmiteTarget:
    case kPacifyTarget:
    case kPoisonTarget:
    case kExplosionTarget:
    case kParalyzeTarget:
    case kDrainManaTarget:
    case kDisorientationTarget:
    case kClumsySpellTarget:
    case kWeakenSpellTarget:
    case kSimpleMindSpellTarget:
    case kFireballTarget:
    case kFireblastTarget:
    case kMagicMissileTarget:
    case kFireblast3Target:
    case kFireblast4Target:
    case kFireblast5Target:
        return targetCreatureIndex;
    default:
        // Preserve the historical delayed path for unknown creature-target modes.
        return targetCreatureIndex;
    }
}
