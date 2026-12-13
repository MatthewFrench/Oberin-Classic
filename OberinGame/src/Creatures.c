#include "Toolbox.h"
#include "Globals.h"
#include "Common.h"
#include "Creatures.h"
#include "CreatureTimers.h"
#include "Items.h"
#include "Npc.h"
#include "Players.h"
#include "FileIO.h"
#include "FX.h"
#include "Graphics.h"
#include "Skills.h"
#include "Resource.h"
#include "GameText.h"
#include "Async Sound.h"
#include "GroundEffects.h"
#include <stdio.h>
// #include <math.h>

#ifdef __cplusplus
extern "C" {
#endif

#define kMaxAttackPath 100

#ifdef _SERVER
UInt16 creatureMap[kMapWidth][kMapHeight];
creatureType creature[kMaxCreatures];
UInt16 creatureSpawnPtr;
UInt8 bloodStainMap[kMapWidth][kMapHeight];
bloodStainType bloodStain[kMaxBloodStains];
#endif

// UInt8                    chatLookUpTable         [kMaxCreatures];
char chatString[kMaxChatSlots][kStringLength]; // saved
UInt16 chatCreatureID[kMaxChatSlots];          // saved

creatureControls creatureInfo[kMaxCreatureTypes];
latterType ladderJump[kMaxLadders];
latterNumType ladderNum[kMapWidth][kMapHeight];
long nextSpawnTime;
long currentCreatures;
int lastSpawnID;
int lastDungeonSpawnID;
int lastIceDungeonSpawnID;
int lastFireDungeonSpawnID;
int lastRegion = -1;
int pathRow;
int pathCol;
spawnRegionType spawnRegion[kMaxSpawnRegions];
// int                  pathPtr;

extern UInt16 map[kMapWidth][kMapHeight];
extern TBoolean elevated[kMaxIcons]; // specifies whether object is elevated above ground. ex: tree
extern TBoolean obstacle[kMaxIcons]; // specifies whether object is elevated above ground. ex: tree
extern TBoolean canWalkOn[kMaxIcons];
extern TBoolean canFlyOver[kMaxIcons];
extern TBoolean canSwimIn[kMaxIcons];
extern TBoolean doorway[kMaxIcons];
extern TBoolean sign[kMaxIcons];
extern npcType npc[kMaxNPCs];

extern int currentNumberOfContainers;
extern TBoolean gmProp[kMaxContainerTypes];
extern unsigned long soundMessageID;
extern UInt32 chatMessageID;

extern UInt8 currentCycle;
extern TBoolean fullMoon;
extern TBoolean threequartermoon;
extern TBoolean halfmoon;
extern TBoolean quartermoon;

extern char containerGift[kMaxContainers][48]; //[15];
extern char containerName[kMaxContainers][48];

extern UInt16 mapToScreenRow[kMaxScreenElements];
extern UInt16 mapToScreenCol[kMaxScreenElements];
extern int monsterList[kMaxScreenElements];

//-----------------------------------------------
// CLIENT FUNCTIONS <--- This is a lie.
//-----------------------------------------------
#ifdef _SERVER
// ----------------------------------------------------------------- //
void cr_AddSound(int c, int theSound) //[32])
// ----------------------------------------------------------------- //

{
    
    if ((c < 0) || (c >= kMaxCreatures))
        return;
    
    if (creature[c].id == 0)
        return;
    
    creature[c].soundFX = theSound;
    
    creature[c].soundFXTime = TickCount();
    
    creature[c].soundID = soundMessageID;
    
    soundMessageID++;
}
#endif
// ----------------------------------------------------------------- //
void cr_AddToCreatureControlInventory(int creature, int item, int min, int max)
// ----------------------------------------------------------------- //

{
#ifdef _SERVER
    int i;
    
    if ((creature < 0) || (creature >= kMaxCreatures)) // beta debug
        fi_WriteToErrorLog("Out of Range - cr_AddToCreatureControlInventory");
    
    for (i = 1; i < kMaxInventorySize; i++)
        if (creatureInfo[creature].inventoryItem[i] == 0)
        {
            creatureInfo[creature].inventoryItem[i] = item;
            creatureInfo[creature].inventoryMinCount[i] = min;
            creatureInfo[creature].inventoryMaxCount[i] = max;
            return;
        }
    
#endif
}

#ifdef _SERVER
// ----------------------------------------------------------------- //
TBoolean cr_NearPlayer(int c)
// ----------------------------------------------------------------- //

{
    int i;
    int j;
    
    for (i = creature[c].row - 15; i < creature[c].row + 15; i++)
        for (j = creature[c].col - 15; j < creature[c].col + 15; j++)
            if (creatureMap[i][j] != 0)
                if (creature[creatureMap[i][j]].playerIndex != 0)
                    return (true);
    
    return (false);
}

#endif

#ifdef _SERVER
// ----------------------------------------------------------------- //
void cr_CheckCreaturePopulation(void)
// ----------------------------------------------------------------- //
{
    // int                          i;
    int j;
    // int             k;
    int row;
    int col;
    int fails = 0;
    // int             pop;
    // int             rare;
    // int             x;
    // int             y;
    int c;
    // TBoolean        usingSpawnSpot;
    // int             range;
    // int             region;
    // int                          rr;
    // int                          cc;
    TBoolean doSpawn;
    int cpt, cpt2;
    int maxpop;
    char temp[kStringLength], text[kStringLength];
    
    if (TickCount() < nextSpawnTime)
        return;
    
    /* #ifdef _FUNCTIONTRACEDEBUGGING
     fi_WriteToErrorLog("cr_CheckCreaturePopulation Entry");
     #endif*/
    cpt2 = 2;
    
    if (currentCycle == kBleedingMoon && fullMoon)
        cpt2++;
    
    if (currentCycle == kBleedingMoon && threequartermoon)
    {
        if (tb_Rnd(1, 4) != 4)
            cpt2++;
    }
    
    if (currentCycle == kBleedingMoon && halfmoon)
    {
        if (tb_Rnd(1, 2) == 1)
            cpt2++;
    }
    
    if (currentCycle == kBleedingMoon && quartermoon)
    {
        if (tb_Rnd(1, 4) == 1)
            cpt2++;
    }
    
    if (dayNight == 2)
        cpt2++;
    
    for (j = 1; j < kMaxSpawnRegions; j++)
        for (cpt = 0; cpt < cpt2; cpt++)
        {
            maxpop = spawnRegion[j].maxPopulation;
            
            if (currentCycle == kBleedingMoon && fullMoon)
                maxpop += 3;
            
            if (currentCycle == kBleedingMoon && threequartermoon)
                maxpop += tb_Rnd(1, 3);
            
            if (currentCycle == kBleedingMoon && halfmoon)
                maxpop += tb_Rnd(1, 2);
            
            if (currentCycle == kBleedingMoon && quartermoon)
                maxpop += 1;
            
            if (spawnRegion[j].creatureID > 0)
                if (spawnRegion[j].currentPopulation < maxpop)
                {
                    row = tb_Rnd(spawnRegion[j].theRegion.left, spawnRegion[j].theRegion.right);
                    col = tb_Rnd(spawnRegion[j].theRegion.top, spawnRegion[j].theRegion.bottom);
                    doSpawn = false;
                    
                    if (creatureInfo[spawnRegion[j].creatureID].domain == kLand)
                    {
                        if (canWalkOn[map[row][col]])
                        {
                            doSpawn = true;
                        }
                    }
                    else if (creatureInfo[spawnRegion[j].creatureID].domain == kAir)
                    {
                        if (canFlyOver[map[row][col]])
                        {
                            doSpawn = true;
                        }
                    }
                    else if (creatureInfo[spawnRegion[j].creatureID].domain == kWater)
                    {
                        if (canSwimIn[map[row][col]])
                        {
                            doSpawn = true;
                        }
                    }
                    
                    if (doSpawn)
                    {
                        c = cr_SpawnCreature(spawnRegion[j].creatureID, row, col);
                        
                        if (c > 0)
                        {
                            creature[c].startRow = row;
                            creature[c].startCol = col;
                            creature[c].range = 5; // gs bug range;
                            creature[c].home = (UInt16)j;
                            spawnRegion[j].currentPopulation++;
                        }
                    }
                }
        }
    
    nextSpawnTime = TickCount() + (3600 * kSpawnInterval);
    
    if (currentCycle == kBleedingMoon && fullMoon) // Full Bleeding moon - faster spawns
        nextSpawnTime -= 3600;
    
    if (currentCycle == kBleedingMoon && threequartermoon) // Three quarter Bleeding moon - faster spawns
        nextSpawnTime -= 2700;
    
    if (currentCycle == kBleedingMoon && halfmoon) // Half Bleeding moon - faster spawns
        nextSpawnTime -= 1800;
    
    if (currentCycle == kBleedingMoon && quartermoon) // Quarter Bleeding moon - faster spawns
        nextSpawnTime -= 900;
    
    // 04/07/07 random pop time
    nextSpawnTime += -1800 + tb_Rnd(0, 3600);
    
    // #ifdef _FUNCTIONTRACEDEBUGGING
    // fi_WriteToErrorLog("cr_CheckCreaturePopulation Exit");
    // #endif
}

#endif

//********************************************************************************/
//* CREATURE CONTROLS
//********************************************************************************/
void cr_CreatureControls(void)
{
    // Initialise properties
    int i;
    int j;
    int totalPopulation = 0;
    
    // Loop over all the creatures to set the base values
    for (i = 0; i < kMaxCreatureTypes; i++)
    {
        // Initialise properties
        creatureInfo[i].speed = 0;
        creatureInfo[i].domain = 0;
        creatureInfo[i].terrain = 0;
        creatureInfo[i].mobile = true;
        creatureInfo[i].poisonous = 0;
        creatureInfo[i].causeFestering = 0;
        creatureInfo[i].curse = 0;
        creatureInfo[i].alignment = kNeutral;
        creatureInfo[i].maxHitPoints = 0;
        creatureInfo[i].maxStrength = 0;
        creatureInfo[i].maxIntelligence = 0;
        creatureInfo[i].maxDexterity = 0;
        creatureInfo[i].maxMagicPoints = 0;
        creatureInfo[i].highMorale = false;
        creatureInfo[i].maxStaminaPoints = 0;
        creatureInfo[i].directionalGraphics = false;
        creatureInfo[i].pauseGraphics = false;
        creatureInfo[i].graphicsIndex = 0;
        creatureInfo[i].minGold = 0;
        creatureInfo[i].maxGold = 0;
        creatureInfo[i].corpseID = 1;
        creatureInfo[i].seekGold = false;
        creatureInfo[i].seekMagic = false;
        creatureInfo[i].bleeds = true;
        creatureInfo[i].seekWeapons = false;
        creatureInfo[i].magicResist = 1.0;
        creatureInfo[i].tamingLevel = 101;
        creatureInfo[i].population = 0;
        creatureInfo[i].randomSound = 0;
        creatureInfo[i].attackSound = 0;
        creatureInfo[i].attackRange = 1;
        creatureInfo[i].attackDamageMin = 0;
        creatureInfo[i].attackDamageMax = 0;
        creatureInfo[i].petBaseCriticalChance = 0;
        creatureInfo[i].armorRating = 0;
        creatureInfo[i].immuneToPoison = false;
        creatureInfo[i].immuneToFestering = false;
        creatureInfo[i].meatEater = false;
        creatureInfo[i].vegEater = false;
        creatureInfo[i].undead = false;
        creatureInfo[i].metal = false;
        creatureInfo[i].blunt = 0;
        creatureInfo[i].color = kNoCreatureColor;
        creatureInfo[i].lockStrength = 0;
        creatureInfo[i].bmp = 0;
        creatureInfo[i].frost = false;
        creatureInfo[i].fire = false;
        creatureInfo[i].creatureLevel = 0;
        creatureInfo[i].size = 0;
        creatureInfo[i].trackingLevel = 0;
        creatureInfo[i].mageryLevel = 0;
        creatureInfo[i].attackType = 1;
        creatureInfo[i].selfhealChance = 0;
        creatureInfo[i].selfDetoxifyChance = 0;
        creatureInfo[i].selfhealTrigger = 0;
        creatureInfo[i].keepDistance = 0;
        creatureInfo[i].physicalAttackSpeed = 0;
        creatureInfo[i].magicalAttackSpeed = 0;
        
        // Initialise skills
        creatureInfo[i].useSkills = 0;
        for (j = 0; j < kMaxCreatureSpells; j++)
        {
            creatureInfo[i].skillList[j][0] = 0;
            creatureInfo[i].skillList[j][1] = 0;
            creatureInfo[i].skillList[j][2] = 0;
        }
        
        // Initialise spells
        for (j = 0; j < kMaxCreatureSpells; j++)
        {
            creatureInfo[i].spellList[j][0] = 0;
            creatureInfo[i].spellList[j][1] = 0;
            creatureInfo[i].spellList[j][2] = 0;
        }
        
        // Initialise talk scripts
        for (j = 0; j < kMaxTalkScripts; j++)
        {
            creatureInfo[i].talkScript[j].state = 0;
            creatureInfo[i].talkScript[j].language = 0;
            creatureInfo[i].talkScript[j].target = 0;
            strcpy(creatureInfo[i].talkScript[j].say, "");
        }
        
        // Initialise inventory
        for (j = 1; j < kMaxInventorySize; j++)
        {
            creatureInfo[i].inventoryItem[j] = 0;
            creatureInfo[i].inventoryMinCount[j] = 0;
            creatureInfo[i].inventoryMaxCount[j] = 0;
        }
        
        // Initialise weapon modifiers
        for (j = 0; j < kMaxWeaponModifiers; j++)
        {
            creatureInfo[i].weaponID[j] = 0;
            creatureInfo[i].weaponModifier[j] = 1.0;
        }
        
        // Initialise creature triggers
        crt_InitialiseCreatureInfoTriggers(i);
    }
    
    // Keep render metadata initialization in a shared include list so harness
    // and production startup cannot drift on bmp/color/graphicsIndex defaults.
#define CR_RENDER_DEFAULT(type, name, bmp, color, directional, graphicsIndex, randomSound, attackSound) \
    cr_InitialiseCreature(type, name, bmp, color, directional, graphicsIndex, randomSound, attackSound)
#include "CreatureRenderDefaultsTable.inc"
#undef CR_RENDER_DEFAULT
    
#ifdef _SERVER
    fi_GetCreatureSpawns();
    
    // fi_WriteToCSLog("----------------Initial populating--------------\n");
    
    for (i = 0; i < 1; i++) // populate the world with bad guys
        // for (i=0;i<50;i++)  // populate the world with bad guys
    {
        nextSpawnTime = 0;
        cr_CheckCreaturePopulation();
    }
    
#endif
}

//********************************************************************************/
//* Initialise a creature by reading in the settings file on the server
//********************************************************************************/
void cr_InitialiseCreature(
                           int type,
                           char *name,
                           UInt8 bmp,
                           UInt16 color,
                           TBoolean directional,
                           int graphicsIndex,
                           UInt16 randomSound,
                           UInt16 attackSound)
{
    // Initialise properties
#ifdef _SERVER
    char path[128];
    TBoolean blunt;
#endif
    
#ifdef _SERVER
    strcpy(path, APP_PATH);
#ifdef __MWERKS__
    strcat(path, ":Creature Settings:");
#else
    strcat(path, "Creature Settings/");
#endif
    strcat(path, name);
#endif
    
    // Hard coded properties
    creatureInfo[type].bmp = bmp;
    creatureInfo[type].terrain = kAnyTerrain;
    // maxMagicPoints
    // maxStaminaPoints
    creatureInfo[type].directionalGraphics = directional;
    creatureInfo[type].graphicsIndex = graphicsIndex;
    creatureInfo[type].population = 0;
    creatureInfo[type].randomSound = randomSound;
    creatureInfo[type].attackSound = attackSound;
    creatureInfo[type].color = color;
    
    // Creature settings files are server-authored. Client builds keep the
    // compile-time defaults from cr_CreatureControls to avoid reading server data.
#ifdef _SERVER
    // Read the default properties
    creatureInfo[type].speed = fi_GetData(path, (char *)"SPEED=", 0);
    creatureInfo[type].domain = fi_GetData(path, (char *)"DOMAIN=", kLand);
    creatureInfo[type].mobile = fi_GetBoolean(path, (char *)"MOBILE=", true);
    creatureInfo[type].maxHitPoints = fi_GetData(path, (char *)"HIT_POINTS=", 0);
    creatureInfo[type].maxStrength = fi_GetData(path, (char *)"STRENGTH=", 0);
    creatureInfo[type].maxIntelligence = fi_GetData(path, (char *)"INTELLIGENCE=", 0);
    creatureInfo[type].maxDexterity = fi_GetData(path, (char *)"DEXTERITY=", 0);
    creatureInfo[type].alignment = fi_GetData(path, (char *)"ALIGNMENT=", kEvil);
    creatureInfo[type].maximumAmountOfSuccess = fi_GetData(path, (char *)"MAX_AMOUNT_OF_SUCCESS=", 40);
    
    creatureInfo[type].minGold = fi_GetData(path, (char *)"MIN_GOLD=", 0);
    creatureInfo[type].maxGold = fi_GetData(path, (char *)"MAX_GOLD=", 0);
    creatureInfo[type].seekGold = fi_GetBoolean(path, (char *)"SEEK_GOLD=", false);
    creatureInfo[type].seekMagic = fi_GetBoolean(path, (char *)"SEEK_MAGIC=", false);
    creatureInfo[type].seekWeapons = fi_GetBoolean(path, (char *)"SEEK_WEAPONS=", false);
    
    creatureInfo[type].bleeds = fi_GetBoolean(path, (char *)"BLEEDS=", true);
    creatureInfo[type].corpseID = fi_GetData(path, (char *)"CORPSE_ID=", 1);
    creatureInfo[type].lockStrength = fi_GetData(path, (char *)"LOCK=", 0);
    
    creatureInfo[type].attackDamageMin = fi_GetData(path, (char *)"MIN_DAMAGE=", 0);
    creatureInfo[type].attackDamageMax = fi_GetData(path, (char *)"MAX_DAMAGE=", 0);
    creatureInfo[type].petBaseCriticalChance = fi_GetData(path, (char *)"PET_BASE_CRIT_CHANCE=", 0);
    creatureInfo[type].attackRange = fi_GetData(path, (char *)"ATTACK_RANGE=", 0);
    
    creatureInfo[type].armorRating = fi_GetData(path, (char *)"ARMOR_RATING=", 0);
    creatureInfo[type].magicResist = (float)fi_GetData(path, (char *)"MAGIC_RESIST=", 80) / 100.0;
    
    creatureInfo[type].poisonous = fi_GetData(path, (char *)"POISONOUS=", 0);
    creatureInfo[type].causeFestering = fi_GetData(path, (char *)"CAUSE_FESTERING=", 0);
    creatureInfo[type].curse = fi_GetData(path, (char *)"CURSE=", 0);
    creatureInfo[type].immuneToPoison = fi_GetBoolean(path, (char *)"POISON_IMMUNITY=", false);
    creatureInfo[type].immuneToFestering = fi_GetBoolean(path, (char *)"FESTERING_IMMUNITY=", false);
    
    creatureInfo[type].meatEater = fi_GetBoolean(path, (char *)"MEAT_EATER=", false);
    creatureInfo[type].vegEater = fi_GetBoolean(path, (char *)"VEG_EATER=", false);
    
    creatureInfo[type].highMorale = fi_GetBoolean(path, (char *)"HIGH_MORALE=", false);
    
    creatureInfo[type].fire = fi_GetBoolean(path, (char *)"FIRE=", false);
    
    creatureInfo[type].undead = fi_GetBoolean(path, (char *)"UNDEAD=", false);
    
    creatureInfo[type].metal = fi_GetBoolean(path, (char *)"METAL=", false);
    
    creatureInfo[type].tamingLevel = fi_GetData(path, (char *)"TAMING_LEVEL=", 0);
    creatureInfo[type].size = fi_GetData(path, (char *)"SIZE=", 0);
    creatureInfo[type].creatureLevel = fi_GetData(path, (char *)"LEVEL=", 0);
    creatureInfo[type].trackingLevel = fi_GetData(path, (char *)"TRACKING_LEVEL=", 101);
    creatureInfo[type].mageryLevel = fi_GetData(path, (char *)"MAGERY_LEVEL=", 0);
    
    creatureInfo[type].useSkills = fi_GetData(path, (char *)"USE_SKILLS=", 0);
    creatureInfo[type].selfhealChance = fi_GetData(path, (char *)"SELFHEAL_CHANCE=", 0);
    creatureInfo[type].selfDetoxifyChance = fi_GetData(path, (char *)"SELF_DETOXIFY_CHANCE=", 0);
    creatureInfo[type].selfhealTrigger = fi_GetData(path, (char *)"SELFHEAL_TRIGGER=", 0);
    creatureInfo[type].keepDistance = fi_GetData(path, (char *)"KEEP_DISTANCE=", 0);
    
    creatureInfo[type].magicalAttackSpeed = fi_GetData(path, (char *)"MAGICAL_ATTACK_SPEED=", 600);   // 10 seconds
    creatureInfo[type].physicalAttackSpeed = fi_GetData(path, (char *)"PHYSICAL_ATTACK_SPEED=", 200); // 3.33 seconds
    creatureInfo[type].attackType = fi_GetData(path, (char *)"ATTACK_TYPE=", 1);                      // 3.33 seconds
    
    // Get the blunt property
    blunt = fi_GetBoolean(path, (char *)"BLUNT=", false);
    if (blunt == true)
    {
        creatureInfo[type].blunt = kBluntAttackSnd;
    }
    else
    {
        creatureInfo[type].blunt = 0;
    }
    
    // Get lists
    fi_GetSpellList(path, type);
    fi_GetSkillList(path, type);
    fi_GetCreatureTalkScript(path, type);
    fi_GetCreatureInventory(path, type);
    fi_GetTriggerTypes(path, type);
#endif
}

//-----------------------------------------------
// SERVER FUNCTIONS
//-----------------------------------------------

#ifdef _SERVER

// ----------------------------------------------------------------- //
TBoolean cr_BothInPVPZone(int c1, int c2)
// ----------------------------------------------------------------- //

{
    if (cr_InPVPZone(c1) == true && cr_InPVPZone(c2) == true)
    {
        return true;
    }
    
    return false;
}

// ----------------------------------------------------------------- //
TBoolean cr_InPVPZone(int c)
// ----------------------------------------------------------------- //

{
    // New PvP Island
    if ((creature[c].row > 1427) && (creature[c].row < 1545))
        if ((creature[c].col > 1856) && (creature[c].col < 1986))
            return (true);
    
    return (false);
}

TBoolean cr_SuccessFreeZone(int c)
{
    // Mirith Jail
    if ((creature[c].row > 960) && (creature[c].row < 967))
        if ((creature[c].col > 647) && (creature[c].col < 659))
            return (true);
    
    // PvP gives no success either
    if (cr_InPVPZone(c))
    {
        return true;
    }
    
    return false;
}

// ----------------------------------------------------------------- //
TBoolean cr_InTown(int c)
// ----------------------------------------------------------------- //

{
    if ((pl_AuthorizedTo(c, kIsAnyGM)) || (pl_AuthorizedTo(c, kIsDeveloper)))
    {
        return (false);
    }
    
    if ((creature[c].row > 921) && (creature[c].row < 1022))
        if ((creature[c].col > 665) && (creature[c].col < 735))
            return (true); // Mirith
    
    if ((creature[c].row > 146) && (creature[c].row < 195))
        if ((creature[c].col > 1124) && (creature[c].col < 1189))
            return (true); // Andris 1
    
    if ((creature[c].row > 146) && (creature[c].row < 238))
        if ((creature[c].col > 1068) && (creature[c].col < 1125))
            return (true); // Andris 2
    
    if ((creature[c].row > 1619) && (creature[c].row < 1628))
        if ((creature[c].col > 1641) && (creature[c].col < 1647))
            return (true); // Marali 1
    
    if ((creature[c].row > 1602) && (creature[c].row < 1642))
        if ((creature[c].col > 1614) && (creature[c].col < 1641))
            return (true); // Marali 2
    
    if ((creature[c].row > 1602) && (creature[c].row < 1662))
        if ((creature[c].col > 1556) && (creature[c].col < 1614))
            return (true); // Marali 3
    
    if ((creature[c].row > 758) && (creature[c].row < 805))
        if ((creature[c].col > 1583) && (creature[c].col < 1650))
            return (true); // Lerilin
    
    // Dave add 02-20-2011
    if ((creature[c].row > 960) && (creature[c].row < 967))
        if ((creature[c].col > 647) && (creature[c].col < 659))
            return (true); // Mirith Jail
    
    if ((creature[c].row > 172) && (creature[c].row < 179))
        if ((creature[c].col > 1200) && (creature[c].col < 1210))
            return (true); // Andris Jail
    
    if ((creature[c].row > 1966) && (creature[c].row < 1973))
        if ((creature[c].col > 1927) && (creature[c].col < 1936))
            return (true); // GMRoom
    
    return (false);
}

// ----------------------------------------------------------------- //
void cr_SpeakSpell(int i, int t, int spell)
// ----------------------------------------------------------------- //
{
    char magicWords[kStringLength];
    char text[kStringLength];
    char temp[kStringLength];
    int j;
    int rowDelta;
    int colDelta;
    
    // --------------- face direction ---------------
    
    rowDelta = creature[t].row - creature[i].row;
    colDelta = creature[t].col - creature[i].col;
    
    if ((rowDelta <= -1) && (colDelta <= -1))
        creature[i].facing = 0;
    else if ((rowDelta <= -1) && (colDelta == 0))
        creature[i].facing = 1;
    else if ((rowDelta <= -1) && (colDelta >= 1))
        creature[i].facing = 2;
    else if ((rowDelta == 0) && (colDelta <= -1))
        creature[i].facing = 7;
    else if ((rowDelta == 0) && (colDelta >= 1))
        creature[i].facing = 3;
    else if ((rowDelta >= 1) && (colDelta <= -1))
        creature[i].facing = 6;
    else if ((rowDelta >= 1) && (colDelta == 0))
        creature[i].facing = 5;
    else if ((rowDelta >= 1) && (colDelta >= 1))
        creature[i].facing = 4;
    
    strcpy(magicWords, "* ");
    
    for (j = 0; j < 5; j++)
        if (itemList[spell].ingredientCount[j] > 0)
        {
            if (itemList[spell].ingredientID[j] == kGinseng)
                strcat(magicWords, "pur ");
            else if (itemList[spell].ingredientID[j] == kLotusFlower)
                strcat(magicWords, "clar ");
            else if (itemList[spell].ingredientID[j] == kMandrakeRoot)
                strcat(magicWords, "shel ");
            else if (itemList[spell].ingredientID[j] == kGarlic)
                strcat(magicWords, "rel ");
            else if (itemList[spell].ingredientID[j] == kVolcanicAsh)
                strcat(magicWords, "flas ");
            else if (itemList[spell].ingredientID[j] == kPoisonGland)
                strcat(magicWords, "pos ");
            else if (itemList[spell].ingredientID[j] == kElectricEel)
                strcat(magicWords, "bol ");
            else if (itemList[spell].ingredientID[j] == kAmber)
                strcat(magicWords, "ber ");
            else if (itemList[spell].ingredientID[j] == kCoal)
                strcat(magicWords, "bur ");
            else if (itemList[spell].ingredientID[j] == kDragonTooth)
                strcat(magicWords, "des ");
        }
    
    strcat(magicWords, "*");
    
    creature[i].talkWhen = TickCount();
    creature[i].talkTime = TickCount();
    strcpy(creature[i].talk, magicWords);
    creature[i].talkID = chatMessageID;
    chatMessageID++;
}

// ----------------------------------------------------------------- //
void cr_SteppedOnLatter(int i, UInt16 *row, UInt16 *col)
// ----------------------------------------------------------------- //

{
    UInt16 trow = *row;
    UInt16 tcol = *col;
    int j;
    TBoolean jumpSpot;
    
    j = ladderNum[trow][tcol].number;
    
    if ((ladderJump[j].sRow == trow) && (ladderJump[j].sCol == tcol))
        
    {
        
        trow = ladderJump[j].dRow;
        tcol = ladderJump[j].dCol;
        
        if (ladderNum[trow][tcol].number >= 1) // stepped on latter
            jumpSpot = true;
        else
            jumpSpot = false;
        
        if ((jumpSpot == false) && (creatureMap[trow][tcol] == 0) && (cr_InDomain(i, trow, tcol)))
        {
            trow = trow;
            tcol = tcol;
        }
        else
        {
            cr_EmptySpotNear(i, &trow, &tcol, false);
        }
        
        creature[i].startRow = 0;
        
        creature[i].startCol = 0;
        creature[i].range = 0;
        
        if (creature[i].activeFX) // Clear FX
        {
            creature[i].activeFX = false;
            
            for (j = 0; j < kMaxCreatureEffects; j++)
                if (creature[i].fx[j] != 0)
                {
                    serverFX[RC(creature[i].fx[j], kMaxFX)] = 0;
                    creature[i].fx[j] = 0;
                    creature[i].fxKillTime[j] = 0;
                    creature[i].fxTarget[j] = 0;
                    creature[i].fxTargetRow[j] = 0;
                    creature[i].fxTargetCol[j] = 0;
                }
        }
        
        *row = trow;
        
        *col = tcol;
        
        if (pl_AuthorizedTo(i, kRegularPlayer))
            if (player[creature[i].playerIndex].stealth)
            {
                nw_SendDisplayMessage(creature[i].playerIndex, kLeavingStealth);
                player[creature[i].playerIndex].stealth = false;
                player[creature[i].playerIndex].stealthCool = TickCount() + 3 * 60;
            }
        
        return;
    }
    
    *row = trow;
    
    *col = tcol;
}

// ----------------------------------------------------------------- //
void cr_EmptySpotNear(int i, UInt16 *row, UInt16 *col, TBoolean includeOrigin)
// ----------------------------------------------------------------- //

{
    int r;
    int c;
    int tRow = *row;
    int tCol = *col;
    int minDist = 10000;
    int tempDist = 0;
    int minRow = 0;
    int minCol = 0;
    
    if ((tRow <= 0) || (tRow >= kMapWidth) || (tCol <= 0) || (tCol >= kMapHeight))
    {
        fi_WriteToErrorLog("Out of Range - cr_EmptySpotNear");
        *row = -1;
        *col = -1;
        return;
    }
    
    // if (includeOrigin)
    //{
    for (r = 5; r >= -5; r--)
        for (c = 5; c >= -5; c--)
            if (((tRow + r) >= 0) && ((tRow + r) < kMapWidth) && ((tCol + c) >= 0) && ((tCol + c) < kMapHeight))
                if (!(r == 0 && c == 0) || includeOrigin)
                    if (creatureMap[tRow + r][tCol + c] == 0)
                        if (cr_InDomain(i, tRow + r, tCol + c))
                            if (cr_ViewBlocked(tRow, tCol, tRow + r, tCol + c) == false)
                                if ((map[tRow + r][tCol + c] != 908) && (map[tRow + r][tCol + c] != 900) && (map[tRow + r][tCol + c] != 901) && (map[tRow + r][tCol + c] != 1009) && (map[tRow + r][tCol + c] != 1010))
                                {
                                    tempDist = fabs(r) + fabs(c);
                                    
                                    if (tempDist < minDist)
                                    {
                                        minDist = tempDist;
                                        minRow = tRow + r;
                                        minCol = tCol + c;
                                    }
                                }
    
    if (minDist < 10000)
    {
        *row = minRow;
        *col = minCol;
        return;
    }
    
    /*}
     else
     {
     for (r=5;r>=-5;r--)
     for (c=5;c>=-5;c--)
     if (((tRow+r)>=0) && ((tRow+r)<kMapWidth) && ((tCol+c)>=0) && ((tCol+c)<kMapHeight))
     
     if ((creatureMap[tRow+r][tCol+c]==0))
     if (cr_InDomain(i,tRow+r,tCol+c))
     if (cr_ViewBlocked(tRow, tCol, tRow+r, tCol+c)==false)
     if ((map[tRow+r][tCol+c]!=908) && (map[tRow+r][tCol+c]!=900) && (map[tRow+r][tCol+c]!=901) && (map[tRow+r][tCol+c]!=1009) && (map[tRow+r][tCol+c]!=1010))
     {
     tempDist=fabs(r)+fabs(c);
     if (tempDist<minDist)
     {
     minDist=tempDist;
     minRow=tRow+r;
     minCol=tCol+c;
     }
     }
     
     if (minDist<10000)
     {
     *row=minRow;
     *col=minCol;
     return;
     }
     }*/
    
    *row = 0; //-1;
    
    *col = 0; //-1;
}

// ----------------------------------------------------------------- //
void cr_GetNearestFreeLocation(int i, UInt16 *row, UInt16 *col, char callingFunction[kStringLength])
// ----------------------------------------------------------------- //

{
    int r;
    int c;
    int tRow = *row;
    int tCol = *col;
    int sRow = *row;
    int sCol = *col;
    int minDist = 10000;
    int tempDist = 0;
    int minRow = 0;
    int minCol = 0;
    int range = 2;
    int search;
    
    if ((sRow < 0) || (sRow >= kMapWidth) || (sCol < 0) || (sCol >= kMapHeight))
    {
        fi_WriteToErrorLog("Out of Range - cr_GetNearestFreeLocation");
        fi_WriteToErrorLog(callingFunction);
        *row = 0;
        *col = 0;
        return;
    }
    
    if (creatureMap[sRow][sCol] == i)
    {
        return;
    }
    
    if (((creatureMap[sRow][sCol] == 0) && (cr_InDomain(i, sRow, sCol))))
    {
        return;
    }
    
    if (creature[i].id == kHuman)
    {
        for (search = 0; search < 8; search++)
        {
            for (r = -range; r <= range; r++)
                for (c = -range; c <= range; c++)
                    if (((tRow + r) >= 0) && ((tRow + r) < kMapWidth) && ((tCol + c) >= 0) && ((tCol + c) < kMapHeight))
                    {
                        if (creatureMap[tRow + r][tCol + c] == 0)
                            if (cr_InDomain(i, tRow + r, tCol + c))
                            {
                                
                                tempDist = fabs(r) + fabs(c);
                                
                                if (tempDist == 1)
                                {
                                    *row = tRow + r;
                                    *col = tCol + c;
                                    return;
                                }
                                
                                if (tempDist < minDist)
                                {
                                    minDist = tempDist;
                                    minRow = tRow + r;
                                    minCol = tCol + c;
                                }
                            }
                    }
            
            if (minDist < 10000)
            {
                *row = minRow;
                *col = minCol;
                return;
            }
            
            range = range * 2;
        }
    }
    else
    {
        for (r = -5; r <= 5; r++)
        {
            for (c = -5; c <= 5; c++)
            {
                if (((tRow + r) >= 0) && ((tRow + r) < kMapWidth) && ((tCol + c) >= 0) && ((tCol + c) < kMapHeight))
                {
                    if (creatureMap[tRow + r][tCol + c] == 0)
                    {
                        if (cr_InDomain(i, tRow + r, tCol + c))
                        {
                            tempDist = fabs(r) + fabs(c);
                            
                            if (tempDist == 1)
                            {
                                *row = tRow + r;
                                *col = tCol + c;
                                return;
                            }
                            
                            if (tempDist < minDist)
                            {
                                minDist = tempDist;
                                minRow = tRow + r;
                                minCol = tCol + c;
                            }
                        }
                    }
                }
            }
        }
        
        if (minDist < 10000)
        {
            *row = minRow;
            *col = minCol;
            return;
        }
    }
    
    *row = minRow;
    *col = minCol;
}

// ----------------------------------------------------------------- //
int cr_SpawnCreature(UInt16 id, UInt16 row, UInt16 col)
// ----------------------------------------------------------------- //

{
    int i;
    int j;
    int cpt;
    UInt32 gold;
    int gold1;
    int gold2;
    UInt16 theRow;
    UInt16 theCol;
    // int               rare;
    unsigned long currentTime;
    
    // #ifdef _FUNCTIONTRACEDEBUGGING
    // fi_WriteToErrorLog("cr_SpawnCreature");
    // #endif
    
    if ((id < 0) || (id >= kMaxCreatureTypes)) // beta debug
    {
        fi_WriteToErrorLog("Out of Range - cr_SpawnCreature ID");
        return (-1);
    }
    
    if ((row < 0) || (row >= kMapWidth) || (col < 0) || (col >= kMapHeight))
    {
        fi_WriteToErrorLog("Out of Range - cr_SpawnCreature location");
        return (-1);
    }
    
    for (i = creatureSpawnPtr; i < kMaxCreatures; i++)
    {
        // if ((i<0) || (i>=kMaxCreatures))// beta debug
        // fi_WriteToErrorLog("Out of Range - cr_SpawnCreature 2");
        
        if (creature[i].id == 0)
        {
            theRow = row;
            theCol = col;
            
            creature[i].id = id;
            cr_GetNearestFreeLocation(i, &theRow, &theCol, (char *)"cr_SpawnCreature");
            
            if ((theRow == 0) && (theCol == 0))
            {
                creature[i].id = 0;
                return (-1);
            }
            
            currentTime = TickCount();
            
            creatureMap[theRow][theCol] = i;
            creature[i].id = id;
            creature[i].row = theRow;
            creature[i].col = theCol;
            creature[i].skinTone = kSkinToneWhite;
            creature[i].moveDirection = 4;
            creature[i].nextMoveTime = currentTime + creatureInfo[id].speed + tb_Rnd(0, 120);
            creature[i].dieTime = 0;
            creature[i].hiding = false;
            creature[i].npcIndex = 0;
            creature[i].playerIndex = 0;
            creature[i].timeStamp = currentTime;
            creature[i].strikePose = 0;
            creature[i].nextStrikeTime = 0;
            creature[i].numberOfStrikes = 0;
            creature[i].hitPoints = creatureInfo[id].maxHitPoints;
            creature[i].strength = creatureInfo[id].maxStrength;
            creature[i].intelligence = creatureInfo[id].maxIntelligence;
            creature[i].dexterity = creatureInfo[id].maxDexterity;
            creature[i].magicPoints = creatureInfo[id].maxMagicPoints;
            creature[i].alignment = creatureInfo[id].alignment;
            creature[i].strengthOffset = 0;
            creature[i].intelligenceOffset = 0;
            creature[i].dexterityOffset = 0;
            creature[i].strengthTime = 0;
            creature[i].intelligenceTime = 0;
            creature[i].dexterityTime = 0;
            creature[i].cornered = false;
            creature[i].wounded = false;
            creature[i].respawn = true;
            creature[i].level = creatureInfo[id].creatureLevel;
            creature[i].goodTarget = 0;
            creature[i].respawnTime = currentTime + tb_Rnd(18000, 5184000);
            creature[i].nextTrackRow = 0;
            creature[i].nextTrackCol = 0;
            creature[i].possibleTarget = 0;
            creature[i].regeneratingTime = 0;
            creature[i].regeneratingPower = 0;
            creature[i].mute = false;
            creature[i].noDrop = false;
            creature[i].autoLock = false;
            creature[i].godMode = false;
            creature[i].noDeath = false;
            creature[i].opportunityTime = 0;
            
            for (cpt = 0; cpt < kMaxMacroTrace; cpt++)
            {
                creature[i].attackTargets[cpt][0] = 0;
                creature[i].attackTargets[cpt][1] = 0;
            }
            
            creatureInfo[id].population++;
            
            for (j = 1; j < kMaxInventorySize; j++)
            {
                creature[i].inventory[j].itemID = creatureInfo[id].inventoryItem[j];
                
                if (in_CanGroup(creature[i].inventory[j].itemID))
                    creature[i].inventory[j].itemCount = tb_Rnd(creatureInfo[id].inventoryMinCount[j], creatureInfo[id].inventoryMaxCount[j]);
                else
                {
                    // anub idk what's going on below here, getting divide by zero, so added a check
                    if (creatureInfo[id].inventoryMaxCount[j] != 0)
                    {
                        if (tb_Rnd(1, creatureInfo[id].inventoryMaxCount[j]) == 1)
                        {
                            if (itemDurabilitySettings[creature[i].inventory[j].itemID].maxDurability != -1)
                            {
                                creature[i].inventory[j].itemCount = itemDurabilitySettings[creature[i].inventory[j].itemID].maxDurability;
                            }
                            else
                            {
                                creature[i].inventory[j].itemCount = 127;
                            }
                        }
                        else
                        {
                            creature[i].inventory[j].itemID = 0;
                            creature[i].inventory[j].itemCount = 0;
                        }
                    }
                }
                
                if (creature[i].inventory[j].itemCount == 0)
                    creature[i].inventory[j].itemID = 0;
                
                if (creature[i].inventory[j].itemID == 0)
                    creature[i].inventory[j].itemCount = 0;
            }
            
            // Initialise creature triggers
            crt_InitialiseCreatureTriggers(i);
            
            // Initialise creature successes
            cr_InitializeCreatureSuccessesArray(i);
            
            gold = tb_Rnd(creatureInfo[id].minGold, creatureInfo[id].maxGold);
            
            in_SetGoldTotal(gold, &gold1, &gold2);
            creature[i].inventory[0].itemID = gold1;
            creature[i].inventory[0].itemCount = gold2;
            creatureSpawnPtr = i + 1;
            
            if (creatureSpawnPtr >= kMaxCreatures)
                creatureSpawnPtr = 5000;
            
            return (i);
        }
    }
    
    for (i = 5000; i < creatureSpawnPtr; i++)
    {
        
        if (creature[i].id == 0)
        {
            theRow = row;
            theCol = col;
            
            creature[i].id = id;
            cr_GetNearestFreeLocation(i, &theRow, &theCol, (char *)"cr_SpawnCreature");
            
            if ((theRow == 0) && (theCol == 0))
            {
                creature[i].id = 0;
                return (-1);
            }
            
            currentTime = TickCount();
            
            creatureMap[theRow][theCol] = i;
            creature[i].id = id;
            creature[i].row = theRow;
            creature[i].col = theCol;
            creature[i].skinTone = kSkinToneWhite;
            creature[i].moveDirection = 4;
            creature[i].nextMoveTime = currentTime + creatureInfo[id].speed + tb_Rnd(0, 120);
            creature[i].dieTime = 0;
            creature[i].hiding = false;
            creature[i].npcIndex = 0;
            creature[i].playerIndex = 0;
            creature[i].timeStamp = currentTime;
            creature[i].strikePose = 0;
            creature[i].nextStrikeTime = 0;
            creature[i].numberOfStrikes = 0;
            creature[i].hitPoints = creatureInfo[id].maxHitPoints;
            creature[i].strength = creatureInfo[id].maxStrength;
            creature[i].intelligence = creatureInfo[id].maxIntelligence;
            creature[i].dexterity = creatureInfo[id].maxDexterity;
            creature[i].magicPoints = creatureInfo[id].maxMagicPoints;
            creature[i].alignment = creatureInfo[id].alignment;
            creature[i].strengthOffset = 0;
            creature[i].intelligenceOffset = 0;
            creature[i].regeneratingTime = 0;
            creature[i].regeneratingPower = 0;
            creature[i].dexterityOffset = 0;
            creature[i].strengthTime = 0;
            creature[i].intelligenceTime = 0;
            creature[i].dexterityTime = 0;
            creature[i].cornered = false;
            creature[i].respawn = true;
            creature[i].level = creatureInfo[id].creatureLevel;
            creature[i].goodTarget = 0;
            creature[i].respawnTime = currentTime + tb_Rnd(18000, 5184000);
            creature[i].nextTrackRow = 0;
            creature[i].nextTrackCol = 0;
            creature[i].possibleTarget = 0;
            creature[i].mute = false;
            creature[i].noDrop = false;
            creature[i].godMode = false;
            creature[i].noDeath = false;
            creature[i].autoLock = false;
            creature[i].opportunityTime = 0;
            
            for (cpt = 0; cpt < kMaxMacroTrace; cpt++)
            {
                creature[i].attackTargets[cpt][0] = 0;
                creature[i].attackTargets[cpt][1] = 0;
            }
            
            creatureInfo[id].population++;
            
            for (j = 1; j < kMaxInventorySize; j++)
            {
                creature[i].inventory[j].itemID = creatureInfo[id].inventoryItem[j];
                
                if (in_CanGroup(creature[i].inventory[j].itemID))
                    creature[i].inventory[j].itemCount = tb_Rnd(creatureInfo[id].inventoryMinCount[j], creatureInfo[id].inventoryMaxCount[j]);
                else
                {
                    if (tb_Rnd(1, creatureInfo[id].inventoryMaxCount[j]) == 1)
                    {
                        if (itemDurabilitySettings[creature[i].inventory[j].itemID].maxDurability != -1)
                        {
                            creature[i].inventory[j].itemCount = itemDurabilitySettings[creature[i].inventory[j].itemID].maxDurability;
                        }
                        else
                        {
                            creature[i].inventory[j].itemCount = 127;
                        }
                    }
                    else
                    {
                        creature[i].inventory[j].itemID = 0;
                        creature[i].inventory[j].itemCount = 0;
                    }
                }
                
                if (creature[i].inventory[j].itemCount == 0) // put in carbon 11/24
                    creature[i].inventory[j].itemID = 0;
                
                if (creature[i].inventory[j].itemID == 0) // put in carbon 11/24
                    creature[i].inventory[j].itemCount = 0;
            }
            
            // Initialise creature triggers
            crt_InitialiseCreatureTriggers(i);
            
            // Initialise creature successes
            cr_InitializeCreatureSuccessesArray(i);
            
            gold = tb_Rnd(creatureInfo[id].minGold, creatureInfo[id].maxGold);
            
            in_SetGoldTotal(gold, &gold1, &gold2);
            creature[i].inventory[0].itemID = gold1;
            creature[i].inventory[0].itemCount = gold2;
            creatureSpawnPtr = i + 1;
            
            if (creatureSpawnPtr >= kMaxCreatures)
                creatureSpawnPtr = 5000;
            
            return (i);
        }
    }
    
    return (-1);
}

#ifdef _SERVER
// ----------------------------------------------------------------- //
TBoolean cr_ImmuneToFF(int type)
// ----------------------------------------------------------------- //
{
    if (type == kRedDragon)
        return true;
    if (type == kForestDragon)
        return true;
    if (type == kBlackDragon)
        return true;
    if (type == kAbyssDragon)
        return true;
    if (type == kLich)
        return true;
    if (type == kIceDragon)
        return true;
    if (type == kHillGiant)
        return true;
    if (type == kCentaur)
        return true;
    if (type == kElderCentaur)
        return true;
    if (type == kTusker)
        return true;
    if (type == kRedDragonAncient)
        return true;
    if (type == kForestDragonAncient)
        return true;
    if (type == kBlackDragonAncient)
        return true;
    if (type == kIceDragonAncient)
        return true;
    // Dave
    if (type == kHellHound)
        return true;
    if (type == kRedDraco)
        return true;
    // if (type==kForestDraco)          return true;
    // if (type==kIceDraco)             return true;
    // if (type==kSandDraco)                return true;
    // if (type==kBlackDraco)           return true;
    if (type == kStoneGolem)
        return true;
    if (type == kMagmaGolem)
        return true;
    if (type == kIceGolem)
        return true;
    if (type == kSandGolem)
        return true;
    if (type == kSandDragon)
        return true;
    if (type == kHellMage)
        return true;
    
    return false;
}

// ----------------------------------------------------------------- //
TBoolean cr_InDomain(int i, int row, int col)
// ----------------------------------------------------------------- //

{
    if ((row < 0) || (row >= kMapWidth) || (col < 0) || (col >= kMapHeight))
    {
        fi_WriteToErrorLog("Out of Range - cr_InDomain");
        return (false);
    }
    
    if (creature[i].id != kHuman)
    {
        if ((unsigned long)fxMap[row][col] < kMaxFX)
            if (serverFX[fxMap[row][col]] == kFireField) // standing in fire
                if (cr_ImmuneToFF(creature[i].id) == false)
                    return (false);
    }
    
    if (creatureMap[row][col] != 0)
        return (false);
    
    if (containerMap[row][col] != 0)
        if (gmProp[containerID[containerMap[row][col]]])
            return (false);
    
    if (creatureInfo[creature[i].id].domain == kLand)
        if (canWalkOn[map[row][col]])
            return (true);
    
    if (creatureInfo[creature[i].id].domain == kAir)
    {
        if (canFlyOver[map[row][col]])
        {
            return true;
        }
    }
    
    if (creatureInfo[creature[i].id].domain == kWater)
        if (canSwimIn[map[row][col]])
            return (true);
    
    if (creature[i].id == kHuman)
        if (canSwimIn[map[row][col]])
            if (in_QuantityOf_s(i, kRaft) > 0)
                return (true);
    
    return (false);
}

// ----------------------------------------------------------------- //
void cr_CreatureMoveTo(int i, UInt16 row, UInt16 col)
// ----------------------------------------------------------------- //
{
    int oRow;
    int oCol;
    // int                                                      test;
    // char                                                 debug[255];
    
    oRow = creature[i].row;
    oCol = creature[i].col;
    
    creatureMap[oRow][oCol] = 0;
    
    cr_GetNearestFreeLocation(i, &row, &col, (char *)"cr_creatureMoveTo");
    
    if ((row <= 0) && (col <= 0))
    {
        row = oRow;
        col = oCol;
    }
    
    creature[i].row = row;
    
    creature[i].col = col;
    creatureMap[row][col] = i;
    creature[i].moveDirection = 4;
    creature[i].timeStamp = TickCount();
    creature[i].strikePose = 0;
    creature[i].nextStrikeTime = 0;
    creature[i].numberOfStrikes = 0;
    creature[i].attackTarget = 0;
    
    strcpy(creature[i].talk, "");
    creature[i].talkWhen = 0;
    creature[i].talkTime = 0;
    creature[i].talkID = 0;
}

#endif

// ----------------------------------------------------------------- // // put in carbon 11/20
void cr_Dead(int c)
// ----------------------------------------------------------------- //

{
    int i, j;
    long gold;
    int master;
    TBoolean SendRefresh;
    TBoolean SendSkillRefresh;
    TBoolean found;
    char theName[kStringLength];
    UInt16 row;
    UInt16 col;
    
    if ((c < 0) || (c >= kMaxCreatures)) // beta debug
        fi_WriteToErrorLog("Out of Range - cr_Dead");
    
    if (creature[c].playerIndex != 0 && (creature[c].noDeath || creature[c].godMode)) // God mode
    {
        creature[c].hitPoints = 1;
        creature[c].dieTime = 0;
        return;
    }
    
    // Divide successes
    cr_DivideSuccessesFromSuccessArray(c);
    
    if (creature[c].master != 0) // pets always stable with 1hp instead of dying
    {
        creature[c].hitPoints = 1;
        creature[c].dieTime = 0;
        
        for (j = 0; j < kMaxPets; j++)
        {
            if (player[creature[creature[c].master].playerIndex].pet[j] == c)
            {
                pl_StablePet(creature[creature[c].master].playerIndex, j);
            }
        }
    }
    
    for (j = 0; j < kMaxCreatureEffects; j++)
        if (creature[c].fx[j] > 0)
        {
            serverFX[RC(creature[c].fx[j], kMaxFX)] = 0;
            creature[c].fx[j] = 0;
            creature[c].fxKillTime[j] = 0;
            creature[c].fxTarget[j] = 0;
            creature[c].fxTargetRow[j] = 0;
            creature[c].fxTargetCol[j] = 0;
            creature[c].activeFX = false;
        }
    
    if (doorway[map[creature[c].row][creature[c].col]]) // If creature is in a doorway, move BEFORE inventory dropping to an empty spot to prevent inventory deletion
    {
        row = creature[c].row;
        col = creature[c].col;
        found = false;
        
        for (j = 0; j < 25; j++)
        {
            if (!found)
            {
                cr_EmptySpotNear(c, &row, &col, false);
                
                if (strcmp(containerName[containerMap[row][col]], "") == 0 && strcmp(containerGift[containerMap[row][col]], "") == 0)
                    // if (cr_ViewBlocked(creature[c].row, creature[c].col, row, col)==false)
                    found = true;
            }
        }
        
        if (found == false)
            row = 0;
        
        if ((row > 0) && (col > 0))
        {
            if (creature[c].playerIndex == 0) // Monster
                cr_CreatureMoveTo(c, row, col);
            else
                pl_PlayerMoveTo(creature[c].playerIndex, row, col);
        }
    }
    
    if (containerMap[creature[c].row][creature[c].col] != 0)
        if (strcmp(containerName[containerMap[creature[c].row][creature[c].col]], "") != 0 || strcmp(containerGift[containerMap[creature[c].row][creature[c].col]], "") != 0) // Died on another player's corpse or an /ownered container, move BEFORE inventory dropping to an empty spot to prevent inventory deletion
        {
            row = creature[c].row;
            col = creature[c].col;
            found = false;
            
            for (j = 0; j < 25; j++)
            {
                if (!found)
                {
                    cr_EmptySpotNear(c, &row, &col, false);
                    
                    if (strcmp(containerName[containerMap[row][col]], "") == 0 && strcmp(containerGift[containerMap[row][col]], "") == 0)
                        // if (cr_ViewBlocked(creature[c].row, creature[c].col, row, col)==false)
                        found = true;
                }
            }
            
            if (found == false)
                row = 0;
            
            if ((row > 0) && (col > 0))
            {
                if (creature[c].playerIndex == 0) // Monster
                    cr_CreatureMoveTo(c, row, col);
                else
                    pl_PlayerMoveTo(creature[c].playerIndex, row, col);
            }
        }
    
    cr_ClearSpat(c, true);
    
    if (creature[c].playerIndex == 0) // not player controlled ------------------------------------------------
    {
        if (creature[c].home > 0)
        {
            spawnRegion[creature[c].home].currentPopulation--;
            
            if (spawnRegion[creature[c].home].currentPopulation < 0)
                spawnRegion[creature[c].home].currentPopulation++;
        }
        
        if (creature[c].npcIndex != 0)
        {
            if (npc[creature[c].npcIndex].spawned == false && creature[c].alignment != kEvil) // npc comes from the NPC settings sheets, unkillable
                // if (creature[c].master==0)
            {
                creature[c].hitPoints = creatureInfo[creature[c].id].maxHitPoints;
                creature[c].dieTime = 0;
                return;
            }
        }
        
#ifdef _SERVERONLY
        creatureDeaths++;
        
#endif
        creatureInfo[creature[c].id].population--;
        
        if ((creature[c].master != 0 && creature[c].npcIndex == 0) || creature[c].noDrop == true)
        {
            if (creatureInfo[creature[c].id].corpseID != 1)
            {
                in_MakeContainer(creature[c].row, creature[c].col, creatureInfo[creature[c].id].corpseID, false); // put in carbon 11/12
            }
        }
        else
        {
            int corpseId = creatureInfo[creature[c].id].corpseID;
            
            // drop inventory
            gold = in_GetGoldTotal(creature[c].inventory[0].itemID, creature[c].inventory[0].itemCount);
            
            if (creature[c].npcIndex != 0 && (creature[c].id == kNPCHumanFemale || creature[c].id == kNPCHuman))
            {
                switch (creature[c].skinTone)
                {
                    case kSkinToneMhara:
                        if (npc[creature[c].npcIndex].NPCSex == 0)
                            corpseId = 241;
                        else
                            corpseId = 242;
                        break;
                    case kSkinToneBrown:
                        if (npc[creature[c].npcIndex].NPCSex == 0)
                            corpseId = 243;
                        else
                            corpseId = 244;
                        break;
                    case kSkinToneDarkBrown:
                        if (npc[creature[c].npcIndex].NPCSex == 0)
                            corpseId = 245;
                        else
                            corpseId = 246;
                        break;
                    case kSkinToneGrey:
                        if (npc[creature[c].npcIndex].NPCSex == 0)
                            corpseId = 247;
                        else
                            corpseId = 248;
                        break;
                    default:
                        break;
                }
            }
            
            if (gold > 0)
            {
                in_DropGold(corpseId, gold, creature[c].row, creature[c].col, kRandomDecay, true, (char *)"");
            }
            
            for (j = 1; j < kMaxInventorySize; j++)
                if (creature[c].inventory[j].itemID != 0)
                {
                    if ((in_CanGroup(creature[c].inventory[j].itemID) == false) && (creature[c].inventory[j].itemCount < 25))
                        continue;
                    
                    in_DropItem(c, corpseId, creature[c].inventory[j].itemID, creature[c].inventory[j].itemCount, creature[c].row, creature[c].col, kThreeMinuteDecay, true, (char *)"");
                }
            
            if (creatureInfo[creature[c].id].lockStrength > 0)
                if (tb_Rnd(1, 3) >= 2)                                                                                                                                                     // Dave change 03-31-2012 if (tb_Rnd(1,2)==1)
                    in_DropItem(c, corpseId, kLock, 1, creature[c].row, creature[c].col, tb_Rnd(creatureInfo[creature[c].id].size, creatureInfo[creature[c].id].lockStrength), false, (char *)""); // Dave change 03-31-2012 in_DropItem(c,1,kLock, 1, creature[c].row, creature[c].col, tb_Rnd(1,creatureInfo[creature[c].id].lockStrength), false, (char *)"");
        }
        
        // clear creature
        creatureMap[creature[c].row][creature[c].col] = 0;
        
        SendRefresh = false;
        
        if (creature[c].master != 0)
        {
            master = creature[creature[c].master].playerIndex;
            
            for (j = 0; j < kMaxPets; j++)
                if (player[creature[creature[c].master].playerIndex].pet[j] == c)
                {
                    player[creature[creature[c].master].playerIndex].sendPetsRefresh = true;
                    player[creature[creature[c].master].playerIndex].pet[j] = 0;
                    player[creature[creature[c].master].playerIndex].petInStable[j] = false;
                    player[creature[creature[c].master].playerIndex].petType[j] = 0;
                    player[creature[creature[c].master].playerIndex].petExperience[j] = 0;
                    player[creature[creature[c].master].playerIndex].petHealth[j] = 0;
                    strcpy(player[creature[creature[c].master].playerIndex].petName[j], "");
                    SendRefresh = true;
                    break;
                }
        }
        
        if (SendRefresh)
            nw_SendPetNameRefresh(master);
        
        cr_ClearCreatureRecord(c);
    }
    else // player controlled ---------------------------------------------------------------------------------------------------------------------------
    {
        if (player[creature[c].playerIndex].morph != 0)
        {
            if (pl_AuthorizedTo(c, kRegularPlayer) == false)
            {
                // player doesn't really die
                creature[c].hitPoints = 1;
                creature[c].dieTime = 0;
                
                // break attack
                creature[c].attackTarget = 0;
                
                for (i = creature[c].row - 8; i < creature[c].row + 8; i++)
                    for (j = creature[c].col - 8; j < creature[c].col + 8; j++)
                        if (i > 0)
                            if (i < kMapWidth)
                                if (j > 0)
                                    if (j < kMapHeight)
                                        if (creatureMap[i][j] != 0)
                                            if (creature[creatureMap[i][j]].attackTarget == c)
                                                creature[creatureMap[i][j]].attackTarget = 0;
                
                // insta stealth
                player[creature[c].playerIndex].stealth = true;
                nw_SendSystemTextToClient(creature[c].playerIndex, (char *)"Stealth On");
                
                // drop dummy body
                if (containerMap[creature[c].row][creature[c].col] == 0)
                {
                    in_MakeContainer(creature[c].row, creature[c].col, creatureInfo[player[creature[c].playerIndex].morph].corpseID, true); // carbon 11/12
                }
                return;
            }
            else
            {
                player[creature[c].playerIndex].morph = 0;
                nw_SendClearName(creature[c].playerIndex);
            }
        }
        
#ifdef _SERVERONLY
        playerDeaths++;
#endif
        
        SendSkillRefresh = false;
        
        if (player[creature[c].playerIndex].online)
            if (pl_AuthorizedTo(c, kRegularPlayer))
                if (cr_SuccessFreeZone(c) == false)
                    for (j = 0; j < kMaxSkills; j++)
                        if (player[creature[c].playerIndex].skill[j].level > 1635)
                            
                        {
                            player[creature[c].playerIndex].skill[j].level = player[creature[c].playerIndex].skill[j].level - tb_Rnd(15, 35); // Skill drop on death was 25
                            SendSkillRefresh = true;
                        }
        
        if (SendSkillRefresh)
            nw_SendSkillsRefresh(creature[c].playerIndex);
        
        if (player[creature[c].playerIndex].gender == 1)
            cr_AddSound(c, kFemaleGaspSnd);
        else
            cr_AddSound(c, kGaspSnd);
        
        // creature[c].soundFX                        = kGaspSnd;
        // creature[c].soundFXTime                = TickCount();
        
        // pl_StablePets(creature[c].playerIndex);  // 0.1.4
        for (j = 0; j < kMaxPets; j++)
            if (player[creature[c].playerIndex].pet[j] != 0)
                if (!player[creature[c].playerIndex].petInStable[j])
                {
                    creature[player[creature[c].playerIndex].pet[j]].command = kAttack; // Dave dead master pet was kHeel
                    creature[player[creature[c].playerIndex].pet[j]].attackTarget = 0;
                    creature[player[creature[c].playerIndex].pet[j]].nextStrikeTime = 0;
                    creature[player[creature[c].playerIndex].pet[j]].numberOfStrikes = 0;
                    creature[player[creature[c].playerIndex].pet[j]].trackRow = 0;
                    creature[player[creature[c].playerIndex].pet[j]].trackCol = 0;
                    creature[player[creature[c].playerIndex].pet[j]].tracking = false;
                }
        
        // drop inventory ----------------------------------------------------------------
        
        strcpy(theName, player[creature[c].playerIndex].playerName);
        
        if (strcmp(player[creature[c].playerIndex].playerNameTemp, "none") != 0)
            if (strcmp(player[creature[c].playerIndex].playerNameTemp, "None") != 0)
                strcpy(theName, player[creature[c].playerIndex].playerNameTemp);
        
        gold = in_GetGoldTotal(creature[c].inventory[0].itemID, creature[c].inventory[0].itemCount);
        
        if (gold > 0)
        {
            int playerCorpseId = 0;
            
            // 90 minute human corpse
            switch (creature[c].skinTone)
            {
                case kSkinToneMhara:
                    if (player[creature[c].playerIndex].gender == 0)
                        playerCorpseId = 241;
                    else
                        playerCorpseId = 242;
                    break;
                case kSkinToneBrown:
                    if (player[creature[c].playerIndex].gender == 0)
                        playerCorpseId = 243;
                    else
                        playerCorpseId = 244;
                    break;
                case kSkinToneDarkBrown:
                    if (player[creature[c].playerIndex].gender == 0)
                        playerCorpseId = 245;
                    else
                        playerCorpseId = 246;
                    break;
                case kSkinToneGrey:
                    if (player[creature[c].playerIndex].gender == 0)
                        playerCorpseId = 247;
                    else
                        playerCorpseId = 248;
                    break;
                default:
                    if (player[creature[c].playerIndex].gender == 0)
                        playerCorpseId = 14;
                    else
                        playerCorpseId = 124;
                    break;
            }
            
            in_DropGold(playerCorpseId, gold, creature[c].row, creature[c].col, 90, true, theName);
        }
        
        if (strcmp("brigand", player[creature[c].playerIndex].playerNameLC) == 0) // mod 8/4
            in_AddtoInventory(c, kBrigandHead, 1);
        
        if (strcmp("pirate", player[creature[c].playerIndex].playerNameLC) == 0) // mod 8/4
            in_AddtoInventory(c, kPirateHead, 1);
        
        if (strcmp("sorcerer", player[creature[c].playerIndex].playerNameLC) == 0) // mod 8/4
            in_AddtoInventory(c, kSorcererHead, 1);
        
        for (j = 1; j < kMaxInventorySize; j++)
            if (creature[c].inventory[j].itemID != 0)
            {
                if (itemList[creature[c].inventory[j].itemID].blessed == false)
                {
                    int playerCorpseId = 0;
                    
                    // 90 minute human corpse
                    switch (creature[c].skinTone)
                    {
                        case kSkinToneMhara:
                            if (player[creature[c].playerIndex].gender == 0)
                                playerCorpseId = 241;
                            else
                                playerCorpseId = 242;
                            break;
                        case kSkinToneBrown:
                            if (player[creature[c].playerIndex].gender == 0)
                                playerCorpseId = 243;
                            else
                                playerCorpseId = 244;
                            break;
                        case kSkinToneDarkBrown:
                            if (player[creature[c].playerIndex].gender == 0)
                                playerCorpseId = 245;
                            else
                                playerCorpseId = 246;
                            break;
                        case kSkinToneGrey:
                            if (player[creature[c].playerIndex].gender == 0)
                                playerCorpseId = 247;
                            else
                                playerCorpseId = 248;
                            break;
                        default:
                            if (player[creature[c].playerIndex].gender == 0)
                                playerCorpseId = 14;
                            else
                                playerCorpseId = 124;
                            break;
                    }
                    
                    in_DropItem(c, playerCorpseId, creature[c].inventory[j].itemID, creature[c].inventory[j].itemCount, creature[c].row, creature[c].col, 90, true, theName);
                }
            }
        
        if (cr_InPVPZone(c) || pl_AuthorizedTo(c, kIsAnyGM) || (pl_AuthorizedTo(c, kIsQuestCharacter) && creature[c].autoLock == true)) // PVP/GMs/Qchars - auto lock
        {
            strcpy(containerGift[containerMap[creature[c].row][creature[c].col]], player[creature[c].playerIndex].playerName);
        }
        
        creature[c].inventory[0].itemID = 0;
        creature[c].inventory[0].itemCount = 0;
        
        for (j = 0; j < kMaxInventorySize; j++)
            if (itemList[creature[c].inventory[j].itemID].blessed == false)
            {
                creature[c].inventory[j].itemID = 0;
                creature[c].inventory[j].itemCount = 0;
            }
        
        //---------------------------------------------------------------------------------
        
        for (j = 0; j < 13; j++)
            player[creature[c].playerIndex].arm[j] = 0;
        
        for (j = 1; j < kMaxInventorySize; j++)
            if (creature[c].inventory[j].itemID == 0)
            {
                creature[c].inventory[j].itemID = kGrayRobe;
                
                creature[c].inventory[j].itemCount = 1;
                player[creature[c].playerIndex].arm[kTorso] = j;
                it_CalculateArmorRating(creature[c].playerIndex); // Recalculate Armor Rating
                break;
            }
        
        nw_SendInventoryRefresh(creature[c].playerIndex);
        
        nw_SendArmRefresh(creature[c].playerIndex);
        player[creature[c].playerIndex].curse = 0;
        player[creature[c].playerIndex].gathering = 0;
        player[creature[c].playerIndex].gatherType = 0;
        player[creature[c].playerIndex].gatherRow = 0;
        player[creature[c].playerIndex].gatherCol = 0;
        player[creature[c].playerIndex].meditating = false;
        player[creature[c].playerIndex].healing = false;
        player[creature[c].playerIndex].revealHidden = 0;
        player[creature[c].playerIndex].thiefUntil = 0;
        creature[c].poison = 0;
        creature[c].fester = 0;
        creature[c].paralyzed = 0;
        creature[c].entangled = 0;
        creature[c].silenced = 0;
        creature[c].disorientation = 0;
        creature[c].lifespan = 0;
        creature[c].calmUntil = 0;
        creature[c].attackTarget = 0;
        creature[c].reflectDamage = 0;
        player[creature[c].playerIndex].dead = true;
        creature[c].hitPoints = 0;
        creature[c].magicPoints = 0;
        creature[c].magicReflection = false;
        creature[c].strengthOffset = 0;
        creature[c].intelligenceOffset = 0;
        creature[c].regeneratingTime = 0;
        creature[c].regeneratingPower = 0;
        creature[c].dexterityOffset = 0;
        creature[c].strengthTime = 0;
        creature[c].intelligenceTime = 0;
        creature[c].dexterityTime = 0;
        creature[c].dieTime = 0;
        creature[c].beingAttacked = 0;
        creature[c].finalStrikeSound = 0;
        
        if (creature[c].darkness > 0)
        {
            creature[c].darkness = 0;
            nw_SendDarkness(creature[c].playerIndex, false);
        }
    }
}

// ----------------------------------------------------------------- //
int cr_TamedCreatureBetween(int Ax, int Ay, int Bx, int By)
// ----------------------------------------------------------------- //

{
    //------------------------------------------------------------------------
    // INITIALIZE THE COMPONENTS OF THE ALGORITHM THAT ARE NOT AFFECTED BY THE
    // SLOPE OR DIRECTION OF THE LINE
    //------------------------------------------------------------------------
    int dX = abs(Bx - Ax); // store the change in X and Y of the line EndPoints
    int dY = abs(By - Ay);
    
    int Sx = Ax;
    int Sy = Ay;
    //------------------------------------------------------------------------
    // DETERMINE "DIRECTIONS" TO INCREMENT X AND Y (REGARDLESS OF DECISION)
    //------------------------------------------------------------------------
    int Xincr, Yincr;
    
    if (Ax > Bx)
    {
        Xincr = -1;
    }
    else
    {
        Xincr = 1;
    } // which direction in X?
    
    if (Ay > By)
    {
        Yincr = -1;
    }
    else
    {
        Yincr = 1;
    } // which direction in Y?
    
    //------------------------------------------------------------------------
    // DETERMINE INDEP}ENT VARIABLE (ONE THAT ALWAYS INCREMENTS BY 1 (OR -1) )
    // AND INITIATE APPROPRIATE LINE DRAWING ROUTINE (BASED ON FIRST OCTANT
    // ALWAYS). THE X AND Y'S MAY BE FLIPPED IF Y IS THE INDEP}ENT VARIABLE.
    //------------------------------------------------------------------------
    if (dX >= dY) // if X is the indep}ent variable
    {
        int dPr = dY << 1;          // amount to increment decision if right is chosen (always)
        int dPru = dPr - (dX << 1); // amount to increment decision if up is chosen
        int P = dPr - dX;           // decision variable start value
        
        for (; dX >= 0; dX--) // process each point in the line one at a time (just use dX)
        {
            
            if (creatureMap[Ax][Ay] != 0)
                if (creature[creatureMap[Ax][Ay]].master != 0)
                    return (creatureMap[Ax][Ay]);
            
            if (P > 0) // is the pixel going right AND up?
            {
                Ax += Xincr; // increment indep}ent variable
                Ay += Yincr; // increment dep}ent variable
                P += dPru;   // increment decision (for up)
            }
            else // is the pixel just going right?
            {
                Ax += Xincr; // increment indep}ent variable
                P += dPr;    // increment decision (for right)
            }
        }
    }
    else // if Y is the indep}ent variable
    {
        int dPr = dX << 1;          // amount to increment decision if right is chosen (always)
        int dPru = dPr - (dY << 1); // amount to increment decision if up is chosen
        int P = dPr - dY;           // decision variable start value
        
        for (; dY >= 0; dY--) // process each point in the line one at a time (just use dY)
        {
            
            if (creatureMap[Ax][Ay] != 0)
                if (creature[creatureMap[Ax][Ay]].master != 0)
                    return (creatureMap[Ax][Ay]);
            
            if (P > 0) // is the pixel going up AND right?
            {
                Ax += Xincr; // increment dep}ent variable
                Ay += Yincr; // increment indep}ent variable
                P += dPru;   // increment decision (for up)
            }
            else // is the pixel just going up?
            {
                Ay += Yincr; // increment indep}ent variable
                P += dPr;    // increment decision (for right)
            }
        }
    }
    
    return (0);
}

// ----------------------------------------------------------------- //
TBoolean cr_ObstacleBetween(int Ax, int Ay, int Bx, int By, int domain)
// ----------------------------------------------------------------- //

{
    //------------------------------------------------------------------------
    // INITIALIZE THE COMPONENTS OF THE ALGORITHM THAT ARE NOT AFFECTED BY THE
    // SLOPE OR DIRECTION OF THE LINE
    //------------------------------------------------------------------------
    int dX = abs(Bx - Ax); // store the change in X and Y of the line EndPoints
    int dY = abs(By - Ay);
    
    int Sx = Ax;
    int Sy = Ay;
    //------------------------------------------------------------------------
    // DETERMINE "DIRECTIONS" TO INCREMENT X AND Y (REGARDLESS OF DECISION)
    //------------------------------------------------------------------------
    int Xincr, Yincr;
    
    if (Ax > Bx)
    {
        Xincr = -1;
    }
    else
    {
        Xincr = 1;
    } // which direction in X?
    
    if (Ay > By)
    {
        Yincr = -1;
    }
    else
    {
        Yincr = 1;
    } // which direction in Y?
    
    //------------------------------------------------------------------------
    // DETERMINE INDEP}ENT VARIABLE (ONE THAT ALWAYS INCREMENTS BY 1 (OR -1) )
    // AND INITIATE APPROPRIATE LINE DRAWING ROUTINE (BASED ON FIRST OCTANT
    // ALWAYS). THE X AND Y'S MAY BE FLIPPED IF Y IS THE INDEP}ENT VARIABLE.
    //------------------------------------------------------------------------
    if (dX >= dY) // if X is the indep}ent variable
    {
        int dPr = dY << 1;          // amount to increment decision if right is chosen (always)
        int dPru = dPr - (dX << 1); // amount to increment decision if up is chosen
        int P = dPr - dX;           // decision variable start value
        
        for (; dX >= 0; dX--) // process each point in the line one at a time (just use dX)
        {
            
            if ((canWalkOn[map[Ax][Ay]] == false) && (canSwimIn[map[Ax][Ay]] == false) && (elevated[map[Ax][Ay]]))
                return (true);
            
            if ((canWalkOn[map[Ax][Ay]]) && (domain == kWater))
                return (true);
            
            if ((canSwimIn[map[Ax][Ay]]) && (domain == kLand))
                return (true);
            
            if (!(((Ax == Sx) && (Ay == Sy)) || ((Ax == Bx) && (Ay == By))))
                if (creatureMap[Ax][Ay] != 0)
                    return (true);
            
            if ((doorway[map[Ax][Ay]]) && ((Sx != Ax) || (Sy != Ay)))
                return (true);
            
            if (P > 0) // is the pixel going right AND up?
            {
                Ax += Xincr; // increment indep}ent variable
                Ay += Yincr; // increment dep}ent variable
                P += dPru;   // increment decision (for up)
            }
            else // is the pixel just going right?
            {
                Ax += Xincr; // increment indep}ent variable
                P += dPr;    // increment decision (for right)
            }
        }
    }
    else // if Y is the indep}ent variable
    {
        int dPr = dX << 1;          // amount to increment decision if right is chosen (always)
        int dPru = dPr - (dY << 1); // amount to increment decision if up is chosen
        int P = dPr - dY;           // decision variable start value
        
        for (; dY >= 0; dY--) // process each point in the line one at a time (just use dY)
        {
            
            if ((canWalkOn[map[Ax][Ay]] == false) && (canSwimIn[map[Ax][Ay]] == false) && (elevated[map[Ax][Ay]]))
                return (true);
            
            if ((canWalkOn[map[Ax][Ay]]) && (domain == kWater))
                return (true);
            
            if ((canSwimIn[map[Ax][Ay]]) && (domain == kLand))
                return (true);
            
            if (!(((Ax == Sx) && (Ay == Sy)) || ((Ax == Bx) && (Ay == By))))
                if (creatureMap[Ax][Ay] != 0)
                    return (true);
            
            if ((doorway[map[Ax][Ay]]) && ((Sx != Ax) || (Sy != Ay)))
                return (true);
            
            if (P > 0) // is the pixel going up AND right?
            {
                Ax += Xincr; // increment dep}ent variable
                Ay += Yincr; // increment indep}ent variable
                P += dPru;   // increment decision (for up)
            }
            else // is the pixel just going up?
            {
                Ay += Yincr; // increment indep}ent variable
                P += dPr;    // increment decision (for right)
            }
        }
    }
    
    return (false);
}

// ----------------------------------------------------------------- //
void cr_CreatePath(int c, int Ax, int Ay, int Bx, int By)
// ----------------------------------------------------------------- //

{
    //------------------------------------------------------------------------
    // INITIALIZE THE COMPONENTS OF THE ALGORITHM THAT ARE NOT AFFECTED BY THE
    // SLOPE OR DIRECTION OF THE LINE
    //------------------------------------------------------------------------
    int dX = abs(Bx - Ax); // store the change in X and Y of the line EndPoints
    int dY = abs(By - Ay);
    
    int Sx = Ax;
    int Sy = Ay;
    //------------------------------------------------------------------------
    // DETERMINE "DIRECTIONS" TO INCREMENT X AND Y (REGARDLESS OF DECISION)
    //------------------------------------------------------------------------
    int Xincr, Yincr;
    int j;
    TBoolean canMove;
    
    if (Ax > Bx)
    {
        Xincr = -1;
    }
    else
    {
        Xincr = 1;
    } // which direction in X?
    
    if (Ay > By)
    {
        Yincr = -1;
    }
    else
    {
        Yincr = 1;
    } // which direction in Y?
    
    creature[c].pathPtr = 0;
    
    for (j = 0; j < kMaxPath; j++)
    {
        creature[c].pathRow[j] = 0;
        creature[c].pathCol[j] = 0;
    }
    
    j = 0;
    
    //------------------------------------------------------------------------
    // DETERMINE INDEP}ENT VARIABLE (ONE THAT ALWAYS INCREMENTS BY 1 (OR -1) )
    // AND INITIATE APPROPRIATE LINE DRAWING ROUTINE (BASED ON FIRST OCTANT
    // ALWAYS). THE X AND Y'S MAY BE FLIPPED IF Y IS THE INDEP}ENT VARIABLE.
    //------------------------------------------------------------------------
    
    if (dX >= dY) // if X is the indep}ent variable
    {
        int dPr = dY << 1;          // amount to increment decision if right is chosen (always)
        int dPru = dPr - (dX << 1); // amount to increment decision if up is chosen
        int P = dPr - dX;           // decision variable start value
        
        for (; dX >= 0; dX--) // process each point in the line one at a time (just use dX)
        {
            
            canMove = canWalkOn[map[Ax][Ay]];
            
            if (canSwimIn[map[Ax][Ay]])
                if (in_QuantityOf_s(c, kRaft) > 0)
                    canMove = true;
            
            if (canMove == false)
                return;
            
            creature[c].pathRow[j] = Ax;
            
            creature[c].pathCol[j] = Ay;
            
            creature[c].pathPtr = 1;
            
            j++;
            
            if (j >= kMaxPath)
                return;
            
            if (P > 0) // is the pixel going right AND up?
            {
                Ax += Xincr; // increment indep}ent variable
                Ay += Yincr; // increment dep}ent variable
                P += dPru;   // increment decision (for up)
            }
            else // is the pixel just going right?
            {
                Ax += Xincr; // increment indep}ent variable
                P += dPr;    // increment decision (for right)
            }
        }
    }
    else // if Y is the indep}ent variable
    {
        int dPr = dX << 1;          // amount to increment decision if right is chosen (always)
        int dPru = dPr - (dY << 1); // amount to increment decision if up is chosen
        int P = dPr - dY;           // decision variable start value
        
        for (; dY >= 0; dY--) // process each point in the line one at a time (just use dY)
        {
            
            canMove = canWalkOn[map[Ax][Ay]];
            
            if (doorway[map[Ax][Ay]])
                canMove = true;
            
            if (canSwimIn[map[Ax][Ay]])
                if (in_QuantityOf_s(c, kRaft) > 0)
                    canMove = true;
            
            if (canMove == false)
                return;
            
            creature[c].pathRow[j] = Ax;
            
            creature[c].pathCol[j] = Ay;
            
            creature[c].pathPtr = 1;
            
            j++;
            
            if (j >= kMaxPath)
                return;
            
            if (P > 0) // is the pixel going up AND right?
            {
                Ax += Xincr; // increment dep}ent variable
                Ay += Yincr; // increment indep}ent variable
                P += dPru;   // increment decision (for up)
            }
            else // is the pixel just going up?
            {
                Ay += Yincr; // increment indep}ent variable
                P += dPr;    // increment decision (for right)
            }
        }
    }
    
    return;
}

// ----------------------------------------------------------------- //
TBoolean cr_ViewBlocked(int Ax, int Ay, int Bx, int By)
// ----------------------------------------------------------------- //

{
    //------------------------------------------------------------------------
    // INITIALIZE THE COMPONENTS OF THE ALGORITHM THAT ARE NOT AFFECTED BY THE
    // SLOPE OR DIRECTION OF THE LINE
    //------------------------------------------------------------------------
    int dX = abs(Bx - Ax); // store the change in X and Y of the line EndPoints
    int dY = abs(By - Ay);
    
    int Sx = Ax;
    int Sy = Ay;
    //------------------------------------------------------------------------
    // DETERMINE "DIRECTIONS" TO INCREMENT X AND Y (REGARDLESS OF DECISION)
    //------------------------------------------------------------------------
    int Xincr, Yincr;
    
    if (Ax > Bx)
    {
        Xincr = -1;
    }
    else
    {
        Xincr = 1;
    } // which direction in X?
    
    if (Ay > By)
    {
        Yincr = -1;
    }
    else
    {
        Yincr = 1;
    } // which direction in Y?
    
    //------------------------------------------------------------------------
    // DETERMINE INDEP}ENT VARIABLE (ONE THAT ALWAYS INCREMENTS BY 1 (OR -1) )
    // AND INITIATE APPROPRIATE LINE DRAWING ROUTINE (BASED ON FIRST OCTANT
    // ALWAYS). THE X AND Y'S MAY BE FLIPPED IF Y IS THE INDEP}ENT VARIABLE.
    //------------------------------------------------------------------------
    if (dX >= dY) // if X is the indep}ent variable
    {
        int dPr = dY << 1;          // amount to increment decision if right is chosen (always)
        int dPru = dPr - (dX << 1); // amount to increment decision if up is chosen
        int P = dPr - dX;           // decision variable start value
        
        for (; dX >= 0; dX--) // process each point in the line one at a time (just use dX)
        {
            
            if ((canWalkOn[map[Ax][Ay]] == false) && (canSwimIn[map[Ax][Ay]] == false) && (obstacle[map[Ax][Ay]]))
                return (true);
            
            if (gmProp[containerID[containerMap[Ax][Ay]]])
                return (true);
            
            if (!((Ax == Bx) && (Ay == By)))
                if ((doorway[map[Ax][Ay]]) && ((Sx != Ax) || (Sy != Ay)))
                    return (true);
            
            if (P > 0) // is the pixel going right AND up?
            {
                Ax += Xincr; // increment indep}ent variable
                Ay += Yincr; // increment dep}ent variable
                P += dPru;   // increment decision (for up)
            }
            else // is the pixel just going right?
            {
                Ax += Xincr; // increment indep}ent variable
                P += dPr;    // increment decision (for right)
            }
        }
    }
    else // if Y is the indep}ent variable
    {
        int dPr = dX << 1;          // amount to increment decision if right is chosen (always)
        int dPru = dPr - (dY << 1); // amount to increment decision if up is chosen
        int P = dPr - dY;           // decision variable start value
        
        for (; dY >= 0; dY--) // process each point in the line one at a time (just use dY)
        {
            
            if ((canWalkOn[map[Ax][Ay]] == false) && (canSwimIn[map[Ax][Ay]] == false) && (obstacle[map[Ax][Ay]]))
                return (true);
            
            if (gmProp[containerID[containerMap[Ax][Ay]]])
                return (true);
            
            if (!((Ax == Bx) && (Ay == By)))
                if ((doorway[map[Ax][Ay]]) && ((Sx != Ax) || (Sy != Ay)))
                    return (true);
            
            if (P > 0) // is the pixel going up AND right?
            {
                Ax += Xincr; // increment dep}ent variable
                Ay += Yincr; // increment indep}ent variable
                P += dPru;   // increment decision (for up)
            }
            else // is the pixel just going up?
            {
                Ay += Yincr; // increment indep}ent variable
                P += dPr;    // increment decision (for right)
            }
        }
    }
    
    return (false);
}

// ----------------------------------------------------------------- //
int cr_DistanceBetween(int c1, int c2)
// ----------------------------------------------------------------- //

{
    int rowDist;
    int colDist;
    
    rowDist = fabs(creature[c1].row - creature[c2].row);
    colDist = fabs(creature[c1].col - creature[c2].col);
    
    if (rowDist > colDist)
        return (rowDist);
    else
        return (colDist);
}

// ----------------------------------------------------------------- //
int cr_DistanceFrom(int c, int row, int col)
// ----------------------------------------------------------------- //

{
    int rowDist;
    int colDist;
    
    rowDist = fabs(row - creature[c].row);
    colDist = fabs(col - creature[c].col);
    
    if (rowDist > colDist)
        return (rowDist);
    else
        return (colDist);
}

// ----------------------------------------------------------------- //
int cr_RealDistanceFrom(int c, int row, int col)
// ----------------------------------------------------------------- //

{
    
    return (((row - creature[c].row) * (row - creature[c].row)) + ((col - creature[c].col) * (col - creature[c].col)));
}

// ----------------------------------------------------------------- //
void cr_setDieTime(int c, unsigned long theTime)
// ----------------------------------------------------------------- //

{
    
    if (creature[c].dieTime == 0)
        creature[c].dieTime = theTime;
}

// ----------------------------------------------------------------- //
TBoolean cr_AdjacentSpotInDomain(int row, int col, int domain)
// ----------------------------------------------------------------- //

{
    
    if ((domain == kWater) || (domain == kAir))
    {
        if (canSwimIn[map[row - 1][col - 1]])
            return (true);
        
        if (canSwimIn[map[row - 1][col]])
            return (true);
        
        if (canSwimIn[map[row - 1][col + 1]])
            return (true);
        
        if (canSwimIn[map[row][col - 1]])
            return (true);
        
        if (canSwimIn[map[row][col + 1]])
            return (true);
        
        if (canSwimIn[map[row + 1][col - 1]])
            return (true);
        
        if (canSwimIn[map[row + 1][col]])
            return (true);
        
        if (canSwimIn[map[row + 1][col + 1]])
            return (true);
    }
    
    if ((domain == kLand) || (domain == kAir))
    {
        if (canWalkOn[map[row - 1][col - 1]])
            return (true);
        
        if (canWalkOn[map[row - 1][col]])
            return (true);
        
        if (canWalkOn[map[row - 1][col + 1]])
            return (true);
        
        if (canWalkOn[map[row][col - 1]])
            return (true);
        
        if (canWalkOn[map[row][col + 1]])
            return (true);
        
        if (canWalkOn[map[row + 1][col - 1]])
            return (true);
        
        if (canWalkOn[map[row + 1][col]])
            return (true);
        
        if (canWalkOn[map[row + 1][col + 1]])
            return (true);
    }
    
    return (false);
}

/*
 // ----------------------------------------------------------------- //
 void cr_GetSpotAwayFromHuman(int c, int *stepX, int *stepY)
 // ----------------------------------------------------------------- //
 
 {
 int                 row;
 int                 col;
 int                 sx[8];
 int                 sy[8];
 int                 sp=-1;
 int                 r;
 
 row=creature[c].row;
 col=creature[c].col;
 
 *stepX=0;
 *stepY=0;
 
 if (creatureMap[row-1][col-1]==0)
 if (cr_InDomain(c, (row-1), (col-1)))
 if (cr_AdjacentSpotHasHuman((row-1), (col-1))==false)
 {
 sp++;
 sx[sp]=-1;
 sy[sp]=-1;
 // *stepX=-1;
 // *stepY=-1;
 //return;
 }
 
 if (creatureMap[row-1][col]==0)
 if (cr_InDomain(c, (row-1), (col)))
 if (cr_AdjacentSpotHasHuman((row-1), (col))==false)
 {
 sp++;
 sx[sp]=-1;
 sy[sp]=0;
 // *stepX=-1;
 // *stepY=0;
 //return;
 }
 
 if (creatureMap[row-1][col+1]==0)
 if (cr_InDomain(c, (row-1), (col+1)))
 if (cr_AdjacentSpotHasHuman((row-1), (col+1))==false)
 {
 sp++;
 sx[sp]=-1;
 sy[sp]=1;
 // *stepX=-1;
 // *stepY=1;
 //return;
 }
 
 if (creatureMap[row][col-1]==0)
 if (cr_InDomain(c, (row), (col-1)))
 if (cr_AdjacentSpotHasHuman((row), (col-1))==false)
 {
 sp++;
 sx[sp]=0;
 sy[sp]=-1;
 // *stepX=0;
 // *stepY=-1;
 //return;
 }
 
 if (creatureMap[row][col+1]==0)
 if (cr_InDomain(c, (row), (col+1)))
 if (cr_AdjacentSpotHasHuman((row), (col+1))==false)
 {
 sp++;
 sx[sp]=0;
 sy[sp]=1;
 // *stepX=0;
 // *stepY=1;
 //return;
 }
 
 if (creatureMap[row+1][col-1]==0)
 if (cr_InDomain(c, (row+1), (col-1)))
 if (cr_AdjacentSpotHasHuman((row+1), (col-1))==false)
 {
 sp++;
 sx[sp]=1;
 sy[sp]=-1;
 // *stepX=1;
 // *stepY=-1;
 //return;
 }
 
 if (creatureMap[row+1][col]==0)
 if (cr_InDomain(c, (row+1), (col)))
 if (cr_AdjacentSpotHasHuman((row+1), (col))==false)
 {
 sp++;
 sx[sp]=1;
 sy[sp]=0;
 // *stepX=1;
 // *stepY=0;
 //return;
 }
 
 if (creatureMap[row+1][col+1]==0)
 if (cr_InDomain(c, (row+1), (col+1)))
 if (cr_AdjacentSpotHasHuman((row+1), (col+1))==false)
 {
 sp++;
 sx[sp]=1;
 sy[sp]=1;
 // *stepX=1;
 // *stepY=1;
 //return;
 }
 
 if (sp>=0)
 {
 r=tb_Rnd(0,sp);
 *stepX=sx[r];
 *stepY=sx[r];
 }
 
 }
 */
// ----------------------------------------------------------------- //
TBoolean cr_AdjacentSpotHasHuman(int row, int col)
// ----------------------------------------------------------------- //

{
    // 02/05/05 - NPCs will move if there's a stealthed or hidden human near
    
    if (creatureMap[row - 1][col - 1] != 0)
        if (creature[creatureMap[row - 1][col - 1]].id == kHuman && creature[creatureMap[row - 1][col - 1]].hiding == false && player[creature[creatureMap[row - 1][col - 1]].playerIndex].stealth == false)
            return (true);
    
    if (creatureMap[row - 1][col] != 0)
        if (creature[creatureMap[row - 1][col]].id == kHuman && creature[creatureMap[row - 1][col]].hiding == false && player[creature[creatureMap[row - 1][col]].playerIndex].stealth == false)
            return (true);
    
    if (creatureMap[row - 1][col + 1] != 0)
        if (creature[creatureMap[row - 1][col + 1]].id == kHuman && creature[creatureMap[row - 1][col + 1]].hiding == false && player[creature[creatureMap[row - 1][col + 1]].playerIndex].stealth == false)
            return (true);
    
    if (creatureMap[row][col - 1] != 0)
        if (creature[creatureMap[row][col - 1]].id == kHuman && creature[creatureMap[row][col - 1]].hiding == false && player[creature[creatureMap[row][col - 1]].playerIndex].stealth == false)
            return (true);
    
    if (creatureMap[row][col + 1] != 0)
        if (creature[creatureMap[row][col + 1]].id == kHuman && creature[creatureMap[row][col + 1]].hiding == false && player[creature[creatureMap[row][col + 1]].playerIndex].stealth == false)
            return (true);
    
    if (creatureMap[row + 1][col - 1] != 0)
        if (creature[creatureMap[row + 1][col - 1]].id == kHuman && creature[creatureMap[row + 1][col - 1]].hiding == false && player[creature[creatureMap[row + 1][col - 1]].playerIndex].stealth == false)
            return (true);
    
    if (creatureMap[row + 1][col] != 0)
        if (creature[creatureMap[row + 1][col]].id == kHuman && creature[creatureMap[row + 1][col]].hiding == false && player[creature[creatureMap[row + 1][col]].playerIndex].stealth == false)
            return (true);
    
    if (creatureMap[row + 1][col + 1] != 0)
        if (creature[creatureMap[row + 1][col + 1]].id == kHuman && creature[creatureMap[row + 1][col + 1]].hiding == false && player[creature[creatureMap[row + 1][col + 1]].playerIndex].stealth == false)
            return (true);
    
    return (false);
    
    /*
     if (creatureMap[row-1][col-1]!=0)
     if ((creature[creatureMap[row-1][col-1]].id==kHuman) || (creature[creatureMap[row-1][col-1]].master!=0))    return (true);
     
     if (creatureMap[row-1][col]!=0)
     if ((creature[creatureMap[row-1][col]].id==kHuman) || (creature[creatureMap[row-1][col]].master!=0))        return (true);
     
     if (creatureMap[row-1][col+1]!=0)
     if ((creature[creatureMap[row-1][col+1]].id==kHuman) || (creature[creatureMap[row-1][col+1]].master!=0))    return (true);
     
     if (creatureMap[row][col-1]!=0)
     if ((creature[creatureMap[row][col-1]].id==kHuman) || (creature[creatureMap[row][col-1]].master!=0))        return (true);
     
     if (creatureMap[row][col+1]!=0)
     if ((creature[creatureMap[row][col+1]].id==kHuman) || (creature[creatureMap[row][col+1]].master!=0))        return (true);
     
     if (creatureMap[row+1][col-1]!=0)
     if ((creature[creatureMap[row+1][col-1]].id==kHuman) || (creature[creatureMap[row+1][col-1]].master!=0))    return (true);
     
     if (creatureMap[row+1][col]!=0)
     if ((creature[creatureMap[row+1][col]].id==kHuman) || (creature[creatureMap[row+1][col]].master!=0))        return (true);
     
     if (creatureMap[row+1][col+1]!=0)
     if ((creature[creatureMap[row+1][col+1]].id==kHuman) || (creature[creatureMap[row+1][col+1]].master!=0))    return (true);
     
     return (false);
     */
}

// ----------------------------------------------------------------- //
TBoolean cr_AdjacentSpotHasNPCHuman(int row, int col)
// ----------------------------------------------------------------- //

{
    int theId = 0;
    
    if (creatureMap[row - 1][col - 1] != 0)
        if (creature[creatureMap[row - 1][col - 1]].npcIndex != 0)
            return (true);
    
    if (creatureMap[row - 1][col] != 0)
        if (creature[creatureMap[row - 1][col]].npcIndex != 0)
            return (true);
    
    if (creatureMap[row - 1][col + 1] != 0)
        if (creature[creatureMap[row - 1][col + 1]].npcIndex != 0)
            return (true);
    
    if (creatureMap[row][col - 1] != 0)
        if (creature[creatureMap[row][col - 1]].npcIndex != 0)
            return (true);
    
    if (creatureMap[row][col + 1] != 0)
        if (creature[creatureMap[row - 1][col + 1]].npcIndex != 0)
            return (true);
    
    if (creatureMap[row + 1][col - 1] != 0)
        if (creature[creatureMap[row + 1][col - 1]].npcIndex != 0)
            return (true);
    
    if (creatureMap[row + 1][col] != 0)
        if (creature[creatureMap[row + 1][col]].npcIndex != 0)
            return (true);
    
    if (creatureMap[row + 1][col + 1] != 0)
        if (creature[creatureMap[row + 1][col + 1]].npcIndex != 0)
            return (true);
    
    return (false);
}

/********************************************************************************
 * DISPLAY DEFINES
 ********************************************************************************/
TBoolean cr_LowMorale(int c)
{
    // Initialise property
    float lowHealth;
    
    // Calculate low health
    lowHealth = tb_Round(((float)creatureInfo[creature[c].id].maxHitPoints / 3.0));
    
    // No longer cornered if max hit points
    if (creature[c].hitPoints >= creatureInfo[creature[c].id].maxHitPoints)
    {
        creature[c].cornered = false;
    }
    
    // Cornered creatures always attack back
    if (creature[c].cornered)
    {
        return false;
    }
    
    // Wounded pets always run off, regardless of their type
    if (creature[c].master == 0 && creature[c].wounded)
    {
        return true;
    }
    
    // Guards never run away
    if (creature[c].npcIndex != 0 && npc[creature[c].npcIndex].type == kNPCGuard)
    {
        return false;
    }
    
    // A non-mobile creature can't run away
    if (creatureInfo[creature[c].id].mobile == false)
    {
        return false;
    }
    
    // High morale creatures don't run away
    if (creatureInfo[creature[c].id].highMorale == true)
    {
        return false;
    }
    
    // Low level creatures that aren't in any of the above, should run away
    if (creature[c].hitPoints < lowHealth)
    {
        return true;
    }
    
    return false;
}

// ----------------------------------------------------------------- //
void cr_ClearAttackTarget(int i)
// ----------------------------------------------------------------- //

{
    int j;
    
    if (i == 0)
        return;
    
    for (j = 0; j < kMaxCreatures; j++)
        if (creature[j].id != 0)
            if (creature[j].attackTarget == i)
            {
                creature[j].attackTarget = 0;
                creature[j].possibleTarget = 0;
                creature[j].nextStrikeTime = 0;
                creature[j].numberOfStrikes = 0;
                creature[j].trackRow = 0;
                creature[j].trackCol = 0;
                creature[j].tracking = false;
            }
}

// ----------------------------------------------------------------- //
void cr_GetTrackingMove(int i, int *row, int *col)
// ----------------------------------------------------------------- //

{
    int rowDir = 0;
    int colDir = 0;
    
    rowDir = creature[i].nextTrackRow - creature[i].row;
    colDir = creature[i].nextTrackCol - creature[i].col;
    
    *row = rowDir;
    *col = colDir;
}

// ----------------------------------------------------------------- //
int cr_AttackRange(int c)
// ----------------------------------------------------------------- //

{
    
    if (creature[c].playerIndex != 0)
    {
        if (player[creature[c].playerIndex].arm[kRightHand] == 0)
            return (1);
        else
            return (itemList[creature[c].inventory[player[creature[c].playerIndex].arm[kRightHand]].itemID].weaponRange);
    }
    else
    {
        return (creatureInfo[creature[c].id].attackRange);
    }
}

/********************************************************************************
 * Creature casts a magic attack - Bobley 31/05/2020
 ********************************************************************************/
void cr_MagicAttack(unsigned long currentTime, int self, int target)
{
    int value = 0;
    
    // Verify if player or creature
    if (creature[self].playerIndex != 0)
    {
        return;
    }
    
    // Verify attack time
    if (creature[self].nextMagicAttackTime > currentTime)
    {
        return;
    }
    
    // Adjust the time
    creature[self].nextMagicAttackTime = currentTime + creatureInfo[creature[self].id].magicalAttackSpeed;
    
    // Check if spell must be skipped
    if (creature[self].skipSpell > 0)
    {
        creature[self].skipSpell--;
        return;
    }
    
    // Self heal
    if ((creature[self].hitPoints < creatureInfo[creature[self].id].selfhealTrigger) && (tb_Rnd(1, 100) <= creatureInfo[creature[self].id].selfhealChance))
    {
        sk_CastSpellOnCreature(self, self, kCreatureHealSpell, -1, false, &value);
        return;
    }
    
    // Self detoxify
    if ((creature[self].poison > 0) && (tb_Rnd(1, 100) <= creatureInfo[creature[self].id].selfDetoxifyChance))
    {
        sk_CastSpellOnCreature(self, self, kGreaterDetoxifySpell, -1, false, &value);
        return;
    }
    
    // Cast an offensive spell
    if (cr_CastCreatureSpell(self, target))
    {
        // Stop a hiding creature
        if (creature[target].hiding)
        {
            creature[target].hiding = false;
        }
        
        // Set attack motion
        creature[self].nextStrikeTime = currentTime;
        creature[self].numberOfStrikes = 4;
        creature[self].strikePose = 1;
    }
}

// ----------------------------------------------------------------- //
TBoolean cr_ObstacleBetween2(int creatureId, int x0, int y0, int x1, int y1, int domain, int *d, int c1, int c2, TBoolean fire)
// ----------------------------------------------------------------- //

{
    int dy = y1 - y0;
    int dx = x1 - x0;
    int stepx, stepy;
    int Sx = x0;
    int Sy = y0;
    int ladderIndex;
    
    if (dy < 0)
    {
        dy = -dy;
        stepy = -1;
    }
    else
    {
        stepy = 1;
    }
    
    if (dx < 0)
    {
        dx = -dx;
        stepx = -1;
    }
    else
    {
        stepx = 1;
    }
    
    dy <<= 1;
    
    dx <<= 1;
    
    *d = 1;
    
    if (containerMap[x0][y0] != 0)
        if (gmProp[containerID[containerMap[x0][y0]]])
            return (true);
    
    if ((canWalkOn[map[x0][y0]] == false) && (canSwimIn[map[x0][y0]] == false))
        return (true);
    
    if ((canWalkOn[map[x0][y0]]) && (domain == kWater))
        return (true);
    
    if ((canSwimIn[map[x0][y0]]) && (domain == kLand))
        return (true);
    
    if (!(((x0 == Sx) && (y0 == Sy)) || ((x0 == x1) && (y0 == y1))))
        if (creatureMap[x0][y0] != 0)
            return (true);
    
    if (creature[creatureId].playerIndex == 0)
    {
        for (ladderIndex = 1; ladderIndex < kMaxLadders; ladderIndex++)
        {
            if (ladderJump[ladderIndex].sRow == x0 && ladderJump[ladderIndex].sCol == y0)
            {
                return true;
            }
        }
    }
    
    if (creatureMap[x0][y0] != 0)
    {
        if (c2 != 0)
        {
            if (!((creatureMap[x0][y0] == c1) || (creatureMap[x0][y0] == c2)))
                return (true);
        }
        else if (creatureMap[x0][y0] != c1)
            return (true);
    }
    
    if (fxMap[x0][y0] != 0)
        if (serverFX[fxMap[x0][y0]] == kFireField)
            if (!fire)
                if (creatureMap[x0][y0] == 0)
                    return (true);
    
    if (dx > dy)
    {
        int fraction = dy - (dx >> 1);
        fi_StartDebugTimer();
        
        while (x0 != x1)
        {
            fi_CheckDebugTimer((char *)"cr_ObstacleBetween2 A");
            
            if (fraction >= 0)
            {
                y0 += stepy;
                fraction -= dx;
            }
            
            x0 += stepx;
            
            fraction += dy;
            
            if (containerMap[x0][y0] != 0)
                if (gmProp[containerID[containerMap[x0][y0]]])
                    return (true);
            
            if ((canWalkOn[map[x0][y0]] == false) && (canSwimIn[map[x0][y0]] == false))
                return (true);
            
            if ((canWalkOn[map[x0][y0]]) && (domain == kWater))
                return (true);
            
            if ((canSwimIn[map[x0][y0]]) && (domain == kLand))
                return (true);
            
            if (creatureMap[x0][y0] != 0)
            {
                if (c2 != 0)
                {
                    if (!((creatureMap[x0][y0] == c1) || (creatureMap[x0][y0] == c2)))
                        return (true);
                }
                else if (creatureMap[x0][y0] != c1)
                    return (true);
            }
            
            if (creature[creatureId].playerIndex == 0)
            {
                for (ladderIndex = 1; ladderIndex < kMaxLadders; ladderIndex++)
                {
                    if (ladderJump[ladderIndex].sRow == x0 && ladderJump[ladderIndex].sCol == y0)
                    {
                        return true;
                    }
                }
            }
            
            if (fxMap[x0][y0] != 0)
                if (serverFX[fxMap[x0][y0]] == kFireField)
                    if (!fire)
                        if (creatureMap[x0][y0] == 0)
                            return (true);
            
            (*d)++;
        }
    }
    else
    {
        int fraction = dx - (dy >> 1);
        fi_StartDebugTimer();
        
        while (y0 != y1)
        {
            fi_CheckDebugTimer((char *)"cr_ObstacleBetween2 B");
            
            if (fraction >= 0)
            {
                x0 += stepx;
                fraction -= dy;
            }
            
            y0 += stepy;
            
            fraction += dx;
            
            if (containerMap[x0][y0] != 0)
                if (gmProp[containerID[containerMap[x0][y0]]])
                    return (true);
            
            if ((canWalkOn[map[x0][y0]] == false) && (canSwimIn[map[x0][y0]] == false))
                return (true);
            
            if ((canWalkOn[map[x0][y0]]) && (domain == kWater))
                return (true);
            
            if ((canSwimIn[map[x0][y0]]) && (domain == kLand))
                return (true);
            
            if (creature[creatureId].playerIndex == 0)
            {
                for (ladderIndex = 1; ladderIndex < kMaxLadders; ladderIndex++)
                {
                    if (ladderJump[ladderIndex].sRow == x0 && ladderJump[ladderIndex].sCol == y0)
                    {
                        return true;
                    }
                }
            }
            
            if (creatureMap[x0][y0] != 0)
            {
                if (c2 != 0)
                {
                    if (!((creatureMap[x0][y0] == c1) || (creatureMap[x0][y0] == c2)))
                        return (true);
                }
                else if (creatureMap[x0][y0] != c1)
                    return (true);
            }
            
            if (fxMap[x0][y0] != 0)
                if (serverFX[fxMap[x0][y0]] == kFireField)
                    if (!fire)
                        if (creatureMap[x0][y0] == 0)
                            return (true);
            
            (*d)++;
        }
    }
    
    return (false);
}

// ----------------------------------------------------------------- //
void cr_CreatePath2(int x0, int y0, int x1, int y1)
// ----------------------------------------------------------------- //

{
    int dy = y1 - y0;
    int dx = x1 - x0;
    int stepx, stepy;
    int count = 0;
    
    if (dy < 0)
    {
        dy = -dy;
        stepy = -1;
    }
    else
    {
        stepy = 1;
    }
    
    if (dx < 0)
    {
        dx = -dx;
        stepx = -1;
    }
    else
    {
        stepx = 1;
    }
    
    dy <<= 1; // dy is now 2*dy
    
    dx <<= 1; // dx is now 2*dx
    
    // pathRow[pathPtr]=x0;
    // pathCol[pathPtr]=y0;
    // pathPtr++;
    count++;
    
    if (dx > dy)
    {
        int fraction = dy - (dx >> 1); // same as 2*dy - dx
        fi_StartDebugTimer();
        
        while (x0 != x1)
        {
            fi_CheckDebugTimer((char *)"cr_CreatePath2 A");
            
            if (fraction >= 0)
            {
                y0 += stepy;
                fraction -= dx; // same as fraction -= 2*dx
            }
            
            x0 += stepx;
            
            fraction += dy; // same as fraction -= 2*dy
            
            pathRow = x0;
            pathCol = y0;
            count++;
            
            if (count >= 2)
                return;
            
            // pathRow[pathPtr]=x0;
            // pathCol[pathPtr]=y0;
            // pathPtr++;
            // if (pathPtr>=2)
            return;
        }
    }
    else
    {
        int fraction = dx - (dy >> 1);
        fi_StartDebugTimer();
        
        while (y0 != y1)
        {
            fi_CheckDebugTimer((char *)"cr_CreatePath2 B");
            
            if (fraction >= 0)
            {
                x0 += stepx;
                fraction -= dy;
            }
            
            y0 += stepy;
            
            fraction += dx;
            
            pathRow = x0;
            pathCol = y0;
            count++;
            
            if (count >= 2)
                return;
            
            // pathRow[pathPtr]=x0;
            // pathCol[pathPtr]=y0;
            // pathPtr++;
            // if (pathPtr>=2)
            return;
        }
    }
}

// ----------------------------------------------------------------- //
TBoolean cr_BuildAttackPath(int s, int d, int *stepX, int *stepY)
// ----------------------------------------------------------------- //

{
    // int             j;
    int row;
    int col;
    int row2;
    int col2;
    int d1;
    int d2;
    // int             d3;
    int minDistance;
    int bestX1;
    int bestY1;
    int bestX2;
    int bestY2;
    // int             bestX3;
    // int             bestY3;
    int firstRow;
    int lastRow;
    int firstCol;
    int lastCol;
    int startRow;
    int startCol;
    int endRow;
    int endCol;
    int firstRow2;
    int lastRow2;
    int firstCol2;
    int lastCol2;
    int range;
    int range2;
    int minDist;
    int r;
    int c;
    
    *stepX = 0;
    *stepY = 0;
    
#ifdef _REFRESHTEST
    fi_WriteToErrorLog("buildpath Entry");
#endif
    
    if (creature[d].hiding) {
        if (creatureInfo[creature[s].id].maxMagicPoints == 0)
        {
            if ((creature[s].playerIndex == 0) && (creature[d].playerIndex != 0))
                tx_CreatureTalkText(s, d, kJustHidTalk);
            
            return (false);
        }
        else {
            return (true);
        }
    }
    
    if (creature[d].playerIndex != 0 && pl_AuthorizedTo(d, kRegularPlayer) && player[creature[d].playerIndex].stealth)
    {
        if (creature[s].playerIndex == 0)
            tx_CreatureTalkText(s, d, kJustHidTalk);
        
        return (false);
    }
    
    if (creatureInfo[creature[s].id].mobile == false)
        return (false);
    
    startRow = creature[s].row;
    
    startCol = creature[s].col;
    
    endRow = creature[d].row;
    
    endCol = creature[d].col;
    
    minDist = 1000;
    
    if (creatureInfo[creature[s].id].domain == kLand)
    {
        for (r = (-creatureInfo[creature[s].id].attackRange); r <= creatureInfo[creature[s].id].attackRange; r++)
            for (c = (-creatureInfo[creature[s].id].attackRange); c <= creatureInfo[creature[s].id].attackRange; c++)
            {
                int targetRow = r + creature[d].row;
                int targetCol = c + creature[d].col;
                if (targetRow < 0 || targetRow >= kMapHeight || targetCol < 0 || targetCol >= kMapWidth)
                    continue;
                if (canWalkOn[map[targetRow][targetCol]])
                    if (creatureMap[targetRow][targetCol] == 0)
                        if (cr_DistanceFrom(s, targetRow, targetCol) < minDist)
                            if (cr_ObstacleBetween2(s, targetRow, targetCol, endRow, endCol, creatureInfo[creature[s].id].domain, &d1, s, d, (cr_ImmuneToFF(creature[s].id) || creatureInfo[creature[s].id].fire)) == false)
                            {
                                minDist = cr_DistanceFrom(s, targetRow, targetCol);
                                endRow = targetRow;
                                endCol = targetCol;
                            }
            }
    }
    else if (creatureInfo[creature[s].id].domain == kWater)
    {
        for (r = (-creatureInfo[creature[s].id].attackRange); r <= creatureInfo[creature[s].id].attackRange; r++)
            for (c = (-creatureInfo[creature[s].id].attackRange); c <= creatureInfo[creature[s].id].attackRange; c++)
            {
                int targetRow = r + creature[d].row;
                int targetCol = c + creature[d].col;
                if (targetRow < 0 || targetRow >= kMapHeight || targetCol < 0 || targetCol >= kMapWidth)
                    continue;
                if (canSwimIn[map[targetRow][targetCol]])
                    if (creatureMap[targetRow][targetCol] == 0)
                        if (cr_DistanceFrom(s, targetRow, targetCol) < minDist)
                            if (cr_ObstacleBetween2(s, targetRow, targetCol, endRow, endCol, creatureInfo[creature[s].id].domain, &d1, s, d, (cr_ImmuneToFF(creature[s].id) || creatureInfo[creature[s].id].fire)) == false)
                            {
                                minDist = cr_DistanceFrom(s, targetRow, targetCol);
                                endRow = targetRow;
                                endCol = targetCol;
                            }
            }
    }
    
    if (cr_ObstacleBetween2(s, startRow, startCol, endRow, endCol, creatureInfo[creature[s].id].domain, &d1, s, d, (cr_ImmuneToFF(creature[s].id) || creatureInfo[creature[s].id].fire)) == false)
    {
        cr_CreatePath2(startRow, startCol, endRow, endCol);
        *stepX = pathRow;
        *stepY = pathCol;
        return (true);
    }
    
    bestX1 = 0;
    
    bestY1 = 0;
    bestX2 = 0;
    bestY2 = 0;
    // bestX3=0;
    // bestY3=0;
    minDistance = 1000;
    
    if (creatureInfo[creature[s].id].attackSound == kDragonAttack)
        range = 15;
    else if (creatureInfo[creature[s].id].maxIntelligence > 100)
        range = 8;
    else if (creatureInfo[creature[s].id].maxIntelligence > 50)
        range = 7;
    else if (creatureInfo[creature[s].id].maxIntelligence > 20)
        range = 6;
    else
        range = 5;
    
    firstRow2 = endRow - range;
    
    lastRow2 = endRow + range;
    
    firstCol2 = endCol - range;
    
    lastCol2 = endCol + range;
    
    if (firstRow2 < 0)
        firstRow2 = 0;
    
    if (lastRow2 >= kMapWidth)
        lastRow2 = kMapWidth - 1;
    
    if (firstCol2 < 0)
        firstCol2 = 0;
    
    if (lastCol2 >= kMapHeight)
        lastCol2 = kMapHeight - 1;
    
    for (row = firstRow2; row < lastRow2; row++)
        for (col = firstCol2; col < lastCol2; col++)
        {
            if (cr_ObstacleBetween2(s, startRow, startCol, row, col, creatureInfo[creature[s].id].domain, &d1, s, d, (cr_ImmuneToFF(creature[s].id) || creatureInfo[creature[s].id].fire)) == false)
                if (cr_ObstacleBetween2(s, row, col, endRow, endCol, creatureInfo[creature[s].id].domain, &d2, s, d, (cr_ImmuneToFF(creature[s].id) || creatureInfo[creature[s].id].fire)) == false)
                {
                    if ((d1 + d2) < minDistance)
                    {
                        bestX1 = startRow;
                        bestY1 = startCol;
                        bestX2 = row;
                        bestY2 = col;
                        // bestX3=endRow;
                        // bestY3=endCol;
                        minDistance = d1 + d2;
                    }
                }
        }
    
    if (minDistance < 1000)
    {
        cr_CreatePath2(bestX1, bestY1, bestX2, bestY2);
        
        *stepX = pathRow;
        *stepY = pathCol;
        return (true);
    }
    else
    {
        
        if (creatureInfo[creature[s].id].attackSound == kDragonAttack)
            range2 = 6;
        else if (creatureInfo[creature[s].id].maxIntelligence > 100)
            range2 = 5;
        else if (creatureInfo[creature[s].id].maxIntelligence > 50)
            range2 = 4;
        else if (creatureInfo[creature[s].id].maxIntelligence > 20)
            range2 = 3;
        else
            range2 = 2;
        
        firstRow = endRow - range2;
        
        lastRow = endRow + range2;
        
        firstCol = endCol - range2;
        
        lastCol = endCol + range2;
        
        if (firstRow < 0)
            firstRow = 0;
        
        if (lastRow >= kMapWidth)
            lastRow = kMapWidth - 1;
        
        if (firstCol < 0)
            firstCol = 0;
        
        if (lastCol >= kMapHeight)
            lastCol = kMapHeight - 1;
        
        for (row2 = firstRow; row2 < lastRow; row2++)
            for (col2 = firstCol; col2 < lastCol; col2++)
                if (cr_ObstacleBetween2(s, endRow, endCol, row2, col2, creatureInfo[creature[s].id].domain, &d1, s, d, (cr_ImmuneToFF(creature[s].id) || creatureInfo[creature[s].id].fire)) == false)
                {
                    
                    bestX1 = 0;
                    bestY1 = 0;
                    bestX2 = 0;
                    bestY2 = 0;
                    // bestX3=0;
                    // bestY3=0;
                    minDistance = 1000;
                    
                    firstRow2 = endRow - range;
                    lastRow2 = endRow + range;
                    firstCol2 = endCol - range;
                    lastCol2 = endCol + range;
                    
                    if (firstRow2 < 0)
                        firstRow2 = 0;
                    
                    if (lastRow2 >= kMapWidth)
                        lastRow2 = kMapWidth - 1;
                    
                    if (firstCol2 < 0)
                        firstCol2 = 0;
                    
                    if (lastCol2 >= kMapHeight)
                        lastCol2 = kMapHeight - 1;
                    
                    for (row = firstRow2; row < lastRow2; row++)
                        for (col = firstCol2; col < lastCol2; col++)
                            if (cr_ObstacleBetween2(s, startRow, startCol, row, col, creatureInfo[creature[s].id].domain, &d1, s, d, (cr_ImmuneToFF(creature[s].id) || creatureInfo[creature[s].id].fire)) == false)
                                if (cr_ObstacleBetween2(s, row, col, row2, col2, creatureInfo[creature[s].id].domain, &d2, s, d, (cr_ImmuneToFF(creature[s].id) || creatureInfo[creature[s].id].fire)) == false)
                                {
                                    if ((d1 + d2) < minDistance)
                                    {
                                        bestX1 = startRow;
                                        bestY1 = startCol;
                                        bestX2 = row;
                                        bestY2 = col;
                                        // bestX3=row2;
                                        // bestY3=col2;
                                        minDistance = d1 + d2;
                                    }
                                }
                    
                    if (minDistance < 1000)
                    {
                        cr_CreatePath2(bestX1, bestY1, bestX2, bestY2);
                        
                        *stepX = pathRow;
                        *stepY = pathCol;
                        return (true);
                    }
                }
    }
    
    *stepX = 0;
    
    *stepY = 0;
    return (false);
}

// ----------------------------------------------------------------- //
TBoolean cr_BuildPathTo(int s, int drow, int dcol, int *stepX, int *stepY)
// ----------------------------------------------------------------- //

{
    // int             j;
    int row;
    int col;
    int row2;
    int col2;
    int d1;
    int d2;
    // int             d3;
    int minDistance;
    int bestX1;
    int bestY1;
    int bestX2;
    int bestY2;
    // int             bestX3;
    // int             bestY3;
    int firstRow;
    int lastRow;
    int firstCol;
    int lastCol;
    int startRow;
    int startCol;
    int endRow;
    int endCol;
    int firstRow2;
    int lastRow2;
    int firstCol2;
    int lastCol2;
    
    *stepX = 0;
    *stepY = 0;
    
    startRow = creature[s].row;
    startCol = creature[s].col;
    
    endRow = drow;
    endCol = dcol;
    
    if (cr_ObstacleBetween2(s, startRow, startCol, endRow, endCol, creatureInfo[creature[s].id].domain, &d1, s, 0, (cr_ImmuneToFF(creature[s].id) || creatureInfo[creature[s].id].fire)) == false)
    {
        cr_CreatePath2(startRow, startCol, endRow, endCol);
        *stepX = pathRow;
        *stepY = pathCol;
        return (true);
    }
    
    bestX1 = 0;
    
    bestY1 = 0;
    bestX2 = 0;
    bestY2 = 0;
    // bestX3=0;
    // bestY3=0;
    minDistance = 1000;
    
    firstRow2 = endRow - 10;
    lastRow2 = endRow + 10;
    firstCol2 = endCol - 10;
    lastCol2 = endCol + 10;
    
    if (firstRow2 < 0)
        firstRow2 = 0;
    
    if (lastRow2 >= kMapWidth)
        lastRow2 = kMapWidth - 1;
    
    if (firstCol2 < 0)
        firstCol2 = 0;
    
    if (lastCol2 >= kMapHeight)
        lastCol2 = kMapHeight - 1;
    
    for (row = firstRow2; row < lastRow2; row++)
        for (col = firstCol2; col < lastCol2; col++)
        {
            if (cr_ObstacleBetween2(s, startRow, startCol, row, col, creatureInfo[creature[s].id].domain, &d1, s, 0, (cr_ImmuneToFF(creature[s].id) || creatureInfo[creature[s].id].fire)) == false)
                if (cr_ObstacleBetween2(s, row, col, endRow, endCol, creatureInfo[creature[s].id].domain, &d2, s, 0, (cr_ImmuneToFF(creature[s].id) || creatureInfo[creature[s].id].fire)) == false)
                {
                    if ((d1 + d2) < minDistance)
                    {
                        bestX1 = startRow;
                        bestY1 = startCol;
                        bestX2 = row;
                        bestY2 = col;
                        // bestX3=endRow;
                        // bestY3=endCol;
                        minDistance = d1 + d2;
                    }
                }
        }
    
    if (minDistance < 1000)
    {
        cr_CreatePath2(bestX1, bestY1, bestX2, bestY2);
        *stepX = pathRow;
        *stepY = pathCol;
        return (true);
    }
    else
    {
        firstRow = endRow - 3;
        lastRow = endRow + 3;
        firstCol = endCol - 3;
        lastCol = endCol + 3;
        
        if (firstRow < 0)
            firstRow = 0;
        
        if (lastRow >= kMapWidth)
            lastRow = kMapWidth - 1;
        
        if (firstCol < 0)
            firstCol = 0;
        
        if (lastCol >= kMapHeight)
            lastCol = kMapHeight - 1;
        
        for (row2 = firstRow; row2 < lastRow; row2++)
            for (col2 = firstCol; col2 < lastCol; col2++)
                if (cr_ObstacleBetween2(s, endRow, endCol, row2, col2, creatureInfo[creature[s].id].domain, &d1, s, 0, (cr_ImmuneToFF(creature[s].id) || creatureInfo[creature[s].id].fire)) == false)
                {
                    
                    bestX1 = 0;
                    bestY1 = 0;
                    bestX2 = 0;
                    bestY2 = 0;
                    // bestX3=0;
                    // bestY3=0;
                    minDistance = 1000;
                    
                    firstRow2 = endRow - 10;
                    lastRow2 = endRow + 10;
                    firstCol2 = endCol - 10;
                    lastCol2 = endCol + 10;
                    
                    if (firstRow2 < 0)
                        firstRow2 = 0;
                    
                    if (lastRow2 >= kMapWidth)
                        lastRow2 = kMapWidth - 1;
                    
                    if (firstCol2 < 0)
                        firstCol2 = 0;
                    
                    if (lastCol2 >= kMapHeight)
                        lastCol2 = kMapHeight - 1;
                    
                    for (row = firstRow2; row < lastRow2; row++)
                        for (col = firstCol2; col < lastCol2; col++)
                            if (cr_ObstacleBetween2(s, startRow, startCol, row, col, creatureInfo[creature[s].id].domain, &d1, s, 0, (cr_ImmuneToFF(creature[s].id) || creatureInfo[creature[s].id].fire)) == false)
                                if (cr_ObstacleBetween2(s, row, col, row2, col2, creatureInfo[creature[s].id].domain, &d2, s, 0, (cr_ImmuneToFF(creature[s].id) || creatureInfo[creature[s].id].fire)) == false)
                                {
                                    if ((d1 + d2) < minDistance)
                                    {
                                        bestX1 = startRow;
                                        bestY1 = startCol;
                                        bestX2 = row;
                                        bestY2 = col;
                                        // bestX3=row2;
                                        // bestY3=col2;
                                        minDistance = d1 + d2;
                                    }
                                }
                    
                    if (minDistance < 1000)
                    {
                        cr_CreatePath2(bestX1, bestY1, bestX2, bestY2);
                        *stepX = pathRow;
                        *stepY = pathCol;
                        return (true);
                    }
                }
    }
    
    *stepX = 0;
    
    *stepY = 0;
    return (false);
}

// ----------------------------------------------------------------- //
TBoolean cr_RustDamage(int c, int item) // mod 8/9 new function
// ----------------------------------------------------------------- //

{
    
    if (creature[c].id != kRustBeast)
        return (false);
    
    if (itemList[item].metal)
        return (true);
    
    return (false);
}

// ----------------------------------------------------------------- //
TBoolean cr_Attack(int c1, int c2)
// ----------------------------------------------------------------- //

{
    int dist;
    unsigned long currentTime;
    float damage;
    float condition;
    float anatomy;
    float proficiency;
    float strength;
    float dexterity;
    float total;
    float damageBonus;
    int weaponRange;
    int rowDelta;
    int colDelta;
    int opport;
    // int                                      spell;
    float resist;
    // float                                    Mresist;
    float weaponModifier;
    // int                                      cpt;
    int useSkill;
    int i;
    int slot;
    float attackerResist;
    float attackerDamage;
    // TBoolean              retailiate;
    TBoolean attackerMetal;
    TBoolean targetMetal;
    TBoolean magicSuccess;
    int rowDist;
    int colDist;
    // TBoolean              targetInTown;
    // TBoolean              attackerInTown;
    int loyaltyDamage;
    int master; // merge 7/17
    int j;      // merge 7/17
    int itemDamage;
    int defyChance, s;
    TBoolean macroing, found;
    int totalExp, expGained;
    // char               gainStr[kStringLength], gainStr2[kStringLength];
    float tmpExp, tmpExp2;
    int backstab = 0, crit;
    TBoolean critical = false, missed = false;
    int critChance;
    int anatLevel;  // Dave
    int meleeLevel; // Dave
    int archLevel;  // Dave
    int parrytest;
    int anatomytest;
    int anatomy1;
    char skillStr[kStringLength], temp[kStringLength], text[kStringLength];
    
    if (creature[c2].master != 0 && player[creature[c2].master].category != 5 && player[creature[c1].playerIndex].category != 5 && player[creature[c2].master].category != 8 && player[creature[c1].playerIndex].category != 8) // can't attack pet, unless its master is /evil or we ourselves are /evil
        if (creature[c1].playerIndex != 0)
            // if (!((player[creature[c1].playerIndex].category==1) || (player[creature[c1].playerIndex].category==5))) // merge 7/28
            if (pl_AuthorizedTo(c1, kAttackPets)) // put in carbon 11/27
                if (cr_BothInPVPZone(c1, c2) == false)
                {
                    creature[c1].attackTarget = 0;
                    creature[c1].possibleTarget = 0;
                    creature[c1].nextStrikeTime = 0;
                    creature[c1].numberOfStrikes = 0;
                    creature[c1].trackRow = 0;
                    creature[c1].trackCol = 0;
                    creature[c1].tracking = false;
                    return (false);
                }
    
    if (creature[c1].playerIndex != 0 && player[creature[c1].playerIndex].category != 5 && player[creature[c1].playerIndex].category != 8) // can't attack non thief human unless we are /evil
        if (creature[c2].playerIndex != 0)
            if (pl_IsThief(c2) == false)
                // if (!((player[c1].category==1) || (player[c1].category==5))) // merge 7/28
                if (pl_AuthorizedTo(c1, kAttackPlayers)) // put in carbon 11/27
                    if (cr_BothInPVPZone(c1, c2) == false)
                    {
                        creature[c1].attackTarget = 0;
                        creature[c1].nextStrikeTime = 0;
                        creature[c1].numberOfStrikes = 0;
                        creature[c1].trackRow = 0;
                        creature[c1].trackCol = 0;
                        creature[c1].tracking = false;
                        return (false);
                    }
    
    if (creature[c1].master != 0 && player[creature[c1].master].category != 5 && player[creature[c1].master].category != 8) // pet can't attack non thief human unless their master is /evil
        if (creature[c2].playerIndex != 0)
            if (pl_IsThief(c2) == false)
                // if (!((player[creature[c1].master].category==1) || (player[creature[c1].master].category==5))) // merge 7/28
                if (pl_AuthorizedTo(creature[c1].master, kPetCanAttackPlayers)) // put in carbon 11/27
                    if (cr_BothInPVPZone(c1, c2) == false)
                    {
                        creature[c1].attackTarget = 0;
                        creature[c1].nextStrikeTime = 0;
                        creature[c1].numberOfStrikes = 0;
                        creature[c1].trackRow = 0;
                        creature[c1].trackCol = 0;
                        creature[c1].tracking = false;
                        return (false);
                    }
    
    if (creature[c1].master != 0) // pet can't attack pet, unless their master is /evil or we are /evil 11/12 // gs put in carbon
        if (creature[c2].master != 0)
            if (player[creature[c1].master].category != 5 && player[creature[c1].master].category != 8)
                if (player[creature[c2].master].category != 5 && player[creature[c2].master].category != 8)
                    if (cr_BothInPVPZone(c1, c2) == false)
                    {
                        creature[c1].attackTarget = 0;
                        creature[c1].nextStrikeTime = 0;
                        creature[c1].numberOfStrikes = 0;
                        creature[c1].trackRow = 0;
                        creature[c1].trackCol = 0;
                        creature[c1].tracking = false;
                        return (false);
                    }
    
    if (creature[c2].id == 0) // creature target already dead
    {
        creature[c1].attackTarget = 0;
        creature[c1].nextStrikeTime = 0;
        creature[c1].numberOfStrikes = 0;
        creature[c1].trackRow = 0;
        creature[c1].trackCol = 0;
        creature[c1].tracking = false;
        return (false);
    }
    
    if (creature[c2].playerIndex != 0) // player target already dead
        if (player[creature[c2].playerIndex].dead)
        {
            if (creature[c1].playerIndex == 0)
                if (creature[c1].master == 0) // carbon
                    if (creature[c1].level < creatureInfo[creature[c1].id].creatureLevel * 2)
                        creature[c1].level++;
            
            creature[c1].attackTarget = 0;
            
            creature[c1].nextStrikeTime = 0;
            
            creature[c1].numberOfStrikes = 0;
            
            creature[c1].trackRow = 0;
            
            creature[c1].trackCol = 0;
            
            creature[c1].tracking = false;
            
            return (false);
        }
    
    if (creature[c1].playerIndex != 0) // ghost can't attack
        if (player[creature[c1].playerIndex].dead)
        {
            creature[c1].attackTarget = 0;
            creature[c1].nextStrikeTime = 0;
            creature[c1].numberOfStrikes = 0;
            creature[c1].trackRow = 0;
            creature[c1].trackCol = 0;
            creature[c1].tracking = false;
            return (false);
        }
    
    if (creature[c2].playerIndex != 0)
        if (creatureInfo[creature[c1].id].domain == kWater)
            if (creature[c2].attackTarget != c1)
                if (in_ItemEquipedServer(creature[c2].playerIndex, kNeptunesRing))
                {
                    creature[c1].attackTarget = 0;
                    creature[c1].nextStrikeTime = 0;
                    creature[c1].numberOfStrikes = 0;
                    creature[c1].trackRow = 0;
                    creature[c1].trackCol = 0;
                    creature[c1].tracking = false;
                    return (false);
                }
    
    if (creature[c2].playerIndex != 0)
        if ((creatureInfo[creature[c1].id].fire))
            if (creature[c2].attackTarget != c1)
                if (in_ItemEquipedServer(creature[c2].playerIndex, kHadesRing))
                {
                    creature[c1].attackTarget = 0;
                    creature[c1].nextStrikeTime = 0;
                    creature[c1].numberOfStrikes = 0;
                    creature[c1].trackRow = 0;
                    creature[c1].trackCol = 0;
                    creature[c1].tracking = false;
                    return (false);
                }
    
    if (creature[c2].playerIndex != 0)
        if ((creature[c1].id == kAirElemental) || (creature[c1].id == kWaterElemental) || (creature[c1].id == kPoisonElemental) || (creature[c1].id == kFireElemental) || (creature[c1].id == kEarthElemental) || (creature[c1].id == kStormElemental) || (creature[c1].id == kZephyr))
            if (creature[c2].attackTarget != c1)
                if (in_ItemEquipedServer(creature[c2].playerIndex, kElementalRing))
                {
                    creature[c1].attackTarget = 0;
                    creature[c1].nextStrikeTime = 0;
                    creature[c1].numberOfStrikes = 0;
                    creature[c1].trackRow = 0;
                    creature[c1].trackCol = 0;
                    creature[c1].tracking = false;
                    return (false);
                }
    
    if (creature[c2].playerIndex != 0)
        if ((creature[c1].id == kRedDraco) || (creature[c1].id == kIceDraco) || (creature[c1].id == kForestDraco) || (creature[c1].id == kBlackDraco) || (creature[c1].id == kSandDraco) || (creature[c1].id == kRedDragon) || (creature[c1].id == kIceDragon) || (creature[c1].id == kForestDragon) || (creature[c1].id == kBlackDragon) || (creature[c1].id == kAbyssDragon) || (creature[c1].id == kSandDragon))
            if (creature[c2].attackTarget != c1)
                if (in_ItemEquipedServer(creature[c2].playerIndex, kDragonStoneRing))
                {
                    creature[c1].attackTarget = 0;
                    creature[c1].nextStrikeTime = 0;
                    creature[c1].numberOfStrikes = 0;
                    creature[c1].trackRow = 0;
                    creature[c1].trackCol = 0;
                    creature[c1].tracking = false;
                    return (false);
                }
    
    if ((creature[c1].hiding) || (creature[c2].hiding)) // either hiding then stop attack
    {
        if ((creature[c1].playerIndex == 0) && (creature[c2].playerIndex != 0))
            tx_CreatureTalkText(c1, c2, kJustHidTalk);
        
        if ((creature[c1].playerIndex != 0) || (creatureInfo[creature[c1].id].maxMagicPoints == 0))
        {
            creature[c1].attackTarget = 0;
            creature[c1].nextStrikeTime = 0;
            creature[c1].numberOfStrikes = 0;
            creature[c1].trackRow = 0;
            creature[c1].trackCol = 0;
            creature[c1].tracking = false;
            return (false);
        }
    }
    
    if ((creature[c2].playerIndex != 0 && pl_AuthorizedTo(c2, kRegularPlayer) && player[creature[c2].playerIndex].stealth)) // Opponent stealthy then stop attack (disabled for GMs to let them lure)
    {
        if (creature[c1].playerIndex == 0)
            tx_CreatureTalkText(c1, c2, kJustHidTalk);
        
        if ((creature[c1].playerIndex != 0) || (creatureInfo[creature[c1].id].maxMagicPoints == 0))
        {
            creature[c1].attackTarget = 0;
            creature[c1].nextStrikeTime = 0;
            creature[c1].numberOfStrikes = 0;
            creature[c1].trackRow = 0;
            creature[c1].trackCol = 0;
            creature[c1].tracking = false;
            return (false);
        }
    }
    
    if (creature[c2].dieTime != 0) // going to die soon
        return (true);
    
    if (creatureInfo[creature[c1].id].attackRange < 1) // mod 8/12 structures - shelters, towers, etc
        return (false);
    
    if (creature[c2].playerIndex != 0)
        if (creature[c1].master != 0)
            if (in_ItemEquipedServer(creature[c2].playerIndex, kChaosRing))
                if (tb_Rnd(1, 4))
                {
                    for (i = 0; i < kMaxPets; i++)
                        if (player[creature[creature[c1].master].playerIndex].pet[i] == c1)
                        {
                            player[creature[creature[c1].master].playerIndex].pet[i] = 0;
                            player[creature[creature[c1].master].playerIndex].petInStable[i] = false;
                            player[creature[creature[c1].master].playerIndex].petType[i] = 0;
                            player[creature[creature[c1].master].playerIndex].petExperience[i] = 0;
                            player[creature[creature[c1].master].playerIndex].petHealth[i] = 0;
                            strcpy(player[creature[creature[c1].master].playerIndex].petName[i], "");
                            nw_SendPetNameRefresh(creature[creature[c1].master].playerIndex);
                            break;
                        }
                    
                    creature[c1].attackTarget = creature[c1].master;
                    
                    creature[c1].master = 0;
                    creature[c1].possibleTarget = 0;
                    creature[c1].nextStrikeTime = 0;
                    creature[c1].numberOfStrikes = 0;
                    creature[c1].trackRow = 0;
                    creature[c1].trackCol = 0;
                    creature[c1].tracking = false;
                    return (false);
                }
    
    if (creature[c2].playerIndex != 0) // check for pets guarding
        if (player[c2].dead == false)
            for (i = 0; i < kMaxPets; i++)
                if (player[creature[c2].playerIndex].pet[i] != 0)
                    if (player[creature[c2].playerIndex].petInStable[i] == false)
                        if (creature[player[creature[c2].playerIndex].pet[i]].command == kGuard)
                            if (creature[player[creature[c2].playerIndex].pet[i]].attackTarget == 0)
                                if (creature[player[creature[c2].playerIndex].pet[i]].possibleTarget == 0)
                                {
                                    creature[player[creature[c2].playerIndex].pet[i]].possibleTarget = c1;
                                }
    
    if (creature[c1].playerIndex == 0)
        if (cr_LowMorale(c1))
            return (false);
    
    // 50% Chance to not be able to attack while disoriented
    if (creature[c1].disorientation != 0)
    {
        if (creature[c1].disorientation > TickCount())
        {
            if (tb_Rnd(1, 2) == 1)
                return (false);
        }
        else
            creature[c1].disorientation = 0;
    }
    
    // You can't attack if you are paralyzed
    if (creature[c1].paralyzed != 0)
    {
        if (creature[c1].paralyzed > TickCount())
            return (false);
        else
            creature[c1].paralyzed = 0;
    }
    
    // merge 7/15
    if (creature[c1].master != 0) // chance of going wild during attack
        // if (player[creature[creature[c1].master].playerIndex].category==0)
        if (pl_AuthorizedTo(creature[c1].master, kCanLosePets)) // put in carbon 11/27
            if (in_ItemEquipedServer(creature[creature[c1].master].playerIndex, kDruidRing) == false)
                // if (tb_Rnd(1,175000)<(creatureInfo[creature[c1].id].tamingLevel*15))  // go wild
                if (creature[c2].level > 4 + creature[c1].level) // Dave .level>3  03-26-2011
                {
                    defyChance = creature[c1].hunger - 1000 * ((creature[c2].level - creature[c1].level) - 3);
                    
                    if (creature[creature[c1].master].playerIndex != 0)
                        if (in_ItemEquipedServer(creature[creature[c1].master].playerIndex, kCharmOfLoyalty))
                            defyChance += 5000; // Dave 3000 03-26-2011
                    
                    if (defyChance < 0)
                        defyChance = 0;
                    
                    if (abs(creature[c1].level - creature[c2].level) > 3)
                        if (tb_Rnd(1, 7000) > defyChance)
                        {
                            nw_SendTextToClient(creature[creature[c1].master].playerIndex, (char *)"Your pet defies you and goes wild!", 0);
                            master = creature[c1].master;
                            
                            // pl_BanishCreature(-1,c1); // merge 7/27
                            
                            if (player[creature[creature[c1].master].playerIndex].skill[kTaming].level > 425)
                                player[creature[creature[c1].master].playerIndex].skill[kTaming].level = player[creature[creature[c1].master].playerIndex].skill[kTaming].level - tb_Rnd(5, 10);
                            
                            creature[c1].master = 0;
                            
                            creature[c1].attackTarget = 0;
                            
                            creature[c1].possibleTarget = 0;
                            
                            creature[c1].trackRow = 0;
                            
                            creature[c1].trackCol = 0;
                            
                            creature[c1].tracking = false;
                            
                            creature[c1].attackTarget = master;
                            
                            creature[c1].alignment = kEvil;
                            
                            for (j = 0; j < kMaxPets; j++)
                                if (player[creature[master].playerIndex].pet[j] == c1)
                                {
                                    player[creature[master].playerIndex].pet[j] = 0;
                                    player[creature[master].playerIndex].petInStable[j] = false;
                                    player[creature[master].playerIndex].petType[j] = 0;
                                    player[creature[master].playerIndex].petExperience[j] = 0;
                                    player[creature[master].playerIndex].petHealth[j] = 0;
                                    player[creature[master].playerIndex].petLastActive[j] = false;
                                    strcpy(player[creature[master].playerIndex].petName[j], "");
                                    nw_SendPetNameRefresh(creature[master].playerIndex);
                                }
                        }
                }
    
    // merge 7/15
    
    rowDist = fabs(creature[c1].row - creature[c2].row);
    
    colDist = fabs(creature[c1].col - creature[c2].col);
    
    if (rowDist > colDist)
        dist = rowDist;
    else
        dist = colDist;
    
    if (dist >= 25) // target too far away ... break off attack
    {
        
        creature[c1].attackTarget = 0;
        creature[c1].nextStrikeTime = 0;
        creature[c1].numberOfStrikes = 0;
        creature[c1].trackRow = 0;
        creature[c1].trackCol = 0;
        creature[c1].tracking = false;
        return (false);
    }
    else
    {
        if (creature[c1].master != 0)
        {
            if (creature[c1].master == creature[c2].master) // tamed creatures with same master can't fight
            {
                creature[c1].attackTarget = 0;
                creature[c1].nextStrikeTime = 0;
                creature[c1].numberOfStrikes = 0;
                creature[c2].attackTarget = 0;
                creature[c2].nextStrikeTime = 0;
                creature[c2].numberOfStrikes = 0;
                return (false);
            }
            
            if (creature[c1].attackTarget == creature[c1].master)
            {
                creature[c1].attackTarget = 0;
                creature[c1].nextStrikeTime = 0;
                creature[c1].numberOfStrikes = 0;
                return (false);
            }
        }
        
        currentTime = TickCount();
        
        if (creature[c1].playerIndex != 0) // get weapon range
        {
            if (player[creature[c1].playerIndex].arm[kRightHand] == 0)
                weaponRange = 1;
            else
                weaponRange = itemList[creature[c1].inventory[player[creature[c1].playerIndex].arm[kRightHand]].itemID].weaponRange;
        }
        else
        {
            weaponRange = creatureInfo[creature[c1].id].attackRange;
        }
        
        if (dist > weaponRange)
        {
            // out of weapon range... break off attack
            return (false);
        }
        
        // Various scenarios to be able to continue
        // Creature is not a player
        if (creature[c1].playerIndex == 0)
        {
            // Handle triggers first
            if (crt_HandleTriggers(c1, currentTime))
            {
                return false;
            }
            
            // Creature is not a player, so we need to verify both nextAttackTime & nextMagicAttackTime
            // Melee only: only attack when currentTime is higher or equal to nextAttackTime
            if (creatureInfo[creature[c1].id].attackType == 1)
            {
                if (currentTime < creature[c1].nextAttackTime)
                {
                    return false;
                }
            }
            // Magical only: only attack when currentTime is higher or equal to nextMagicAttackTime
            else if (creatureInfo[creature[c1].id].attackType == 2)
            {
                if (currentTime < creature[c1].nextMagicAttackTime)
                {
                    return false;
                }
            }
            // Both melee & spell caster: verify both times
            else
            {
                if (currentTime < creature[c1].nextAttackTime && currentTime < creature[c1].nextMagicAttackTime)
                {
                    return false;
                }
            }
        }
        // Creature is a player
        else
        {
            // Creature is a player and the current time is below the next attack time,
            // so it's not time to attack just yet.
            if (currentTime < creature[c1].nextAttackTime)
            {
                return false;
            }
        }
        
        // Old verification code: this was used before magical attack timings were a thing!
        // if (currentTime<creature[c1].nextAttackTime) // is it time to attack again?
        // {
        // return (true);
        // }
        
        // Check if the line of sight isn't blocked
        if (dist > 1)
            if (cr_ViewBlocked(creature[c1].row, creature[c1].col, creature[c2].row, creature[c2].col))
                if (cr_ViewBlocked(creature[c2].row, creature[c2].col, creature[c1].row, creature[c1].col)) // JS line of sight bug
                    return (false);                                                                         // obstacle between foes
        
        // --------------- interrupt harvest -------------------
        if (creature[c1].playerIndex != 0)
        {
            if (player[creature[c1].playerIndex].gatherType == 255) // player interrupted making item
            {
                it_FailedMake(creature[c1].playerIndex);
                creature[c1].nextStrikeTime = 0;
                creature[c1].numberOfStrikes = 0;
                creature[c1].strikePose = 0;
            }
            else if (player[creature[c1].playerIndex].gathering != 0) // player interrupted resource harvest
            {
                rs_FailedHarvest(creature[c1].playerIndex);
                creature[c1].nextStrikeTime = 0;
                creature[c1].numberOfStrikes = 0;
                creature[c1].strikePose = 0;
            }
            else if (player[creature[c1].playerIndex].meditating) // player interrupted meditating
            {
                player[creature[c1].playerIndex].meditating = false;
                nw_SendDisplayMessage(creature[c1].playerIndex, kConcentrationDisturbed);
            }
            else if (player[creature[c1].playerIndex].stealth) // player interrupted stealth
            {
                player[creature[c1].playerIndex].possibleBackstab = true;
                
                if (pl_AuthorizedTo(c1, kRegularPlayer))
                {
                    player[creature[c1].playerIndex].stealth = false;
                    player[creature[c1].playerIndex].stealthCool = TickCount() + 3 * 60;
                    nw_SendDisplayMessage(creature[c1].playerIndex, kLeavingStealth);
                }
            }
        }
        
        if (creature[c2].playerIndex != 0)
        {
            if (player[creature[c2].playerIndex].gatherType == 255) // player interrupted making item
            {
                it_FailedMake(creature[c2].playerIndex);
                creature[c1].nextStrikeTime = 0;
                creature[c1].numberOfStrikes = 0;
                creature[c1].strikePose = 0;
            }
            else if (player[creature[c2].playerIndex].gathering != 0) // player interrupted resource harvest
            {
                rs_FailedHarvest(creature[c2].playerIndex);
                creature[c1].nextStrikeTime = 0;
                creature[c1].numberOfStrikes = 0;
                creature[c1].strikePose = 0;
            }
            else if (player[creature[c2].playerIndex].meditating) // player interrupted meditating
            {
                player[creature[c2].playerIndex].meditating = false;
                nw_SendDisplayMessage(creature[c2].playerIndex, kConcentrationDisturbed);
            }
        }
        
        // --------------- check for bow ---------------
        if (creature[c1].playerIndex != 0)
            if (player[creature[c1].playerIndex].arm[kRightHand] != 0)
                if (itemList[creature[c1].inventory[player[creature[c1].playerIndex].arm[kRightHand]].itemID].itemType == kArrowWeaponType)
                {
                    slot = -1;
                    
                    for (i = 1; i < kMaxInventorySize; i++)
                        if (creature[c1].inventory[i].itemID == kArrow)
                        {
                            slot = i;
                            break;
                        }
                    
                    if (slot < 0) // no arrows
                        return (false);
                    
                    in_RemoveFromInventorySlot(c1, slot, 1);
                    
                    nw_SendToClientDropFromInventorySlot(creature[c1].playerIndex, kNoMessage, slot, 1, 0);
                    creature[c1].finalStrikeSound = kArrowSnd;
                }
        
        // ----------------------------------------------------------------- // random target switch
        if (creature[c2].playerIndex == 0)
        {
            if (creature[c2].attackTarget == 0)
            {
                if (creature[c2].possibleTarget == 0)
                {
                    creature[c2].attackTarget = 0;
                    creature[c2].possibleTarget = c1;
                }
            }
            else if (creature[c2].attackTarget != c1 && creature[c2].taunted < currentTime)
            {
                if (creature[creature[c2].attackTarget].opportunityTime == 0)
                {
                    if (tb_Rnd(1, 10) == 1)
                    {
                        creature[c2].attackTarget = 0;
                        creature[c2].possibleTarget = c1;
                    }
                    else if (creatureInfo[creature[c2].id].maxMagicPoints > 0)
                    {
                        if (tb_Rnd(1, 10) < 4)
                        {
                            creature[c2].attackTarget = 0;
                            creature[c2].possibleTarget = c1;
                        }
                    }
                }
                else
                {
                    opport = 6;
                    
                    if (creature[creature[c2].attackTarget].opportunityTime > TickCount() + (4 * 60))
                        opport = 8;
                    
                    if (tb_Rnd(1, 10) < opport)
                    {
                        creature[c2].attackTarget = 0;
                        creature[c2].possibleTarget = c1;
                    }
                }
            }
        }
        
        // -----------------------------------------------------------------
        if (creature[c2].playerIndex != 0) // check for switch target
            if (player[creature[c2].playerIndex].retaliate == true)
                if (creature[c2].attackTarget != c1)
                {
                    if (player[creature[c2].playerIndex].arm[kRightHand] == 0)
                        weaponRange = 1;
                    else
                        weaponRange = itemList[creature[c2].inventory[player[creature[c2].playerIndex].arm[kRightHand]].itemID].weaponRange;
                    
                    if (cr_DistanceBetween(c2, creature[c2].attackTarget) > weaponRange)
                        if (cr_DistanceBetween(c1, c2) <= weaponRange)
                            creature[c2].attackTarget = c1;
                }
        
        // --------------- make monster immediately hit back --------------- // 0.1.4
        if (creature[c1].playerIndex != 0)
            if (creature[c2].playerIndex == 0)
                if (currentTime >= creature[c2].nextAttackTime) // is it time to attack again?
                    if (creature[c2].attackTarget == c1)
                        if (!cr_LowMorale(c2))
                            creature[c2].nextMoveTime = currentTime;
        
        // --------------- check for interrupted harvest ---------------
        if (creature[c1].playerIndex != 0)
            if (player[creature[c1].playerIndex].gathering != 0)
                sk_SendFailedHarvestMessage(creature[c1].playerIndex);
        
        if (creature[c2].playerIndex != 0)
            if (player[creature[c2].playerIndex].gathering != 0)
                sk_SendFailedHarvestMessage(creature[c2].playerIndex);
        
        // --------------- face direction ---------------
        rowDelta = creature[c2].row - creature[c1].row;
        
        colDelta = creature[c2].col - creature[c1].col;
        
        if ((rowDelta <= -1) && (colDelta <= -1))
            creature[c1].facing = 0;
        else if ((rowDelta <= -1) && (colDelta == 0))
            creature[c1].facing = 1;
        else if ((rowDelta <= -1) && (colDelta >= 1))
            creature[c1].facing = 2;
        else if ((rowDelta == 0) && (colDelta <= -1))
            creature[c1].facing = 7;
        else if ((rowDelta == 0) && (colDelta >= 1))
            creature[c1].facing = 3;
        else if ((rowDelta >= 1) && (colDelta <= -1))
            creature[c1].facing = 6;
        else if ((rowDelta >= 1) && (colDelta == 0))
            creature[c1].facing = 5;
        else if ((rowDelta >= 1) && (colDelta >= 1))
            creature[c1].facing = 4;
        
        // Miss and Critical hit
        if (creature[c1].playerIndex != 0)
        {
            if (player[creature[c1].playerIndex].arm[kRightHand] != 0)
                // if (itemList[creature[c1].inventory[player[creature[c1].playerIndex].arm[kRightHand]].itemID].useSkill!=kArchery)
            {
                crit = tb_Rnd(1, 100);
                
                if (crit <= 5)
                    missed = true;
                
                // if (player[creature[c1].playerIndex].characterClass==3 || pl_AuthorizedTo(c1, kIsAnyGM))//|| pl_AuthorizedTo(c1, kIsQuestCharacter))
                // if (creature[c1].noCrit==false)
                {
                    // anatomy1=tb_Rnd(1,100);
                    // strcpy(skillStr, "");
                    // strcat(skillStr, "Roll: ");
                    // tb_NumToString(crit, temp);
                    strcat(skillStr, temp);
                    // nw_SendTextToClient(c1, skillStr,0);
                    
                    if (crit > (100 - ((sk_GetSkillLevel(player[creature[c1].playerIndex].skill[kAnatomy].level) * 2) + 8))) // Varto edit 2-27-19
                    {
                        critical = true;
                    }
                    else
                    {
                        if (currentCycle == kFightingMoon && fullMoon)
                        {
                            if (crit > (100 - ((sk_GetSkillLevel(player[creature[c1].playerIndex].skill[kAnatomy].level) * 2) + 12)))
                            {
                                critical = true;
                            }
                        }
                        
                        if (currentCycle == kFightingMoon && threequartermoon)
                        {
                            if (crit > (100 - ((sk_GetSkillLevel(player[creature[c1].playerIndex].skill[kAnatomy].level) * 2) + 11)))
                            {
                                critical = true;
                            }
                        }
                        
                        if (currentCycle == kFightingMoon && halfmoon)
                        {
                            if (crit > (100 - ((sk_GetSkillLevel(player[creature[c1].playerIndex].skill[kAnatomy].level) * 2) + 10)))
                            {
                                critical = true;
                            }
                        }
                        
                        if (currentCycle == kFightingMoon && quartermoon)
                        {
                            if (crit > (100 - ((sk_GetSkillLevel(player[creature[c1].playerIndex].skill[kAnatomy].level) * 2) + 9)))
                            {
                                critical = true;
                            }
                        }
                        
                        if (creature[c2].paralyzed > currentTime)
                        {
                            if (crit > (100 - ((sk_GetSkillLevel(player[creature[c1].playerIndex].skill[kAnatomy].level) * 2) + 12)))
                            {
                                critical = true;
                            }
                        }
                    }
                }
            }
            // targetMetal=false;
            //{
            
            // if (itemList[creature[c2].inventory[player[creature[c1].playerIndex].arm[kHead]].itemID].metal)       targetMetal=true;
            
            // if (itemList[creature[c2].inventory[player[creature[c1].playerIndex].arm[kTorso]].itemID].metal)      targetMetal=true;
            
            // if (itemList[creature[c2].inventory[player[creature[c1].playerIndex].arm[kLegs]].itemID].metal)       targetMetal=true;
            
            // if (itemList[creature[c2].inventory[player[creature[c1].playerIndex].arm[kArms]].itemID].metal)       targetMetal=true;
            
            //}
            
            // if (tb_Rnd(1,100)<=8 && player[creature[c1].playerIndex].characterClass==4 && itemList[creature[c1].inventory[player[creature[c1].playerIndex].arm[kRightHand]].itemID].useSkill==kArcheryFighting && targetMetal==false) //Varto edit 2-27-19
            // critical=true;
            
            if (critical && itemList[creature[c1].inventory[player[creature[c1].playerIndex].arm[kRightHand]].itemID].useSkill == kArcheryFighting) // check for archery crits
                
            {
                
                if (pl_AuthorizedTo(c1, kIsAnyGM) == false && player[creature[c1].playerIndex].characterClass != 4) // non ranger/gm
                    critical = false;
                
                if (critical && creature[c1].nextMoveTime + 60 > currentTime && creatureInfo[creature[c2].id].size > 1) // moved less than a second ago, no crit
                    critical = false;
                
                // if (rowDelta<=1 && colDelta<=1)
                // critical=false;
                
                if (creature[c2].attackTarget == 0)
                {
                    critical = false;
                    
                    if (crit > 80)
                    {
                        critical = true;
                    }
                }
                //&& creature[c2].possibleTarget==0
            }
            
            if (critical && itemList[creature[c1].inventory[player[creature[c1].playerIndex].arm[kRightHand]].itemID].useSkill == kArcheryFighting)
                
            {
                creature[c1].finalStrikeSound = kArrowCritSnd;
            }
            // else
            // {creature[c1].finalStrikeSound       = kArrowSnd;}
            
            if (sk_GetSkillLevel(player[creature[c1].playerIndex].skill[kAnatomy].level) == 0)
                critical = false;
            if (critical && pl_AuthorizedTo(c1, kRegularPlayer))
                if (player[creature[c1].playerIndex].characterClass != 3)
                    if (player[creature[c1].playerIndex].characterClass != 4)
                        if (player[creature[c1].playerIndex].characterClass != 5)
                            critical = false;
        }
        else if (creature[c1].master != 0) // pet critical
        {
            crit = tb_Rnd(1, 100);
            
            critChance = creatureInfo[creature[c1].id].petBaseCriticalChance + sk_GetSkillLevel(player[creature[creature[c1].master].playerIndex].skill[kTaming].level);
            
            for (i = 1; i < ((creature[c1].level) - (creatureInfo[creature[c1].id].creatureLevel) + 1); i++)
                critChance++;
            
            if (creature[c2].paralyzed > currentTime)
                critChance += 4;
            else if (currentCycle == kFightingMoon)
            {
                if (fullMoon)
                    critChance += 4;
                else if (threequartermoon)
                    critChance += 3;
                else if (halfmoon)
                    critChance += 2;
                else if (quartermoon)
                    critChance++;
            }
            
            if (crit > (100 - critChance))
                critical = true;
            
            if (critical && creature[c1].nextMoveTime + 60 > currentTime) // moved less than a second ago, no crit
                critical = false;
        }
        
        // Split up logic between magical attack time and physical attack time
        // You don't want to recalculate physical attack time when we do a magical attack,
        // and the other around, so that they don't interfere with each others timings!
        
        // Verify if a magical creature attack, as this is the most important thing to check
        // all the other code should happen if not a creature
        if (creature[c1].playerIndex == 0 && creatureInfo[creature[c1].id].attackType != 1 && currentTime >= creature[c1].nextMagicAttackTime)
        {
            cr_MagicAttack(currentTime, c1, c2);
            return true;
        }
        
        // Calculate the melee damage timer
        if (creature[c1].playerIndex == 0)
        {
            creature[c1].nextAttackTime = currentTime + creatureInfo[creature[c1].id].physicalAttackSpeed;
        }
        else
        {
            if (player[creature[c1].playerIndex].arm[kRightHand] == 0)
                creature[c1].nextAttackTime = currentTime + 250;
            else
                creature[c1].nextAttackTime = currentTime + itemList[creature[c1].inventory[player[creature[c1].playerIndex].arm[kRightHand]].itemID].weaponSpeed;
            
            if (creature[c1].specialAttackArg1 == kSpatAttackSpeed)
                creature[c1].nextAttackTime = currentTime + (unsigned long)cr_SpecialAttack(c1, c2, (int)(creature[c1].nextAttackTime - currentTime));
        }
        
        // --------------- attack sound ---------------
        if (creature[c1].playerIndex != 0 && player[creature[c1].playerIndex].morph == 0)
        {
            if (creature[c1].finalStrikeSound != kArrowSnd)
            {
                attackerMetal = false;
                targetMetal = false;
                creature[c1].finalStrikeSound = kNonMetalSnd;
                
                if (player[creature[c1].playerIndex].arm[kRightHand] != 0)
                    if (itemList[creature[c1].inventory[player[creature[c1].playerIndex].arm[kRightHand]].itemID].metal)
                        attackerMetal = true;
                
                if (creature[c2].playerIndex == 0)
                    targetMetal = creatureInfo[creature[c2].id].metal;
                else
                {
                    if (itemList[creature[c2].inventory[player[creature[c1].playerIndex].arm[kRightHand]].itemID].metal)
                        targetMetal = true;
                    
                    if (itemList[creature[c2].inventory[player[creature[c1].playerIndex].arm[kHead]].itemID].metal)
                        targetMetal = true;
                    
                    if (itemList[creature[c2].inventory[player[creature[c1].playerIndex].arm[kTorso]].itemID].metal)
                        targetMetal = true;
                    
                    if (itemList[creature[c2].inventory[player[creature[c1].playerIndex].arm[kLegs]].itemID].metal)
                        targetMetal = true;
                    
                    if (itemList[creature[c2].inventory[player[creature[c1].playerIndex].arm[kArms]].itemID].metal)
                        targetMetal = true;
                    
                    if (itemList[creature[c2].inventory[player[creature[c1].playerIndex].arm[kHands]].itemID].metal)
                        targetMetal = true;
                    
                    if (itemList[creature[c2].inventory[player[creature[c1].playerIndex].arm[kLeftHand]].itemID].metal)
                        targetMetal = true;
                }
                
                if (!missed && !critical)
                {
                    if ((attackerMetal) && (targetMetal))
                        creature[c1].finalStrikeSound = kMetalMetalSnd;
                    
                    if ((attackerMetal) && (!targetMetal))
                        creature[c1].finalStrikeSound = kMetalNonMetalSnd;
                }
                
                else if (missed)
                    creature[c1].finalStrikeSound = kMissedSnd;
                
                else if (critical)
                {
                    if (itemList[creature[c1].inventory[player[creature[c1].playerIndex].arm[kRightHand]].itemID].useSkill == kArcheryFighting) // check for archery crits
                        creature[c1].finalStrikeSound = kArrowCritSnd;
                    
                    if ((attackerMetal) && (targetMetal))
                        creature[c1].finalStrikeSound = kMetalMetalCritSnd;
                    
                    if ((attackerMetal) && (!targetMetal))
                        creature[c1].finalStrikeSound = kMetalNonMetalCritSnd;
                    
                    if (!attackerMetal && itemList[creature[c1].inventory[player[creature[c1].playerIndex].arm[kRightHand]].itemID].useSkill != kArcheryFighting)
                        creature[c1].finalStrikeSound = kNonMetalCritSnd;
                }
            }
        }
        else
        {
            if (creature[c1].playerIndex != 0)
                crit = player[creature[c1].playerIndex].morph;
            else
                crit = creature[c1].id;
            
            if (creatureInfo[crit].blunt != 0)
            {
                creature[c1].finalStrikeSound = creatureInfo[crit].blunt;
            }
            else if (creatureInfo[crit].metal || (creature[c1].npcIndex != 0 && (npc[creature[c1].npcIndex].type != kNPCRegular)))
            {
                targetMetal = false;
                
                if (creature[c2].playerIndex == 0)
                    targetMetal = creatureInfo[creature[c2].id].metal;
                else if (player[creature[c2].playerIndex].morph != 0)
                {
                    targetMetal = creatureInfo[player[creature[c2].playerIndex].morph].metal;
                }
                else
                {
                    if (itemList[creature[c2].inventory[player[creature[c2].playerIndex].arm[kRightHand]].itemID].metal)
                        targetMetal = true;
                    
                    if (itemList[creature[c2].inventory[player[creature[c2].playerIndex].arm[kHead]].itemID].metal)
                        targetMetal = true;
                    
                    if (itemList[creature[c2].inventory[player[creature[c2].playerIndex].arm[kTorso]].itemID].metal)
                        targetMetal = true;
                    
                    if (itemList[creature[c2].inventory[player[creature[c2].playerIndex].arm[kLegs]].itemID].metal)
                        targetMetal = true;
                    
                    if (itemList[creature[c2].inventory[player[creature[c2].playerIndex].arm[kArms]].itemID].metal)
                        targetMetal = true;
                    
                    if (itemList[creature[c2].inventory[player[creature[c2].playerIndex].arm[kHands]].itemID].metal)
                        targetMetal = true;
                    
                    if (itemList[creature[c2].inventory[player[creature[c2].playerIndex].arm[kLeftHand]].itemID].metal)
                        targetMetal = true;
                }
                
                if (targetMetal)
                    creature[c1].finalStrikeSound = kMetalMetalSnd;
                
                if (!targetMetal)
                    creature[c1].finalStrikeSound = kMetalNonMetalSnd;
            }
            else if (creatureInfo[crit].attackSound != 0)
            {
                cr_AddSound(c1, creatureInfo[crit].attackSound);
                // creature[c1].soundFX                         = creatureInfo[creature[c1].id].attackSound;
                // creature[c1].soundFXTime                 = currentTime;
            }
        }
        
        // --------------- calculate damage resist ---------------
        if (creature[c2].playerIndex != 0)
        {
            resist = (float)creature[c2].armorRating;
            
            if (player[creature[c2].playerIndex].arm[kLeftHand] != 0)
            {
                resist = resist + (float)(sk_GetSkillLevel(player[creature[c2].playerIndex].skill[kParrying].level)) * 0.10;
                sk_TrainProof(c2, c1, 0, kParrying, 1); // sk_Parrying(creature[c2].playerIndex,c1);
            }
            
            if (itemList[creature[c2].inventory[player[creature[c2].playerIndex].arm[kRightHand]].itemID].twoHandItem && itemList[creature[c2].inventory[player[creature[c2].playerIndex].arm[kRightHand]].itemID].useSkill != kArcheryFighting) // poles raise parrying
            {
                resist = resist + (float)(sk_GetSkillLevel(player[creature[c2].playerIndex].skill[kParrying].level)) * 0.07;
                sk_TrainProof(c2, c1, 0, kParrying, 1); // sk_Parrying(creature[c2].playerIndex,c1);
            }
            
            if (creatureInfo[creature[c1].id].undead) // bonus for armed silver
                for (i = 1; i < 13; i++)
                    if (itemList[creature[c2].inventory[player[creature[c2].playerIndex].arm[i]].itemID].silver)
                        resist++;
            
            if (pl_AuthorizedTo(c2, kExtraResistance)) // put in carbon 11/27
                resist = resist * 1.5;
        }
        else if (creature[c2].npcIndex == 0)
            resist = (float)creatureInfo[creature[c2].id].armorRating;
        else
        {
            if (npc[creature[c2].npcIndex].type == kNPCBrigand)
                resist = 30;
            else if (npc[creature[c2].npcIndex].type == kNPCMercenary)
                resist = 40;
            // Dave
            else if (npc[creature[c2].npcIndex].type == kNPCPrivateer)
                resist = resist + 95;
            else if (npc[creature[c2].npcIndex].type == kNPCDwarf1)
                resist = 50;
            else if (creature[c2].master != 0) // Tamed guards/humans
                resist = 72;
            else
                resist = 40;
        }
        
        if (creature[c2].master != 0) // Extra resist for pets
            for (i = creatureInfo[creature[c2].id].creatureLevel; i < creature[c2].level; i++)
                resist++;
        
        if (resist >= 100)
            resist = 99;
        
        if (creature[c2].godMode)
            resist = 90;
        
        resist = 100 - resist;
        
        if (resist < 0)
            resist = 0;
        
        resist = resist / 100;
        
        weaponModifier = 1.0;
        
        // --------------- calculate health damge ---------------
        if (creature[c1].playerIndex != 0) // get damage from weapon
        {
            if (player[creature[c1].playerIndex].morph != 0) // morphed druids   && pl_AuthorizedTo(c1, kRegularPlayer) || pl_AuthorizedTo(c1, kIsQuestScoundrel)
            {
                damage = tb_Rnd(creatureInfo[player[creature[c1].playerIndex].morph].attackDamageMin, creatureInfo[player[creature[c1].playerIndex].morph].attackDamageMax); // use creature melee
            }
            // if (creatureInfo[i].poisonous!=0) //poison  creature
            else
            {
                if (player[creature[c1].playerIndex].arm[kRightHand] == 0)
                {
                    damage = (float)(sk_GetSkillLevel(player[creature[c1].playerIndex].skill[kWrestling].level)) * 0.9; // 1.5;
                    
                    anatomy = (float)sk_GetSkillLevel(player[creature[c1].playerIndex].skill[kAnatomy].level) * 0.05;
                    proficiency = 0; //(float)sk_GetSkillLevel(player[creature[c1].playerIndex].skill[kWrestling].level)*0.4;
                    strength = (float)(creature[c1].strength + creature[c1].strengthOffset) * 0.3;
                    dexterity = (float)(creature[c1].dexterity + creature[c1].dexterityOffset) * 0.25;
                    
                    total = (anatomy + proficiency + strength + dexterity) / 100;
                    
                    damage = damage * total;
                    
                    useSkill = kWrestling;
                    
                    sk_Anatomy(creature[c1].playerIndex, 0, false);
                    sk_TrainProof(c1, c2, 0, kWrestling, 1);
                }
                else
                {
                    for (i = 0; i < kMaxWeaponModifiers; i++)
                    {
                        if (creatureInfo[creature[c2].id].weaponID[i] == 0)
                            break;
                        
                        if (creatureInfo[creature[c2].id].weaponID[i] == itemList[creature[c1].inventory[player[creature[c1].playerIndex].arm[kRightHand]].itemID].parent)
                        {
                            weaponModifier = creatureInfo[creature[c2].id].weaponModifier[i];
                            break;
                        }
                    }
                    
                    // itemList[item].parent
                    
                    damage = itemList[creature[c1].inventory[player[creature[c1].playerIndex].arm[kRightHand]].itemID].weaponDamage;
                    
                    useSkill = (itemList[creature[c1].inventory[player[creature[c1].playerIndex].arm[kRightHand]].itemID].useSkill == kArcheryFighting) ? kArchery : kMelee; // itemList[creature[c1].inventory[player[creature[c1].playerIndex].arm[kRightHand]].itemID].useSkill;
                    
                    if (!in_CanGroup(creature[c1].inventory[player[creature[c1].playerIndex].arm[kRightHand]].itemID))
                    {
                        condition = (float)creature[c1].inventory[player[creature[c1].playerIndex].arm[kRightHand]].itemCount;
                        
                        if (condition > 127)
                            condition = condition - 128;
                        
                        if (condition > 64) // condition only worsens once below half
                            condition = 127;
                        else
                            condition *= 2;
                    }
                    else
                        condition = 127;
                    
                    condition = condition * 0.78;
                    
                    condition = (float)condition * 0.15;
                    
                    anatomy = (float)sk_GetSkillLevel(player[creature[c1].playerIndex].skill[kAnatomy].level) * 0.15;
                    
                    proficiency = (float)sk_GetSkillLevel(player[creature[c1].playerIndex].skill[useSkill].level) * 0.4;
                    
                    strength = (float)(creature[c1].strength + creature[c1].strengthOffset) * 0.15;
                    
                    dexterity = (float)(creature[c1].dexterity + creature[c1].dexterityOffset) * 0.15;
                    
                    total = (condition + anatomy + proficiency + strength + dexterity) / 100;
                    
                    damage = damage * total;
                    
                    if ((float)creature[c1].inventory[player[creature[c1].playerIndex].arm[kRightHand]].itemCount > 127) // bonus for GM weapon
                        damage = damage * 1.5;
                    
                    if (creatureInfo[creature[c2].id].undead) // bonus for using silver against undead
                    {
                        if (itemList[creature[c1].inventory[player[creature[c1].playerIndex].arm[kRightHand]].itemID].silver)
                            damage = damage * 2;
                        
                        if (creature[c2].playerIndex != 0)
                            if (in_ItemEquipedServer(creature[c2].playerIndex, kCharmOfUndeath))
                                damage = damage * 1.3;
                    }
                    
                    // check for poison weapon
                    if (creatureInfo[creature[c2].id].immuneToPoison == false && !missed)
                        if (itemList[creature[c1].inventory[player[creature[c1].playerIndex].arm[kRightHand]].itemID].poison)
                            if (tb_Rnd(1, 2) == 1)
                                if (creature[c2].poison < 5)
                                {
                                    creature[c2].poison = creature[c2].poison + 1;
                                    
                                    if (creature[c2].playerIndex != 0)
                                        nw_SendDisplayMessage(creature[c2].playerIndex, kYouHaveBeenPoisoned);
                                }
                    
                    sk_Anatomy(creature[c1].playerIndex, 0, false);
                    
                    if (useSkill == kMelee)
                    {
                        sk_TrainProof(c1, c2, 0, kMelee, 1);
                    }
                    else if (useSkill == kArchery)
                    {
                        // Dave add diso can't shoot arrows 02-04-2011
                        if (creature[c1].disorientation != 0) // attacker is disoriented
                        {
                            if (creatureInfo[creature[c1].id].mobile == true)
                            {
                                damage = 0;
                                nw_SendDisplayMessage(creature[c1].playerIndex, kHitMissed);
                            }
                            else
                            {
                                nw_SendDisplayMessage(c1, kYouAreDisoriented);
                                creature[c1].nextAttackTime = currentTime + 600;
                            }
                        }
                        
                        sk_TrainProof(c1, c2, 0, kArchery, 1);
                        
                        if ((tb_Rnd(0, 100) > sk_GetSkillLevel(player[creature[c1].playerIndex].skill[kArchery].level)) && (tb_Rnd(1, 10) < dist))
                        {
                            damage = 0;
                        }
                        else if (tb_Rnd(1, 2) == 1)
                            if (in_AddtoInventory(c2, kArrow, 1) > 0)
                                if (creature[c2].playerIndex != 0)
                                    nw_SendInventoryAdd(creature[c2].playerIndex, kArrow, 1, kNoMessage, 0);
                    }
                }
            }
        }
        else
        {
            damage = tb_Rnd(creatureInfo[creature[c1].id].attackDamageMin, creatureInfo[creature[c1].id].attackDamageMax);
            
            for (i = 1; i < ((creature[c1].level) - (creatureInfo[creature[c1].id].creatureLevel) + 1); i++)
                damage = damage * 1.06;
            
            if (creature[c1].npcIndex != 0 && !np_IsRegularNPC(c1))              // Hit by a Protector? (guard, acolyte, etc)
                if (creature[c2].playerIndex == 0 && creature[c2].npcIndex == 0) // Monster?
                    creature[c2].noDrop = true;                                  // Will not drop loot on death
        }
        
        if (creature[c1].godMode)
            damage = damage * 5;
        
        if (creature[c2].reflectDamage > 0) // ------------ reflective armor ---------------
        {
            // --- calculate damage reflected to attacker
            
            attackerDamage = tb_Round(damage * ((float)creature[c2].reflectDamage / 100));
            damage = tb_Round(damage * ((100 - (float)creature[c2].reflectDamage) / 100));
            
            // --------------- calculate damge resist of attacker ---------------
            
            if (creature[c1].playerIndex != 0)
            {
                attackerResist = (float)creature[c1].armorRating;
                
                if (player[creature[c1].playerIndex].arm[kLeftHand] != 0)
                    attackerResist = attackerResist + (float)(sk_GetSkillLevel(player[creature[c1].playerIndex].skill[kParrying].level)) * 0.10;
            }
            else
                attackerResist = (float)creatureInfo[creature[c1].id].armorRating;
            
            if (attackerResist >= 100)
                attackerResist = 99;
            
            attackerResist = 100 - attackerResist;
            
            if (attackerResist < 0)
                attackerResist = 0;
            
            attackerResist = attackerResist / 100;
            
            attackerDamage = tb_Round(attackerDamage * attackerResist);
            
            if (creature[c1].damageReduc < 1.0)
                attackerDamage = tb_Round(attackerDamage * creature[c1].damageReduc);
            
            if (creature[c1].npcIndex != 0 && npc[creature[c1].npcIndex].spawned == false && (npc[creature[c1].npcIndex].type == kNPCRegular || npc[creature[c1].npcIndex].type == kNPCGuard)) // can't harm non-spawned NPCs
                if (creature[c1].master == 0)
                    attackerDamage = 0;
            
            if (attackerDamage >= creature[c1].hitPoints) // damage attacker
                cr_setDieTime(c1, (currentTime + 100));
            
            // cr_Dead(c1);
            else
                creature[c1].hitPoints = creature[c1].hitPoints - attackerDamage;
            
            creature[c2].reflectDamage = 0;
        }
        
        // ------- end reflective armor ---------------------------------------------------
        
        damage = tb_Round(damage * weaponModifier);
        
        damage = tb_Round(damage * resist);
        
        // Parry increasing chances of dodging an attack: //Varto edit 2-26-19
        
        if (creature[c2].playerIndex != 0)
        {
            parrytest = sk_GetSkillLevel(player[creature[c2].playerIndex].skill[kParrying].level);
            
            if (player[creature[c2].playerIndex].characterClass != 3 && player[creature[c2].playerIndex].characterClass != 4)
            {
                parrytest = 0;
            }
            
            if (tb_Rnd(1, 100) <= parrytest)
            {
                nw_SendDisplayMessage(creature[c2].playerIndex, kDodgedAttack);
                damage = damage / 4;
            }
        }
        
        if (critical)
        {
            if (player[creature[c1].playerIndex].characterClass == 3 || pl_AuthorizedTo(c1, kIsAnyGM)) // Fighter
            {
                // damage+=sk_GetSkillLevel(player[creature[c1].playerIndex].skill[kAnatomy].level);
                anatLevel = sk_GetSkillLevel(player[creature[c1].playerIndex].skill[kAnatomy].level);
                meleeLevel = sk_GetSkillLevel(player[creature[c1].playerIndex].skill[kMelee].level);
                if (meleeLevel <= 1)
                {
                    return (false);
                }
                damage += (anatLevel / 2) + tb_Rnd(anatLevel / 4, anatLevel / 2) + (meleeLevel / 2) + tb_Rnd(1, meleeLevel / 2);
                // damage=damage*0.75;
                // damage=tb_Round(damage);
            }
            else if (player[creature[c1].playerIndex].characterClass == 4) { // Ranger
                if (itemList[creature[c1].inventory[player[creature[c1].playerIndex].arm[kRightHand]].itemID].useSkill == kArcheryFighting)
                    
                {
                    anatLevel = sk_GetSkillLevel(player[creature[c1].playerIndex].skill[kAnatomy].level);
                    archLevel = sk_GetSkillLevel(player[creature[c1].playerIndex].skill[kArchery].level);
                    
                    damage += (anatLevel / 2) + tb_Rnd(anatLevel / 4, anatLevel / 2) + (archLevel / 2) + tb_Rnd(1, archLevel / 2);
                    // damage=tb_Round(damage);
                    if (damage <= 1)
                    {
                        damage = 1;
                    } // Add ranger crit fix for melee 1
                }
                else
                {
                    anatLevel = sk_GetSkillLevel(player[creature[c1].playerIndex].skill[kAnatomy].level);
                    meleeLevel = sk_GetSkillLevel(player[creature[c1].playerIndex].skill[kMelee].level);
                    if (meleeLevel <= 1)
                    {
                        return (false);
                    }
                    damage += (anatLevel / 2) + tb_Rnd(anatLevel / 4, anatLevel / 2) + (meleeLevel / 2) + tb_Rnd(1, meleeLevel / 2);
                    // damage=tb_Round(damage);
                    if (damage <= 1)
                    {
                        damage = 1;
                    }
                }
            } else if (player[creature[c1].playerIndex].characterClass == 5) { // Rogue
                if (!pl_BehindTargetServer(c1, c2))
                {
                    anatLevel = sk_GetSkillLevel(player[creature[c1].playerIndex].skill[kAnatomy].level);
                    meleeLevel = sk_GetSkillLevel(player[creature[c1].playerIndex].skill[kMelee].level);
                    if (meleeLevel <= 1)
                    {
                        return (false);
                    }
                    damage += (anatLevel / 2) + tb_Rnd(anatLevel / 4, anatLevel / 2) + (meleeLevel / 2) + tb_Rnd(1, 4);
                    
                    if (damage <= 1)
                    {
                        damage = 1;
                    }
                }
                else
                {
                    
                    anatLevel = sk_GetSkillLevel(player[creature[c1].playerIndex].skill[kAnatomy].level);
                    meleeLevel = sk_GetSkillLevel(player[creature[c1].playerIndex].skill[kMelee].level);
                    if (meleeLevel <= 1)
                    {
                        return (false);
                    }
                    
                    damage += (anatLevel / 2) + tb_Rnd(anatLevel / 4, anatLevel / 2) + (meleeLevel / 2) + tb_Rnd(1, 2);
                    
                    if (damage <= 1)
                    {
                        damage = 1;
                    }
                }
            }
            
            nw_SendDisplayMessage(creature[c1].playerIndex, kCriticalDone);
            
            if (creature[c1].master != 0) // pet
            {
                damage += tb_Rnd(creatureInfo[creature[c1].id].attackDamageMin, creatureInfo[creature[c1].id].attackDamageMax) / 2;
                
                nw_SendDisplayMessage(creature[creature[c1].master].playerIndex, kCriticalDone);
            }
        }
        
        if (missed)
        {
            if (creature[c1].specialAttackArg2 == 0 || creature[c1].specialAttackArg2 == 3) // mis spat, pay the price still
            {
                creature[c1].stamina -= itemList[creature[c1].specialAttackType].price;
                cr_ClearSpat(c1, true);
            }
            damage = 0;
            nw_SendDisplayMessage(creature[c1].playerIndex, kHitMissed);
        }
        
        else if (creature[c1].specialAttackArg1 == kSpatDirectDamage)
            damage = cr_SpecialAttack(c1, c2, damage);
        
        if (creature[c2].specialAttackArg1 == kSpatDamageAbsorb)
            damage = cr_SpecialAttack(c2, c1, damage);
        
        // Apply ring of strength effects
        if (missed == false && creature[c1].playerIndex != 0)
        {
            damageBonus = 1.0;
            
            // if (useSkill == kMelee || useSkill == kWrestling)
            // {
            damageBonus = cr_RingOfStrengthEffect(damageBonus, c1);
            // }
            
            if (damageBonus > 1.0f)
            {
                damage *= damageBonus;
            }
        }
        
        // Execute special creature abilities
        if (creatureInfo[creature[c1].id].useSkills > 0)
        {
            if (tb_Rnd(0, 100) < creatureInfo[creature[c1].id].useSkills)
            {
                damage += cr_UseCreatureSkill(c1, c2, damage, resist);
            }
        }
        
        if (creature[c2].npcIndex != 0 && npc[creature[c2].npcIndex].spawned == false && (npc[creature[c2].npcIndex].type == kNPCRegular || npc[creature[c2].npcIndex].type == kNPCGuard)) // can't harm non-spawned NPCs
            if (creature[c2].master == 0)
                damage = 0;
        
        if (creature[c2].damageReduc < 1.0)
            damage = tb_Round(damage * creature[c2].damageReduc);
        
        if (damage > 0)
        {
            if (tb_Rnd(1, 3) == 1)
                cr_DropBloodStain(creature[c2].id, creature[c2].row + tb_Rnd(0, 2) - 1, creature[c2].col + tb_Rnd(0, 2) - 1);
            
            // Cause poison
            if (creatureInfo[creature[c1].id].poisonous > 0) // poison attack
                if (creatureInfo[creature[c2].id].immuneToPoison == false)
                    if (tb_Rnd(0, 100) < creatureInfo[creature[c1].id].poisonous)
                        if (creature[c2].poison < 100)
                        {
                            creature[c2].poison = creature[c2].poison + 1;
                            
                            if ((creatureInfo[creature[c1].id].poisonous > 75) && (creature[c2].poison < 100)) // very poisonous
                                creature[c2].poison = creature[c2].poison + 1;
                            
                            if (creature[c2].playerIndex != 0)
                                nw_SendDisplayMessage(creature[c2].playerIndex, kYouHaveBeenPoisoned);
                        }
            
            // Cause curse
            if (creatureInfo[creature[c1].id].curse > 0) // curse
                if (creature[c2].playerIndex != 0)
                    if (tb_Rnd(0, 100) < creatureInfo[creature[c1].id].curse)
                        if (!in_ItemEquipedServer(creature[c2].playerIndex, kCharmOfPurity) || tb_Rnd(1, 100) > 30)
                            pl_CursePlayer(creature[c2].playerIndex);
            
            // Cause festering
            if (creatureInfo[creature[c1].id].causeFestering > 0 && creatureInfo[creature[c2].id].immuneToFestering == false)
            {
                if (tb_Rnd(0, 100) <= creatureInfo[creature[c1].id].causeFestering && creature[c2].fester < 100)
                {
                    creature[c2].fester++;
                    
                    if (creatureInfo[creature[c1].id].causeFestering > 75 && creature[c2].fester < 100)
                    {
                        creature[c2].fester++;
                    }
                    
                    if (creature[c2].playerIndex != 0)
                    {
                        nw_SendDisplayMessage(creature[c2].playerIndex, kYouAreFestering);
                    }
                }
            }
        }
        
        if (damage >= creature[c2].hitPoints)
        {
            if (creature[c1].playerIndex != 0)
            {
                pl_AddToTitle(creature[c1].playerIndex, creatureInfo[creature[c2].id].creatureLevel); // made a kill
            }
            
            cr_setDieTime(c2, (currentTime + 120));
            
            if (creature[c2].playerIndex != 0 && creature[c2].godMode == false && creature[c2].noDeath == false)
                tx_CreatureTalkText(c1, c2, kKillingTalk);
            
            if (creature[c1].master != 0)
                if (creature[c2].playerIndex == 0)
                    if (creature[c2].master == 0)
                        if (abs(creature[c1].level - creature[c2].level) < 4)
                            if (creature[c1].level < 2 * creatureInfo[creature[c1].id].creatureLevel)
                            {
                                creature[c1].petExp += creature[c2].level * 10;
                                
                                if (sk_GetSkillLevel(creature[c1].petExp) > creature[c1].level)
                                    creature[c1].level++;
                            }
        }
        else
        {
            tx_CreatureTalkText(c1, c2, kAttackingTalk);
            creature[c2].hitPoints = creature[c2].hitPoints - damage;
            
            if (creature[c2].master != 0)
                // if (player[creature[creature[c2].master].playerIndex].category==0)
                if (pl_AuthorizedTo(creature[c2].master, kCanLosePets)) // put in carbon 11/27
                {
                    loyaltyDamage = damage * 2;
                    
                    if (creature[c2].hunger < loyaltyDamage)
                        loyaltyDamage = 0;
                    else
                        creature[c2].hunger = creature[c2].hunger - loyaltyDamage;
                    
                    player[creature[creature[c2].master].playerIndex].sendPetsRefresh = true;
                }
        }
        
        //-----
        creature[c1].nextStrikeTime = currentTime;
        
        creature[c1].numberOfStrikes = 2;
        
        creature[c1].strikePose = 1;
        
        if (creature[c1].playerIndex != 0)
        {
            // creature[c1].strikePose                                          =   1;
            player[creature[c1].playerIndex].gatherType = 0;
            player[creature[c1].playerIndex].gathering = 0;
            player[creature[c1].playerIndex].gatherRow = 0;
            player[creature[c1].playerIndex].gatherCol = 0;
        }
        
        //-----
        
        if (creature[c1].master != 0) // Taming leveling
        {
            
            expGained = 0;
            
            if ((sk_GetSkillLevel(player[creature[creature[c1].master].playerIndex].skill[kTaming].level) - creatureInfo[creature[c1].id].creatureLevel) > 3) {
                if (tb_Rnd(0, 8) < 3)
                    expGained = 1;
                else
                    expGained = -1;
            }
            
            if (abs(creatureInfo[creature[c1].id].creatureLevel - creatureInfo[creature[c2].id].creatureLevel) > 3) {
                if (tb_Rnd(0, 8) < 3)
                    expGained = 1;
                else
                    expGained = -1;
            }
            
            if (expGained == 0)
            {
                tmpExp = 90 - creature[c1].attackCounter; // 30 orig
                
                if (tmpExp < 1)
                    tmpExp = 1;
                
                tmpExp = 0.5 * (1 / tmpExp);
                
                tmpExp2 = (60) - ((TickCount() - creature[c1].outOfStable) / 3600.0);
                
                if (tmpExp2 < 1)
                    tmpExp2 = 1;
                
                tmpExp2 = 0.5 * (1 / tmpExp2);
                
                tmpExp += tmpExp2;
                
                tmpExp2 = (creature[c1].hunger) / 5000.0;
                
                tmpExp += tmpExp2;
                
                tmpExp += 1;
                
                tmpExp2 = sk_GetSkillLevel(player[creature[creature[c1].master].playerIndex].skill[kTaming].level) - creatureInfo[creature[c1].id].creatureLevel;
                
                tmpExp2 += abs(creatureInfo[creature[c1].id].creatureLevel - creatureInfo[creature[c2].id].creatureLevel);
                
                if (tmpExp2 == 0)
                    tmpExp2 = 1;
                
                tmpExp = tmpExp / tmpExp2;
                
                if (tmpExp > 0.49)
                    expGained++;
                
                if (tmpExp > 1.49)
                    expGained++;
            }
            
            if (expGained < 0)
                expGained = 0;
            
            // -------------------- anti macroing code -----------------
            macroing = false;
            
            totalExp = 0;
            
            for (s = 0; s < kMaxMacroTrace; s++)
                if (creature[c1].attackTargets[s][0] == c2)
                {
                    macroing = true;
                    totalExp += creature[c1].attackTargets[s][1];
                    creature[c1].attackTargets[s][1] += expGained;
                }
            
            if (macroing == false)
            {
                found = false;
                
                for (s = 0; s < kMaxMacroTrace; s++)
                    if (creature[c1].attackTargets[s][0] == 0)
                    {
                        creature[c1].attackTargets[s][0] = c2;
                        creature[c1].attackTargets[s][1] = expGained;
                        found = true;
                        break;
                    }
                
                if (found == false)
                {
                    for (s = 1; s < kMaxMacroTrace; s++)
                        creature[c1].attackTargets[s - 1][0] = creature[c1].attackTargets[s][0];
                    
                    creature[c1].attackTargets[s - 1][1] = creature[c1].attackTargets[s][1];
                    
                    creature[c1].attackTargets[kMaxMacroTrace - 1][0] = c2;
                    
                    creature[c1].attackTargets[kMaxMacroTrace - 1][1] = expGained;
                }
            }
            
            // ----------------------------------------------------------
            if (!macroing)
                creature[c1].attackCounter++;
            
            if (totalExp < 2 && expGained > 0)
            {
                if (creature[c1].level < 2 * creatureInfo[creature[c1].id].creatureLevel)
                {
                    creature[c1].petExp++;
                    
                    if (sk_GetSkillLevel(creature[c1].petExp) > creature[c1].level)
                        creature[c1].level++;
                }
                
                if (tb_Rnd(1, 8) < 4)
                    sk_RaiseSkill(creature[creature[c1].master].playerIndex, kTaming, expGained, false);
            }
        }
        
        if (creature[c2].playerIndex != 0)
            player[creature[c2].playerIndex].sendStatsRefresh = true;
        
        // --------------- calculate weapon damge ---------------
        
        // if (cr_RustDamage(c2,creature[c1].inventory[player[creature[c1].playerIndex].arm[kRightHand]].itemID))
        // rustDamage=10;
        // else
        // rustDamage=1;
        
        // for (j=0;j<rustDamage;j++)
        if (creature[c1].playerIndex != 0) // player controlled
        {
            
            anatomytest = sk_GetSkillLevel(player[creature[c1].playerIndex].skill[kAnatomy].level);
            if (player[creature[c1].playerIndex].characterClass != 3 && player[creature[c1].playerIndex].characterClass != 4 && player[creature[c1].playerIndex].characterClass != 5)
            {
                anatomytest = 0;
            }
            if (tb_Rnd(1, 100) >= (anatomytest) * 2)
            {
                if (player[creature[c1].playerIndex].arm[kRightHand] != 0) // holding weapon
                {
                    
                    if (in_CanGroup(creature[c1].inventory[player[creature[c1].playerIndex].arm[kRightHand]].itemID)) // not weapon .. fighting with tool
                    {
                        if (tb_Rnd(1, 8) == 1) // odds of armed non weapon being destroyed during combat - modified 0.1.3
                        {
                            
                            nw_SendToClientDropFromInventorySlot(creature[c1].playerIndex, kDamageItem, player[creature[c1].playerIndex].arm[kRightHand], 1, 0);
                            
                            if (creature[c1].inventory[player[creature[c1].playerIndex].arm[kRightHand]].itemCount > 0)
                                creature[c1].inventory[player[creature[c1].playerIndex].arm[kRightHand]].itemCount--;
                            
                            if (itemList[creature[c1].inventory[player[creature[c1].playerIndex].arm[kRightHand]].itemID].desiredCount > 0)
                                in_ItemDestroyed(creature[c1].inventory[player[creature[c1].playerIndex].arm[kRightHand]].itemID, 1);
                            
                            if (creature[c1].inventory[player[creature[c1].playerIndex].arm[kRightHand]].itemCount == 0)
                                creature[c1].inventory[player[creature[c1].playerIndex].arm[kRightHand]].itemID = 0;
                            
                            player[creature[c1].playerIndex].arm[kRightHand] = 0;
                        }
                    }
                    else if (creature[c1].inventory[player[creature[c1].playerIndex].arm[kRightHand]].itemCount > 127) // it's a GM weapon
                    {
                        if ((tb_Rnd(0, (itemList[creature[c1].inventory[player[creature[c1].playerIndex].arm[kRightHand]].itemID].durability * 2)) == 1) || (cr_RustDamage(c2, creature[c1].inventory[player[creature[c1].playerIndex].arm[kRightHand]].itemID)))
                        {
                            
                            if (cr_RustDamage(c2, creature[c1].inventory[player[creature[c1].playerIndex].arm[kRightHand]].itemID))
                                itemDamage = 10;
                            else
                                itemDamage = 1;
                            
                            if (creature[c1].inventory[player[creature[c1].playerIndex].arm[kRightHand]].itemCount - itemDamage < 127)
                                itemDamage = creature[c1].inventory[player[creature[c1].playerIndex].arm[kRightHand]].itemCount - 127;
                            
                            nw_SendToClientDropFromInventorySlot(creature[c1].playerIndex, kDamageItem, player[creature[c1].playerIndex].arm[kRightHand], itemDamage, 0);
                            
                            if (creature[c1].inventory[player[creature[c1].playerIndex].arm[kRightHand]].itemCount > 0)
                                creature[c1].inventory[player[creature[c1].playerIndex].arm[kRightHand]].itemCount = creature[c1].inventory[player[creature[c1].playerIndex].arm[kRightHand]].itemCount - itemDamage;
                            
                            if (creature[c1].inventory[player[creature[c1].playerIndex].arm[kRightHand]].itemCount <= 127)
                            {
                                if (itemList[creature[c1].inventory[player[creature[c1].playerIndex].arm[kRightHand]].itemID].desiredCount > 0)
                                    in_ItemDestroyed(creature[c1].inventory[player[creature[c1].playerIndex].arm[kRightHand]].itemID, 1);
                                
                                creature[c1].inventory[player[creature[c1].playerIndex].arm[kRightHand]].itemID = 0;
                                
                                creature[c1].inventory[player[creature[c1].playerIndex].arm[kRightHand]].itemCount = 0;
                                
                                player[creature[c1].playerIndex].arm[kRightHand] = 0;
                            }
                            
                            it_CalculateArmorRating(creature[c1].playerIndex);
                        }
                    }
                    else // it's a regular weapon
                    {
                        
                        if (cr_RustDamage(c2, creature[c1].inventory[player[creature[c1].playerIndex].arm[kRightHand]].itemID))
                            itemDamage = 10;
                        else
                            itemDamage = 1;
                        
                        if (creature[c1].inventory[player[creature[c1].playerIndex].arm[kRightHand]].itemCount - itemDamage < 0)
                            itemDamage = creature[c1].inventory[player[creature[c1].playerIndex].arm[kRightHand]].itemCount;
                        
                        if ((tb_Rnd(0, itemList[creature[c1].inventory[player[creature[c1].playerIndex].arm[kRightHand]].itemID].durability) == 1) || (cr_RustDamage(c2, creature[c1].inventory[player[creature[c1].playerIndex].arm[kRightHand]].itemID)))
                        {
                            nw_SendToClientDropFromInventorySlot(creature[c1].playerIndex, kDamageItem, player[creature[c1].playerIndex].arm[kRightHand], itemDamage, 0);
                            
                            if (creature[c1].inventory[player[creature[c1].playerIndex].arm[kRightHand]].itemCount > 0)
                                creature[c1].inventory[player[creature[c1].playerIndex].arm[kRightHand]].itemCount = creature[c1].inventory[player[creature[c1].playerIndex].arm[kRightHand]].itemCount - itemDamage;
                            
                            if (creature[c1].inventory[player[creature[c1].playerIndex].arm[kRightHand]].itemCount == 0)
                            {
                                if (itemList[creature[c1].inventory[player[creature[c1].playerIndex].arm[kRightHand]].itemID].desiredCount > 0)
                                    in_ItemDestroyed(creature[c1].inventory[player[creature[c1].playerIndex].arm[kRightHand]].itemID, 1);
                                
                                creature[c1].inventory[player[creature[c1].playerIndex].arm[kRightHand]].itemID = 0;
                                
                                player[creature[c1].playerIndex].arm[kRightHand] = 0;
                            }
                            
                            it_CalculateArmorRating(creature[c1].playerIndex);
                        }
                    }
                }
            }
        }
        // --------------- calculate armor damage ---------------
        
        // if (creature[c1].id==kRustBeast)
        // rustDamage=10;
        // else
        // rustDamage=1;
        
        // for (j=0;j<rustDamage;j++)
        if (creature[c2].playerIndex != 0)
            
            // Varto edit 2-26-19
        {
            parrytest = sk_GetSkillLevel(player[creature[c2].playerIndex].skill[kParrying].level);
            if (player[creature[c2].playerIndex].characterClass != 3 && player[creature[c2].playerIndex].characterClass != 4)
            {
                parrytest = 0;
            }
            
            if (tb_Rnd(1, 100) >= parrytest * 2)
            {
                
                for (i = 1; i < 13; i++)
                    if (player[creature[c2].playerIndex].arm[i] != 0)
                        if (it_IsArmor(creature[c2].inventory[player[creature[c2].playerIndex].arm[i]].itemID, false))
                        {
                            
                            if (creature[c2].inventory[player[creature[c2].playerIndex].arm[i]].itemCount > 127) // it's a GM armor item - disappearing armor fix 0.1.3
                            {
                                if (((tb_Rnd(0, (itemList[creature[c2].inventory[player[creature[c2].playerIndex].arm[i]].itemID].durability * 2)) == 1)) || (cr_RustDamage(c1, creature[c2].inventory[player[creature[c2].playerIndex].arm[i]].itemID)))
                                {
                                    
                                    if (cr_RustDamage(c1, creature[c2].inventory[player[creature[c2].playerIndex].arm[i]].itemID))
                                        itemDamage = 10;
                                    else
                                        itemDamage = 1;
                                    
                                    if (creature[c2].inventory[player[creature[c2].playerIndex].arm[i]].itemCount - itemDamage < 127)
                                        itemDamage = creature[c2].inventory[player[creature[c2].playerIndex].arm[i]].itemCount - 127;
                                    
                                    nw_SendToClientDropFromInventorySlot(creature[c2].playerIndex, kDamageItem, player[creature[c2].playerIndex].arm[i], itemDamage, 0);
                                    
                                    if (creature[c2].inventory[player[creature[c2].playerIndex].arm[i]].itemCount > itemDamage)
                                        creature[c2].inventory[player[creature[c2].playerIndex].arm[i]].itemCount = creature[c2].inventory[player[creature[c2].playerIndex].arm[i]].itemCount - itemDamage;
                                    
                                    if (creature[c2].inventory[player[creature[c2].playerIndex].arm[i]].itemCount <= 127)
                                    {
                                        if (itemList[creature[c2].inventory[player[creature[c2].playerIndex].arm[i]].itemID].desiredCount > 0)
                                            in_ItemDestroyed(creature[c2].inventory[player[creature[c2].playerIndex].arm[i]].itemID, 1);
                                        
                                        creature[c2].inventory[player[creature[c2].playerIndex].arm[i]].itemID = 0;
                                        
                                        creature[c2].inventory[player[creature[c2].playerIndex].arm[i]].itemCount = 0;
                                        
                                        player[creature[c2].playerIndex].arm[i] = 0;
                                    }
                                    
                                    it_CalculateArmorRating(creature[c2].playerIndex);
                                }
                            }
                            else // it's a regular armor item
                            {
                                if ((tb_Rnd(0, itemList[creature[c2].inventory[player[creature[c2].playerIndex].arm[i]].itemID].durability) == 1) || (cr_RustDamage(c1, creature[c2].inventory[player[creature[c2].playerIndex].arm[i]].itemID)))
                                {
                                    
                                    if (cr_RustDamage(c1, creature[c2].inventory[player[creature[c2].playerIndex].arm[i]].itemID))
                                        itemDamage = 10;
                                    else
                                        itemDamage = 1;
                                    
                                    if (creature[c2].inventory[player[creature[c2].playerIndex].arm[i]].itemCount - itemDamage < 0)
                                        itemDamage = creature[c2].inventory[player[creature[c2].playerIndex].arm[i]].itemCount;
                                    
                                    nw_SendToClientDropFromInventorySlot(creature[c2].playerIndex, kDamageItem, player[creature[c2].playerIndex].arm[i], itemDamage, 0);
                                    
                                    if (creature[c2].inventory[player[creature[c2].playerIndex].arm[i]].itemCount > 0)
                                        creature[c2].inventory[player[creature[c2].playerIndex].arm[i]].itemCount = creature[c2].inventory[player[creature[c2].playerIndex].arm[i]].itemCount - itemDamage;
                                    
                                    if (creature[c2].inventory[player[creature[c2].playerIndex].arm[i]].itemCount == 0)
                                    {
                                        if (itemList[creature[c2].inventory[player[creature[c2].playerIndex].arm[i]].itemID].desiredCount > 0)
                                            in_ItemDestroyed(creature[c2].inventory[player[creature[c2].playerIndex].arm[i]].itemID, 1);
                                        
                                        creature[c2].inventory[player[creature[c2].playerIndex].arm[i]].itemID = 0;
                                        
                                        player[creature[c2].playerIndex].arm[i] = 0;
                                    }
                                    
                                    it_CalculateArmorRating(creature[c2].playerIndex);
                                }
                            }
                        }
            }
        }
        
        return (true);
    }
}

// ----------------------------------------------------------------- //
int cr_SpecialAttack(int c1, int c2, int param)
// ----------------------------------------------------------------- //
{
    // By calling this function we assume everything was (double) checked - we just need to deal with the attack and remove stamina
    unsigned long currentTime = TickCount();
    int row, col, absorb, j, monsterPtr;
    int paraTime = 0;
    int disoTime = 0;
    
    // Let's still paranoid double check stamina
    if (creature[c1].specialAttackArg2 == 0 || creature[c1].specialAttackArg2 == 3) // 0 or 3 = pay on using
    {
        if (creature[c1].stamina < itemList[creature[c1].specialAttackType].price)
        {
            if (creature[c1].playerIndex != 0)
                nw_SendDisplayMessage(creature[c1].playerIndex, kNotEnoughStaminaMsg);
            
            return (0);
        }
        
        creature[c1].stamina -= itemList[creature[c1].specialAttackType].price;
        
        if (creature[c1].playerIndex != 0)
            player[creature[c1].playerIndex].sendStatsRefresh = true;
    }
    
    if (creature[c1].playerIndex != 0 && c2 != 0)
    {
        switch (player[creature[c1].playerIndex].characterClass)
        {
            case 3:
                sk_TrainProof(c1, c2, 0, kSpecialFighter, 2);
                break;
                
            case 4:
                sk_TrainProof(c1, c2, 0, kSpecialRanger, 2);
                break;
                
            case 5:
                sk_TrainProof(c1, c2, 0, kSpecialRogue, 2);
                break;
        }
    }
    
    switch (creature[c1].specialAttackType)
    {
        case kAttackRage: // direct damage
            // Dave added
            if ((creature[c1].stamina <= 0) || (creature[c1].stamina >= 120))
            {
                creature[c1].stamina = 0;
            }
            if (creature[c1].stamina <= 5)
            {
                // Todo: This was a warning, look into what needs to be correct behavior
                //creature[c1].stamina < 0; // Dave =0
                
                paraTime = (int)(currentTime + 60 * 5);
                if (paraTime > creature[c1].paralyzed)
                    creature[c1].paralyzed = paraTime;
                
                nw_SendDisplayMessage(creature[c1].playerIndex, kExhausted);
                cr_ClearSpat(c1, true);
            }
            else
            {
                if (creature[c1].stamina <= 5)
                {
                    return 0;
                }
                else
                {
                    creature[c1].stamina -= 5;
                }
            }
            
            player[creature[c1].playerIndex].sendStatsRefresh = true;
            
            return param * 3;
            break;
            
        case kAttackKnockback: // direct damage
            
            cr_ClearSpat(c1, true);
            
            if (c2 == 0)
                return 0;
            
            fx_CreatureServerFX(c1, c1, kSpatSwordX, (2 * 60), 0);
            
            switch (creature[c1].facing)
            {
                case 4: // 4
                    row = creature[c2].row + 1;
                    col = creature[c2].col + 1;
                    break;
                    
                case 5: // 5
                    row = creature[c2].row + 1;
                    col = creature[c2].col;
                    break;
                    
                case 6: // 6
                    row = creature[c2].row + 1;
                    col = creature[c2].col - 1;
                    break;
                    
                case 7: // 7
                    row = creature[c2].row;
                    col = creature[c2].col - 1;
                    break;
                    
                case 0: // 0
                    row = creature[c2].row - 1;
                    col = creature[c2].col - 1;
                    break;
                    
                case 1: // 1
                    row = creature[c2].row - 1;
                    col = creature[c2].col;
                    break;
                    
                case 2: // 2
                    row = creature[c2].row - 1;
                    col = creature[c2].col + 1;
                    break;
                    
                case 3: // 3
                    row = creature[c2].row;
                    col = creature[c2].col + 1;
                    break;
            }
            
            if (creatureInfo[creature[c2].id].mobile && creatureInfo[creature[c2].id].size < 3 && creatureMap[row][col] == 0 && cr_InDomain(c2, row, col))
            {
                paraTime = (int)(currentTime + 150);
                if (paraTime > creature[c2].paralyzed)
                    creature[c2].paralyzed = paraTime;
                
                absorb = creature[c2].attackTarget;
                cr_CreatureMoveTo(c2, row, col);
                creature[c2].attackTarget = absorb;
                
                if (creature[c1].playerIndex != 0)
                    nw_SendDisplayMessage(creature[c1].playerIndex, kKnockback);
                
                if (creature[c2].playerIndex != 0)
                    nw_SendDisplayMessage(creature[c2].playerIndex, kYouAreParalyzed);
            }
            else
            {
                nw_SendDisplayMessage(creature[c1].playerIndex, kHitMissed);
            }
            
            return (param + 5);
            
            break;
            
        case kAttackSting: // direct damage
            cr_ClearSpat(c1, true);
            
            if (c2 == 0)
                return 0;
            
            if (!pl_BehindTargetServer(c1, c2))
            {
                nw_SendDisplayMessage(creature[c1].playerIndex, kMustBeBehindTarget);
                return 0;
            }
            
            if (creatureInfo[creature[c2].id].immuneToPoison == false)
                if (itemList[creature[c1].inventory[player[creature[c1].playerIndex].arm[kRightHand]].itemID].poison)
                {
                    if (creature[c2].poison + 3 < 6)
                        creature[c2].poison = creature[c2].poison + 3;
                    else
                        creature[c2].poison = 6;
                    
                    if (creature[c2].playerIndex != 0)
                        nw_SendDisplayMessage(creature[c2].playerIndex, kYouHaveBeenPoisoned);
                }
            
            fx_CreatureServerFX(c1, c1, kSpatSwordX, (2 * 60), 0);
            
            if (creature[c1].playerIndex != 0)
                nw_SendDisplayMessage(creature[c1].playerIndex, kBackstabDone0);
            
            return (param);
            break;
            
            // Original
        case kAttackBackstab: // direct damage
            cr_ClearSpat(c1, true);
            
            if (c2 == 0)
                return 0;
            
            if (!pl_BehindTargetServer(c1, c2))
            {
                nw_SendDisplayMessage(creature[c1].playerIndex, kMustBeBehindTarget);
                return 0;
            }
            
            if (creatureInfo[creature[c2].id].size < 3)
            {
                paraTime = (int)(currentTime + 120 + 60 * (sk_GetSkillLevel(player[creature[c1].playerIndex].skill[kAnatomy].level) / 2));
                if (paraTime > creature[c2].paralyzed)
                    creature[c2].paralyzed = paraTime;
            }
            
            fx_CreatureServerFX(c1, c1, kSpatSwordX, (2 * 60), 0);
            
            if (creature[c1].playerIndex != 0)
                nw_SendDisplayMessage(creature[c1].playerIndex, kBackstabDone1);
            
            if (creature[c2].playerIndex != 0)
                nw_SendDisplayMessage(creature[c2].playerIndex, kYouAreParalyzed);
            
            cr_AddSuccessToCreatureSuccessArray(c2, creature[c1].playerIndex, tb_Rnd(3, 4), kAnatomy);
            
            // Dave edit - level)*2.5f));
            return (param + tb_Round((float)sk_GetSkillLevel(player[creature[c1].playerIndex].skill[kAnatomy].level) * 1.5f));
            break;
            
        case kAttackDecimate: // direct damage
            cr_ClearSpat(c1, true);
            
            if (c2 == 0)
                return 0;
            
            if (!pl_BehindTargetServer(c1, c2))
            {
                nw_SendDisplayMessage(creature[c1].playerIndex, kMustBeBehindTarget);
                return 0;
            }
            
            fx_CreatureServerFX(c1, c1, kSpatSwordX, (2 * 60), 0);
            
            if (creatureInfo[creature[c2].id].size < 3)
            {
                paraTime = (int)(currentTime + 60 + (sk_GetSkillLevel(player[creature[c1].playerIndex].skill[kAnatomy].level) / 3));
                if (paraTime > creature[c2].paralyzed)
                    creature[c2].paralyzed = paraTime;
            }
            
            if (creature[c1].playerIndex != 0)
                nw_SendDisplayMessage(creature[c1].playerIndex, kBackstabDone2);
            
            if (creature[c2].playerIndex != 0)
                nw_SendDisplayMessage(creature[c2].playerIndex, kYouAreParalyzed);
            
            cr_AddSuccessToCreatureSuccessArray(c2, creature[c1].playerIndex, tb_Rnd(4, 5), kAnatomy);
            
            return (param + tb_Round((float)sk_GetSkillLevel(player[creature[c1].playerIndex].skill[kAnatomy].level) * 3.5f));
            break;
            
        case kAttackTaunt: // direct damage
            cr_ClearSpat(c1, true);
            
            if (c2 == 0)
                return 0;
            
            fx_CreatureServerFX(c1, c1, kSpatSwordX, (2 * 60), 0);
            creature[c2].attackTarget = c1;
            creature[c2].taunted = currentTime + 120;
            
            if (creature[c1].playerIndex != 0)
                nw_SendDisplayMessage(creature[c1].playerIndex, kTaunt);
            
            return param;
            break;
            
        case kAttackBoomingBlow: // direct damage
            cr_ClearSpat(c1, true);
            if (c2 == 0)
                return 0;
            cr_AddSound(c2, kExplosionSnd);
            fx_CreatureServerFX(c1, c1, kSpatSwordX, (2 * 60), 0);
            
            if (creature[c1].playerIndex != 0)
                nw_SendDisplayMessage(creature[c1].playerIndex, kBoomingBlow);
            
            return (param * 2);
            break;
            
        case kAttackPoleStrike:
            cr_ClearSpat(c1, true);
            if (c2 == 0)
                return 0;
            cr_AddSound(c2, kBluntAttackSnd);
            fx_CreatureServerFX(c1, c1, kSpatSwordX, (2 * 60), 0);
            absorb = param * 10;
            
            disoTime = (int)(currentTime + absorb);
            if (disoTime > creature[c2].disorientation)
                creature[c2].disorientation = disoTime;
            
            if (creature[c2].playerIndex != 0)
            {
                nw_SendDisplayMessage(creature[c2].playerIndex, kYouAreDisoriented);
            }
            
            return (param * 1.3);
            
            break;
            
        case kAttackEscapeMove: // direct damage
            cr_ClearSpat(c1, true);
            if (c2 == 0)
                return 0;
            fx_CreatureServerFX(c1, c1, kSpatSwordX, (2 * 60), 0);
            if (creatureInfo[creature[c2].id].mobile && creatureInfo[creature[c2].id].size < 3)
            {
                paraTime = (int)(currentTime + (tb_Rnd(3, 5) * 60));
                if (paraTime > creature[c2].paralyzed)
                    creature[c2].paralyzed = paraTime;
                
                if (creature[c1].playerIndex != 0)
                    nw_SendDisplayMessage(creature[c1].playerIndex, kEscapeMove);
                
                if (creature[c2].playerIndex != 0)
                    nw_SendDisplayMessage(creature[c2].playerIndex, kYouAreParalyzed);
                
                return 2;
            }
            else
            {
                nw_SendDisplayMessage(creature[c1].playerIndex, kHitMissed);
                return 0;
            }
            
            break;
            
        case kAttackAimedShot: // direct damage
            cr_ClearSpat(c1, true);
            if (c2 == 0)
                return 0;
            fx_CreatureServerFX(c1, c1, kSpatSwordX, (2 * 60), 0);
            
            if (creature[c1].playerIndex != 0)
                nw_SendDisplayMessage(creature[c1].playerIndex, kAimedShot);
            
            return (param + tb_Round((float)sk_GetSkillLevel(player[creature[c1].playerIndex].skill[kAnatomy].level) * 1.0f));
            break;
            
        case kAttackGrapplingShot: // direct damage
            
            cr_ClearSpat(c1, true);
            if (c2 == 0)
                return 0;
            if (creatureInfo[creature[c2].id].mobile && creatureInfo[creature[c2].id].size < 2)
            {
                switch (creature[c1].facing)
                {
                    case 0:
                        row = creature[c1].row - 2;
                        col = creature[c1].col - 2;
                        break;
                        
                    case 1:
                        row = creature[c1].row - 2;
                        col = creature[c1].col;
                        break;
                        
                    case 2:
                        row = creature[c1].row - 2;
                        col = creature[c1].col + 2;
                        break;
                        
                    case 3:
                        row = creature[c1].row;
                        col = creature[c1].col + 2;
                        break;
                        
                    case 4:
                        row = creature[c1].row + 2;
                        col = creature[c1].col + 2;
                        break;
                        
                    case 5:
                        row = creature[c1].row + 2;
                        col = creature[c1].col;
                        break;
                        
                    case 6:
                        row = creature[c1].row + 2;
                        col = creature[c1].col - 2;
                        break;
                        
                    case 7:
                        row = creature[c1].row;
                        col = creature[c1].col - 2;
                        break;
                }
                
                if (creatureMap[row][col] == 0 && cr_InDomain(c2, row, col))
                {
                    cr_CreatureMoveTo(c2, row, col);
                    
                    if (creature[c1].playerIndex != 0)
                        nw_SendDisplayMessage(creature[c1].playerIndex, kGrapplingShot);
                    
                    return 0;
                }
            }
            
            nw_SendDisplayMessage(creature[c1].playerIndex, kHitMissed);
            return 0;
            break;
            
        case kAttackDoubleStrike: // attack speed
        case kAttackDoubleShot:
            cr_ClearSpat(c1, true);
            fx_CreatureServerFX(c1, c1, kSpatSwordX, (2 * 60), 0);
            return 80;
            break;
            
        case kAttackRangerSwiftness: // attack speed
            if (creature[c1].stamina <= 5)
            {
                creature[c1].stamina = 0;
                cr_ClearSpat(c1, true);
                nw_SendDisplayMessage(creature[c1].playerIndex, kExhausted);
            }
            else
            {
                creature[c1].stamina -= 5;
            }
            
            player[creature[c1].playerIndex].sendStatsRefresh = true;
            return param / 2;
            break;
            
        case kAttackLesserDefense: // damage absorb
            absorb = param / 4;
            
            if (creature[c1].stamina < absorb)
            {
                absorb = creature[c1].stamina;
                creature[c1].stamina = 0;
                cr_ClearSpat(c1, true);
                nw_SendDisplayMessage(creature[c1].playerIndex, kDefenseEnd);
            }
            else
            {
                creature[c1].stamina -= absorb;
            }
            
            player[creature[c1].playerIndex].sendStatsRefresh = true;
            return param - absorb;
            break;
            
        case kAttackGreaterDefense:
            absorb = param / 2;
            
            if (creature[c1].stamina < absorb / 2)
            {
                absorb = creature[c1].stamina * 2;
                creature[c1].stamina = 0;
                cr_ClearSpat(c1, true);
                nw_SendDisplayMessage(creature[c1].playerIndex, kDefenseEnd);
            }
            else
            {
                creature[c1].stamina -= absorb / 2;
            }
            
            player[creature[c1].playerIndex].sendStatsRefresh = true;
            return param - absorb;
            break;
    }
    
    return 0;
}

// ----------------------------------------------------------------- //
void cr_ClearSpat(int c, TBoolean send)
// ----------------------------------------------------------------- //
{
    creature[c].specialAttackType = -1;
    creature[c].specialAttackArg1 = -1;
    creature[c].specialAttackArg2 = -1;
    
    if (send && creature[c].playerIndex != 0)
        nw_SendClearSpat(creature[c].playerIndex);
}

// ----------------------------------------------------------------- //
void cr_CheckForPetGuarding(int c2, int c1)
// ----------------------------------------------------------------- //

{
    int i;
    
    if (creature[c2].playerIndex != 0)
        if (player[c2].dead == false)
            for (i = 0; i < kMaxPets; i++) // 0.1.4
                if (player[creature[c2].playerIndex].pet[i] != 0)
                    if (player[creature[c2].playerIndex].petInStable[i] == false)
                        if (creature[player[creature[c2].playerIndex].pet[i]].command == kGuard)
                            if (creature[player[creature[c2].playerIndex].pet[i]].attackTarget == 0)
                                creature[player[creature[c2].playerIndex].pet[i]].possibleTarget = c1;
}

// ----------------------------------------------------------------- //
int cr_MinimumDistanceToHuman(int r, int c)
// ----------------------------------------------------------------- //

{
    int firstRow;
    int lastRow;
    int firstCol;
    int lastCol;
    int row;
    int col;
    int dist;
    int minDist;
    
    firstRow = r - 10;
    lastRow = r + 10;
    firstCol = c - 10;
    lastCol = c + 10;
    
    if (firstRow < 0)
        firstRow = 0;
    
    if (lastRow >= kMapWidth)
        lastRow = kMapWidth - 1;
    
    if (firstCol < 0)
        firstCol = 0;
    
    if (lastCol >= kMapHeight)
        lastCol = kMapHeight - 1;
    
    dist = 0;
    
    minDist = 9999;
    
    for (row = firstRow; row <= lastRow; row++)
        for (col = firstCol; col <= lastCol; col++)
            if ((row > 0) && (row < kMapWidth) && (col > 0) && (col < kMapHeight))
                if (creatureMap[row][col] != 0)
                    if ((creature[creatureMap[row][col]].playerIndex != 0) || (creature[creatureMap[row][col]].master != 0))
                    {
                        dist = cr_RealDistanceFrom(creatureMap[row][col], r, c);
                        
                        if (dist < minDist)
                            minDist = dist;
                    }
    
    return (minDist);
}

// ----------------------------------------------------------------- //
void cr_GetCreatureRetreat(int c, int *fleeRow, int *fleeCol)
// ----------------------------------------------------------------- //

{
    int firstRow;
    int lastRow;
    int firstCol;
    int lastCol;
    int row;
    int col;
    int minDist = 0;
    // int         maxDist;
    int dist;
    
    firstRow = creature[c].row - 1;
    lastRow = creature[c].row + 1;
    firstCol = creature[c].col - 1;
    lastCol = creature[c].col + 1;
    
    if (firstRow < 0)
        firstRow = 0;
    
    if (lastRow >= kMapWidth)
        lastRow = kMapWidth - 1;
    
    if (firstCol < 0)
        firstCol = 0;
    
    if (lastCol >= kMapHeight)
        lastCol = kMapHeight - 1;
    
    minDist = cr_MinimumDistanceToHuman(creature[c].row, creature[c].col);
    
    if (minDist < 9999999)
        for (row = firstRow; row <= lastRow; row++)
            for (col = firstCol; col <= lastCol; col++)
                if ((row > 0) && (row < kMapWidth) && (col > 0) && (col < kMapHeight))
                    if (cr_InDomain(c, row, col))
                    {
                        dist = cr_MinimumDistanceToHuman(row, col);
                        
                        if (dist > minDist)
                        {
                            *fleeRow = row;
                            *fleeCol = col;
                            return;
                        }
                    }
    
    *fleeRow = 0;
    
    *fleeCol = 0;
}

// ----------------------------------------------------------------- //
void cr_GetSpotFarthestAway(int c1, int c2, int *fleeRow, int *fleeCol)
// ----------------------------------------------------------------- //

{
    int firstRow;
    int lastRow;
    int firstCol;
    int lastCol;
    int maxDist;
    int r;
    int c;
    int row;
    int col;
    // int         d1;
    int d2;
    int d;
    // int         currentDistance;
    
    firstRow = creature[c1].row - 4;
    lastRow = creature[c1].row + 4;
    firstCol = creature[c1].col - 4;
    lastCol = creature[c1].col + 4;
    
    if (firstRow < 0)
        firstRow = 0;
    
    if (lastRow >= kMapWidth)
        lastRow = kMapWidth - 1;
    
    if (firstCol < 0)
        firstCol = 0;
    
    if (lastCol >= kMapHeight)
        lastCol = kMapHeight - 1;
    
    maxDist = cr_RealDistanceFrom(c2, creature[c1].row, creature[c1].col);
    
    r = 0;
    
    c = 0;
    
    // currentDistance=cr_RealDistanceFrom(c2,creature[c1].row,creature[c1].col);
    for (row = firstRow; row <= lastRow; row++)
        for (col = firstCol; col <= lastCol; col++)
            if (cr_ObstacleBetween2(c1, row, col, creature[c1].row, creature[c1].col, creatureInfo[creature[c1].id].domain, &d, c1, c2, (cr_ImmuneToFF(creature[c1].id) || creatureInfo[creature[c1].id].fire)) == false)
            {
                // d1=cr_RealDistanceFrom(c1,row, col);
                d2 = cr_RealDistanceFrom(c2, row, col);
                
                if (d2 > maxDist)
                {
                    maxDist = d2;
                    r = row;
                    c = col;
                }
            }
    
    *fleeRow = r;
    
    *fleeCol = c;
}

// ----------------------------------------------------------------- //
void cr_CheckForGuardingPets(int c2, int c1)
// ----------------------------------------------------------------- //

{
    int i;
    
    if (creature[c2].playerIndex != 0) // check for pets guarding
        if (player[c2].dead == false)
            for (i = 0; i < kMaxPets; i++)
                if (player[creature[c2].playerIndex].pet[i] != 0)
                    if (player[creature[c2].playerIndex].petInStable[i] == false)
                        if (creature[player[creature[c2].playerIndex].pet[i]].command == kGuard)
                            if (creature[player[creature[c2].playerIndex].pet[i]].attackTarget == 0)
                                if (creature[player[creature[c2].playerIndex].pet[i]].possibleTarget == 0)
                                    creature[player[creature[c2].playerIndex].pet[i]].possibleTarget = c1;
}

// ----------------------------------------------------------------- //
void cr_MoveCreatures(void)
// ----------------------------------------------------------------- //

{
    int i;
    int j;
    // int                      k;
    UInt16 row;
    UInt16 col;
    unsigned long currentTime = tb_CurrentTick() + 1;
    int rowDir;
    int colDir;
    TBoolean doMove;
    int modifier = 0;
    TBoolean forceMove; // position same, but state change ... ex: turtle surfacing
    TBoolean inCombat = false;
    // TBoolean             onTrail;
    // int                      dRow;
    // int                      dCol;
    // TBoolean             foundShortcut;
    // TBoolean             sibling;
    TBoolean stepOnLatter;
    int raiseChance;
    int poison;
    // int                  dropped;
    // int                  tryRow;
    // int                  tryCol;
    int dist;
    int crow;
    int ccol;
    int nrow;
    int ncol;
    int rowDist;
    int colDist;
    int rowDist2;
    int colDist2;
    int dist2;
    TBoolean outOfRange;
    TBoolean clericHoldingWeapon;
    int theRow;
    int theCol;
    TBoolean tracking;
    int stepRow;
    int stepCol;
    TBoolean attacking;
    TBoolean running;
    TBoolean spellcasterFlying;
    int fleeRow;
    int fleeCol;
    TBoolean followingMaster;
    TBoolean followMaster;
    UInt16 petRow;
    UInt16 petCol;
    int firstRow;
    int lastRow;
    int firstCol;
    int lastCol;
    int scanRow;
    int scanCol;
    int humansInArea;
    TBoolean farFromHome;
    TBoolean canReveal;
    TBoolean stinks;
    int staminaRegen;
    int magicPointsRegen;
    int staminaStep;
    int ringdamage;
    // int                     checkTime;
    // int                     wearingPlate;
    
    char text[kStringLength], temp[kStringLength];
    
#ifdef _FUNCTIONTRACEDEBUGGING
    fi_WriteToErrorLog("cr_MoveCreatures Entry");
#endif
    
    for (i = 0; i < kMaxBloodStains; i++)
        if (bloodStain[i].id != 0)
            if (currentTime > bloodStain[i].expireTime)
                cr_ClearBloodStain(i);
    
    for (i = 1; i < kMaxPlayers; i++) // check for players attacking --> 1..5000 reserved for players
        if (creature[i].playerIndex != 0)
            creature[i].beingAttacked = 0;
    
    /********************************************************************************
    * PLAYERS
    ********************************************************************************/
    for (i = 1; i < kMaxPlayers; i++) // check for players attacking --> 1..5000 reserved for players
        if (creature[i].playerIndex != 0)
        {
            if (cr_SpeechExpired(currentTime, creature[i].talkTime))
            {
                creature[i].talkWhen = 0;
                creature[i].talkTime = 0;
                creature[i].talkID = 0;
                strcpy(creature[i].talk, "");
            }
            
            humansInArea = 0;
            
            firstRow = creature[i].row - 6;
            lastRow = creature[i].row + 6;
            firstCol = creature[i].col - 6;
            lastCol = creature[i].col + 6;
            
            if (firstRow < 0)
                firstRow = 1;
            else if (lastRow >= kMapWidth)
                lastRow = kMapWidth - 1;
            
            if (firstCol < 0)
                firstCol = 1;
            else if (lastCol >= kMapHeight)
                lastCol = kMapHeight - 1;
            
            for (scanRow = firstRow; scanRow < lastRow; scanRow++)
                for (scanCol = firstCol; scanCol < lastCol; scanCol++)
                    if (creatureMap[scanRow][scanCol] != 0)
                        if (creature[creatureMap[scanRow][scanCol]].id == kHuman)
                            if (pl_AuthorizedTo(creatureMap[scanRow][scanCol], kRegularPlayer))
                                humansInArea++;
            
            if (humansInArea == 1)
                player[creature[i].playerIndex].maxAttackers = 5;
            else if ((humansInArea == 2) || (humansInArea == 3))
                player[creature[i].playerIndex].maxAttackers = 3;
            else
                player[creature[i].playerIndex].maxAttackers = 2;
            
            player[creature[i].playerIndex].maxAttackers = 5; // change 018.4
            
            /*if ((player[creature[i].playerIndex].lastMove+(3600*40))<currentTime) // ------ check for move inactivity
             if (pl_AuthorizedTo(i,kRegularPlayer)) // put in carbon 11/27
             pl_SendMacroWarning(creature[i].playerIndex);*/
            
            pl_CalculatePetLoyalty(creature[i].playerIndex);
            
            if (creature[i].soundFX != 0)
                if ((creature[i].soundFXTime + 300) < currentTime) // kill sound after 2 seconds
                {
                    creature[i].soundFX = 0;
                    creature[i].soundFXTime = 0;
                    creature[i].soundID = 0;
                }
            
            if (player[creature[i].playerIndex].turnUntil != 0)
                if (currentTime > player[creature[i].playerIndex].turnUntil)
                    player[creature[i].playerIndex].turnUntil = 0;
            
            if (creature[i].dieTime != 0)
                if (currentTime > creature[i].dieTime)
                {
                    cr_Dead(i);
                    continue;
                }
            
            if ((creature[i].pathRow[creature[i].pathPtr] != 0) && (currentTime > creature[i].nextMoveTime))
            {
                crow = creature[i].row;
                ccol = creature[i].col;
                nrow = creature[i].pathRow[creature[i].pathPtr];
                ncol = creature[i].pathCol[creature[i].pathPtr];
                
                if ((crow == nrow) && (ccol == ncol))
                {
                    creature[i].pathPtr = 0;
                    
                    for (j = 0; j < kMaxPath; j++)
                    {
                        creature[i].pathRow[j] = 0;
                        creature[i].pathCol[j] = 0;
                    }
                }
                else
                {
                    if ((crow < nrow) && (ccol == ncol))
                        if (pl_PlayerMove(creature[i].playerIndex, 1))
                            creature[i].pathPtr++;
                    
                    if ((crow > nrow) && (ccol == ncol))
                        if (pl_PlayerMove(creature[i].playerIndex, 2))
                            creature[i].pathPtr++;
                    
                    if ((crow == nrow) && (ccol > ncol))
                        if (pl_PlayerMove(creature[i].playerIndex, 3))
                            creature[i].pathPtr++;
                    
                    if ((crow == nrow) && (ccol < ncol))
                        if (pl_PlayerMove(creature[i].playerIndex, 4))
                            creature[i].pathPtr++;
                    
                    if ((crow < nrow) && (ccol < ncol))
                        if (pl_PlayerMove(creature[i].playerIndex, 5))
                            creature[i].pathPtr++;
                    
                    if ((crow < nrow) && (ccol > ncol))
                        if (pl_PlayerMove(creature[i].playerIndex, 7))
                            creature[i].pathPtr++;
                    
                    if ((crow > nrow) && (ccol < ncol))
                        if (pl_PlayerMove(creature[i].playerIndex, 6))
                            creature[i].pathPtr++;
                    
                    if ((crow > nrow) && (ccol > ncol))
                        if (pl_PlayerMove(creature[i].playerIndex, 8))
                            creature[i].pathPtr++;
                    
                    creature[i].nextMoveTime = currentTime + 30;
                    
                    if (player[creature[i].playerIndex].speed > 0)
                        creature[i].nextMoveTime -= player[creature[i].playerIndex].speed;
                    
                    if (in_ItemEquipedServer(creature[i].playerIndex, kCharmOfSwiftness))
                        creature[i].nextMoveTime -= 5;
                    
                    if (player[creature[i].playerIndex].meditating)
                    {
                        player[creature[i].playerIndex].meditating = false;
                        nw_SendDisplayMessage(creature[i].playerIndex, kConcentrationDisturbed);
                    }
                    
                    //------------------------------------STEALTH---------------------------------------------------------------
                    if (pl_AuthorizedTo(i, kRegularPlayer) && player[creature[i].playerIndex].stealth)
                    {
                        // all declaration top of block, variable unset when block exists, for both
                        int total_num_moves = sk_GetSkillLevel(player[creature[i].playerIndex].skill[kStealth].level);
                        
                        int player_stealth_moves = player[creature[i].playerIndex].stealthMoves;
                        
                        dist = 0;
                        
                        if (in_ItemEquipedServer(creature[i].playerIndex, kBrownBreastLeather) || in_ItemEquipedServer(creature[i].playerIndex, kBrownLeatherLegs) || in_ItemEquipedServer(creature[i].playerIndex, kBrownLeatherArms)) {
                            dist = dist - 1;
                        }
                        
                        if ((in_ItemEquipedServer(creature[i].playerIndex, kChainGauntlets)) ||
                            (in_ItemEquipedServer(creature[i].playerIndex, kChainArms)) ||
                            (in_ItemEquipedServer(creature[i].playerIndex, kChainLegs)) ||
                            (in_ItemEquipedServer(creature[i].playerIndex, kBreastChain)) ||
                            (in_ItemEquipedServer(creature[i].playerIndex, kChainMailHelmet)))
                            dist = dist - 2;
                        
                        if ((in_ItemEquipedServer(creature[i].playerIndex, kBlackBreastPlate)) ||
                            (in_ItemEquipedServer(creature[i].playerIndex, kBlackLegsPlate)) ||
                            (in_ItemEquipedServer(creature[i].playerIndex, kBlackVikingHelmet)) ||
                            (in_ItemEquipedServer(creature[i].playerIndex, kBlackClosedPlateHelmet)) ||
                            (in_ItemEquipedServer(creature[i].playerIndex, kBlackSlottedPlateHelmet)) ||
                            (in_ItemEquipedServer(creature[i].playerIndex, kBlackOpenPlateHelmet)) ||
                            (in_ItemEquipedServer(creature[i].playerIndex, kBlackPlateGauntlets)) ||
                            (in_ItemEquipedServer(creature[i].playerIndex, kBlackPlateArms)) ||
                            (in_ItemEquipedServer(creature[i].playerIndex, kVikingHelmet)))
                            dist = dist - 7;
                        
                        if ((in_ItemEquipedServer(creature[i].playerIndex, kClosedPlateHelmet)) ||
                            (in_ItemEquipedServer(creature[i].playerIndex, kSlottedPlateHelmet)) ||
                            (in_ItemEquipedServer(creature[i].playerIndex, kPlateGauntlets)) ||
                            (in_ItemEquipedServer(creature[i].playerIndex, kPlateArms)) ||
                            (in_ItemEquipedServer(creature[i].playerIndex, kLegsPlate)) ||
                            (in_ItemEquipedServer(creature[i].playerIndex, kBreastPlate)) ||
                            (in_ItemEquipedServer(creature[i].playerIndex, kOpenPlateHelmet)) ||
                            (in_ItemEquipedServer(creature[i].playerIndex, kVikingHelmet)))
                            dist = dist - 10;
                        
                        if (in_ItemEquipedServer(creature[i].playerIndex, kRingOfShadows))
                            dist = dist + 3;
                        else if (in_ItemEquipedServer(creature[i].playerIndex, kRingOfStealth))
                            dist = dist + 2;
                        else if (in_ItemEquipedServer(creature[i].playerIndex, kDiscretionRing))
                            dist = dist + 1;
                        
                        total_num_moves += dist; // add dist
                        if (player_stealth_moves + 1 + tb_Rnd(0, 2) - 1 >= total_num_moves)
                        {
                            if (player_stealth_moves + 1 >= total_num_moves)
                            {
                                // we are unstealthed
                                player[creature[i].playerIndex].stealth = false;
                                player[creature[i].playerIndex].stealthCool = TickCount() + 3 * 60;
                                nw_SendDisplayMessage(i, kLeavingStealth);
                                player[creature[i].playerIndex].stealthMoves = 0;
                            }
                            // half chance last X moves
                            else if (tb_Rnd(0, 10) >= 6) // 1,2 = 50% chance
                                // we are ok
                            {
                                
                                player[creature[i].playerIndex].stealthMoves++;
                                // fi_WriteToErrorLog("Stealthed ok");
                            }
                            else
                            {
                                // sprintf (tmp_thing,"Mean random was: %d",tmp_shog_rnd);
                                // fi_WriteToErrorLog(tmp_thing);
                                // we are unstealthed
                                player[creature[i].playerIndex].stealth = false;
                                player[creature[i].playerIndex].stealthCool = TickCount() + 3 * 60;
                                nw_SendDisplayMessage(i, kLeavingStealth);
                                player[creature[i].playerIndex].stealthMoves = 0;
                            }
                        }
                        else
                        {
                            player[creature[i].playerIndex].stealthMoves++;
                        }
                    }
                    // creature[i].nextMoveTime =   currentTime+29; // small move step test
                    
                    if (creature[i].pathPtr >= kMaxPath)
                    {
                        creature[i].pathPtr = 0;
                        
                        for (j = 0; j < kMaxPath; j++)
                        {
                            creature[i].pathRow[j] = 0;
                            creature[i].pathCol[j] = 0;
                        }
                    }
                }
            }
            
            //--------------------------------------------------------------------------
            if (currentTime > player[creature[i].playerIndex].saveAt)
            {
                fi_SavePlayerData(creature[i].playerIndex);
                player[creature[i].playerIndex].saveAt = TickCount() + (3600 * kPlayerSaveTime);
            }
            
            if (player[creature[i].playerIndex].dead == false)
            {
                if (creature[i].strengthTime != 0)
                    if (currentTime > creature[i].strengthTime)
                    {
                        creature[i].strengthTime = 0;
                        creature[i].strengthOffset = 0;
                        player[creature[i].playerIndex].sendStatsRefresh = true;
                    }
                
                if (creature[i].intelligenceTime != 0)
                    if (currentTime > creature[i].intelligenceTime)
                    {
                        creature[i].intelligenceTime = 0;
                        creature[i].intelligenceOffset = 0;
                        player[creature[i].playerIndex].sendStatsRefresh = true;
                    }
                
                if (creature[i].dexterityTime != 0)
                    if (currentTime > creature[i].dexterityTime)
                    {
                        creature[i].dexterityTime = 0;
                        creature[i].dexterityOffset = 0;
                        player[creature[i].playerIndex].sendStatsRefresh = true;
                    }
                
                if (creature[i].opportunityTime != 0)
                    if (currentTime > creature[i].opportunityTime)
                        creature[i].opportunityTime = 0;
                
                if (player[creature[i].playerIndex].morphTime != 0)
                    if (currentTime > player[creature[i].playerIndex].morphTime)
                    {
                        player[creature[i].playerIndex].morphTime = 0;
                        player[creature[i].playerIndex].morph = 0;
                        
                        nw_SendClearName(creature[i].playerIndex);
                    }
                
                // Handle Possible Ground Effects
                if (ge_HandlePossibleGroundEffect(i, currentTime))
                {
                    continue;
                }
                
                // Handle Darkness
                if (creature[i].darkness != 0)
                {
                    if (creature[i].darkness < currentTime)
                    {
                        creature[i].darkness = 0;
                        nw_SendDarkness(i, false);
                    }
                }
                
                if (currentTime > creature[i].nextStatTime)
                {
                    // ------------------------------ raise magic points
                    clericHoldingWeapon = false;
                    
                    if (player[creature[i].playerIndex].characterClass == 1)
                    {
                        if (player[creature[i].playerIndex].arm[kRightHand] != 0)
                        {
                            if (it_IsWeapon(creature[i].inventory[player[creature[i].playerIndex].arm[kRightHand]].itemID))
                                clericHoldingWeapon = true;
                            
                            if (itemList[creature[i].inventory[player[creature[i].playerIndex].arm[kRightHand]].itemID].silver)
                                clericHoldingWeapon = false;
                        }
                        
                        if (player[creature[i].playerIndex].arm[kLeftHand] != 0)
                        {
                            if (it_IsWeapon(creature[i].inventory[player[creature[i].playerIndex].arm[kLeftHand]].itemID))
                                clericHoldingWeapon = true;
                            
                            if (itemList[creature[i].inventory[player[creature[i].playerIndex].arm[kLeftHand]].itemID].silver)
                                clericHoldingWeapon = false;
                        }
                        
                        if ((player[creature[i].playerIndex].arm[kLeftHand] != 0) && (player[creature[i].playerIndex].arm[kRightHand] != 0))
                        {
                            if ((it_IsWeapon(creature[i].inventory[player[creature[i].playerIndex].arm[kLeftHand]].itemID)) && (it_IsWeapon(creature[i].inventory[player[creature[i].playerIndex].arm[kRightHand]].itemID)))
                                clericHoldingWeapon = true;
                            
                            if ((itemList[creature[i].inventory[player[creature[i].playerIndex].arm[kLeftHand]].itemID].silver) && (itemList[creature[i].inventory[player[creature[i].playerIndex].arm[kRightHand]].itemID].silver))
                                clericHoldingWeapon = false;
                        }
                    }
                    
                    staminaRegen = 0;
                    staminaStep = creature[i].dexterity / 60;
                    
                    // Dave
                    // if (wearingPlate==1)
                    // staminaStep=staminaStep-10;
                    
                    if (staminaStep <= 0)
                        staminaStep = 1;
                    
                    if (creature[i].nextMoveTime < currentTime + 60 * 3) // not running
                        staminaRegen += staminaStep;
                    
                    if (creature[i].attackTarget == 0) // not attacking
                    {
                        staminaRegen += staminaStep;
                    }
                    else
                    {
                        staminaRegen = 0;
                        
                        if (player[creature[i].playerIndex].characterClass == 5 || pl_AuthorizedTo(i, kIsAnyGM)) // rogue edge
                            if (tb_Rnd(1, 3) < 3)
                                staminaRegen += staminaStep;
                    }
                    
                    if (creature[i].specialAttackType != -1)
                    {
                        staminaRegen = 0;
                        
                        // deal with stamina over time consuming spats..
                        if (creature[i].specialAttackType == kAttackRage && tb_Rnd(1, 2) == 1)
                        {
                            if (creature[i].stamina == 1)
                            {
                                int paraTime = TickCount() + 60 * 5;
                                if (paraTime > creature[i].paralyzed)
                                    creature[i].paralyzed = paraTime;
                                
                                // Todo: This should be looked into, was a warning
                                //creature[i].stamina < 5; // Dave stamina=0;
                                nw_SendDisplayMessage(creature[i].playerIndex, kExhausted);
                                cr_ClearSpat(i, true);
                            }
                            else
                            {
                                creature[i].stamina--;
                            }
                        }
                    }
                    
                    if (creature[i].stamina < creature[i].dexterity)
                    {
                        if (creature[i].godMode)
                            staminaRegen += 15;
                        
                        creature[i].stamina += staminaRegen;
                        
                        if (creature[i].stamina + staminaRegen > creature[i].dexterity)
                            creature[i].stamina = creature[i].dexterity;
                        
                        player[creature[i].playerIndex].sendStatsRefresh = true;
                    }
                    
                    // Stealth rings----------------------------------------------------------------------------------
                    if (player[creature[i].playerIndex].arm[kRightFinger] != 0 && creature[creature[i].playerIndex].inventory[player[creature[i].playerIndex].arm[kRightFinger]].itemID == kRingOfShadows)
                        if (pl_AuthorizedTo(i, kRegularPlayer) && player[creature[i].playerIndex].stealth)
                            if (creature[i].nextMoveTime > currentTime)
                                if (tb_Rnd(1, 20) <= 2)
                                {
                                    
                                    if (tb_Rnd(1, 10) <= 2)
                                    {
                                        ringdamage = 1;
                                        nw_SendToClientDropFromInventorySlot(i, kDamageItem, player[creature[i].playerIndex].arm[kRightFinger], ringdamage, 0);
                                        
                                        if (creature[i].inventory[player[creature[i].playerIndex].arm[kRightFinger]].itemCount <= ringdamage)
                                        {
                                            if (itemList[creature[i].inventory[player[creature[i].playerIndex].arm[kRightFinger]].itemID].desiredCount > 0)
                                                in_ItemDestroyed(creature[i].inventory[player[creature[i].playerIndex].arm[kRightFinger]].itemID, 1);
                                            
                                            creature[i].inventory[player[creature[i].playerIndex].arm[kRightFinger]].itemID = 0;
                                            
                                            player[creature[i].playerIndex].arm[kRightFinger] = 0;
                                        }
                                        else
                                            creature[i].inventory[player[creature[i].playerIndex].arm[kRightFinger]].itemCount = creature[i].inventory[player[creature[i].playerIndex].arm[kRightFinger]].itemCount - ringdamage;
                                    }
                                    
                                    player[creature[i].playerIndex].sendStatsRefresh = true;
                                }
                    
                    if (player[creature[i].playerIndex].arm[kLeftFinger] != 0 && creature[creature[i].playerIndex].inventory[player[creature[i].playerIndex].arm[kLeftFinger]].itemID == kRingOfShadows)
                        if (pl_AuthorizedTo(i, kRegularPlayer) && player[creature[i].playerIndex].stealth)
                            if (creature[i].nextMoveTime > currentTime)
                                if (tb_Rnd(1, 20) <= 2)
                                {
                                    
                                    if (tb_Rnd(1, 10) <= 2)
                                    {
                                        ringdamage = 1;
                                        nw_SendToClientDropFromInventorySlot(i, kDamageItem, player[creature[i].playerIndex].arm[kLeftFinger], ringdamage, 0);
                                        
                                        if (creature[i].inventory[player[creature[i].playerIndex].arm[kLeftFinger]].itemCount <= ringdamage)
                                        {
                                            if (itemList[creature[i].inventory[player[creature[i].playerIndex].arm[kLeftFinger]].itemID].desiredCount > 0)
                                                in_ItemDestroyed(creature[i].inventory[player[creature[i].playerIndex].arm[kLeftFinger]].itemID, 1);
                                            
                                            creature[i].inventory[player[creature[i].playerIndex].arm[kLeftFinger]].itemID = 0;
                                            
                                            player[creature[i].playerIndex].arm[kLeftFinger] = 0;
                                        }
                                        else
                                            creature[i].inventory[player[creature[i].playerIndex].arm[kLeftFinger]].itemCount = creature[i].inventory[player[creature[i].playerIndex].arm[kLeftFinger]].itemCount - ringdamage;
                                    }
                                    
                                    player[creature[i].playerIndex].sendStatsRefresh = true;
                                }
                    // Next stealth ring
                    if (player[creature[i].playerIndex].arm[kRightFinger] != 0 && creature[creature[i].playerIndex].inventory[player[creature[i].playerIndex].arm[kRightFinger]].itemID == kRingOfStealth)
                        if (pl_AuthorizedTo(i, kRegularPlayer) && player[creature[i].playerIndex].stealth)
                            if (creature[i].nextMoveTime > currentTime)
                                if (tb_Rnd(1, 20) <= 2)
                                {
                                    
                                    if (tb_Rnd(1, 10) <= 2)
                                    {
                                        ringdamage = 1;
                                        nw_SendToClientDropFromInventorySlot(i, kDamageItem, player[creature[i].playerIndex].arm[kRightFinger], ringdamage, 0);
                                        
                                        if (creature[i].inventory[player[creature[i].playerIndex].arm[kRightFinger]].itemCount <= ringdamage)
                                        {
                                            if (itemList[creature[i].inventory[player[creature[i].playerIndex].arm[kRightFinger]].itemID].desiredCount > 0)
                                                in_ItemDestroyed(creature[i].inventory[player[creature[i].playerIndex].arm[kRightFinger]].itemID, 1);
                                            
                                            creature[i].inventory[player[creature[i].playerIndex].arm[kRightFinger]].itemID = 0;
                                            
                                            player[creature[i].playerIndex].arm[kRightFinger] = 0;
                                        }
                                        else
                                            creature[i].inventory[player[creature[i].playerIndex].arm[kRightFinger]].itemCount = creature[i].inventory[player[creature[i].playerIndex].arm[kRightFinger]].itemCount - ringdamage;
                                    }
                                    
                                    player[creature[i].playerIndex].sendStatsRefresh = true;
                                }
                    
                    if (player[creature[i].playerIndex].arm[kLeftFinger] != 0 && creature[creature[i].playerIndex].inventory[player[creature[i].playerIndex].arm[kLeftFinger]].itemID == kRingOfStealth)
                        if (pl_AuthorizedTo(i, kRegularPlayer) && player[creature[i].playerIndex].stealth)
                            if (creature[i].nextMoveTime > currentTime)
                                if (tb_Rnd(1, 20) <= 2)
                                {
                                    
                                    if (tb_Rnd(1, 10) <= 2)
                                    {
                                        ringdamage = 1;
                                        nw_SendToClientDropFromInventorySlot(i, kDamageItem, player[creature[i].playerIndex].arm[kLeftFinger], ringdamage, 0);
                                        
                                        if (creature[i].inventory[player[creature[i].playerIndex].arm[kLeftFinger]].itemCount <= ringdamage)
                                        {
                                            if (itemList[creature[i].inventory[player[creature[i].playerIndex].arm[kLeftFinger]].itemID].desiredCount > 0)
                                                in_ItemDestroyed(creature[i].inventory[player[creature[i].playerIndex].arm[kLeftFinger]].itemID, 1);
                                            
                                            creature[i].inventory[player[creature[i].playerIndex].arm[kLeftFinger]].itemID = 0;
                                            
                                            player[creature[i].playerIndex].arm[kLeftFinger] = 0;
                                        }
                                        else
                                            creature[i].inventory[player[creature[i].playerIndex].arm[kLeftFinger]].itemCount = creature[i].inventory[player[creature[i].playerIndex].arm[kLeftFinger]].itemCount - ringdamage;
                                    }
                                    
                                    player[creature[i].playerIndex].sendStatsRefresh = true;
                                }
                    // Next stealth ring kDiscretionRing
                    if (player[creature[i].playerIndex].arm[kRightFinger] != 0 && creature[creature[i].playerIndex].inventory[player[creature[i].playerIndex].arm[kRightFinger]].itemID == kDiscretionRing)
                        if (pl_AuthorizedTo(i, kRegularPlayer) && player[creature[i].playerIndex].stealth)
                            if (creature[i].nextMoveTime > currentTime)
                                if (tb_Rnd(1, 20) <= 2)
                                {
                                    
                                    if (tb_Rnd(1, 10) <= 2)
                                    {
                                        ringdamage = 1;
                                        nw_SendToClientDropFromInventorySlot(i, kDamageItem, player[creature[i].playerIndex].arm[kRightFinger], ringdamage, 0);
                                        
                                        if (creature[i].inventory[player[creature[i].playerIndex].arm[kRightFinger]].itemCount <= ringdamage)
                                        {
                                            if (itemList[creature[i].inventory[player[creature[i].playerIndex].arm[kRightFinger]].itemID].desiredCount > 0)
                                                in_ItemDestroyed(creature[i].inventory[player[creature[i].playerIndex].arm[kRightFinger]].itemID, 1);
                                            
                                            creature[i].inventory[player[creature[i].playerIndex].arm[kRightFinger]].itemID = 0;
                                            
                                            player[creature[i].playerIndex].arm[kRightFinger] = 0;
                                        }
                                        else
                                            creature[i].inventory[player[creature[i].playerIndex].arm[kRightFinger]].itemCount = creature[i].inventory[player[creature[i].playerIndex].arm[kRightFinger]].itemCount - ringdamage;
                                    }
                                    
                                    player[creature[i].playerIndex].sendStatsRefresh = true;
                                }
                    
                    if (player[creature[i].playerIndex].arm[kLeftFinger] != 0 && creature[creature[i].playerIndex].inventory[player[creature[i].playerIndex].arm[kLeftFinger]].itemID == kDiscretionRing)
                        if (pl_AuthorizedTo(i, kRegularPlayer) && player[creature[i].playerIndex].stealth)
                            if (creature[i].nextMoveTime > currentTime)
                                if (tb_Rnd(1, 20) <= 2)
                                {
                                    
                                    if (tb_Rnd(1, 10) <= 2)
                                    {
                                        ringdamage = 1;
                                        nw_SendToClientDropFromInventorySlot(i, kDamageItem, player[creature[i].playerIndex].arm[kLeftFinger], ringdamage, 0);
                                        
                                        if (creature[i].inventory[player[creature[i].playerIndex].arm[kLeftFinger]].itemCount <= ringdamage)
                                        {
                                            if (itemList[creature[i].inventory[player[creature[i].playerIndex].arm[kLeftFinger]].itemID].desiredCount > 0)
                                                in_ItemDestroyed(creature[i].inventory[player[creature[i].playerIndex].arm[kLeftFinger]].itemID, 1);
                                            
                                            creature[i].inventory[player[creature[i].playerIndex].arm[kLeftFinger]].itemID = 0;
                                            
                                            player[creature[i].playerIndex].arm[kLeftFinger] = 0;
                                        }
                                        else
                                            creature[i].inventory[player[creature[i].playerIndex].arm[kLeftFinger]].itemCount = creature[i].inventory[player[creature[i].playerIndex].arm[kLeftFinger]].itemCount - ringdamage;
                                    }
                                    
                                    player[creature[i].playerIndex].sendStatsRefresh = true;
                                }
                    
                    if (clericHoldingWeapon)
                    {
                        if ((creature[i].magicPoints > 0) && (tb_Rnd(1, 2) == 1))
                        {
                            creature[i].magicPoints--;
                            player[creature[i].playerIndex].sendStatsRefresh = true;
                        }
                    }
                    else if (creature[i].magicPoints < creature[i].intelligence)
                    {
                        // Meditation - full fighting moon
                        if (creature[i].magicPoints < creature[i].intelligence)
                        {
                            if (currentCycle == kFightingMoon)
                            {
                                magicPointsRegen = 0;
                                
                                if ((threequartermoon || quartermoon) && tb_Rnd(1, 10) <= sk_GetSkillLevel(player[creature[i].playerIndex].skill[kMeditation].level) && tb_Rnd(1, 4) == 4)
                                {
                                    // Quarter moon
                                    // Medi 1 -> 2.5% to gain 1 mp every .5 seconds, 2 if meditating
                                    // Medi 5 -> 12.5% to gain 1 mp every .5 seconds, 2 if meditating
                                    // Medi 10 -> 25% to gain 1 mp every .5 seconds, 2 if meditating
                                    magicPointsRegen = 1;
                                }
                                else if (halfmoon && tb_Rnd(1, 10) <= sk_GetSkillLevel(player[creature[i].playerIndex].skill[kMeditation].level) && tb_Rnd(1, 2) == 1)
                                {
                                    // Half moon
                                    // Medi 1 -> 5% to gain 1 mp every .5 seconds, 2 if meditating
                                    // Medi 5 -> 25% to gain 1 mp every .5 seconds, 2 if meditating
                                    // Medi 10+ -> 50% to gain 1 mp every .5 seconds, 2 if meditating
                                    magicPointsRegen = 1;
                                }
                                else if (fullMoon && tb_Rnd(1, 10) <= sk_GetSkillLevel(player[creature[i].playerIndex].skill[kMeditation].level))
                                {
                                    // Full moon
                                    // medi 1 -> 10% to gain 1 mp every .5 seconds, 2 if meditating
                                    // medi 5 -> 50% to gain 1 mp every .5 seconds, 2 if meditating
                                    // medi 10+ -> 100% to gain 1 mp every .5 seconds, 2 if meditating
                                    magicPointsRegen = 1;
                                }
                                
                                // Give magic points if necessary
                                if (magicPointsRegen > 0)
                                {
                                    // Extra mp if meditating
                                    if (player[creature[i].playerIndex].meditating)
                                    {
                                        magicPointsRegen++;
                                    }
                                    
                                    // Add magic points to the player
                                    creature[i].magicPoints += magicPointsRegen;
                                    
                                    // max magic points
                                    if (creature[i].magicPoints > creature[i].intelligence)
                                    {
                                        creature[i].magicPoints = creature[i].intelligence;
                                    }
                                    
                                    player[creature[i].playerIndex].sendStatsRefresh = true;
                                }
                            }
                        }
                        
                        // GM Mana Ring regeneration
                        if (creature[i].magicPoints < creature[i].intelligence)
                        {
                            if (in_ItemEquipedServer(creature[i].playerIndex, kManaRing))
                            {
                                creature[i].magicPoints += 2;
                                
                                if (player[creature[i].playerIndex].meditating)
                                {
                                    creature[i].magicPoints += 2;
                                }
                                
                                if (creature[i].magicPoints > creature[i].intelligence)
                                {
                                    creature[i].magicPoints = creature[i].intelligence;
                                }
                                
                                player[creature[i].playerIndex].sendStatsRefresh = true;
                            }
                        }
                        
                        // Godmode mana regeneration
                        if (creature[i].magicPoints < creature[i].intelligence)
                        {
                            if (creature[i].godMode)
                            {
                                creature[i].magicPoints += 10;
                                
                                if (creature[i].magicPoints > creature[i].intelligence)
                                {
                                    creature[i].magicPoints = creature[i].intelligence;
                                }
                                
                                player[creature[i].playerIndex].sendStatsRefresh = true;
                            }
                        }
                        
                        // Meditation - no fighting moon
                        magicPointsRegen = 0;
                        if (tb_Rnd(1, 19) <= sk_GetSkillLevel(player[creature[i].playerIndex].skill[kMeditation].level))
                        {
                            // medi 1 -> 5% chance every 0.5 seconds to gain 1mp, 2 if medi
                            // medi 5 -> 26% chance every 0.5 seconds to gain 1mp, 2 if medi
                            // medi 10 -> 52% chance every 0.5 seconds to gain 1mp, 2 if medi
                            // medi 15 -> 78% chance every 0.5 seconds to gain 1mp, 2 if medi
                            // medi 19 -> 100%
                            
                            magicPointsRegen = 1;
                            if (player[creature[i].playerIndex].meditating)
                            {
                                magicPointsRegen++;
                            }
                            
                            // Increment magic poitns
                            creature[i].magicPoints += magicPointsRegen;
                            
                            if (creature[i].magicPoints > creature[i].intelligence)
                            {
                                creature[i].magicPoints = creature[i].intelligence;
                            }
                            
                            player[creature[i].playerIndex].sendStatsRefresh = true;
                        }
                        
                        // Meditation ring effect
                        if (creature[i].magicPoints < creature[i].intelligence && magicPointsRegen > 0)
                        {
                            cr_RingOfMeditationEffect(i);
                        }
                    }
                    
                    // Wizards med
                    if (player[creature[i].playerIndex].characterClass == 6 || pl_AuthorizedTo(i, kIsAnyGM))
                        if ((creature[i].hitPoints < creature[i].strength))
                            if (player[creature[i].playerIndex].meditating)
                                if (tb_Rnd(1, 20) <= sk_GetSkillLevel(player[creature[i].playerIndex].skill[kMeditation].level))
                                    creature[i].hitPoints++;
                    
                    // ------- raise health points
                    if ((creature[i].hitPoints < creature[i].strength) && (tb_Rnd(1, 2) == 1) && (creature[i].poison == 0)) //
                    {
                        raiseChance = 10 - sk_GetSkillLevel(player[creature[i].playerIndex].skill[kHealing].level);
                        
                        if (raiseChance < 1)
                            raiseChance = 1;
                        
                        if (creature[i].attackTarget != 0)
                            raiseChance = 15;
                        
                        if (tb_Rnd(1, (raiseChance * 2)) == 1)
                        {
                            creature[i].hitPoints++;
                            
                            if (player[creature[i].playerIndex].healing)
                                creature[i].hitPoints++;
                            
                            if (creature[i].hitPoints > creature[i].strength)
                                creature[i].hitPoints = creature[i].strength;
                            
                            player[creature[i].playerIndex].sendStatsRefresh = true;
                        }
                    }
                    
                    if (creature[i].hitPoints < creature[i].strength && creature[i].godMode)
                    {
                        creature[i].hitPoints += 20;
                        
                        if (creature[i].hitPoints > creature[i].strength)
                            creature[i].hitPoints = creature[i].strength;
                        
                        player[creature[i].playerIndex].sendStatsRefresh = true;
                    }
                    
                    // ------- regeneration
                    if (creature[i].regeneratingTime != 0)
                    {
                        if (creature[i].regeneratingTime < currentTime)
                        {
                            creature[i].regeneratingTime = 0;
                            creature[i].regeneratingPower = 0;
                        }
                        else
                        {
                            if (creature[i].hitPoints < creature[i].strength)
                            {
                                for (j = 0; j < creature[i].regeneratingPower; j++)
                                    if (tb_Rnd(0, 10) < 1)
                                        if (creature[i].hitPoints < creature[i].strength)
                                            creature[i].hitPoints++;
                            }
                            else
                            {
                                creature[i].regeneratingTime = 0;
                                creature[i].regeneratingPower = 0;
                            }
                        }
                    }
                    
                    // ------- poison
                    if (creature[i].poison > 0)
                    {
                        if (in_ItemEquipedServer(creature[i].playerIndex, kPoisonRing))
                        {
                            creature[i].poison = 0;
                        }
                        else if (creature[i].playerIndex != 0)
                        {
                            if (player[creature[i].playerIndex].poisonImmunity == true)
                            {
                                creature[i].poison = 0;
                            }
                        }
                    }
                    
                    if (in_ItemEquipedServer(creature[i].playerIndex, kPoisonRing)) {
                        if (creature[i].poison > 6)
                            creature[i].poison = creature[i].poison - 6;
                        else
                            creature[i].poison = 0;
                    }
                    
                    // Poisoned
                    if ((creature[i].poison > 0) && (tb_Rnd(1, 4) == 1))
                    {
                        raiseChance = sk_GetSkillLevel(player[creature[i].playerIndex].skill[kHealing].level);
                        
                        if (tb_Rnd(1, raiseChance) == 1)
                        {
                            poison = tb_Rnd(1, creature[i].poison);
                            
                            if (creature[i].damageReduc < 1.0)
                                poison = tb_Round((float)poison * creature[i].damageReduc);
                            
                            if (poison >= creature[i].hitPoints)
                            {
                                cr_Dead(i);
                                continue;
                            }
                            else
                                creature[i].hitPoints = creature[i].hitPoints - poison;
                            
                            player[creature[i].playerIndex].sendStatsRefresh = true;
                        }
                        
                        if (tb_Rnd(1, 50) == 1) // poison dissipation rate
                            creature[i].poison--;
                    }
                    
                    // Festering
                    if (creature[i].fester > 0 && tb_Rnd(1, 4) == 1)
                    {
                        int pid = creature[i].playerIndex;
                        
                        // Chance to deal damage
                        raiseChance = sk_GetSkillLevel(player[creature[i].playerIndex].skill[kHealing].level);
                        if (tb_Rnd(1, raiseChance) == 1)
                        {
                            int fester = tb_Rnd(1, creature[i].fester);
                            
                            if (creature[i].damageReduc < 1.0)
                            {
                                fester = tb_Round((float)fester * creature[i].damageReduc);
                            }
                            
                            if (fester >= creature[i].hitPoints)
                            {
                                cr_Dead(i);
                                continue;
                            }
                            else
                            {
                                creature[i].hitPoints -= fester;
                            }
                            
                            player[creature[i].playerIndex].sendStatsRefresh = true;
                        }
                        
                        // First dissipation chance
                        if (tb_Rnd(1, 10) == 1)
                        {
                            creature[i].fester--;
                        }
                        
                        // Second dissipation chance when high health
                        if (tb_Rnd(1, 8) == 1 && creature[i].fester > 0 && creature[i].hitPoints >= creature[i].strength - 5)
                        {
                            creature[i].fester--;
                        }
                    }
                    
                    creature[i].nextStatTime = currentTime + 30;
                }
            }
            
            if (creature[i].activeFX) // gs ?
            {
                creature[i].activeFX = false;
                
                for (j = 0; j < kMaxCreatureEffects; j++)
                    if (creature[i].fx[j] != 0) {
                        if (currentTime > creature[i].fxKillTime[j])
                        {
                            serverFX[RC(creature[i].fx[j], kMaxFX)] = 0;
                            creature[i].fx[j] = 0;
                            creature[i].fxKillTime[j] = 0;
                            creature[i].fxTarget[j] = 0;
                            creature[i].fxTargetRow[j] = 0;
                            creature[i].fxTargetCol[j] = 0;
                        }
                        else
                            creature[i].activeFX = true;
                    }
            }
            
            if (creature[i].attackTarget != 0)
                if (currentTime > creature[i].nextAttackTime)
                {
#ifdef _FUNCTIONTRACEDEBUGGING
                    fi_WriteToErrorLog("cr_attack Entry");
#endif
                    
                    cr_Attack(i, creature[i].attackTarget);
                    
#ifdef _FUNCTIONTRACEDEBUGGING
                    fi_WriteToErrorLog("cr_attack Exit");
#endif
                }
            
            if ((currentTime > creature[i].nextStrikeTime) && (creature[i].numberOfStrikes > 0))
            {
                
                if (creature[i].strikePose == 1)
                {
                    creature[i].strikePose = 2;
                }
                else
                {
                    creature[i].strikePose = 1;
                    
                    if (player[creature[i].playerIndex].gatherType == kLumberjacking)
                    {
                        cr_AddSound(i, kWoodChop);
                        // creature[i].soundFX                  = kWoodChop;
                        // creature[i].soundFXTime          = currentTime;
                    }
                    else if (player[creature[i].playerIndex].gatherType == kMining)
                    {
                        cr_AddSound(i, kMineSnd);
                        // creature[i].soundFX                  = kMineSnd;
                        // creature[i].soundFXTime          = currentTime;
                    }
                    else if (player[creature[i].playerIndex].gatherType == 255)
                        if (itemList[player[creature[i].playerIndex].gatherRow].makeSkill == kBlacksmithing)
                        {
                            cr_AddSound(i, kBlacksmithySnd);
                            // creature[i].soundFX                  = kBlacksmithySnd;
                            // creature[i].soundFXTime          = currentTime;
                        }
                }
                
                creature[i].numberOfStrikes--;
                
                if (creature[i].numberOfStrikes == 0) // 0)
                {
                    creature[i].nextStrikeTime = 0;
                    creature[i].strikePose = 0;
                    
                    if (creature[i].finalStrikeSound != 0)
                    {
                        cr_AddSound(i, creature[i].finalStrikeSound);
                        // creature[i].soundFX                        = creature[i].finalStrikeSound;
                        // creature[i].soundFXTime                = currentTime;
                        creature[i].finalStrikeSound = 0;
                    }
                }
                else
                {
                    creature[i].nextStrikeTime = currentTime + 45;
                }
            }
        }
    
    currentCreatures = 0;
    
    /********************************************************************************
    * CREATURES !!!
    ********************************************************************************/
    for (i = 5000; i < kMaxCreatures; i++)
        if (creature[i].id != 0)
        {
            if (cr_SpeechExpired(currentTime, creature[i].talkTime))
            {
                creature[i].talkWhen = 0;
                creature[i].talkTime = 0;
                creature[i].talkID = 0;
                strcpy(creature[i].talk, "");
            }
            
            // gs questionable 2/26/03 //  nw_GetMessages();
            
            if (creature[i].home != 0) // if creature is out of home range and not in sight then clear it and spawn another
            {
                farFromHome = false;
                
                if (creature[i].row < spawnRegion[creature[i].home].theRegion.left - creature[i].range)
                    farFromHome = true;
                else if (creature[i].row > spawnRegion[creature[i].home].theRegion.right + creature[i].range)
                    farFromHome = true;
                else if (creature[i].col < spawnRegion[creature[i].home].theRegion.top - creature[i].range)
                    farFromHome = true;
                else if (creature[i].col > spawnRegion[creature[i].home].theRegion.bottom + creature[i].range)
                    farFromHome = true;
                
                if (farFromHome)
                    if (cr_NearPlayer(i) == false)
                    {
                        pl_BanishCreature(-1, i);
                        continue;
                    }
            }
            
            currentCreatures++;
            
            if (creature[i].dieTime != 0)
            {
                if (currentTime > creature[i].dieTime)
                    cr_Dead(i);
                
                continue;
            }
            
            if (creature[i].lifespan > 0)
            {
                if (currentTime > creature[i].lifespan)
                {
                    cr_Dead(i);
                    continue;
                }
                
                if (creature[i].attackTarget == 0)
                {
                    for (theRow = (creature[i].row - 3); theRow < (creature[i].row + 3); theRow++)
                        for (theCol = (creature[i].col - 3); theCol < (creature[i].col + 3); theCol++)
                            if (theCol > 0 && theCol < kMapHeight && theRow > 0 && theRow < kMapWidth)
                                if (creatureMap[theRow][theCol] != 0)
                                    if (creatureMap[theRow][theCol] != i)
                                        if (!((creature[creatureMap[theRow][theCol]].npcIndex != 0) || (creature[creatureMap[theRow][theCol]].id == kHuman)))
                                            if (creature[creatureMap[theRow][theCol]].master == 0)
                                                if (creature[creatureMap[theRow][theCol]].lifespan == 0)
                                                    creature[i].attackTarget = creatureMap[theRow][theCol];
                }
            }
            
            if (creature[i].calmUntil > 0)
                if (currentTime > creature[i].calmUntil)
                    creature[i].calmUntil = 0;
            
            if (currentTime > creature[i].nextStatTime) // Every .5 seconds
            {
                // ------- raise health points
                if (creature[i].hitPoints < creatureInfo[creature[i].id].maxHitPoints)
                    // if (tb_Rnd(1,5)==1)
                    if (tb_Rnd(1, 350) < creatureInfo[creature[i].id].maxHitPoints) // put in carbon 11/24
                    {
                        if (creature[i].attackTarget == 0)
                        {
                            creature[i].hitPoints++; //
                            
                            if (creature[i].hitPoints > creatureInfo[creature[i].id].maxHitPoints)
                                creature[i].hitPoints = creatureInfo[creature[i].id].maxHitPoints;
                            
                            if (creature[i].wounded)
                                if (creature[i].hitPoints * 1.35 > creatureInfo[creature[i].id].maxHitPoints)
                                {
                                    creature[i].wounded = false;
                                    creature[i].cornered = false;
                                }
                        }
                        else if (cr_DistanceBetween(i, creature[i].attackTarget) > creatureInfo[creature[i].id].attackRange) // 11/14
                        {
                            creature[i].hitPoints++; //
                            
                            if (creature[i].hitPoints > creatureInfo[creature[i].id].maxHitPoints)
                                creature[i].hitPoints = creatureInfo[creature[i].id].maxHitPoints;
                            
                            if (creature[i].wounded)
                                if (creature[i].hitPoints * 1.35 > creatureInfo[creature[i].id].maxHitPoints)
                                {
                                    creature[i].wounded = false;
                                    creature[i].cornered = false;
                                }
                        }
                    }
                
                // ------- regeneration
                if (creature[i].regeneratingTime != 0)
                {
                    if (creature[i].regeneratingTime < currentTime)
                    {
                        creature[i].regeneratingTime = 0;
                        creature[i].regeneratingPower = 0;
                    }
                    else
                    {
                        if (creature[i].hitPoints < creatureInfo[creature[i].id].maxHitPoints)
                        {
                            for (j = 0; j < creature[i].regeneratingPower; j++)
                                if (tb_Rnd(0, 10) < 1)
                                    if (creature[i].hitPoints < creatureInfo[creature[i].id].maxHitPoints)
                                        creature[i].hitPoints++;
                        }
                        else
                        {
                            creature[i].regeneratingTime = 0;
                            creature[i].regeneratingPower = 0;
                        }
                    }
                }
                
                // ------- poison
                if (creature[i].poison > 0)
                {
                    if (tb_Rnd(1, 4) == 1)
                    {
                        if (tb_Rnd(1, 2) == 1)
                        {
                            poison = tb_Rnd(1, creature[i].poison);
                            
                            if (creature[i].damageReduc < 1.0)
                                poison = tb_Round((float)poison * creature[i].damageReduc);
                            
                            if (poison >= creature[i].hitPoints)
                            {
                                cr_Dead(i);
                                continue;
                            }
                            else
                                creature[i].hitPoints = creature[i].hitPoints - poison;
                        }
                        
                        if (tb_Rnd(1, 10) == 1)
                            creature[i].poison--;
                    }
                }
                
                // ------- Festering
                if (creature[i].fester > 0)
                {
                    // 12.5% for festering to do anything
                    if (tb_Rnd(1, 8) == 1)
                    {
                        // Damage chance
                        int fester = tb_Rnd(1, creature[i].fester);
                        if (creature[i].damageReduc < 1.0)
                            fester = tb_Round((float)fester * creature[i].damageReduc);
                        
                        if (fester >= creature[i].hitPoints)
                        {
                            cr_Dead(i);
                            continue;
                        }
                        else
                        {
                            creature[i].hitPoints = creature[i].hitPoints - fester;
                        }
                        
                        // Remove chance
                        if (tb_Rnd(1, 10) == 1)
                        {
                            creature[i].fester--;
                        }
                    }
                }
                
                // ------- Successes
                cr_CleanCreatureSuccessesArray(i);
                
                creature[i].nextStatTime = currentTime + 30;
            }
            
            if (creature[i].soundFX != 0)
                if ((creature[i].soundFXTime + 200) < currentTime) // kill sound after 2 seconds
                {
                    creature[i].soundFX = 0;
                    creature[i].soundFXTime = 0;
                    creature[i].soundID = 0; // 11/11
                }
            
            // Ground effect damage
            if (ge_HandlePossibleGroundEffect(i, currentTime))
            {
                continue;
            }
            
            // FIRE FIELD DAMAGE
            if (fxMap[creature[i].row][creature[i].col] != 0)
            {
                if (serverFX[fxMap[creature[i].row][creature[i].col]] == kFireField) // standing in fire (will not hurt fire creatures, but hurt ice creatures more)
                {
                    if (creatureInfo[creature[i].id].fire == false && cr_ImmuneToFF(creature[i].id) == false)
                    {
                        if (tb_Rnd(1, 15) == 1)
                        {
                            creature[i].hitPoints--;
                            
                            if (creatureInfo[creature[i].id].frost)
                                creature[i].hitPoints--;
                        }
                        
                        if (creature[i].hitPoints <= 0)
                        {
                            cr_Dead(i);
                            continue;
                        }
                    }
                }
            }
            
            if (creature[i].activeFX)
            {
                creature[i].activeFX = false;
                
                for (j = 0; j < kMaxCreatureEffects; j++)
                    if (creature[i].fx[j] != 0) {
                        if (currentTime > creature[i].fxKillTime[j])
                        {
                            serverFX[RC(creature[i].fx[j], kMaxFX)] = 0;
                            creature[i].fx[j] = 0;
                            creature[i].fxKillTime[j] = 0;
                            creature[i].fxTarget[j] = 0;
                            creature[i].fxTargetRow[j] = 0;
                            creature[i].fxTargetCol[j] = 0;
                        }
                        else
                            creature[i].activeFX = true;
                    }
            }
            
            // When a creature has an active trigger, the active trigger
            // should be handled, and nothing below this should actually execute
            if (creature[i].currentTrigger != -1)
            {
                crt_HandleActiveTrigger(i, currentTime);
                continue;
            }
            
            // Handle paralyze
            if (creature[i].paralyzed != 0) // check for creature paralyzed
            {
                if (creature[i].paralyzed > currentTime)
                {
                    continue;
                }
                else
                    creature[i].paralyzed = 0;
            }
            
            // Verify if entangle has to be removed
            if (creature[i].entangled != 0)
            {
                if (creature[i].entangled <= currentTime)
                {
                    creature[i].entangled = 0;
                }
            }
            
            // Verify if silenced has to be removed
            if (creature[i].silenced != 0)
            {
                if (creature[i].silenced <= currentTime)
                {
                    creature[i].silenced = 0;
                }
            }
            
            if (creature[i].attackTarget != 0) // --- attacking something?
            {
                if (creature[creature[i].attackTarget].playerIndex != 0) //... used to make hiding harder
                {
                    dist = cr_DistanceBetween(i, creature[i].attackTarget);
                    
                    if (dist > 255)
                        dist = 255;
                    
                    if ((dist < creature[creature[i].attackTarget].beingAttacked) || (creature[creature[i].attackTarget].beingAttacked == 0))
                        creature[creature[i].attackTarget].beingAttacked = dist;
                }
            }
            
            if ((currentTime > creature[i].nextMoveTime) || ((currentTime > creature[i].nextStrikeTime) && (creature[i].numberOfStrikes > 0)))
            {
                forceMove = false;
                inCombat = false;
                modifier = 0;
                
                if (creature[i].strengthTime != 0)
                    if (currentTime > creature[i].strengthTime)
                    {
                        creature[i].strengthTime = 0;
                        creature[i].strengthOffset = 0;
                    }
                
                if (creature[i].intelligenceTime != 0)
                    if (currentTime > creature[i].intelligenceTime)
                    {
                        creature[i].intelligenceTime = 0;
                        creature[i].intelligenceOffset = 0;
                    }
                
                if (creature[i].dexterityTime != 0)
                    if (currentTime > creature[i].dexterityTime)
                    {
                        creature[i].dexterityTime = 0;
                        creature[i].dexterityOffset = 0;
                    }
                
                if ((currentTime > creature[i].nextStrikeTime) && (creature[i].numberOfStrikes > 0))
                {
                    forceMove = true;
                    
                    if (creature[i].strikePose == 1)
                    {
                        creature[i].strikePose = 2;
                        modifier = 10;
                    }
                    else
                    {
                        creature[i].strikePose = 1;
                        
                        if (creature[i].facing > 9)
                            creature[i].facing = creature[i].facing - 10;
                    }
                    
                    creature[i].numberOfStrikes--;
                    
                    if ((creature[i].numberOfStrikes == 1) && (creature[i].finalStrikeSound == kBluntAttackSnd)) // 0)
                    {
                        if (creature[i].finalStrikeSound != 0)
                        {
                            cr_AddSound(i, creature[i].finalStrikeSound);
                            // creature[i].soundFX                        = creature[i].finalStrikeSound;
                            // creature[i].soundFXTime                = currentTime;
                            creature[i].finalStrikeSound = 0;
                        }
                    }
                    
                    if (creature[i].numberOfStrikes == 0)
                    {
                        creature[i].nextStrikeTime = 0;
                        creature[i].strikePose = 0;
                        
                        if ((creature[i].finalStrikeSound != 0) && (creature[i].finalStrikeSound != kBluntAttackSnd))
                        {
                            cr_AddSound(i, creature[i].finalStrikeSound);
                            // creature[i].soundFX                        = creature[i].finalStrikeSound;
                            // creature[i].soundFXTime                = currentTime;
                            creature[i].finalStrikeSound = 0;
                        }
                    }
                    else
                    {
                        creature[i].nextStrikeTime = currentTime + 45;
                    }
                }
                
                //-------------------------------------------------------------------------------------------
                
                tracking = false;
                
                attacking = false;
                
                running = false;
                
                followingMaster = false;
                
                spellcasterFlying = false;
                
                creature[i].nextTrackRow = 0;
                
                creature[i].nextTrackCol = 0;
                
                //--------- pet s--------
                if (creature[i].master != 0) // tamed
                {
                    
                    firstRow = creature[i].row - 3;
                    lastRow = creature[i].row + 3;
                    firstCol = creature[i].col - 3;
                    lastCol = creature[i].col + 3;
                    
                    if (firstRow < 0)
                        firstRow = 1;
                    
                    if (lastRow >= kMapWidth)
                        lastRow = kMapWidth - 1;
                    
                    if (firstCol < 0)
                        firstCol = 1;
                    
                    if (lastCol >= kMapHeight)
                        lastCol = kMapHeight - 1;
                    
                    if (creature[i].npcIndex == 0)
                    {
                        for (scanRow = firstRow; scanRow < lastRow; scanRow++)
                            for (scanCol = firstCol; scanCol < lastCol; scanCol++)
                                if (creatureMap[scanRow][scanCol] != 0)
                                    if (creature[creatureMap[scanRow][scanCol]].alignment == kEvil)
                                        if (creature[creatureMap[scanRow][scanCol]].master == 0)
                                            if (creature[creatureMap[scanRow][scanCol]].lifespan == 0)
                                                if (creature[creatureMap[scanRow][scanCol]].calmUntil == 0)
                                                    if (creature[creatureMap[scanRow][scanCol]].attackTarget == 0)
                                                        if (creature[creatureMap[scanRow][scanCol]].possibleTarget == 0)
                                                            if (tb_Rnd(1, 7) == 1)
                                                                if (pl_AuthorizedTo(creature[i].master, kRegularPlayer))
                                                                    creature[creatureMap[scanRow][scanCol]].possibleTarget = i;
                    }
                    
                    if (creature[i].command == kStay)
                    {
                        continue;
                    }
                    
                    if (creature[i].command == kMove)
                    {
                        if (cr_DistanceBetween(creature[i].master, i) > 9)
                            creature[i].command = kHeel;
                        
                        cr_GetSpotFarthestAway(i, creature[i].master, &fleeRow, &fleeCol);
                        
                        if (!((fleeRow == 0) && (fleeCol == 0)))
                            if (cr_BuildPathTo(i, fleeRow, fleeCol, &stepRow, &stepCol))
                            {
                                if ((stepRow == 0) && (stepCol == 0))
                                {
                                    tracking = true;
                                    running = false;
                                }
                                else
                                {
                                    creature[i].nextTrackRow = stepRow;
                                    creature[i].nextTrackCol = stepCol;
                                    tracking = true;
                                    running = true;
                                }
                            }
                    }
                    
                    followMaster = false;
                    
                    if (creature[i].command == kHeel)
                        followMaster = true;
                    
                    if ((creature[i].command == kGuard) && (creature[i].attackTarget == 0) && (creature[i].possibleTarget == 0))
                        followMaster = true;
                    
                    if ((creature[i].command == kAttack) && (creature[i].attackTarget == 0) && (creature[i].possibleTarget == 0))
                        followMaster = true;
                    
                    if (followMaster)
                    {
                        if (cr_DistanceBetween(creature[i].master, i) < 4)
                            continue;
                        
                        pl_GetPetPosition(creature[i].master, i, &petRow, &petCol);
                        
                        if ((petRow == 0) && (petCol == 0))
                        {
                            followingMaster = true;
                            tracking = false;
                            running = false;
                        }
                        else
                        {
                            cr_BuildPathTo(i, petRow, petCol, &stepRow, &stepCol);
                            creature[i].nextTrackRow = stepRow;
                            creature[i].nextTrackCol = stepCol;
                            followingMaster = true;
                            tracking = true;
                        }
                    }
                    
                    // if ((creature[i].command==kGuard) && (creature[i].attackTarget==0) && (creature[i].possibleTarget==0))
                    // {
                    // if (cr_DistanceBetween(creature[i].master, i)<5)
                    // continue;
                    // pl_GetPetPosition(creature[i].master,i,&creature[i].nextTrackRow,&creature[i].nextTrackCol);
                    // followingMaster=true;
                    // tracking=true;
                    // }
                }
                
                if (followingMaster == false)
                {
                    if (creature[i].attackTarget != 0) // already attacking something
                    {
                        if (cr_LowMorale(i))
                        {
                            creature[i].wounded = true;
                            cr_GetSpotFarthestAway(i, creature[i].attackTarget, &fleeRow, &fleeCol);
                            
                            if (!((fleeRow == 0) && (fleeCol == 0)))
                            {
                                if (cr_BuildPathTo(i, fleeRow, fleeCol, &stepRow, &stepCol)) // if can get to target
                                {
                                    if ((stepRow == 0) && (stepCol == 0))
                                    {
                                        tracking = false;
                                        running = false;
                                    }
                                    else
                                    {
                                        creature[i].nextTrackRow = stepRow;
                                        creature[i].nextTrackCol = stepCol;
                                        tracking = true;
                                        running = true;
                                        tx_CreatureTalkText(i, creature[i].attackTarget, kRetreatingTalk);
                                    }
                                }
                            }
                            else
                                creature[i].cornered = true;
                            
                            if (cr_DistanceBetween(i, creature[i].attackTarget) > 8)
                            {
                                creature[i].attackTarget = 0;
                                creature[i].possibleTarget = 0;
                                creature[i].nextStrikeTime = 0;
                                creature[i].numberOfStrikes = 0;
                                creature[i].trackRow = 0;
                                creature[i].trackCol = 0;
                                creature[i].tracking = false;
                                creature[i].cornered = false;
                            }
                        }
                        
                        // Spellcasters try to stay away from attacker
                        if (creatureInfo[creature[i].id].attackType == 2 && creatureInfo[creature[i].id].mobile)
                        {
                            cr_GetSpotFarthestAway(i, creature[i].attackTarget, &fleeRow, &fleeCol);
                            
                            if (!((fleeRow == 0) && (fleeCol == 0)))
                            {
                                if (cr_BuildPathTo(i, fleeRow, fleeCol, &stepRow, &stepCol))
                                {
                                    if ((stepRow != 0) || (stepCol != 0))
                                        if (!cr_ViewBlocked(stepRow, stepCol, creature[creature[i].attackTarget].row, creature[creature[i].attackTarget].col))
                                        {
                                            
                                            creature[i].nextTrackRow = stepRow;
                                            creature[i].nextTrackCol = stepCol;
                                            spellcasterFlying = true;
                                            tracking = true;
                                        }
                                }
                            }
                        }
                        
                        // Ranged try to stay away from attacker - Ariki
                        if (creatureInfo[creature[i].id].keepDistance == 1 && creatureInfo[creature[i].id].mobile)
                        {
                            cr_GetSpotFarthestAway(i, creature[i].attackTarget, &fleeRow, &fleeCol);
                            
                            if (!((fleeRow == 0) && (fleeCol == 0)))
                            {
                                if (cr_BuildPathTo(i, fleeRow, fleeCol, &stepRow, &stepCol))
                                {
                                    if ((stepRow != 0) || (stepCol != 0))
                                        if (!cr_ViewBlocked(stepRow, stepCol, creature[creature[i].attackTarget].row, creature[creature[i].attackTarget].col))
                                        {
                                            
                                            creature[i].nextTrackRow = stepRow;
                                            creature[i].nextTrackCol = stepCol;
                                            spellcasterFlying = true;
                                            tracking = true;
                                        }
                                }
                            }
                        }
                        
                        if (running == false)
                            if (cr_AttackRange(i) >= cr_DistanceBetween(i, creature[i].attackTarget)) // if in attack range
                                if (cr_ViewBlocked(creature[i].row, creature[i].col, creature[creature[i].attackTarget].row, creature[creature[i].attackTarget].col) == false)
                                {
                                    cr_Attack(i, creature[i].attackTarget); // attack creature
                                    
                                    if (!spellcasterFlying)
                                        tracking = false;
                                    
                                    attacking = true;
                                    
                                    if (creature[creature[i].attackTarget].playerIndex != 0) // human retailiate - disabled
                                    {
                                        // if (creature[creature[i].attackTarget].attackTarget==0)
                                        // creature[creature[i].attackTarget].attackTarget=i;
                                    }
                                    else // monster retailiate
                                    {
                                        if (creature[creature[i].attackTarget].attackTarget == 0)
                                            if (creature[creature[i].attackTarget].possibleTarget == 0)
                                                creature[creature[i].attackTarget].possibleTarget = i;
                                    }
                                }
                    }
                    
                    if (running == false) {
                        // if (tracking==true)
                        if (creature[i].attackTarget == 0) // no target yet
                        {
                            if (creature[i].possibleTarget == 0)                                                                                                                                               // serpents and wolves will kill sheep
                                if ((creature[i].id == kSeaSerpent) || (creature[i].id == kGreyWolf) || (creature[i].id == kBlackWolf) || (creature[i].id == kBrownWolf) || (creature[i].id == kPhaseSerpent)) // Dave add PS
                                {
                                    firstRow = creature[i].row - creatureInfo[creature[i].id].attackRange;
                                    lastRow = creature[i].row + creatureInfo[creature[i].id].attackRange;
                                    firstCol = creature[i].col - creatureInfo[creature[i].id].attackRange;
                                    lastCol = creature[i].col + creatureInfo[creature[i].id].attackRange;
                                    
                                    if (firstRow < 0)
                                        firstRow = 1;
                                    
                                    if (lastRow >= kMapWidth)
                                        lastRow = kMapWidth - 1;
                                    
                                    if (firstCol < 0)
                                        firstCol = 1;
                                    
                                    if (lastCol >= kMapHeight)
                                        lastCol = kMapHeight - 1;
                                    
                                    for (scanRow = firstRow; scanRow < lastRow; scanRow++)
                                        for (scanCol = firstCol; scanCol < lastCol; scanCol++)
                                            if (creatureMap[scanRow][scanCol] != 0)
                                                if (creature[creatureMap[scanRow][scanCol]].id == kSheep)
                                                    if (creature[creatureMap[scanRow][scanCol]].master == 0)
                                                    {
                                                        creature[i].attackTarget = creatureMap[scanRow][scanCol];
                                                        break;
                                                    }
                                }
                            
                            if (creature[i].possibleTarget != 0) // if there is a possible target
                            {
                                if (creature[creature[i].possibleTarget].playerIndex != 0)
                                    if (player[creature[creature[i].possibleTarget].playerIndex].currentlyAttacking >= player[creature[creature[i].possibleTarget].playerIndex].maxAttackers)
                                        creature[i].possibleTarget = 0;
                                
                                if (cr_AttackRange(i) >= cr_DistanceBetween(i, creature[i].possibleTarget)) // if in attack range
                                    if (cr_ViewBlocked(creature[i].row, creature[i].col, creature[creature[i].possibleTarget].row, creature[creature[i].possibleTarget].col) == false)
                                    {
                                        creature[i].attackTarget = creature[i].possibleTarget; // set target
                                        creature[i].possibleTarget = 0;
                                        creature[i].nextTrackRow = 0;
                                        creature[i].nextTrackCol = 0;
                                        tracking = true;
                                        cr_CheckForGuardingPets(creature[i].attackTarget, i);
                                    }
                                
                                if (creature[i].attackTarget == 0)
                                {
                                    if (cr_BuildAttackPath(i, creature[i].possibleTarget, &stepRow, &stepCol)) // if can get to target
                                    {
                                        creature[i].attackTarget = creature[i].possibleTarget; // set target
                                        creature[i].possibleTarget = 0;
                                        creature[i].nextTrackRow = stepRow;
                                        creature[i].nextTrackCol = stepCol;
                                        tracking = true;
                                        cr_CheckForGuardingPets(creature[i].attackTarget, i);
                                    }
                                    else
                                    {
                                        creature[i].attackTarget = 0; // can't get to possible target, break off attack
                                        creature[i].possibleTarget = 0;
                                        tracking = false;
                                        attacking = false;
                                    }
                                }
                            }
                        }
                        else // already have target
                        {
                            if (creature[creature[i].attackTarget].playerIndex != 0 && player[creature[creature[i].attackTarget].playerIndex].dead) // target died, stop chasing
                            {
                                creature[i].attackTarget = 0;
                                creature[i].possibleTarget = 0;
                                tracking = false;
                            }
                            
                            if ((cr_AttackRange(i) >= cr_DistanceBetween(i, creature[i].attackTarget)) && (cr_ViewBlocked(creature[i].row, creature[i].col, creature[creature[i].attackTarget].row, creature[creature[i].attackTarget].col) == false))
                            {
                                if (!spellcasterFlying)
                                {
                                    creature[i].nextTrackRow = 0;
                                    creature[i].nextTrackCol = 0;
                                }
                                
                                tracking = true;
                            }
                            else if (cr_BuildAttackPath(i, creature[i].attackTarget, &stepRow, &stepCol)) // if possible, move toward target
                            {
                                creature[i].nextTrackRow = stepRow;
                                creature[i].nextTrackCol = stepCol;
                                tracking = true;
                                tx_CreatureTalkText(i, creature[i].attackTarget, kChasingTalk);
                                
                                // When a monster is a potential spell caster
                                // even when moving, they already have a chance to attack or not
                                /// The first to check is if the time is right and if their spell cast chance is bigger then 0 (this defines if the monster is a spellcaster)
                                if (creatureInfo[creature[i].id].attackType != 1 && currentTime >= creature[i].nextMagicAttackTime)
                                {
                                    // The monster also has to be in range to be able to attack
                                    if (cr_DistanceBetween(i, creature[i].attackTarget) <= 7
                                        // The view must not be blocked
                                        && !cr_ViewBlocked(creature[i].row, creature[i].col, creature[creature[i].attackTarget].row, creature[creature[i].attackTarget].col))
                                    {
                                        // Before executing a magic attack
                                        // We should verify the creature for any health triggers that can happen
                                        // In this scenarioe, the creature has a target,
                                        // So it should be possible.
                                        if (crt_HandleTriggers(i, currentTime))
                                        {
                                            continue;
                                        }
                                        
                                        // Execute a magic attack
                                        cr_MagicAttack(currentTime, i, creature[i].attackTarget);
                                    }
                                }
                            }
                            else // can't get to target, break off attack
                            {
                                creature[i].attackTarget = 0;
                                creature[i].possibleTarget = 0;
                                tracking = false;
                                attacking = false;
                            }
                        }
                    }
                }
                
                rowDir = 0;
                colDir = 0;
                
                row = (int)(creature[i].row);
                col = (int)(creature[i].col);
                
                // Verify if entangled
                if (creature[i].entangled != 0)
                {
                    if (creature[i].entangled > currentTime)
                    {
                        return;
                    }
                    else
                    {
                        creature[i].entangled = 0;
                    }
                }
                
                // if ((creature[i].attackTarget==0) && (creature[i].pathPtr>0))
                // {
                /*
                 for (j=0;j<creature[i].pathPtr;j++)
                 {
                 rowDir=fabs(creature[i].pathRow[j]-creature[i].row);
                 colDir=fabs(creature[i].pathCol[j]-creature[i].col);
                 if ((rowDir<=1) && (colDir<=1))
                 {
                 creature[i].pathPtr=j;
                 break;
                 }
                 }
                 rowDir=creature[i].pathRow[creature[i].pathPtr]-creature[i].row;
                 colDir=creature[i].pathCol[creature[i].pathPtr]-creature[i].col;
                 if (creature[i].pathPtr>0)
                 creature[i].pathPtr--;
                 */
                // }
                // else
                
                if (tracking)
                {
                    cr_GetTrackingMove(i, &rowDir, &colDir); // get tracking direction
                    
                    if ((fabs(rowDir) > 1) || (fabs(colDir) > 1))
                    {
                        rowDir = 0;
                        colDir = 0;
                    }
                    
                    if (spellcasterFlying)
                        if (cr_AttackRange(i) == cr_DistanceBetween(i, creature[i].attackTarget))
                        {
                            rowDir = 0;
                            colDir = 0;
                        }
                }
                else
                {
                    if (creature[i].npcIndex != 0) //------- NPC Human ... 25% chance of moving
                    {
                        if (npc[creature[i].npcIndex].forceMove == false && tb_Rnd(1, 4) > 1)
                            continue;
                        
                        //------------ default random move ------------
                        rowDir = tb_Rnd(0, 2) - 1;
                        
                        colDir = tb_Rnd(0, 2) - 1;
                        
                        if (tb_Rnd(0, 10) > 6)
                        {
                            rowDir = 0;
                            colDir = 0;
                        }
                        
                        //---------------------------------------------
                        if (rowDir != 0 || colDir != 0)
                        {
                            if (npc[creature[i].npcIndex].range > 0 && creature[i].master == 0) // npc out of range
                            {
                                if (fabs((creature[i].row + rowDir) - npc[creature[i].npcIndex].startRow) > npc[creature[i].npcIndex].range)
                                    rowDir = 0;
                                
                                if (fabs((creature[i].col + colDir) - npc[creature[i].npcIndex].startCol) > npc[creature[i].npcIndex].range)
                                    colDir = 0;
                                
                                if (npc[creature[i].npcIndex].spawned == false && cr_DistanceFrom(i, npc[creature[i].npcIndex].startRow, npc[creature[i].npcIndex].startCol) > npc[creature[i].npcIndex].range) // Out of range, come back home
                                {
                                    if (np_IsRegularNPC(i) || npc[creature[i].npcIndex].type == kNPCGuard)
                                        cr_CreatureMoveTo(i, npc[creature[i].npcIndex].startRow, npc[creature[i].npcIndex].startCol);
                                    else
                                    {
                                        npc[creature[i].npcIndex].startRow = creature[i].row;
                                        npc[creature[i].npcIndex].startCol = creature[i].col;
                                    }
                                }
                            }
                        }
                    }
                    
                    //-------------------------------------------------------------------------------------------
                    else if (creature[i].id == kSeaTurtle) //------- sea turtle
                    {
                        if (tb_Rnd(1, 25) != 1)
                        {
                            if (tb_Rnd(1, 15) == 1)
                            {
                                rowDir = 0;
                                colDir = 0;
                                modifier = 10;
                                
                                if (creature[i].facing < 8)
                                    forceMove = true;
                            }
                            else
                            {
                                modifier = 0;
                                
                                if (creature[i].facing == 0)
                                {
                                    rowDir = -1;
                                    colDir = -1;
                                }
                                
                                if (creature[i].facing == 1)
                                {
                                    rowDir = -1;
                                    colDir = 0;
                                }
                                
                                if (creature[i].facing == 2)
                                {
                                    rowDir = -1;
                                    colDir = 1;
                                }
                                
                                if (creature[i].facing == 3)
                                {
                                    rowDir = 0;
                                    colDir = 1;
                                }
                                
                                if (creature[i].facing == 4)
                                {
                                    rowDir = 1;
                                    colDir = 1;
                                }
                                
                                if (creature[i].facing == 5)
                                {
                                    rowDir = 1;
                                    colDir = 0;
                                }
                                
                                if (creature[i].facing == 6)
                                {
                                    rowDir = 1;
                                    colDir = -1;
                                }
                                
                                if (creature[i].facing == 7)
                                {
                                    rowDir = 0;
                                    colDir = -1;
                                }
                            }
                        }
                        else
                        {
                            modifier = 10;
                            rowDir = tb_Rnd(0, 2) - 1;
                            colDir = tb_Rnd(0, 2) - 1;
                        }
                    }
                    else //------------ default random move ------------
                    {
                        {
                            j = tb_Rnd(0, 10);
                            
                            // if ((creature[i].hitPoints*2)<creatureInfo[creature[i].id].maxHitPoints)
                            // j=4;
                            
                            if (j < 3)
                            {
                                switch (creature[i].facing)
                                {
                                    case 0:
                                    {
                                        rowDir = -1;
                                        colDir = -1;
                                        break;
                                    }
                                        
                                    case 1:
                                    {
                                        rowDir = -1;
                                        colDir = 0;
                                        break;
                                    }
                                        
                                    case 2:
                                    {
                                        rowDir = -1;
                                        colDir = 1;
                                        break;
                                    }
                                        
                                    case 3:
                                    {
                                        rowDir = 0;
                                        colDir = 1;
                                        break;
                                    }
                                        
                                    case 4:
                                    {
                                        rowDir = 1;
                                        colDir = 1;
                                        break;
                                    }
                                        
                                    case 5:
                                    {
                                        rowDir = 1;
                                        colDir = 0;
                                        break;
                                    }
                                        
                                    case 6:
                                    {
                                        rowDir = 1;
                                        colDir = -1;
                                        break;
                                    }
                                        
                                    case 7:
                                    {
                                        rowDir = 0;
                                        colDir = -1;
                                        break;
                                    }
                                        
                                    default:
                                        break;
                                }
                            }
                            else if (j < 7)
                            {
                                rowDir = tb_Rnd(0, 2) - 1;
                                colDir = tb_Rnd(0, 2) - 1;
                                // if (cr_AdjacentSpotHasHuman(creature[i].row+rowDir,creature[i].col+colDir))
                                // {
                                // rowDir=0;
                                // colDir=0;
                                // }
                            }
                            else
                            {
                                rowDir = 0;
                                colDir = 0;
                            }
                        }
                    }
                    
                    if (creature[i].master == 0)
                        if (creature[i].attackTarget == 0)
                            if (creature[i].range > 0)
                            {
                                outOfRange = false;
                                rowDist = fabs(creature[i].row + rowDir - creature[i].startRow);
                                colDist = fabs(creature[i].col + colDir - creature[i].startCol);
                                
                                if (rowDist > colDist)
                                    dist = rowDist;
                                else
                                    dist = colDist;
                                
                                if (dist > creature[i].range)
                                {
                                    outOfRange = true;
                                    rowDist2 = fabs(creature[i].row - creature[i].startRow);
                                    colDist2 = fabs(creature[i].col - creature[i].startCol);
                                    
                                    if (rowDist2 > colDist2)
                                        dist2 = rowDist2;
                                    else
                                        dist2 = colDist2;
                                    
                                    if (dist < dist2)
                                        outOfRange = false;
                                }
                                
                                if (outOfRange)
                                {
                                    rowDir = 0;
                                    colDir = 0;
                                    
                                    if (dist2 > creature[i].range)
                                    {
                                        creature[i].startRow = creature[i].row;
                                        creature[i].startCol = creature[i].col;
                                    }
                                    
                                    // if (cr_BuildPathTo(i,creature[i].startRow,creature[i].startCol, &stepRow, &stepCol)) // if can get to target
                                    // {
                                    // creature[i].nextTrackRow    = stepRow;
                                    // creature[i].nextTrackCol    = stepCol;
                                    // tracking=true;
                                    // }
                                }
                            }
                }
                
                //-------------------------------------------------------------------------------------------
                
                if (creature[i].disorientation != 0) // check for creature disorientated
                {
                    if (creature[i].disorientation <= currentTime)
                        creature[i].disorientation = 0;
                    else
                    {
                        rowDir = tb_Rnd(0, 2) - 1;
                        colDir = tb_Rnd(0, 2) - 1;
                    }
                }
                
                if (creature[i].npcIndex != 0 && np_IsRegularNPC(i)) // Only regular NPCs will stop if a player is around
                    if (cr_AdjacentSpotHasHuman(creature[i].row, creature[i].col)) {
                        if (npc[creature[i].npcIndex].forceMove == false)
                        {
                            rowDir = 0;
                            colDir = 0;
                        }
                        else
                            npc[creature[i].npcIndex].forceMove = false;
                    }
                
                if (creatureInfo[creature[i].id].mobile == false || attacking)
                {
                    if (!spellcasterFlying)
                    {
                        rowDir = 0;
                        colDir = 0;
                    }
                    else
                    {
                        row = (int)(creature[i].row + rowDir);
                        col = (int)(creature[i].col + colDir);
                        
                        if (row < 0)
                        {
                            row = 0;
                            rowDir = 0;
                        }
                        else if (row >= kMapWidth)
                        {
                            row = kMapWidth - 1;
                            rowDir = 0;
                        }
                        
                        if (col < 0)
                        {
                            col = 0;
                            colDir = 0;
                        }
                        else if (col >= kMapHeight)
                        {
                            col = kMapHeight - 1;
                            colDir = 0;
                        }
                    }
                    
                    if (creatureInfo[creature[i].id].mobile)
                        if (fxMap[creature[i].row][creature[i].col] != 0)
                            if ((unsigned int)fxMap[creature[i].row][creature[i].col] < kMaxFX)
                            {
                                if (serverFX[fxMap[creature[i].row][creature[i].col]] == kFireField) // standing in fire (don't run if immune)
                                {
                                    if (creatureInfo[creature[i].id].fire == false && cr_ImmuneToFF(creature[i].id) == false)
                                    {
                                        rowDir = tb_Rnd(0, 2) - 1;
                                        colDir = tb_Rnd(0, 2) - 1;
                                        doMove = true;
                                        row = (int)(creature[i].row + rowDir);
                                        col = (int)(creature[i].col + colDir);
                                        
                                        if (row < 0)
                                        {
                                            row = 0;
                                            rowDir = 0;
                                        }
                                        else if (row >= kMapWidth)
                                        {
                                            row = kMapWidth - 1;
                                            rowDir = 0;
                                        }
                                        
                                        if (col < 0)
                                        {
                                            col = 0;
                                            colDir = 0;
                                        }
                                        else if (col >= kMapHeight)
                                        {
                                            col = kMapHeight - 1;
                                            colDir = 0;
                                        }
                                    }
                                }
                            }
                }
                else
                {
                    row = (int)(creature[i].row + rowDir);
                    col = (int)(creature[i].col + colDir);
                    
                    if (row < 0)
                    {
                        row = 0;
                        rowDir = 0;
                    }
                    else if (row >= kMapWidth)
                    {
                        row = kMapWidth - 1;
                        rowDir = 0;
                    }
                    
                    if (col < 0)
                    {
                        col = 0;
                        colDir = 0;
                    }
                    else if (col >= kMapHeight)
                    {
                        col = kMapHeight - 1;
                        colDir = 0;
                    }
                }
                
                //-------------------------------------------------------------------------------------------
                
                if (creatureInfo[creature[i].id].domain == kLand)
                {
                    if ((creatureMap[row][col] == 0) && (canWalkOn[map[row][col]]))
                        doMove = true;
                    else
                    {
                        doMove = false;
                        row = (int)(creature[i].row);
                        col = (int)(creature[i].col);
                    }
                    
                    if (containerMap[row][col] != 0)
                        if (gmProp[containerID[containerMap[row][col]]])
                        {
                            doMove = false;
                            row = (int)(creature[i].row);
                            col = (int)(creature[i].col);
                        }
                }
                else if (creatureInfo[creature[i].id].domain == kAir)
                {
                    if ((creatureMap[row][col] == 0) && (canFlyOver[map[row][col]]))
                        doMove = true;
                    else
                    {
                        doMove = false;
                        row = (int)(creature[i].row);
                        col = (int)(creature[i].col);
                    }
                    
                    if (containerMap[row][col] != 0)
                        if (gmProp[containerID[containerMap[row][col]]])
                        {
                            doMove = false;
                            row = (int)(creature[i].row);
                            col = (int)(creature[i].col);
                        }
                }
                else if (creatureInfo[creature[i].id].domain == kWater)
                {
                    if ((creatureMap[row][col] == 0) && (canSwimIn[map[row][col]]))
                        doMove = true;
                    else
                    {
                        doMove = false;
                        row = (int)(creature[i].row);
                        col = (int)(creature[i].col);
                    }
                    
                    if (containerMap[row][col] != 0)
                        if (gmProp[containerID[containerMap[row][col]]])
                        {
                            doMove = false;
                            row = (int)(creature[i].row);
                            col = (int)(creature[i].col);
                        }
                }
                else if (creatureInfo[creature[i].id].domain == kNullDomain)
                {
                    doMove = false;
                    row = (int)(creature[i].row);
                    col = (int)(creature[i].col);
                }
                
                //------------------------------------------------------------------------
                
                /*if (creature[i].home!=0)
                 if (creature[i].attackTarget==0)
                 {
                 farFromHome=false;
                 if (row<=spawnRegion[creature[i].home].theRegion.left-creature[i].range)                    farFromHome=true;
                 else if (row>=spawnRegion[creature[i].home].theRegion.right+creature[i].range)      farFromHome=true;
                 else if (col<=spawnRegion[creature[i].home].theRegion.top-creature[i].range)            farFromHome=true;
                 else if (col>=spawnRegion[creature[i].home].theRegion.bottom+creature[i].range)     farFromHome=true;
                 if (farFromHome)
                 doMove=false;
                 }*/
                // 07/02/2005 - Would make creatures freeze if hid on
                
                //------------------------------------------------------------------------
                
                if (fxMap[RC(row, kMapWidth)][RC(col, kMapHeight)] != 0)
                    if ((unsigned int)fxMap[row][col] < kMaxFX)
                    {
                        if (serverFX[fxMap[RC(row, kMapWidth)][RC(col, kMapHeight)]] == kFireField) // walking in fire
                            if (creatureInfo[creature[i].id].fire == false && cr_ImmuneToFF(creature[i].id) == false)
                                doMove = false;
                    }
                
                if (ladderNum[row][col].number >= 1) // stepped on latter
                {
                    if ((creature[i].master != 0) || (creature[i].attackTarget != 0)) // 11/5
                    {
                        stepOnLatter = true;
                        
                        if (creature[i].master != 0)
                            if ((creature[i].trackRow != row) || (creature[i].trackCol != col))
                            {
                                stepOnLatter = false;
                                doMove = false;
                            }
                        
                        if (stepOnLatter)
                        {
                            cr_SteppedOnLatter(i, &row, &col);
                            creature[i].attackTarget = 0;
                            creature[i].trackRow = 0;
                            creature[i].trackCol = 0;
                            creature[i].tracking = false;
                            
                            if ((row < 0) || (col < 0))
                            {
                                doMove = false;
                                rowDir = 0;
                                colDir = 0;
                                row = (int)(creature[i].row);
                                col = (int)(creature[i].col);
                            }
                            else
                            {
                                creature[i].startRow = row;
                                creature[i].startCol = col;
                                creature[i].range = 12;
                            }
                        }
                    }
                    else
                    {
                        doMove = false;
                        creature[i].attackTarget = 0; // 11/4
                        creature[i].trackRow = 0;     // 11/4
                        creature[i].trackCol = 0;     // 11/4
                        creature[i].tracking = false; // 11/4
                    }
                }
                
                if ((doMove) || (forceMove))
                {
                    
                    if (creature[i].hitPoints < ((float)creatureInfo[creature[i].id].maxHitPoints * 0.10))
                    {
                        cr_DropBloodStain(creature[i].id, creature[i].row, creature[i].col);
                    }
                    else if (creature[i].hitPoints < ((float)creatureInfo[creature[i].id].maxHitPoints * 0.30))
                    {
                        if (tb_Rnd(1, 2) == 1)
                            cr_DropBloodStain(creature[i].id, creature[i].row, creature[i].col);
                    }
                    else if (creature[i].hitPoints < ((float)creatureInfo[creature[i].id].maxHitPoints * 0.50))
                    {
                        if (tb_Rnd(1, 3) == 1)
                            cr_DropBloodStain(creature[i].id, creature[i].row, creature[i].col);
                    }
                    else if (creature[i].hitPoints < ((float)creatureInfo[creature[i].id].maxHitPoints * 0.75))
                    {
                        if (tb_Rnd(1, 4) == 1)
                            cr_DropBloodStain(creature[i].id, creature[i].row, creature[i].col);
                    }
                    
                    creatureMap[creature[i].row][creature[i].col] = 0;
                    
                    creature[i].row = (UInt16)row;
                    creature[i].col = (UInt16)col;
                    
                    if (tb_Rnd(1, 3) == 1)
                    {
                        if ((tb_Rnd(1, 400) < creatureInfo[creature[i].id].maxIntelligence))
                            canReveal = true;
                        else
                            canReveal = false;
                        
                        if (creature[i].master == 0)
                        {
                            if (row > 0 && row < kMapWidth && col > 0 && col < kMapHeight)
                            {
                                if (creatureMap[row - 1][col - 1] != 0)
                                {
                                    if (creature[creatureMap[row - 1][col - 1]].playerIndex != 0)
                                        stinks = player[creature[creatureMap[row - 1][col - 1]].playerIndex].curse & kStenchCurse;
                                    
                                    if ((creature[creatureMap[row - 1][col - 1]].hiding) && (stinks || canReveal))
                                    {
                                        creature[creatureMap[row - 1][col - 1]].hiding = false;
                                        
                                        if (creature[creatureMap[row - 1][col - 1]].playerIndex != 0)
                                            if (pl_AuthorizedTo(creatureMap[row - 1][col - 1], kCanBeRevealed) == false) // put in carbon 11/27
                                                creature[creatureMap[row - 1][col - 1]].hiding = true;
                                    }
                                    
                                    /*if (creature[creatureMap[row-1][col-1]].playerIndex!=0)
                                     {
                                     j=creature[creatureMap[row-1][col-1]].playerIndex;
                                     
                                     if (player[j].stealth && pl_AuthorizedTo(player[j].creatureIndex, kRegularPlayer) && tb_Rnd(1,4)==1)
                                     {
                                     player[j].stealth       =   false;
                                     player[j].stealthCool   =   TickCount()+3*60;
                                     nw_SendTextToClient(j, (char *)"Something bumped into you.", 0);
                                     nw_SendDisplayMessage(j,kLeavingStealth);
                                     }
                                     }*/
                                    //-remove random bumps
                                }
                                
                                if (creatureMap[row][col - 1] != 0)
                                {
                                    if (creature[creatureMap[row][col - 1]].playerIndex != 0)
                                        stinks = player[creature[creatureMap[row][col - 1]].playerIndex].curse & kStenchCurse;
                                    
                                    if ((creature[creatureMap[row][col - 1]].hiding) && (stinks || canReveal))
                                    {
                                        creature[creatureMap[row][col - 1]].hiding = false;
                                        
                                        if (creature[creatureMap[row][col - 1]].playerIndex != 0)
                                            if (pl_AuthorizedTo(creatureMap[row][col - 1], kCanBeRevealed) == false) // put in carbon 11/27
                                                creature[creatureMap[row][col - 1]].hiding = true;
                                    }
                                    
                                    /*if (creature[creatureMap[row][col-1]].playerIndex!=0)
                                     {
                                     j=creature[creatureMap[row][col-1]].playerIndex;
                                     
                                     if (player[j].stealth && pl_AuthorizedTo(player[j].creatureIndex, kRegularPlayer) && tb_Rnd(1,4)==1)
                                     {
                                     player[j].stealth       =   false;
                                     player[j].stealthCool   =   TickCount()+3*60;
                                     nw_SendTextToClient(j, (char *)"Something bumped into you.", 0);
                                     nw_SendDisplayMessage(j,kLeavingStealth);
                                     }
                                     }*/
                                }
                                
                                if (creatureMap[row + 1][col - 1] != 0)
                                {
                                    if (creature[creatureMap[row + 1][col - 1]].playerIndex != 0)
                                        stinks = player[creature[creatureMap[row + 1][col - 1]].playerIndex].curse & kStenchCurse;
                                    
                                    if ((creature[creatureMap[row + 1][col - 1]].hiding) && (stinks || canReveal))
                                    {
                                        creature[creatureMap[row + 1][col - 1]].hiding = false;
                                        
                                        if (creature[creatureMap[row + 1][col - 1]].playerIndex != 0)
                                            if (pl_AuthorizedTo(creatureMap[row + 1][col - 1], kCanBeRevealed) == false) // put in carbon 11/27
                                                creature[creatureMap[row + 1][col - 1]].hiding = true;
                                    }
                                    
                                    /*if (creature[creatureMap[row+1][col-1]].playerIndex!=0)
                                     {
                                     j=creature[creatureMap[row+1][col-1]].playerIndex;
                                     
                                     if (player[j].stealth && pl_AuthorizedTo(player[j].creatureIndex, kRegularPlayer) && tb_Rnd(1,4)==1)
                                     {
                                     player[j].stealth       =   false;
                                     player[j].stealthCool   =   TickCount()+3*60;
                                     nw_SendTextToClient(j, (char *)"Something bumped into you.", 0);
                                     nw_SendDisplayMessage(j,kLeavingStealth);
                                     }
                                     }*/
                                }
                                
                                if (creatureMap[row - 1][col] != 0)
                                {
                                    if (creature[creatureMap[row - 1][col]].playerIndex != 0)
                                        stinks = player[creature[creatureMap[row - 1][col]].playerIndex].curse & kStenchCurse;
                                    
                                    if ((creature[creatureMap[row - 1][col]].hiding) && (stinks || canReveal))
                                    {
                                        creature[creatureMap[row - 1][col]].hiding = false;
                                        
                                        if (creature[creatureMap[row - 1][col]].playerIndex != 0)
                                            if (pl_AuthorizedTo(creatureMap[row - 1][col], kCanBeRevealed) == false) // put in carbon 11/27
                                                creature[creatureMap[row - 1][col]].hiding = true;
                                    }
                                    
                                    /*if (creature[creatureMap[row-1][col]].playerIndex!=0)
                                     {
                                     j=creature[creatureMap[row-1][col]].playerIndex;
                                     
                                     if (player[j].stealth && pl_AuthorizedTo(player[j].creatureIndex, kRegularPlayer) && tb_Rnd(1,4)==1)
                                     {
                                     player[j].stealth       =   false;
                                     player[j].stealthCool   =   TickCount()+3*60;
                                     nw_SendTextToClient(j, (char *)"Something bumped into you.", 0);
                                     nw_SendDisplayMessage(j,kLeavingStealth);
                                     }
                                     }*/
                                }
                                
                                if (creatureMap[row + 1][col] != 0)
                                {
                                    if (creature[creatureMap[row + 1][col]].playerIndex != 0)
                                        stinks = player[creature[creatureMap[row + 1][col]].playerIndex].curse & kStenchCurse;
                                    
                                    if ((creature[creatureMap[row + 1][col]].hiding) && (stinks || canReveal))
                                    {
                                        creature[creatureMap[row + 1][col]].hiding = false;
                                        
                                        if (creature[creatureMap[row + 1][col]].playerIndex != 0)
                                            if (pl_AuthorizedTo(creatureMap[row + 1][col], kCanBeRevealed) == false) // put in carbon 11/27
                                                creature[creatureMap[row + 1][col]].hiding = true;
                                    }
                                    
                                    /*if (creature[creatureMap[row+1][col]].playerIndex!=0)
                                     {
                                     j=creature[creatureMap[row+1][col]].playerIndex;
                                     
                                     if (player[j].stealth && pl_AuthorizedTo(player[j].creatureIndex, kRegularPlayer) && tb_Rnd(1,4)==1)
                                     {
                                     player[j].stealth       =   false;
                                     player[j].stealthCool   =   TickCount()+3*60;
                                     nw_SendTextToClient(j, (char *)"Something bumped into you.", 0);
                                     nw_SendDisplayMessage(j,kLeavingStealth);
                                     }
                                     }*/
                                }
                                
                                if (creatureMap[row - 1][col + 1] != 0)
                                {
                                    if (creature[creatureMap[row - 1][col + 1]].playerIndex != 0)
                                        stinks = player[creature[creatureMap[row - 1][col + 1]].playerIndex].curse & kStenchCurse;
                                    
                                    if ((creature[creatureMap[row - 1][col + 1]].hiding) && (stinks || canReveal))
                                    {
                                        creature[creatureMap[row - 1][col + 1]].hiding = false;
                                        
                                        if (creature[creatureMap[row - 1][col + 1]].playerIndex != 0)
                                            if (pl_AuthorizedTo(creatureMap[row - 1][col + 1], kCanBeRevealed) == false) // put in carbon 11/27
                                                creature[creatureMap[row - 1][col + 1]].hiding = true;
                                    }
                                    
                                    /*if (creature[creatureMap[row-1][col+1]].playerIndex!=0)
                                     {
                                     j=creature[creatureMap[row-1][col+1]].playerIndex;
                                     
                                     if (player[j].stealth && pl_AuthorizedTo(player[j].creatureIndex, kRegularPlayer) && tb_Rnd(1,4)==1)
                                     {
                                     player[j].stealth       =   false;
                                     player[j].stealthCool   =   TickCount()+3*60;
                                     nw_SendTextToClient(j, (char *)"Something bumped into you.", 0);
                                     nw_SendDisplayMessage(j,kLeavingStealth);
                                     }
                                     }*/
                                }
                                
                                if (creatureMap[row][col + 1] != 0)
                                {
                                    if (creature[creatureMap[row][col + 1]].playerIndex != 0)
                                        stinks = player[creature[creatureMap[row][col + 1]].playerIndex].curse & kStenchCurse;
                                    
                                    if ((creature[creatureMap[row][col + 1]].hiding) && (stinks || canReveal))
                                    {
                                        creature[creatureMap[row][col + 1]].hiding = false;
                                        
                                        if (creature[creatureMap[row][col + 1]].playerIndex != 0)
                                            if (pl_AuthorizedTo(creatureMap[row][col + 1], kCanBeRevealed) == false) // put in carbon 11/27
                                                creature[creatureMap[row][col + 1]].hiding = true;
                                    }
                                    
                                    /*if (creature[creatureMap[row][col+1]].playerIndex!=0)
                                     {
                                     j=creature[creatureMap[row][col+1]].playerIndex;
                                     
                                     if (player[j].stealth && pl_AuthorizedTo(player[j].creatureIndex, kRegularPlayer) && tb_Rnd(1,4)==1)
                                     {
                                     player[j].stealth       =   false;
                                     player[j].stealthCool   =   TickCount()+3*60;
                                     nw_SendTextToClient(j, (char *)"Something bumped into you.", 0);
                                     nw_SendDisplayMessage(j,kLeavingStealth);
                                     }
                                     }*/
                                }
                                
                                if (creatureMap[row + 1][col + 1] != 0)
                                {
                                    if (creature[creatureMap[row + 1][col + 1]].playerIndex != 0)
                                        stinks = player[creature[creatureMap[row + 1][col + 1]].playerIndex].curse & kStenchCurse;
                                    
                                    if ((creature[creatureMap[row + 1][col + 1]].hiding) && (stinks || canReveal))
                                    {
                                        creature[creatureMap[row + 1][col + 1]].hiding = false;
                                        
                                        if (creature[creatureMap[row + 1][col + 1]].playerIndex != 0)
                                            if (pl_AuthorizedTo(creatureMap[row + 1][col + 1], kCanBeRevealed) == false) // put in carbon 11/27
                                                creature[creatureMap[row + 1][col + 1]].hiding = true;
                                    }
                                    
                                    /*if (creature[creatureMap[row+1][col+1]].playerIndex!=0)
                                     {
                                     j=creature[creatureMap[row+1][col+1]].playerIndex;
                                     
                                     if (player[j].stealth && pl_AuthorizedTo(player[j].creatureIndex, kRegularPlayer) && tb_Rnd(1,4)==1)
                                     {
                                     player[j].stealth       =   false;
                                     player[j].stealthCool   =   TickCount()+3*60;
                                     nw_SendTextToClient(j, (char *)"Something bumped into you.", 0);
                                     nw_SendDisplayMessage(j,kLeavingStealth);
                                     }
                                     }*/
                                }
                            }
                        }
                    }
                    
                    creatureMap[row][col] = i; // creature[i].id;
                    
                    creature[i].hiding = false;
                    
                    if ((creature[i].npcIndex != 0) && (creature[i].attackTarget != 0))
                    {
                        if (npc[creature[i].npcIndex].type == kNPCGuard)
                            creature[i].nextMoveTime = currentTime + 32; // guard attacking  //Dave 35;
                        else
                            creature[i].nextMoveTime = currentTime + 50; // other (brigand, etc)
                    }
                    else
                    {
                        if (creature[i].master == 0)
                            creature[i].nextMoveTime = currentTime + creatureInfo[creature[i].id].speed;
                        else
                        {
                            creature[i].nextMoveTime = currentTime + creatureInfo[creature[i].id].speed;
                            
                            for (j = creatureInfo[creature[i].id].creatureLevel; j <= creature[i].level; j++)
                            {
                                creature[i].nextMoveTime -= 2;
                            }
                            
                            if (in_ItemEquipedServer(creature[creature[i].master].playerIndex, kCharmOfSwiftness))
                                creature[i].nextMoveTime -= 5;
                        }
                        
                        // if (creature[i].npcIndex!=0)
                        // if (npc[creature[i].npcIndex].type!=kNPCGuard)
                        // creature[i].nextMoveTime = creature[i].nextMoveTime+100; // make guards faster than everything
                    }
                    
                    creature[i].timeStamp = currentTime;
                    
                    if ((rowDir == -1) && (colDir == -1))
                    {
                        creature[i].moveDirection = 0;
                        creature[i].facing = 0;
                    }
                    else if ((rowDir == -1) && (colDir == 0))
                    {
                        creature[i].moveDirection = 1;
                        creature[i].facing = 1;
                    }
                    else if ((rowDir == -1) && (colDir == 1))
                    {
                        creature[i].moveDirection = 2;
                        creature[i].facing = 2;
                    }
                    else if ((rowDir == 0) && (colDir == -1))
                    {
                        creature[i].moveDirection = 3;
                        creature[i].facing = 7;
                    }
                    
                    else if ((rowDir == 0) && (colDir == 0))
                    {
                        creature[i].moveDirection = 4;
                        
                        if (creature[i].facing < 8)
                            creature[i].facing = creature[i].facing + modifier;
                    }
                    
                    else if ((rowDir == 0) && (colDir == 1))
                    {
                        creature[i].moveDirection = 5;
                        creature[i].facing = 3;
                    }
                    else if ((rowDir == 1) && (colDir == -1))
                    {
                        creature[i].moveDirection = 6;
                        creature[i].facing = 6;
                    }
                    else if ((rowDir == 1) && (colDir == 0))
                    {
                        creature[i].moveDirection = 7;
                        creature[i].facing = 5;
                    }
                    
                    if ((rowDir == 1) && (colDir == 1))
                    {
                        creature[i].moveDirection = 8;
                        creature[i].facing = 4;
                    }
                    
                    // merge 7/17
                    if (creature[i].master != 0)
                    {
                        if (pl_AuthorizedTo(creature[i].master, kCanLosePets)) // put in carbon 11/27
                        {
                            if (creature[i].hunger > 0 && tb_Rnd(1, 100) < 25)
                            {
                                creature[i].hunger--;
                            }
                        }
                        
                        // merge 7/17
                        if (creature[i].hunger == 1499)
                        {
                            nw_SendDisplayMessage(creature[creature[i].master].playerIndex, kPetStarving);
                        }
                        
                        if (creature[i].hunger == 1000)
                        {
                            nw_SendDisplayMessage(creature[creature[i].master].playerIndex, kPetStarving);
                        }
                        
                        if (creature[i].hunger == 750)
                        {
                            nw_SendDisplayMessage(creature[creature[i].master].playerIndex, kPetStarving);
                        }
                        
                        if (creature[i].hunger == 500)
                        {
                            nw_SendDisplayMessage(creature[creature[i].master].playerIndex, kPetStarving);
                        }
                        
                        if (creature[i].hunger == 250)
                        {
                            nw_SendDisplayMessage(creature[creature[i].master].playerIndex, kPetStarving);
                        }
                        
                        if (creature[i].hunger == 150)
                        {
                            nw_SendDisplayMessage(creature[creature[i].master].playerIndex, kPetStarving);
                        }
                        
                        if (creature[i].hunger == 75)
                        {
                            nw_SendDisplayMessage(creature[creature[i].master].playerIndex, kPetStarving);
                        }
                    }
                    
                    if (creature[i].master != 0)
                    {
                        if ((creature[i].command == kHeel) || ((creature[i].command == kGuard) && (creature[i].attackTarget == 0)))
                            creature[i].nextMoveTime = currentTime + 30; // keep up with master
                        
                        // if (player[creature[creature[i].master].playerIndex].category==0)
                        if (pl_AuthorizedTo(creature[i].master, kCanLosePets)) // put in carbon 11/27
                            if (creature[i].hunger == 0)                       // starvation
                            {
                                for (j = 0; j < kMaxPets; j++)
                                    if (player[creature[creature[i].master].playerIndex].pet[j] == i)
                                    {
                                        /*player[creature[creature[i].master].playerIndex].pet[j]                     = 0;
                                         player[creature[creature[i].master].playerIndex].petInStable[j]     = false;
                                         player[creature[creature[i].master].playerIndex].petType[j]             = 0;
                                         creature[i].master                                = 0;
                                         creature[i].attackTarget                      = 0;
                                         creature[i].trackRow                              = 0;
                                         creature[i].trackCol                              = 0;
                                         creature[i].tracking                              = false;
                                         creature[i].alignment                           =kEvil;*/
                                        cr_setDieTime(i, TickCount());
                                        nw_SendDisplayMessage(creature[creature[i].master].playerIndex, kPetDies);
                                        // nw_SendTextToClient(creature[i].master, (char *)"Your pet dies from starvation!", 0);
                                        
                                        if (pl_AuthorizedTo(creature[i].master, kRegularPlayer))
                                            if (player[creature[creature[i].master].playerIndex].skill[kTaming].level > 425)
                                                player[creature[creature[i].master].playerIndex].skill[kTaming].level = player[creature[creature[i].master].playerIndex].skill[kTaming].level - tb_Rnd(20, 30);
                                        
                                        break;
                                    }
                            }
                    }
                    else
                    {
                        if (containerMap[creature[i].row][creature[i].col] != 0)
                            if (in_ContainerLocked(i) == false)
                            {
                                if (in_ContainerTrapped(i))
                                {
                                    if (creature[i].intelligence > 25 && creature[i].intelligence < 70)
                                        in_CreaturePickUp(i);
                                }
                                else
                                    in_CreaturePickUp(i);
                            }
                    }
                }
            }
        }
    
#ifdef _FUNCTIONTRACEDEBUGGING
    fi_WriteToErrorLog("cr_MoveCreatures Exit");
    
#endif
}

// ----------------------------------------------------------------- //
TBoolean cr_CreatureWantsItem(int c, int item)
// ----------------------------------------------------------------- //

{
    
    if (creature[c].npcIndex > 0) // npcs check in quest
        return (false);
    
    if (creatureInfo[creature[c].id].seekWeapons)
        if (it_IsWeapon(item) || (it_IsArmor(item, false)))
            return (true);
    
    if (creatureInfo[creature[c].id].seekMagic)
        if (it_IsWeapon(item) || (it_IsArmor(item, false)))
            return (true);
    
    return (false);
}

// ----------------------------------------------------------------- //
void cr_ClearCreatureRecord(int i)
// ----------------------------------------------------------------- //
{
    // Note:  remember to add fields to FileIO.C - fi_Logon
    int j;
    
    if ((i < 0) || (i >= kMaxCreatures))
    {
        fi_WriteToErrorLog("Out of Range - cr_ClearCreatureRecord");
        return;
    }
    
    creature[i].id = 0;
    creature[i].row = 0;
    creature[i].col = 0;
    creature[i].nextMoveTime = 0;
    creature[i].dieTime = 0;
    creature[i].moveDirection = 0;
    creature[i].hiding = false;
    creature[i].strength = 0;
    creature[i].intelligence = 0;
    creature[i].dexterity = 0;
    creature[i].strengthOffset = 0;
    creature[i].intelligenceOffset = 0;
    creature[i].regeneratingTime = 0;
    creature[i].regeneratingPower = 0;
    creature[i].dexterityOffset = 0;
    creature[i].strengthTime = 0;
    creature[i].intelligenceTime = 0;
    creature[i].dexterityTime = 0;
    creature[i].hitPoints = 0;
    creature[i].magicPoints = 0;
    creature[i].armorRating = 0;
    creature[i].stamina = 0;
    creature[i].specialAttackType = -1;
    creature[i].specialAttackArg1 = -1;
    creature[i].specialAttackArg2 = -1;
    creature[i].playerIndex = 0;
    creature[i].npcIndex = 0;
    creature[i].facing = 0;
    creature[i].strikePose = 0;
    creature[i].nextStrikeTime = 0;
    creature[i].numberOfStrikes = 0;
    creature[i].attackTarget = 0;
    creature[i].nextAttackTime = 0;
    creature[i].missedLastHit = true;
    creature[i].activeFX = false;
    creature[i].finalStrikeSound = 0;
    creature[i].soundFX = 0;
    creature[i].soundFXTime = 0;
    creature[i].soundID = 0;
    creature[i].trackRow = 0;
    creature[i].trackCol = 0;
    creature[i].tracking = false;
    creature[i].master = 0;
    creature[i].command = 0;
    creature[i].poison = 0;
    creature[i].fester = 0;
    creature[i].darkness = 0;
    creature[i].nextStatTime = 0;
    creature[i].paralyzed = 0;
    creature[i].entangled = 0;
    creature[i].silenced = 0;
    creature[i].reflectDamage = 0;
    creature[i].disorientation = 0;
    creature[i].lifespan = 0;
    creature[i].calmUntil = 0;
    creature[i].magicReflection = false;
    creature[i].hunger = 0;
    creature[i].hungerfeedback = false;
    creature[i].beingAttacked = 0;
    creature[i].range = 0;
    creature[i].startRow = 0;
    creature[i].startCol = 0;
    creature[i].cornered = false;
    creature[i].wounded = false;
    creature[i].respawn = false;
    creature[i].level = 1;
    creature[i].goodTarget = 0;
    creature[i].respawnTime = 0;
    creature[i].taunted = 0;
    creature[i].home = 0;
    creature[i].skipSpell = 0;
    creature[i].nextTrackRow = 0;
    creature[i].nextTrackCol = 0;
    creature[i].possibleTarget = 0;
    strcpy(creature[i].talk, "");
    creature[i].talkWhen = 0;
    creature[i].talkTime = 0;
    creature[i].talkID = 0;
    creature[i].previousSituation = 0;
    creature[i].mute = false;
    creature[i].noDrop = false;
    creature[i].godMode = false;
    creature[i].noDeath = false;
    creature[i].autoLock = false;
    creature[i].opportunityTime = 0;
    creature[i].magicDamageReduction = 1.0f;
    creature[i].damageReduc = 1.0f;
    
    for (j = 0; j < kMaxCreatureEffects; j++)
    {
        creature[i].fx[j] = 0;
        creature[i].fxTarget[j] = 0;
        creature[i].fxTargetRow[j] = 0;
        creature[i].fxTargetCol[j] = 0;
    }
    
    for (j = 0; j < kMaxInventorySize; j++)
    {
        creature[i].inventory[j].itemID = 0;
        creature[i].inventory[j].itemCount = 0;
    }
    
    creature[i].pathPtr = 0;
    
    for (j = 0; j < kMaxPath; j++)
    {
        creature[i].pathRow[j] = 0;
        creature[i].pathRow[j] = 0;
    }
}

// ----------------------------------------------------------------- //
void cr_ClearBloodStainRecord(int i)
// ----------------------------------------------------------------- //
{
    if ((i < 0) || (i >= kMaxBloodStains))
    {
        fi_WriteToErrorLog("Out of Range - cr_ClearBloodStainRecord");
        return;
    }
    
    bloodStain[i].id = 0;
    bloodStain[i].row = 0;
    bloodStain[i].col = 0;
    bloodStain[i].expireTime = 0;
}

// ----------------------------------------------------------------- //
void cr_ClearBloodStain(int i)
// ----------------------------------------------------------------- //
{
    
    if ((i < 0) || (i >= kMaxBloodStains))
    {
        fi_WriteToErrorLog("Out of Range - cr_ClearBloodStain");
        return;
    }
    
    if (bloodStain[i].row >= 0)
        if (bloodStain[i].row < kMapWidth)
            if (bloodStain[i].col >= 0)
                if (bloodStain[i].col < kMapHeight)
                    bloodStainMap[bloodStain[i].row][bloodStain[i].col] = 0;
    
    cr_ClearBloodStainRecord(i);
}

// ----------------------------------------------------------------- //
void cr_DropBloodStain(int theCreatureID, int row, int col)
// ----------------------------------------------------------------- //

{
    int i;
    
    if (row < 0)
    {
        fi_WriteToErrorLog("row<0 - cr_DropBloodStain");
        return;
    }
    
    if (row >= kMapWidth)
    {
        fi_WriteToErrorLog("row>kMapWidth - cr_DropBloodStain");
        return;
    }
    
    if (col < 0)
    {
        fi_WriteToErrorLog("col<0 - cr_DropBloodStain");
        return;
    }
    
    if (col >= kMapHeight)
    {
        fi_WriteToErrorLog("col>kMapHeight - cr_DropBloodStain");
        return;
    }
    
    if (creatureInfo[theCreatureID].bleeds == false)
        return;
    
    if (bloodStainMap[row][col] != 0)
        return;
    
    for (i = 0; i < kMaxBloodStains; i++)
        if (bloodStain[i].id == 0)
        {
            bloodStain[i].id = tb_Rnd(kBloodStart, kBloodEnd);
            bloodStain[i].row = row;
            bloodStain[i].col = col;
            bloodStain[i].expireTime = TickCount() + (60 * 180);
            bloodStainMap[row][col] = i;
            return;
        }
}

// ----------------------------------------------------------------- //
void cr_ReloadCreatures(void)
// ----------------------------------------------------------------- //

{
    int i;
    
    nextSpawnTime = TickCount();
    
    for (i = 5000; i < kMaxCreatures; i++)
        if (creature[i].npcIndex == 0)
            if (creature[i].master == 0)
                pl_BanishCreature(-1, i);
    
    creatureSpawnPtr = 5000;
    
    for (i = 0; i < kMaxSpawnRegions; i++)
    {
        spawnRegion[i].creatureID = 0;
        tb_SetRect(&spawnRegion[i].theRegion, 0, 0, 0, 0);
        spawnRegion[i].currentPopulation = 0;
        spawnRegion[i].maxPopulation = 0;
    }
    
    cr_CreatureControls();
}

// ----------------------------------------------------------------- //
void cr_InitCreatures(void)
// ----------------------------------------------------------------- //

{
    // NOTE:  map must be initialized before calling this function
    
    int x;
    int y;
    int i;
    
    nextSpawnTime = TickCount();
    
    creatureSpawnPtr = 5000;
    
    for (x = 0; x < kMapWidth; x++)
        for (y = 0; y < kMapHeight; y++)
        {
            creatureMap[x][y] = 0;
            bloodStainMap[x][y] = 0;
        }
    
    for (i = 0; i < kMaxCreatures; i++)
        cr_ClearCreatureRecord(i);
    
    for (i = 0; i < kMaxBloodStains; i++)
        cr_ClearBloodStainRecord(i);
    
    for (i = 0; i < kMaxSpawnRegions; i++)
    {
        spawnRegion[i].creatureID = 0;
        tb_SetRect(&spawnRegion[i].theRegion, 0, 0, 0, 0);
        spawnRegion[i].currentPopulation = 0;
        spawnRegion[i].maxPopulation = 0;
    }
    
    cr_CreatureControls();
}

// ----------------------------------------------------------------- //
TBoolean cr_CastCreatureSpell(int c1, int c2)
// ----------------------------------------------------------------- //
{
    int spellcast = tb_Rnd(1, 100); // 94
    int spellchance = 0;
    int spellSuccess = 0;
    int spell = 0;
    int cpt;
    int value = 0;
    
    for (cpt = 0; cpt < kMaxCreatureSpells; cpt++)
    {
        if (spellchance < 100)
        {
            spell = creatureInfo[creature[c1].id].spellList[cpt][0];
            spellSuccess = creatureInfo[creature[c1].id].spellList[cpt][1];
            spellchance = spellchance + creatureInfo[creature[c1].id].spellList[cpt][2];
            
            if (spellcast <= spellchance)
            {
                if (spellSuccess <= 0)
                {
                    spellSuccess = 1;
                }
                
                return sk_CastSpellOnCreature(c1, c2, spell, spellSuccess, false, &value);
            }
        }
    }
    return false;
}

/********************************************************************************
* Find the skill the creature has to use and return additional damage if necessary
 ********************************************************************************/
int cr_UseCreatureSkill(int c1, int c2, float damage, float resist)
{
    int skilluse = tb_Rnd(1, 100);
    int skillchance = 0;
    int i;
    
    for (i = 0; i < kMaxCreatureSpells; i++)
    {
        if (skillchance < 100)
        {
            skillchance = skillchance + creatureInfo[creature[c1].id].skillList[i][2];
            
            if (skilluse < skillchance)
            {
                return cr_CreatureExecuteSkill(c1, c2, damage, resist, creatureInfo[creature[c1].id].skillList[i][0]);
            }
        }
    }
    
    return 0;
}

/********************************************************************************
* Execute the skill selected for the creature and return additional damage if necessary
 ********************************************************************************/
int cr_CreatureExecuteSkill(int c1, int c2, float damage, float resist, int skill)
{
    // Get the current time
    unsigned long currentTime = TickCount();
    int additionaLDamage = 0;
    int row, col, i, range, blockedByCreatureId, distance, attackTarget;
    int val1, val2, val3, val4, val5;
    TBoolean blockedByTerrain;
    int paraTime = 0;
    int disoTime = 0;
    
    // You can only use these if you are a creature
    if (creature[c1].playerIndex != 0)
    {
        return additionaLDamage;
    }
    
    switch (skill)
    {
        case kCreatureSkillKnockback:
            row = creature[c2].row;
            col = creature[c2].col;
            range = creatureInfo[creature[c1].id].attackRange + 1;
            blockedByCreatureId = 0;
            blockedByTerrain = false;
            
            // Verify if not a bracken & verify size
            if (creatureInfo[creature[c2].id].mobile == false || creatureInfo[creature[c2].id].size >= 3)
            {
                break;
            }
            
            // Calculate row & col
            for (i = 0; i < range; i++)
            {
                int extraRow = 0;
                int extraCol = 0;
                
                // Verify if blocked
                if (blockedByCreatureId != 0 || blockedByTerrain == true)
                {
                    continue;
                }
                
                // Logic based on facing id
                switch (creature[c1].facing)
                {
                    case 0:
                        extraRow = 1;
                        extraCol = -1;
                        break;
                    case 1:
                        extraRow = 1;
                        break;
                    case 2:
                        extraRow = -1;
                        extraCol = 1;
                        break;
                    case 3:
                        extraCol = 1;
                        break;
                    case 4:
                        extraRow = 1;
                        extraCol = 1;
                        break;
                    case 5:
                        extraRow = 1;
                        break;
                    case 6:
                        extraRow = 1;
                        extraCol = -1;
                        break;
                    case 7:
                        extraCol = -1;
                        break;
                        
                        // Unknown area
                    default:
                        return 0;
                }
                
                if (creatureMap[row + extraRow][col + extraCol] != 0)
                {
                    blockedByCreatureId = creatureMap[row + extraRow][col + extraCol];
                }
                else if (cr_InDomain(c2, row + extraRow, col + extraCol) == false)
                {
                    blockedByTerrain = true;
                }
                else
                {
                    row = row + extraRow;
                    col = col + extraCol;
                }
            }
            
            // Calculate damage
            if (blockedByTerrain == true)
            {
                additionaLDamage = 0.5 * damage;
            }
            else if (blockedByCreatureId != 0)
            {
                float blockedResist = cr_CalculateArmorResist(c1, blockedByCreatureId);
                float blockedDamage = 0;
                additionaLDamage = 0.5 * damage;
                
                // Calcualte the additional damage
                blockedDamage = tb_Rnd(creatureInfo[creature[c1].id].attackDamageMin, creatureInfo[creature[c1].id].attackDamageMax);
                blockedDamage = 0.5 * blockedResist * blockedDamage;
                if (blockedDamage < 1)
                {
                    blockedDamage = 1;
                }
                
                // Verify if dead
                if (blockedDamage >= creature[blockedByCreatureId].hitPoints)
                {
                    cr_Dead(blockedByCreatureId);
                }
                else
                {
                    // Paralyze the affected creature
                    paraTime = (int)(currentTime + 90);
                    if (paraTime > creature[blockedByCreatureId].paralyzed)
                        creature[blockedByCreatureId].paralyzed = paraTime;
                    
                    if (creature[blockedByCreatureId].playerIndex != 0)
                    {
                        nw_SendDisplayMessage(creature[blockedByCreatureId].playerIndex, kYouAreParalyzed);
                    }
                    
                    // Deal damage
                    creature[blockedByCreatureId].hitPoints -= blockedDamage;
                    
                    // Send updated stats if player
                    if (creature[blockedByCreatureId].playerIndex != 0)
                    {
                        player[creature[blockedByCreatureId].playerIndex].sendStatsRefresh = true;
                    }
                }
            }
            else
            {
                additionaLDamage = 0.25 * damage;
            }
            
            // Move if necessary
            if (creature[c2].row != row || creature[c2].col != col)
            {
                attackTarget = creature[c2].attackTarget;
                cr_CreatureMoveTo(c2, row, col);
                creature[c2].attackTarget = attackTarget;
            }
            
            // Paralyze the affected creature
            paraTime = (int)(currentTime + 90);
            if (paraTime > creature[c2].paralyzed)
                creature[c2].paralyzed = paraTime;
            
            if (creature[c2].playerIndex != 0)
            {
                player[creature[c2].playerIndex].sendStatsRefresh = true;
                nw_SendDisplayMessage(creature[c2].playerIndex, kYouAreParalyzed);
            }
            
            // Graphics
            cr_ClearSpat(c1, true);
            fx_CreatureServerFX(c1, c1, kSpatSwordX, 120, 0);
            
            break;
            
        case kCreatureSkillPull:
            row = creature[c2].row;
            col = creature[c2].col;
            range = creatureInfo[creature[c1].id].attackRange / 2;
            distance = cr_DistanceBetween(c1, c2);
            attackTarget = creature[c2].attackTarget;
            
            // Verify initial distance
            if (distance == 1)
            {
                break;
            }
            
            // Calculate range
            if (range < 2)
                range = 2;
            
            // Verify size & mobile
            if (creatureInfo[creature[c2].id].mobile == false || creatureInfo[creature[c2].id].size > 3)
            {
                break;
            }
            
            // Check distance
            distance--;
            if (distance < range)
            {
                range = distance;
            }
            
            // Calculate row & col
            switch (creature[c1].facing)
            {
                case 0:
                    row -= range;
                    row += range;
                    break;
                case 1:
                    row += range;
                    break;
                case 2:
                    row += range;
                    col -= range;
                    break;
                case 3:
                    col -= range;
                    break;
                case 4:
                    row -= range;
                    col -= range;
                    break;
                case 5:
                    row -= range;
                    break;
                case 6:
                    row -= range;
                    col += range;
                    break;
                case 7:
                    col += range;
                    break;
                    
                default:
                    break;
            }
            
            // Move
            cr_CreatureMoveTo(c2, row, col);
            creature[c2].attackTarget = attackTarget;
            
            // Paralyze
            paraTime = (int)(currentTime + 90);
            if (paraTime > creature[c2].paralyzed)
                creature[c2].paralyzed = paraTime;
            
            if (creature[c2].playerIndex != 0)
            {
                nw_SendDisplayMessage(creature[c2].playerIndex, kYouAreParalyzed);
            }
            
            // Graphics
            cr_ClearSpat(c1, true);
            fx_CreatureServerFX(c1, c1, kSpatSwordX, 120, 0);
            
            break;
            
        case kCreatureSkillDoubleAttack:
            // Set speed
            creature[c1].nextAttackTime = currentTime + 80;
            
            // Graphics
            cr_ClearSpat(c1, true);
            fx_CreatureServerFX(c1, c1, kSpatSwordX, 120, 0);
            break;
            
        case kCreatureSkillDisorientBlow:
            disoTime = currentTime + 5 * damage;
            if (disoTime > creature[c2].disorientation)
                creature[c2].disorientation = disoTime;
            
            if (creature[c2].playerIndex != 0)
            {
                nw_SendDisplayMessage(creature[c2].playerIndex, kYouAreDisoriented);
            }
            break;
            
        case kCreatureSKillDisorientBlast:
            val1 = 0;
            val2 = damage * 5;
            row = 0;
            col = 0;
            
            cr_AddSound(c1, kDisoBlastSnd);
            
            for (i = 0; i < kMaxScreenElements; i++) // build creature list
            {
                row = mapToScreenRow[i] + creature[c1].row - 13;
                col = mapToScreenCol[i] + creature[c1].col - 13;
                
                if (creatureMap[row][col] != 0) // build monster list
                {
                    monsterList[val1] = i;
                    val1++;
                    creature[creatureMap[row][col]].respawn = false;
                }
            }
            
            for (i = 0; i < val1; i++) // build fx list & target players
            {
                row = mapToScreenRow[monsterList[i]] + creature[c1].row - 13;
                col = mapToScreenCol[monsterList[i]] + creature[c1].col - 13;
                
                if (row < 0 || row > kMapWidth || col < 0 || col > kMapHeight)
                    continue;
                
                if (creatureMap[row][col] != 0)
                {
                    int disoTime = (int)(currentTime + val2);
                    if (disoTime > creature[creatureMap[row][col]].disorientation)
                        creature[creatureMap[row][col]].disorientation = disoTime;
                    
                    if (creature[creatureMap[row][col]].playerIndex != 0)
                        nw_SendDisplayMessage(creature[creatureMap[row][col]].playerIndex, kShockYouAreDisoriented);
                }
            }
            break;
            
        default:
            break;
    }
    
    return additionaLDamage;
}

/********************************************************************************
* Calculate armor resistance
********************************************************************************/
float cr_CalculateArmorResist(int c1, int c2)
{
    float resist = 0;
    int i;
    
    if (creature[c2].playerIndex != 0)
    {
        resist = (float)creature[c2].armorRating;
        
        if (player[creature[c2].playerIndex].arm[kLeftHand] != 0)
        {
            resist = resist + (float)(sk_GetSkillLevel(player[creature[c2].playerIndex].skill[kParrying].level)) * 0.10;
            sk_TrainProof(c2, c1, 0, kParrying, 1);
        }
        
        if (itemList[creature[c2].inventory[player[creature[c2].playerIndex].arm[kRightHand]].itemID].twoHandItem && itemList[creature[c2].inventory[player[creature[c2].playerIndex].arm[kRightHand]].itemID].useSkill != kArcheryFighting) // poles raise parrying
        {
            resist = resist + (float)(sk_GetSkillLevel(player[creature[c2].playerIndex].skill[kParrying].level)) * 0.07;
            sk_TrainProof(c2, c1, 0, kParrying, 1);
        }
        
        if (creatureInfo[creature[c1].id].undead)
            for (i = 1; i < 13; i++)
                if (itemList[creature[c2].inventory[player[creature[c2].playerIndex].arm[i]].itemID].silver)
                    resist++;
        
        if (pl_AuthorizedTo(c2, kExtraResistance))
            resist = resist * 1.5;
    }
    else if (creature[c2].npcIndex == 0)
        resist = (float)creatureInfo[creature[c2].id].armorRating;
    else
    {
        if (npc[creature[c2].npcIndex].type == kNPCBrigand)
            resist = 30;
        else if (npc[creature[c2].npcIndex].type == kNPCMercenary)
            resist = 40;
        // Dave
        else if (npc[creature[c2].npcIndex].type == kNPCPrivateer)
            resist = resist + 95;
        else if (npc[creature[c2].npcIndex].type == kNPCDwarf1)
            resist = 50;
        else if (creature[c2].master != 0)
            resist = 72;
        else
            resist = 40;
    }
    
    if (creature[c2].master != 0)
        for (i = creatureInfo[creature[c2].id].creatureLevel; i < creature[c2].level; i++)
            resist++;
    
    if (resist >= 100)
        resist = 99;
    
    if (creature[c2].godMode)
        resist = 90;
    
    resist = 100 - resist;
    
    if (resist < 0)
        resist = 0;
    
    resist = resist / 100;
    
    return resist;
}

void cr_DumpCreatureInfo(int i, int c)
{
    char text[kStringLength], temp[kStringLength];
    
    if (pl_AuthorizedTo(player[i].creatureIndex, kRegularPlayer))
        return;
    
    fi_WriteToDebuggerLog("Saving creature and creature info...");
    fi_WriteToDebuggerLog("# - - - - CREATURE INFO - - - - #");
    
    strcpy(text, "c: ");
    tb_IntegerToString(c, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "bmp: ");
    tb_IntegerToString(creatureInfo[creature[c].id].bmp, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "speed: ");
    tb_IntegerToString(creatureInfo[creature[c].id].speed, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "domain: ");
    tb_IntegerToString(creatureInfo[creature[c].id].domain, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "terrain: ");
    tb_IntegerToString(creatureInfo[creature[c].id].terrain, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    if (creatureInfo[creature[c].id].mobile == TRUE)
    {
        fi_WriteToDebuggerLog("mobile: true");
    }
    else
    {
        fi_WriteToDebuggerLog("mobile: false");
    }
    
    strcpy(text, "maxHitPoints: ");
    tb_IntegerToString(creatureInfo[creature[c].id].maxHitPoints, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "maxStrength: ");
    tb_IntegerToString(creatureInfo[creature[c].id].maxStrength, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "maxIntelligence: ");
    tb_IntegerToString(creatureInfo[creature[c].id].maxIntelligence, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "maxDexterity: ");
    tb_IntegerToString(creatureInfo[creature[c].id].maxDexterity, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "maxMagicPoints: ");
    tb_IntegerToString(creatureInfo[creature[c].id].maxMagicPoints, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "maxStaminaPoints: ");
    tb_IntegerToString(creatureInfo[creature[c].id].maxStaminaPoints, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "alignment: ");
    tb_IntegerToString(creatureInfo[creature[c].id].alignment, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    if (creatureInfo[creature[c].id].directionalGraphics == TRUE)
    {
        fi_WriteToDebuggerLog("directionalGraphics: true");
    }
    else
    {
        fi_WriteToDebuggerLog("directionalGraphics: false");
    }
    
    if (creatureInfo[creature[c].id].pauseGraphics == TRUE)
    {
        fi_WriteToDebuggerLog("pauseGraphics: true");
    }
    else
    {
        fi_WriteToDebuggerLog("pauseGraphics: false");
    }
    
    strcpy(text, "graphicsIndex: ");
    tb_IntegerToString(creatureInfo[creature[c].id].graphicsIndex, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "minGold: ");
    tb_IntegerToString(creatureInfo[creature[c].id].minGold, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "maxGold: ");
    tb_IntegerToString(creatureInfo[creature[c].id].maxGold, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "corpseID: ");
    tb_IntegerToString(creatureInfo[creature[c].id].corpseID, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    if (creatureInfo[creature[c].id].seekGold == TRUE)
    {
        fi_WriteToDebuggerLog("seekGold: true");
    }
    else
    {
        fi_WriteToDebuggerLog("seekGold: false");
    }
    
    if (creatureInfo[creature[c].id].seekMagic == TRUE)
    {
        fi_WriteToDebuggerLog("seekMagic: true");
    }
    else
    {
        fi_WriteToDebuggerLog("seekMagic: false");
    }
    
    if (creatureInfo[creature[c].id].bleeds == TRUE)
    {
        fi_WriteToDebuggerLog("bleeds: true");
    }
    else
    {
        fi_WriteToDebuggerLog("bleeds: false");
    }
    
    if (creatureInfo[creature[c].id].seekWeapons == TRUE)
    {
        fi_WriteToDebuggerLog("seekWeapons: true");
    }
    else
    {
        fi_WriteToDebuggerLog("seekWeapons: false");
    }
    
    strcpy(text, "magicResist: ");
    tb_NumToString(creatureInfo[creature[c].id].magicResist, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "tamingLevel: ");
    tb_IntegerToString(creatureInfo[creature[c].id].tamingLevel, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "lockStrength: ");
    tb_IntegerToString(creatureInfo[creature[c].id].lockStrength, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "population: ");
    tb_IntegerToString(creatureInfo[creature[c].id].population, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "randomSound: ");
    tb_IntegerToString(creatureInfo[creature[c].id].randomSound, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "attackSound: ");
    tb_IntegerToString(creatureInfo[creature[c].id].attackSound, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "attackRange: ");
    tb_IntegerToString(creatureInfo[creature[c].id].attackRange, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "attackDamageMin: ");
    tb_IntegerToString(creatureInfo[creature[c].id].attackDamageMin, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "attackDamageMax: ");
    tb_IntegerToString(creatureInfo[creature[c].id].attackDamageMax, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "petBaseCriticalChance: ");
    tb_IntegerToString(creatureInfo[creature[c].id].petBaseCriticalChance, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "armorRating: ");
    tb_IntegerToString(creatureInfo[creature[c].id].armorRating, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "physicalAttackSpeed: ");
    tb_IntegerToString(creatureInfo[creature[c].id].physicalAttackSpeed, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "magicalAttackSpeed: ");
    tb_IntegerToString(creatureInfo[creature[c].id].magicalAttackSpeed, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "poisonous: ");
    tb_IntegerToString(creatureInfo[creature[c].id].poisonous, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "causeFestering: ");
    tb_IntegerToString(creatureInfo[creature[c].id].causeFestering, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "curse: ");
    tb_IntegerToString(creatureInfo[creature[c].id].curse, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    if (creatureInfo[creature[c].id].immuneToPoison == TRUE)
    {
        fi_WriteToDebuggerLog("immuneToPoison: true");
    }
    else
    {
        fi_WriteToDebuggerLog("immuneToPoison: false");
    }
    
    if (creatureInfo[creature[c].id].immuneToFestering == TRUE)
    {
        fi_WriteToDebuggerLog("immuneToFestering: true");
    }
    else
    {
        fi_WriteToDebuggerLog("immuneToFestering: false");
    }
    
    if (creatureInfo[creature[c].id].meatEater == TRUE)
    {
        fi_WriteToDebuggerLog("meatEater: true");
    }
    else
    {
        fi_WriteToDebuggerLog("meatEater: false");
    }
    
    if (creatureInfo[creature[c].id].vegEater == TRUE)
    {
        fi_WriteToDebuggerLog("vegEater: true");
    }
    else
    {
        fi_WriteToDebuggerLog("vegEater: false");
    }
    
    if (creatureInfo[creature[c].id].frost == TRUE)
    {
        fi_WriteToDebuggerLog("frost: true");
    }
    else
    {
        fi_WriteToDebuggerLog("frost: false");
    }
    
    if (creatureInfo[creature[c].id].fire == TRUE)
    {
        fi_WriteToDebuggerLog("fire: true");
    }
    else
    {
        fi_WriteToDebuggerLog("fire: false");
    }
    
    strcpy(text, "undead: ");
    tb_IntegerToString(creatureInfo[creature[c].id].undead, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "color: ");
    tb_IntegerToString(creatureInfo[creature[c].id].color, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    if (creatureInfo[creature[c].id].metal == TRUE)
    {
        fi_WriteToDebuggerLog("metal: true");
    }
    else
    {
        fi_WriteToDebuggerLog("metal: false");
    }
    
    if (creatureInfo[creature[c].id].blunt == TRUE)
    {
        fi_WriteToDebuggerLog("blunt: true");
    }
    else
    {
        fi_WriteToDebuggerLog("blunt: false");
    }
    
    strcpy(text, "creatureLevel: ");
    tb_IntegerToString(creatureInfo[creature[c].id].creatureLevel, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "size: ");
    tb_IntegerToString(creatureInfo[creature[c].id].size, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "trackingLevel: ");
    tb_IntegerToString(creatureInfo[creature[c].id].trackingLevel, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "mageryLevel: ");
    tb_IntegerToString(creatureInfo[creature[c].id].mageryLevel, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "attackType: ");
    tb_IntegerToString(creatureInfo[creature[c].id].attackType, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "useSkills: ");
    tb_IntegerToString(creatureInfo[creature[c].id].useSkills, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "selfhealChance: ");
    tb_IntegerToString(creatureInfo[creature[c].id].selfhealChance, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "selfhealTrigger: ");
    tb_IntegerToString(creatureInfo[creature[c].id].selfhealTrigger, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "selfDetoxifyChance: ");
    tb_IntegerToString(creatureInfo[creature[c].id].selfDetoxifyChance, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "keepDistance: ");
    tb_IntegerToString(creatureInfo[creature[c].id].keepDistance, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    if (creatureInfo[creature[c].id].highMorale == TRUE)
    {
        fi_WriteToDebuggerLog("highMorale: true");
    }
    else
    {
        fi_WriteToDebuggerLog("highMorale: false");
    }
    
    fi_WriteToDebuggerLog("");
    fi_WriteToDebuggerLog("# - - - SPECIFIC CREATURE INFO - - - #");
    
    strcpy(text, "id: ");
    tb_IntegerToString(creature[c].id, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "row: ");
    tb_IntegerToString(creature[c].row, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "col: ");
    tb_IntegerToString(creature[c].col, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "playerIndex: ");
    tb_IntegerToString(creature[c].playerIndex, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "npcIndex: ");
    tb_IntegerToString(creature[c].npcIndex, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "skinTone: ");
    tb_IntegerToString(creature[c].skinTone, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    if (creature[c].hiding == TRUE)
    {
        fi_WriteToDebuggerLog("hiding: true");
    }
    else
    {
        fi_WriteToDebuggerLog("hiding: false");
    }
    
    strcpy(text, "nextMoveTime: ");
    tb_NumToString(creature[c].nextMoveTime, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "dieTime: ");
    tb_NumToString(creature[c].dieTime, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "moveDirection: ");
    tb_IntegerToString(creature[c].moveDirection, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "facing: ");
    tb_IntegerToString(creature[c].facing, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "strength: ");
    tb_IntegerToString(creature[c].strength, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "intelligence: ");
    tb_IntegerToString(creature[c].intelligence, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "dexterity: ");
    tb_IntegerToString(creature[c].dexterity, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "strengthOffset: ");
    tb_IntegerToString(creature[c].strengthOffset, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "intelligenceOffset: ");
    tb_IntegerToString(creature[c].intelligenceOffset, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "dexterityOffset: ");
    tb_IntegerToString(creature[c].dexterityOffset, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "strengthTime: ");
    tb_IntegerToString(creature[c].strengthTime, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "intelligenceTime: ");
    tb_IntegerToString(creature[c].intelligenceTime, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "dexterityTime: ");
    tb_IntegerToString(creature[c].dexterityTime, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "lifespan: ");
    tb_IntegerToString(creature[c].lifespan, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "calmUntil: ");
    tb_IntegerToString(creature[c].calmUntil, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "outOfStable: ");
    tb_IntegerToString(creature[c].outOfStable, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "attackCounter: ");
    tb_IntegerToString(creature[c].attackCounter, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "hitPoints: ");
    tb_IntegerToString(creature[c].hitPoints, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "magicPoints: ");
    tb_IntegerToString(creature[c].magicPoints, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "stamina: ");
    tb_IntegerToString(creature[c].stamina, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "specialAttackType: ");
    tb_IntegerToString(creature[c].specialAttackType, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "specialAttackArg1: ");
    tb_IntegerToString(creature[c].specialAttackArg1, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "specialAttackArg2: ");
    tb_IntegerToString(creature[c].specialAttackArg2, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "armorRating: ");
    tb_IntegerToString(creature[c].armorRating, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "alignment: ");
    tb_IntegerToString(creature[c].alignment, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "hunger: ");
    tb_IntegerToString(creature[c].hunger, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    if (creature[c].hungerfeedback == TRUE)
    {
        fi_WriteToDebuggerLog("hungerfeedback: true");
    }
    else
    {
        fi_WriteToDebuggerLog("hungerfeedback: false");
    }
    
    strcpy(text, "timeStamp: ");
    tb_IntegerToString(creature[c].timeStamp, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "strikePose: ");
    tb_IntegerToString(creature[c].strikePose, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "nextStrikeTime: ");
    tb_IntegerToString(creature[c].nextStrikeTime, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "numberOfStrikes: ");
    tb_IntegerToString(creature[c].numberOfStrikes, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "attackTarget: ");
    tb_IntegerToString(creature[c].attackTarget, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "nextAttackTime: ");
    tb_IntegerToString(creature[c].nextAttackTime, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "nextMagicAttackTime: ");
    tb_IntegerToString(creature[c].nextMagicAttackTime, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    if (creature[c].missedLastHit == TRUE)
    {
        fi_WriteToDebuggerLog("missedLastHit: true");
    }
    else
    {
        fi_WriteToDebuggerLog("missedLastHit: false");
    }
    
    strcpy(text, "soundFX: ");
    tb_IntegerToString(creature[c].soundFX, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "soundFXTime: ");
    tb_IntegerToString(creature[c].soundFXTime, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "soundID: ");
    tb_IntegerToString(creature[c].soundID, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "finalStrikeSound: ");
    tb_IntegerToString(creature[c].finalStrikeSound, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    if (creature[c].activeFX == TRUE)
    {
        fi_WriteToDebuggerLog("activeFX: true");
    }
    else
    {
        fi_WriteToDebuggerLog("activeFX: false");
    }
    
    strcpy(text, "trackRow: ");
    tb_IntegerToString(creature[c].trackRow, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "trackCol: ");
    tb_IntegerToString(creature[c].trackCol, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    if (creature[c].tracking == TRUE)
    {
        fi_WriteToDebuggerLog("tracking: true");
    }
    else
    {
        fi_WriteToDebuggerLog("tracking: false");
    }
    
    strcpy(text, "nextTrackRow: ");
    tb_IntegerToString(creature[c].nextTrackRow, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "nextTrackCol: ");
    tb_IntegerToString(creature[c].nextTrackCol, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "possibleTarget: ");
    tb_IntegerToString(creature[c].possibleTarget, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "master: ");
    tb_IntegerToString(creature[c].master, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "command: ");
    tb_IntegerToString(creature[c].command, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "poison: ");
    tb_IntegerToString(creature[c].poison, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "fester: ");
    tb_IntegerToString(creature[c].fester, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "nextStatTime: ");
    tb_IntegerToString(creature[c].nextStatTime, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "paralyzed: ");
    tb_IntegerToString(creature[c].paralyzed, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "entangled: ");
    tb_IntegerToString(creature[c].entangled, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "silenced: ");
    tb_IntegerToString(creature[c].silenced, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "disorientation: ");
    tb_IntegerToString(creature[c].disorientation, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "darkness: ");
    tb_IntegerToString(creature[c].darkness, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "reflectDamage: ");
    tb_IntegerToString(creature[c].reflectDamage, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    if (creature[c].magicReflection == TRUE)
    {
        fi_WriteToDebuggerLog("magicReflection: true");
    }
    else
    {
        fi_WriteToDebuggerLog("magicReflection: false");
    }
    
    strcpy(text, "beingAttacked: ");
    tb_IntegerToString(creature[c].beingAttacked, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "pathPtr: ");
    tb_IntegerToString(creature[c].pathPtr, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "range: ");
    tb_IntegerToString(creature[c].range, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "startRow: ");
    tb_IntegerToString(creature[c].startRow, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "startCol: ");
    tb_IntegerToString(creature[c].startCol, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    if (creature[c].respawn == TRUE)
    {
        fi_WriteToDebuggerLog("respawn: true");
    }
    else
    {
        fi_WriteToDebuggerLog("respawn: false");
    }
    
    strcpy(text, "respawnTime: ");
    tb_IntegerToString(creature[c].respawnTime, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "taunted: ");
    tb_IntegerToString(creature[c].taunted, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    if (creature[c].cornered == TRUE)
    {
        fi_WriteToDebuggerLog("cornered: true");
    }
    else
    {
        fi_WriteToDebuggerLog("cornered: false");
    }
    
    if (creature[c].wounded == TRUE)
    {
        fi_WriteToDebuggerLog("wounded: true");
    }
    else
    {
        fi_WriteToDebuggerLog("wounded: false");
    }
    
    strcpy(text, "home: ");
    tb_IntegerToString(creature[c].home, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "skipSpell: ");
    tb_IntegerToString(creature[c].skipSpell, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "level: ");
    tb_IntegerToString(creature[c].level, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "petExp: ");
    tb_IntegerToString(creature[c].petExp, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    if (creature[c].godMode == TRUE)
    {
        fi_WriteToDebuggerLog("godMode: true");
    }
    else
    {
        fi_WriteToDebuggerLog("godMode: false");
    }
    
    strcpy(text, "regeneratingTime: ");
    tb_IntegerToString(creature[c].regeneratingTime, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "regeneratingPower: ");
    tb_IntegerToString(creature[c].regeneratingPower, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "goodTarget: ");
    tb_IntegerToString(creature[c].goodTarget, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "talkWhen: ");
    tb_IntegerToString(creature[c].talkWhen, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "talkTime: ");
    tb_IntegerToString(creature[c].talkTime, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "talkID: ");
    tb_IntegerToString(creature[c].talkID, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "previousSituation: ");
    tb_IntegerToString(creature[c].previousSituation, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    if (creature[c].mute == TRUE)
    {
        fi_WriteToDebuggerLog("mute: true");
    }
    else
    {
        fi_WriteToDebuggerLog("mute: false");
    }
    
    if (creature[c].noDrop == TRUE)
    {
        fi_WriteToDebuggerLog("noDrop: true");
    }
    else
    {
        fi_WriteToDebuggerLog("noDrop: false");
    }
    
    if (creature[c].autoLock == TRUE)
    {
        fi_WriteToDebuggerLog("autoLock: true");
    }
    else
    {
        fi_WriteToDebuggerLog("autoLock: false");
    }
    
    strcpy(text, "opportunityTime: ");
    tb_IntegerToString(creature[c].opportunityTime, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    if (creature[c].noDeath == TRUE)
    {
        fi_WriteToDebuggerLog("noDeath: true");
    }
    else
    {
        fi_WriteToDebuggerLog("noDeath: false");
    }
    
    strcpy(text, "damageReduc: ");
    tb_IntegerToString(creature[c].damageReduc, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "magicDamageReduction: ");
    tb_IntegerToString(creature[c].magicDamageReduction, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "magicResist: ");
    tb_IntegerToString(creature[c].magicResist, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "currentTrigger: ");
    tb_IntegerToString(creature[c].currentTrigger, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    fi_WriteToDebuggerLog("# - - End of creature settings - - #");
    
    nw_SendSystemTextToClient(i, (char *)"Saved settings to server.");
}

#endif

float cr_RingOfStrengthEffect(float damageBonus, int creatureIndex)
{
#ifdef _SERVER
    int leftRingType = 0;
    int leftRingIndex = 0;
    int rightRingType = 0;
    int rightRingIndex = 0;
    int ringType = 0;
    int ringIndex = 0;
    int finger = 0;
    int playerIndex = creature[creatureIndex].playerIndex;
    TBoolean isGM;
    
    // Player index must be set
    if (playerIndex == 0)
    {
        return damageBonus;
    }
    
    // Get both ring types
    if (player[playerIndex].arm[kLeftFinger] != 0)
    {
        leftRingIndex = player[playerIndex].arm[kLeftFinger];
        leftRingType = creature[creatureIndex].inventory[leftRingIndex].itemID;
    }
    
    if (player[playerIndex].arm[kRightFinger] != 0)
    {
        rightRingIndex = player[playerIndex].arm[kRightFinger];
        rightRingType = creature[creatureIndex].inventory[rightRingIndex].itemID;
    }
    
    // Get the correct finger
    if (leftRingType == kRingOfStrength || leftRingType == kRingOfBruteStrength)
    {
        ringType = leftRingType;
        ringIndex = leftRingIndex;
        finger = kLeftFinger;
    }
    else if (rightRingType == kRingOfStrength || rightRingType == kRingOfBruteStrength)
    {
        ringType = rightRingType;
        ringIndex = rightRingIndex;
        finger = kRightFinger;
    }
    else
    {
        return damageBonus;
    }
    
    // Get if the weapon is GM
    if (creature[creatureIndex].inventory[ringIndex].itemCount > itemDurabilitySettings[ringType].maxDurability)
    {
        isGM = true;
    }
    else
    {
        isGM = false;
    }
    
    // Calculate damage bonus based on ring type
    switch (ringType)
    {
        case kRingOfStrength:
            if (isGM)
                damageBonus += 0.15; // 15% increase of damage
            else
                damageBonus += 0.10; // 10% increase of damage
            break;
        case kRingOfBruteStrength:
            if (isGM)
                damageBonus += 0.30; // 30% increase of damage
            else
                damageBonus += 0.25; // 25% increase of damage
            break;
        default:
            return damageBonus;
            break;
    }
    
    // Ring will be damaged after every hit
    nw_SendToClientDropFromInventorySlot(creatureIndex, kDamageItem, ringIndex, 1, 0);
    creature[creatureIndex].inventory[ringIndex].itemCount--;
    
    // Check if the ring has been broken
    if (creature[creatureIndex].inventory[ringIndex].itemCount <= 0 || creature[creatureIndex].inventory[ringIndex].itemCount <= itemDurabilitySettings[ringType].maxDurability + 1)
    {
        creature[creatureIndex].inventory[ringIndex].itemCount = 0;
        creature[creatureIndex].inventory[ringIndex].itemID = 0;
        player[playerIndex].arm[finger] = 0;
        
        if (itemList[ringType].desiredCount > 0)
        {
            in_ItemDestroyed(ringType, 1);
        }
    }
#endif
    // Return the damage;
    return damageBonus;
}

void cr_RingOfMeditationEffect(int creatureIndex)
{
#ifdef _SERVER
    // Initialise properties
    int leftRingType = 0;
    int leftRingIndex = 0;
    int rightRingType = 0;
    int rightRingIndex = 0;
    int ringType = 0;
    int ringIndex = 0;
    int finger = 0;
    int playerIndex = creature[creatureIndex].playerIndex;
    TBoolean isGM = false;
    TBoolean damageTheRing = false;
    int magicPoints = 0;
    int chance = 0;
    int chanceToLoseDurability = 0;
    
    // Player index must be set
    if (playerIndex == 0)
    {
        return;
    }
    
    // Get both ring types
    if (player[playerIndex].arm[kLeftFinger] != 0)
    {
        leftRingIndex = player[playerIndex].arm[kLeftFinger];
        leftRingType = creature[creatureIndex].inventory[leftRingIndex].itemID;
    }
    
    if (player[playerIndex].arm[kRightFinger] != 0)
    {
        rightRingIndex = player[playerIndex].arm[kRightFinger];
        rightRingType = creature[creatureIndex].inventory[rightRingIndex].itemID;
    }
    
    // Get the correct finger
    if (leftRingType == kLesserMeditationRing || leftRingType == kMediumMeditationRing || leftRingType == kGreaterMeditationRing)
    {
        ringType = leftRingType;
        ringIndex = leftRingIndex;
        finger = kLeftFinger;
    }
    if (rightRingType == kLesserMeditationRing || rightRingType == kMediumMeditationRing || rightRingType == kGreaterMeditationRing)
    {
        ringType = rightRingType;
        ringIndex = rightRingIndex;
        finger = kRightFinger;
    }
    else
    {
        return;
    }
    
    // Figure out if the ring is a gm ring or not
    if (creature[creatureIndex].inventory[ringIndex].itemCount > itemDurabilitySettings[ringType].maxDurability)
    {
        isGM = true;
    }
    
    // LMR increases by 25%, MMR by 50% and GMR by 100%
    // GM version: 35%, 65%, 125%
    
    // Calculate damage bonus based on ring type
    switch (ringType)
    {
        case kLesserMeditationRing:
            chance = 25;
            if (isGM)
            {
                chance = 35;
            }
            break;
        case kMediumMeditationRing:
            chance = 50;
            if (isGM)
            {
                chance = 65;
            }
            break;
        case kGreaterMeditationRing:
            chance = 100;
            if (isGM)
            {
                chance = 125;
            }
            break;
        default:
            return;
    }
    
    // Calculate magic points
    while (chance > 0)
    {
        if (tb_Rnd(1, 100) <= chance)
        {
            magicPoints++;
        }
        
        chance -= 100;
    }
    
    // Verify amount
    if (magicPoints <= 0)
    {
        return;
    }
    
    // If meditating, add +1
    chanceToLoseDurability = 75;
    if (player[playerIndex].meditating && tb_Rnd(1, 100) <= 85)
    {
        // 85% that when meditating you get another extra magic point
        // at the cost of always losing durability for that point
        chanceToLoseDurability = 100;
        magicPoints++;
    }
    
    // Update mana points
    creature[creatureIndex].magicPoints += magicPoints;
    if (creature[creatureIndex].magicPoints > creature[creatureIndex].intelligence)
    {
        creature[creatureIndex].magicPoints = creature[creatureIndex].intelligence;
    }
    
    // Send player refresh
    player[playerIndex].sendStatsRefresh = true;
    
    // Chance to lose durability
    if (tb_Rnd(1, 100) <= chanceToLoseDurability)
    {
        nw_SendToClientDropFromInventorySlot(creatureIndex, kDamageItem, ringIndex, 1, 0);
        creature[creatureIndex].inventory[ringIndex].itemCount--;
        
        if ((isGM == false && creature[creatureIndex].inventory[ringIndex].itemCount <= 0) ||
            (isGM == true && creature[creatureIndex].inventory[ringIndex].itemCount <= itemDurabilitySettings[ringType].maxDurability + 1))
        {
            creature[creatureIndex].inventory[ringIndex].itemCount = 0;
            creature[creatureIndex].inventory[ringIndex].itemID = 0;
            player[playerIndex].arm[finger] = 0;
            
            if (itemList[ringType].desiredCount > 0)
            {
                in_ItemDestroyed(ringType, 1);
            }
        }
    }
#endif
}

#ifdef _SERVER
/********************************************************************************
* Functions to manage the successes of creatures and players
 ********************************************************************************/
// Allocate memory and initialise the arrays
void cr_InitializeCreatureSuccessesArray(int creatureIndex)
{
    // Initialise array property
    CreatureSuccessesPerPlayerArray *array;
    
    // Verify creature index
    if (!cr_VerifyCreatureIndex(creatureIndex))
    {
        return;
    }
    
    // Get the array reference from the creature
    array = &creature[creatureIndex].creatureSuccessesPerPlayerArray;
    
    if (array->array != NULL)
    {
        free(array->array);
        array->array = NULL;
    }
    
    // Initialise the array properties
    array->array = (CreatureSuccessPerPlayer *)malloc(0 * sizeof(CreatureSuccessPerPlayer));
    array->used = 0;
    array->size = 0;
}

// Free the memory (usually after a creature's death)
void cr_FreeCreatureSuccessesArray(int creatureIndex)
{
    // Initialise array property
    CreatureSuccessesPerPlayerArray *array;
    
    // Verify creature index
    if (!cr_VerifyCreatureIndex(creatureIndex))
    {
        return;
    }
    
    // Get the array reference from the creature
    array = &creature[creatureIndex].creatureSuccessesPerPlayerArray;
    
    // Clear the array
    if (array->size > 0 && array->array != NULL)
    {
        free(array->array);
        array->array = NULL;
        array->used = 0;
        array->size = 0;
    }
}

// Clean up the creature's array based on the timestamp inside each array item
void cr_CleanCreatureSuccessesArray(int creatureIndex)
{
    // Initialise properties
    int i;
    int index = 0;
    const UInt32 now = TickCount();
    
    CreatureSuccessesPerPlayerArray *array;
    CreatureSuccessPerPlayer *tempArray;
    
    // Verify creature index
    if (!cr_VerifyCreatureIndex(creatureIndex))
    {
        // fi_WriteToDebuggerLog("Bad creature index");
        return;
    }
    
    // Get the array reference from the creature
    array = &creature[creatureIndex].creatureSuccessesPerPlayerArray;
    
    // Verify if there are any items to clean
    if (array->used <= 0 || array->size <= 0 || array->array == NULL)
    {
        return;
    }
    
    // Create a temporary array to store players with valid timestamps
    tempArray = (CreatureSuccessPerPlayer*)malloc(array->size * sizeof(CreatureSuccessPerPlayer));
    if (tempArray == NULL)
    {
        return;
    }
    
    // Copy only the players with valid timestamps
    for (i = 0; i < array->used; i++)
    {
        if (cr_RecentTrainingSuccess(now, array->array[i].lastSuccessGainTimestamp))
        {
            tempArray[index++] = array->array[i];
        }
    }
    
    // Verify if there were changes
    if (index == array->used)
    {
        free(tempArray);
        return;
    }
    
    free(array->array);
    array->array = tempArray;
    array->used = index;
}

// Functions for adding and dividing successes
void cr_AddSuccessToCreatureSuccessArray(int creatureIndex, int playerIndex, int amountOfSuccesses, int skill)
{
    // Initialise properties
    CreatureSuccessesPerPlayerArray *array;
    CreatureSuccessPerPlayer item;
    int i;
    int index = -1;
    int creatureType;
    
    // Verify successes amount
    if (amountOfSuccesses <= 0)
    {
        return;
    }
    
    // Verify if player has no gain on
    if (player[playerIndex].noGain)
    {
        return;
    }
    
    // Verify if the player is in a success free area (PvP/Jail)
    if (cr_SuccessFreeZone(player[playerIndex].creatureIndex))
    {
        return;
    }
    
    // Verify creature index
    if (!cr_VerifyCreatureIndex(creatureIndex))
    {
        return;
    }
    
    creatureType = creature[creatureIndex].id;
    
    // Get the array reference from the creature, initialise if necessary
    array = &creature[creatureIndex].creatureSuccessesPerPlayerArray;
    if (array == NULL)
    {
        cr_InitializeCreatureSuccessesArray(creatureIndex);
        array = &creature[creatureIndex].creatureSuccessesPerPlayerArray;
    }
    
    // Find the index in the array
    for (i = 0; i < array->used; i++)
    {
        if (strcmp(array->array[i].playerName, player[playerIndex].playerName) == 0)
        {
            index = i;
            break;
        }
    }
    
    // If index is -1, it means we need to add a new item
    // Otherwise, we can adjust the current item
    if (index == -1)
    {
        item.lastSuccessGainTimestamp = TickCount();
        item.playerIndex = playerIndex;
        strcpy(item.playerName, player[playerIndex].playerName);
        item.totalAmountOfSuccesses = 0;
        
        for (i = 0; i < kMaxSkills; i++)
        {
            item.successesPerSkill[i] = 0;
        }
        
        for (i = 0; i < amountOfSuccesses && item.totalAmountOfSuccesses < creatureInfo[creatureType].maximumAmountOfSuccess; i++)
        {
            item.totalAmountOfSuccesses++;
            item.successesPerSkill[skill]++;
        }
        
        cr_InsertItemIntoCreatureSuccessesArray(creatureIndex, item);
    }
    else
    {
        array->array[index].lastSuccessGainTimestamp = TickCount();
        for (i = 0; i < amountOfSuccesses && array->array[index].totalAmountOfSuccesses < creatureInfo[creatureType].maximumAmountOfSuccess; i++)
        {
            array->array[index].totalAmountOfSuccesses++;
            array->array[index].successesPerSkill[skill]++;
            array->array[index].playerIndex = playerIndex;
        }
    }
}

void cr_DivideSuccessesFromSuccessArray(int creatureIndex)
{
    // Initialise properties
    int i;
    int j;
    int playerIndex;
    CreatureSuccessesPerPlayerArray *array;
    CreatureSuccessPerPlayer item;
    
    // Verify creature index
    if (!cr_VerifyCreatureIndex(creatureIndex))
    {
        return;
    }
    
    // Get the array reference from the creature
    array = &creature[creatureIndex].creatureSuccessesPerPlayerArray;
    if (array->used <= 0 || array->size <= 0 || array->array == NULL)
    {
        return;
    }
    
    // Loop over the players and grant them success
    for (i = 0; i < array->used; i++)
    {
        // Get item and verify if there are any successes to grant
        item = array->array[i];
        if (item.totalAmountOfSuccesses < 0)
        {
            continue;
        }
        
        // Find the player index
        playerIndex = item.playerIndex;
        if (strcmp(player[playerIndex].playerName, item.playerName) != 0)
        {
            playerIndex = -1;
            
            for (j = 0; j < kMaxPlayers; j++)
            {
                if (player[j].id == 0)
                {
                    continue;
                }
                
                if (strcmp(player[j].playerName, item.playerName) == 0)
                {
                    playerIndex = j;
                    break;
                }
            }
        }
        
        // Verify player index
        if (playerIndex == -1)
        {
            continue;
        }
        
        // Provide successes
        for (j = 0; j < kMaxSkills; j++)
        {
            // Verify if there are any success to grant for said skill
            if (item.successesPerSkill[j] <= 0)
            {
                continue;
            }
            
            // Grant the success
            sk_RaiseSkill(playerIndex, j, item.successesPerSkill[j], true);
        }
    }
    
    // Finally, free the array memory allocation
    cr_FreeCreatureSuccessesArray(creatureIndex);
}

void cr_InsertItemIntoCreatureSuccessesArray(int creatureIndex, CreatureSuccessPerPlayer item)
{
    // Initialise array property
    int i;
    CreatureSuccessesPerPlayerArray *array;
    
    // Verify creature index
    if (!cr_VerifyCreatureIndex(creatureIndex))
    {
        return;
    }
    
    // Get the array reference from the creature
    array = &creature[creatureIndex].creatureSuccessesPerPlayerArray;
    
    if (array->used == array->size)
    {
        if (array->size < 1)
        {
            array->size = 2;
        }
        else
        {
            array->size *= 2;
        }
        
        array->array = (CreatureSuccessPerPlayer*)realloc(array->array, array->size * sizeof(CreatureSuccessPerPlayer));
    }
    
    array->array[array->used] = item;
    array->used++;
}

// Create a log file for the creature's saved successes
void cr_PrintCreatureSuccessesArray(int creatureIndex)
{
    // Initialise properties
    CreatureSuccessesPerPlayerArray *array;
    char text[kStringLength];
    char temp[kStringLength];
    int i, j;
    
    // Verify creature index
    fi_WriteToDebuggerLog("[cr_PrintCreatureSuccessesArray]");
    if (!cr_VerifyCreatureIndex(creatureIndex))
    {
        fi_WriteToDebuggerLog("Bad creature index");
        return;
    }
    
    // Get the array reference from the creature, initialise if necessary
    
    array = &creature[creatureIndex].creatureSuccessesPerPlayerArray;
    if (array == NULL)
    {
        fi_WriteToDebuggerLog("No success array.");
        return;
    }
    
    strcpy(text, "Creature index: ");
    tb_IntegerToString(creatureIndex, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "Creature type: ");
    tb_IntegerToString(creature[creatureIndex].id, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    strcpy(text, "Size of the array: ");
    tb_IntegerToString(array->used, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);
    
    fi_WriteToDebuggerLog("Loop over the array...");
    
    for (i = 0; i < array->used; i++)
    {
        strcpy(text, "ITEM ");
        tb_IntegerToString(i, temp);
        strcat(text, temp);
        fi_WriteToDebuggerLog(text);
        
        fi_WriteToDebuggerLog("Player");
        fi_WriteToDebuggerLog(array->array[i].playerName);
        
        strcpy(text, "Total amount of successes:");
        tb_IntegerToString(array->array[i].totalAmountOfSuccesses, temp);
        strcat(text, temp);
        fi_WriteToDebuggerLog(text);
        
        if (array->array[i].totalAmountOfSuccesses > 0)
        {
            for (j = 0; j < kMaxSkills; j++)
            {
                if (array->array[i].successesPerSkill[j] > 0)
                {
                    strcpy(text, "Skill: ");
                    tb_IntegerToString(j, temp);
                    strcat(text, temp);
                    fi_WriteToDebuggerLog(text);
                    
                    strcpy(text, "Successes: ");
                    tb_IntegerToString(array->array[i].successesPerSkill[j], temp);
                    strcat(text, temp);
                    fi_WriteToDebuggerLog(text);
                }
            }
        }
    }
    
    fi_WriteToDebuggerLog("- - - - - - - - - - - - - - - - - - - -");
}

TBoolean cr_VerifyCreatureIndex(int creatureIndex)
{
    // Verify index
    if (creatureIndex < 0 || creatureIndex >= kMaxCreatures)
    {
        return false;
    }
    
    // Verify if creature has a player index
    if (creature[creatureIndex].playerIndex != 0)
    {
        return false;
    }

    return true;
    }
    #endif

    #ifdef __cplusplus
    }
    #endif
