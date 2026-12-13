#ifndef _GLOBALS
#define _GLOBALS

#ifdef __cplusplus
extern "C" {
#endif

extern void sh_EndSession(void);

//********************************************************************************/
//* VERSIONS
//********************************************************************************/
#include "OberinVersion.h"
#include "BuildCompatibility.h"

//********************************************************************************/
//* BUILD DEFINES
//********************************************************************************/
// #define _SERVER
// #define  _SERVERONLY
// #define  _TESTSERVER
// #define  _USEAPPLETALK
// #define _DEBUGGING
#define _USEIP
// #define  _LEVEL2DEBUGGING
// #define  _FUNCTIONTRACEDEBUGGING
#define _DONTATTACKGMS
#define _DEVSERVER

//********************************************************************************/
//* PLAYER CLASS DEFINES
//********************************************************************************/
#define kClericTarget 1
#define kDruidTarget 2
#define kFighterTarget 3
#define kRangerTarget 4
#define kRogueTarget 5
#define kWizardTarget 6
#define kHumanTarget 7
#define kPetTarget 8
#define kMorphedTarget 9

//********************************************************************************/
//* WINDOW DEFINES
//********************************************************************************/
#define kMaxWindows 21
#define kMapWindow 1
#define kInventoryWindow 2
#define kPackContentsWindow 3
#define kShopContentsWindow 4
#define kSellListWindow 5
#define kIDWindow 6
#define kSkillsWindow 7
#define kStatsWindow 8
#define kChatWindow 9
#define kCharacterWindow 10
#define kMakeWindow 11
#define kChessWindow 12
#define kBankWindow 13
#define kPartyWindow 14
#define kQuestWindow 15
#define kPetsWindow 16
#define kAboutWindow 17
#define kCalendarWindow 18
#define kTradeWindow 19
#define kTileInfoWindow 20

//********************************************************************************/
//* MISC DEFINES & MAX DEFINES
//********************************************************************************/
#define kStringLength 128
#define kMaxChatSlots 200 // Dave 100
#define kMaxMacroTrace 3
#define kClientType 0         // >0 can always log on
#define kMaxPlayers 200       // array range 1..500
#define kLogOnLimit 100       // only allow this number of regular players on ... save one spot for client type >0
#define kMaxCreatureEffects 3 // Dave 11-23-2012   kMaxCreatureEffects 3
#define kMaxLocalFX 25
#define kDataSize 10000
#define kMaxIcons 2600 // Dave 1200
#define kStatMax 225
#define kWeightLimit 18 // * strength for max carry weight
#define kThiefTime 15   // can attack thief for x minutes after item stolen
#define kStayInWorldTime 1
#define kPlayerSaveTime 10
#define kMaxPath 25
#define kMaxTrail 20
#define kMaxPets 7
#define kMaxMacros 100

//********************************************************************************/
//* MESSAGE TYPES
//********************************************************************************/
#define kChatMessage 0
#define kPlayerMessage 1
#define kSystemMessage 2

//********************************************************************************/
//* PLAYER ACTIONS
//********************************************************************************/
#define kDropping 1
#define kGiving 2
#define kTaking 3
#define kBuying 4
#define kSelling 5
#define kDepositing 6
#define kWithdrawing 7
#define kLocate 8
#define kTrading 9

//********************************************************************************/
//* DRUID PET COMMANDS
//********************************************************************************/
#define kHeel 1
#define kStay 2
#define kGuard 3
#define kAttack 4
#define kFree 5
#define kMove 6
#define kSpeak 7

//********************************************************************************/
//* SPECIAL EFFECTS
//********************************************************************************/
#define kMaxFX 2500 // Dave 1500

#define kTempleFire 90   // add new effects to parse okay check or they won't work
#define kLightEllipse 91 // 93
#define kLightExplosion 92
#define kLightRing 93
#define kLightningBoltX 94
#define kLightningBoltReverse 95
#define kFireField 96
#define kSmallFire 97
#define kLightningBolt 98
#define kSparkle 99
#define kWaterFountain 100
#define kFireballX 101
// #define  kExplosion2             102

//--------------------102-110 RESTRICTED for fireball travel use---------------------//

#define kFireballX2 111
#define kFireblastX 112
#define kMMX 113

//--------------------114-122 RESTRICTED for magic missile travel use----------------//

#define kMMX2 123
#define kFireblast3X 124
#define kFireblast4X 125
#define kFireblast5X 126
#define kMassHealX 127
#define kBuffStrX 128
#define kBuffAgiX 129
#define kBuffMindX 130
#define kBuffMRX 131
#define kBuffRDX 132
#define kResX 133
#define kExplosionX 134
#define kDomeX 135
#define kDome2X 136
#define kCreatureSummonX 137
#define kFBFieldX 138
#define kSpatSwordX 139
#define kBrackenRootX 140
#define kParaFX 141
#define kSparkle2 142
#define kSparkle3 143
#define kSparkle4 144
#define kHealFountain 145
#define kSteamFX 146

// Boble special effect additions: update 46
#define kLightningFling 147
#define kLightningFlingReverse 148
#define kLightningField 149
#define kGreenLightning 150
#define kGreenLightningReverse 151

// Dark magic missile
#define kDMMX 152
#define kDMMX2 162
// End of dark missile

#define kCastleFountainFX 2500
#define kFireTestFX 2501
#define kTempleFire1FX 2502
#define kTempleFire2FX 2503
#define kTempleFire3FX 2504
#define kTempleFire4FX 2505
#define kTempleFire5FX 2506
#define kTempleFire6FX 2507
#define kTempleFire7FX 2508
#define kTempleFire8FX 2509
#define kTempleFire9FX 2510
#define kTempleFire10FX 2511
#define kTempleFire11FX 2512
#define kTempleFire12FX 2513
#define kTempleFire13FX 2514
#define kTempleFire14FX 2515

//********************************************************************************/
//* MAP DEFINITIONS & MAP MAX STUFF
//********************************************************************************/
#define kMapWidth 3000
#define kMapHeight 3000
#define kMaxItems 7000     // Dave 5000
#define kMaxRareItems 2000 // Dave 200
#define kMaxScreenElements 252
#define kMaxSparkles 25
#define kMaxContainerTypes 450 // Dave 150
#define kMaxTracksTypes 70
#define kMaxTracked 20

//********************************************************************************/
//* BUTTONS
//********************************************************************************/
#define kCharacterButton 0
#define kInventoryButton 1
#define kSkillsButton 2
#define kPickUpButton 3
#define kBankButton 4
#define kBuyButton 5
#define kSellButton 6
#define kWarButton 7
#define kIDButton 8 // remember to increase button array
#define kLogOffButton 9
#define kActionButton 10

#define kActiveButton 0
#define kPressedButton 1
#define kDimButton 2

//********************************************************************************/
//* COLOURS
//********************************************************************************/
#define kNoCreatureColor 0
#define kRedDragonColor 1
#define kWaterElementalColor 2
#define kIceDragonColor 3
#define kPoisonElementalColor 4
#define kBrownWolfColor 5
#define kBlackWolfColor 6
#define kFireElementalColor 7
#define kForestDragonColor 8
#define kBlackDragonColor 9
#define kSandSpiderColor 10
#define kAbyssDragonColor 11
#define kCreatureColorBlue 12
#define kStormElementalColor 13
#define kZephyrColor 14
#define kAncientBrackenColor 15
#define kSylphColor 16
#define kIndigoEggColor 17
#define kAmberFossilColor 18
#define kSylphCorpseColor 19

//********************************************************************************/
//* PLAYER SKILLS
//********************************************************************************/
#define kMaxSkills 33
#define kSkillCap 700
#define kMaxSkillLevel 1000000000

#define kAlchemyCleric 0
#define kAlchemyDruid 1
#define kAnatomy 2
#define kArchery 3
#define kBlacksmithing 4
#define kCooking 5
#define kDetectingHidden 6
#define kEnchanting 7
#define kFishing 8
#define kHealing 9
#define kHiding 10
#define kLockpicking 11
#define kLumberjacking 12
#define kMageryCleric 13
#define kMageryDruid 14
#define kMageryWizard 15
#define kMeditation 16
#define kMelee 17
#define kMining 18
#define kParrying 19
#define kPoisoning 20
#define kRemoveTrap 21
#define kResistingMagic 22
#define kSpecialFighter 23
#define kSpecialRanger 24
#define kSpecialRogue 25
#define kStealth 26
#define kTailoringLeatherworking 27
#define kTaming 28
#define kTinkering 29
#define kTracking 30
#define kWoodworking 31
#define kWrestling 32
// #define  kPoleFightingSkill          33

//********************************************************************************/
//* WEAPON TYPES
//********************************************************************************/
#define kMaceFighting 1
#define kSwordsmanship 2
#define kDaggers 3
#define kPoleFighting 4
#define kArcheryFighting 5

//********************************************************************************/
//* SPECIAL ATTACK TYPES
//********************************************************************************/
#define kSpatDirectDamage 1
#define kSpatAttackSpeed 2
#define kSpatDamageAbsorb 3

//********************************************************************************/
//* ALIGNMENT
//********************************************************************************/
#define kEvil 0
#define kGood 1
#define kNeutral 2

//********************************************************************************/
//* TARGETS
//********************************************************************************/
#define kTargetPlayArea 1
#define kTargetInventoryArea 2

#define kRemoveCurseTarget 214
#define kIPTarget 215
#define kPitTarget 216
#define kGainTarget 217
#define kNoGainTarget 218
#define kResetTarget 219
#define kKickTarget 220
#define kJailTarget 221
#define kBanTarget 222
#define kAKATarget 223
#define kBanishTarget 224
#define kResTarget 225
#define kHomeTarget 226
#define kActivateTarget 227
#define kResurrectTarget 228
#define kFullHealTarget 229
#define kFullDetoxifyTarget 230
#define kClumsySpellTarget 231
#define kAgilitySpellTarget 232
#define kWeakenSpellTarget 233
#define kStrengthSpellTarget 234
#define kSimpleMindSpellTarget 235
#define kElevateMindTarget 236
#define kMagicReflectionTarget 237
#define kDisorientationTarget 238
#define kReflectiveArmorTarget 239
#define kDrainManaTarget 240
#define kTeleportTarget 241
#define kParalyzeTarget 242
#define kNightVisionTarget 243
#define kInvisibilityTarget 244
#define kExplosionTarget 245
#define kGreaterDetoxifyTarget 246
#define kLesserDetoxifyTarget 247
#define kPoisonTarget 248
#define kGreaterHealTarget 249
#define kTameTarget 250
#define kIDTarget 251
#define kFireFieldTarget 252
#define kLesserHealTarget 253
#define kLightningBoltTarget 254
#define kAttackTarget 255
#define kMuteTarget 256
#define kUnmuteTarget 257
#define kKillTarget 258
#define kClassTarget 259
#define kMakeEvilTarget 260
#define kMakeGoodTarget 261
#define kMsayTarget 262
#define kSkillsTarget 263
#define kNPCITarget 264
#define kFireballTarget 265
#define kMagicMissileTarget 266
#define kFireblastTarget 267
#define kFireblast3Target 268
#define kFireblast4Target 269
#define kFireblast5Target 270
#define kOpportunityTarget 271
#define kDressupTarget 272
#define kDumpInvTarget 273
#define kDumpBankTarget 274
#define kSummonTarget 275
#define kMakeNeutralTarget 275
#define kSkinToneTarget 276
#define kCreatureInfoTarget 277
#define kSmiteTarget 278

#define kPacifyTarget 279

#define kMaxActions 300

#define kNoTarget 1000
#define kCreatureTarget 1001
#define kInventoryTarget 1002
#define kGiveTarget 1003

//********************************************************************************/
//* MESSAGES
//********************************************************************************/
#define kNoLumberHarvest 1
#define kHidingFailed 2
#define kYouAreHidden 3
#define kVeryWeak 4
#define kWeak 5
#define kAverageStrength 6
#define kStrong 7
#define kVeryStrong 8
#define kExtremelyStrong 9
#define kAnatomyFailed 10
#define kAnimalLoreFailed 11
#define kLooksAggressive 12
#define kEvaluatingIntelligenceFailed 13
#define kVeryStupid 14
#define kStupid 15
#define kAverageIntelligence 16
#define kIntelligent 17
#define kVeryIntelligent 18
#define kExtremelyIntelligent 19
#define kNoFishCaught 20
#define kStillHungry 21
#define kLessHungry 22
#define kFeelingFull 23
#define kVeryFull 24
#define kCantEatMore 25
#define kVeryPoorCondition 26
#define kPoorCondition 27
#define kFairCondition 28
#define kGoodCondition 29
#define kVeryGoodCondition 30
#define kLikeNewCondition 31
#define kMagicLoreFailed 32
#define kConcentrationDisturbed 33
#define kApplyingBandages 34
#define kBeingBandaged 35
#define kHealingFailed 36
#define kYouHaveBeenPoisoned 37
#define kNoOreHarvest 38
#define kHisPackFull 39
#define kCantDropHere 40
#define kNotEnoughGold 41
#define kCantBankHere 42
#define kFailedToMake 43
#define kSuccessfulMake 44
#define kYourPackFull 45
#define kCatchThief 46
#define kStealthFailed 47
#define kSpellFizzles 48
#define kNotEnoughReagents 49
#define kAlreadyTame 50
#define kTamingFailed 51
#define kHiddenRevealed 52
#define kHiddenFailed 53
#define kCantSeeTarget 54
#define kCantGiveToGhost 55
#define kYouAreParalyzed 56
#define kYouArePoisoned 57
#define kYouAreDisoriented 58
#define kVeryHappy 59
#define kSomewhatHappy 60
#define kSomwhatUnhappy 61
#define kVeryUnhappy 62
#define kContainerLocked 63
#define kBeastHasBeenTamed 64
#define kOrdinaryItem 65
#define kNoContainer 66
#define kCantPickMagicLock 67
#define kNotLocked 68
#define kContainerUnlocked 69
#define kLockpickingFailed 70
#define kNoContainerToDisarm 71
#define kCantDisarmMagicTrap 72
#define kNotTrappeed 73
#define kContainerDisarmed 74
#define kRemoveTrapFailed 75
#define kMagicLoreSuccess 76
#define kCantAttackInTown 77
#define kCreatureTooFarAway 78
#define kPersonCantCarryThatMuch 79
#define kSomeoneTryingToSteal 80
#define kHungry 81
#define kCantCastInTown 82
#define kLooksNonAggressive 83
#define kCantAttackCreature 85
#define kNoMoreFerrite 86
#define kNoMoreLogs 87
#define kGMOnline 88
#define kNoGMOnline 89
#define kPlayerNotOnline 90
#define kQuestFinished 91
#define kTooManyCreatures 92
#define kNoManaForSpell 93
#define kNoManaForPotion 94
#define kNoOwner 95
#define kEnterPVP 96
#define kExitPVP 97
#define kEnterBadlands 98
#define kExitBadlands 99
#define kBeware 100
#define kYouHaveBeenCursed 101
#define kLeavingStealth 102
#define kBackstabDone0 103
#define kBackstabbed 104
#define kBackstabFailed 105
#define kEnteringStealth 106
#define kCriticalDone 107
#define kHitMissed 108
#define kTrackingFailed 109
#define kPetStarving 110
#define kPetDies 111
#define kCurseRemoved 112
#define kNoManaForEnchant 113
#define kNotEnoughStaminaMsg 114
#define kRewardPackFull 115
#define kDefenseBegin 116
#define kDefenseEnd 117
#define kExhausted 118
#define kVialOfAcidMsg 119
#define kKnockback 120
#define kBackstabDone1 121
#define kBackstabDone2 122
#define kTaunt 123
#define kEscapeMove 124
#define kAimedShot 125
#define kGrapplingShot 126
#define kBoomingBlow 127
#define kRangerSwiftness 128
#define kQuickDrawMsg 129
#define kNoQuickDrawMsg 130
#define kMustBeBehindTarget 131
#define kMustBeStealthed 132
#define kYouRolled 133
#define kShockYouAreDisoriented 134
#define kPoisonSelfCraft 135
#define kDodgedAttack 136
#define kYouAreFestering 137
#define kYouAreEntangled 138
#define kYouHaveBeenSilenced 139
#define kYouAreSilenced 140
#define kYouAreSharing 141
#define kYouAreNotSharing 142
#define kYouAreRetaliating 143
#define kYouAreNotRetaliating 144
#define kYouCanBeOrbed 145
#define kYouCannotBeOrbed 146
#define kYouFlippedACoin 147

//********************************************************************************/
//* Oberin Prefs
//********************************************************************************/
#define PrefsName "Oberin Prefs (cb)"
#define Creator 'bCVI'
#define FileType 'obDC'
#define kScreenDepth 16
#define kMaskDepth 1

#ifdef __cplusplus
}
#endif

#endif
