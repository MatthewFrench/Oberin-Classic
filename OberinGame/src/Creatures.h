#ifndef _CREATURES
#define _CREATURES

#include "Keys.h"
#include "Remap.h"
#include "Inventory.h"
#include "CreatureTriggers.h"

//-----------------------------------------------
#define kMaxBloodStains 2000
#define kBloodStart 1
#define kBloodEnd 12

#define kMaxCreatures 50000 // 30000
#define kMaxSpawnSpots 20
#define kMaxCreatureSpells 20

#define kMaxTalkScripts 50
#define kMaxWeaponModifiers 50 // Dave 11-24-2012 20

#define kEnglish 1

#define kMaxSpawnRegions 6000

#define kMaxLadders 2000

#define kSpawnInterval 5

#define kLizardStrongHoldRegion 1
#define kDungeonRegion 2
#define kCemetaryRegion 3
#define kSewerRegion 4
#define kMeadowRegion 5
#define kIceDungeonRegion 6
#define kCaveRegion 7
#define kCarthCemeteryRegion 8
#define kCarthRegion 9
#define kFireDungeonRegion 10
#define kCarthCemetaryRegion 11

#define kNullDomain 0
#define kLand 1
#define kWater 2
#define kAir 3

#define kAnyTerrain 1
#define kGrass 2
#define kDesert 3
#define kSnowTerrain 4

#define kHuman 1
#define kNPCHuman 2
#define kNPCHumanFemale 99
#define kGaper 3
#define kAirElemental 4
#define kSeaTurtle 5
#define kSkeleton 6
#define kSludgeBeast 7
#define kHellHound 8
#define kGreyWolf 9
#define kRedDragon 10
#define kIceDragon 11
#define kBracken 12
#define kSheep 13
#define kGiantScorpion 14
#define kHarpie 15
#define kBoneMage 16
#define kWaterElemental 17
#define kPoisonElemental 18
#define kBrownWolf 19
#define kBlackWolf 20
#define kFireElemental 21
#define kGiantRat 22
#define kLizardMan 23
#define kForestDragon 24
#define kGiantBat 25
#define kGiantSpider 26
#define kFrostSpider 27
#define kLavaSpider 28
#define kGiantSnail 29
#define kGiantAnt 30
#define kTroll 31
#define kGiant 32
#define kCentaur 33
#define kSeaSerpent 34
#define kZombie 35
#define kRustBeast 36
#define kBrigandShelter1 37
#define kBrigandShelter2 38
#define kBrigandShelter3 39
#define kBlackDragon 40
#define kSandSpider 41
#define kHillGiant 42
#define kFrostGiant 43
#define kBrownDog 44
#define kBlackDog 45
#define kGreyDog 46
#define kForestTroll 47
#define kPoisonBeast 48
#define kAbyssDragon 49
#define kQueenAnt 50
#define kGiantSnake 51
#define kWorkerAnt 52
#define kWarriorAnt 53
#define kForagerAnt 54
#define kElderCentaur 55
#define kBlinkHound 56
#define kGooey 57
#define kRedDraco 58
#define kIceDraco 59
#define kForestDraco 60
#define kBlackDraco 61
#define kTusker 62
#define kForestDragonAncient 63
#define kIceDragonAncient 64
#define kRedDragonAncient 65
#define kBlackDragonAncient 66
#define kLich 67
#define kDwarf 68
#define kLion 69
#define kStoneGolem 70
#define kIceGolem 71
#define kMagmaGolem 72
#define kEarthElemental 73
#define kPixie 74
#define kSandGolem 75
#define kSandDragon 76
#define kSandDraco 77
#define kPhaseSerpent 78
#define kBlackBear 79
#define kBrownBear 80
#define kShark 81
#define kLizardShaman 82
#define kHellMage 83
#define kWraith 84
#define kSkeletonArcher 85
#define kBlackCat 86
#define kGreyCat 87
#define kBrownCat 88
#define kSpiritAnimalPanda 89
#define kCalicoCat 91
#define kStormElemental 92
#define kZephyr 93
#define kNightHarpie 94
#define kAncientBracken 95
#define kSylph 96

#define kMaxCreatureTypes 200

// Use skills for creatures
#define kCreatureSkillKnockback 1
#define kCreatureSkillPull 2
#define kCreatureSkillDoubleAttack 3
#define kCreatureSkillDisorientBlow 4
#define kCreatureSKillDisorientBlast 5

// Skin tones
#define kSkinToneWhite 1
#define kSkinToneMhara 2
#define kSkinToneBrown 3
#define kSkinToneDarkBrown 4
#define kSkinToneGrey 5
#define kSkinToneLimit 6

