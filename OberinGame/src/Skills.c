#include "Toolbox.h"
#include "Keys.h"
#include "Remap.h"
#include "Network.h"
#include "Inventory.h"
#include "Resource.h"
#include "Globals.h"
#include "Skills.h"
#include "CreatureTargetSpellTrainingPolicy.h"
#include "Common.h"
#include "Creatures.h"
#include "Graphics.h"
#include "Players.h"
#include "Items.h"
#include "FX.h"
#include "FileIO.h"
#include "Async Sound.h"
#include "GameText.h"
#include "Npc.h"
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

int maxSkillLevel[7][kMaxSkills];
extern UInt8 resources[kMapWidth][kMapHeight];
extern int targetMode;
extern creatureType creature[kMaxCreatures];
extern UInt16 creatureMap[kMapWidth][kMapHeight];
extern playerLocalSkillsType localSkills[kMaxSkills];
extern UInt16 map[kMapWidth][kMapHeight];
extern UInt16 playerRow;
extern UInt16 playerCol;
extern TBoolean canSwimIn[kMaxIcons];
extern UInt16 localRightHand;
extern UInt16 localLeftHand;
extern UInt16 localLegs;
extern UInt16 localTorso;
extern UInt16 localFeet;
extern UInt16 localRightFinger;
extern UInt16 localLeftFinger;
extern UInt16 localHead;
extern UInt16 localNeck;
extern UInt16 localHands;
extern UInt16 localWaist;
extern UInt8 localClass;

extern unsigned long chatMessageID;
extern unsigned long soundMessageID;
extern spawnRegionType spawnRegion[kMaxSpawnRegions];

extern WindowPtr makeWindow;
extern int tbMakeWindow;
extern TBoolean windowVisible[kMaxWindows];
extern UInt16 containerState[kMaxScreenElements];
extern UInt16 bloodStainState[kMaxScreenElements];
extern UInt16 state[kMaxScreenElements];
extern UInt16 creatureFacing[kMaxScreenElements];

extern unsigned long tracksDecayTime[kMaxTracks];

extern guildHallType guildHalls[kMaxGuildHalls];
extern int guildMap[kMapWidth][kMapHeight];

extern int tracksMap[kMapWidth][kMapHeight];

extern TBoolean questChar[kMaxScreenElements];

extern UInt8 currentCycle;

extern TBoolean fullMoon;
extern TBoolean threequartermoon;
extern TBoolean halfmoon;
extern TBoolean quartermoon;

extern unsigned long currentlyTracking;

int mana; // Dave
// Dave add 11-29-2010
// extern npcType                       npc[kMaxNPCs];

#ifdef _SERVER

// ----------------------------------------------------------------- //
void sk_CalculateStats(int p) // server
// ----------------------------------------------------------------- //
{
    int i;
    int level = sk_GetCharacterLevel(p);
    float total = 60;

    for (i = 1; i < level; i++)
        total = total + 30;

    if (player[p].characterClass == 1) // cleric
    {
        creature[player[p].creatureIndex].dexterity = tb_Round(total * 0.25);
        creature[player[p].creatureIndex].intelligence = tb_Round(total * 0.50);
        creature[player[p].creatureIndex].strength = tb_Round(total * 0.25);
    }
    else if (player[p].characterClass == 2) // druid
    {
        creature[player[p].creatureIndex].dexterity = tb_Round(total * 0.25);
        creature[player[p].creatureIndex].intelligence = tb_Round(total * 0.40);
        creature[player[p].creatureIndex].strength = tb_Round(total * 0.35);
    }
    else if (player[p].characterClass == 3) // fighter
    {
        creature[player[p].creatureIndex].dexterity = tb_Round(total * 0.40);
        creature[player[p].creatureIndex].intelligence = tb_Round(total * 0.20);
        creature[player[p].creatureIndex].strength = tb_Round(total * 0.40);
    }
    else if (player[p].characterClass == 4) // ranger
    {
        creature[player[p].creatureIndex].dexterity = tb_Round(total * 0.25);
        creature[player[p].creatureIndex].intelligence = tb_Round(total * 0.30);
        creature[player[p].creatureIndex].strength = tb_Round(total * 0.45);
    }
    else if (player[p].characterClass == 5) // rogue
    {
        creature[player[p].creatureIndex].dexterity = tb_Round(total * 0.35);
        creature[player[p].creatureIndex].intelligence = tb_Round(total * 0.35);
        creature[player[p].creatureIndex].strength = tb_Round(total * 0.30);
    }
    else if (player[p].characterClass == 6) // wizard
    {
        creature[player[p].creatureIndex].dexterity = tb_Round(total * 0.25);
        creature[player[p].creatureIndex].intelligence = tb_Round(total * 0.45);
        creature[player[p].creatureIndex].strength = tb_Round(total * 0.30);
    }
    else if (player[p].characterClass == 7) // generic
    {
        creature[player[p].creatureIndex].dexterity = tb_Round(total * 0.33);
        creature[player[p].creatureIndex].intelligence = tb_Round(total * 0.33);
        creature[player[p].creatureIndex].strength = tb_Round(total * 0.34);
    }
}

// ----------------------------------------------------------------- //
UInt8 sk_GetCharacterLevel(int p) // server
// ----------------------------------------------------------------- //

{
    UInt32 start = 100;
    UInt32 points = 0;
    int level = 1;
    // int                  i;
    // float       totalStatPoints;

    // if ((player[p].category==1) || (player[p].category==2))

    if (pl_AuthorizedTo(player[p].creatureIndex, kIsAnyGM)) // add to carbon 11/27
    {
        if (player[p].god)
            return (100);
        else
            return (sk_GetSkillLevel(player[p].skill[kAlchemyCleric].level));
    }
    else
        return (pl_GetCharacterLevel(p));
}

#endif

// ----------------------------------------------------------------- //
void sk_InitializeSkills(void)
// ----------------------------------------------------------------- //

{
    // Cleric
    maxSkillLevel[1][kAlchemyDruid] = 0;
    maxSkillLevel[1][kAlchemyCleric] = 200;
    maxSkillLevel[1][kPoisoning] = 0;
    maxSkillLevel[1][kAnatomy] = 0;
    maxSkillLevel[1][kArchery] = 0;
    maxSkillLevel[1][kBlacksmithing] = 200;
    maxSkillLevel[1][kCooking] = 200;
    maxSkillLevel[1][kDetectingHidden] = 1;
    maxSkillLevel[1][kEnchanting] = 0;
    maxSkillLevel[1][kFishing] = 200;
    maxSkillLevel[1][kHealing] = 200;
    maxSkillLevel[1][kHiding] = 3;
    maxSkillLevel[1][kLockpicking] = 1;
    maxSkillLevel[1][kLumberjacking] = 200;
    maxSkillLevel[1][kMageryDruid] = 0;
    maxSkillLevel[1][kMageryCleric] = 200;
    maxSkillLevel[1][kMageryWizard] = 0;
    maxSkillLevel[1][kMeditation] = 200;
    maxSkillLevel[1][kMelee] = 0;
    maxSkillLevel[1][kMining] = 200;
    maxSkillLevel[1][kTracking] = 0;
    maxSkillLevel[1][kParrying] = 0;
    // maxSkillLevel[1][kPoleFighting]               =0;
    maxSkillLevel[1][kRemoveTrap] = 0;
    maxSkillLevel[1][kResistingMagic] = 200;
    maxSkillLevel[1][kSpecialFighter] = 0;
    maxSkillLevel[1][kSpecialRanger] = 0;
    maxSkillLevel[1][kSpecialRogue] = 0;
    // maxSkillLevel[1][kSwordsmanship]              =0;
    // maxSkillLevel[1][kDaggers]                       =0;
    maxSkillLevel[1][kTailoringLeatherworking] = 200;
    maxSkillLevel[1][kTaming] = 2;
    maxSkillLevel[1][kStealth] = 0;
    maxSkillLevel[1][kTinkering] = 200;
    maxSkillLevel[1][kWoodworking] = 200;
    maxSkillLevel[1][kWrestling] = 200;

    // Druid

    maxSkillLevel[2][kAlchemyDruid] = 200;
    maxSkillLevel[2][kAlchemyCleric] = 0;
    maxSkillLevel[2][kPoisoning] = 0;
    maxSkillLevel[2][kAnatomy] = 0;
    maxSkillLevel[2][kArchery] = 0;
    maxSkillLevel[2][kBlacksmithing] = 200;
    maxSkillLevel[2][kCooking] = 200;
    maxSkillLevel[2][kDetectingHidden] = 1;
    maxSkillLevel[2][kEnchanting] = 0;
    maxSkillLevel[2][kFishing] = 200;
    maxSkillLevel[2][kHealing] = 3;
    maxSkillLevel[2][kHiding] = 3;
    maxSkillLevel[2][kLockpicking] = 1;
    maxSkillLevel[2][kLumberjacking] = 200;
    // maxSkillLevel[2][kMaceFighting]               =0;
    maxSkillLevel[2][kMageryDruid] = 200;
    maxSkillLevel[2][kMageryCleric] = 0;
    maxSkillLevel[2][kMageryWizard] = 0;
    maxSkillLevel[2][kMeditation] = 200;
    maxSkillLevel[2][kMelee] = 0;
    maxSkillLevel[2][kSpecialFighter] = 0;
    maxSkillLevel[2][kSpecialRanger] = 0;
    maxSkillLevel[2][kSpecialRogue] = 0;
    maxSkillLevel[2][kMining] = 200;
    maxSkillLevel[2][kTracking] = 0;
    maxSkillLevel[2][kParrying] = 0;
    // maxSkillLevel[2][kPoleFighting]               =0;
    maxSkillLevel[2][kRemoveTrap] = 0;
    maxSkillLevel[2][kResistingMagic] = 200;
    // maxSkillLevel[2][kSwordsmanship]              =0;
    // maxSkillLevel[2][kDaggers]                       =0;
    maxSkillLevel[2][kTailoringLeatherworking] = 200;
    maxSkillLevel[2][kTaming] = 200;
    maxSkillLevel[2][kStealth] = 0;
    maxSkillLevel[2][kTinkering] = 200;
    maxSkillLevel[2][kWoodworking] = 200;
    maxSkillLevel[2][kWrestling] = 200;

    // Fighter

    maxSkillLevel[3][kAlchemyDruid] = 0;
    maxSkillLevel[3][kAlchemyCleric] = 0;
    maxSkillLevel[3][kPoisoning] = 0;
    maxSkillLevel[3][kAnatomy] = 200;
    maxSkillLevel[3][kArchery] = 0;
    maxSkillLevel[3][kBlacksmithing] = 200;
    maxSkillLevel[3][kCooking] = 200;
    maxSkillLevel[3][kDetectingHidden] = 1;
    maxSkillLevel[3][kEnchanting] = 0;
    maxSkillLevel[3][kFishing] = 200;
    maxSkillLevel[3][kHealing] = 5;
    maxSkillLevel[3][kHiding] = 1;
    maxSkillLevel[3][kLockpicking] = 1;
    maxSkillLevel[3][kLumberjacking] = 200;
    // maxSkillLevel[3][kMaceFighting]               =200;
    maxSkillLevel[3][kMageryDruid] = 0;
    maxSkillLevel[3][kMageryCleric] = 0;
    maxSkillLevel[3][kMageryWizard] = 0;
    maxSkillLevel[3][kMeditation] = 0;
    maxSkillLevel[3][kMelee] = 200;
    maxSkillLevel[3][kSpecialFighter] = 200;
    maxSkillLevel[3][kSpecialRanger] = 0;
    maxSkillLevel[3][kSpecialRogue] = 0;
    maxSkillLevel[3][kMining] = 200;
    maxSkillLevel[3][kTracking] = 0;
    maxSkillLevel[3][kParrying] = 200;
    // maxSkillLevel[3][kPoleFighting]               =200;
    maxSkillLevel[3][kRemoveTrap] = 0;
    maxSkillLevel[3][kResistingMagic] = 5; // Dave =4 changed to 5 - 03-07-2012
    // maxSkillLevel[3][kSwordsmanship]              =200;
    // maxSkillLevel[3][kDaggers]                       =200;
    maxSkillLevel[3][kTailoringLeatherworking] = 200;
    maxSkillLevel[3][kTaming] = 0;
    maxSkillLevel[3][kStealth] = 0;
    maxSkillLevel[3][kTinkering] = 200;
    maxSkillLevel[3][kWoodworking] = 200;
    maxSkillLevel[3][kWrestling] = 200;

    // Ranger
    maxSkillLevel[4][kAlchemyDruid] = 0;
    maxSkillLevel[4][kAlchemyCleric] = 0;
    maxSkillLevel[4][kPoisoning] = 0;
    maxSkillLevel[4][kAnatomy] = 200;
    maxSkillLevel[4][kArchery] = 200;
    maxSkillLevel[4][kBlacksmithing] = 200;
    maxSkillLevel[4][kCooking] = 200;
    maxSkillLevel[4][kDetectingHidden] = 2;
    maxSkillLevel[4][kEnchanting] = 0;
    maxSkillLevel[4][kFishing] = 200;
    maxSkillLevel[4][kHealing] = 5;
    maxSkillLevel[4][kHiding] = 6;
    maxSkillLevel[4][kLockpicking] = 2;
    maxSkillLevel[4][kLumberjacking] = 200;
    // maxSkillLevel[4][kMaceFighting]               =2;
    maxSkillLevel[4][kMageryDruid] = 0;
    maxSkillLevel[4][kMageryCleric] = 0;
    maxSkillLevel[4][kMageryWizard] = 0;
    maxSkillLevel[4][kMeditation] = 0;
    maxSkillLevel[4][kMelee] = 200;
    maxSkillLevel[4][kSpecialFighter] = 0;
    maxSkillLevel[4][kSpecialRanger] = 200;
    maxSkillLevel[4][kSpecialRogue] = 0;
    maxSkillLevel[4][kMining] = 200;
    maxSkillLevel[4][kTracking] = 200;
    maxSkillLevel[4][kParrying] = 6;
    // maxSkillLevel[4][kPoleFightingSkill]               =200;
    maxSkillLevel[4][kRemoveTrap] = 0;
    maxSkillLevel[4][kResistingMagic] = 5;
    // maxSkillLevel[4][kSwordsmanship]              =200;
    // maxSkillLevel[4][kDaggers]                       =200;
    maxSkillLevel[4][kTailoringLeatherworking] = 200;
    maxSkillLevel[4][kTaming] = 3;
    maxSkillLevel[4][kStealth] = 0;
    maxSkillLevel[4][kTinkering] = 200;
    maxSkillLevel[4][kWoodworking] = 200;
    maxSkillLevel[4][kWrestling] = 200;

    // Rogue

    maxSkillLevel[5][kAlchemyDruid] = 0;
    maxSkillLevel[5][kAlchemyCleric] = 0;
    maxSkillLevel[5][kPoisoning] = 200;
    maxSkillLevel[5][kAnatomy] = 200;
    maxSkillLevel[5][kArchery] = 0;
    maxSkillLevel[5][kBlacksmithing] = 200;
    maxSkillLevel[5][kCooking] = 200;
    maxSkillLevel[5][kDetectingHidden] = 200;
    maxSkillLevel[5][kEnchanting] = 0;
    maxSkillLevel[5][kFishing] = 200;
    maxSkillLevel[5][kHealing] = 5;
    maxSkillLevel[5][kHiding] = 200;
    maxSkillLevel[5][kLockpicking] = 200;
    maxSkillLevel[5][kLumberjacking] = 200;
    // maxSkillLevel[5][kMaceFighting]               =0;
    maxSkillLevel[5][kMageryDruid] = 0;
    maxSkillLevel[5][kMageryCleric] = 0;
    maxSkillLevel[5][kMageryWizard] = 0;
    maxSkillLevel[5][kMeditation] = 0;
    maxSkillLevel[5][kMelee] = 200;
    maxSkillLevel[5][kMining] = 200;
    maxSkillLevel[5][kTracking] = 2;
    maxSkillLevel[5][kParrying] = 0;
    // maxSkillLevel[5][kPoleFighting]               =0;
    maxSkillLevel[5][kRemoveTrap] = 200;
    maxSkillLevel[5][kResistingMagic] = 5;
    // maxSkillLevel[5][kSwordsmanship]              =2;
    // maxSkillLevel[5][kDaggers]                       =200;
    maxSkillLevel[5][kSpecialFighter] = 0;
    maxSkillLevel[5][kSpecialRanger] = 0;
    maxSkillLevel[5][kSpecialRogue] = 200;
    maxSkillLevel[5][kTailoringLeatherworking] = 200;
    maxSkillLevel[5][kTaming] = 0;
    maxSkillLevel[5][kStealth] = 200;
    maxSkillLevel[5][kTinkering] = 200;
    maxSkillLevel[5][kWoodworking] = 200;
    maxSkillLevel[5][kWrestling] = 200;

    // Wizard

    maxSkillLevel[6][kAlchemyDruid] = 0;
    maxSkillLevel[6][kAlchemyCleric] = 0;
    maxSkillLevel[6][kPoisoning] = 0;
    maxSkillLevel[6][kAnatomy] = 0;
    maxSkillLevel[6][kArchery] = 0;
    maxSkillLevel[6][kBlacksmithing] = 200;
    maxSkillLevel[6][kCooking] = 200;
    maxSkillLevel[6][kDetectingHidden] = 1;
    maxSkillLevel[6][kEnchanting] = 200;
    maxSkillLevel[6][kFishing] = 200;
    maxSkillLevel[6][kHealing] = 3;
    maxSkillLevel[6][kHiding] = 3;
    maxSkillLevel[6][kLockpicking] = 1;
    maxSkillLevel[6][kLumberjacking] = 200;
    // maxSkillLevel[6][kMaceFighting]               =0;
    maxSkillLevel[6][kMageryDruid] = 0;
    maxSkillLevel[6][kMageryCleric] = 0;
    maxSkillLevel[6][kMageryWizard] = 200;
    maxSkillLevel[6][kMeditation] = 200;
    maxSkillLevel[6][kMelee] = 0;
    maxSkillLevel[6][kMining] = 200;
    maxSkillLevel[6][kTracking] = 0;
    maxSkillLevel[6][kParrying] = 0;
    // maxSkillLevel[6][kPoleFighting]               =0;
    maxSkillLevel[6][kRemoveTrap] = 0;
    maxSkillLevel[6][kResistingMagic] = 200;
    // maxSkillLevel[6][kSwordsmanship]              =0;
    // maxSkillLevel[6][kDaggers]                       =0;
    maxSkillLevel[6][kSpecialFighter] = 0;
    maxSkillLevel[6][kSpecialRanger] = 0;
    maxSkillLevel[6][kSpecialRogue] = 0;
    maxSkillLevel[6][kTailoringLeatherworking] = 200;
    maxSkillLevel[6][kTaming] = 2;
    maxSkillLevel[6][kStealth] = 0;
    maxSkillLevel[6][kTinkering] = 200;
    maxSkillLevel[6][kWoodworking] = 200;
    maxSkillLevel[6][kWrestling] = 200;
}

/********************************************************************************/
/* Raise success based on spell - Server
 Value indicates wether or not the sepll was OK
*******************************************************************************/
void sk_RaiseSpell(int i, int a, int skill, int spell, int value)
{
#ifdef _SERVER
    // Initialise properties
    int chance = 0;
    int remainder = 0;
    int modulus = 0;
    int difference = 0;
    int levelFactor = 100;
    int amount = 0;
    int n = 0;
    int pid = creature[i].playerIndex;
    TBoolean isSpamSpell = false;
    unsigned long currentTime = TickCount();

    // Get the factor of the level dependency
    if (a != 0)
    {
        if (creature[a].playerIndex == 0)
        {
            difference = creatureInfo[creature[a].id].creatureLevel - sk_GetSkillLevel(player[creature[i].playerIndex].skill[skill].level);
        }
        else
        {
            difference = pl_GetCharacterLevel(creature[a].playerIndex) - sk_GetSkillLevel(player[creature[i].playerIndex].skill[skill].level);
        }

        if (difference < 0)
        {
            switch (abs(difference))
            {
            case 0:
                levelFactor = 100;
                break;
            case 1:
                levelFactor = 100;
                break;
            case 2:
                levelFactor = 100;
                break;
            case 3:
                levelFactor = 90;
                break;
            case 4:
                levelFactor = 80;
                break;
            case 5:
                levelFactor = 70;
                break;
            case 6:
                levelFactor = 60;
                break;
            default:
                levelFactor = 50;
                break;
            }
        }
    }

    // Get the chance based on the spell
    switch (spell)
    {
    // Cleric spells
    case kLesserHealSpell: // 6 mp
        levelFactor = 100;
        chance = 25;
        break;
    case kLesserDetoxifySpell: // 6 mp
        levelFactor = 100;
        chance = 75;
        break;
    case kElevateMindSpell: // 12 mp
        levelFactor = 100;
        chance = 100;
        isSpamSpell = true;
        break;
    case kStrengthSpell: // 18 mp
        levelFactor = 100;
        chance = 100;
        isSpamSpell = true;
        break;
    case kGreaterHealSpell: // 24 mp
        levelFactor = 100;
        chance = 150;
        break;
    case kGreaterDetoxifySpell: // 24 mp
        levelFactor = 100;
        chance = 150;
        break;
    case kAgilitySpell: // 24 mp
        levelFactor = 100;
        chance = 100;
        isSpamSpell = true;
        break;
    case kReflectiveArmorSpell: // 30 mp
        levelFactor = 100;
        if (value == 1)
        {
            chance = 150;
        }
        break;
    case kMagicReflectionSpell: // 30 mp
        levelFactor = 100;
        if (value == 1)
        {
            chance = 150;
        }

        break;
    case kRemoveCurseSpell: // 24 mp
        levelFactor = 100;
        chance = 150;
        break;
    case kFullDetoxifySpell: // 36 mp
        levelFactor = 100;
        chance = 250;
        break;
    case kTurnUndeadSpell: // 42 mp
        levelFactor = 100;
        if (value == 1)
        {
            chance = 250;
        }
        break;
    case kFullHealSpell: // 42 mp
        levelFactor = 100;
        chance = 300;
        break;
    case kResurrectSpell: // 48 mp
        levelFactor = 100;
        chance = 450;
        break;
    case kMassHealSpell: // 60 mp
        levelFactor = 100;
        chance = 550;
        break;
    case kSmiteSpell: // 18 mp
        chance = 160;
        break;

    // Druid spells
    case kRevealSpell: // 6 mp
        levelFactor = 100;
        chance = 50;
        isSpamSpell = true;
        break;
    case kHealPetSpell: // 22 mp
        levelFactor = 100;
        if (value == 1)
        {
            chance = 200;
        }
        break;
    case kNightVisionSpell: // 12 mp
        levelFactor = 100;
        chance = 120;
        isSpamSpell = true;
        break;
    case kInvisibilitySpell: // 18 mp
        levelFactor = 100;
        chance = 150;
        isSpamSpell = true;
        break;
    case kCreateFoodSpell: // 24 mp
        levelFactor = 100;
        chance = 100;
        isSpamSpell = true;
        break;
    case kCalmSpell: // 24 mp
        levelFactor = 100;
        if (value == 1)
        {
            chance = 200;
        }
        break;
    case kPacifySpell:
        chance = 80;
        isSpamSpell = true;
        break;
    case kSummonPetSpell: // 30 mp
        levelFactor = 100;
        chance = 250;
        isSpamSpell = true;
        break;
    case kShapeshiftLesserSpell: // 61 mp
        levelFactor = 100;
        chance = 500;
        break;
    case kTeleportSpell: // 36 mp
        levelFactor = 100;
        chance = 320;
        isSpamSpell = true;
        break;
    case kSummonCreatureSpell: // 42 mp
        levelFactor = 100;
        chance = 370;
        isSpamSpell = true;
        break;
    case kProvocationSpell: // 48 mp
        levelFactor = 100;
        chance = 450;
        break;
    case kShapeshiftSpell: // 76 mp
        levelFactor = 100;
        chance = 700;
        break;
    case kOpportunitySpell: // 60 mp
        levelFactor = 100;
        chance = 550;
        break;
    case kGreaterSummonCreatureSpell: // 52 mp
        levelFactor = 100;
        chance = 400;
        isSpamSpell = true;
        break;
    case kShapeshiftGreaterSpell: // 76 mp
        levelFactor = 100;
        chance = 660;
        break; // not found - 76 mp

    // Wizard Spells
    case kSimpleMindSpell: // 6 mp
        levelFactor = 100;
        chance = 50;
        isSpamSpell = true;
        break;
    case kMagicMissileSpell: // 6 mp
        chance = 50;
        break;
    case kClumsySpell: // 12 mp
        levelFactor = 100;
        chance = 100;
        isSpamSpell = true;
        break;
    case kWeakenSpell: // 12 mp
        levelFactor = 100;
        chance = 100;
        isSpamSpell = true;
        break;
    case kPoisonSpell: // 18 mp
        chance = 150;
        break;
    case kMagicTrapSpell: // 18 mp
        chance = 0;
        break;
    case kMagicDisarmSpell: // 18 mp
        chance = 0;
        break;
    case kExplosionSpell: // 16 mp
        chance = 140;
        break;
    case kParalyzeSpell: // 24 mp
        chance = 200;
        break;
    case kLightningBoltSpell: // 30 mp
        chance = 270;
        break;
    case kFireFieldSpell: // 30 mp
        levelFactor = 100;
        chance = 270;
        isSpamSpell = true;
        break;
    case kDrainManaSpell: // 30 mp
        chance = 250;
        break;
    case kDisorientationSpell: // 36 mp
        chance = 300;
        break;
    case kParalyzeFieldSpell: // 42 mp
        levelFactor = 100;
        chance = 400;
        break;
    case kPoisonFieldSpell: // 48 mp
        levelFactor = 100;
        chance = 450;
        break;
    case kFireballSpell: // 54 mp
        chance = 500;
        break;
    case kDisorientFieldSpell: // 60 mp
        levelFactor = 100;
        chance = 550;
        break;
    default:
        chance = 0;
        break;
    }

    if (isSpamSpell && player[pid].lastSpamSpell + 60 * 30 > currentTime)
    {
        chance = 0;
    }
    else if (isSpamSpell)
    {
        player[pid].lastSpamSpell = currentTime;
    }

    // Verify chance
    if (chance <= 0)
    {
        return;
    }

    // calculate remainder & modulus
    remainder = chance / 100;
    modulus = chance % 100;

    // Calculate amount
    for (n = 0; n < remainder; n++)
    {
        if (tb_Rnd(1, 100) <= levelFactor)
        {
            amount++;
        }
    }

    if (modulus > 0 && tb_Rnd(1, 100) <= modulus)
    {
        amount++;
    }

    if (amount <= 0)
    {
        return;
    }

    if (a == 0)
    {
        sk_RaiseSkill(i, skill, amount, false);
    }
    else
    {
        cr_AddSuccessToCreatureSuccessArray(a, creature[i].playerIndex, amount, skill);
    }
#endif
}

// ----------------------------------------------------------------- //
void sk_RaiseSkill(int i, int skill, int amount, TBoolean skipChecks) // server
// ----------------------------------------------------------------- //
{
#ifdef _SERVER
    UInt32 currentLevel;
    char temp[kStringLength];

    // Verify if player is not allowed to gain levels
    if (player[i].noGain)
    {
        return;
    }

    // Verify if player has already reached the maximum amount of success
    if (maxSkillLevel[player[i].characterClass][skill] == 0)
    {
        return;
    }

    // Verify if the amount is actually above 0
    if (amount <= 0)
    {
        return;
    }

    // Verify if the player is in a success free area (PvP/Jail)
    if (cr_SuccessFreeZone(player[i].creatureIndex))
    {
        return;
    }

    // Verify if the player is a thief
    if (pl_IsThief(player[i].creatureIndex) && skipChecks == false)
    {
        return;
    }

    if (player[i].category != 0 && player[i].category != 8)
        return;
    if (creature[player[i].creatureIndex].hunger == 0 && skipChecks == false)
        return;

    currentLevel = sk_GetSkillLevel(player[i].skill[skill].level);
    if (currentLevel >= maxSkillLevel[player[i].characterClass][skill])
        return;

    player[i].skill[skill].level = player[i].skill[skill].level + amount;
    player[i].lastSkillGain = TickCount();

    if ((sk_GetSkillLevel(player[i].skill[skill].level) > currentLevel))
    {
        skillGain++;
        nw_SendSkillChange(i, skill, 1);
        nw_SendSkillsRefresh(i);
    }

    pl_CalculateStats(i);
#endif
}
#ifndef _SERVERONLY
// ----------------------------------------------------------------- //
TBoolean sk_StandingNearFire(void)
// ----------------------------------------------------------------- //

{
    int i = creatureFacing[90];

    if (containerState[108] == 8)
        if (i == 6)
            return (true);

    if (containerState[89] == 8)
        if (i == 5)
            return (true);

    if (containerState[71] == 8)
        if (i == 4)
            return (true);

    if (containerState[109] == 8)
        if (i == 7)
            return (true);

    if (containerState[90] == 8)
        return (true);

    if (containerState[72] == 8)
        if (i == 3)
            return (true);

    if (containerState[110] == 8)
        if (i == 0)
            return (true);

    if (containerState[91] == 8)
        if (i == 1)
            return (true);

    if (containerState[73] == 8)
        if (i == 2)
            return (true);

    if (containerState[108] == 50)
        if (i == 6)
            return (true);

    if (containerState[89] == 50)
        if (i == 5)
            return (true);

    if (containerState[71] == 50)
        if (i == 4)
            return (true);

    if (containerState[109] == 50)
        if (i == 7)
            return (true);

    if (containerState[90] == 50)
        return (true);

    if (containerState[72] == 50)
        if (i == 3)
            return (true);

    if (containerState[110] == 50)
        if (i == 0)
            return (true);

    if (containerState[91] == 50)
        if (i == 1)
            return (true);

    if (containerState[73] == 50)
        if (i == 2)
            return (true);

    if (clientMap[playerRow + 13 - 1][playerCol + 13 - 1] == 738)
        if (i == 0)
            return (true);

    if (clientMap[playerRow + 13 - 1][playerCol + 13] == 738)
        if (i == 1)
            return (true);

    if (clientMap[playerRow + 13 - 1][playerCol + 13 + 1] == 738)
        if (i == 2)
            return (true);

    if (clientMap[playerRow + 13][playerCol + 13 - 1] == 738)
        if (i == 7)
            return (true);

    if (clientMap[playerRow + 13][playerCol + 13 + 1] == 738)
        if (i == 3)
            return (true);

    if (clientMap[playerRow + 13 + 1][playerCol + 13 - 1] == 738)
        if (i == 6)
            return (true);

    if (clientMap[playerRow + 13 + 1][playerCol + 13] == 738)
        if (i == 5)
            return (true);

    if (clientMap[playerRow + 13 + 1][playerCol + 13 + 1] == 738)
        if (i == 4)
            return (true);

    /*if (clientMap[playerRow+13-1][playerCol+13-1]==644)           return (true);
    else if (clientMap[playerRow+13-1][playerCol+13]==644)    return (true);
    else if (clientMap[playerRow+13-1][playerCol+13+1]==644)  return (true);
    else if (clientMap[playerRow+13][playerCol+13-1]==644)    return (true);*/
    if (clientMap[playerRow + 13][playerCol + 13 + 1] == 644)
    {
        if (i == 2 || i == 3)
            return (true);
    }

    /*else if (clientMap[playerRow+13+1][playerCol+13-1]==644)  return (true);
    else if (clientMap[playerRow+13+1][playerCol+13]==644)    return (true);*/
    else if (clientMap[playerRow + 13 + 1][playerCol + 13 + 1] == 644)
    {
        if (i == 4 || i == 3)
            return (true);
    }

    /*if (clientMap[playerRow+13-1][playerCol+13-1]==645)           return (true);
    else if (clientMap[playerRow+13-1][playerCol+13]==645)    return (true);*/
    if (clientMap[playerRow + 13 - 1][playerCol + 13 + 1] == 645)
    {
        if (i == 2)
            return (true);
    }

    // else if (clientMap[playerRow+13][playerCol+13-1]==645)     return (true);
    else if (clientMap[playerRow + 13][playerCol + 13 + 1] == 645)
    {
        if (i == 2 || i == 3)
            return (true);
    }

    /*else if (clientMap[playerRow+13+1][playerCol+13-1]==645)  return (true);
    else if (clientMap[playerRow+13+1][playerCol+13]==645)    return (true);
    else if (clientMap[playerRow+13+1][playerCol+13+1]==645)  return (true);*/

    /*if (clientMap[playerRow+13-1][playerCol+13-1]==683)           return (true);
    else if (clientMap[playerRow+13-1][playerCol+13]==683)    return (true);
    else if (clientMap[playerRow+13-1][playerCol+13+1]==683)  return (true);*/
    if (clientMap[playerRow + 13][playerCol + 13 + 1] == 683)
        if (i == 3)
            return (true);

    /*else if (clientMap[playerRow+13][playerCol+13+1]==683)      return (true);
    else if (clientMap[playerRow+13+1][playerCol+13-1]==683)  return (true);
    else if (clientMap[playerRow+13+1][playerCol+13]==683)    return (true);
    else if (clientMap[playerRow+13+1][playerCol+13+1]==683)  return (true);*/

    // if (clientMap[playerRow+13-1][playerCol+13-1]==692)          return (true);
    if (clientMap[playerRow + 13 + 1][playerCol + 13] == 692)
        if (i == 5)
            return (true);

    /*else if (clientMap[playerRow+13-1][playerCol+13+1]==692)  return (true);
    else if (clientMap[playerRow+13][playerCol+13-1]==692)    return (true);
    else if (clientMap[playerRow+13][playerCol+13+1]==692)    return (true);
    else if (clientMap[playerRow+13+1][playerCol+13-1]==692)  return (true);
    else if (clientMap[playerRow+13+1][playerCol+13]==692)    return (true);
    else if (clientMap[playerRow+13+1][playerCol+13+1]==692)  return (true);*/

    if (clientMap[playerRow + 13 - 1][playerCol + 13 - 1] == 933)
        if (i == 0)
            return (true);

    if (clientMap[playerRow + 13 - 1][playerCol + 13] == 933)
        if (i == 1)
            return (true);

    if (clientMap[playerRow + 13 - 1][playerCol + 13 + 1] == 933)
        if (i == 2)
            return (true);

    if (clientMap[playerRow + 13][playerCol + 13 - 1] == 933)
        if (i == 7)
            return (true);

    if (clientMap[playerRow + 13][playerCol + 13 + 1] == 933)
        if (i == 3)
            return (true);

    if (clientMap[playerRow + 13 + 1][playerCol + 13 - 1] == 933)
        if (i == 6)
            return (true);

    if (clientMap[playerRow + 13 + 1][playerCol + 13] == 933)
        if (i == 5)
            return (true);

    if (clientMap[playerRow + 13 + 1][playerCol + 13 + 1] == 933)
        if (i == 4)
            return (true);

    // if (clientMap[playerRow+13-1][playerCol+13-1]==784)          return (true);
    if (clientMap[playerRow + 13 + 1][playerCol + 13] == 784)
        if (i == 5)
            return (true);

    /*else if (clientMap[playerRow+13-1][playerCol+13+1]==784)  return (true);
    else if (clientMap[playerRow+13][playerCol+13-1]==784)    return (true);
    else if (clientMap[playerRow+13][playerCol+13+1]==784)    return (true);
    else if (clientMap[playerRow+13+1][playerCol+13-1]==784)  return (true);
    else if (clientMap[playerRow+13+1][playerCol+13]==784)    return (true);
    else if (clientMap[playerRow+13+1][playerCol+13+1]==784)  return (true);*/

    if (clientMap[playerRow + 13 - 1][playerCol + 13 - 1] == 972)
        if (i == 0)
            return (true);

    if (clientMap[playerRow + 13 - 1][playerCol + 13] == 972)
        if (i == 1)
            return (true);

    if (clientMap[playerRow + 13 - 1][playerCol + 13 + 1] == 972)
        if (i == 2)
            return (true);

    if (clientMap[playerRow + 13][playerCol + 13 - 1] == 972)
        if (i == 7)
            return (true);

    if (clientMap[playerRow + 13][playerCol + 13 + 1] == 972)
        if (i == 3)
            return (true);

    if (clientMap[playerRow + 13 + 1][playerCol + 13 - 1] == 972)
        if (i == 6)
            return (true);

    if (clientMap[playerRow + 13 + 1][playerCol + 13] == 972)
        if (i == 5)
            return (true);

    if (clientMap[playerRow + 13 + 1][playerCol + 13 + 1] == 972)
        if (i == 4)
            return (true);

    if (clientMap[playerRow + 13 - 1][playerCol + 13 - 1] == 983)
        if (i == 0)
            return (true);

    if (clientMap[playerRow + 13 - 1][playerCol + 13] == 983)
        if (i == 1)
            return (true);

    if (clientMap[playerRow + 13 - 1][playerCol + 13 + 1] == 983)
        if (i == 2)
            return (true);

    if (clientMap[playerRow + 13][playerCol + 13 - 1] == 983)
        if (i == 7)
            return (true);

    if (clientMap[playerRow + 13][playerCol + 13 + 1] == 983)
        if (i == 3)
            return (true);

    if (clientMap[playerRow + 13 + 1][playerCol + 13 - 1] == 983)
        if (i == 6)
            return (true);

    if (clientMap[playerRow + 13 + 1][playerCol + 13] == 983)
        if (i == 5)
            return (true);

    if (clientMap[playerRow + 13 + 1][playerCol + 13 + 1] == 983)
        if (i == 4)
            return (true);

    /*if (clientMap[playerRow+13-1][playerCol+13-1]==1180)          return (true);
    else if (clientMap[playerRow+13-1][playerCol+13]==1180)       return (true);
    else if (clientMap[playerRow+13-1][playerCol+13+1]==1180)  return (true);
    else if (clientMap[playerRow+13][playerCol+13-1]==1180)       return (true);
    else if (clientMap[playerRow+13][playerCol+13+1]==1180)       return (true);*/
    if (clientMap[playerRow + 13 + 1][playerCol + 13 - 1] == 1180)
        if (i == 6)
            return (true);

    if (clientMap[playerRow + 13 + 1][playerCol + 13] == 1180)
        if (i == 5)
            return (true);

    // else if (clientMap[playerRow+13+1][playerCol+13+1]==1180)  return (true);

    /*if (clientMap[playerRow+13-1][playerCol+13-1]==1181)          return (true);
    else if (clientMap[playerRow+13-1][playerCol+13]==1181)       return (true);
    else if (clientMap[playerRow+13-1][playerCol+13+1]==1181)  return (true);
    else if (clientMap[playerRow+13][playerCol+13-1]==1181)       return (true);
    else if (clientMap[playerRow+13][playerCol+13+1]==1181)       return (true);
    else if (clientMap[playerRow+13+1][playerCol+13-1]==1181)  return (true);*/
    if (clientMap[playerRow + 13 + 1][playerCol + 13] == 1181)
        if (i == 5)
            return (true);

    if (clientMap[playerRow + 13 + 1][playerCol + 13 + 1] == 1181)
        if (i == 4)
            return (true);

    return (false);
}
#endif
#ifndef _SERVERONLY
// ----------------------------------------------------------------- //
TBoolean sk_StandingNearForge(void)
// ----------------------------------------------------------------- //

{
    int i = creatureFacing[90];

    if (clientMap[playerRow + 13 - 1][playerCol + 13 - 1] == 738)
        if (i == 0)
            return (true);

    if (clientMap[playerRow + 13 - 1][playerCol + 13] == 738)
        if (i == 1)
            return (true);

    if (clientMap[playerRow + 13 - 1][playerCol + 13 + 1] == 738)
        if (i == 2)
            return (true);

    if (clientMap[playerRow + 13][playerCol + 13 - 1] == 738)
        if (i == 7)
            return (true);

    if (clientMap[playerRow + 13][playerCol + 13 + 1] == 738)
        if (i == 3)
            return (true);

    if (clientMap[playerRow + 13 + 1][playerCol + 13 - 1] == 738)
        if (i == 6)
            return (true);

    if (clientMap[playerRow + 13 + 1][playerCol + 13] == 738)
        if (i == 5)
            return (true);

    if (clientMap[playerRow + 13 + 1][playerCol + 13 + 1] == 738)
        if (i == 4)
            return (true);

    /*if (clientMap[playerRow+13-1][playerCol+13-1]==644)           return (true);
    else if (clientMap[playerRow+13-1][playerCol+13]==644)    return (true);
    else if (clientMap[playerRow+13-1][playerCol+13+1]==644)  return (true);
    else if (clientMap[playerRow+13][playerCol+13-1]==644)    return (true);*/
    if (clientMap[playerRow + 13][playerCol + 13 + 1] == 644)
    {
        if (i == 2 || i == 3)
            return (true);
    }

    /*else if (clientMap[playerRow+13+1][playerCol+13-1]==644)  return (true);
    else if (clientMap[playerRow+13+1][playerCol+13]==644)    return (true);*/
    else if (clientMap[playerRow + 13 + 1][playerCol + 13 + 1] == 644)
    {
        if (i == 4 || i == 3)
            return (true);
    }

    /*if (clientMap[playerRow+13-1][playerCol+13-1]==645)           return (true);
    else if (clientMap[playerRow+13-1][playerCol+13]==645)    return (true);*/
    if (clientMap[playerRow + 13 - 1][playerCol + 13 + 1] == 645)
    {
        if (i == 2)
            return (true);
    }

    // else if (clientMap[playerRow+13][playerCol+13-1]==645)     return (true);
    else if (clientMap[playerRow + 13][playerCol + 13 + 1] == 645)
    {
        if (i == 2 || i == 3)
            return (true);
    }

    /*else if (clientMap[playerRow+13+1][playerCol+13-1]==645)  return (true);
    else if (clientMap[playerRow+13+1][playerCol+13]==645)    return (true);
    else if (clientMap[playerRow+13+1][playerCol+13+1]==645)  return (true);*/

    /*if (clientMap[playerRow+13-1][playerCol+13-1]==1180)          return (true);
    else if (clientMap[playerRow+13-1][playerCol+13]==1180)       return (true);
    else if (clientMap[playerRow+13-1][playerCol+13+1]==1180)  return (true);
    else if (clientMap[playerRow+13][playerCol+13-1]==1180)       return (true);
    else if (clientMap[playerRow+13][playerCol+13+1]==1180)       return (true);*/
    if (clientMap[playerRow + 13 + 1][playerCol + 13 - 1] == 1180)
        if (i == 6)
            return (true);

    if (clientMap[playerRow + 13 + 1][playerCol + 13] == 1180)
        if (i == 5)
            return (true);

    // else if (clientMap[playerRow+13+1][playerCol+13+1]==1180)  return (true);

    /*if (clientMap[playerRow+13-1][playerCol+13-1]==1181)          return (true);
    else if (clientMap[playerRow+13-1][playerCol+13]==1181)       return (true);
    else if (clientMap[playerRow+13-1][playerCol+13+1]==1181)  return (true);
    else if (clientMap[playerRow+13][playerCol+13-1]==1181)       return (true);
    else if (clientMap[playerRow+13][playerCol+13+1]==1181)       return (true);
    else if (clientMap[playerRow+13+1][playerCol+13-1]==1181)  return (true);*/
    if (clientMap[playerRow + 13 + 1][playerCol + 13] == 1181)
        if (i == 5)
            return (true);

    if (clientMap[playerRow + 13 + 1][playerCol + 13 + 1] == 1181)
        if (i == 4)
            return (true);

    return (false);
}
#endif
// ----------------------------------------------------------------- //
UInt8 sk_GetSkillLevel(UInt32 points) // server
// ----------------------------------------------------------------- //

{
    UInt32 start = 100;
    int level = 1;
    int i;

    for (i = 0; i < 25; i++)
        if (points < start)
            return (level);
        else
        {
            level++;

            if (level >= 200)
                return (level);

            start = start * 2;
        }

    return (level);
}

// ----------------------------------------------------------------- //
UInt32 sk_GetSkillNextLevel(UInt32 points) // server
// ----------------------------------------------------------------- //

{
    UInt32 start = 100;

    while (start <= points)
        start *= 2;

    return (start);
}

// ----------------------------------------------------------------- //
UInt32 sk_GetSkillNextLevelv(UInt32 points) // server
// ----------------------------------------------------------------- //

{
    UInt32 start = 100;
    int level = 1;
    int i;
    int levelv = 0;
    for (i = 0; i < 25; i++)
        if (points >= start)
        {
            level++;

            if (level >= 200)
                break;

            start = start * 2;
        }
    levelv = level + 1;
    return (levelv);
}

// ----------------------------------------------------------------- //
float sk_GetSkillLevelV(UInt32 points) // server
// ----------------------------------------------------------------- //

{
    float start = 100;
    int level = 1;
    int i;
    float startv = 1;
    float progressv = 1;
    float percentv = 0;
    float answerv = 1;
    for (i = 0; i < 25; i++)

        if (points < start)
        {

            if (points >= 100)
            {
                startv = (float)start / 2;
                progressv = (float)points - startv;
                percentv = (float)((progressv / startv) * 100);
                answerv = tb_Round(percentv);
                if (percentv < 0)
                    return (0);
                else
                    return (answerv);
            }

            if (points < 100)
            {
                startv = (float)start;
                percentv = (float)((points / startv) * 100);
                answerv = tb_Round(percentv);
                if (percentv < 0)
                    return (0);
                else
                    return (answerv);
            }
        }
        else
        {

            level++;

            if (level >= 200)
                return (level);

            start = start * 2;
        }

    return (percentv);
}
#ifdef _SERVER
// ----------------------------------------------------------------- //
void sk_GetPositionOf(int p, int t, int *row, int *col) // server
// ----------------------------------------------------------------- //

{
    int missRow;
    int missCol;
    int range;

    if ((creature[player[t].creatureIndex].row < 218) || (creature[player[t].creatureIndex].col < 221))
    {
        *row = 0;
        *col = 0;
        return;
    }

    range = sk_GetSkillLevel(player[p].skill[kTracking].level);

    if (range > 10)
        range = 10;

    missRow = tb_Rnd(0, 10 - range);

    missCol = tb_Rnd(0, 10 - range);

    if (missRow > 0)
        if (tb_Rnd(1, 2) == 1)
            missRow = -1 * missRow;

    if (missCol > 0)
        if (tb_Rnd(1, 2) == 1)
            missCol = -1 * missCol;

    missRow = missRow / 10;

    missCol = missCol / 10;

    *row = creature[player[t].creatureIndex].row + missRow - 218;

    *col = creature[player[t].creatureIndex].col + missCol - 221;
}
#endif
#ifdef _SERVER
// ----------------------------------------------------------------- //
void sk_SendFailedHarvestMessage(int i) // server
// ----------------------------------------------------------------- //

{

    if (player[i].gatherType == 255)
        nw_SendDisplayMessage(i, kFailedToMake);

    else if (player[i].gatherType == kLumberjacking)
        nw_SendDisplayMessage(i, kNoLumberHarvest);

    else if (player[i].gatherType == kMining)
        nw_SendDisplayMessage(i, kNoOreHarvest);

    else if (player[i].gatherType == kFishing)
        nw_SendDisplayMessage(i, kNoFishCaught);

    player[i].gathering = 0;

    player[i].gatherType = 0;

    player[i].gatherRow = 0;

    player[i].gatherCol = 0;

    creature[player[i].creatureIndex].strikePose = 0;

    creature[player[i].creatureIndex].nextStrikeTime = 0;

    creature[player[i].creatureIndex].numberOfStrikes = 0;
}

#endif

// ----------------------------------------------------------------- //
void sk_UseSkill(int skill) // client
// ----------------------------------------------------------------- //

{
#ifndef _SERVERONLY
    TBoolean canUseSkill = false;
    // int                   missRow;
    // int                   missCol;
    // char                                 navStr[kStringLength];
    // char                                 temp[kStringLength];
    // int                   range;
    int i = creatureFacing[90];
    // TBoolean                            attackMode=false;

    // if (targetMode==kAttackTarget)
    // attackMode=true;

    if (playerDead)
        return;

    if (localClass <= 6 && !questChar[90])
        if (maxSkillLevel[localClass][skill] == 0)
            if ((localRightFinger == 0 || itemList[itemList[localInventory[localRightFinger].itemID].spell].makeSkill != skill) && (localLeftFinger == 0 || itemList[itemList[localInventory[localLeftFinger].itemID].spell].makeSkill != skill))
                return;

    ClearPlayerAction();

    //------------------------------------------------------------
    if (skill == kTailoringLeatherworking)
    {
        if (!in_ItemTypeEquiped(kSewingToolType))
        {
            if (in_PlayerHasItemType(kSewingToolType) > 0)
            {
                gr_AddText((char *)"You remove your shears from your bag.", false, true);
                in_UseItem(in_PlayerHasItemType(kSewingToolType));
            }
            else
            {
                gr_AddText((char *)"You must have a pair of shears.", false, true);
                return;
            }
        }

        gr_OpenFloatingWindow(tbMakeWindow);

        UpdateEvent(tbMakeWindow);
        windowVisible[kMakeWindow] = true;
        gr_RenderMakeListWindow(kTailoringLeatherworking, 0);
        return;
    }

    //------------------------------------------------------------

    if ((skill == kAlchemyDruid) || (skill == kAlchemyCleric) || (skill == kPoisoning) || (skill == kEnchanting))
    {
        if (!in_ItemTypeEquiped(kEmptyHands))
        {
            gr_AddText((char *)"You free your hands.", false, true);

            if (localRightHand != 0)
                in_UnEquipItem(localRightHand);

            if (localLeftHand != 0)
                in_UnEquipItem(localLeftHand);
        }

        currentInfoDisplay = kMakeDisplay;

        gr_OpenFloatingWindow(tbMakeWindow);
        UpdateEvent(tbMakeWindow);
        windowVisible[kMakeWindow] = true;

        if (skill == kEnchanting)
            gr_RenderMakeListWindow(skill, 0);
        else
            gr_RenderMakeListWindow(skill, kAllCategories);
    }

    if (skill == kCooking)
    {
        if (!in_ItemTypeEquiped(kEmptyHands))
        {
            gr_AddText((char *)"You free your hands.", false, true);

            if (localRightHand != 0)
                in_UnEquipItem(localRightHand);

            if (localLeftHand != 0)
                in_UnEquipItem(localLeftHand);
        }

        if (sk_StandingNearFire())
        {
            currentInfoDisplay = kMakeDisplay;
            gr_OpenFloatingWindow(tbMakeWindow);
            UpdateEvent(tbMakeWindow);
            windowVisible[kMakeWindow] = true;
            gr_RenderMakeListWindow(skill, kAllCategories);
        }
        else
            gr_AddText((char *)"You must be facing a fire to cook.", false, true);
    }

    if ((skill == kMageryCleric) || (skill == kMageryDruid) || (skill == kMageryWizard))
    {
        currentInfoDisplay = kMakeDisplay;
        gr_OpenFloatingWindow(tbMakeWindow);
        UpdateEvent(tbMakeWindow);
        windowVisible[kMakeWindow] = true;
        gr_RenderMakeListWindow(skill, kAllCategories);
    }

    if ((skill == kSpecialFighter) || (skill == kSpecialRogue) || skill == kSpecialRanger)
    {
        currentInfoDisplay = kMakeDisplay;
        gr_OpenFloatingWindow(tbMakeWindow);
        UpdateEvent(tbMakeWindow);
        windowVisible[kMakeWindow] = true;
        gr_RenderMakeListWindow(skill, kAllCategories);
    }

    //------------------------------------------------------------

    if ((skill == kMeditation) && (nw_CanSend()))
    {
        gr_AddText((char *)"You enter a meditative trance...", false, true);
        nw_SendAction(kMeditate, kNormalPriority, kSendNow, true);
    }

    if ((skill == kLockpicking) && (nw_CanSend()))
    {
        nw_SendAction(kPickLock, kNormalPriority, kSendNow, true);
    }

    if ((skill == kRemoveTrap) && (nw_CanSend()))
    {
        nw_SendAction(kDisarmTrap, kNormalPriority, kSendNow, true);
    }

    if (skill == kLumberjacking)
    {
        if (!(in_ItemTypeEquiped(kAxeWeaponType) || in_ItemTypeEquiped(kLumberjackToolType)))
        {
            if (in_PlayerHasItemType(kLumberjackToolType) > 0)
            {
                gr_AddText((char *)"You arm your axe.", false, true);
                in_UseItem(in_PlayerHasItemType(kLumberjackToolType));
            }
            else if (in_PlayerHasItemType(kAxeWeaponType) > 0)
            {
                gr_AddText((char *)"You arm your axe.", false, true);
                in_UseItem(in_PlayerHasItemType(kAxeWeaponType));
            }
            else
            {
                gr_AddText((char *)"You must have a wood chopping tool.", false, true);
                return;
            }
        }

        gr_AddText((char *)"Target a tree...", false, false);

        targetMode = kLumberjacking;
    }

    //------------------------------------------------------------
    if (skill == kTracking)
    {
        // Cooldown
        if (currentlyTracking != 0)
        {
            return;
        }

        // Can't track inside dungeon
        if (playerRow + 13 > 1846 || playerCol + 13 > 1846 || playerRow + 13 < 13 || playerCol + 13 < 13)
        {
            // These dungeon areas are the exceptions, where you still should see the minimap
            if (playerRow + 13 >= 1427 && playerRow + 13 <= 1545 && playerCol + 13 >= 1856 && playerCol + 13 <= 1986)
            {
                // You can track while standing inside PvP island
            }
            else
            {
                gr_AddText((char *)"It is too dark for you to track anything.", false, true);
                return;
            }
        }

        nw_SendAction(kTrack, kNormalPriority, kSendNow, true);
    }

    //------------------------------------------------------------
    if (skill == kWoodworking)
    {
        if (!in_ItemTypeEquiped(kWoodToolType))
        {
            if (in_PlayerHasItemType(kWoodToolType) > 0)
            {
                gr_AddText((char *)"You remove your woodworking tools from your bag.", false, true);
                in_UseItem(in_PlayerHasItemType(kWoodToolType));
            }
            else
            {
                gr_AddText((char *)"You must have woodworking tools.", false, true);
                return;
            }
        }

        currentInfoDisplay = kMakeDisplay;

        // gr_RenderMakeList(true, skill, kAllCategories);
        gr_OpenFloatingWindow(tbMakeWindow);
        // ShowWindow(makeWindow);
        // SelectWindow(makeWindow);
        UpdateEvent(tbMakeWindow);
        windowVisible[kMakeWindow] = true;
        gr_RenderMakeListWindow(skill, kAllCategories);
    }

    //------------------------------------------------------------

    if (skill == kTinkering)
    {
        if (!in_ItemTypeEquiped(kTinkerToolType))
        {
            if (in_PlayerHasItemType(kTinkerToolType) > 0)
            {
                gr_AddText((char *)"You remove your tinkering tools from your bag.", false, true);
                in_UseItem(in_PlayerHasItemType(kTinkerToolType));
            }
            else
            {
                gr_AddText((char *)"You must have tinkering tools.", false, true);
                return;
            }
        }

        currentInfoDisplay = kMakeDisplay;

        // gr_RenderMakeList(true, skill, kAllCategories);
        gr_OpenFloatingWindow(tbMakeWindow);
        // ShowWindow(makeWindow);
        // SelectWindow(makeWindow);
        UpdateEvent(tbMakeWindow);
        windowVisible[kMakeWindow] = true;
        gr_RenderMakeListWindow(skill, kAllCategories);
    }

    //------------------------------------------------------------

    if (skill == kBlacksmithing)
    {
        if (!in_ItemTypeEquiped(kBlacksmithToolType))
        {
            if (in_PlayerHasItemType(kBlacksmithToolType) > 0)
            {
                gr_AddText((char *)"You remove your blacksmithing hammer from your bag.", false, true);
                in_UseItem(in_PlayerHasItemType(kBlacksmithToolType));
            }
            else
            {
                gr_AddText((char *)"You must have a blacksmithing hammer.", false, true);
                return;
            }
        }

        if (sk_StandingNearForge())
        {
            currentInfoDisplay = kMakeDisplay;
            gr_OpenFloatingWindow(tbMakeWindow);
            // ShowWindow(makeWindow);
            // SelectWindow(makeWindow);
            UpdateEvent(tbMakeWindow);
            windowVisible[kMakeWindow] = true;
            gr_RenderMakeListWindow(skill, 0);
            // gr_RenderMakeList(true, skill, kAllCategories);
        }
        else
            gr_AddText((char *)"You must be facing a forge to blacksmith.", false, true);
    }

    //------------------------------------------------------------

    if (skill == kMining)
    {
        if (!in_ItemTypeEquiped(kMiningToolType))
        {
            if (in_PlayerHasItemType(kMiningToolType) > 0)
            {
                gr_AddText((char *)"You remove your mining axe from your bag.", false, true);
                in_UseItem(in_PlayerHasItemType(kMiningToolType));
            }
            else
            {
                gr_AddText((char *)"You must have a mining axe.", false, true);
                return;
            }
        }

        gr_AddText((char *)"Target a rock...", false, false);

        targetMode = kMining;
    }

    //------------------------------------------------------------

    if (skill == kHealing)
    {
        if (in_PlayerHas(kBandage) == 0)
            gr_AddText((char *)"You don't have any bandages.", false, true);
        else
        {
            gr_AddText((char *)"Target a creature...", false, false);
            targetMode = kHealing;
        }
    }

    //------------------------------------------------------------

    if (skill == kTaming)
    {
        gr_AddText((char *)"Target a creature...", false, false);
        targetMode = kTameTarget;
    }

    //------------------------------------------------------------

    if (skill == kStealth)
    {
        nw_SendAction(kEnterStealth, kNormalPriority, kCanWait, true);
    }

    if (skill == kAnatomy)
    {
        gr_AddText((char *)"Target a creature...", false, false);
        targetMode = kAnatomy;
    }

    // if (skill==kAnimalLore)
    // {
    // gr_AddText("Target a creature...",false,false);
    // targetMode=kAnimalLore;
    // }

    // if (skill==kEvaluatingIntelligence)
    // {
    // gr_AddText("Target a creature...",false,false);
    // targetMode=kEvaluatingIntelligence;
    // }

    if (skill == kHiding)
        nw_SendAction(kHide, kNormalPriority, kCanWait, true);

    if (skill == kDetectingHidden)
        nw_SendAction(kDetectHidden, kNormalPriority, kCanWait, true);

    if (skill == kFishing)
    {
        if (!in_ItemTypeEquiped(kFishingToolType))
        {
            if (in_PlayerHasItemType(kFishingToolType) > 0)
            {
                gr_AddText((char *)"You remove your fishing pole from your bag.", false, true);
                in_UseItem(in_PlayerHasItemType(kFishingToolType));
            }
            else
            {
                gr_AddText((char *)"You must have a fishing pole.", false, true);
                return;
            }
        }

        canUseSkill = false;

        if (canSwimIn[clientMap[playerRow + 13 - 1][playerCol + 13 - 1]])
            if (i == 0)
                canUseSkill = true;

        if (canSwimIn[clientMap[playerRow + 13 - 1][playerCol + 13]])
            if (i == 1)
                canUseSkill = true;

        if (canSwimIn[clientMap[playerRow + 13 - 1][playerCol + 13 + 1]])
            if (i == 2)
                canUseSkill = true;

        if (canSwimIn[clientMap[playerRow + 13][playerCol + 13 - 1]])
            if (i == 7)
                canUseSkill = true;

        if (canSwimIn[clientMap[playerRow + 13][playerCol + 13 + 1]])
            if (i == 3)
                canUseSkill = true;

        if (canSwimIn[clientMap[playerRow + 13 + 1][playerCol + 13 - 1]])
            if (i == 6)
                canUseSkill = true;

        if (canSwimIn[clientMap[playerRow + 13 + 1][playerCol + 13]])
            if (i == 5)
                canUseSkill = true;

        if (canSwimIn[clientMap[playerRow + 13 + 1][playerCol + 13 + 1]])
            if (i == 4)
                canUseSkill = true;

        if (canUseSkill)
        {
            gr_AddText((char *)"You begin fishing...", false, true);
            nw_SendAction(kFish, kNormalPriority, kCanWait, true);
        }
        else
            gr_AddText((char *)"You must be standing near water to fish.", false, true);
    }

    // if ((attackMode==true) && (targetMode!=kAttackTarget))
    // gr_DrawButtons(true);
#endif
}

// ----------------------------------------------------------------- //
TBoolean sk_IsUseableSkill(int skill) // client
// ----------------------------------------------------------------- //

{

    if (skill == kAlchemyDruid)
        return (true);

    if (skill == kAlchemyCleric)
        return (true);

    if (skill == kPoisoning)
        return (true);

    if (skill == kAnatomy)
        return (true);

    if (skill == kBlacksmithing)
        return (true);

    if (skill == kCooking)
        return (true);

    if (skill == kDetectingHidden)
        return (true);

    if (skill == kEnchanting)
        return (true);

    if (skill == kFishing)
        return (true);

    if (skill == kHealing)
        return (true);

    if (skill == kHiding)
        return (true);

    if (skill == kLockpicking)
        return (true);

    if (skill == kLumberjacking)
        return (true);

    if (skill == kMageryDruid)
        return (true);

    if (skill == kMageryCleric)
        return (true);

    if (skill == kMageryWizard)
        return (true);

    if (skill == kMeditation)
        return (true);

    if (skill == kSpecialFighter)
        return (true);

    if (skill == kSpecialRanger)
        return (true);

    if (skill == kSpecialRogue)
        return (true);

    if (skill == kMining)
        return (true);

    if (skill == kTracking)
        return (true);

    if (skill == kRemoveTrap)
        return (true);

    if (skill == kTailoringLeatherworking)
        return (true);

    if (skill == kTaming)
        return (true);

    if (skill == kTinkering)
        return (true);

    if (skill == kWoodworking)
        return (true);

    if (skill == kStealth)
        return (true);

    return (false);
}

// ----------------------------------------------------------------- //
void sk_ClearLocalSkills(void) // client
// ----------------------------------------------------------------- //

{
    int i;

    for (i = 0; i < kMaxSkills; i++)
    {
        localSkills[i].level = 0;
        // localSkills[i].direction =   0;
    }
}

#ifdef _SERVER
// ----------------------------------------------------------------- //
void sk_Healing(int i, int c) // server
// ----------------------------------------------------------------- //

{
    TBoolean gotLucky = false;
    // int                                  chance;

    if (creature[player[i].creatureIndex].paralyzed != 0) // check for player paralyzed
    {
        if (creature[player[i].creatureIndex].paralyzed > TickCount())
        {
            nw_SendDisplayMessage(i, kYouAreParalyzed);
            return;
        }
        else
            creature[player[i].creatureIndex].paralyzed = 0;
    }

    if (c > 0)
        if (creature[c].playerIndex != 0)
            if (player[creature[c].playerIndex].dead)
            {
                nw_SendDisplayMessage(i, kHealingFailed);
                return;
            }

    // if (player[i].category!=5)  // merge 7/28
    if (pl_AuthorizedTo(player[i].creatureIndex, kIsQuestScoundrel) == false) // add to carbon 11/27
        if (player[i].creatureIndex != c)
            if (pl_IsThief(c)) // 017
            {
                nw_SendDisplayMessage(i, kHealingFailed); // can't heal a scoundrel
                return;
            }

    if (cr_DistanceBetween(player[i].creatureIndex, c) > 1)
    {
        nw_SendDisplayMessage(i, kCreatureTooFarAway);
        return;
    }

    if ((creature[c].playerIndex != 0) && (tb_Rnd(1, 10) <= sk_GetSkillLevel(player[i].skill[kHealing].level)))
    {
        nw_SendDisplayMessage(i, kApplyingBandages);
        player[creature[c].playerIndex].healing = true;
        nw_SendDisplayMessage(creature[c].playerIndex, kBeingBandaged);

        if (creature[c].hitPoints < creature[c].strength) // 018
            sk_RaiseSkill(i, kHealing, 5, false);
    }
    else
        nw_SendDisplayMessage(i, kHealingFailed);
}

// ----------------------------------------------------------------- //
void sk_Taming(int i, int c) // server
// ----------------------------------------------------------------- //

{
    int j, cpt;
    TBoolean foundPetSpot;
    int currentlyControlling;
    int ownedPets;
    // int                 maxPets;
    TBoolean found;
    int row; // merge 7/17
    int col; // merge 7/17
    TBoolean trapped; // merge 7/17

    // char debugStr[kStringLength]; //CS

    if (creature[player[i].creatureIndex].paralyzed != 0) // check for player paralyzed
    {
        if (creature[player[i].creatureIndex].paralyzed > TickCount())
        {
            nw_SendDisplayMessage(i, kYouAreParalyzed);
            return;
        }
        else
            creature[player[i].creatureIndex].paralyzed = 0;
    }

    if (cr_ViewBlocked(creature[player[i].creatureIndex].row, creature[player[i].creatureIndex].col, creature[c].row, creature[c].col))
    {
        nw_SendDisplayMessage(i, kCantSeeTarget);
        return;
    }

    if (creature[c].playerIndex != 0)
    {
        nw_SendDisplayMessage(i, kTamingFailed);
        return;
    }

    if (creature[c].master != 0) // already tame
    {
        nw_SendDisplayMessage(i, kAlreadyTame);
        return;
    }

    if (creature[c].npcIndex != 0 && pl_AuthorizedTo(i, kRegularPlayer)) // taming a player or NPC
    {
        nw_SendDisplayMessage(i, kTamingFailed);
        return;
    }

    if (pl_AuthorizedTo(player[i].creatureIndex, kRegularPlayer) == false)
        goto AutoGM;

    if (creatureInfo[creature[c].id].tamingLevel > 100) // if 101 = non tamable
    {
        nw_SendDisplayMessage(i, kTamingFailed);
        return;
    }

    if ((creatureInfo[creature[c].id].tamingLevel > sk_GetSkillLevel(player[i].skill[kTaming].level)) && (player[i].category == 0 || player[i].category == 8)) // creature level too high
    {
        nw_SendDisplayMessage(i, kTamingFailed);
        return;
    }

    /*if (((creatureInfo[creature[c].id].tamingLevel>=8) && (tb_Rnd(1,15)>1)) && (player[i].category==0 || player[i].category==8))// dragons really hard // merge 7/15
        {
            nw_SendDisplayMessage(i,kTamingFailed);
            return;
        }*/

    if ((creature[player[i].creatureIndex].attackTarget == c) && (player[i].category == 0 || player[i].category == 8)) // can't tame attack target
    {
        nw_SendDisplayMessage(i, kTamingFailed);
        return;
    }

    if ((creature[c].attackTarget != 0) && (player[i].category == 0 || player[i].category == 8)) // unlikely to tame attacking creature
        if (tb_Rnd(1, 5) > 1)
        {
            nw_SendDisplayMessage(i, kTamingFailed);
            return;
        }

    for (j = 1; j < creature[c].level; j++)
        if (tb_Rnd(1, 10) == 1)
        {
            nw_SendDisplayMessage(i, kTamingFailed);
            return;
        }

    // merge 7/15
    row = creature[c].row;

    col = creature[c].col;

    trapped = true;

    if (creatureMap[row - 1][col - 1] == 0)
        if (cr_InDomain(c, row - 1, col - 1))
            trapped = false;

    if (trapped)
        if (creatureMap[row - 1][col] == 0)
            if (cr_InDomain(c, row - 1, col))
                trapped = false;

    if (trapped)
        if (creatureMap[row - 1][col + 1] == 0)
            if (cr_InDomain(c, row - 1, col + 1))
                trapped = false;

    if (trapped)
        if (creatureMap[row][col - 1] == 0)
            if (cr_InDomain(c, row, col - 1))
                trapped = false;

    if (trapped)
        if (creatureMap[row][col + 1] == 0)
            if (cr_InDomain(c, row, col + 1))
                trapped = false;

    if (trapped)
        if (creatureMap[row + 1][col - 1] == 0)
            if (cr_InDomain(c, row + 1, col - 1))
                trapped = false;

    if (trapped)
        if (creatureMap[row + 1][col] == 0)
            if (cr_InDomain(c, row + 1, col))
                trapped = false;

    if (trapped)
        if (creatureMap[row + 1][col + 1] == 0)
            if (cr_InDomain(c, row + 1, col + 1))
                trapped = false;

    if ((trapped) && (player[i].category == 0 || player[i].category == 8)) // can't tame trapped creature
    {
        nw_SendDisplayMessage(i, kTamingFailed);
        return;
    }

    // merge 7/15

    currentlyControlling = 0;
    ownedPets = 0;

    for (j = 0; j < kMaxPets; j++)
        if (player[i].pet[j] != 0)
        {
            ownedPets++;

            if (player[i].petInStable[j] == false)
                currentlyControlling++;
        }

    /*maxPets=sk_GetSkillLevel(player[i].skill[kTaming].level);
    if (maxPets>3)
      maxPets=3;
    if (currentlyControlling>=maxPets)*/
    if (currentlyControlling > 0)
    {
        nw_SendDisplayMessage(i, kTooManyCreatures);
        return;
    }

    if (ownedPets > kMaxPets)
    {
        nw_SendDisplayMessage(i, kTamingFailed);
        return;
    }

    if (tb_Rnd(1, 5) == 1)
AutoGM:
    {

        foundPetSpot = false;

        for (j = 0; j < kMaxPets; j++)
        {
            player[i].petLastActive[j] = false;

            if ((player[i].pet[j] == 0) && (player[i].petInStable[j] == false))
            {
                player[i].pet[j] = c;
                player[i].petInStable[j] = false;
                player[i].petLastActive[j] = true;
                player[i].petType[j] = creature[c].id;
                foundPetSpot = true;

                if (creature[c].level > 1)
                {
                    creature[c].petExp = 100;
                    cpt = 2;

                    while (cpt < creature[c].level)
                    {
                        cpt++;
                        creature[c].petExp *= 2;
                    }

                    creature[c].petExp += tb_Rnd(10, 20);
                }
                else
                    creature[c].petExp = 0;

                break;
            }
        }

        if (foundPetSpot == false)
        {
            nw_SendDisplayMessage(i, kTamingFailed);
            return;
        }

        nw_SendDisplayMessage(i, kBeastHasBeenTamed);

        cr_ClearAttackTarget(c);

        if (creature[c].home > 0)
        {
            spawnRegion[creature[c].home].currentPopulation--;

            if (spawnRegion[creature[c].home].currentPopulation < 0)
                spawnRegion[creature[c].home].currentPopulation++;

            creature[c].home = 0;
        }

        creature[c].master = player[i].creatureIndex;

        creature[c].command = kHeel;
        creature[c].attackTarget = 0;
        creature[c].nextStrikeTime = 0;
        creature[c].numberOfStrikes = 0;
        creature[c].strikePose = 0;
        creature[c].trackRow = 0;
        creature[c].trackCol = 0;
        creature[c].tracking = false;
        creature[c].hunger = 5000;
        creature[c].hungerfeedback = false;
        creature[c].level = creatureInfo[creature[c].id].creatureLevel;
        creature[c].alignment = kGood;
        creature[c].outOfStable = TickCount();
        creature[c].attackCounter = 0;
        // creature[c].timeStamp                = TickCount();

        if (creature[c].facing >= 10)
            creature[c].facing = creature[c].facing - 10;

        for (cpt = 0; cpt < kMaxMacroTrace; cpt++)
        {
            creature[i].attackTargets[cpt][0] = 0;
            creature[i].attackTargets[cpt][1] = 0;
        }

        player[i].sendPetsRefresh = true;

        // -------------------- anti macroing code -----------------

        for (j = 0; j < kMaxMacroTrace; j++)
            if (player[i].tamingTarget[j] == c)
                return;

        found = false;

        for (j = 0; j < kMaxMacroTrace; j++)
            if (player[i].tamingTarget[j] == 0)
            {
                player[i].tamingTarget[j] = c;
                found = true;
                break;
            }

        if (found == false)
        {
            for (j = 1; j < kMaxMacroTrace; j++)
                player[i].tamingTarget[j - 1] = player[i].tamingTarget[j];

            player[i].tamingTarget[kMaxMacroTrace - 1] = c;
        }
    }
    else
        nw_SendDisplayMessage(i, kTamingFailed);
}

// ----------------------------------------------------------------- //
float sk_GetMagicResistance(int p) // server
// ----------------------------------------------------------------- //