#ifdef __cplusplus
extern "C" {
#endif

//-----------------------------------------------

typedef struct CreatureSuccessPerPlayer
{
    char playerName[kStringLength];
    int playerIndex;
    int totalAmountOfSuccesses;
    unsigned long lastSuccessGainTimestamp;
    int successesPerSkill[kMaxSkills];
} CreatureSuccessPerPlayer;

typedef struct CreatureSuccessesPerPlayerArray
{
    CreatureSuccessPerPlayer *array;
    size_t used;
    size_t size;
} CreatureSuccessesPerPlayerArray;

typedef struct creatureType
{
    UInt16 id;
    UInt16 row; // saved
    UInt16 col; // saved
    UInt16 playerIndex;
    UInt16 npcIndex;
    UInt16 skinTone;
    TBoolean hiding; //
    unsigned long nextMoveTime;
    unsigned long dieTime;
    UInt8 moveDirection;
    UInt8 facing;
    UInt8 strength; // saved
    UInt8 intelligence; // saved
    UInt8 dexterity; // saved
    short strengthOffset;
    short intelligenceOffset;
    short dexterityOffset;
    unsigned long strengthTime;
    unsigned long intelligenceTime;
    unsigned long dexterityTime;
    unsigned long lifespan;
    unsigned long calmUntil;
    unsigned long outOfStable;
    UInt16 attackCounter;
    UInt8 attackTargets[kMaxMacroTrace][2];
    float hitPoints; // saved
    UInt8 magicPoints; // saved
    UInt8 stamina; // saved
    int specialAttackType;
    int specialAttackArg1;
    int specialAttackArg2;
    UInt8 armorRating;
    UInt8 alignment;
    UInt16 hunger; // saved
    TBoolean hungerfeedback;
    unsigned long timeStamp;
    UInt8 strikePose;
    unsigned long nextStrikeTime;
    UInt8 numberOfStrikes;
    UInt32 attackTarget;
    unsigned long nextAttackTime;
    unsigned long nextMagicAttackTime;
    TBoolean missedLastHit; // 0.1.4
    inventoryType inventory[kMaxInventorySize]; // saved
    // TBoolean             checkForUnwantedItems;
    UInt16 fx[kMaxCreatureEffects];
    UInt32 fxTarget[kMaxCreatureEffects];
    UInt16 fxTargetRow[kMaxCreatureEffects];
    UInt16 fxTargetCol[kMaxCreatureEffects];
    unsigned long fxKillTime[kMaxCreatureEffects];
    UInt16 soundFX;
    unsigned long soundFXTime;
    unsigned long soundID;
    UInt16 finalStrikeSound;
    TBoolean activeFX;
    UInt16 trackRow;
    UInt16 trackCol;
    TBoolean tracking;
    UInt16 nextTrackRow;
    UInt16 nextTrackCol;
    UInt32 possibleTarget;
    UInt32 master;
    UInt8 command;
    UInt8 poison;
    UInt8 fester;
    unsigned long nextStatTime;
    unsigned long paralyzed;
    unsigned long entangled;
    unsigned long silenced;
    unsigned long disorientation;
    unsigned long darkness;
    UInt8 reflectDamage;
    TBoolean magicReflection;
    UInt8 beingAttacked;
    UInt16 pathRow[kMaxPath];
    UInt16 pathCol[kMaxPath];
    UInt8 pathPtr;
    UInt8 range;
    UInt16 startRow;
    UInt16 startCol;
    TBoolean respawn;
    unsigned long respawnTime;
    unsigned long taunted;
    TBoolean cornered;
    TBoolean wounded;
    UInt16 home;
    UInt8 skipSpell;
    UInt8 level;
    UInt32 petExp; // Experience points for pets
    TBoolean godMode; // godmode (unkillable, huge damage, huge regen, etc)
    unsigned long regeneratingTime;
    UInt8 regeneratingPower;
    short goodTarget;
    char talk[kStringLength];
    unsigned long talkWhen;
    unsigned long talkTime;
    unsigned long talkID;
    UInt8 previousSituation;
    TBoolean mute;
    TBoolean noDrop; // Don't drop inventory if hit by guard
    TBoolean autoLock; // Body auto locked on death
    unsigned long opportunityTime;
    TBoolean noDeath; // No death
    float damageReduc;
    float magicDamageReduction;
    float magicResist; // Dave add 11-30-2010
    creatureTriggerProps triggers[kMaxCreatureSpells];
    int currentTrigger;
    CreatureSuccessesPerPlayerArray creatureSuccessesPerPlayerArray;
} creatureType;

typedef struct creatureTalk
{
    UInt8 state;
    UInt8 language;
    UInt8 target;
    char say[kStringLength];
} creatureTalkType;

typedef struct spawnRegionType
{
    UInt8 creatureID;
    TRect theRegion;
    int currentPopulation;
    int maxPopulation;
    int range;
} spawnRegionType;

typedef struct ladderType
{
    UInt16 sRow;
    UInt16 sCol;
    UInt16 dRow;
    UInt16 dCol;
} latterType;

typedef struct latterNumType
{
    UInt16 number;
} latterNumType;

typedef struct creatureControls
{
    UInt8 bmp;
    UInt16 speed;
    UInt8 domain;
    UInt8 terrain;
    TBoolean mobile;
    UInt16 maxHitPoints;
    UInt16 maxStrength;
    UInt16 maxIntelligence;
    UInt16 maxDexterity;
    UInt16 maxMagicPoints;
    UInt16 maxStaminaPoints;
    UInt8 alignment;
    TBoolean directionalGraphics;
    TBoolean pauseGraphics;
    int graphicsIndex;
    UInt16 minGold;
    UInt16 maxGold;
    UInt8 corpseID;
    TBoolean seekGold;
    TBoolean seekMagic;
    TBoolean bleeds;
    TBoolean seekWeapons;
    float magicResist; // put in carbon
    UInt8 tamingLevel;
    UInt16 inventoryItem[kMaxInventorySize];
    UInt8 inventoryMinCount[kMaxInventorySize];
    UInt8 inventoryMaxCount[kMaxInventorySize];
    UInt8 lockStrength;
    int population;
    UInt16 randomSound; // 1..254
    UInt16 attackSound;
    UInt8 attackRange;
    UInt16 attackDamageMin;
    UInt16 attackDamageMax;
    UInt16 petBaseCriticalChance;
    UInt16 armorRating;
    UInt16 physicalAttackSpeed;
    UInt16 magicalAttackSpeed;
    UInt16 poisonous;
    UInt16 causeFestering;
    UInt16 maximumAmountOfSuccess;
    UInt8 curse;
    TBoolean immuneToPoison;
    TBoolean immuneToFestering;
    TBoolean meatEater;
    TBoolean vegEater;
    TBoolean frost;
    TBoolean fire;
    UInt8 undead;
    UInt16 color;
    TBoolean metal;
    TBoolean blunt;
    creatureTalkType talkScript[kMaxTalkScripts];
    int weaponID[kMaxWeaponModifiers];
    float weaponModifier[kMaxWeaponModifiers];
    int creatureLevel;
    int size;
    int trackingLevel;
    UInt16 mageryLevel; // Spellpower
    UInt8 attackType;
    int spellList[kMaxCreatureSpells][3];
    int skillList[kMaxCreatureSpells][3];
    creatureTriggerType triggers[kMaxCreatureSpells];
    UInt8 useSkills;
    UInt8 selfhealChance;
    UInt16 selfhealTrigger;
    UInt8 selfDetoxifyChance;
    UInt8 keepDistance;
    TBoolean highMorale;
} creatureControls;

typedef struct bloodStainType
{
    UInt8 id;
    UInt16 row;
    UInt16 col;
    unsigned long expireTime;
} bloodStainType;

//-----------------------------------------------
extern creatureType creature[kMaxCreatures];
extern creatureControls creatureInfo[kMaxCreatureTypes];

extern UInt8 bloodStainMap[kMapWidth][kMapHeight];
extern bloodStainType bloodStain[kMaxBloodStains];

//--------------------------------------------------------------

void cr_InitialiseCreature(int type, char *name, UInt8 bmp, UInt16 color, TBoolean directional, int graphicsIndex, UInt16 randomSound, UInt16 attackSound);
void cr_InitCreatures(void);
void cr_CreatureControls(void);
int cr_SpawnCreature(UInt16 id, UInt16 row, UInt16 col);
void cr_SpawnNPC(UInt16 row, UInt16 col, UInt16 torso, UInt16 legs);
void cr_MoveCreatures(void);
void cr_ClearCreatureRecord(int i);
TBoolean cr_InDomain(int i, int row, int col);
void cr_Dead(int c);
int cr_DistanceBetween(int c1, int c2);
void cr_GetNearestFreeLocation(int i, UInt16 *row, UInt16 *col, char callingFunction[kStringLength]);
void cr_AddToCreatureControlInventory(int creature, int item, int min, int max);
void cr_EmptySpotNear(int i, UInt16 *row, UInt16 *col, TBoolean includeOrigin);
void cr_SteppedOnLatter(int i, UInt16 *row, UInt16 *col);
int cr_DistanceFrom(int c, int row, int col);
TBoolean cr_ObstacleBetween(int Ax, int Ay, int Bx, int By, int domain);
TBoolean cr_ViewBlocked(int Ax, int Ay, int Bx, int By);
int cr_TamedCreatureBetween(int Ax, int Ay, int Bx, int By);
void cr_CheckCreaturePopulation(void);
TBoolean cr_CreatureWantsItem(int c, int item);
void cr_setDieTime(int c, unsigned long theTime);
void cr_CreatePath(int c, int Ax, int Ay, int Bx, int By);
TBoolean cr_LowMorale(int c);
void cr_ClearAttackTarget(int i);
void cr_GetTrackingMove(int i, int *row, int *col);
TBoolean cr_Attack(int c1, int c2);
int cr_AttackRange(int c);
void cr_MagicAttack(unsigned long currentTime, int self, int target);
void cr_CreatePath2(int x0, int y0, int x1, int y1);
TBoolean cr_BuildAttackPath(int s, int d, int *stepX, int *stepY);
void cr_MoveCreatures2(void);
TBoolean cr_ObstacleBetween2(int creatureId, int x0, int y0, int x1, int y1, int domain, int *d, int c1, int c2, TBoolean fire);
void cr_CheckForPetGuarding(int c2, int c1);
TBoolean cr_BuildPathTo(int s, int drow, int dcol, int *stepX, int *stepY);
void cr_GetSpotFarthestAway(int c1, int c2, int *fleeRow, int *fleeCol);
void cr_CheckForGuardingPets(int c2, int c1);
TBoolean cr_RustDamage(int c, int item);
TBoolean cr_BothInPVPZone(int c1, int c2);
TBoolean cr_InPVPZone(int c);
TBoolean cr_SuccessFreeZone(int c);
TBoolean cr_InTown(int c);
void cr_AddSound(int c, int theSound);
TBoolean cr_AdjacentSpotInDomain(int row, int col, int domain);
void cr_GetCreatureRetreat(int c, int *fleeRow, int *fleeCol);
int cr_MinimumDistanceToHuman(int r, int c);
int cr_RealDistanceFrom(int c, int row, int col);
TBoolean cr_AdjacentSpotHasHuman(int row, int col);
void cr_GetSpotAwayFromHuman(int c, int *stepX, int *stepY);
TBoolean cr_AdjacentSpotHasNPCHuman(int row, int col);
TBoolean cr_NearPlayer(int c);
void cr_ReloadCreatures(void);
void cr_ClearBloodStainRecord(int i);
void cr_DropBloodStain(int theCreatureID, int row, int col);
void cr_ClearBloodStain(int i);
void cr_CreatureMoveTo(int i, UInt16 row, UInt16 col);
void cr_SpeakSpell(int i, int t, int spell);
int cr_SpecialAttack(int c1, int c2, int param);
void cr_ClearSpat(int c, TBoolean send);
TBoolean cr_CastCreatureSpell(int c1, int c2);
int cr_UseCreatureSkill(int c1, int c2, float damage, float resist);
int cr_CreatureExecuteSkill(int c1, int c2, float damage, float resist, int skill);
TBoolean cr_ImmuneToFF(int type);
float cr_CalculateArmorResist(int c1, int c2);
void cr_DumpCreatureInfo(int i, int c);
float cr_RingOfStrengthEffect(float damage, int creatureIndex);
void cr_RingOfMeditationEffect(int creatureIndex);

#ifdef _SERVER
    // Allocate memory and initialise the arrays
    void cr_InitializeCreatureSuccessesArray(int creatureIndex);

    // Free the memory (usually after a creature's death)
    void cr_FreeCreatureSuccessesArray(int creatureIndex);

    // Clean up the creature's array based on the timestamp inside each array item
    void cr_CleanCreatureSuccessesArray(int creatureIndex);

    // Functions for adding and dividing successes
    void cr_AddSuccessToCreatureSuccessArray(int creatureIndex, int playerIndex, int amountOfSuccesses, int skill);
    void cr_DivideSuccessesFromSuccessArray(int creatureIndex);
    void cr_InsertItemIntoCreatureSuccessesArray(int creatureIndex, CreatureSuccessPerPlayer item);

    // Create a log file for the creature's saved successes
    void cr_PrintCreatureSuccessesArray(int creatureIndex);
    TBoolean cr_VerifyCreatureIndex(int creatureIndex);
#endif

//--------------------------------------------------------------

#ifdef __cplusplus
}
#endif

#endif