{
    float resist;
    float resist1;
    float low; // merge 6/29/01
    float high; // merge 6/29/01
    char skillStr[kStringLength], temp[kStringLength];
    TBoolean wearingRobeOfResistance = false;
    int c1;
    // int                  itemDamage;

    resist1 = (float)sk_GetSkillLevel(player[p].skill[kResistingMagic].level);
    if (resist1 < 4)
    {
        resist1 = 4;
    }

    if (in_ItemEquipedServer(p, kGrayRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kLightBlueRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kRedRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kBlueRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kBrownRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, KBlackRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kGreenRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kPurpleRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kYellowRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kPlumRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kSandyBrownRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kSlateRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kLotusRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kCopperRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kDarkJadeRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kAquaRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kJamRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kPeachRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kHibiscusRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kPeachRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kVioletRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kIndigoRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kAmethystRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kUniversityRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kCobaltRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kMaraliMossRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kOliveRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kWelifPineRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kMharineRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kLavenderRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kOrangeRobeResistance))
        wearingRobeOfResistance = true;

    c1 = player[p].creatureIndex;

    if (wearingRobeOfResistance) // lowers resistance as robe wears //Varto edit 3-29-19
    {
        if (creature[c1].inventory[player[p].arm[kTorso]].itemCount > 127)
            resist1 = resist1 * 2.0;
        else if (creature[c1].inventory[player[p].arm[kTorso]].itemCount > 80)
            resist1 = resist1 * 1.4;
        else if (creature[c1].inventory[player[p].arm[kTorso]].itemCount > 60)
            resist1 = resist1 * 1.4;
        else if (creature[c1].inventory[player[p].arm[kTorso]].itemCount > 40)
            resist1 = resist1 * 1.4;
        else if (creature[c1].inventory[player[p].arm[kTorso]].itemCount > 20)
            resist1 = resist1 * 1.4;
        else if (creature[c1].inventory[player[p].arm[kTorso]].itemCount > 0)
            resist1 = resist1 * 1.4;
    }

    resist = (float)resist1 * 10;
    if (resist > 99)
    {
        resist = 99;
    }

    if (player[p].characterClass == 3 || player[p].characterClass == 4 || player[p].characterClass == 5)
    {
        high = resist * .75;
    }

    if (player[p].characterClass == 1 || player[p].characterClass == 2)
    {
        high = resist * .9;
    }

    if (player[p].characterClass != 1 && player[p].characterClass != 2 && player[p].characterClass != 3 && player[p].characterClass != 4 && player[p].characterClass != 5)
    {
        high = resist;
    }

    low = 0.6 * resist;

    // Varto 11 through 13 scaling, wizards scale higher than druids/clerics

    if (player[p].characterClass == 1 && sk_GetSkillLevel(player[p].skill[kResistingMagic].level) == 11)
    {
        low = low + 2;
    }

    if (player[p].characterClass == 1 && sk_GetSkillLevel(player[p].skill[kResistingMagic].level) == 12)
    {
        low = low + 4;
    }

    if (player[p].characterClass == 1 && sk_GetSkillLevel(player[p].skill[kResistingMagic].level) == 13)

    {
        low = low + 6;
    }

    if (player[p].characterClass == 2 && sk_GetSkillLevel(player[p].skill[kResistingMagic].level) == 11)
    {
        low = low + 2;
    }

    if (player[p].characterClass == 2 && sk_GetSkillLevel(player[p].skill[kResistingMagic].level) == 12)

    {
        low = low + 4;
    }

    if (player[p].characterClass == 2 && sk_GetSkillLevel(player[p].skill[kResistingMagic].level) == 13)

    {
        low = low + 6;
    }

    if (player[p].characterClass == 6 && sk_GetSkillLevel(player[p].skill[kResistingMagic].level) == 11)

    {
        low = low + 4;
    }

    if (player[p].characterClass == 6 && sk_GetSkillLevel(player[p].skill[kResistingMagic].level) == 12)

    {
        low = low + 8;
    }

    if (player[p].characterClass == 6 && sk_GetSkillLevel(player[p].skill[kResistingMagic].level) == 13)

    {
        low = low + 12;
    }

    // Slower scaling past 13
    if (sk_GetSkillLevel(player[p].skill[kResistingMagic].level) > 13 && player[p].characterClass == 6)
    {
        low = low + (sk_GetSkillLevel(player[p].skill[kResistingMagic].level) - 13) + 12;
    }

    if (sk_GetSkillLevel(player[p].skill[kResistingMagic].level) > 13 && player[p].characterClass == 1)
    {
        low = low + (sk_GetSkillLevel(player[p].skill[kResistingMagic].level) - 13) + 6;
    }

    if (sk_GetSkillLevel(player[p].skill[kResistingMagic].level) > 13 && player[p].characterClass == 2)
    {
        low = low + (sk_GetSkillLevel(player[p].skill[kResistingMagic].level) - 13) + 6;
    }

    if (low > 88)
    {
        low = 88;
    }

    resist = tb_Rnd(tb_Round(low), tb_Round(high)); // merge 6/29/01

    if (in_ItemEquipedServer(p, kGMRobe))
        resist = 100;

    if (creature[c1].godMode)
        resist = 99;

    // strcpy(skillStr, "");
    // strcat(skillStr, "Low: ");
    // tb_NumToString(low, temp);
    // strcat(skillStr, temp);
    // nw_SendTextToClient(p, skillStr,0);

    // strcpy(skillStr, "");
    // strcat(skillStr, "High: ");
    // tb_NumToString(high, temp);
    // strcat(skillStr, temp);
    // nw_SendTextToClient(p, skillStr,0);

    // strcpy(skillStr, "");
    // strcat(skillStr, "Resist: ");
    // tb_NumToString(resist, temp);
    // strcat(skillStr, temp);
    // nw_SendTextToClient(p, skillStr,0);

    resist = (100 - resist) / 100;

    return (resist);
}

// ----------------------------------------------------------------- //
void sk_DamageMagicRobe(int p) // server
// ----------------------------------------------------------------- //

{
    TBoolean wearingRobeOfResistance = false;
    int c1;
    int itemDamage;

    if (in_ItemEquipedServer(p, kGrayRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kLightBlueRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kRedRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kBlueRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kBrownRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, KBlackRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kGreenRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kPurpleRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kYellowRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kPlumRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kSandyBrownRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kSlateRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kLotusRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kCopperRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kDarkJadeRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kAquaRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kJamRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kPeachRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kHibiscusRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kPeachRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kVioletRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kIndigoRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kAmethystRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kUniversityRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kCobaltRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kMaraliMossRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kOliveRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kWelifPineRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kMharineRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kLavenderRobeResistance))
        wearingRobeOfResistance = true;
    else if (in_ItemEquipedServer(p, kOrangeRobeResistance))
        wearingRobeOfResistance = true;

    if (wearingRobeOfResistance)
    {
        c1 = player[p].creatureIndex;
        itemDamage = 1; // tb_Rnd(3,6);//15;

        if (creature[c1].inventory[player[p].arm[kTorso]].itemCount - itemDamage < 0)
            itemDamage = creature[c1].inventory[player[p].arm[kTorso]].itemCount;

        nw_SendToClientDropFromInventorySlot(creature[c1].playerIndex, kDamageItem, player[p].arm[kTorso], itemDamage, 0);

        if (creature[c1].inventory[player[p].arm[kTorso]].itemCount > 0)
            creature[c1].inventory[player[p].arm[kTorso]].itemCount = creature[c1].inventory[player[p].arm[kTorso]].itemCount - itemDamage;

        if (creature[c1].inventory[player[p].arm[kTorso]].itemCount == 0)
        {
            if (itemList[creature[c1].inventory[player[p].arm[kTorso]].itemID].desiredCount > 0)
                in_ItemDestroyed(creature[c1].inventory[player[p].arm[kTorso]].itemID, 1);

            creature[c1].inventory[player[p].arm[kTorso]].itemID = 0;

            player[p].arm[kTorso] = 0;
        }
    }
}

// ----------------------------------------------------------------- //
TBoolean sk_CastSpellOnCreature(int cc, int ct, int spell, int successChance, TBoolean fieldSpell, int *value) // server
// ---------------------------------------------------------------- //
{
    float damage;
    float damage1;
    float damage2;
    int blaze1;
    int blaze2;
    float blaze3;
    float heal;
    float poison;
    float resist = 0;
    // int                                      fxIndex;
    int j;
    unsigned long currentTime;
    int reflect;
    float bonus;
    int effect;
    TBoolean retailiate;
    TBoolean usingRing;
    int ringDamage;
    int level;
    char skillStr[kStringLength], temp[kStringLength], text[kStringLength];
    float creatureresistance;

    usingRing = false;
    (*value) = 0;
    // Check for Ring & damage it

    if (creature[cc].npcIndex != 0) // npc casting <=> ring
    {
        usingRing = true;
        cr_SpeakSpell(cc, ct, spell);
    }

    // Check for a magic ring if it's a player
    if (creature[cc].playerIndex != 0)
    {
        if (player[creature[cc].playerIndex].arm[kRightFinger] != 0 && itemList[creature[cc].inventory[player[creature[cc].playerIndex].arm[kRightFinger]].itemID].spell == spell)
        {
            usingRing = true;
            ringDamage = tb_Rnd(10, 15);
            nw_SendToClientDropFromInventorySlot(cc, kDamageItem, player[creature[cc].playerIndex].arm[kRightFinger], ringDamage, 0);

            if (creature[cc].inventory[player[creature[cc].playerIndex].arm[kRightFinger]].itemCount <= ringDamage)
            {
                if (itemList[creature[cc].inventory[player[creature[cc].playerIndex].arm[kRightFinger]].itemID].desiredCount > 0)
                    in_ItemDestroyed(creature[cc].inventory[player[creature[cc].playerIndex].arm[kRightFinger]].itemID, 1);

                creature[cc].inventory[player[creature[cc].playerIndex].arm[kRightFinger]].itemID = 0;

                player[creature[cc].playerIndex].arm[kRightFinger] = 0;
            }
            else
                creature[cc].inventory[player[creature[cc].playerIndex].arm[kRightFinger]].itemCount = creature[cc].inventory[player[creature[cc].playerIndex].arm[kRightFinger]].itemCount - ringDamage;
        }

        if (!usingRing)
            if (player[creature[cc].playerIndex].arm[kLeftFinger] != 0 && itemList[creature[cc].inventory[player[creature[cc].playerIndex].arm[kLeftFinger]].itemID].spell == spell)
            {
                usingRing = true;
                ringDamage = tb_Rnd(10, 15);
                nw_SendToClientDropFromInventorySlot(cc, kDamageItem, player[creature[cc].playerIndex].arm[kLeftFinger], ringDamage, 0);

                if (creature[cc].inventory[player[creature[cc].playerIndex].arm[kLeftFinger]].itemCount <= ringDamage)
                {
                    if (itemList[creature[cc].inventory[player[creature[cc].playerIndex].arm[kLeftFinger]].itemID].desiredCount > 0)
                        in_ItemDestroyed(creature[cc].inventory[player[creature[cc].playerIndex].arm[kLeftFinger]].itemID, 1);

                    creature[cc].inventory[player[creature[cc].playerIndex].arm[kLeftFinger]].itemID = 0;

                    player[creature[cc].playerIndex].arm[kLeftFinger] = 0;
                }
                else
                    creature[cc].inventory[player[creature[cc].playerIndex].arm[kLeftFinger]].itemCount = creature[cc].inventory[player[creature[cc].playerIndex].arm[kLeftFinger]].itemCount - ringDamage;
            }
    }

    // Get the current time
    currentTime = TickCount();

    //-- get magic bonus -------------------------------------------------------------
    bonus = 1.0;

    if (creature[cc].playerIndex != 0)
    {
        if (itemList[creature[cc].inventory[player[creature[cc].playerIndex].arm[kHead]].itemID].itemType == kWizardHatType)
            bonus = bonus + 0.15;

        if (creatureInfo[creature[ct].id].undead)
            if (in_ItemEquipedServer(creature[cc].playerIndex, kCharmOfUndeath))
                bonus += 0.3;
    }
    else
    {
        // for (j=1;j<creature[cc].level;j++)
        // bonus = bonus + 0.05;

        bonus = 1 + creatureInfo[creature[cc].id].mageryLevel * 0.05;
    }

    if (usingRing)
        bonus = 1.65; // Equivalent to a level 10 spellcaster

    if (creature[cc].godMode)
        bonus = 5;

    //-- get magic resistance -------------------------------------------------------------
    if (creature[ct].npcIndex != 0)
        resist = 0.39; // JS bourrin  //Dave resist=0.5; npc RM
    /*  if (creature[npc[ct].creatureIndex].type=3)
            resist=0.6;
        if (creature[npc[ct].creatureIndex].type=4)
            resist=0.5;
        if (creature[npc[ct].creatureIndex].type=6)
            resist=0.35;

        if (creature[ct].npcIndex==3)
            resist=0.5;  //JS bourrin
        if (creature[ct].npcIndex==4)
            resist=0.4;
        if (creature[ct].npcIndex==5)
            resist=0.4;
        if (creature[ct].npcIndex==6)
            resist=0.2;
        */
    else if (creature[ct].playerIndex != 0)
        resist = sk_GetMagicResistance(creature[ct].playerIndex);
    else
    {
        resist = creatureInfo[creature[ct].id].magicResist;

        for (j = 1; j < (creatureInfo[creature[ct].id].creatureLevel - creature[ct].level) + 1; j++)
            resist = resist * 0.9;
    }

    //--------------------------------------------------------------------------------------

    // if (creature[cc].playerIndex!=0)
    if (creature[cc].godMode)
        creature[ct].magicReflection = false;

    //--------------------------------------------------------------------------------------

    if (fieldSpell == false && !usingRing && creature[cc].playerIndex != 0)
    {
        if (creature[cc].magicPoints >= itemList[spell].price)
        {
            creature[cc].magicPoints = creature[cc].magicPoints - itemList[spell].price;

            if (creature[cc].playerIndex != 0)
                if (player[creature[cc].playerIndex].god)
                    creature[cc].magicPoints = 100;
        }
        else
        {
            return (false);
        }
    }

    // Lightning bolt
    if (spell == kLightningBoltSpell)
    {
        if (creature[ct].playerIndex != 0)
        {
            sk_DamageMagicRobe(creature[ct].playerIndex);
        }

        cr_AddSound(cc, kBoltSnd);

        // creature[cc].soundFX                       = kBoltSnd;
        // creature[cc].soundFXTime               = currentTime;

        retailiate = false;

        if (creature[ct].attackTarget == 0) // if no current target then automatically retaliate
        {
            retailiate = true;
        }

        else
        {
            if (creature[ct].playerIndex == 0)
            {
                if (cr_DistanceBetween(ct, creature[ct].attackTarget) > creatureInfo[creature[ct].id].attackRange)
                {
                    retailiate = true;
                }
            }
        }

        if (creature[ct].playerIndex != 0)
            retailiate = false;

        if (retailiate)
        {
            if (pl_IsThief(ct))
            {
                if (!((creature[cc].row > 2075) && (creature[cc].row < 2310) && (creature[cc].col > 1749) && (creature[cc].col < 2001)))
                {
                    creature[ct].attackTarget = cc;
                    creature[ct].nextAttackTime = currentTime;
                }
            }
            else
            {
                creature[ct].attackTarget = cc;
                creature[ct].nextAttackTime = currentTime;
            }
        }

        if (creature[ct].magicReflection)
        {
            creature[ct].magicReflection = false;
            ct = cc;

            if (creature[ct].playerIndex != 0)
                resist = sk_GetMagicResistance(creature[ct].playerIndex);

            // resist=(float)((151-((float)player[creature[ct].playerIndex].skill[kResistingMagic].level+tb_Round((float)(creature[ct].intelligence+creature[ct].intelligenceOffset)/2)))/100);
            else
            {
                resist = creatureInfo[creature[ct].id].magicResist;

                for (j = 1; j < creature[ct].level; j++)
                    resist = resist * 0.9;
            }
        }
        fx_CreatureServerFX(cc, cc, kLightEllipse, (3 * 60), 10);

        fx_CreatureServerFX(cc, ct, kLightningBolt, (3 * 60), 0);
        fx_CreatureServerFX(ct, cc, kLightningBoltReverse, (3 * 60), 0);

        if (creature[cc].playerIndex != 0)
        {
            damage = tb_Rnd(16, 20) + (sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryWizard].level) * 3);
        }
        else
            damage = tb_Rnd(16, 20) + creatureInfo[creature[cc].id].mageryLevel * 2; // tb_Round(creatureInfo[creature[cc].id].maxMagicPoints/10);

        if (usingRing)
            damage = tb_Rnd(16, 20) + 30;

        damage = damage * bonus;

        damage = damage * resist;

        if (creature[ct].magicDamageReduction < 1.0)
            damage = tb_Round((float)damage * creature[ct].magicDamageReduction);

        if (damage > 0)
        {
            if (damage > creature[ct].hitPoints)
                damage = creature[ct].hitPoints;
            creature[ct].hitPoints = creature[ct].hitPoints - damage;

            if (creature[ct].hitPoints == 0)
            {
                cr_setDieTime(ct, (currentTime + 120));

                if (creature[ct].godMode == false && creature[ct].noDeath == false)
                    tx_CreatureTalkText(cc, ct, kKillingTalk);
            }
            if (player[creature[cc].playerIndex].morph != 0) // morphed druids
            {
                tx_CreatureTalkText(cc, ct, kMorphedTalk);
            }
            else

                tx_CreatureTalkText(cc, ct, kAttackingTalk);

            // cr_Dead(ct);

            if (creature[ct].playerIndex != 0)
            {
                player[creature[ct].playerIndex].sendStatsRefresh = true;
                sk_ResistingSpells(cc, creature[ct].playerIndex, successChance);
            }
        }
    }

    //-- Fireball spell --------------------------------------------------------------
    if (spell == kFireballSpell)
    {
        fx_CreatureServerFX(cc, cc, kLightEllipse, (3 * 60), 10);

        if (creature[ct].magicReflection)
        {
            creature[ct].magicReflection = false;
            ct = cc;
        }

        cr_AddSound(cc, kFireballSnd);

        gr_CreateDistanceSpell(cc, ct, kFireballSpell, successChance);
    }

    //-- Fireblast spell --------------------------------------------------------------
    if (spell == kFireblastSpell)
    {
        if (creature[ct].playerIndex != 0)
            sk_DamageMagicRobe(creature[ct].playerIndex);

        // cr_AddSound(cc, kBoltSnd);

        retailiate = false;

        if (creature[ct].attackTarget == 0) // if no current target then automatically retaliate
            retailiate = true;
        else if (creature[ct].playerIndex == 0)
            if (cr_DistanceBetween(ct, creature[ct].attackTarget) > creatureInfo[creature[ct].id].attackRange)
                retailiate = true;

        if (creature[ct].playerIndex != 0)
            retailiate = false;

        if (retailiate)
        {
            if (pl_IsThief(ct))
            {
                if (!((creature[cc].row > 2075) && (creature[cc].row < 2310) && (creature[cc].col > 1749) && (creature[cc].col < 2001)))
                {
                    creature[ct].attackTarget = cc;
                    creature[ct].nextAttackTime = currentTime;
                }
            }
            else
            {
                creature[ct].attackTarget = cc;
                creature[ct].nextAttackTime = currentTime;
            }
        }

        if (creature[ct].magicReflection)
        {
            creature[ct].magicReflection = false;
            ct = cc;

            if (creature[ct].playerIndex != 0)
                resist = sk_GetMagicResistance(creature[ct].playerIndex);
            else
                resist = 0; // reflection sent to the ancient dragon, 0 damage
        }

        fx_CreatureServerFX(cc, cc, kLightEllipse, (3 * 60), 10);

        fx_CreatureServerFX(ct, ct, kFireblastX, (2 * 60), 0);

        if (creature[cc].playerIndex != 0)
        {
            damage = tb_Rnd(60, 75) + (sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryWizard].level) * 2);
        }
        else
            damage = tb_Rnd(50, 65) + creatureInfo[creature[cc].id].mageryLevel * 2; // tb_Round(creatureInfo[creature[cc].id].maxMagicPoints/10);

        if (usingRing)
            damage = tb_Rnd(60, 75) + 20;

        damage = damage * bonus;

        damage = damage * resist;

        if (creature[ct].magicDamageReduction < 1.0)
            damage = tb_Round((float)damage * creature[ct].magicDamageReduction);

        if (damage > 0)
        {
            if (damage > creature[ct].hitPoints)
                damage = creature[ct].hitPoints;

            creature[ct].hitPoints = creature[ct].hitPoints - damage;

            if (creature[ct].hitPoints == 0)
            {
                cr_setDieTime(ct, (currentTime + 120));

                if (creature[ct].godMode == false && creature[ct].noDeath == false)
                    tx_CreatureTalkText(cc, ct, kKillingTalk);
            }
            else
                tx_CreatureTalkText(cc, ct, kAttackingTalk);

            // cr_Dead(ct);

            if (creature[ct].playerIndex != 0)
            {
                player[creature[ct].playerIndex].sendStatsRefresh = true;
                sk_ResistingSpells(cc, creature[ct].playerIndex, successChance);
            }
        }
    }

    //-- Magic Missile spell --------------------------------------------------------------
    if (spell == kMagicMissileSpell)
    {
        fx_CreatureServerFX(cc, cc, kLightEllipse, (3 * 60), 10);

        if (creature[ct].magicReflection)
        {
            creature[ct].magicReflection = false;
            ct = cc;
        }

        // cr_AddSound(cc, kFireballSnd);
        gr_CreateDistanceSpell(cc, ct, kMagicMissileSpell, successChance);
    }

    //-- Fireblast3 spell --------------------------------------------------------------
    if (spell == kFireblast3Spell)
    {
        if (creature[ct].playerIndex != 0)
            sk_DamageMagicRobe(creature[ct].playerIndex);

        // cr_AddSound(cc, kBoltSnd);

        retailiate = false;

        if (creature[ct].attackTarget == 0) // if no current target then automatically retaliate
            retailiate = true;
        else if (creature[ct].playerIndex == 0)
            if (cr_DistanceBetween(ct, creature[ct].attackTarget) > creatureInfo[creature[ct].id].attackRange)
                retailiate = true;

        if (creature[ct].playerIndex != 0)
            retailiate = false;

        if (retailiate)
        {
            if (pl_IsThief(ct))
            {
                if (!((creature[cc].row > 2075) && (creature[cc].row < 2310) && (creature[cc].col > 1749) && (creature[cc].col < 2001)))
                {
                    creature[ct].attackTarget = cc;
                    creature[ct].nextAttackTime = currentTime;
                }
            }
            else
            {
                creature[ct].attackTarget = cc;
                creature[ct].nextAttackTime = currentTime;
            }
        }

        if (creature[ct].magicReflection)
        {
            creature[ct].magicReflection = false;
            ct = cc;

            if (creature[ct].playerIndex != 0)
                resist = sk_GetMagicResistance(creature[ct].playerIndex);

            else
            {
                resist = creatureInfo[creature[ct].id].magicResist;
                for (j = 1; j < creature[ct].level; j++)
                    resist = resist * 0.9;
            }
        }

        fx_CreatureServerFX(cc, cc, kLightEllipse, (3 * 60), 10);

        fx_CreatureServerFX(cc, ct, kFireblast3X, (3 * 60), 0);

        if (creature[cc].playerIndex != 0)
        {
            if (player[creature[cc].playerIndex].god)
            {
                damage = 1000;
                resist = 1;
            }
            else
                damage = tb_Rnd(9, 20) + (sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryWizard].level) * 2);
        }
        else
            damage = tb_Rnd(8, 15) + creatureInfo[creature[cc].id].mageryLevel * 2; // tb_Round(creatureInfo[creature[cc].id].maxMagicPoints/10);

        if (usingRing)
            damage = tb_Rnd(9, 20) + 20;

        damage = damage * bonus;

        damage = damage * resist;

        if (creature[ct].magicDamageReduction < 1.0)
            damage = tb_Round((float)damage * creature[ct].magicDamageReduction);

        if (damage > 0)
        {
            if (damage > creature[ct].hitPoints)
                damage = creature[ct].hitPoints;

            creature[ct].hitPoints = creature[ct].hitPoints - damage;

            if (creature[ct].hitPoints == 0)
            {
                cr_setDieTime(ct, (currentTime + 120));

                if (creature[ct].godMode == false && creature[ct].noDeath == false)
                    tx_CreatureTalkText(cc, ct, kKillingTalk);
            }
            else
                tx_CreatureTalkText(cc, ct, kAttackingTalk);

            // cr_Dead(ct);

            if (creature[ct].playerIndex != 0)
            {
                player[creature[ct].playerIndex].sendStatsRefresh = true;
                sk_ResistingSpells(cc, creature[ct].playerIndex, successChance);
            }
        }
    }

    //-- Fireblast4 spell --------------------------------------------------------------
    if (spell == kFireblast4Spell)
    {
        if (creature[ct].playerIndex != 0)
            sk_DamageMagicRobe(creature[ct].playerIndex);

        // cr_AddSound(cc, kBoltSnd);

        retailiate = false;

        if (creature[ct].attackTarget == 0) // if no current target then automatically retaliate
            retailiate = true;
        else if (creature[ct].playerIndex == 0)
            if (cr_DistanceBetween(ct, creature[ct].attackTarget) > creatureInfo[creature[ct].id].attackRange)
                retailiate = true;

        if (creature[ct].playerIndex != 0)
            retailiate = false;

        if (retailiate)
        {
            if (pl_IsThief(ct))
            {
                if (!((creature[cc].row > 2075) && (creature[cc].row < 2310) && (creature[cc].col > 1749) && (creature[cc].col < 2001)))
                {
                    creature[ct].attackTarget = cc;
                    creature[ct].nextAttackTime = currentTime;
                }
            }
            else
            {
                creature[ct].attackTarget = cc;
                creature[ct].nextAttackTime = currentTime;
            }
        }

        if (creature[ct].magicReflection)
        {
            creature[ct].magicReflection = false;
            ct = cc;

            if (creature[ct].playerIndex != 0)
                resist = sk_GetMagicResistance(creature[ct].playerIndex);

            // resist=(float)((151-((float)player[creature[ct].playerIndex].skill[kResistingMagic].level+tb_Round((float)(creature[ct].intelligence+creature[ct].intelligenceOffset)/2)))/100);
            else
            {
                resist = creatureInfo[creature[ct].id].magicResist;
                for (j = 1; j < creature[ct].level; j++)
                    resist = resist * 0.9;
            }
        }

        fx_CreatureServerFX(cc, cc, kLightEllipse, (3 * 60), 10);
        fx_CreatureServerFX(cc, ct, kSparkle, (3 * 60), 0);

        fx_CreatureServerFX(cc, ct, kFireblast4X, (3 * 60), 0);

        if (creature[cc].playerIndex != 0)
        {
            if (player[creature[cc].playerIndex].god)
            {
                damage = 1000;
                resist = 1;
            }
            else
                damage = tb_Rnd(9, 20) + (sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryWizard].level) * 2);
        }
        else
            damage = tb_Rnd(8, 15) + creatureInfo[creature[cc].id].mageryLevel * 2; // tb_Round(creatureInfo[creature[cc].id].maxMagicPoints/10);

        if (usingRing)
            damage = tb_Rnd(9, 20) + 20;

        damage = damage * bonus;

        damage = damage * resist;

        if (creature[ct].magicDamageReduction < 1.0)
            damage = tb_Round((float)damage * creature[ct].magicDamageReduction);

        if (damage > 0)
        {
            if (damage > creature[ct].hitPoints)
                damage = creature[ct].hitPoints;

            creature[ct].hitPoints = creature[ct].hitPoints - damage;

            if (creature[ct].hitPoints == 0)
            {
                cr_setDieTime(ct, (currentTime + 120));

                if (creature[ct].godMode == false && creature[ct].noDeath == false)
                    tx_CreatureTalkText(cc, ct, kKillingTalk);
            }
            else
                tx_CreatureTalkText(cc, ct, kAttackingTalk);

            // cr_Dead(ct);

            if (creature[ct].playerIndex != 0)
            {
                player[creature[ct].playerIndex].sendStatsRefresh = true;
                sk_ResistingSpells(cc, creature[ct].playerIndex, successChance);
            }
        }
    }

    //-- Fireblast5 spell --------------------------------------------------------------
    if (spell == kFireblast5Spell)
    {
        if (creature[ct].playerIndex != 0)
            sk_DamageMagicRobe(creature[ct].playerIndex);

        // cr_AddSound(cc, kBoltSnd);

        retailiate = false;

        if (creature[ct].attackTarget == 0) // if no current target then automatically retaliate
            retailiate = true;
        else if (creature[ct].playerIndex == 0)
            if (cr_DistanceBetween(ct, creature[ct].attackTarget) > creatureInfo[creature[ct].id].attackRange)
                retailiate = true;

        if (creature[ct].playerIndex != 0)
            retailiate = false;

        if (retailiate)
        {
            if (pl_IsThief(ct))
            {
                if (!((creature[cc].row > 2075) && (creature[cc].row < 2310) && (creature[cc].col > 1749) && (creature[cc].col < 2001)))
                {
                    creature[ct].attackTarget = cc;
                    creature[ct].nextAttackTime = currentTime;
                }
            }
            else
            {
                creature[ct].attackTarget = cc;
                creature[ct].nextAttackTime = currentTime;
            }
        }

        if (creature[ct].magicReflection)
        {
            creature[ct].magicReflection = false;
            ct = cc;

            if (creature[ct].playerIndex != 0)
                resist = sk_GetMagicResistance(creature[ct].playerIndex);

            // resist=(float)((151-((float)player[creature[ct].playerIndex].skill[kResistingMagic].level+tb_Round((float)(creature[ct].intelligence+creature[ct].intelligenceOffset)/2)))/100);
            else
            {
                resist = creatureInfo[creature[ct].id].magicResist;
                for (j = 1; j < creature[ct].level; j++)
                    resist = resist * 0.9;
            }
        }

        fx_CreatureServerFX(cc, cc, kLightEllipse, (3 * 60), 10);

        fx_CreatureServerFX(cc, ct, kFireblast5X, (3 * 60), 0);

        if (creature[cc].playerIndex != 0)
        {
            if (player[creature[cc].playerIndex].god)
            {
                damage = 1000;
                resist = 1;
            }
            else
                damage = tb_Rnd(9, 20) + (sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryWizard].level) * 2);
        }
        else
            damage = tb_Rnd(9, 20) + creatureInfo[creature[cc].id].mageryLevel * 2; // tb_Round(creatureInfo[creature[cc].id].maxMagicPoints/10);

        if (usingRing)
            damage = tb_Rnd(9, 20) + 20;

        damage = damage * bonus;

        damage = damage * resist;

        if (creature[ct].magicDamageReduction < 1.0)
            damage = tb_Round((float)damage * creature[ct].magicDamageReduction);

        if (damage > 0)
        {
            if (damage > creature[ct].hitPoints)
                damage = creature[ct].hitPoints;

            creature[ct].hitPoints = creature[ct].hitPoints - damage;

            if (creature[ct].hitPoints == 0)
            {
                cr_setDieTime(ct, (currentTime + 120));

                if (creature[ct].godMode == false && creature[ct].noDeath == false)
                    tx_CreatureTalkText(cc, ct, kKillingTalk);
            }
            else
                tx_CreatureTalkText(cc, ct, kAttackingTalk);

            // cr_Dead(ct);

            if (creature[ct].playerIndex != 0)
            {
                player[creature[ct].playerIndex].sendStatsRefresh = true;
                sk_ResistingSpells(cc, creature[ct].playerIndex, successChance);
            }
        }
    }

    //--Summon Target Spell------------------------------------------------------------
    if (spell == kSummonTargetSpell)
    {
        np_GetNPCName(creature[cc].npcIndex, temp);

        if ((temp[0] == 'L') && (temp[1] == 'u') && (temp[2] == 'c') && (temp[3] == 'y'))
        {
            if (player[ct].online)
            {
                pl_PlayerMoveTo(creature[ct].playerIndex, 1883, 1320);

                if (creature[player[ct].creatureIndex].hiding == false)
                    fx_CreatureServerFX(player[ct].creatureIndex, player[ct].creatureIndex, kSparkle, (5 * 60), 0);

                if (tb_Rnd(1, 100) == 1)
                {
                    skillStr[0] = 'F';
                    skillStr[1] = 'l';
                    skillStr[2] = 'y';
                    skillStr[3] = ',';
                    skillStr[4] = ' ';
                    skillStr[5] = 'Y';
                    skillStr[6] = 'o';
                    skillStr[7] = 'u';
                    skillStr[8] = ' ';
                    skillStr[9] = 'F';
                    skillStr[10] = 'o';
                    skillStr[11] = 'o';
                    skillStr[12] = 'l';
                    skillStr[13] = 's';
                    skillStr[14] = '!';
                    skillStr[15] = '\0';

                    nw_SendTextToClient(ct, skillStr, 0);
                }

                return false;
            }
        }

        else
        {
            if (player[ct].online)
            {
                pl_PlayerMoveTo(ct, creature[cc].row + tb_Rnd(0, 3) - 2, creature[cc].col + tb_Rnd(0, 3) - 2);

                if (creature[player[ct].creatureIndex].hiding == false)
                    fx_CreatureServerFX(player[ct].creatureIndex, player[ct].creatureIndex, kSparkle, (5 * 60), 0);

                if (tb_Rnd(1, 100) == 1)
                {
                    skillStr[0] = 'F';
                    skillStr[1] = 'l';
                    skillStr[2] = 'y';
                    skillStr[3] = ',';
                    skillStr[4] = ' ';
                    skillStr[5] = 'y';
                    skillStr[6] = 'o';
                    skillStr[7] = 'u';
                    skillStr[8] = ' ';
                    skillStr[9] = 'f';
                    skillStr[10] = 'o';
                    skillStr[11] = 'o';
                    skillStr[12] = 'l';
                    skillStr[13] = 's';
                    skillStr[14] = '!';
                    skillStr[15] = '\0';

                    nw_SendTextToClient(ct, skillStr, 0);
                }

                return false;
            }
        }
    }

    //-- resurrect spell --------------------------------------------------------------
    if (spell == kResurrectSpell)
    {
        fx_CreatureServerFX(cc, cc, kLightEllipse, (3 * 60), 10);
        fx_CreatureServerFX(ct, ct, kResX, (5 * 60), 0);

        player[creature[ct].playerIndex].dead = false;
        player[creature[ct].playerIndex].sendStatsRefresh = true;
        creature[player[ct].creatureIndex].hitPoints = 25;

        if (creature[ct].strength < creature[ct].hitPoints)
            creature[ct].hitPoints = creature[ct].strength;

        creature[ct].magicPoints = 25;

        if (creature[ct].intelligence < creature[ct].magicPoints)
            creature[ct].magicPoints = creature[ct].intelligence;
    }

    //-- lesser heal spell --------------------------------------------------------------
    if (spell == kLesserHealSpell)
    {
        if (fieldSpell == false)
        {
            fx_CreatureServerFX(cc, cc, kLightEllipse, (3 * 60), 10);
            fx_CreatureServerFX(ct, ct, kSparkle, (5 * 60), 0);
        }

        level = sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryCleric].level);

        if (level > 6)
            level = 6;

        if (fieldSpell == false)
        {
            if (creature[cc].playerIndex != 0)
                heal = tb_Rnd(10, 20) + level;
            else
                heal = tb_Rnd(10, 20) + creatureInfo[creature[cc].id].mageryLevel; // tb_Round(creatureInfo[creature[cc].id].maxMagicPoints/10);

            if (usingRing)
                heal = tb_Rnd(10, 20) + 10;
        }
        else // casting mass heal
        {
            if (creature[cc].playerIndex != 0)
                heal = tb_Rnd(16, 39) + level;
            else
                heal = tb_Rnd(16, 39) + creatureInfo[creature[cc].id].mageryLevel; // tb_Round(creatureInfo[creature[cc].id].maxMagicPoints/10);

            if (usingRing)
                heal = tb_Rnd(16, 39) + 10;
        }

        heal = heal * bonus;

        if (creature[ct].playerIndex != 0)
        {
            if (creature[ct].hitPoints == creature[ct].strength) // merge 7/28
                return (false);

            if (heal + creature[ct].hitPoints > creature[ct].strength)
                heal = creature[ct].strength - creature[ct].hitPoints;
        }
        else
        {
            if (creature[ct].hitPoints == creatureInfo[creature[ct].id].maxHitPoints) // merge 7/28
                return (false);

            if (heal + creature[ct].hitPoints > creatureInfo[creature[ct].id].maxHitPoints)
                heal = creatureInfo[creature[ct].id].maxHitPoints - creature[ct].hitPoints;
        }

        if (heal > 0)
        {
            creature[ct].hitPoints = creature[ct].hitPoints + heal;

            if (creature[ct].playerIndex != 0)
                player[creature[ct].playerIndex].sendStatsRefresh = true;

            if (creature[ct].master != 0) // 02/07/05 Pets have to stop running once healed
                creature[ct].wounded = false;
        }
    }

    //-- greater heal spell --------------------------------------------------------------
    if (spell == kGreaterHealSpell)
    {
        fx_CreatureServerFX(cc, cc, kLightEllipse, (3 * 60), 10);
        fx_CreatureServerFX(ct, ct, kSparkle, (5 * 60), 0);

        if (creature[cc].playerIndex != 0)
            heal = tb_Rnd(25, 50) + sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryCleric].level);
        else
            heal = tb_Rnd(25, 50) + creatureInfo[creature[cc].id].mageryLevel;

        if (usingRing)
            heal = tb_Rnd(25, 50) + 10;

        heal = heal * bonus;

        if (creature[ct].playerIndex != 0)
        {
            if (creature[ct].hitPoints == creature[ct].strength) // merge 7/28
                return (false);

            if (heal + creature[ct].hitPoints > creature[ct].strength)
                heal = creature[ct].strength - creature[ct].hitPoints;
        }
        else
        {
            if (creature[ct].hitPoints == creatureInfo[creature[ct].id].maxHitPoints) // merge 7/28
                return (false);

            if (heal + creature[ct].hitPoints > creatureInfo[creature[ct].id].maxHitPoints)
                heal = creatureInfo[creature[ct].id].maxHitPoints - creature[ct].hitPoints;
        }

        if (heal > 0)
        {
            creature[ct].hitPoints = creature[ct].hitPoints + heal;

            if (creature[ct].playerIndex != 0)
                player[creature[ct].playerIndex].sendStatsRefresh = true;
        }
    }

    //-- remove curse spell --------------------------------------------------------------
    if (spell == kRemoveCurseSpell)
    {
        fx_CreatureServerFX(cc, cc, kLightEllipse, (3 * 60), 10);
        fx_CreatureServerFX(ct, ct, kSparkle, (5 * 60), 0);

        if (creature[ct].playerIndex > 0)
        {
            if (player[creature[ct].playerIndex].curse & kStenchCurse || player[creature[ct].playerIndex].curse & kBabbleCurse)
            {
                player[creature[ct].playerIndex].curse = 0;
                nw_SendDisplayMessage(creature[ct].playerIndex, kCurseRemoved);
            }
            else
                return (false);
        }
    }

    //-- full heal spell --------------------------------------------------------------
    if (spell == kFullHealSpell)
    {
        fx_CreatureServerFX(cc, cc, kLightEllipse, (3 * 60), 10);
        fx_CreatureServerFX(ct, ct, kSparkle, (5 * 60), 0);

        if (creature[ct].playerIndex != 0)
        {
            if (creature[ct].hitPoints == creature[ct].strength) // merge 7/28
                return (false);

            creature[ct].hitPoints = creature[ct].strength;

            player[creature[ct].playerIndex].sendStatsRefresh = true;
        }
        else
        {
            if (creature[ct].hitPoints == creatureInfo[creature[ct].id].maxHitPoints) // merge 7/28
                return (false);

            creature[ct].hitPoints = creatureInfo[creature[ct].id].maxHitPoints;
        }
    }

    //-- smite spell ------------------------------------------------------------------
    if (spell == kSmiteSpell)
    {
        // Stop attacking cleric
        (*value) = 1;
        if (creature[ct].attackTarget == cc)
        {
            creature[ct].attackTarget = 0;
            creature[ct].possibleTarget = 0;
            creature[ct].nextStrikeTime = 0;
            creature[ct].numberOfStrikes = 0;
            creature[ct].trackRow = 0;
            creature[ct].trackCol = 0;
            creature[ct].tracking = false;
        }

        // Actual damage
        resist = creatureInfo[creature[ct].id].magicResist;
        for (j = 1; j < creature[ct].level; j++)
            resist = resist * 0.9;

        damage = tb_Rnd(15, 20) + (sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryCleric].level) - 7) * 5;

        damage *= 2;

        damage = damage * bonus;

        damage = damage * resist;

        if (creature[ct].magicDamageReduction < 1.0)
            damage = tb_Round((float)damage * creature[ct].magicDamageReduction);

        if (damage > 0)
        {
            cr_AddSound(ct, kExplosionSnd);
            fx_CreatureServerFX(cc, ct, kLightningBolt, (3 * 60), 0);

            if (damage > creature[ct].hitPoints)
                damage = creature[ct].hitPoints;

            creature[ct].hitPoints -= damage;

            if (creature[ct].hitPoints == 0)
                cr_setDieTime(ct, (currentTime + 120));
        }

        fx_CreatureServerFX(cc, cc, kLightEllipse, (5 * 60), 10);

        player[creature[cc].playerIndex].turnUntil = TickCount() + (60 * 20);
    }

    //-- poison spell --------------------------------------------------------------
    if (spell == kPoisonSpell)
    {
        int wmLevel = (sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryWizard].level));
        int range = 0;

        if (creature[ct].playerIndex != 0)
            sk_DamageMagicRobe(creature[ct].playerIndex);

        retailiate = false;

        if (creature[ct].attackTarget == 0) // if no current target then automatically retaliate
            retailiate = true;
        else if (creature[ct].playerIndex == 0)
            if (cr_DistanceBetween(ct, creature[ct].attackTarget) > creatureInfo[creature[ct].id].attackRange)
                retailiate = true;

        if (creature[ct].playerIndex != 0)
            retailiate = false;

        if (retailiate)
        {
            if (pl_IsThief(ct))
            {
                if (!((creature[cc].row > 2075) && (creature[cc].row < 2310) && (creature[cc].col > 1749) && (creature[cc].col < 2001)))
                {
                    creature[ct].attackTarget = cc;
                    creature[ct].nextAttackTime = currentTime;
                }
            }
            else
            {
                creature[ct].attackTarget = cc;
                creature[ct].nextAttackTime = currentTime;
            }
        }

        if (creature[ct].magicReflection)
        {
            creature[ct].magicReflection = false;
            ct = cc;

            if (creature[ct].playerIndex != 0)
                resist = sk_GetMagicResistance(creature[ct].playerIndex);

            // resist=(float)((151-((float)player[creature[ct].playerIndex].skill[kResistingMagic].level+tb_Round((float)(creature[ct].intelligence+creature[ct].intelligenceOffset)/2)))/100);
            else
            {
                resist = creatureInfo[creature[ct].id].magicResist;
                for (j = 1; j < creature[ct].level; j++)
                    resist = resist * 0.9;
            }
        }

        if (fieldSpell == false)
        {
            fx_CreatureServerFX(cc, cc, kLightEllipse, (3 * 60), 10);
            fx_CreatureServerFX(ct, ct, kSparkle, (5 * 60), 0);
        }
        // Dave add 11-06-2010
        // if (pl_AuthorizedTo(cc, kRegularPlayer))

        if (wmLevel <= 4)
            (range = (tb_Rnd(wmLevel, wmLevel + 1)));

        if (wmLevel >= 10)
            (range = (tb_Rnd(wmLevel, wmLevel + 3)));

        else
            range = (tb_Rnd(wmLevel, wmLevel + 2));

        if (creature[cc].playerIndex != 0)
            // poison=1+(sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryWizard].level)/2);
            poison = 1 + range / 2;
        else
            poison = 1 + creatureInfo[creature[cc].id].mageryLevel / 2;

        poison = poison * bonus;

        poison = poison * resist;

        if (creatureInfo[creature[ct].id].immuneToPoison == false)
            if (creature[ct].poison < 100)
                creature[ct].poison = creature[ct].poison + poison;

        if (creature[ct].playerIndex != 0)
        {
            sk_ResistingSpells(cc, creature[ct].playerIndex, successChance);
            nw_SendDisplayMessage(creature[ct].playerIndex, kYouArePoisoned);
        }
    }

    //-- reflective armor spell --------------------------------------------------------------
    if (spell == kReflectiveArmorSpell)
    {

        fx_CreatureServerFX(cc, cc, kLightEllipse, (3 * 60), 10);
        // fx_CreatureServerFX(ct, ct, kSparkle, (5*60), 0);
        fx_CreatureServerFX(ct, ct, kDome2X, (5 * 60), 0);

        if (creature[cc].playerIndex != 0)
            reflect = 8 + (sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryCleric].level) * 2);
        else
            reflect = (tb_Rnd(0, 75) / 2); // Dave tb_Rnd(0,100)/2

        reflect = reflect * bonus;

        if (creature[ct].reflectDamage < reflect)
        {
            creature[ct].reflectDamage = reflect;
            (*value) = 1;
        }

        return true;
    }

    //-- clumsy spell --------------------------------------------------------------
    if (spell == kClumsySpell)
    {
        if (creature[ct].playerIndex != 0)
            sk_DamageMagicRobe(creature[ct].playerIndex);

        retailiate = false;

        if (creature[ct].attackTarget == 0) // if no current target then automatically retaliate
            retailiate = true;
        else if (creature[ct].playerIndex == 0)
            if (cr_DistanceBetween(ct, creature[ct].attackTarget) > creatureInfo[creature[ct].id].attackRange)
                retailiate = true;

        if (creature[ct].playerIndex != 0)
            retailiate = false;

        if (retailiate)
        {
            if (pl_IsThief(ct))
            {
                if (!((creature[cc].row > 2075) && (creature[cc].row < 2310) && (creature[cc].col > 1749) && (creature[cc].col < 2001)))
                {
                    creature[ct].attackTarget = cc;
                    creature[ct].nextAttackTime = currentTime;
                }
            }
            else
            {
                creature[ct].attackTarget = cc;
                creature[ct].nextAttackTime = currentTime;
            }
        }

        fx_CreatureServerFX(cc, cc, kLightEllipse, (3 * 60), 10);

        fx_CreatureServerFX(ct, ct, kSparkle, (5 * 60), 0);

        if (creature[cc].playerIndex != 0)
            effect = sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryWizard].level) * 10;
        else
            effect = creatureInfo[creature[cc].id].mageryLevel * 10;

        creature[ct].dexterityOffset = -1 * tb_Round((float)creature[ct].dexterity * 0.3);

        bonus = (60 * effect);

        bonus = bonus * resist;

        creature[ct].dexterityTime = TickCount() + bonus;

        if (creature[ct].playerIndex != 0)
            player[creature[ct].playerIndex].sendStatsRefresh = true;
    }

    //-- weaken spell --------------------------------------------------------------
    if (spell == kWeakenSpell)
    {
        if (creature[ct].playerIndex != 0)
            sk_DamageMagicRobe(creature[ct].playerIndex);

        retailiate = false;

        if (creature[ct].attackTarget == 0) // if no current target then automatically retaliate
            retailiate = true;
        else if (creature[ct].playerIndex == 0)
            if (cr_DistanceBetween(ct, creature[ct].attackTarget) > creatureInfo[creature[ct].id].attackRange)
                retailiate = true;

        if (creature[ct].playerIndex != 0)
            retailiate = false;

        if (retailiate)
        {
            if (pl_IsThief(ct))
            {
                if (!((creature[cc].row > 2075) && (creature[cc].row < 2310) && (creature[cc].col > 1749) && (creature[cc].col < 2001)))
                {
                    creature[ct].attackTarget = cc;
                    creature[ct].nextAttackTime = currentTime;
                }
            }
            else
            {
                creature[ct].attackTarget = cc;
                creature[ct].nextAttackTime = currentTime;
            }
        }

        fx_CreatureServerFX(cc, cc, kLightEllipse, (3 * 60), 10);

        fx_CreatureServerFX(ct, ct, kSparkle, (5 * 60), 0);

        if (creature[cc].playerIndex != 0)
            effect = sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryWizard].level) * 10;
        else
            effect = creatureInfo[creature[cc].id].mageryLevel * 10;

        creature[ct].strengthOffset = -1 * tb_Round((float)creature[ct].strength * 0.3);

        bonus = (60 * effect);

        bonus = bonus * resist;

        creature[ct].strengthTime = TickCount() + bonus;

        if (creature[ct].playerIndex != 0)
            player[creature[ct].playerIndex].sendStatsRefresh = true;
    }

    //-- simple mind spell --------------------------------------------------------------
    if (spell == kSimpleMindSpell)
    {
        if (creature[ct].playerIndex != 0)
            sk_DamageMagicRobe(creature[ct].playerIndex);

        retailiate = false;

        if (creature[ct].attackTarget == 0) // if no current target then automatically retaliate
            retailiate = true;
        else if (creature[ct].playerIndex == 0)
            if (cr_DistanceBetween(ct, creature[ct].attackTarget) > creatureInfo[creature[ct].id].attackRange)
                retailiate = true;

        if (creature[ct].playerIndex != 0)
            retailiate = false;

        if (retailiate)
        {
            if (pl_IsThief(ct))
            {
                if (!((creature[cc].row > 2075) && (creature[cc].row < 2310) && (creature[cc].col > 1749) && (creature[cc].col < 2001)))
                {
                    creature[ct].attackTarget = cc;
                    creature[ct].nextAttackTime = currentTime;
                }
            }
            else
            {
                creature[ct].attackTarget = cc;
                creature[ct].nextAttackTime = currentTime;
            }
        }

        fx_CreatureServerFX(cc, cc, kLightEllipse, (3 * 60), 10);

        fx_CreatureServerFX(ct, ct, kSparkle, (5 * 60), 0);

        if (creature[cc].playerIndex != 0)
            effect = sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryWizard].level) * 10;
        else
            effect = creatureInfo[creature[cc].id].mageryLevel * 10;

        creature[ct].intelligenceOffset = -1 * tb_Round((float)creature[ct].intelligence * 0.3);

        bonus = (60 * effect);

        bonus = bonus * resist;

        creature[ct].intelligenceTime = TickCount() + bonus;

        if (creature[ct].playerIndex != 0)
            player[creature[ct].playerIndex].sendStatsRefresh = true;
    }

    //-- agility spell --------------------------------------------------------------
    if (spell == kAgilitySpell)
    {
        fx_CreatureServerFX(cc, cc, kLightEllipse, (3 * 60), 10);
        // fx_CreatureServerFX(ct, ct, kSparkle, (5*60), 0);
        fx_CreatureServerFX(ct, ct, kBuffAgiX, (5 * 60), 0);

        if (creature[cc].playerIndex != 0)
            effect = sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryCleric].level) * 10;
        else
            effect = creatureInfo[creature[cc].id].mageryLevel * 10;

        creature[ct].dexterityOffset = tb_Round((float)creature[ct].dexterity * 0.3);

        creature[ct].dexterityTime = TickCount() + (60 * effect);

        if (creature[ct].playerIndex != 0)
            player[creature[ct].playerIndex].sendStatsRefresh = true;

        return true;
    }

    //-- strength spell --------------------------------------------------------------
    if (spell == kStrengthSpell)
    {
        fx_CreatureServerFX(cc, cc, kLightEllipse, (3 * 60), 10);
        // fx_CreatureServerFX(ct, ct, kSparkle, (5*60), 0);
        fx_CreatureServerFX(ct, ct, kBuffStrX, (5 * 60), 0);

        if (creature[cc].playerIndex != 0)
            effect = sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryCleric].level) * 10;
        else
            effect = creatureInfo[creature[cc].id].mageryLevel * 10;

        creature[ct].strengthOffset = tb_Round((float)creature[ct].strength * 0.3);

        creature[ct].strengthTime = TickCount() + (60 * effect);

        if (creature[ct].playerIndex != 0)
            player[creature[ct].playerIndex].sendStatsRefresh = true;

        return true;
    }

    //-- elevate mind spell --------------------------------------------------------------
    if (spell == kElevateMindSpell)
    {
        fx_CreatureServerFX(cc, cc, kLightEllipse, (3 * 60), 10);
        // fx_CreatureServerFX(ct, ct, kSparkle, (5*60), 0);
        fx_CreatureServerFX(ct, ct, kBuffMindX, (5 * 60), 0);

        if (creature[cc].playerIndex != 0)
            effect = sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryCleric].level) * 10;
        else
            effect = creatureInfo[creature[cc].id].mageryLevel * 10;

        creature[ct].intelligenceOffset = tb_Round((float)creature[ct].intelligence * 0.3);

        creature[ct].intelligenceTime = TickCount() + (60 * effect);

        if (creature[ct].playerIndex != 0)
            player[creature[ct].playerIndex].sendStatsRefresh = true;

        return true;
    }

    //-- lesser cure spell --------------------------------------------------------------
    if (spell == kLesserDetoxifySpell)
    {

        fx_CreatureServerFX(cc, cc, kLightEllipse, (3 * 60), 10);
        fx_CreatureServerFX(ct, ct, kSparkle, (5 * 60), 0);

        if (creature[cc].playerIndex != 0)
            heal = tb_Rnd(1, 2);
        else
            heal = tb_Rnd(1, 5);

        heal = heal * bonus;

        if (heal > creature[ct].poison)
            heal = creature[ct].poison;

        if (creature[ct].poison == 0) // merge 7/28
            return (false);

        creature[ct].poison = creature[ct].poison - heal;
    }

    //-- greater cure spell --------------------------------------------------------------
    if (spell == kGreaterDetoxifySpell)
    {
        fx_CreatureServerFX(cc, cc, kLightEllipse, (3 * 60), 10);
        fx_CreatureServerFX(ct, ct, kSparkle, (5 * 60), 0);

        if (creature[cc].playerIndex != 0)
            heal = 2 + tb_Round(sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryCleric].level));
        else
            heal = 2 + creatureInfo[creature[cc].id].mageryLevel;

        heal = heal * bonus;

        if (heal > creature[ct].poison)
            heal = creature[ct].poison;

        if (creature[ct].poison == 0) // merge 7/28
            return (false);

        creature[ct].poison = creature[ct].poison - heal;
    }

    //-- full cure spell --------------------------------------------------------------
    if (spell == kFullDetoxifySpell)
    {

        fx_CreatureServerFX(cc, cc, kLightEllipse, (3 * 60), 10);
        fx_CreatureServerFX(ct, ct, kSparkle, (5 * 60), 0);

        if (creature[ct].poison == 0) // merge 7/28
            return (false);

        creature[ct].poison = 0;
    }

    //-- explosion spell --------------------------------------------------------------
    if (spell == kExplosionSpell)
    {
        if (creature[ct].playerIndex != 0)
            sk_DamageMagicRobe(creature[ct].playerIndex);

        retailiate = false;

        if (creature[ct].attackTarget == 0) // if no current target then automatically retaliate
            retailiate = true;
        else if (creature[ct].playerIndex == 0)
            if (cr_DistanceBetween(ct, creature[ct].attackTarget) > creatureInfo[creature[ct].id].attackRange)
                retailiate = true;

        if (creature[ct].playerIndex != 0)
            retailiate = false;

        if (retailiate)
        {
            if (pl_IsThief(ct))
            {
                if (!((creature[cc].row > 2075) && (creature[cc].row < 2310) && (creature[cc].col > 1749) && (creature[cc].col < 2001)))
                {
                    creature[ct].attackTarget = cc;
                    creature[ct].nextAttackTime = currentTime;
                }
            }
            else
            {
                creature[ct].attackTarget = cc;
                creature[ct].nextAttackTime = currentTime;
            }
        }

        if (creature[ct].magicReflection)
        {
            creature[ct].magicReflection = false;
            ct = cc;

            if (creature[ct].playerIndex != 0)
                resist = sk_GetMagicResistance(creature[ct].playerIndex);

            else
            {
                resist = creatureInfo[creature[ct].id].magicResist;
                for (j = 1; j < creature[ct].level; j++)
                    resist = resist * 0.9;
            }
        }

        cr_AddSound(ct, kExplosionSnd);

        // creature[ct].soundFX                       = kExplosionSnd;
        // creature[ct].soundFXTime               = currentTime;

        fx_CreatureServerFX(cc, cc, kLightEllipse, (3 * 60), 10);
        fx_CreatureServerFX(ct, ct, kLightExplosion, (2 * 60), 0);
        fx_CreatureServerFX(ct, ct, kExplosionX, (3 * 60), 10);

        if (creature[cc].playerIndex != 0)
            damage = tb_Rnd(5, 9) + sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryWizard].level);
        else
            damage = tb_Rnd(5, 9) + creatureInfo[creature[cc].id].mageryLevel;

        damage = damage * bonus;

        damage = damage * resist;

        if (creature[ct].magicDamageReduction < 1.0)
            damage = tb_Round((float)damage * creature[ct].magicDamageReduction);

        if (damage > 0)
        {
            if (damage > creature[ct].hitPoints)
                damage = creature[ct].hitPoints;

            creature[ct].hitPoints = creature[ct].hitPoints - damage;

            if (creature[ct].hitPoints == 0)
            {
                cr_setDieTime(ct, (currentTime + 120));

                if (creature[ct].godMode == false && creature[ct].noDeath == false)
                    tx_CreatureTalkText(cc, ct, kKillingTalk);
            }
            else
                tx_CreatureTalkText(cc, ct, kAttackingTalk);

            // cr_Dead(ct);

            if (creature[ct].playerIndex != 0)
            {
                player[creature[ct].playerIndex].sendStatsRefresh = true;
                sk_ResistingSpells(cc, creature[ct].playerIndex, successChance);
            }
        }
    }

    //-- magic reflection spell --------------------------------------------------------------
    if (spell == kMagicReflectionSpell)
    {
        fx_CreatureServerFX(cc, cc, kLightEllipse, (3 * 60), 10);
        // fx_CreatureServerFX(ct, ct, kSparkle, (5*60), 0);
        fx_CreatureServerFX(ct, ct, kDomeX, (5 * 60), 0);
        // fx_AddServerFX(kSteamFX, (2*60), row, col,0, 0);
        fx_CreatureServerFX(ct, ct, kSteamFX, (1 * 60), 10);
        if (creature[ct].magicReflection) // merge 7/28
        {
            return (false);
        }

        (*value) = 1;
        creature[ct].magicReflection = true;

        return true;
    }

    //-- paralyze spell --------------------------------------------------------------
    if (spell == kParalyzeSpell)
    {
        // Dave add 11-06-2010
        int wmLevel = (sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryWizard].level));
        int range = 0;

        if (creature[ct].playerIndex != 0)
            sk_DamageMagicRobe(creature[ct].playerIndex);

        retailiate = false;

        if (creature[ct].attackTarget == 0) // if no current target then automatically retaliate
            retailiate = true;
        else if (creature[ct].playerIndex == 0)
            if (cr_DistanceBetween(ct, creature[ct].attackTarget) > creatureInfo[creature[ct].id].attackRange)
                retailiate = true;

        if (creature[ct].playerIndex != 0)
            retailiate = false;

        if (retailiate)
        {
            if (pl_IsThief(ct))
            {
                if (!((creature[cc].row > 2075) && (creature[cc].row < 2310) && (creature[cc].col > 1749) && (creature[cc].col < 2001)))
                {
                    creature[ct].attackTarget = cc;
                    creature[ct].nextAttackTime = currentTime;
                }
            }
            else
            {
                creature[ct].attackTarget = cc;
                creature[ct].nextAttackTime = currentTime;
            }
        }

        if (creature[ct].magicReflection)
        {
            creature[ct].magicReflection = false;
            ct = cc;

            if (creature[ct].playerIndex != 0)
                resist = sk_GetMagicResistance(creature[ct].playerIndex);

            else
            {
                resist = creatureInfo[creature[ct].id].magicResist;
                for (j = 1; j < creature[ct].level; j++)
                    resist = resist * 0.9;
            }
        }

        fx_CreatureServerFX(ct, ct, kSparkle, (5 * 60), 0);
        fx_CreatureServerFX(ct, ct, kCreatureSummonX, (1 * 60), 0);

        if (wmLevel <= 4)
            (range = (tb_Rnd(wmLevel - 1, wmLevel + 1)));
        if (wmLevel >= 10)
            (range = (tb_Rnd(wmLevel - 1, wmLevel + 3)));
        else
            range = (tb_Rnd(wmLevel - 1, wmLevel + 2));

        if (creature[cc].playerIndex != 0)
            damage = tb_Rnd(6, 16 + range);
        else
            damage = tb_Rnd(6, 16) + range;

        damage = damage * 60;

        damage = damage * bonus;

        damage = damage * resist;

        if (damage > 0)
        {
            int paraTime = currentTime + damage;
            if (paraTime > creature[ct].paralyzed)
                creature[ct].paralyzed = paraTime;

            if (creature[ct].playerIndex != 0)
            {
                sk_ResistingSpells(cc, creature[ct].playerIndex, successChance);
                nw_SendDisplayMessage(creature[ct].playerIndex, kYouAreParalyzed);
            }
        }
    }

    //-- disorientation spell --------------------------------------------------------------
    if (spell == kDisorientationSpell)
    {
        int wmLevel = (sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryWizard].level));
        int range = 1;

        if (creature[ct].playerIndex != 0)
            sk_DamageMagicRobe(creature[ct].playerIndex);

        retailiate = false;

        if (creature[ct].attackTarget == 0) // if no current target then automatically retaliate
            retailiate = true;
        else if (creature[ct].playerIndex == 0)
            if (cr_DistanceBetween(ct, creature[ct].attackTarget) > creatureInfo[creature[ct].id].attackRange)
                retailiate = true;

        if (creature[ct].playerIndex != 0)
            retailiate = false;

        if (retailiate)
        {
            if (pl_IsThief(ct))
            {
                if (!((creature[cc].row > 2075) && (creature[cc].row < 2310) && (creature[cc].col > 1749) && (creature[cc].col < 2001)))
                {
                    creature[ct].attackTarget = cc;
                    creature[ct].nextAttackTime = currentTime;
                }
            }
            else
            {
                creature[ct].attackTarget = cc;
                creature[ct].nextAttackTime = currentTime;
            }
        }

        if (creature[ct].magicReflection)
        {
            creature[ct].magicReflection = false;
            ct = cc;

            if (creature[ct].playerIndex != 0)
                resist = sk_GetMagicResistance(creature[ct].playerIndex);

            // resist=(float)((151-((float)player[creature[ct].playerIndex].skill[kResistingMagic].level+tb_Round((float)(creature[ct].intelligence+creature[ct].intelligenceOffset)/2)))/100);
            else
            {
                resist = creatureInfo[creature[ct].id].magicResist;
                for (j = 1; j < creature[ct].level; j++)
                    resist = resist * 0.9;
            }
        }

        if (fieldSpell == false)
        {
            fx_CreatureServerFX(cc, cc, kLightEllipse, (3 * 60), 10);
            fx_CreatureServerFX(ct, ct, kSparkle, (5 * 60), 0);
            fx_CreatureServerFX(ct, ct, kSparkle4, (7 * 60), 0);

            if (pl_AuthorizedTo(cc, kRegularPlayer))
            {
                if (wmLevel == 8)
                    (range = (tb_Rnd(5, 8)));

                if (wmLevel == 9)
                    (range = (tb_Rnd(6, 9)));

                if (wmLevel == 10)
                    (range = (tb_Rnd(7, 10)));

                if (wmLevel == 11)
                    (range = (tb_Rnd(8, 11)));

                if (wmLevel == 12)
                    (range = (tb_Rnd(9, 12)));

                if (wmLevel >= 13)
                    (range = (tb_Rnd(10, 13)));
            }

            else
                range = (tb_Rnd(20, 30));

            if (creature[cc].playerIndex != 0)
                // damage=tb_Rnd(10,20)+sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryWizard].level);
                damage = (tb_Rnd(10, 20) + range * 2);
            else
                damage = tb_Rnd(10, 20) + creatureInfo[creature[cc].id].mageryLevel * 2;
        }
        else // casting disorient fiel - reduce effect
        {
            if (creature[cc].playerIndex != 0)
                damage = tb_Rnd(3, 5) + sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryWizard].level) / 2;
            else
                damage = tb_Rnd(3, 5) + creatureInfo[creature[cc].id].mageryLevel / 2;
        }

        damage = damage * 60;

        damage = damage * bonus;

        damage = damage * resist;

        if (damage > 0)
        {
            int disoTime = currentTime + damage;
            if (disoTime > creature[ct].disorientation)
                creature[ct].disorientation = disoTime;

            if (creature[ct].playerIndex != 0)
            {
                sk_ResistingSpells(cc, creature[ct].playerIndex, successChance);
                nw_SendDisplayMessage(creature[ct].playerIndex, kYouAreDisoriented);
            }
        }
    }

    //-- drain mana spell --------------------------------------------------------------
    if (spell == kDrainManaSpell)
    {
        if (creature[ct].playerIndex != 0)
            sk_DamageMagicRobe(creature[ct].playerIndex);

        retailiate = false;

        if (creature[ct].attackTarget == 0) // if no current target then automatically retaliate
            retailiate = true;
        else if (creature[ct].playerIndex == 0)
            if (cr_DistanceBetween(ct, creature[ct].attackTarget) > creatureInfo[creature[ct].id].attackRange)
                retailiate = true;

        if (creature[ct].playerIndex != 0)
            retailiate = false;

        if (retailiate)
        {
            if (pl_IsThief(ct))
            {
                if (!((creature[cc].row > 2075) && (creature[cc].row < 2310) && (creature[cc].col > 1749) && (creature[cc].col < 2001)))
                {
                    creature[ct].attackTarget = cc;
                    creature[ct].nextAttackTime = currentTime;
                }
            }
            else
            {
                creature[ct].attackTarget = cc;
                creature[ct].nextAttackTime = currentTime;
            }
        }

        if (creature[ct].magicReflection)
        {
            creature[ct].magicReflection = false;
            ct = cc;

            if (creature[ct].playerIndex != 0)
                resist = sk_GetMagicResistance(creature[ct].playerIndex);

            else
            {
                resist = creatureInfo[creature[ct].id].magicResist;
                for (j = 1; j < creature[ct].level; j++)
                    resist = resist * 0.9;
            }
        }

        fx_CreatureServerFX(cc, cc, kLightEllipse, (3 * 60), 10);

        fx_CreatureServerFX(ct, ct, kSparkle, (5 * 60), 0);

        if (creature[cc].playerIndex != 0)
        {
            damage = tb_Rnd(5, 20) + sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryWizard].level);
            damage = damage * bonus;
            damage = damage * resist;
        }
        else
        {
            // Default
            damage = tb_Rnd(5, 20) + creatureInfo[creature[cc].id].mageryLevel;

            // Change logic when enemy is a player
            if (creature[ct].playerIndex != 0)
            {
                // Default value
                double c = 50;
                double lvl = sk_GetSkillLevel(player[creature[ct].playerIndex].skill[kResistingMagic].level);

                if (creature[cc].id == kAncientBracken)
                {
                    c = 64.1196;
                }

                damage = -(0.0923 * lvl * lvl) - (1.7860 * lvl) + c;
                if (damage < 0)
                {
                    damage = 0;
                }
            }
        }

        if (creature[ct].playerIndex != 0)
        {
            if (damage > creature[ct].magicPoints)
                damage = creature[ct].magicPoints;

            if (damage > 0)
            {
                creature[ct].magicPoints = creature[ct].magicPoints - damage;
                player[creature[ct].playerIndex].sendStatsRefresh = true;
            }
        }
        else
        {
            if (creature[ct].skipSpell < 2)
            {
                creature[ct].skipSpell++;
            }
        }
    }

    //-- invisibility spell --------------------------------------------------------------
    if (spell == kInvisibilitySpell)
    {
        fx_CreatureServerFX(cc, cc, kLightEllipse, (3 * 60), 10);

        if (creature[ct].hiding) // merge 7/28
            return (false);

        creature[ct].hiding = true;

        return true;
    }

    //-- opportunity spell --------------------------------------------------------------
    if (spell == kOpportunitySpell)
    {

        fx_CreatureServerFX(cc, cc, kLightEllipse, (3 * 60), 10);
        fx_CreatureServerFX(ct, ct, kSparkle, (5 * 60), 0);
        creature[ct].opportunityTime = TickCount() + 8 * 60;

        return true;
    }

    //-- night Vision spell --------------------------------------------------------------
    if (spell == kNightVisionSpell)
    {
        fx_CreatureServerFX(cc, cc, kLightEllipse, (3 * 60), 10);
        fx_CreatureServerFX(ct, ct, kSparkle, (5 * 60), 0);

        if (creature[ct].playerIndex != 0)
            nw_SendNightVision(creature[ct].playerIndex);

        return true;
    }

    //-- pacify spell ---------------------------------------------------------------------
    if (spell == kPacifySpell)
    {
        if (creature[ct].attackTarget != 0)
        {
            (*value) = 1;
        }

        if (tb_Rnd(5, 100) < (creatureInfo[creature[ct].id].magicResist * 100))
        {
            creature[ct].calmUntil = currentTime + (sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryDruid].level) * 200);
            creature[ct].attackTarget = 0;
            creature[ct].nextStrikeTime = 0;
            creature[ct].numberOfStrikes = 0;
            creature[ct].trackRow = 0;
            creature[ct].trackCol = 0;
            creature[ct].tracking = false;
        }

        creature[cc].attackTarget = 0;

        fx_CreatureServerFX(ct, ct, kSparkle, (5 * 60), 0);
        fx_CreatureServerFX(cc, cc, kLightEllipse, (3 * 60), 10);
    }

    /********************************************************************************
    * Monster only spells
    ********************************************************************************/
    // Lightning Fling Attack - used by storm elemental
    if (spell == kLightningFlingSpell)
    {
        // Verify if the creature is NOT a player
        // This spell should only be cast by creatures
        // as it is balanced from being cast by a creature, and not a player
        if (creature[cc].playerIndex == 0)
        {
            // Send the bolt sound
            cr_AddSound(cc, kBoltSnd);

            // Handle retaliation
            // When the opposing creature has no current target,
            // and is now being attacked by spellcast,
            // itt should retialiate and attack the caster.
            retailiate = false;
            if (creature[ct].attackTarget == 0 && creature[ct].playerIndex == 0)
            {
                retailiate = true;
            }
            else if (creature[ct].playerIndex == 0)
            {
                if (cr_DistanceBetween(ct, creature[ct].attackTarget) > creatureInfo[creature[ct].id].attackRange)
                {
                    retailiate = true;
                }
            }

            /*
             * Bobley: The thief code that comes here is some super old code (compare to '// lightning bolt')
             * 1) It's not possible because it's completely out of bounds of the map
             * 2) And only a player can be a thief, but relatiate is set to false when you're a player
             * 3) So it literally never triggers.. Or shouldn't trigger
             */

            // Handle magic reflection
            // Turn MR off and swap targets
            // resist is increased because the spell deals
            // less damage when returned to the original person
            if (creature[ct].magicReflection)
            {
                creature[ct].magicReflection = false;
                ct = cc;

                resist = creatureInfo[creature[cc].id].magicResist;
                for (j = 1; j < creature[ct].level; j++)
                {
                    resist *= 0.9;
                }
            }

            // Damage the robe
            if (creature[ct].playerIndex != 0)
            {
                sk_DamageMagicRobe(creature[ct].playerIndex);
            }

            // Create graphics
            fx_CreatureServerFX(cc, cc, kLightEllipse, 90, 10);
            fx_CreatureServerFX(cc, ct, kLightningFling, 90, 0);
            fx_CreatureServerFX(cc, ct, kLightningFlingReverse, 90, 0);

            // Calculate the damage dealt by the lightning fling
            damage = tb_Rnd(8, 16); // avg: 10

            // Apply bonus & resist
            damage = damage * bonus * resist;

            // Deal minimum of 2 damage, regardless of resist
            if (damage < 2)
            {
                damage = 2;
            }
            // END FAELAN EDIT

            // APPLY GM REDUCTION - DONT REMOEVE THIS
            if (creature[ct].magicDamageReduction < 1.0)
            {
                damage = tb_Round((float)damage * creature[ct].magicDamageReduction);
            }

            // Edit hitpoints and gain RM success
            // when damage output is bigger then 0
            if (damage > 0)
            {
                // Apply damage
                if (damage > creature[ct].hitPoints)
                {
                    creature[ct].hitPoints = 0;
                }
                else
                {
                    creature[ct].hitPoints -= damage;
                }

                // Check if dead
                if (creature[ct].hitPoints <= 0)
                {
                    cr_setDieTime(ct, currentTime + 120);
                    if (creature[ct].godMode == false && creature[ct].noDeath == false)
                    {
                        tx_CreatureTalkText(cc, ct, kKillingTalk);
                    }
                }

                // Check for morphed druids
                if (player[creature[cc].playerIndex].morph != 0)
                {
                    tx_CreatureTalkText(cc, ct, kMorphedTalk);
                }
                else
                {
                    tx_CreatureTalkText(cc, ct, kAttackingTalk);
                }

                // Apply RM success
                if (creature[ct].playerIndex != 0)
                {
                    player[creature[ct].playerIndex].sendStatsRefresh = true;
                    sk_ResistingSpells(cc, creature[ct].playerIndex, successChance);
                }
            }
        }
    }

    // Dark magic arrow spell
    if (spell == kDarkMagicMissileSpell)
    {
        fx_CreatureServerFX(cc, cc, kLightEllipse, (3 * 60), 10);

        if (creature[ct].magicReflection)
        {
            creature[ct].magicReflection = false;
            ct = cc;
        }

        gr_CreateDistanceSpell(cc, ct, kDarkMagicMissileSpell, successChance);
    }

    // Poison Bolt Attack - used by Ancient Bracken
    if (spell == kPoisonBoltSpell)
    {
        // Verify if the creature is NOT a player - this spell should only be cast by creatures
        if (creature[cc].playerIndex == 0)
        {
            int poison = 0;

            // Send the bolt sound
            cr_AddSound(cc, kBoltSnd);

            // Handle retaliation
            // When the opposing creature has no current target,
            // and is now being attacked by spellcast,
            // itt should retialiate and attack the caster.
            retailiate = false;
            if (creature[ct].attackTarget == 0 && creature[ct].playerIndex == 0)
            {
                retailiate = true;
            }
            else if (creature[ct].playerIndex == 0)
            {
                if (cr_DistanceBetween(ct, creature[ct].attackTarget) > creatureInfo[creature[ct].id].attackRange)
                {
                    retailiate = true;
                }
            }

            // Handle magic reflection
            // Turn MR off and swap targets
            // resist is increased because the spell deals
            // less damage when returned to the original person
            if (creature[ct].magicReflection)
            {
                creature[ct].magicReflection = false;
                ct = cc;

                resist = creatureInfo[creature[cc].id].magicResist;
                for (j = 1; j < creature[ct].level; j++)
                {
                    resist *= 0.9;
                }
            }

            // Damage the robe
            if (creature[ct].playerIndex != 0)
            {
                sk_DamageMagicRobe(creature[ct].playerIndex);
            }

            // Create graphics
            fx_CreatureServerFX(cc, cc, kLightEllipse, 180, 10);
            fx_CreatureServerFX(cc, ct, kGreenLightning, 180, 0);
            fx_CreatureServerFX(cc, ct, kGreenLightningReverse, 180, 0);

            // Calculate the damage dealt
            damage = tb_Rnd(16, 20) + creatureInfo[creature[cc].id].mageryLevel * 2;
            poison = 1 + creatureInfo[creature[cc].id].mageryLevel * 2;

            // Apply bonus & resist
            damage = damage * bonus * resist;
            poison = poison * bonus * resist;

            // Apply GM reduction
            if (creature[ct].magicDamageReduction < 1.0)
            {
                damage = tb_Round((float)damage * creature[ct].magicDamageReduction);
                poison = tb_Round((float)poison * creature[ct].magicDamageReduction);
            }

            // Apply poison
            if (poison > 0 && creatureInfo[creature[ct].id].immuneToPoison == false)
            {
                if (creature[ct].poison < 100)
                {
                    creature[ct].poison += poison;
                }

                // Apply RM success
                if (creature[ct].playerIndex != 0)
                {
                    nw_SendDisplayMessage(creature[ct].playerIndex, kYouArePoisoned);
                }
            }

            // Apply damage
            if (damage > 0)
            {
                // Apply damage
                if (damage > creature[ct].hitPoints)
                {
                    creature[ct].hitPoints = 0;
                }
                else
                {
                    creature[ct].hitPoints -= damage;
                }

                // Check if dead
                if (creature[ct].hitPoints <= 0)
                {
                    cr_setDieTime(ct, currentTime + 120);
                    if (creature[ct].godMode == false && creature[ct].noDeath == false)
                    {
                        tx_CreatureTalkText(cc, ct, kKillingTalk);
                    }
                }

                // Check for morphed druids
                if (player[creature[cc].playerIndex].morph != 0)
                {
                    tx_CreatureTalkText(cc, ct, kMorphedTalk);
                }
                else
                {
                    tx_CreatureTalkText(cc, ct, kAttackingTalk);
                }

                // Apply RM success
                if (creature[ct].playerIndex != 0)
                {
                    player[creature[ct].playerIndex].sendStatsRefresh = true;
                }
            }

            // Apply RM success
            if (damage > 0 || (poison > 0 && creatureInfo[creature[ct].id].immuneToPoison == false))
            {
                if (creature[ct].playerIndex != 0)
                {
                    sk_ResistingSpells(cc, creature[ct].playerIndex, successChance);
                }
            }
        }
    }

    // Summon elementals - used by storm elemental
    if (spell == kSummonElementalsSpell)
    {
        // Verify if the creature is NOT a player
        // This spell should only be cast by creatures
        // as it is balanced from being cast by a creature, and not a player
        if (creature[cc].playerIndex == 0)
        {
            // Initialise properties
            int count;
            unsigned short row;
            unsigned short col;
            int eId;

            // Summon 2 or 3 elementals
            int amountOfElementals = tb_Rnd(2, 3);

            // Show ellipsis graphic
            fx_CreatureServerFX(cc, cc, kLightEllipse, 90, 10);

            // Loop over the amount of elementals to summon that many elementals
            for (count = 0; count < amountOfElementals; count++)
            {
                // Get row & col
                row = creature[cc].row + tb_Rnd(0, 4) - 2;
                col = creature[cc].col + tb_Rnd(0, 4) - 2;

                // Get nearest free location
                cr_GetNearestFreeLocation(cc, &row, &col, (char *)"sk_CastSpellOnCreature");

                if (canSwimIn[map[row][col]])
                {
                    eId = cr_SpawnCreature(kWaterElemental, row, col);
                }
                else
                {
                    eId = cr_SpawnCreature(kAirElemental, row, col);
                }

                // Verify if spawned
                if (eId > 0)
                {
                    int tracks;

                    fx_CreatureServerFX(eId, eId, kCreatureSummonX, 90, 0);
                    row = creature[eId].row;
                    col = creature[eId].col;

                    if (containerMap[row][col] == 0 && tracksMap[row][col] == 0)
                    {
                        tracks = in_MakeTracks(row, col, tb_Rnd(21, 26));

                        if (tracks != -1)
                        {
                            tracksDecayTime[tracks] = TickCount() + 180;
                        }
                    }
                }
            }
        }
    }

    // Summon Sylph - used by Ancient Bracken
    if (spell == kSummonSylphSpell)
    {
        // Verify if the creature is NOT a player
        // This spell should only be cast by creatures
        // as it is balanced from being cast by a creature, and not a player
        if (creature[cc].playerIndex == 0)
        {
            // Initialise properties
            int count;
            unsigned short row;
            unsigned short col;
            int spawnId;

            // Summon 2 or 3 sylph
            int amountOfSylph = tb_Rnd(2, 3);

            // Show ellipsis graphic
            fx_CreatureServerFX(cc, cc, kLightEllipse, 90, 10);

            // Loop over the amount of elementals to summon that many slyph
            for (count = 0; count < amountOfSylph; count++)
            {
                // Get row & col
                row = creature[cc].row + tb_Rnd(0, 4) - 2;
                col = creature[cc].col + tb_Rnd(0, 4) - 2;

                // Get nearest free location
                cr_GetNearestFreeLocation(cc, &row, &col, (char *)"sk_CastSpellOnCreature");

                // Spawn creature
                spawnId = cr_SpawnCreature(kSylph, row, col);

                // Verify if spawned
                if (spawnId > 0)
                {
                    int tracks;

                    fx_CreatureServerFX(spawnId, spawnId, kCreatureSummonX, 90, 0);
                    row = creature[spawnId].row;
                    col = creature[spawnId].col;

                    if (containerMap[row][col] == 0 && tracksMap[row][col] == 0)
                    {
                        tracks = in_MakeTracks(row, col, tb_Rnd(21, 26));

                        if (tracks != -1)
                        {
                            tracksDecayTime[tracks] = TickCount() + 180;
                        }
                    }
                }
            }
        }
    }

    // Summon Storm Elemental - used by Zephyr
    if (spell == kSummonStormElementalSpell)
    {
        // Verify if the creature is NOT a player
        // This spell should only be cast by creatures
        // as it is balanced from being cast by a creature, and not a player
        if (creature[cc].playerIndex == 0)
        {
            // Initialise properties
            int count;
            unsigned short row;
            unsigned short col;
            int tracks = 0;
            const int kMaxSpawnAttempts = 255;

            // Summon 2 or 3 elementals
            int amountOfElementals = tb_Rnd(1, 3);
            if (amountOfElementals == 3)
            {
                amountOfElementals = 2;
            }

            // Show ellipsis graphic
            fx_CreatureServerFX(cc, cc, kLightEllipse, 90, 10);

            // Loop over the amount of elementals to summon that many elementals
            for (count = 0; count < amountOfElementals; count++)
            {
                // Get row & col
                row = creature[cc].row + tb_Rnd(0, 4) - 2;
                col = creature[cc].col + tb_Rnd(0, 4) - 2;
                tracks = -1;
                {
                    int eId = 0;
                    int spawnAttempts = 0;
                    char debugStr[kStringLength];

                    // Bound retries so failed spawns can never stall the main game loop.
                    while (eId <= 0 && spawnAttempts < kMaxSpawnAttempts)
                    {
                        cr_GetNearestFreeLocation(cc, &row, &col, (char *)"sk_CastSpellOnCreature");
                        eId = cr_SpawnCreature(kStormElemental, row, col);
                        spawnAttempts++;
                    }

                    if (eId <= 0)
                    {
                        int freeSlots = 0;
                        int slot;

                        for (slot = 5000; slot < kMaxCreatures; slot++)
                        {
                            if (creature[slot].id == 0)
                                freeSlots++;
                        }

                        snprintf(debugStr,
                                 sizeof(debugStr),
                                 "StormSummon failed: caster=%d target=%d attempts=%d row=%u col=%u freeSlots=%d",
                                 cc,
                                 ct,
                                 spawnAttempts,
                                 (unsigned int)row,
                                 (unsigned int)col,
                                 freeSlots);
                        fi_WriteToErrorLog(debugStr);
                        continue;
                    }

                    if (spawnAttempts >= 32)
                    {
                        snprintf(debugStr,
                                 sizeof(debugStr),
                                 "StormSummon high retry: caster=%d target=%d attempts=%d spawned=%d row=%u col=%u",
                                 cc,
                                 ct,
                                 spawnAttempts,
                                 eId,
                                 (unsigned int)row,
                                 (unsigned int)col);
                        fi_WriteToErrorLog(debugStr);
                    }

                    fx_CreatureServerFX(eId, eId, kCreatureSummonX, 90, 0);
                    row = creature[eId].row;
                    col = creature[eId].col;

                    if (containerMap[row][col] == 0 && tracksMap[row][col] == 0)
                    {
                        tracks = in_MakeTracks(row, col, tb_Rnd(21, 26));

                        if (tracks != -1)
                        {
                            tracksDecayTime[tracks] = TickCount() + 180;
                        }
                    }
                }
            }
        }
    }

    // Creature Teleport
    if (spell == kCreatureTeleportSpell)
    {
        // Verify if the creature is NOT a player
        // This spell should only be cast by creatures
        // as it is balanced from being cast by a creature, and not a player
        if (creature[cc].playerIndex == 0)
        {
            // Initialise properties
            TBoolean executeTeleport = true;
            unsigned short row = 0;
            unsigned short col = 0;
            int tries = 0;

            // Check for entangled
            if (creature[cc].entangled != 0)
            {
                if (creature[cc].entangled > currentTime)
                {
                    executeTeleport = false;
                }
                else
                {
                    creature[cc].entangled = 0;
                }
            }

            if (executeTeleport)
            {
                do
                {
                    row = creature[cc].row + tb_Rnd(0, 8) - 4;
                    col = creature[cc].col + tb_Rnd(0, 8) - 4;
                    tries++;
                }
                while ((!cr_InDomain(cc, row, col) || cr_ViewBlocked(creature[cc].row, creature[cc].col, row, col) || guildMap[row][col] != 0) && tries < 255);

                if (tries != 255)
                {
                    // Set graphics
                    fx_CreatureServerFX(cc, cc, kLightEllipse, (3 * 60), 10);
                    fx_CreatureServerFX(cc, cc, kSparkle, (5 * 60), 0);

                    // Set position
                    cr_CreatureMoveTo(cc, row, col);
                }
            }
        }
    }

    // Entangle - primarly used by bracken and ancient bracke
    if (spell == kEntangleSpell)
    {
        // Verify if the creature is not a player -> this spell should only be cast by creatures
        if (creature[cc].playerIndex == 0)
        {
            // Initialise properties
            int tracks;

            // Handle retaliation
            // When the opposing creature has no current target,
            // and is now being attacked by spellcast,
            // itt should retialiate and attack the caster.
            retailiate = false;
            if (creature[ct].attackTarget == 0 && creature[ct].playerIndex == 0)
            {
                retailiate = true;
            }
            else if (creature[ct].playerIndex == 0)
            {
                if (cr_DistanceBetween(ct, creature[ct].attackTarget) > creatureInfo[creature[ct].id].attackRange)
                {
                    retailiate = true;
                }
            }

            // Graphics for casting
            fx_CreatureServerFX(cc, cc, kLightEllipse, (3 * 60), 10);

            // Check magic reflection
            if (creature[ct].magicReflection == true)
            {
                creature[ct].magicReflection = false;
            }
            else
            {
                unsigned long entangleTime = 0;
                int range = 0;

                // Set tracks
                if (tracksMap[creature[ct].row][creature[ct].col] == 0 && containerMap[creature[ct].row][creature[ct].col] == 0)
                {
                    tracks = in_MakeTracks(creature[ct].row, creature[ct].col, 51);
                    if (tracks != -1)
                    {
                        tracksDecayTime[tracks] = TickCount() + 90;
                    }
                }

                // Calculate entangle time
                entangleTime = 60 * resist * bonus * tb_Rnd(6, 18);

                // Set entangled
                creature[ct].entangled = currentTime + entangleTime;

                if (creature[ct].playerIndex != 0)
                {
                    sk_ResistingSpells(cc, creature[ct].playerIndex, successChance);
                    nw_SendDisplayMessage(creature[ct].playerIndex, kYouAreEntangled);
                }
            }
        }
    }

    // Silence - primarily used by sylph
    if (spell == kSilenceSpell)
    {
        // Verify if the creature is not a player -> this spell should only be cast by creatures
        if (creature[cc].playerIndex == 0)
        {
            // Handle retaliation
            // When the opposing creature has no current target,
            // and is now being attacked by spellcast,
            // itt should retialiate and attack the caster.
            retailiate = false;
            if (creature[ct].attackTarget == 0 && creature[ct].playerIndex == 0)
            {
                retailiate = true;
            }
            else if (creature[ct].playerIndex == 0)
            {
                if (cr_DistanceBetween(ct, creature[ct].attackTarget) > creatureInfo[creature[ct].id].attackRange)
                {
                    retailiate = true;
                }
            }

            // Graphics for casting
            fx_CreatureServerFX(cc, cc, kLightEllipse, (3 * 60), 10);

            // Check magic reflection
            if (creature[ct].magicReflection == true)
            {
                creature[ct].magicReflection = false;
            }
            else
            {
                unsigned long silenceTime = 0;
                int range = 0;

                // Calculate silence time
                silenceTime = 60 * resist * bonus * tb_Rnd(6, 18);

                // Set silenced
                creature[ct].silenced = currentTime + silenceTime;

                if (creature[ct].playerIndex != 0)
                {
                    sk_ResistingSpells(cc, creature[ct].playerIndex, successChance);
                    nw_SendDisplayMessage(creature[ct].playerIndex, kYouHaveBeenSilenced);
                }
            }
        }
    }

    //-- summon black draco --------------------------------------------------------------
    if (spell == kSummonBlackDracoSpell)
    {
        int creat;
        int cpt;
        int tracks;

        fx_CreatureServerFX(cc, cc, kFBFieldX, (1.5 * 60), 10);

        damage = creatureInfo[creature[cc].id].mageryLevel / 3;

        for (cpt = 0; cpt < damage; cpt++)
        {
            creat = cr_SpawnCreature(kBlackDraco, creature[cc].row, creature[cc].col);
            if (creat <= 0)
            {
                fi_WriteToErrorLog("SummonBlackDraco spawn failed in sk_CastSpellOnCreature");
                continue;
            }
            fx_CreatureServerFX(creat, creat, kCreatureSummonX, (1.5 * 60), 0);
            if (containerMap[creature[creat].row][creature[creat].col] == 0 && tracksMap[creature[creat].row][creature[creat].col] == 0)
            {
                tracks = in_MakeTracks(creature[creat].row, creature[creat].col, tb_Rnd(21, 26));

                if (tracks != -1)
                    tracksDecayTime[tracks] = TickCount() + (180);
            }
        }
    }

    //-- summon red draco --------------------------------------------------------------
    if (spell == kSummonRedDracoSpell)
    {
        int creat;
        int cpt;
        int tracks;

        fx_CreatureServerFX(cc, cc, kFBFieldX, (1.5 * 60), 10);

        damage = creatureInfo[creature[cc].id].mageryLevel / 3;

        for (cpt = 0; cpt < damage; cpt++)
        {
            creat = cr_SpawnCreature(kRedDraco, creature[cc].row, creature[cc].col);
            if (creat <= 0)
            {
                fi_WriteToErrorLog("SummonRedDraco spawn failed in sk_CastSpellOnCreature");
                continue;
            }
            fx_CreatureServerFX(creat, creat, kCreatureSummonX, (1.5 * 60), 0);
            if (containerMap[creature[creat].row][creature[creat].col] == 0 && tracksMap[creature[creat].row][creature[creat].col] == 0)
            {
                tracks = in_MakeTracks(creature[creat].row, creature[creat].col, tb_Rnd(21, 26));

                if (tracks != -1)
                    tracksDecayTime[tracks] = TickCount() + (180);
            }
        }
    }

    //-- summon ice draco --------------------------------------------------------------
    if (spell == kSummonIceDracoSpell)
    {
        int creat;
        int cpt;
        int tracks;

        fx_CreatureServerFX(cc, cc, kFBFieldX, (1.5 * 60), 10);

        damage = creatureInfo[creature[cc].id].mageryLevel / 3;

        for (cpt = 0; cpt < damage; cpt++)
        {
            creat = cr_SpawnCreature(kIceDraco, creature[cc].row, creature[cc].col);
            if (creat <= 0)
            {
                fi_WriteToErrorLog("SummonIceDraco spawn failed in sk_CastSpellOnCreature");
                continue;
            }
            fx_CreatureServerFX(creat, creat, kCreatureSummonX, (1.5 * 60), 0);
            if (containerMap[creature[creat].row][creature[creat].col] == 0 && tracksMap[creature[creat].row][creature[creat].col] == 0)
            {
                tracks = in_MakeTracks(creature[creat].row, creature[creat].col, tb_Rnd(21, 26));

                if (tracks != -1)
                    tracksDecayTime[tracks] = TickCount() + (180);
            }
        }
    }

    //-- summon green draco --------------------------------------------------------------
    if (spell == kSummonGreenDracoSpell)
    {
        int creat;
        int cpt;
        int tracks;

        fx_CreatureServerFX(cc, cc, kFBFieldX, (1.5 * 60), 10);

        damage = creatureInfo[creature[cc].id].mageryLevel / 3;

        for (cpt = 0; cpt < damage; cpt++)
        {
            creat = cr_SpawnCreature(kForestDraco, creature[cc].row, creature[cc].col);
            if (creat <= 0)
            {
                fi_WriteToErrorLog("SummonGreenDraco spawn failed in sk_CastSpellOnCreature");
                continue;
            }
            fx_CreatureServerFX(creat, creat, kCreatureSummonX, (1.5 * 60), 0);
            if (containerMap[creature[creat].row][creature[creat].col] == 0 && tracksMap[creature[creat].row][creature[creat].col] == 0)
            {
                tracks = in_MakeTracks(creature[creat].row, creature[creat].col, tb_Rnd(21, 26));

                if (tracks != -1)
                    tracksDecayTime[tracks] = TickCount() + (180);
            }
        }
    }

    //-- summon skels --------------------------------------------------------------
    if (spell == kSummonSkelsSpell)
    {
        int creat;
        int cpt;
        int tracks;

        fx_CreatureServerFX(cc, cc, kLightEllipse, (3 * 60), 10);

        damage = creatureInfo[creature[cc].id].mageryLevel / 3;

        for (cpt = 0; cpt < damage; cpt++)
        {
            creat = cr_SpawnCreature(kSkeleton, creature[cc].row, creature[cc].col);
            if (creat <= 0)
            {
                fi_WriteToErrorLog("SummonSkels spawn failed in sk_CastSpellOnCreature");
                continue;
            }
            fx_CreatureServerFX(creat, creat, kCreatureSummonX, (1.5 * 60), 0);
            if (containerMap[creature[creat].row][creature[creat].col] == 0 && tracksMap[creature[creat].row][creature[creat].col] == 0)
            {
                tracks = in_MakeTracks(creature[creat].row, creature[creat].col, tb_Rnd(21, 26));

                if (tracks != -1)
                    tracksDecayTime[tracks] = TickCount() + (180);
            }
        }
    }

    //-- field spell --------------------------------------------------------------
    if (spell >= kFirstFieldSpell && spell <= kLastFieldSpell) // creature field
    {
        if (fieldSpell)
        {
            if (creature[ct].playerIndex != 0 && pl_AuthorizedTo(ct, kIsAnyGM))
                return false;
            if (creature[ct].playerIndex != 0 && player[creature[ct].playerIndex].dead)
                return false;

            if (spell == kChaosFieldSpell)
                return (sk_CastSpellOnCreature(cc, ct, kChaosSpell, successChance, true, value));
            if (spell == kFireblastFieldSpell)
                return (sk_CastSpellOnCreature(cc, ct, kFireblastSpell, successChance, true, value));
            if (spell == kIceFieldSpell)
                return (sk_CastSpellOnCreature(cc, ct, kIceSplashSpell, successChance, true, value));
            if (spell == kNatureFieldSpell)
                return (sk_CastSpellOnCreature(cc, ct, kNatureSplashSpell, successChance, true, value));

            {
                char debugStr[kStringLength];
                snprintf(debugStr,
                         sizeof(debugStr),
                         "Unhandled field spell in sk_CastSpellOnCreature: spell=%d fieldSpell=%d cc=%d ct=%d",
                         spell,
                         (int)fieldSpell,
                         cc,
                         ct);
                fi_WriteToErrorLog(debugStr);
            }
            return false;
        }
        else
        {
            if (creature[ct].playerIndex == 0)
                return false;

            // Make sure all others get hit by the spell
            player[creature[ct].playerIndex].creatureField = spell;
            player[creature[ct].playerIndex].creatureFieldSuccessChance = successChance;
            player[creature[ct].playerIndex].fieldFrom = cc;

            sk_CastSpellOnCreature(cc, ct, spell, successChance, true, value);
        }
    }

    //-- chaos spell --------------------------------------------------------------
    if (spell == kChaosSpell)
    {
        int row, col;
        int tries = 0;

        if (creatureInfo[creature[ct].id].mobile == false)
            return (0);

        do
        {
            row = creature[cc].row + tb_Rnd(0, 8) - 4;
            col = creature[cc].col + tb_Rnd(0, 8) - 4;

            tries++;
        }
        while ((!cr_InDomain(ct, row, col) || cr_ViewBlocked(creature[ct].row, creature[ct].col, row, col) || guildMap[row][col] != 0) && tries < 255);

        if (tries == 255)
            return false;

        if (creature[ct].playerIndex == 0)
        {
            cr_CreatureMoveTo(ct, row, col);
        }
        else
        {
            pl_PlayerMoveTo(creature[ct].playerIndex, row, col);
        }

        if (creature[ct].hiding == false)
            fx_CreatureServerFX(ct, ct, kSparkle, (5 * 60), 0);

        // break attack
        creature[player[creature[ct].playerIndex].fieldFrom].attackTarget = 0;
        creature[player[creature[ct].playerIndex].fieldFrom].possibleTarget = 0;
    }

    //-- nature splash --------------------------------------------------------------
    if (spell == kNatureSplashSpell)
    {
        if (creature[ct].playerIndex != 0)
            sk_DamageMagicRobe(creature[ct].playerIndex);

        retailiate = false;

        if (creature[ct].attackTarget == 0) // if no current target then automatically retaliate
            retailiate = true;
        else if (creature[ct].playerIndex == 0)
            if (cr_DistanceBetween(ct, creature[ct].attackTarget) > creatureInfo[creature[ct].id].attackRange)
                retailiate = true;

        if (creature[ct].playerIndex != 0)
            retailiate = false;

        if (retailiate)
        {
            if (pl_IsThief(ct))
            {
                if (!((creature[cc].row > 2075) && (creature[cc].row < 2310) && (creature[cc].col > 1749) && (creature[cc].col < 2001)))
                {
                    creature[ct].attackTarget = cc;
                    creature[ct].nextAttackTime = currentTime;
                }
            }
            else
            {
                creature[ct].attackTarget = cc;
                creature[ct].nextAttackTime = currentTime;
            }
        }

        if (creature[ct].magicReflection)
        {
            creature[ct].magicReflection = false;
            ct = cc;

            if (creature[ct].playerIndex != 0)
                resist = sk_GetMagicResistance(creature[ct].playerIndex);
            else
            {
                resist = 0;
            }
        }

        fx_CreatureServerFX(cc, cc, kFBFieldX, (3 * 60), 10);
        fx_CreatureServerFX(ct, ct, kSparkle, (3 * 60), 0);

        if (creature[cc].playerIndex != 0)
            poison = 1 + (sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryWizard].level) / 2);
        else
            poison = 5 + creatureInfo[creature[cc].id].mageryLevel;

        poison = poison * bonus;

        poison = poison * resist;

        if (creatureInfo[creature[ct].id].immuneToPoison == false)
            if (creature[ct].poison < 100)
                creature[ct].poison = creature[ct].poison + poison;

        if (creature[cc].playerIndex != 0)
            damage = tb_Rnd(6, 16 + sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryWizard].level));
        else
            damage = tb_Rnd(25, 40) + creatureInfo[creature[cc].id].mageryLevel;

        damage = damage * bonus;

        damage = damage * resist;

        if (creature[ct].magicDamageReduction < 1.0)
            damage = tb_Round((float)damage * creature[ct].magicDamageReduction);

        if (damage > 0)
        {
            if (damage > creature[ct].hitPoints)
                damage = creature[ct].hitPoints;

            creature[ct].hitPoints = creature[ct].hitPoints - damage;

            if (creature[ct].hitPoints == 0)
            {
                cr_setDieTime(ct, (currentTime + 120));

                if (creature[ct].godMode == false && creature[ct].noDeath == false)
                    tx_CreatureTalkText(cc, ct, kKillingTalk);
            }
            else
                tx_CreatureTalkText(cc, ct, kAttackingTalk);

            if (creature[ct].playerIndex != 0)
            {
                player[creature[ct].playerIndex].sendStatsRefresh = true;
            }
        }

        if (creature[ct].playerIndex != 0)
        {
            sk_ResistingSpells(cc, creature[ct].playerIndex, successChance);
            nw_SendDisplayMessage(creature[ct].playerIndex, kYouArePoisoned);
        }
    }

    //-- creature heal spell --------------------------------------------------------------
    if (spell == kCreatureHealSpell)
    {
        fx_CreatureServerFX(cc, cc, kLightEllipse, (3 * 60), 10);
        fx_CreatureServerFX(ct, ct, kSparkle, (5 * 60), 0);

        heal = creatureInfo[creature[ct].id].maxHitPoints / 10;

        heal *= creatureInfo[creature[ct].id].mageryLevel / 5;

        if (creature[ct].playerIndex != 0)
        {
            if (creature[ct].hitPoints == creature[ct].strength) // merge 7/28
                return (false);

            if (heal + creature[ct].hitPoints > creature[ct].strength)
                heal = creature[ct].strength - creature[ct].hitPoints;
        }
        else
        {
            if (creature[ct].hitPoints == creatureInfo[creature[ct].id].maxHitPoints) // merge 7/28
                return (false);

            if (heal + creature[ct].hitPoints > creatureInfo[creature[ct].id].maxHitPoints)
                heal = creatureInfo[creature[ct].id].maxHitPoints - creature[ct].hitPoints;
        }

        if (heal > 0)
        {
            creature[ct].hitPoints = creature[ct].hitPoints + heal;

            if (creature[ct].playerIndex != 0)
                player[creature[ct].playerIndex].sendStatsRefresh = true;
        }
    }

    //-- ice splash --------------------------------------------------------------
    if (spell == kIceSplashSpell)
    {
        if (creature[ct].playerIndex != 0)
            sk_DamageMagicRobe(creature[ct].playerIndex);

        retailiate = false;

        if (creature[ct].attackTarget == 0) // if no current target then automatically retaliate
            retailiate = true;
        else if (creature[ct].playerIndex == 0)
            if (cr_DistanceBetween(ct, creature[ct].attackTarget) > creatureInfo[creature[ct].id].attackRange)
                retailiate = true;

        if (creature[ct].playerIndex != 0)
            retailiate = false;

        if (retailiate)
        {
            if (pl_IsThief(ct))
            {
                if (!((creature[cc].row > 2075) && (creature[cc].row < 2310) && (creature[cc].col > 1749) && (creature[cc].col < 2001)))
                {
                    creature[ct].attackTarget = cc;
                    creature[ct].nextAttackTime = currentTime;
                }
            }
            else
            {
                creature[ct].attackTarget = cc;
                creature[ct].nextAttackTime = currentTime;
            }
        }

        if (creature[ct].magicReflection)
        {
            creature[ct].magicReflection = false;
            ct = cc;

            if (creature[ct].playerIndex != 0)
                resist = sk_GetMagicResistance(creature[ct].playerIndex);
            else
            {
                resist = 0;
            }
        }

        fx_CreatureServerFX(cc, cc, kFBFieldX, (3 * 60), 10);
        fx_CreatureServerFX(ct, ct, kSparkle, (3 * 60), 0);

        if (creature[cc].playerIndex != 0)
            damage = tb_Rnd(6, 16 + sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryWizard].level));
        else
            damage = tb_Rnd(10, 20) + creatureInfo[creature[cc].id].mageryLevel;

        damage = damage * 60;

        damage = damage * bonus;

        damage = damage * resist;

        if (damage > 0)
        {
            int paraTime = currentTime + damage;
            if (paraTime > creature[ct].paralyzed)
                creature[ct].paralyzed = paraTime;

            if (creature[ct].playerIndex != 0)
            {
                sk_ResistingSpells(cc, creature[ct].playerIndex, successChance);
                nw_SendDisplayMessage(creature[ct].playerIndex, kYouAreParalyzed);
            }
        }

        if (creature[cc].playerIndex != 0)
            damage = tb_Rnd(6, 16 + sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryWizard].level));
        else
            damage = tb_Rnd(25, 40) + creatureInfo[creature[cc].id].mageryLevel;

        damage = damage * bonus;

        damage = damage * resist;

        if (creature[ct].magicDamageReduction < 1.0)
            damage = tb_Round((float)damage * creature[ct].magicDamageReduction);

        if (damage > 0)
        {
            if (damage > creature[ct].hitPoints)
                damage = creature[ct].hitPoints;

            creature[ct].hitPoints = creature[ct].hitPoints - damage;

            if (creature[ct].hitPoints == 0)
            {
                cr_setDieTime(ct, (currentTime + 120));

                if (creature[ct].godMode == false && creature[ct].noDeath == false)
                    tx_CreatureTalkText(cc, ct, kKillingTalk);
            }
            else
                tx_CreatureTalkText(cc, ct, kAttackingTalk);

            if (creature[ct].playerIndex != 0)
            {
                player[creature[ct].playerIndex].sendStatsRefresh = true;
            }
        }
    }

    return (true);
}

// ----------------------------------------------------------------- //
TBoolean sk_CastSpellOnTerrain(int cc, int row, int col, int spell, int *value) // server
// ----------------------------------------------------------------- //

{
#define kMaxProvocation 25

    int fxIndex;
    int j;
    int i;
    unsigned long currentTime = TickCount();
    float time;
    float amount;
    int theContainer = 0;
    // float                                    theLock;
    // int                                  lockRange;
    float theTrap;
    // int                                  trapRange;
    int spawn;
    int creatureType;
    int casterPlayer;
    float bonus;
    int theRow;
    int theCol;
    int provocationList[kMaxProvocation];
    int tempPtr;
    int theTarget;
    float damage;
    float resist;
    // int                                  heal;
    // int                                  ct;
    // int                                  level;
    // TBoolean                             retailiate;
    // int                                  mana; //Dave 06-11-2012
    int wolfColor; // Dave

    if ((row < 0) || (row >= kMapWidth) || (col < 0) || (col >= kMapHeight)) // beta debug
        fi_WriteToErrorLog("Out of Range - sk_CastSpellOnTerrain");

    // Initialise value to 0
    // Value is used to see if good spell or not
    (*value) = 0;
    casterPlayer = creature[cc].playerIndex;

    //-- get magic bonus -------------------------------------------------------------

    bonus = 1.0;

    if (creature[cc].playerIndex != 0)
    {
        if (itemList[creature[cc].inventory[player[creature[cc].playerIndex].arm[kHead]].itemID].itemType == kWizardHatType)
            bonus = bonus + 0.15;
    }
    else
    {
        for (j = 1; j < creature[cc].level; j++)
            bonus = bonus + 0.05;
    }

    //---------------------------------------------------------------------------------

    if (creature[cc].magicPoints >= itemList[spell].price)
        creature[cc].magicPoints = creature[cc].magicPoints - itemList[spell].price;
    else
        creature[cc].magicPoints = 0;

    //-- teleport spell --------------------------------------------------------------
    if (spell == kTeleportSpell)
    {
        TBoolean executeTeleport = true;

        if (creature[cc].entangled != 0)
        {
            if (creature[cc].entangled > currentTime)
            {
                executeTeleport = false;

                if (creature[cc].playerIndex != 0)
                {
                    nw_SendDisplayMessage(creature[cc].playerIndex, kYouAreEntangled);
                }
            }
            else
            {
                creature[cc].entangled = 0;
            }
        }

        if (creature[cc].silenced != 0)
        {
            if (creature[cc].silenced > currentTime)
            {
                executeTeleport = false;

                if (creature[cc].playerIndex != 0)
                {
                    nw_SendDisplayMessage(creature[cc].playerIndex, kYouAreSilenced);
                }
            }
            else
            {
                creature[cc].silenced = 0;
            }
        }

        if (executeTeleport)
        {
            fx_CreatureServerFX(cc, cc, kLightEllipse, (3 * 60), 10);
            fx_CreatureServerFX(cc, cc, kSparkle, (5 * 60), 0);

            if (creature[cc].playerIndex != 0)
                pl_PlayerMoveTo(creature[cc].playerIndex, row, col);
            else
            {
                creature[cc].row = row;
                creature[cc].col = col;
                creature[cc].moveDirection = 4;
                creature[cc].timeStamp = TickCount();
                creature[cc].strikePose = 0;
                creature[cc].nextStrikeTime = 0;
                creature[cc].numberOfStrikes = 0;
            }
        }

        return false;
    }

    //-- fire field spell --------------------------------------------------------------
    if (spell == kFireFieldSpell)
    {
        // Dave added time dependant on magery level 07-24-2012

        if (sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryWizard].level) == 5)
            time = 10;
        if (sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryWizard].level) == 6)
            time = 15;
        if (sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryWizard].level) == 7)
            time = 20;
        if (sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryWizard].level) == 8)
            time = 25;
        if (sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryWizard].level) == 9)
            time = 30;
        if (sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryWizard].level) == 10)
            time = 35;
        if (sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryWizard].level) >= 11)
            time = 40;
        if (sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryWizard].level) >= 16)
            time = 100;

        // Original code
        // if (creature[cc].playerIndex!=0)
        // time=sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryDruid].level)*15;

        // else
        // time=30;

        // time=30;

        // time=time*bonus;

        fxIndex = fx_AddServerFX(kFireField, (60 * ((tb_Rnd(5, 30)) + tb_Round(time))), row, col, 0, 0);

        /*if (fxIndex>0)
        {
            if ((fxMap[row][col]>0) && (fxMap[row][col]<kMaxFX))  // mod 7/31
            {
                serverFX[fxMap[row][col]]                       =0;
                serverFXKillTime[fxMap[row][col]]       =0;
                serverFXRow[fxMap[row][col]]                =0;
                serverFXCol[fxMap[row][col]]                =0;
            }

            fxMap[RC(row,kMapWidth)][RC(col,kMapHeight)]=fxIndex;
        }*/

        fx_CreatureServerFX(cc, cc, kLightEllipse, (3 * 60), 10);

        if (creatureMap[row][col] != 0)
            if (creature[creatureMap[row][col]].playerIndex != 0)
                if (!(creature[creatureMap[row][col]].npcIndex != 0 && creature[creatureMap[row][col]].alignment != kEvil))
                    if ((creature[creatureMap[row][col]].master == 0) || (cr_BothInPVPZone(cc, creatureMap[row][col])))
                        if (creature[creatureMap[row][col]].alignment == kEvil)
                            creature[creatureMap[row][col]].attackTarget = cc;
    }

    //-- summon creature spell --------------------------------------------------------------
    if (spell == kSummonCreatureSpell)
    {
        theRow = creature[cc].row + tb_Rnd(0, 6) - 3;
        theCol = creature[cc].col + tb_Rnd(0, 6) - 3;

        if (canSwimIn[map[theRow][theCol]])
        {
            creatureType = kWaterElemental;
        }
        else
        {
            creatureType = kAirElemental;
        }

        spawn = cr_SpawnCreature(creatureType, theRow, theCol);

        if (spawn >= 0)
        {
            for (i = 0; i < kMaxInventorySize; i++)
            {
                creature[spawn].inventory[i].itemID = 0;
                creature[spawn].inventory[i].itemCount = 0;
            }

            fx_CreatureServerFX(cc, cc, kLightEllipse, (3 * 60), 10);

            fx_CreatureServerFX(spawn, spawn, kSparkle, (5 * 60), 0);
            creature[spawn].attackTarget = creature[cc].attackTarget;
            creature[spawn].lifespan = TickCount() + (60 * (sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryDruid].level) * 5));
            // tb_SetForeColor(playBMP,0,39321,65535);
        }
    }

    //-- Greater summon creature spell -------//Dave-02-06-2011-------------------------------------------------------
    if (spell == kGreaterSummonCreatureSpell)
    {
        theRow = creature[cc].row + tb_Rnd(0, 6) - 3;
        theCol = creature[cc].col + tb_Rnd(0, 6) - 3;

        if (canSwimIn[map[theRow][theCol]])
        {
            creatureType = kWaterElemental;
        }

        else
        {
            if (sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryDruid].level) <= 11)
            {
                creatureType = kEarthElemental;
            }
            else if (sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryDruid].level) == 12)
            {
                if (tb_Rnd(1, 4) == 1)
                {
                    creatureType = kFireElemental;
                }
                else
                {
                    creatureType = kEarthElemental;
                }
            }
            else if (sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryDruid].level) >= 13)
            {
                if (tb_Rnd(1, 15) == 1)
                {
                    creatureType = kPoisonElemental;
                }
                else if (tb_Rnd(1, 3) == 1)
                {
                    creatureType = kFireElemental;
                }
                else
                {
                    creatureType = kEarthElemental;
                }
            }
        }

        spawn = cr_SpawnCreature(creatureType, theRow, theCol);

        if (spawn >= 0)
        {
            for (i = 0; i < kMaxInventorySize; i++)
            {
                creature[spawn].inventory[i].itemID = 0;
                creature[spawn].inventory[i].itemCount = 0;
            }

            fx_CreatureServerFX(cc, cc, kLightEllipse, (3 * 60), 10);

            fx_CreatureServerFX(spawn, spawn, kSparkle, (5 * 60), 0);
            creature[spawn].attackTarget = creature[cc].attackTarget;
            if (creatureType == kWaterElemental)
            {
                creature[spawn].lifespan = TickCount() + (60 * (sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryDruid].level) * 10));
            }
            else
            {
                creature[spawn].lifespan = TickCount() + (60 * (sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryDruid].level) * 7));
            }
        }
    }

    //-- provocation spell --------------------------------------------------------------
    if (spell == kProvocationSpell)
    {
        // Dave level adjustment for provo
        int dmLevel = (sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryDruid].level));

        if (dmLevel <= 8)
            (dmLevel = 1);
        if (dmLevel >= 10)
            (dmLevel = 4);
        else
            (dmLevel = 2);

        // theRow=creature[cc].row-6; //Dave changed range, cut in half 10-25-2010
        // theCol=creature[cc].col-6;
        theRow = creature[cc].row - 3;
        theCol = creature[cc].col - 3;
        tempPtr = 0;

        for (i = 0; i < kMaxProvocation; i++)
            provocationList[i] = 0;

        for (theRow = (creature[cc].row - dmLevel); theRow < (creature[cc].row + dmLevel + 1); theRow++)
            for (theCol = (creature[cc].col - dmLevel); theCol < (creature[cc].col + dmLevel + 1); theCol++)

                /*
                //for (theRow=(creature[cc].row-6);theRow<(creature[cc].row+6);theRow++)
                    //for (theCol=(creature[cc].col-6);theCol<(creature[cc].col+6);theCol++)
                //for (theRow=(creature[cc].row-3);theRow<(creature[cc].row+4);theRow++)            first change 10-25-2010
                    //for (theCol=(creature[cc].col-3);theCol<(creature[cc].col+4);theCol++)

                */

            {
                if (tempPtr >= kMaxProvocation)
                    continue;

                if (theRow < 0)
                    continue;

                if (theCol < 0)
                    continue;

                if (theRow >= kMapWidth)
                    continue;

                if (theCol >= kMapHeight)
                    continue;

                if (creatureMap[theRow][theCol] != 0)
                    if (!((creature[creatureMap[theRow][theCol]].npcIndex != 0) || (creature[creatureMap[theRow][theCol]].id == kHuman)))
                        if ((creature[creatureMap[theRow][theCol]].master == 0) || (cr_BothInPVPZone(cc, creatureMap[theRow][theCol])))
                            if (cr_ViewBlocked(creature[cc].row, creature[cc].col, theRow, theCol) == false)
                                if (tb_Rnd(5, 100) < (creatureInfo[creature[creatureMap[theRow][theCol]].id].magicResist * 100))
                                {
                                    provocationList[tempPtr] = creatureMap[theRow][theCol];
                                    tempPtr++;
                                }
            }

        for (i = 0; i < tempPtr; i++)
        {
            theTarget = tb_Rnd(0, (tempPtr - 1));

            if (theTarget == i)
                theTarget = tb_Rnd(0, (tempPtr - 1));

            if (theTarget == i)
                theTarget = tb_Rnd(0, (tempPtr - 1));

            if (theTarget == i)
                theTarget = tb_Rnd(0, (tempPtr - 1));

            if (theTarget == i)
                continue;

            creature[provocationList[i]].attackTarget = provocationList[theTarget];
        }

        fx_CreatureServerFX(cc, cc, kLightEllipse, (3 * 60), 10);
    }

    //-- calm spell --------------------------------------------------------------
    if (spell == kCalmSpell)
    {
        int dmLevel2 = (sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryDruid].level));
        int range = 1;

        // theRow=creature[cc].row-6; //Dave changed calm range 10-25-2010
        // theCol=creature[cc].col-6;
        theRow = creature[cc].row - 3;
        theCol = creature[cc].col - 3;

        if (pl_AuthorizedTo(cc, kRegularPlayer))
        {
            if (dmLevel2 == 4 || dmLevel2 == 5)
            {
                range = 1;
            }
            else if (dmLevel2 == 6 || dmLevel2 == 7)
            {
                range = 2;
            }
            else if (dmLevel2 == 8 || dmLevel2 == 9)
            {
                range = 3;
            }
            else if (dmLevel2 >= 10)
            {
                range = 4;
            }
        }
        else
        {
            range = 6;
        }

        for (theRow = (creature[cc].row - range); theRow < (creature[cc].row + range + 1); theRow++)
        {
            for (theCol = (creature[cc].col - range); theCol < (creature[cc].col + range + 1); theCol++)
            {
                if (theRow < 0 || theCol < 0 || theRow >= kMapWidth || theCol >= kMapHeight)
                {
                    continue;
                }

                if (creatureMap[theRow][theCol] != 0)
                {
                    if (!((creature[creatureMap[theRow][theCol]].npcIndex != 0) || (creature[creatureMap[theRow][theCol]].id == kHuman)))
                    {
                        if ((creature[creatureMap[theRow][theCol]].master == 0) || (cr_BothInPVPZone(cc, creatureMap[theRow][theCol])))
                        {
                            if (cr_ViewBlocked(creature[cc].row, creature[cc].col, theRow, theCol) == false)
                            {
                                if (creature[creatureMap[theRow][theCol]].attackTarget != 0)
                                {
                                    (*value) = 1;
                                }

                                if (tb_Rnd(5, 100) < (creatureInfo[creature[creatureMap[theRow][theCol]].id].magicResist * 100))
                                {
                                    creature[creatureMap[theRow][theCol]].calmUntil = currentTime + (sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryDruid].level) * 100);
                                    creature[creatureMap[theRow][theCol]].attackTarget = 0;
                                    creature[creatureMap[theRow][theCol]].nextStrikeTime = 0;
                                    creature[creatureMap[theRow][theCol]].numberOfStrikes = 0;
                                    creature[creatureMap[theRow][theCol]].trackRow = 0;
                                    creature[creatureMap[theRow][theCol]].trackCol = 0;
                                    creature[creatureMap[theRow][theCol]].tracking = false;
                                }
                            }
                        }
                    }
                }
            }
        }

        creature[cc].attackTarget = 0;

        fx_CreatureServerFX(cc, cc, kLightEllipse, (3 * 60), 10);
        // fxIndex=fx_AddServerFX(kSteamFX, (30*60), row, col,0, 0);
    }

    //-- reveal spell --------------------------------------------------------------
    if (spell == kRevealSpell)
    {

        if (creature[cc].playerIndex != 0)
            player[creature[cc].playerIndex].revealHidden = sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryDruid].level) * 15;
        else
        {
            theRow = creature[cc].row - 6;
            theCol = creature[cc].col - 6;

            for (theRow = (creature[cc].row - 6); theRow < (creature[cc].row + 6); theRow++)
                for (theCol = (creature[cc].col - 6); theCol < (creature[cc].col + 6); theCol++)
                {
                    if (theRow < 0)
                        continue;

                    if (theCol < 0)
                        continue;

                    if (theRow >= kMapWidth)
                        continue;

                    if (theCol >= kMapHeight)
                        continue;

                    if (creatureMap[theRow][theCol] != 0)
                        if (creature[creatureMap[theRow][theCol]].hiding)
                            if (tb_Rnd(1, 4) == 1)
                                creature[creatureMap[theRow][theCol]].hiding = false;
                }
        }

        fx_CreatureServerFX(cc, cc, kLightEllipse, (3 * 60), 10);
    }

    //-- mass heal spell --------------------------------------------------------------
    if (spell == kMassHealSpell)
    {
        // fx_CreatureServerFX(cc, cc, kLightEllipse, (3*60), 10);
        // fx_CreatureServerFX(cc, cc, kMassHealX, (3*60),0);
        fx_CreatureServerFX(cc, cc, kHealFountain, (3 * 60), 0);
        if (creature[cc].playerIndex != 0)
        {
            player[creature[cc].playerIndex].massheal = 1 + (sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryCleric].level) / 2);
            sk_CastSpellOnCreature(cc, cc, kLesserHealSpell, -1, true, value);
        }
    }

    //-- shapeshift Lesser spell --------------------------------------------------------------
    if (spell == kShapeshiftLesserSpell)
    {
        spawn = tb_Rnd(1, 3);
        wolfColor = tb_Rnd(1, 2);

        if (sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryDruid].level) <= 5)
        {
            if (spawn == 1)
            {
                player[creature[cc].playerIndex].morph = (tb_Rnd(44, 46));
            } // dog
            if (spawn == 2)
            {
                player[creature[cc].playerIndex].morph = 13;
            } // sheep
            if (spawn == 3)
            {
                player[creature[cc].playerIndex].morph = 22;
            } // rat
        }
        if (sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryDruid].level) == 6)
        {
            if (spawn == 1)
            {
                player[creature[cc].playerIndex].morph = 30;
            } // giant ant
            if (spawn == 2)
            {
                player[creature[cc].playerIndex].morph = 25;
            } // bat
            if (spawn == 3)
            {
                player[creature[cc].playerIndex].morph = 29;
            } // snail
        }
        if (sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryDruid].level) >= 7)
        {
            if (spawn == 1)
            {
                if (wolfColor == 1)
                    player[creature[cc].playerIndex].morph = 9;
                if (wolfColor == 2)
                    player[creature[cc].playerIndex].morph = tb_Rnd(19, 20); // wolves
            }
            if (spawn == 2)
            {
                player[creature[cc].playerIndex].morph = 30;
            } // giant ant
            if (spawn == 3)
            {
                player[creature[cc].playerIndex].morph = 4;
            } // AE
        }

        fx_CreatureServerFX(cc, cc, kLightEllipse, (3 * 60), 10);

        if (creature[cc].playerIndex != 0)
        {
            /*if (spawn==1)
                wolfColor=tb_Rnd(1,2);

                if (wolfColor==1)
                player[creature[cc].playerIndex].morph=9;
                if (wolfColor==2)
                player[creature[cc].playerIndex].morph=tb_Rnd(19,20);
            else if (spawn==2)
                player[creature[cc].playerIndex].morph=15;
            else if (spawn==3)
                player[creature[cc].playerIndex].morph=4;
            else if (spawn==4)
                player[creature[cc].playerIndex].morph=80;
            else if (spawn==5)
                player[creature[cc].playerIndex].morph=14;
            else if (spawn==6)
                player[creature[cc].playerIndex].morph=25;
            else if (spawn==7)
                player[creature[cc].playerIndex].morph=22;
            else if (spawn==8)
                player[creature[cc].playerIndex].morph=29;
            else if (spawn==9)
                player[creature[cc].playerIndex].morph=51;
            else if (spawn==10)
                player[creature[cc].playerIndex].morph=tb_Rnd(52,54);
            */

            player[creature[cc].playerIndex].morphTime = currentTime + sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryDruid].level) * tb_Rnd(130, 160);

            nw_SendClearName(creature[cc].playerIndex);
        }
    }

    //-- shapeshift  spell --------------------------------------------------------------
    if (spell == kShapeshiftSpell)
    {
        spawn = tb_Rnd(1, 3);
        wolfColor = tb_Rnd(1, 2);

        fx_CreatureServerFX(cc, cc, kLightEllipse, (1 * 60), 10);

        if (creature[cc].playerIndex != 0)
        {
            if (sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryDruid].level) <= 8)
            {
                if (spawn == 1)
                {
                    player[creature[cc].playerIndex].morph = 14;
                } // scorpion
                if (spawn == 2)
                {
                    player[creature[cc].playerIndex].morph = 15;
                } // harpie
                if (spawn == 3)
                {
                    player[creature[cc].playerIndex].morph = 73;
                } // Earth Ele
            }
            if (sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryDruid].level) == 9)
            {
                if (spawn == 1)
                {
                    player[creature[cc].playerIndex].morph = 7;
                } // sludge
                if (spawn == 2)
                {
                    player[creature[cc].playerIndex].morph = 26;
                } // spider
                if (spawn == 3)
                {
                    player[creature[cc].playerIndex].morph = 73;
                } // Earth Ele
            }
            if (sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryDruid].level) >= 10)
            {
                if (spawn == 1)
                {
                    player[creature[cc].playerIndex].morph = 80;
                } // Brown Bear
                if (spawn == 2)
                {
                    player[creature[cc].playerIndex].morph = 36;
                } // Rust beast
                if (spawn == 3)
                {
                    player[creature[cc].playerIndex].morph = 53;
                } // warrior ant
            }
            player[creature[cc].playerIndex].morphTime = currentTime + sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryDruid].level) * tb_Rnd(130, 160);

            nw_SendClearName(creature[cc].playerIndex);
        }
    }

    //-- greater shapeshift spell --------------------------------------------------------------
    if (spell == kShapeshiftGreaterSpell)
    {
        spawn = tb_Rnd(1, 3);
        wolfColor = tb_Rnd(1, 2);

        fx_CreatureServerFX(cc, cc, kLightEllipse, (1 * 60), 10);

        if (creature[cc].playerIndex != 0)
        {
            if (sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryDruid].level) <= 11)
            {
                if (spawn == 1)
                {
                    player[creature[cc].playerIndex].morph = 27;
                } // frost spider
                if (spawn == 2)
                {
                    player[creature[cc].playerIndex].morph = 33;
                } // Centaur
                if (spawn == 3)
                {
                    player[creature[cc].playerIndex].morph = 8;
                } // Hell Hound
            }
            /*if (sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryDruid].level)==12)
                {
                if (spawn==1){player[creature[cc].playerIndex].morph=56;} //blink
                if (spawn==2){player[creature[cc].playerIndex].morph=50;} //queen
                if (spawn==3){player[creature[cc].playerIndex].morph=28;} //lava spider
                }   */
            if (sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryDruid].level) == 12)
            {
                if (spawn == 1)
                {
                    player[creature[cc].playerIndex].morph = 69;
                } // lion
                if (spawn == 2)
                {
                    player[creature[cc].playerIndex].morph = 48;
                } // poison beast
                if (spawn == 3)
                {
                    player[creature[cc].playerIndex].morph = 62;
                } // tusker
            }

            if (sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryDruid].level) >= 13)
            {
                if (spawn == 1)
                {
                    player[creature[cc].playerIndex].morph = 60;
                } // forest draco
                if (spawn == 2)
                {
                    player[creature[cc].playerIndex].morph = 59;
                } // ice draco
                if (spawn == 3)
                {
                    player[creature[cc].playerIndex].morph = 77;
                } // sand draco
            }
            // if (sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryDruid].level) >= 16)
            //{
            // if (spawn == 1)
            // {
            // player[creature[cc].playerIndex].morph = 24;
            // } // FD
            // if (spawn == 2)
            // {
            // player[creature[cc].playerIndex].morph = 10;
            // } // RD
            // if (spawn == 3)
            // {
            // player[creature[cc].playerIndex].morph = 11;
            // } // ID
            // }

            player[creature[cc].playerIndex].morphTime = currentTime + sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryDruid].level) * tb_Rnd(130, 160);

            nw_SendClearName(creature[cc].playerIndex);
        }
    }

    //-- shapeshift all spell -------------------------------------------------------------
    if (spell == kShapeshiftAllSpell)
    {
        fx_CreatureServerFX(cc, cc, kLightEllipse, (3 * 60), 10);

        if (creature[cc].playerIndex != 0)
        {
            player[creature[cc].playerIndex].morph = tb_Rnd(3, 82);

            player[creature[cc].playerIndex].morphTime = currentTime + sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryDruid].level) * 300;

            nw_SendClearName(creature[cc].playerIndex);
        }
    }

    //-- shapeshift dragon spell --------------------------------------------------------------
    if (spell == kShapeshiftDragonSpell)
    {
        fx_CreatureServerFX(cc, cc, kLightEllipse, (3 * 60), 10);

        if (creature[cc].playerIndex != 0)
        {
            player[creature[cc].playerIndex].morph = 10;

            player[creature[cc].playerIndex].morphTime = currentTime + sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryDruid].level) * 60;

            nw_SendClearName(creature[cc].playerIndex);
        }
    }

    //-- turn undead spell --------------------------------------------------------------
    if (spell == kTurnUndeadSpell)
    {
        int cmLevel = (sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryCleric].level));
        int range = 1;

        theRow = creature[cc].row - 6;
        theCol = creature[cc].col - 6;

        if (pl_AuthorizedTo(cc, kRegularPlayer))
        {
            if (cmLevel == 7)
                (range = 1);

            if (cmLevel == 8)
                (range = 2);

            if (cmLevel == 9)
                (range = 3);

            if (cmLevel == 10)
                (range = 4);

            if (cmLevel == 11)
                (range = 5);

            if (cmLevel >= 12)
                (range = 6);
        }
        // else (range=6);
        else
            (range = 6);

        for (theRow = (creature[cc].row - range); theRow < (creature[cc].row + range + 1); theRow++)
            for (theCol = (creature[cc].col - range); theCol < (creature[cc].col + range + 1); theCol++)
            {
                if (theRow < 0)
                    continue;

                if (theCol < 0)
                    continue;

                if (theRow >= kMapWidth)
                    continue;

                if (theCol >= kMapHeight)
                    continue;

                if (creatureMap[theRow][theCol] != 0)
                {
                    theTarget = creatureMap[theRow][theCol];
                    if (cr_ViewBlocked(creature[cc].row, creature[cc].col, theRow, theCol) == false)
                        if (creatureInfo[creature[theTarget].id].undead)
                        {
                            // Stop attacking cleric
                            (*value) = 1;
                            if (creature[theTarget].attackTarget == cc)
                            {
                                creature[theTarget].attackTarget = 0;
                                creature[theTarget].possibleTarget = 0;
                                creature[theTarget].nextStrikeTime = 0;
                                creature[theTarget].numberOfStrikes = 0;
                                creature[theTarget].trackRow = 0;
                                creature[theTarget].trackCol = 0;
                                creature[theTarget].tracking = false;
                            }

                            // Actual damage
                            resist = creatureInfo[creature[theTarget].id].magicResist;
                            for (j = 1; j < creature[theTarget].level; j++)
                                resist = resist * 0.9;

                            damage = tb_Rnd(15, 20) + (sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryCleric].level) - 7) * 5;

                            if (in_ItemEquipedServer(creature[cc].playerIndex, kCharmOfUndeath))
                                bonus += 0.3;

                            damage = damage * bonus;

                            damage = damage * resist;

                            if (creature[theTarget].magicDamageReduction < 1.0)
                                damage = tb_Round((float)damage * creature[theTarget].magicDamageReduction);

                            if (damage > 0)
                            {
                                // cr_AddSound(theTarget, kExplosionSnd);
                                // fx_CreatureServerFX(theTarget, theTarget, kLightExplosion, (2*60), 0);
                                if (damage > creature[theTarget].hitPoints)
                                    damage = creature[theTarget].hitPoints;

                                creature[theTarget].hitPoints = creature[creatureMap[theRow][theCol]].hitPoints - damage;

                                if (creature[theTarget].hitPoints == 0)
                                    cr_setDieTime(theTarget, (currentTime + 120));
                            }
                        }
                }
            }

        fx_CreatureServerFX(cc, cc, kLightEllipse, (5 * 60), 10);

        player[creature[cc].playerIndex].turnUntil = TickCount() + (60 * 20);
    }

    //-- create food spell --------------------------------------------------------------
    if (spell == kCreateFoodSpell)
    {

        amount = sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryDruid].level);

        amount = amount * bonus;

        in_DropItem(0, 1, kLoafOfBread, tb_Round(amount), row, col, kThreeMinuteDecay, false, (char *)"");

        fx_CreatureServerFX(cc, cc, kLightEllipse, (3 * 60), 10);

        return (false);
    }

    //-- magic disarm spell --------------------------------------------------------------
    if (spell == kMagicDisarmSpell)
    {

        theContainer = containerMap[creature[cc].row][creature[cc].col];

        if (theContainer != 0)
        {
            if (containerMagicTrap[theContainer] == 0) // Not trapped, can't disarm
                nw_SendDisplayMessage(cc, kSpellFizzles);
            else
            {
                fx_CreatureServerFX(cc, cc, kLightEllipse, (3 * 60), 10);
                theTrap = tb_Rnd(1, sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryWizard].level));
                theTrap = theTrap * bonus;

                if (containerMagicTrap[theContainer] <= tb_Round(theTrap))
                    containerMagicTrap[theContainer] = 0;
            }
        }

        return false;
    }

    //-- paralyze field spell --------------------------------------------------------------
    if (spell == kParalyzeFieldSpell)
        // if (cr_ViewBlocked(creature[cc].row, creature[cc].col, theRow, theCol)==false)
    {

        fx_CreatureServerFX(cc, cc, kLightEllipse, (3 * 60), 10);

        if (creature[cc].playerIndex != 0)
            player[creature[cc].playerIndex].paralyzeField = tb_Rnd(10, 20) + sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryWizard].level);
    }

    //-- disorient field spell --------------------------------------------------------------
    if (spell == kDisorientFieldSpell)
        // if (cr_ViewBlocked(creature[cc].row, creature[cc].col, theRow, theCol)==false)
    {
        fx_CreatureServerFX(cc, cc, kLightEllipse, (3 * 60), 10);

        if (creature[cc].playerIndex != 0)
            player[creature[cc].playerIndex].disorientfield = 1 + (sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryWizard].level) / 2);
    }

    //-- poison field spell --------------------------------------------------------------
    if (spell == kPoisonFieldSpell)
        // if (cr_ViewBlocked(creature[cc].row, creature[cc].col, theRow, theCol)==false)
    {

        fx_CreatureServerFX(cc, cc, kLightEllipse, (3 * 60), 10);

        if (creature[cc].playerIndex != 0)
            player[creature[cc].playerIndex].poisonField = 1 + (sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryWizard].level) / 2);
    }

    //-- magic trap spell --------------------------------------------------------------
    if (spell == kMagicTrapSpell)
    {

        fx_CreatureServerFX(cc, cc, kLightEllipse, (3 * 60), 10);

        theContainer = containerMap[creature[cc].row][creature[cc].col];

        if (theContainer != 0)
        {
            strcpy(containerMagicTrapName[theContainer], "");

            if (creature[cc].playerIndex != 0)
                if (strlen(player[creature[cc].playerIndex].playerNameLC) < 15)
                    strcpy(containerMagicTrapName[theContainer], player[creature[cc].playerIndex].playerNameLC);

            theTrap = tb_Rnd(1, sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryWizard].level));

            theTrap = tb_Round(theTrap * bonus);

            if (theTrap < 1)
                theTrap = 1;

            if (theTrap > 19)
                theTrap = 19;

            if (containerMagicTrap[theContainer] < theTrap)
                containerMagicTrap[theContainer] = theTrap;
        }

        return false;
    }

    // Summon Spirit Animal (no longer accessible to players)
    if (spell == kSummonSpiritAnimal)
    {
        int spiritPet;

        if (casterPlayer <= 0 || casterPlayer >= kMaxPlayers)
        {
            fi_WriteToErrorLog("SummonSpiritAnimal cast by non-player creature in sk_CastSpellOnTerrain");
            return (false);
        }

        fx_CreatureServerFX(cc, cc, kLightEllipse, (3 * 60), 10);

        // Check for any pets out of stable, cancel spell if there is
        for (j = 0; j < kMaxPets; j++)
        {
            if (player[casterPlayer].petInStable[j] == false && (player[casterPlayer].pet[j] != 0))
            {
                return (false);
            }
        }

        // if(player[cc].pet[5]!=0)
        // {
        // return (false);
        // }

        spiritPet = cr_SpawnCreature(kSpiritAnimalPanda,
                                     creature[player[casterPlayer].creatureIndex].row + tb_Rnd(0, 5) - 3,
                                     creature[player[casterPlayer].creatureIndex].col + tb_Rnd(0, 5) - 3);
        if (spiritPet <= 0)
        {
            fi_WriteToErrorLog("SummonSpiritAnimal spawn failed in sk_CastSpellOnTerrain");
            return (false);
        }

        player[casterPlayer].pet[5] = spiritPet;
        player[casterPlayer].petInStable[5] = false;
        player[casterPlayer].petType[5] = creature[spiritPet].id;
        // player[casterPlayer].petExperience[5] = 800000000;
        creature[spiritPet].master = player[casterPlayer].creatureIndex;
        creature[spiritPet].command = kGuard;
        creature[spiritPet].alignment = kGood;
        creature[spiritPet].attackCounter = 0;
        creature[spiritPet].outOfStable = TickCount();
        // creature[spiritPet].petExp = 800000000;
        creature[spiritPet].level = sk_GetSkillLevel(player[casterPlayer].skill[kTaming].level) * 2; // + creatureInfo[creature[spiritPet].id].creatureLevel;
        // Keep the summoned spirit pet effectively "never hungry" within UInt16 storage.
        creature[spiritPet].hunger = 0xFFFFu;
        creature[spiritPet].hungerfeedback = false;
        player[casterPlayer].sendPetsRefresh = true;
        // strcpy(creature[spiritPet].name, "Spirit");

        return (false);
    }

    //-- Summon pet spell (formerly magic lock spell) --------------------------------------------------------------
    if (spell == kSummonPetSpell)
    {
        if (casterPlayer <= 0 || casterPlayer >= kMaxPlayers)
        {
            fi_WriteToErrorLog("SummonPet cast by non-player creature in sk_CastSpellOnTerrain");
            return (false);
        }

        fx_CreatureServerFX(cc, cc, kLightEllipse, (3 * 60), 10);

        for (j = 0; j < kMaxPets; j++)
        {
            if (player[casterPlayer].petInStable[j] == false)
            {
                if (player[casterPlayer].pet[j] > 0)
                {
                    cr_CreatureMoveTo(player[casterPlayer].pet[j], creature[player[casterPlayer].creatureIndex].row, creature[player[casterPlayer].creatureIndex].col);
                    fx_CreatureServerFX(player[casterPlayer].pet[j], player[casterPlayer].pet[j], kSparkle, (5 * 60), 0);
                }
            }
            else if (player[casterPlayer].petLastActive[j])
            {
                pl_ClaimPet(casterPlayer, j);
                if (player[casterPlayer].pet[j] > 0)
                    fx_CreatureServerFX(player[casterPlayer].pet[j], player[casterPlayer].pet[j], kSparkle, (5 * 60), 0);
            }
        }

        return (false);

        /*theContainer=containerMap[creature[cc].row][creature[cc].col];
        if (theContainer!=0)
            {
                        theLock=tb_Rnd(1,sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryDruid].level));
                        theLock=tb_Round(theLock*bonus);
                        if (theLock<1)
                            theLock=1;
                        if (theLock>99)
                            theLock=99;
                        if (containerMagicLock[theContainer]<theLock)
                            containerMagicLock[theContainer]=theLock;
            }*/
    }

    //-- heal pet spell --------------------------------------------------------------
    if (spell == kHealPetSpell)
    {
        if (casterPlayer <= 0 || casterPlayer >= kMaxPlayers)
        {
            fi_WriteToErrorLog("HealPet cast by non-player creature in sk_CastSpellOnTerrain");
            return (false);
        }

        fx_CreatureServerFX(cc, cc, kLightEllipse, (1 * 60), 10);

        for (j = 0; j < kMaxPets; j++)
        {
            if (player[casterPlayer].petInStable[j] == false)
            {
                if (player[casterPlayer].pet[j] <= 0)
                    continue;

                if (creature[player[casterPlayer].pet[j]].regeneratingTime == 0 && creature[player[casterPlayer].pet[j]].hitPoints < creatureInfo[creature[player[casterPlayer].pet[j]].id].maxHitPoints)
                {
                    (*value) = 1;
                    creature[player[casterPlayer].pet[j]].regeneratingTime = TickCount() + 60 * 10;
                    creature[player[casterPlayer].pet[j]].regeneratingPower = sk_GetSkillLevel(player[casterPlayer].skill[kMageryDruid].level);
                    fx_CreatureServerFX(player[casterPlayer].pet[j], player[casterPlayer].pet[j], kSparkle, (5 * 60), 0);
                }
            }
        }
    }

    return (true);
}

// ----------------------------------------------------------------- //
void sk_ResistingSpells(int c, int i, int successChance) // server
// ----------------------------------------------------------------- //

{
    TBoolean wearingRobe = false;
    int modulus;
    int remainder;
    int n;

    if (in_ItemEquipedServer(i, kGrayRobeResistance))
        wearingRobe = true;
    else if (in_ItemEquipedServer(i, kLightBlueRobeResistance))
        wearingRobe = true;
    else if (in_ItemEquipedServer(i, kRedRobeResistance))
        wearingRobe = true;
    else if (in_ItemEquipedServer(i, kBlueRobeResistance))
        wearingRobe = true;
    else if (in_ItemEquipedServer(i, kBrownRobeResistance))
        wearingRobe = true;
    else if (in_ItemEquipedServer(i, KBlackRobeResistance))
        wearingRobe = true;
    else if (in_ItemEquipedServer(i, kGreenRobeResistance))
        wearingRobe = true;
    else if (in_ItemEquipedServer(i, kPurpleRobeResistance))
        wearingRobe = true;
    else if (in_ItemEquipedServer(i, kYellowRobeResistance))
        wearingRobe = true;
    else if (in_ItemEquipedServer(i, kPlumRobeResistance))
        wearingRobe = true;
    else if (in_ItemEquipedServer(i, kSandyBrownRobeResistance))
        wearingRobe = true;
    else if (in_ItemEquipedServer(i, kSlateRobeResistance))
        wearingRobe = true;
    else if (in_ItemEquipedServer(i, kDarkJadeRobeResistance))
        wearingRobe = true;
    else if (in_ItemEquipedServer(i, kLotusRobeResistance))
        wearingRobe = true;
    else if (in_ItemEquipedServer(i, kCopperRobeResistance))
        wearingRobe = true;
    else if (in_ItemEquipedServer(i, kAquaRobeResistance))
        wearingRobe = true;
    else if (in_ItemEquipedServer(i, kJamRobeResistance))
        wearingRobe = true;
    else if (in_ItemEquipedServer(i, kPeachRobeResistance))
        wearingRobe = true;
    else if (in_ItemEquipedServer(i, kHibiscusRobeResistance))
        wearingRobe = true;
    else if (in_ItemEquipedServer(i, kPeachRobeResistance))
        wearingRobe = true;
    else if (in_ItemEquipedServer(i, kVioletRobeResistance))
        wearingRobe = true;
    else if (in_ItemEquipedServer(i, kIndigoRobeResistance))
        wearingRobe = true;
    else if (in_ItemEquipedServer(i, kAmethystRobeResistance))
        wearingRobe = true;
    else if (in_ItemEquipedServer(i, kUniversityRobeResistance))
        wearingRobe = true;
    else if (in_ItemEquipedServer(i, kCobaltRobeResistance))
        wearingRobe = true;
    else if (in_ItemEquipedServer(i, kMaraliMossRobeResistance))
        wearingRobe = true;
    else if (in_ItemEquipedServer(i, kOliveRobeResistance))
        wearingRobe = true;
    else if (in_ItemEquipedServer(i, kWelifPineRobeResistance))
        wearingRobe = true;
    else if (in_ItemEquipedServer(i, kMharineRobeResistance))
        wearingRobe = true;
    else if (in_ItemEquipedServer(i, kLavenderRobeResistance))
        wearingRobe = true;
    else if (in_ItemEquipedServer(i, kOrangeRobeResistance))
        wearingRobe = true;

    if (successChance == -1)
    {
        if (sk_GetSkillLevel(player[creature[i].playerIndex].skill[kResistingMagic].level) <= 4)
        {
            cr_AddSuccessToCreatureSuccessArray(c, creature[i].playerIndex, 6, kResistingMagic);
        }
        if (sk_GetSkillLevel(player[creature[i].playerIndex].skill[kResistingMagic].level) > 4)
        {
            cr_AddSuccessToCreatureSuccessArray(c, creature[i].playerIndex, 4, kResistingMagic);
        }
    }
    // != -1: cast by a creature
    else
    {
        remainder = successChance / 100;
        modulus = successChance % 100;

        if (modulus > 0 && tb_Rnd(1, 100) <= modulus)
        {
            remainder = remainder + 1;
        }

        cr_AddSuccessToCreatureSuccessArray(c, creature[i].playerIndex, remainder, kResistingMagic);
    }
}

// ----------------------------------------------------------------- //
void sk_MageryOnCreature(int i, int c, int spell) // server
// ----------------------------------------------------------------- //

{
    char text[kStringLength];
    char temp[kStringLength];

    int item;
    int j;
    int k;
    int rowDelta;
    int colDelta;
    TBoolean harmfulSpell;
    // TBoolean        targetInTown;
    // TBoolean        attackerInTown;
    char magicWords[kStringLength];
    float success = 50;
    float inc = 25;
    int chance;
    int loop;
    int value = 0;
    TBoolean skillGain; // merge 7/28
    TBoolean inPVPZone;
    TBoolean usingRing;

    pl_CheckForActionInterrupted(i, false);

    if (creature[player[i].creatureIndex].paralyzed != 0) // check for player paralyzed
    {
        if (creature[player[i].creatureIndex].paralyzed > TickCount())
        {
            nw_SendDisplayMessage(i, kYouAreParalyzed);
            return;
        }
        else
            creature[player[i].creatureIndex].paralyzed = 0;
    }

    if (c == 0)
    {
        nw_SendDisplayMessage(i, kSpellFizzles);
        return;
    }

    if (creature[player[i].creatureIndex].disorientation > 0) // creature[c].disorientation if should be general
        if (tb_Rnd(1, 100) > 25)
        {
            nw_SendDisplayMessage(i, kSpellFizzles);
            return;
        }

    if (creature[c].dieTime != 0)
    {
        nw_SendDisplayMessage(i, kSpellFizzles);
        return;
    }

    if (creature[c].playerIndex != 0)
        if (player[creature[c].playerIndex].dead)
            if (spell != kResurrectTarget)
            {
                nw_SendDisplayMessage(i, kSpellFizzles);
                return;
            }

    if (creature[i].playerIndex != 0)
    {
        if (pl_AuthorizedTo(player[i].creatureIndex, kRegularPlayer) == true)
        {
            if (player[creature[i].playerIndex].morph != 0)
            {
                player[creature[i].playerIndex].morphTime = 0;
                player[creature[i].playerIndex].morph = 0;

                nw_SendClearName(creature[i].playerIndex);
            }
        }
    }

    if (cr_ViewBlocked(creature[player[i].creatureIndex].row, creature[player[i].creatureIndex].col, creature[c].row, creature[c].col))
    {
        nw_SendDisplayMessage(i, kCantSeeTarget);
        return;
    }

    if (spell == kResurrectTarget)
    {
        item = kResurrectSpell;
        harmfulSpell = false;
    }

    if (spell == kLightningBoltTarget)
    {
        item = kLightningBoltSpell;
        harmfulSpell = true;
    }

    if (spell == kSmiteTarget)
    {
        item = kSmiteSpell;
        harmfulSpell = true;

        if (creatureInfo[creature[c].id].undead == false)
        {
            nw_SendDisplayMessage(i, kSpellFizzles);
            return;
        }
    }

    if (spell == kPacifyTarget)
    {
        item = kPacifySpell;
        harmfulSpell = true;
    }

    if (spell == kLesserHealTarget)
    {
        item = kLesserHealSpell;
        harmfulSpell = false;
    }

    if (spell == kGreaterHealTarget)
    {
        item = kGreaterHealSpell;
        harmfulSpell = false;
    }

    if (spell == kRemoveCurseTarget)
    {
        item = kRemoveCurseSpell;
        harmfulSpell = false;
    }

    if (spell == kFullHealTarget)
    {
        item = kFullHealSpell;
        harmfulSpell = false;
    }

    if (spell == kPoisonTarget)
    {
        item = kPoisonSpell;
        harmfulSpell = true;
    }

    if (spell == kLesserDetoxifyTarget)
    {
        item = kLesserDetoxifySpell;
        harmfulSpell = false;
    }

    if (spell == kGreaterDetoxifyTarget)
    {
        item = kGreaterDetoxifySpell;
        harmfulSpell = false;
    }

    if (spell == kFullDetoxifyTarget)
    {
        item = kFullDetoxifySpell;
        harmfulSpell = false;
    }

    if (spell == kExplosionTarget)
    {
        item = kExplosionSpell;
        harmfulSpell = true;
    }

    if (spell == kInvisibilityTarget)
    {
        item = kInvisibilitySpell;
        harmfulSpell = false;
    }

    if (spell == kOpportunityTarget)
    {
        item = kOpportunitySpell;
        harmfulSpell = false;
    }

    if (spell == kNightVisionTarget)
    {
        item = kNightVisionSpell;
        harmfulSpell = false;
    }

    if (spell == kParalyzeTarget)
    {
        item = kParalyzeSpell;
        harmfulSpell = true;
    }

    if (spell == kDrainManaTarget)
    {
        item = kDrainManaSpell;
        harmfulSpell = true;
    }

    if (spell == kReflectiveArmorTarget)
    {
        item = kReflectiveArmorSpell;
        harmfulSpell = false;
    }

    if (spell == kDisorientationTarget)
    {
        item = kDisorientationSpell;
        harmfulSpell = true;
    }

    if (spell == kMagicReflectionTarget)
    {
        item = kMagicReflectionSpell;
        harmfulSpell = false;
    }

    if (spell == kClumsySpellTarget)
    {
        item = kClumsySpell;
        harmfulSpell = true;
    }

    if (spell == kAgilitySpellTarget)
    {
        item = kAgilitySpell;
        harmfulSpell = false;
    }

    if (spell == kWeakenSpellTarget)
    {
        item = kWeakenSpell;
        harmfulSpell = true;
    }

    if (spell == kStrengthSpellTarget)
    {
        item = kStrengthSpell;
        harmfulSpell = false;
    }

    if (spell == kSimpleMindSpellTarget)
    {
        item = kSimpleMindSpell;
        harmfulSpell = true;
    }

    if (spell == kElevateMindTarget)
    {
        item = kElevateMindSpell;
        harmfulSpell = false;
    }

    if (spell == kFireballTarget)
    {
        item = kFireballSpell;
        harmfulSpell = true;
    }

    if (spell == kFireblastTarget)
    {
        item = kFireblastSpell;
        harmfulSpell = true;
    }

    if (spell == kMagicMissileTarget)
    {
        item = kMagicMissileSpell;
        harmfulSpell = true;
    }

    if (spell == kFireblast3Target)
    {
        item = kFireblast3Spell;
        harmfulSpell = true;
    }

    if (spell == kFireblast4Target)
    {
        item = kFireblast4Spell;
        harmfulSpell = true;
    }

    if (spell == kFireblast5Target)
    {
        item = kFireblast5Spell;
        harmfulSpell = true;
    }

    if (spell == kSummonTarget)
    {
        item = kSummonTargetSpell;
        harmfulSpell = false;
    }

    inPVPZone = cr_BothInPVPZone(c, player[i].creatureIndex);

    if (harmfulSpell)
    {
        if (player[i].category != 5 && (creature[c].id == kCentaur || creature[c].id == kElderCentaur))
        {
            nw_SendDisplayMessage(i, kSpellFizzles);
            return;
        }

        if (player[i].creatureIndex == c) // can't cast harmful spell on self 0.1.3
        {
            nw_SendDisplayMessage(i, kSpellFizzles);
            return;
        }

        if (inPVPZone == false)
            if (player[i].god == false)
                if (player[i].category != 5 && player[i].category != 8) // merge 7/28
                    if (((creature[c].master != 0) || (creature[c].alignment == kGood)) && (pl_IsThief(c) == false))
                    {
                        nw_SendDisplayMessage(i, kCantAttackCreature);
                        return;
                    }
    }
    else
    {
        if (inPVPZone == false)
        {
            if ((creature[c].master == 0) && (creature[c].alignment == kEvil)) // 0.1.4
            {
                nw_SendDisplayMessage(i, kSpellFizzles); // can't cast helpful spell on evil creature
                return;
            }

            if (player[i].category != 5 && player[i].category != 8) // merge 7/28
                if (player[i].creatureIndex != c)

                    if (pl_IsThief(c)) // 017
                    {
                        nw_SendDisplayMessage(i, kSpellFizzles); // can't cast helful spell on scoundrel
                        return;
                    }
        }
    }

    if (item == kResurrectSpell)
    {
        if (creature[c].playerIndex == 0)
        {
            nw_SendDisplayMessage(i, kSpellFizzles); // can't cast res on non human
            return;
        }

        if (player[creature[c].playerIndex].dead == false)
        {
            nw_SendDisplayMessage(i, kSpellFizzles); // can't cast res on living
            return;
        }
    }

    usingRing = false;

    if (player[i].arm[kRightFinger] != 0 && itemList[creature[player[i].creatureIndex].inventory[player[i].arm[kRightFinger]].itemID].spell == item)
        usingRing = true;

    if (player[i].arm[kLeftFinger] != 0 && itemList[creature[player[i].creatureIndex].inventory[player[i].arm[kLeftFinger]].itemID].spell == item)
        usingRing = true;

    if (!usingRing)
    {
        if (sk_GetSkillLevel(player[i].skill[itemList[item].makeSkill].level) < itemList[item].makeSkillLevel)
        {
            nw_SendDisplayMessage(i, kSpellFizzles);
            return;
        }

        if (creature[player[i].creatureIndex].magicPoints < itemList[item].price)
        {
            nw_SendDisplayMessage(i, kNoManaForSpell);
            return;
        }

        for (j = 0; j < 5; j++)
            if (itemList[item].ingredientCount[j] > 0)
                if (in_QuantityOf_s(player[i].creatureIndex, itemList[item].ingredientID[j]) < itemList[item].ingredientCount[j]) // not enough reagents
                {
                    nw_SendDisplayMessage(i, kNotEnoughReagents);
                    return;
                }
    }

    // --------------- face direction ---------------

    rowDelta = creature[c].row - creature[player[i].creatureIndex].row;

    colDelta = creature[c].col - creature[player[i].creatureIndex].col;

    if ((rowDelta <= -1) && (colDelta <= -1))
        creature[player[i].creatureIndex].facing = 0;
    else if ((rowDelta <= -1) && (colDelta == 0))
        creature[player[i].creatureIndex].facing = 1;
    else if ((rowDelta <= -1) && (colDelta >= 1))
        creature[player[i].creatureIndex].facing = 2;
    else if ((rowDelta == 0) && (colDelta <= -1))
        creature[player[i].creatureIndex].facing = 7;
    else if ((rowDelta == 0) && (colDelta >= 1))
        creature[player[i].creatureIndex].facing = 3;
    else if ((rowDelta >= 1) && (colDelta <= -1))
        creature[player[i].creatureIndex].facing = 6;
    else if ((rowDelta >= 1) && (colDelta == 0))
        creature[player[i].creatureIndex].facing = 5;
    else if ((rowDelta >= 1) && (colDelta >= 1))
        creature[player[i].creatureIndex].facing = 4;

    strcpy(magicWords, "* ");

    if (!usingRing)
    {
        for (j = 0; j < 5; j++)
        {
            if (itemList[item].ingredientCount[j] > 0)
            {
                for (k = 1; k < kMaxInventorySize; k++)
                {
                    if (creature[player[i].creatureIndex].inventory[k].itemID == itemList[item].ingredientID[j])
                    {

                        if (creature[player[i].creatureIndex].inventory[k].itemID == kGinseng)
                        {
                            strcat(magicWords, "pur ");
                        }
                        else if (creature[player[i].creatureIndex].inventory[k].itemID == kLotusFlower)
                        {
                            strcat(magicWords, "clar ");
                        }
                        else if (creature[player[i].creatureIndex].inventory[k].itemID == kMandrakeRoot)
                        {
                            strcat(magicWords, "shel ");
                        }
                        else if (creature[player[i].creatureIndex].inventory[k].itemID == kGarlic)
                        {
                            strcat(magicWords, "rel ");
                        }
                        else if (creature[player[i].creatureIndex].inventory[k].itemID == kVolcanicAsh)
                        {
                            strcat(magicWords, "flas ");
                        }
                        else if (creature[player[i].creatureIndex].inventory[k].itemID == kPoisonGland)
                        {
                            strcat(magicWords, "pos ");
                        }
                        else if (creature[player[i].creatureIndex].inventory[k].itemID == kElectricEel)
                        {
                            strcat(magicWords, "bol ");
                        }
                        else if (creature[player[i].creatureIndex].inventory[k].itemID == kAmber)
                        {
                            strcat(magicWords, "ber ");
                        }
                        else if (creature[player[i].creatureIndex].inventory[k].itemID == kCoal)
                        {
                            strcat(magicWords, "bur ");
                        }
                        else if (creature[player[i].creatureIndex].inventory[k].itemID == kDragonTooth)
                        {
                            strcat(magicWords, "des ");
                        }

                        in_RemoveFromInventorySlot(player[i].creatureIndex, k, itemList[item].ingredientCount[j]);

                        break;
                    }
                }
            }
        }
    }

    strcat(magicWords, "*");

    if (usingRing)
        strcpy(magicWords, "* Uses Magic Item *");

    if (player[i].curse & kBabbleCurse && !usingRing)
        strcpy(magicWords, "* babble babble babble *");

    if (creature[player[i].creatureIndex].mute) // 018, muted players can't cast.
    {
        nw_SendTextToClient(i, (char *)"You can't cast any spell. You have been muted.", 0);
        return;
    }
    else if (creature[player[i].creatureIndex].silenced > 0)
    {
        if (creature[player[i].creatureIndex].silenced > TickCount())
        {
            nw_SendDisplayMessage(creature[player[i].creatureIndex].playerIndex, kYouAreSilenced);
            return;
        }
        else
        {
            creature[player[i].creatureIndex].silenced = 0;
        }
    }

    if (player[i].morph != 0)
        strcpy(magicWords, "");

    creature[player[i].creatureIndex].talkWhen = TickCount();

    creature[player[i].creatureIndex].talkTime = TickCount();
    strcpy(creature[player[i].creatureIndex].talk, magicWords);
    creature[player[i].creatureIndex].talkID = chatMessageID;
    chatMessageID++;

    nw_SendInventoryRefresh(i);

    loop = sk_GetSkillLevel(player[i].skill[itemList[item].makeSkill].level); // determine success chance

    for (k = 0; k < loop; k++)
    {
        success = success + inc;
        inc = inc / 2;
    }

    chance = tb_Round(success);

    if (player[i].curse & kBabbleCurse && !usingRing)
        chance = 0;

    {
        const int roll = tb_Rnd(1, 100);

        if (roll < chance || usingRing)
        {
            skillGain = sk_CastSpellOnCreature(player[i].creatureIndex, c, item, -1, false, &value); // merge 7/28
            player[i].sendStatsRefresh = true;

            if (skillGain && !usingRing) // merge 7/28
            {
                // Beneficial creature-targeted spells should train on a
                // successful effect, not only if the healed/buffed target dies.
                sk_RaiseSpell(i,
                              sk_GetCreatureTargetSpellSkillGainTarget(spell, c),
                              itemList[item].makeSkill,
                              item,
                              value);
            }

            return;
        }
    }

    nw_SendDisplayMessage(i, kSpellFizzles);
}

// ----------------------------------------------------------------- //
void sk_MageryOnTerrain(int i, int row, int col, int spell) // server
// ----------------------------------------------------------------- //

{
    int item;
    int j;
    int k;
    int rowDelta;
    int colDelta;
    char magicWords[kStringLength];
    TBoolean harmfulSpell;
    TBoolean skillGain;
    TBoolean found;
    TBoolean legitCast = true;
    float success = 50;
    float inc = 25;
    int chance;
    int loop;
    int value = 0;

    pl_CheckForActionInterrupted(i, false);

    if ((row < 0) || (row >= kMapWidth) || (col < 0) || (col >= kMapHeight)) // beta debug
        fi_WriteToErrorLog("Out of Range - sk_MageryOnTerrain");

    if (creature[player[i].creatureIndex].paralyzed != 0) // check for player paralyzed
    {
        if (creature[player[i].creatureIndex].paralyzed > TickCount())
        {
            nw_SendDisplayMessage(i, kYouAreParalyzed);
            return;
        }
        else
            creature[player[i].creatureIndex].paralyzed = 0;
    }

    if (cr_ViewBlocked(creature[player[i].creatureIndex].row, creature[player[i].creatureIndex].col, row, col))
    {
        nw_SendDisplayMessage(i, kCantSeeTarget);
        return;
    }

    if (creature[player[i].creatureIndex].disorientation > 0) // Can never be creature
        if (tb_Rnd(1, 100) > 25)
        {
            nw_SendDisplayMessage(i, kSpellFizzles);
            return;
        }

    if (creature[i].playerIndex != 0)
    {
        if (pl_AuthorizedTo(player[creature[i].playerIndex].creatureIndex, kRegularPlayer) == true)
        {
            if (player[creature[i].playerIndex].morph != 0)
            {
                player[creature[i].playerIndex].morphTime = 0;
                player[creature[i].playerIndex].morph = 0;

                nw_SendClearName(creature[i].playerIndex);
            }
        }
    }

    item = spell;

    harmfulSpell = false;

    if (spell == kCastTurnUndeadSpell)
        item = kTurnUndeadSpell;

    if (spell == kCastCreateFoodSpell)
        item = kCreateFoodSpell;

    if (spell == kFireFieldTarget)
    {
        item = kFireFieldSpell;
        harmfulSpell = true;
    }

    if (spell == kTeleportTarget)
        item = kTeleportSpell;

    if (spell == kCastSummonPetSpell)
        item = kSummonPetSpell;

    if (spell == kCastSummonSpiritAnimal)
        item = kSummonSpiritAnimal;

    if (spell == kCastHealPetSpell)
        item = kHealPetSpell;

    if (spell == kCastMagicTrapSpell)
    {
        item = kMagicTrapSpell;
        harmfulSpell = true;
    }

    if (spell == kCastMagicDisarmSpell)
        item = kMagicDisarmSpell;
    // Dave
    // if (spell==kCastChaosFieldSpell)         {   item=kChaosFieldSpell; harmfulSpell=true; }

    if (spell == kCastSummonCreatureSpell)
    {
        item = kSummonCreatureSpell;
        harmfulSpell = true;
    }
    // Dave 02-06-2011
    if (spell == kCastGreaterSummonCreatureSpell)
    {
        item = kGreaterSummonCreatureSpell;
        harmfulSpell = true;
    }

    if (spell == kCastRevealSpell)
        item = kRevealSpell;

    if (spell == kCastParalyzeFieldSpell)
    {
        item = kParalyzeFieldSpell;
    }

    if (spell == kCastPoisonFieldSpell)
    {
        item = kPoisonFieldSpell;
    }

    if (spell == kCastProvocationSpell)
        item = kProvocationSpell;

    if (spell == kCastCalmSpell)
        item = kCalmSpell;

    if (spell == kCastMassHealSpell)
        item = kMassHealSpell;

    if (spell == kCastShapeshiftLesserSpell)
        item = kShapeshiftLesserSpell;

    if (spell == kCastShapeshiftSpell)
        item = kShapeshiftSpell;

    if (spell == kCastShapeshiftGreaterSpell)
        item = kShapeshiftGreaterSpell;

    if (spell == kCastShapeshiftAllSpell)
        item = kShapeshiftAllSpell;

    if (spell == kCastShapeshiftDragonSpell)
        item = kShapeshiftDragonSpell;

    if (spell == kCastDisorientFieldSpell)
        item = kDisorientFieldSpell;

    if (harmfulSpell)
        if (player[i].god == false)
            if (player[i].category != 5) // merge 7/28
                if (cr_InTown(player[i].creatureIndex))
                {
                    nw_SendDisplayMessage(i, kCantCastInTown);
                    return;
                }

    if (item == kTeleportSpell)
    {
        if (!cr_InDomain(player[i].creatureIndex, row, col))
        {
            nw_SendDisplayMessage(i, kSpellFizzles);
            return;
        }

        if (guildMap[row][col] != 0)
            if (strcmp(guildHalls[guildMap[row][col]].guild, "All") != 0)
                if (strcmp(guildHalls[guildMap[row][col]].guild, "all") != 0)
                    if (strcmp(guildHalls[guildMap[row][col]].guild, player[i].guildName) != 0)
                    {
                        nw_SendDisplayMessage(i, kSpellFizzles);
                        return;
                    }
    }

    if (item == kMagicDisarmSpell)
        if (containerMap[creature[player[i].creatureIndex].row][creature[player[i].creatureIndex].col] == 0)
        {
            nw_SendDisplayMessage(i, kSpellFizzles);
            return;
        }

    if (item == kMagicTrapSpell)
        if (containerMap[creature[player[i].creatureIndex].row][creature[player[i].creatureIndex].col] == 0)
        {
            nw_SendDisplayMessage(i, kSpellFizzles);
            return;
        }

    if (item == kSummonPetSpell)
    {
        found = false;

        for (j = 0; j < kMaxPets; j++)
        {
            if (creature[player[i].pet[j]].id != 0 && player[i].petInStable[j] == false)
            {
                found = true;
            }
            else if (creature[player[i].pet[j]].id == 0 && player[i].petLastActive[j] == true)
            {
                found = true;
            }
        }

        if (found == false)
        {
            nw_SendDisplayMessage(i, kSpellFizzles);
            return;
        }
    }

    if (item == kHealPetSpell)
    {
        found = false;

        for (j = 0; j < kMaxPets; j++)
            if (creature[player[i].pet[j]].id != 0 && !player[i].petInStable[j])
                found = true;

        if (!found)
        {
            nw_SendDisplayMessage(i, kSpellFizzles);
            return;
        }
    }

    if (sk_GetSkillLevel(player[i].skill[itemList[item].makeSkill].level) < itemList[item].makeSkillLevel) // 018 druid cast bug
        // if (sk_GetSkillLevel(player[i].skill[kMageryWizard].level)<itemList[item].makeSkillLevel)
    {
        nw_SendDisplayMessage(i, kSpellFizzles);
        return;
    }

    if (creature[player[i].creatureIndex].magicPoints < itemList[item].price)
    {
        nw_SendDisplayMessage(i, kNoManaForSpell);
        return;
    }

    for (j = 0; j < 5; j++)
        if (itemList[item].ingredientCount[j] > 0)
            if (in_QuantityOf_s(player[i].creatureIndex, itemList[item].ingredientID[j]) < itemList[item].ingredientCount[j]) // not enough reagents
            {
                nw_SendDisplayMessage(i, kNotEnoughReagents);
                return;
            }

    // --------------- face direction ---------------

    rowDelta = row - creature[player[i].creatureIndex].row;

    colDelta = col - creature[player[i].creatureIndex].col;

    if ((rowDelta <= -1) && (colDelta <= -1))
        creature[player[i].creatureIndex].facing = 0;
    else if ((rowDelta <= -1) && (colDelta == 0))
        creature[player[i].creatureIndex].facing = 1;
    else if ((rowDelta <= -1) && (colDelta >= 1))
        creature[player[i].creatureIndex].facing = 2;
    else if ((rowDelta == 0) && (colDelta <= -1))
        creature[player[i].creatureIndex].facing = 7;
    else if ((rowDelta == 0) && (colDelta >= 1))
        creature[player[i].creatureIndex].facing = 3;
    else if ((rowDelta >= 1) && (colDelta <= -1))
        creature[player[i].creatureIndex].facing = 6;
    else if ((rowDelta >= 1) && (colDelta == 0))
        creature[player[i].creatureIndex].facing = 5;
    else if ((rowDelta >= 1) && (colDelta >= 1))
        creature[player[i].creatureIndex].facing = 4;

    strcpy(magicWords, "* ");

    for (j = 0; j < 5; j++)
        if (itemList[item].ingredientCount[j] > 0)
            for (k = 1; k < kMaxInventorySize; k++)
                if (creature[player[i].creatureIndex].inventory[k].itemID == itemList[item].ingredientID[j])
                {

                    if (creature[player[i].creatureIndex].inventory[k].itemID == kGinseng)
                    {
                        strcat(magicWords, "pur ");
                    }
                    else if (creature[player[i].creatureIndex].inventory[k].itemID == kLotusFlower)
                    {
                        strcat(magicWords, "clar ");
                    }
                    else if (creature[player[i].creatureIndex].inventory[k].itemID == kMandrakeRoot)
                    {
                        strcat(magicWords, "shel ");
                    }
                    else if (creature[player[i].creatureIndex].inventory[k].itemID == kGarlic)
                    {
                        strcat(magicWords, "rel ");
                    }
                    else if (creature[player[i].creatureIndex].inventory[k].itemID == kVolcanicAsh)
                    {
                        strcat(magicWords, "flas ");
                    }
                    else if (creature[player[i].creatureIndex].inventory[k].itemID == kPoisonGland)
                    {
                        strcat(magicWords, "pos ");
                    }
                    else if (creature[player[i].creatureIndex].inventory[k].itemID == kElectricEel)
                    {
                        strcat(magicWords, "bol ");
                    }

                    else if (creature[player[i].creatureIndex].inventory[k].itemID == kAmber)
                    {
                        strcat(magicWords, "ber ");
                    }
                    else if (creature[player[i].creatureIndex].inventory[k].itemID == kCoal)
                    {
                        strcat(magicWords, "bur ");
                    }
                    else if (creature[player[i].creatureIndex].inventory[k].itemID == kDragonTooth)
                    {
                        strcat(magicWords, "des ");
                    }

                    in_RemoveFromInventorySlot(player[i].creatureIndex, k, itemList[item].ingredientCount[j]);

                    break;
                }

    strcat(magicWords, "*");

    if (player[i].curse & kBabbleCurse)
        strcpy(magicWords, "* babble babble babble *");

    if (creature[player[i].creatureIndex].mute) // 018, muted players can't cast.
    {
        nw_SendTextToClient(i, (char *)"You can't cast any spell. You have been muted.", 0);
        return;
    }
    else if (creature[player[i].creatureIndex].silenced > 0)
    {
        if (creature[player[i].creatureIndex].silenced > TickCount())
        {
            nw_SendDisplayMessage(creature[player[i].creatureIndex].playerIndex, kYouAreSilenced);
            return;
        }
        else
        {
            creature[player[i].creatureIndex].silenced = 0;
        }
    }

    if (player[i].morph != 0)
        strcpy(magicWords, "");

    creature[player[i].creatureIndex].talkWhen = TickCount();

    creature[player[i].creatureIndex].talkTime = TickCount();
    strcpy(creature[player[i].creatureIndex].talk, magicWords);
    creature[player[i].creatureIndex].talkID = chatMessageID;
    chatMessageID++;

    nw_SendInventoryRefresh(i);

    loop = sk_GetSkillLevel(player[i].skill[itemList[item].makeSkill].level); // determine success chance

    for (k = 0; k < loop; k++)
    {
        success = success + inc;
        inc = inc / 2;
    }

    chance = tb_Round(success);

    if (player[i].curse & kBabbleCurse)
        chance = 0;

    if (tb_Rnd(1, 100) < chance)
    {
        if (sk_CastSpellOnTerrain(player[i].creatureIndex, row, col, item, &value))
        {
            sk_RaiseSpell(i, 0, itemList[item].makeSkill, item, value);
        }

        player[i].sendStatsRefresh = true;
        return;
    }

    nw_SendDisplayMessage(i, kSpellFizzles);
}

// ----------------------------------------------------------------- //
TBoolean sk_CraftingSkill(int skill, int i, int item, TBoolean raiseStr, TBoolean raiseInt, TBoolean raiseDex) // server
// ----------------------------------------------------------------- //

{
    float success = 50;
    float inc = 25;
    int chance;
    int loop;
    int j;

    if (sk_GetSkillLevel(player[i].skill[skill].level) < itemList[item].makeSkillLevel) // not enough skill
        return (false);

    loop = sk_GetSkillLevel(player[i].skill[skill].level) - itemList[item].makeSkillLevel; // determine success chance

    for (j = 0; j < loop; j++)
    {
        success = success + inc;
        inc = inc / 2;
    }

    chance = tb_Round(success);

    if (tb_Rnd(1, 100) < chance)
    {
        sk_RaiseSkill(i, skill, itemList[item].makeSkillLevel, false);
        return (true);
    }

    if (currentCycle == kHarvestMoon && fullMoon) // Full Harvest Moon - 1/3 of failures become successes
        if (tb_Rnd(0, 2) < 1)
        {
            sk_RaiseSkill(i, skill, itemList[item].makeSkillLevel, false);
            return (true);
        }

    if (currentCycle == kHarvestMoon && threequartermoon) // Three-quarter Harvest Moon - 25% of failures become successes
        if (tb_Rnd(1, 100) <= 25)
        {
            sk_RaiseSkill(i, skill, itemList[item].makeSkillLevel, false);
            return (true);
        }

    if (currentCycle == kHarvestMoon && halfmoon) // Half Harvest Moon - 15% of failures become successes
        if (tb_Rnd(1, 100) <= 15)
        {
            sk_RaiseSkill(i, skill, itemList[item].makeSkillLevel, false);
            return (true);
        }

    if (currentCycle == kHarvestMoon && quartermoon) // Quarter Harvest Moon - 8% of failures become successes
        if (tb_Rnd(1, 100) <= 8)
        {
            sk_RaiseSkill(i, skill, itemList[item].makeSkillLevel, false);
            return (true);
        }

    return (false);
}

// ----------------------------------------------------------------- //
void sk_IncreaseStrengthCounter(int i) // server
// ----------------------------------------------------------------- //

{
}

// ----------------------------------------------------------------- //
void sk_IncreaseDexterityCounter(int i) // server
// ----------------------------------------------------------------- //

{
}

// ----------------------------------------------------------------- //
void sk_IncreaseIntelligenceCounter(int i) // server
// ----------------------------------------------------------------- //

{
}

// ----------------------------------------------------------------- //
void sk_Meditation(int i) // server
// ----------------------------------------------------------------- //

{
    if (tb_Rnd(1, 4) == 1)
    {
        sk_RaiseSkill(i, kMeditation, 1, false);
    }
}

// ----------------------------------------------------------------- //
void sk_Tracking(int i) // server
// ----------------------------------------------------------------- //

{

    if (creature[player[i].creatureIndex].paralyzed != 0) // check for player paralyzed
    {
        if (creature[player[i].creatureIndex].paralyzed > TickCount())
        {
            nw_SendDisplayMessage(i, kYouAreParalyzed);
            return;
        }
        else
            creature[player[i].creatureIndex].paralyzed = 0;
    }

    if (nw_SendTrackingInfosToClient(i) == false)
        return;

    if (cr_DistanceFrom(player[i].creatureIndex, player[i].lastTrackingRow, player[i].lastTrackingCol) > 7)
        sk_RaiseSkill(i, kTracking, 2, false);

    player[i].lastTrackingRow = creature[player[i].creatureIndex].row;

    player[i].lastTrackingCol = creature[player[i].creatureIndex].col;
}

// ----------------------------------------------------------------- //
void sk_Wrestling(int i, int theEnemy) // server
// ----------------------------------------------------------------- //

{
    if (creature[player[i].creatureIndex].paralyzed != 0) // check for player paralyzed
    {
        if (creature[player[i].creatureIndex].paralyzed > TickCount())
        {
            nw_SendDisplayMessage(i, kYouAreParalyzed);
            return;
        }
        else
            creature[player[i].creatureIndex].paralyzed = 0;
    }

    sk_TrainProof(i, theEnemy, 0, kWrestling, 1);
}

// ----------------------------------------------------------------- //
void sk_PoleFighting(int i, int theEnemy) // server
// ----------------------------------------------------------------- //
{
    sk_TrainProof(i, theEnemy, 0, kMelee, 1);
}

// ----------------------------------------------------------------- //
void sk_Swordsmanship(int i, int theEnemy) // server
// ----------------------------------------------------------------- //
{
    sk_TrainProof(i, theEnemy, 0, kMelee, 1);
}

// ----------------------------------------------------------------- //
void sk_SmallWeapons(int i, int theEnemy) // server
// ----------------------------------------------------------------- //
{
    sk_TrainProof(i, theEnemy, 0, kMelee, 1);
}

// ----------------------------------------------------------------- //
void sk_MaceFighting(int i, int theEnemy) // server
// ----------------------------------------------------------------- //
{
    sk_TrainProof(i, theEnemy, 0, kMelee, 1);
}

// ----------------------------------------------------------------- //
void sk_TrainProof(int i, int theEnemy, int theSpell, int theSkill, int reward)
// ----------------------------------------------------------------- //
{
    int levelDelta;
    int chance = 0;
    int remainder = 0;
    int modulus = 0;

    if (theEnemy != 0)
    {
        levelDelta = creatureInfo[creature[theEnemy].id].creatureLevel - sk_GetSkillLevel(player[creature[i].playerIndex].skill[theSkill].level);

        if (levelDelta >= 0)
        {
            // For creatures equal or higher level
            chance = 60;
        }
        else
        {
            switch (abs(levelDelta))
            {
            case 1:
                chance = 57;
                break;
            case 2:
                chance = 50;
                break;
            case 3:
                chance = 45;
                break;
            case 4:
                chance = 40;
                break;
            case 5:
                chance = 35;
                break;
            default:
                chance = 30;
                break;
            }
        }

        remainder = chance / 100;
        modulus = chance % 100;

        if (modulus > 0 && tb_Rnd(1, 100) <= modulus)
        {
            remainder = remainder + 1;
        }

        cr_AddSuccessToCreatureSuccessArray(theEnemy, creature[i].playerIndex, remainder, theSkill);
        if (theSkill == kMelee || theSkill == kArchery)
        {
            cr_AddSuccessToCreatureSuccessArray(theEnemy, creature[i].playerIndex, remainder, kAnatomy);
        }
    }
    else // benefical/terrain spell
    {
        levelDelta = itemList[theSpell].makeSkillLevel - sk_GetSkillLevel(player[creature[i].playerIndex].skill[theSkill].level);

        chance = 100 - 5 * levelDelta;

        if (tb_Rnd(1, 100) <= chance)
        {
            sk_RaiseSkill(i, theSkill, reward, false);
        }
    }
}

// ----------------------------------------------------------------- //
void sk_Melee(int i, int theEnemy) // sever
// ----------------------------------------------------------------- //
{
    sk_TrainProof(i, theEnemy, 0, kMelee, 1);
}

// ----------------------------------------------------------------- //
void sk_Parrying(int i, int theEnemy) // server
// ----------------------------------------------------------------- //

{
    sk_TrainProof(i, theEnemy, 0, kParrying, 1);
}

// ----------------------------------------------------------------- //
void sk_Archery(int i, int theEnemy) // server
// ----------------------------------------------------------------- //
{
    sk_TrainProof(i, theEnemy, 0, kArchery, 1);
}

// ----------------------------------------------------------------- //
void sk_Fishing(int i) // server
// ----------------------------------------------------------------- //

{
    int caught;
    int theCatch;
    int rare;
    int itemCaught = 0;
    int chance;
    int amount;
    unsigned long currentTime = TickCount();
    TBoolean success = false;

    if (creature[player[i].creatureIndex].paralyzed != 0) // check for player paralyzed
    {
        if (creature[player[i].creatureIndex].paralyzed > TickCount())
        {
            nw_SendDisplayMessage(i, kYouAreParalyzed);
            return;
        }
        else
            creature[player[i].creatureIndex].paralyzed = 0;
    }

    //----------------------------------------------------------------------------------
    if ((player[i].lastMove + 54000) < currentTime) // ------ check for move inactivity
        if (tb_Rnd(1, 2) == 1)
        {
            nw_SendDisplayMessage(i, kNoFishCaught);
            return;
        }

    if ((player[i].lastMove + 108000) < currentTime) // ------ check for move inactivity
        if (tb_Rnd(1, 2) == 1)
        {
            nw_SendDisplayMessage(i, kNoFishCaught);
            return;
        }

    if ((player[i].lastMove + 216000) < currentTime) // ------ check for move inactivity
    {
        nw_SendDisplayMessage(i, kNoFishCaught);
        return;
    }

    //----------------------------------------------------------------------------------

    if (tb_Rnd(1, 10) <= sk_GetSkillLevel(player[i].skill[kFishing].level))
        success = true;

    if (!success && currentCycle == kHarvestMoon && fullMoon) // Full Harvest Moon...
        if (tb_Rnd(0, 2) < 1)
            success = true;

    if (currentCycle == kHarvestMoon && threequartermoon) // Three-quarter Harvest Moon - 25% of failures become successes
        if (tb_Rnd(1, 100) <= 25)
        {
            success = true;
        }

    if (currentCycle == kHarvestMoon && halfmoon) // Half Harvest Moon - 15% of failures become successes
        if (tb_Rnd(1, 100) <= 15)
        {
            success = true;
        }

    if (currentCycle == kHarvestMoon && quartermoon) // Quarter Harvest Moon - 8% of failures become successes
        if (tb_Rnd(1, 100) <= 8)
        {
            success = true;
        }

    if (success)
    {

        if (tb_Rnd(1, 100) == 1) // slim chance of catching rare item
        {
            rare = it_GetRare(5);

            if (rare > 0)
            {
                if (in_CanGroup(rare))
                    caught = in_AddtoInventory(player[i].creatureIndex, rare, 1);
                else if (tb_Rnd(1, 6) == 3)
                    caught = in_AddtoInventory(player[i].creatureIndex, rare, 254);
                else
                    caught = in_AddtoInventory(player[i].creatureIndex, rare, 127);

                if (caught > 0)
                {
                    nw_SendInventoryAdd(i, rare, caught, kCaughtItem, 0);
                    itemList[rare].currentCount--;
                    sk_RaiseSkill(i, kFishing, 20, false);
                }
                else
                {
                    nw_SendDisplayMessage(i, kNoFishCaught);
                    return;
                }
            }
            else
            {
                nw_SendDisplayMessage(i, kNoFishCaught);
                return;
            }
        }

        //-----------------------

        theCatch = kTrout;

        chance = tb_Rnd(0, sk_GetSkillLevel(player[i].skill[kFishing].level));

        if (chance > 10)
            chance = 10;

        theCatch = kTrout;

        if (chance > 5)
        {
            chance = tb_Rnd(1, 5);

            if (chance == 1)
                theCatch = kTrout;

            if (chance == 2)
                theCatch = kElectricEel;

            if (chance == 3)
                theCatch = kLobster;
            // Dave
            if (chance == 4)
                theCatch = kTuna;

            if (chance == 5)
                theCatch = kSeaBass;
        }
        else if (chance > 2)
        {
            chance = tb_Rnd(1, 2);

            if (chance == 1)
                theCatch = kTrout;

            if (chance == 2)
                theCatch = kElectricEel;
        }

        if (theCatch == kTrout)
            sk_RaiseSkill(i, kFishing, 1, false);
        else if (theCatch == kElectricEel)
            sk_RaiseSkill(i, kFishing, 2, false);
        else if (theCatch == kLobster)
            sk_RaiseSkill(i, kFishing, 2, false);
        // Dave
        else if (theCatch == kTuna)
            sk_RaiseSkill(i, kFishing, 2, false);
        else if (theCatch == kSeaBass)
            sk_RaiseSkill(i, kFishing, 1, false);

        else
            sk_RaiseSkill(i, kFishing, 1, false);

        amount = 1;

        if (in_ItemEquipedServer(i, kLobsterPole))
            theCatch = kLobster;

        if (in_ItemEquipedServer(i, kEelPole))
            theCatch = kElectricEel;

        caught = in_AddtoInventory(player[i].creatureIndex, theCatch, amount);

        if (caught > 0)
            nw_SendInventoryAdd(i, theCatch, caught, kCaughtItem, 0);
        else
            nw_SendDisplayMessage(i, kYourPackFull);

        //-----------------------

        player[i].gathering = 0;

        player[i].gatherRow = 0;

        player[i].gatherCol = 0;
    }
    else
    {
        in_DamageToolInHand(i);
        nw_SendDisplayMessage(i, kNoFishCaught);
    }
}

// ----------------------------------------------------------------- //
void sk_Lockpicking(int i) // server
// ----------------------------------------------------------------- //

{
    int theContainer;

    if (creature[player[i].creatureIndex].paralyzed != 0) // check for player paralyzed
    {
        if (creature[player[i].creatureIndex].paralyzed > TickCount())
        {
            nw_SendDisplayMessage(i, kYouAreParalyzed);
            return;
        }
        else
            creature[player[i].creatureIndex].paralyzed = 0;
    }

    theContainer = containerMap[creature[player[i].creatureIndex].row][creature[player[i].creatureIndex].col];

    if (theContainer == 0)
    {
        nw_SendDisplayMessage(i, kNoContainer);
        return;
    }

    if ((containerMagicLock[theContainer] > 0) && (containerLock[theContainer] == 0))
    {
        nw_SendDisplayMessage(i, kCantPickMagicLock);
        return;
    }

    if (containerLock[theContainer] == 0)
    {
        nw_SendDisplayMessage(i, kNotLocked);
        return;
    }

    if ((sk_GetSkillLevel(player[i].skill[kLockpicking].level) + tb_Rnd(0, 2)) >= containerLock[theContainer])
    {
        sk_RaiseSkill(i, kLockpicking, containerLock[theContainer], false);
        nw_SendDisplayMessage(i, kContainerUnlocked);
        cr_AddSound(player[i].creatureIndex, kLockPickSnd);
        containerLock[theContainer] = 0;
    }
    else
    {
        nw_SendDisplayMessage(i, kLockpickingFailed);
        return;
    }
}

// ----------------------------------------------------------------- //
void sk_RemoveTrap(int i) // server
// ----------------------------------------------------------------- //

{
    int theContainer;

    if (creature[player[i].creatureIndex].paralyzed != 0) // check for player paralyzed
    {
        if (creature[player[i].creatureIndex].paralyzed > TickCount())
        {
            nw_SendDisplayMessage(i, kYouAreParalyzed);
            return;
        }
        else
            creature[player[i].creatureIndex].paralyzed = 0;
    }

    theContainer = containerMap[creature[player[i].creatureIndex].row][creature[player[i].creatureIndex].col];

    if (theContainer == 0)
    {
        nw_SendDisplayMessage(i, kNoContainerToDisarm);
        return;
    }

    if ((containerMagicTrap[theContainer] > 0) && (containerTrap[theContainer] == 0))
    {
        nw_SendDisplayMessage(i, kCantDisarmMagicTrap);
        return;
    }

    if (containerTrap[theContainer] == 0)
    {
        nw_SendDisplayMessage(i, kNotTrappeed);
        return;
    }

    if ((sk_GetSkillLevel(player[i].skill[kRemoveTrap].level) + tb_Rnd(0, 2)) >= containerTrap[theContainer])
    {
        sk_RaiseSkill(i, kRemoveTrap, containerTrap[theContainer], false);
        nw_SendDisplayMessage(i, kContainerDisarmed);
        containerTrap[theContainer] = 0;
        strcpy(containerTrapName[theContainer], "");
    }
    else
    {
        nw_SendDisplayMessage(i, kRemoveTrapFailed);
        return;
    }
}

// ----------------------------------------------------------------- //
void sk_Lumberjacking(int i) // server
// ----------------------------------------------------------------- //

{
    int harvest;
    int amount;
    unsigned long currentTime = TickCount();
    TBoolean success = false;

    if (creature[player[i].creatureIndex].paralyzed != 0) // check for player paralyzed
    {
        if (creature[player[i].creatureIndex].paralyzed > TickCount())
        {
            nw_SendDisplayMessage(i, kYouAreParalyzed);
            return;
        }
        else
            creature[player[i].creatureIndex].paralyzed = 0;
    }

    //----------------------------------------------------------------------------------
    if ((player[i].lastMove + 54000) < currentTime) // ------ check for move inactivity
        if (tb_Rnd(1, 2) == 1)
        {
            nw_SendDisplayMessage(i, kNoLumberHarvest);
            return;
        }

    if ((player[i].lastMove + 108000) < currentTime) // ------ check for move inactivity
        if (tb_Rnd(1, 2) == 1)
        {
            nw_SendDisplayMessage(i, kNoLumberHarvest);
            return;
        }

    if ((player[i].lastMove + 216000) < currentTime) // ------ check for move inactivity
        if (tb_Rnd(1, 2) == 1)
        {
            nw_SendDisplayMessage(i, kNoLumberHarvest);
            return;
        }

    //----------------------------------------------------------------------------------

    if (resources[player[i].gatherRow][player[i].gatherCol] > 100)
    {
        nw_SendDisplayMessage(i, kNoMoreLogs);
        return;
    }

    if (tb_Rnd(1, 10) <= sk_GetSkillLevel(player[i].skill[kLumberjacking].level))
        success = true;

    if (!success && currentCycle == kHarvestMoon && fullMoon) // Harvest Moon...
        if (tb_Rnd(0, 2) < 1)
            success = true;

    if (currentCycle == kHarvestMoon && threequartermoon) // Three-quarter Harvest Moon - 25% of failures become successes
        if (tb_Rnd(1, 100) <= 25)
        {
            success = true;
        }

    if (currentCycle == kHarvestMoon && halfmoon) // Half Harvest Moon - 15% of failures become successes
        if (tb_Rnd(1, 100) <= 15)
        {
            success = true;
        }

    if (currentCycle == kHarvestMoon && quartermoon) // Quarter Harvest Moon - 8% of failures become successes
        if (tb_Rnd(1, 100) <= 8)
        {
            success = true;
        }

    if (success)
    {
        amount = 1;

        if (in_ItemEquipedServer(i, kDwarvenHandAxe))
            amount = 2;

        resources[player[i].gatherRow][player[i].gatherCol] = resources[player[i].gatherRow][player[i].gatherCol] + 10;

        if (resources[player[i].gatherRow][player[i].gatherCol] > 100)
            resources[player[i].gatherRow][player[i].gatherCol] = 110;

        if ((tb_Rnd(1, 7) == 1) || (in_ItemEquipedServer(i, kAmberAxe)))
        {
            harvest = in_AddtoInventory(player[i].creatureIndex, kAmber, amount);

            if (harvest > 0)
                nw_SendInventoryAdd(i, kAmber, harvest, kTakeItem, 0);
            else
                nw_SendDisplayMessage(i, kYourPackFull);
        }
        else
        {
            harvest = in_AddtoInventory(player[i].creatureIndex, kLog, amount);

            if (harvest > 0)
                nw_SendInventoryAdd(i, kLog, harvest, kTakeItem, 0);
            else
                nw_SendDisplayMessage(i, kYourPackFull);
        }

        player[i].gathering = 0;

        player[i].gatherRow = 0;
        player[i].gatherCol = 0;

        sk_RaiseSkill(i, kLumberjacking, 1, false);
    }
    else
    {
        in_DamageToolInHand(i);
        nw_SendDisplayMessage(i, kNoLumberHarvest);
    }
}

// ----------------------------------------------------------------- //
void sk_Mining(int i) // server
// ----------------------------------------------------------------- //

{
    int harvest;
    unsigned long currentTime = TickCount();
    int crystal;
    TBoolean success = false;

    if (creature[player[i].creatureIndex].paralyzed != 0) // check for player paralyzed
    {
        if (creature[player[i].creatureIndex].paralyzed > TickCount())
        {
            nw_SendDisplayMessage(i, kYouAreParalyzed);
            return;
        }
        else
            creature[player[i].creatureIndex].paralyzed = 0;
    }

    //----------------------------------------------------------------------------------
    if ((player[i].lastMove + 54000) < currentTime) // ------ check for move inactivity
        if (tb_Rnd(1, 2) == 1)
        {
            nw_SendDisplayMessage(i, kNoOreHarvest);
            return;
        }

    if ((player[i].lastMove + 108000) < currentTime) // ------ check for move inactivity
        if (tb_Rnd(1, 2) == 1)
        {
            nw_SendDisplayMessage(i, kNoOreHarvest);
            return;
        }

    if ((player[i].lastMove + 216000) < currentTime) // ------ check for move inactivity
        if (tb_Rnd(1, 2) == 1)
        {
            nw_SendDisplayMessage(i, kNoOreHarvest);
            return;
        }

    //----------------------------------------------------------------------------------

    if (resources[player[i].gatherRow][player[i].gatherCol] > 100)
    {
        nw_SendDisplayMessage(i, kNoMoreFerrite);
        return;
    }

    if (tb_Rnd(1, 10) <= sk_GetSkillLevel(player[i].skill[kMining].level))
        success = true;

    if (!success && currentCycle == kHarvestMoon && fullMoon) // Harvest Moon...
        if (tb_Rnd(0, 2) < 1)
            success = true;

    if (currentCycle == kHarvestMoon && threequartermoon) // Three-quarter Harvest Moon - 25% of failures become successes
        if (tb_Rnd(1, 100) <= 25)
        {
            success = true;
        }

    if (currentCycle == kHarvestMoon && halfmoon) // Half Harvest Moon - 15% of failures become successes
        if (tb_Rnd(1, 100) <= 15)
        {
            success = true;
        }

    if (currentCycle == kHarvestMoon && quartermoon) // Quarter Harvest Moon - 8% of failures become successes
        if (tb_Rnd(1, 100) <= 8)
        {
            success = true;
        }

    if (success)
    {

        resources[player[i].gatherRow][player[i].gatherCol] = resources[player[i].gatherRow][player[i].gatherCol] + 10;

        if (resources[player[i].gatherRow][player[i].gatherCol] > 100)
            resources[player[i].gatherRow][player[i].gatherCol] = 110;

        if ((tb_Rnd(1, 40) == 1) || (in_ItemEquipedServer(i, kCentaurMiningAxe))) // mod 8/4 mining for crystals
        {
            crystal = kBlackCrystal; // Dave kGreenCrystal

            if (tb_Rnd(1, 15) == 1)
                crystal = kRedCrystal;

            if (tb_Rnd(1, 15) == 1)
                crystal = kBlueCrystal;

            if (tb_Rnd(1, 15) == 1)
                crystal = kPurpleCrystal;

            if (tb_Rnd(1, 15) == 1)
                crystal = kOrangeCrystal;

            if (tb_Rnd(1, 15) == 1)
                crystal = kYellowCrystal;

            if (tb_Rnd(1, 15) == 1)
                crystal = kFireCrystal;

            if (tb_Rnd(1, 15) == 1)
                crystal = kGreenCrystal;

            if (in_ItemEquipedServer(i, kDwarvenMiningAxe))
                harvest = in_AddtoInventory(player[i].creatureIndex, crystal, 2);
            else
                harvest = in_AddtoInventory(player[i].creatureIndex, crystal, 1);

            if (harvest > 0)
                nw_SendInventoryAdd(i, crystal, harvest, kTakeItem, 0);
            else
                nw_SendDisplayMessage(i, kYourPackFull);
        }
        else if ((tb_Rnd(1, 7) == 1) || (in_ItemEquipedServer(i, kCoalAxe)))
        {

            if (in_ItemEquipedServer(i, kDwarvenMiningAxe))
                harvest = in_AddtoInventory(player[i].creatureIndex, kCoal, 2);

            else
                harvest = in_AddtoInventory(player[i].creatureIndex, kCoal, 1);

            if (harvest > 0)
                nw_SendInventoryAdd(i, kCoal, harvest, kTakeItem, 0);
            else
                nw_SendDisplayMessage(i, kYourPackFull);
        }
        // Dave
        else if ((tb_Rnd(1, 40) == 1))
        {

            if (in_ItemEquipedServer(i, kDwarvenMiningAxe))
                harvest = in_AddtoInventory(player[i].creatureIndex, kBlackFerrite, 2);

            else
                harvest = in_AddtoInventory(player[i].creatureIndex, kBlackFerrite, 1);

            if (harvest > 0)
                nw_SendInventoryAdd(i, kBlackFerrite, harvest, kTakeItem, 0);
            else
                nw_SendDisplayMessage(i, kYourPackFull);
        }
        // Dave^
        else if ((tb_Rnd(1, 50) == 1))
        {

            if (in_ItemEquipedServer(i, kDwarvenMiningAxe))
                harvest = in_AddtoInventory(player[i].creatureIndex, kImperfectFerrite, 2);

            else
                harvest = in_AddtoInventory(player[i].creatureIndex, kImperfectFerrite, 1);

            if (harvest > 0)
                nw_SendInventoryAdd(i, kImperfectFerrite, harvest, kTakeItem, 0);
            else
                nw_SendDisplayMessage(i, kYourPackFull);
        }
        else
        {

            if (in_ItemEquipedServer(i, kDwarvenMiningAxe))
                harvest = in_AddtoInventory(player[i].creatureIndex, kFerriteOre, 2);

            else
                harvest = in_AddtoInventory(player[i].creatureIndex, kFerriteOre, 1);

            if (harvest > 0)
                nw_SendInventoryAdd(i, kFerriteOre, harvest, kTakeItem, 0);
            else
                nw_SendDisplayMessage(i, kYourPackFull);
        }

        player[i].gathering = 0;

        player[i].gatherRow = 0;
        player[i].gatherCol = 0;

        sk_RaiseSkill(i, kMining, 1, false);
    }
    else
    {
        in_DamageToolInHand(i);
        nw_SendDisplayMessage(i, kNoOreHarvest);
    }
}

// ----------------------------------------------------------------- //
void sk_Hiding(int i) // server
// ----------------------------------------------------------------- //

{
    // You can't hide while paralyzed
    if (creature[player[i].creatureIndex].paralyzed != 0) // check for player paralyzed
    {
        if (creature[player[i].creatureIndex].paralyzed > TickCount())
        {
            nw_SendDisplayMessage(i, kYouAreParalyzed);
            return;
        }
        else
            creature[player[i].creatureIndex].paralyzed = 0;
    }

    if (creature[player[i].creatureIndex].hiding) // already hidden
        return;

    pl_CheckForActionInterrupted(i, true);

    if (player[i].stealth)
    {
        nw_SendDisplayMessage(i, kHidingFailed);
        return;
    }

    if (player[i].stealthCool != 0 && TickCount() < player[i].stealthCool)
    {
        nw_SendDisplayMessage(i, kHidingFailed);
        return;
    }
    else
        player[i].stealthCool = 0;

    if (creature[player[i].creatureIndex].beingAttacked > 0)
    {
        if (creature[player[i].creatureIndex].beingAttacked < 3)
        {
            nw_SendDisplayMessage(i, kHidingFailed);
            return;
        }

        if (tb_Rnd(1, 2) == 1)
        {
            nw_SendDisplayMessage(i, kHidingFailed);
            return;
        }
    }

    if (tb_Rnd(1, 10) <= sk_GetSkillLevel(player[i].skill[kHiding].level))
    {
        creature[player[i].creatureIndex].hiding = true;
        nw_SendDisplayMessage(i, kYouAreHidden);

        if (cr_DistanceFrom(player[i].creatureIndex, player[i].lastHideRow, player[i].lastHideCol) > 5)
            sk_RaiseSkill(i, kHiding, 2, false);

        player[i].lastHideRow = creature[player[i].creatureIndex].row;

        player[i].lastHideCol = creature[player[i].creatureIndex].col;
    }
    else
        nw_SendDisplayMessage(i, kHidingFailed);
}

// ----------------------------------------------------------------- //
void sk_Stealth(int i) // server
// ----------------------------------------------------------------- //

{
    if (creature[player[i].creatureIndex].paralyzed != 0) // check for player paralyzed
    {
        if (creature[player[i].creatureIndex].paralyzed > TickCount())
        {
            nw_SendDisplayMessage(i, kYouAreParalyzed);
            return;
        }
        else
            creature[player[i].creatureIndex].paralyzed = 0;
    }

    pl_CheckForActionInterrupted(i, true);

    if (player[i].stealth == true) // already stealthed
    {
        player[i].stealth = false;
        player[i].stealthCool = TickCount() + 3 * 60;
        nw_SendDisplayMessage(i, kLeavingStealth);
        return;
    }

    if (player[i].stealthCool != 0 && TickCount() < player[i].stealthCool)
    {
        nw_SendDisplayMessage(i, kStealthFailed);
        return;
    }
    else
        player[i].stealthCool = 0;

    if (creature[player[i].creatureIndex].beingAttacked > 0)
    {
        if (creature[player[i].creatureIndex].beingAttacked < 3)
        {
            nw_SendDisplayMessage(i, kStealthFailed);
            return;
        }

        if (tb_Rnd(1, 2) == 1)
        {
            nw_SendDisplayMessage(i, kStealthFailed);
            return;
        }
    }

    if (tb_Rnd(1, 10) <= sk_GetSkillLevel(player[i].skill[kStealth].level))
    {
        player[i].stealth = true;
        nw_SendDisplayMessage(i, kEnteringStealth);
        player[i].stealthMoves = 0;

        if (cr_DistanceFrom(player[i].creatureIndex, player[i].lastStealthRow, player[i].lastStealthCol) > 5)
            sk_RaiseSkill(i, kStealth, 2, false);

        player[i].lastStealthRow = creature[player[i].creatureIndex].row;

        player[i].lastStealthCol = creature[player[i].creatureIndex].col;
    }
    else
        nw_SendDisplayMessage(i, kStealthFailed);
}

// ----------------------------------------------------------------- //
void sk_DetectHidden(int i) // server
// ----------------------------------------------------------------- //

{
    sk_RaiseSkill(i, kDetectingHidden, 1, false);
}

// ----------------------------------------------------------------- //
void sk_MagicLore(int i, int w) // server
// ----------------------------------------------------------------- //

{
}

// ----------------------------------------------------------------- //
void sk_Anatomy(int i, int c, TBoolean active) // server
// ----------------------------------------------------------------- //

{
    TBoolean found;
    int j;

    // player[i].lastCheckIn        = TickCount();

    if (c > 0)
        if (creature[c].playerIndex != 0)
            if (player[creature[c].playerIndex].dead)
            {
                if (active)
                    nw_SendDisplayMessage(i, kAnatomyFailed);

                return;
            }

    if (active)
    {
        if (cr_ViewBlocked(creature[player[i].creatureIndex].row, creature[player[i].creatureIndex].col, creature[c].row, creature[c].col))
        {
            nw_SendDisplayMessage(i, kCantSeeTarget);
            return;
        }
    }

    if (tb_Rnd(1, 3) == 1)
    {

        if (active)
        {
            if ((creature[c].strength + creature[c].strengthOffset) <= 20)
                nw_SendDisplayMessage(i, kVeryWeak);
            else if ((creature[c].strength + creature[c].strengthOffset) <= 35)
                nw_SendDisplayMessage(i, kWeak);
            else if ((creature[c].strength + creature[c].strengthOffset) <= 50)
                nw_SendDisplayMessage(i, kAverageStrength);
            else if ((creature[c].strength + creature[c].strengthOffset) <= 75)
                nw_SendDisplayMessage(i, kStrong);
            else if ((creature[c].strength + creature[c].strengthOffset) <= 100)
                nw_SendDisplayMessage(i, kVeryStrong);
            else
                nw_SendDisplayMessage(i, kExtremelyStrong);
        }

        // -------------------- anti macroing code -----------------
        for (j = 0; j < kMaxMacroTrace; j++)
            if (player[i].anatomyTarget[j] == c)
                return;

        found = false;

        for (j = 0; j < kMaxMacroTrace; j++)
            if (player[i].anatomyTarget[j] == 0)
            {
                player[i].anatomyTarget[j] = c;
                found = true;
                break;
            }

        if (found == false)
        {
            for (j = 1; j < kMaxMacroTrace; j++)
                player[i].anatomyTarget[j - 1] = player[i].anatomyTarget[j];

            player[i].anatomyTarget[kMaxMacroTrace - 1] = c;
        }
    }
    else
    {
        if (active)
            nw_SendDisplayMessage(i, kAnatomyFailed);
    }
}

// ----------------------------------------------------------------- //
void sk_AnimalLore(int i, int c) // server
// ----------------------------------------------------------------- //

{
}

// ----------------------------------------------------------------- //
void sk_EvaluatingIntelligence(int i, int c) // server
// ----------------------------------------------------------------- //

{
}

// ----------------------------------------------------------------- //
void sk_Thievery(int i, int c) // server
// ----------------------------------------------------------------- //

{
    TBoolean gotLucky = false;
    int chance;
    int item;
    int j;
    int added;
    int count;
    int targetValue;
    int max;
    int goldAdded;
    int gold1;
    int gold2;
    UInt32 gold;
    TBoolean found;
    TBoolean brigand; // merge 7/29

    if (creature[player[i].creatureIndex].paralyzed != 0) // check for player paralyzed
    {
        if (creature[player[i].creatureIndex].paralyzed > TickCount())
        {
            nw_SendDisplayMessage(i, kYouAreParalyzed);
            return;
        }
        else
            creature[player[i].creatureIndex].paralyzed = 0;
    }

    if (cr_DistanceBetween(player[i].creatureIndex, c) > 1)
    {
        nw_SendDisplayMessage(i, kCreatureTooFarAway);
        return;
    }

    if (player[i].creatureIndex == c) // can't steal from self 0.1.3
    {
        nw_SendDisplayMessage(i, kStealthFailed);
        return;
    }

    if (creature[c].master != 0) // can't steal from pet
    {
        nw_SendDisplayMessage(i, kStealthFailed);
        return;
    }

    if (creature[c].playerIndex != 0) // can't steal from gm
        if ((player[creature[c].playerIndex].category == 1) || (player[creature[c].playerIndex].category == 2) || (player[creature[c].playerIndex].category == 4) || (player[creature[c].playerIndex].category == 5)) // merge 7/27
        {
            nw_SendDisplayMessage(creature[c].playerIndex, kSomeoneTryingToSteal);
            nw_SendDisplayMessage(i, kStealthFailed);
            return;
        }

    if (tb_Rnd(1, 15) == 1)
        gotLucky = true;

    if (in_ItemEquipedServer(i, kRingOfLife))
        if (tb_Rnd(1, 3) == 1)
            gotLucky = true;

    brigand = false; // merge 7/29

    if (strcmp("brigand", player[i].playerNameLC) == 0)
    {
        brigand = true; // merge 7/29
        gotLucky = true;
    }

    chance = tb_Rnd(1, 75) + (creature[c].intelligence + creature[c].intelligenceOffset);

    if ((chance < sk_GetSkillLevel(player[i].skill[kStealth].level)) || (gotLucky))
    {
        if (tb_Rnd(1, 4) == 1) // odds of stealing gold ---------------------------
        {

            if (creature[c].playerIndex == 0) // can only steal 1gp from npc 0.1.3
                targetValue = 1;
            else
                targetValue = tb_Rnd(1, (sk_GetSkillLevel(player[i].skill[kStealth].level)));

            if (in_ItemEquipedServer(i, kRingOfLife))
                targetValue = targetValue * 3;

            if (brigand) // merge 7/29
                targetValue = tb_Rnd(20, 100);

            gold = in_GetGoldTotal(creature[c].inventory[0].itemID, creature[c].inventory[0].itemCount);

            if (targetValue > gold)
                targetValue = gold;

            if (targetValue == 0)
            {
                nw_SendDisplayMessage(i, kStealthFailed);
                chance = tb_Rnd(1, 100) + sk_GetSkillLevel(player[i].skill[kStealth].level); // chance of being caught

                if (creature[c].playerIndex != 0)
                    if (chance < (creature[c].intelligence + creature[c].intelligenceOffset))
                        nw_SendDisplayMessage(creature[c].playerIndex, kSomeoneTryingToSteal);

                return;
            }

            player[i].thiefUntil = TickCount() + (kThiefTime * 3600);

            //--remove gold from target creature

            if (creature[c].playerIndex != 0)
                nw_SendGoldRemove(creature[c].playerIndex, kNoMessage, targetValue, 0);

            gold = gold - targetValue;

            in_SetGoldTotal(gold, &gold1, &gold2);

            creature[c].inventory[0].itemID = gold1;

            creature[c].inventory[0].itemCount = gold2;

            //--give gold to thief
            goldAdded = in_AddGoldtoInventory(player[i].creatureIndex, targetValue);

            if (goldAdded > 0)
            {
                in_SetGoldTotal(goldAdded, &gold1, &gold2);
                nw_SendGoldAdd(i, kStoleItem, 0, gold1, gold2);
            }

            chance = tb_Rnd(1, 100) + sk_GetSkillLevel(player[i].skill[kStealth].level); // chance of being caught

            if (creature[c].playerIndex != 0)
                if (chance < (creature[c].intelligence + creature[c].intelligenceOffset))
                    nw_SendDisplayMessage(creature[c].playerIndex, kCatchThief);
        }
        else // try to steal item ---------------------------
        {
            targetValue = sk_GetSkillLevel(player[i].skill[kStealth].level) * 3;

            if (in_ItemEquipedServer(i, kRingOfLife))
                targetValue = targetValue * 3;

            if (brigand) // merge 7/29
                targetValue = 1000000;

            max = 0;

            for (j = 1; j < kMaxInventorySize; j++)
                if ((creature[c].inventory[j].itemID != 0) && (creature[c].inventory[j].itemCount != 0))
                    if ((itemList[creature[c].inventory[j].itemID].price > max) && (itemList[creature[c].inventory[j].itemID].price <= targetValue))
                        max = j;

            if (max == 0)
            {
                for (j = 0; j < 10; j++)
                {
                    item = tb_Rnd(1, kMaxInventorySize);

                    if ((creature[c].inventory[item].itemID != 0) && (creature[c].inventory[item].itemCount != 0))
                        break;
                }
            }
            else
                item = max;

            if ((creature[c].inventory[item].itemID == 0) || (creature[c].inventory[item].itemCount == 0))
            {
                nw_SendDisplayMessage(i, kStealthFailed);
                chance = tb_Rnd(1, 100) + sk_GetSkillLevel(player[i].skill[kStealth].level); // chance of being caught

                if (creature[c].playerIndex != 0)
                    if (chance < (creature[c].intelligence + creature[c].intelligenceOffset))
                        nw_SendDisplayMessage(creature[c].playerIndex, kSomeoneTryingToSteal);

                return;
            }

            if (sk_GetSkillLevel(player[i].skill[kStealth].level) < 100)
                if (creature[c].playerIndex != 0)
                    for (j = 1; j < 13; j++)
                        if (player[creature[c].playerIndex].arm[j] == item)
                        {
                            nw_SendDisplayMessage(i, kStealthFailed);
                            chance = tb_Rnd(1, 100) + sk_GetSkillLevel(player[i].skill[kStealth].level); // chance of being caught

                            if (creature[c].playerIndex != 0)
                                if (chance < (creature[c].intelligence + creature[c].intelligenceOffset))
                                    nw_SendDisplayMessage(creature[c].playerIndex, kSomeoneTryingToSteal);

                            return;
                        }

            if (itemList[creature[c].inventory[item].itemID].blessed)
            {
                nw_SendDisplayMessage(i, kStealthFailed);
                chance = tb_Rnd(1, 100) + sk_GetSkillLevel(player[i].skill[kStealth].level); // chance of being caught

                if (creature[c].playerIndex != 0)
                    if (chance < (creature[c].intelligence + creature[c].intelligenceOffset))
                        nw_SendDisplayMessage(creature[c].playerIndex, kSomeoneTryingToSteal);

                return;
            }

            // ----- can't steal meat from animal, wool from sheep, logs from reaper, etc -----
            if (itemList[creature[c].inventory[item].itemID].itemType == kRawMeatType)
            {
                nw_SendDisplayMessage(i, kStealthFailed);
                chance = tb_Rnd(1, 100) + sk_GetSkillLevel(player[i].skill[kStealth].level); // chance of being caught

                if (creature[c].playerIndex != 0)
                    if (chance < (creature[c].intelligence + creature[c].intelligenceOffset))
                        nw_SendDisplayMessage(creature[c].playerIndex, kSomeoneTryingToSteal);

                return;
            }

            if ((creature[c].inventory[item].itemID == kLog) && (creature[c].id == kBracken))
            {
                nw_SendDisplayMessage(i, kStealthFailed);
                chance = tb_Rnd(1, 100) + sk_GetSkillLevel(player[i].skill[kStealth].level); // chance of being caught

                if (creature[c].playerIndex != 0)
                    if (chance < (creature[c].intelligence + creature[c].intelligenceOffset))
                        nw_SendDisplayMessage(creature[c].playerIndex, kSomeoneTryingToSteal);

                return;
            }

            // --------------------------------------------------------------------------------

            if (in_CanGroup(creature[c].inventory[item].itemID))
                count = 1;
            else
                count = creature[c].inventory[item].itemCount;

            added = in_AddtoInventory(player[i].creatureIndex, creature[c].inventory[item].itemID, count);

            if (added > 0)
            {
                player[i].thiefUntil = TickCount() + (kThiefTime * 3600);
                nw_SendInventoryAdd(i, creature[c].inventory[item].itemID, added, kStoleItem, 0); // server
                in_RemoveFromInventorySlot(c, item, added);

                if (creature[c].playerIndex != 0)
                {
                    nw_SendToClientDropFromInventorySlot(creature[c].playerIndex, kNoMessage, item, added, 0);

                    chance = tb_Rnd(1, 100) + sk_GetSkillLevel(player[i].skill[kStealth].level); // chance of being caught

                    if (creature[c].playerIndex != 0)
                        if (chance < (creature[c].intelligence + creature[c].intelligenceOffset))
                            nw_SendDisplayMessage(creature[c].playerIndex, kCatchThief);
                }
            }
            else
                nw_SendDisplayMessage(i, kYourPackFull);
        }

        // -------------------- anti macroing code -----------------
        for (j = 0; j < kMaxMacroTrace; j++)
            if (player[i].thieveryTarget[j] == c)
                return;

        found = false;

        for (j = 0; j < kMaxMacroTrace; j++)
            if (player[i].thieveryTarget[j] == 0)
            {
                player[i].thieveryTarget[j] = c;
                found = true;
                break;
            }

        if (found == false)
        {
            for (j = 1; j < kMaxMacroTrace; j++)
                player[i].thieveryTarget[j - 1] = player[i].thieveryTarget[j];

            player[i].thieveryTarget[kMaxMacroTrace - 1] = c;
        }

        // ----------------------------------------------------------

        sk_RaiseSkill(i, kStealth, 1, false);
    }
    else
    {
        nw_SendDisplayMessage(i, kStealthFailed);
        chance = tb_Rnd(1, 100) + sk_GetSkillLevel(player[i].skill[kStealth].level); // chance of being caught

        if (creature[c].playerIndex != 0)
            if (chance < (creature[c].intelligence + creature[c].intelligenceOffset))
                nw_SendDisplayMessage(creature[c].playerIndex, kSomeoneTryingToSteal);
    }
}

// ----------------------------------------------------------------- //
void sk_IncreaseSkill(int i, int skill)
// ----------------------------------------------------------------- //

{
}

// ----------------------------------------------------------------- //
void sk_CalculateDamage(int what, int cc, int ct)
// ----------------------------------------------------------------- //

{
    TBoolean retailiate;
    float damage, resist, bonus, j;
    int i;
    int currentTime = TickCount();
    TBoolean usingRing = false;
    float creatureresistance;
    float damage1;
    float damage2;
    int blaze1;
    int blaze2;
    float blaze3;
    int successChance = -1;
    char skillStr[kStringLength], temp[kStringLength];

    // Get the success chance
    if (creature[cc].playerIndex == 0)
    {
        // Loop over the spells
        for (i = 0; i < kMaxCreatureSpells; i++)
        {
            if (creatureInfo[creature[cc].id].spellList[i][0] == what)
            {
                successChance = creatureInfo[creature[cc].id].spellList[i][1];
                if (successChance <= 0)
                {
                    successChance = 1;
                }
            }
        }
    }

    if (creature[cc].playerIndex != 0)
    {

        if (player[creature[cc].playerIndex].arm[kRightFinger] != 0 && itemList[creature[cc].inventory[player[creature[cc].playerIndex].arm[kRightFinger]].itemID].spell == what)
            usingRing = true;

        if (!usingRing)
            if (player[creature[cc].playerIndex].arm[kLeftFinger] && itemList[creature[cc].inventory[player[creature[cc].playerIndex].arm[kLeftFinger]].itemID].spell == what)
                usingRing = true;
    }

    damage = bonus = resist = 0;

    //-- get magic bonus -------------------------------------------------------------

    bonus = 1.0;

    if (creature[cc].playerIndex != 0)
    {
        if (itemList[creature[cc].inventory[player[creature[cc].playerIndex].arm[kHead]].itemID].itemType == kWizardHatType)
            bonus = bonus + 0.15;
    }
    else
    {
        // for (j=1;j<creature[cc].level;j++)
        // bonus = bonus + 0.05;

        bonus = 1 + creatureInfo[creature[cc].id].mageryLevel * 0.05; //
    }

    if (usingRing)
        bonus = 1.65;

    if (creature[cc].godMode)
        bonus = 5;

    //-- get magic resistance -------------------------------------------------------------

    if (creature[ct].npcIndex != 0)
        resist = 0.39; // JS bourrin

    // Dave npc RM
    /*if (creature[ct].npcIndex==1)
        resist=0.5;
    if (creature[ct].npcIndex==2)
        resist=0.5;
    if (creature[ct].npcIndex==3)
        resist=0.5;
    if (creature[ct].npcIndex==4)
        resist=0.4;
    if (creature[ct].npcIndex==5)
        resist=0.4;
    if (creature[ct].npcIndex==6)
        resist=0.2;
    */
    else if (creature[ct].playerIndex != 0)
        resist = sk_GetMagicResistance(creature[ct].playerIndex);
    else
    {
        resist = creatureInfo[creature[ct].id].magicResist;
        for (j = 1; j < (creatureInfo[creature[ct].id].creatureLevel - creature[ct].level) + 1; j++)
            resist = resist * 0.9;
    }

    // Fireball spell
    if (what == kFireballSpell)
    {
        // THE CASTER IS A PLAYER
        if (creature[cc].playerIndex != 0)
        {
            if (player[creature[cc].playerIndex].god)
            {
                damage = 1000;
                resist = 1;
            }
            else
            {
                creatureresistance = creatureInfo[creature[ct].id].magicResist * 100;
                blaze1 = sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryWizard].level);
                blaze2 = creature[ct].hitPoints;
                // blaze3=(blaze1);
                damage1 = ((blaze1 * blaze2) / 100);

                if (creatureresistance < 5)
                {
                    damage1 = (damage1 * ((creatureresistance * 10.5) / 100));
                }
                else
                {
                    damage1 = (damage1 * ((creatureresistance * 9) / 100));
                }

                if (damage1 > ((blaze1 * blaze2) / 100))
                {
                    damage1 = ((blaze1 * blaze2) / 100);
                }
                if (creatureresistance == 0)
                {
                    damage1 = 1;
                }

                if (creatureInfo[creature[ct].id].maxHitPoints > 475)
                {
                    damage1 = (damage1 * (1 - ((creature[ct].level * 1.2) / 100)));
                }

                damage2 = tb_Rnd(50, 60) + (blaze1 * 3);
                damage2 = damage2 * bonus;
                damage2 = damage2 * resist;

                if (creature[ct].magicDamageReduction < 1.0)
                {
                    damage2 = tb_Round((float)damage2 * creature[ct].magicDamageReduction);
                }

                if (damage1 > damage2)
                {
                    damage = damage1;
                }

                if (damage2 > damage1)
                {
                    damage = damage2;
                }

                if (creature[ct].attackTarget == 0)
                {
                    damage = damage2;
                }
            }
        }

        // THE CASTER IS A CREATURE
        else
        {
            damage = tb_Rnd(35, 58) + creatureInfo[creature[cc].id].mageryLevel * 2; // Dave tweak 04-24-2012  damage=tb_Rnd(35,50)

            damage = damage * bonus;

            damage = damage * resist;

            if (creature[ct].magicDamageReduction < 1.0)
            {
                damage = tb_Round((float)damage * creature[ct].magicDamageReduction);
            }
        }

        if (usingRing)
        {
            damage = tb_Rnd(35, 58) + 20; // Dave tweak 04-24-2012  damage=tb_Rnd(35,50)+20

            damage = damage * bonus;

            damage = damage * resist;

            if (creature[ct].magicDamageReduction < 1.0)
            {
                damage = tb_Round((float)damage * creature[ct].magicDamageReduction);
            }
        }

        if (damage > 0)
        {
            if (damage > creature[ct].hitPoints)
            {
                damage = creature[ct].hitPoints;
            }

            creature[ct].hitPoints = creature[ct].hitPoints - damage;

            if (creature[ct].hitPoints == 0)
            {
                cr_setDieTime(ct, (currentTime + 120));

                if (creature[ct].godMode == false && creature[ct].noDeath == false)
                    tx_CreatureTalkText(cc, ct, kKillingTalk);
            }
            else
                tx_CreatureTalkText(cc, ct, kAttackingTalk);

            // Grant success if the target is a player
            if (creature[ct].playerIndex != 0)
            {
                player[creature[ct].playerIndex].sendStatsRefresh = true;
                sk_ResistingSpells(cc, creature[ct].playerIndex, successChance);
            }
        }
    }
    else if (what == kMagicMissileSpell)
    {
        if (creature[cc].playerIndex != 0)
        {
            if (player[creature[cc].playerIndex].god)
            {
                damage = 1000;
                resist = 1;
            }
            else
                damage = tb_Rnd(3, 4) + (sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryWizard].level) / 2);
        }
        else
            damage = tb_Rnd(3, 4) + creatureInfo[creature[cc].id].mageryLevel / 2;

        if (usingRing)
            damage = tb_Rnd(3, 4) + 10;

        damage = damage * bonus;

        damage = damage * resist;

        if (creature[ct].magicDamageReduction < 1.0)
            damage = tb_Round((float)damage * creature[ct].magicDamageReduction);

        if (damage > 0)
        {
            if (damage > creature[ct].hitPoints)
                damage = creature[ct].hitPoints;

            creature[ct].hitPoints = creature[ct].hitPoints - damage;

            if (creature[ct].hitPoints == 0)
            {
                cr_setDieTime(ct, (currentTime + 120));

                if (creature[ct].godMode == false && creature[ct].noDeath == false)
                    tx_CreatureTalkText(cc, ct, kKillingTalk);
            }
            else
                tx_CreatureTalkText(cc, ct, kAttackingTalk);

            if (creature[ct].playerIndex != 0)
            {
                player[creature[ct].playerIndex].sendStatsRefresh = true;
                sk_ResistingSpells(cc, creature[ct].playerIndex, successChance);
            }
        }
    }

    // Dark magic missile
    else if (what == kDarkMagicMissileSpell)
    {
        if (creature[cc].playerIndex != 0)
        {
            // This is a creature-only spell, not balanced for players
            damage = tb_Rnd(6, 8) + (sk_GetSkillLevel(player[creature[cc].playerIndex].skill[kMageryWizard].level) / 2);
        }
        else
        {
            damage = tb_Rnd(8, 12);
            damage = damage * bonus * resist;

            if (creature[ct].magicDamageReduction < 1.0)
            {
                damage = tb_Round((float)damage * creature[ct].magicDamageReduction);
            }

            if (damage > creature[ct].hitPoints)
            {
                damage = creature[ct].hitPoints;
            }

            creature[ct].hitPoints -= damage;

            if (creature[ct].hitPoints == 0)
            {
                cr_setDieTime(ct, (currentTime + 120));

                if (creature[ct].godMode == false && creature[ct].noDeath == false)
                {
                    tx_CreatureTalkText(cc, ct, kKillingTalk);
                }
            }
            else if (damage > 0)
            {
                tx_CreatureTalkText(cc, ct, kAttackingTalk);
            }

            if (creature[ct].playerIndex != 0)
            {
                // Apply darkness effect
                if (tb_Rnd(1, 100) <= 45 && creature[ct].hitPoints > 0)
                {
                    creature[ct].darkness = currentTime + 60 * 60 * 2;
                    nw_SendDarkness(ct, true);
                }

                player[creature[ct].playerIndex].sendStatsRefresh = true;
                sk_ResistingSpells(cc, creature[ct].playerIndex, successChance);
            }
        }
    }

    retailiate = false;

    if (creature[ct].attackTarget == 0) // if no current target then automatically retaliate
        retailiate = true;
    else if (creature[ct].playerIndex == 0)
        if (cr_DistanceBetween(ct, creature[ct].attackTarget) > creatureInfo[creature[ct].id].attackRange)
            retailiate = true;

    if (cc == ct)
        retailiate = false;

    if (creature[ct].playerIndex != 0)
        retailiate = false;

    if (retailiate)
    {
        if (pl_IsThief(ct))
        {
            if (!((creature[cc].row > 2075) && (creature[cc].row < 2310) && (creature[cc].col > 1749) && (creature[cc].col < 2001)))
            {
                creature[ct].attackTarget = cc;
                creature[ct].nextAttackTime = currentTime;
            }
        }
        else
        {
            creature[ct].attackTarget = cc;
            creature[ct].nextAttackTime = currentTime;
        }
    }

    if (creature[ct].playerIndex != 0)
        sk_DamageMagicRobe(creature[ct].playerIndex);
}

#endif

#ifdef __cplusplus
}
#endif
