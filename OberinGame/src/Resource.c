#include "Globals.h"

#include "Toolbox.h"
#include "Common.h"
#include "Players.h"
#include "Network.h"
#include "FileIO.h"
#include "Graphics.h"
#include "Inventory.h"
#include "Creatures.h"
#include "Resource.h"
#include "Items.h"

#ifdef __cplusplus
extern "C" {
#endif

//-----------------------------------------------
#ifdef _SERVER

    UInt8 resources[kMapWidth][kMapHeight];
    int resourceXPtr;
    int resourceYPtr;
    unsigned long resourceNextRefresh;
    unsigned long reagentNextRefresh;
    TBoolean fullMoon;
    TBoolean threequartermoon;
    TBoolean halfmoon;
    TBoolean quartermoon;

#endif

UInt32 currentDate;  // Game time in seconds since epoch (32-bit fixed width)

UInt8 cycleDays[kMooncycles];
UInt16 currentYear;
UInt8 currentCycle;
UInt8 currentCalDay;
UInt8 currentHour;
UInt8 currentMinute;

#ifndef _SERVERONLY

    UInt32 lastCalendarCheck;  // TickCount when last synced (32-bit fixed width)

#endif

#ifdef _SERVER
//-----------------------------------------------
extern UInt16 map[kMapWidth][kMapHeight];
extern int resourceTime; // beta
extern int currentNumberOfContainers;

extern TBoolean canWalkOn[kMaxIcons];
extern TBoolean canSwimIn[kMaxIcons];
extern TBoolean doorway[kMaxIcons];
extern int containerSpawnType[kMaxContainers];

extern UInt8 dayNight;
//-----------------------------------------------

// Spawn data
ResourceSpawnData spawnResources[] =
{
    {kGinseng, 10, 7000},
    {kLotusFlower, 7, 7000},
    {kMandrakeRoot, 9, 6000},
    {kGarlic, 6, 6000},
    {kVolcanicAsh, 11, 5000},
    {kMushroom, 147, 3000}
};

int spawnResourcesLength = sizeof(spawnResources) / sizeof(spawnResources[0]);

/*******************************************************************************
* Server
* Inittialise resources
********************************************************************************/
void rs_InitResources(void)
{
    int x, y, i;

    for (x = 0; x < kMapWidth; x++)
    {
        for (y = 0; y < kMapHeight; y++)
        {
            resources[x][y] = tb_Rnd(0, 100);
        }
    }

    resourceXPtr = 0;
    resourceYPtr = 0;
    resourceNextRefresh = TickCount() + 1;
    reagentNextRefresh = resourceNextRefresh;

    for (i = 0; i < spawnResourcesLength; i++)
    {
        rs_SpawnResource(spawnResources[i].item, spawnResources[i].drop, spawnResources[i].amount, &(spawnResources[i].amount));
    }
}

/******************************************************************************
Server
* Failed harvest
********************************************************************************/
void rs_FailedHarvest(int i)
{
    TBoolean SendMessage = true;

    if ((map[player[i].gatherRow][player[i].gatherCol] >= 359) && (map[player[i].gatherRow][player[i].gatherCol] <= 378)) // -- harvest trees --
    {
        if ((player[i].gatherRow == 0) || (player[i].gatherCol == 0))
        {
            SendMessage = false;
        }

        player[i].gatherType = 0;
        player[i].gathering = 0;
        player[i].gatherRow = 0;
        player[i].gatherCol = 0;

        if (SendMessage)
        {
            nw_SendDisplayMessage(i, kNoLumberHarvest);
        }
    }

    if (((map[player[i].gatherRow][player[i].gatherCol] >= 536) && (map[player[i].gatherRow][player[i].gatherCol] <= 544)) || ((map[player[i].gatherRow][player[i].gatherCol] >= 386) && (map[player[i].gatherRow][player[i].gatherCol] <= 394))) // -- mining ore --
    {
        if ((player[i].gatherRow == 0) || (player[i].gatherCol == 0))
        {
            SendMessage = false;
        }

        player[i].gatherType = 0;
        player[i].gathering = 0;
        player[i].gatherRow = 0;
        player[i].gatherCol = 0;

        if (SendMessage)
        {
            nw_SendDisplayMessage(i, kNoOreHarvest);
        }
    }

    if (player[i].gatherType == kFishing) // -- fishing --
    {
        player[i].gatherType = 0;
        player[i].gathering = 0;
        player[i].gatherRow = 0;
        player[i].gatherCol = 0;
        nw_SendDisplayMessage(i, kNoFishCaught);
    }
}

/*******************************************************************************
 * Server
 * Refresh resources
 * - Reagents
 * - Rares
 * - Ores and lumber
 ********************************************************************************/
void rs_RefreshResources(void)
{
    int i;
    div_t d;
    int min;
    unsigned long currentTime;
    int x;
    int y;
    int rare;
    unsigned long breakOutTime;

    currentTime = TickCount();
    breakOutTime = currentTime + 5;

    if (currentTime < resourceNextRefresh)
        return;

#ifdef _FUNCTIONTRACEDEBUGGING
    fi_WriteToErrorLog((char *)"rs_RefreshResources Entry");

#endif
    // fi_WriteToErrorLog((char *)"rs_RefreshResources Entry");

    //---------------------------------------------------------------------------------------------------

    /****************************************************************
    * REPLENISH FLOOR LOOT
    ****************************************************************/
    if (currentTime > reagentNextRefresh)
    {
        reagentNextRefresh = currentTime + (1000);

        if (currentNumberOfContainers < (kMaxContainers - 25000))
        {
            rare = it_GetRare(0);
            if (rare > 0)
            {
                x = tb_Rnd(5, kMapWidth - 5);
                y = tb_Rnd(5, kMapHeight - 5);

                if (map[x][y] > 255 && map[x][y] < 263 && containerMap[x][y] == 0)
                {
                    if (in_CanGroup(rare))
                    {
                        in_DropItem(0, 1, rare, 1, x, y, 0, false, (char *)"");
                    }
                    else
                    {
                        in_DropItem(0, 1, rare, 127, x, y, 0, false, (char *)"");
                    }
                }
            }

            // Full Lucky Moon... 1.5 more rares
            if (currentCycle == kLuckyMoon && tb_Rnd(1, 10) < 5 && fullMoon)
            {
                rare = it_GetRare(0);
                if (rare > 0)
                {
                    x = tb_Rnd(5, kMapWidth - 5);
                    y = tb_Rnd(5, kMapHeight - 5);

                    if (map[x][y] > 255 && map[x][y] < 263 && containerMap[x][y] == 0)
                    {
                        if (in_CanGroup(rare))
                        {
                            in_DropItem(0, 1, rare, 1, x, y, 0, false, (char *)"");
                        }

                        else
                        {
                            in_DropItem(0, 1, rare, 127, x, y, 0, false, (char *)"");
                        }
                    }
                }
            }

            // Three-quarter  Lucky Moon... 1.37 more rares
            if (currentCycle == kLuckyMoon && tb_Rnd(1, 100) <= 37 && threequartermoon)
            {
                rare = it_GetRare(0);

                if (rare > 0)
                {
                    x = tb_Rnd(5, kMapWidth - 5);
                    y = tb_Rnd(5, kMapHeight - 5);

                    if (map[x][y] > 255 && map[x][y] < 263 && containerMap[x][y] == 0)
                    {
                        if (in_CanGroup(rare))
                        {
                            in_DropItem(0, 1, rare, 1, x, y, 0, false, (char *)"");
                        }
                        else
                        {
                            in_DropItem(0, 1, rare, 127, x, y, 0, false, (char *)"");
                        }
                    }
                }
            }

            // Half Lucky Moon... 1.25 more rares
            if (currentCycle == kLuckyMoon && tb_Rnd(1, 4) == 1 && halfmoon)
            {
                rare = it_GetRare(0);

                if (rare > 0)
                {
                    x = tb_Rnd(5, kMapWidth - 5);
                    y = tb_Rnd(5, kMapHeight - 5);

                    if (map[x][y] > 255 && map[x][y] < 263 && containerMap[x][y] == 0)
                    {
                        if (in_CanGroup(rare))
                        {
                            in_DropItem(0, 1, rare, 1, x, y, 0, false, (char *)"");
                        }
                        else
                        {
                            in_DropItem(0, 1, rare, 127, x, y, 0, false, (char *)"");
                        }
                    }
                }
            }

            // Quarter Lucky Moon... 1.12 more rares
            if (currentCycle == kLuckyMoon && tb_Rnd(1, 100) <= 12 && quartermoon)
            {
                rare = it_GetRare(0);

                if (rare > 0)
                {
                    x = tb_Rnd(5, kMapWidth - 5);
                    y = tb_Rnd(5, kMapHeight - 5);

                    if (map[x][y] > 255 && map[x][y] < 263 && containerMap[x][y] == 0) {
                        if (in_CanGroup(rare)) {
                            in_DropItem(0, 1, rare, 1, x, y, 0, false, (char *)"");
                        } else {
                            in_DropItem(0, 1, rare, 127, x, y, 0, false, (char *)"");
                        }
                    }
                }
            }

            // Spawn resources
            rs_SpawnResources();
        }
    }

    /****************************************************************
    * REPLENISH TREES AND ORES
    ****************************************************************/
    for (i = 0; i < 2400; i++)
    {

        d = div(i, 10);
        min = d.rem * 10;

        // if ((resourceXPtr<0) || (resourceXPtr>=kMapWidth) || (resourceYPtr<0) || (resourceYPtr>=kMapHeight))         // beta debug
        // fi_WriteToErrorLog((char *)"Out of Range - rs_RefreshResources");

        if ((map[resourceXPtr][resourceYPtr] >= 359) && (map[resourceXPtr][resourceYPtr] <= 373)) // -- replenish trees --
        {
            if (resources[resourceXPtr][resourceYPtr] > 5)
                resources[resourceXPtr][resourceYPtr] = resources[resourceXPtr][resourceYPtr] - 5;
            else
                resources[resourceXPtr][resourceYPtr] = 0;

            if (resources[resourceXPtr][resourceYPtr] < min)
                resources[resourceXPtr][resourceYPtr] = min;
        }

        if ((map[resourceXPtr][resourceYPtr] >= 536) && (map[resourceXPtr][resourceYPtr] <= 544)) // -- replenish mining --
        {
            if (resources[resourceXPtr][resourceYPtr] > 5)
                resources[resourceXPtr][resourceYPtr] = resources[resourceXPtr][resourceYPtr] - 5;
            else
                resources[resourceXPtr][resourceYPtr] = 0;

            if (resources[resourceXPtr][resourceYPtr] < min)
                resources[resourceXPtr][resourceYPtr] = min;
        }

        //---------------------------------
        resourceXPtr++;

        if (resourceXPtr >= kMapWidth)
        {
            resourceXPtr = 0;
            resourceYPtr++;

            if (resourceYPtr >= kMapHeight)
                resourceYPtr = 0;
        }

        //---------------------------------
    }

    resourceNextRefresh = TickCount() + 10; // used to be 1 ... changed 10/10

    // fi_WriteToErrorLog((char *)"rs_RefreshResources Exit");
#ifdef _FUNCTIONTRACEDEBUGGING
    fi_WriteToErrorLog((char *)"rs_RefreshResources Exit");
#endif

    // resourceTime=resourceTime+(TickCount()-temp);
}

/*******************************************************************************
 * Server
 * Spawn resources
 ********************************************************************************/
// Spawn all resources
void rs_SpawnResources(void)
{
    int i, remainingAmount;

    for (i = 0; i < spawnResourcesLength; i++)
    {
        rs_SpawnResource(spawnResources[i].item, spawnResources[i].drop, 100, &(spawnResources[i].amount));
    }
}

// Spawn specific resource
void rs_SpawnResource(int item, int drop, int maxAmount, int *amount)
{
    int retries, x, y, i, id;

    int spawnAmount = maxAmount;
    if (spawnAmount > (*amount))
    {
        spawnAmount = (*amount);
    }

    for (i = 0; i < spawnAmount; i++)
    {
        // Check if max amount has been reached
        if (currentNumberOfContainers >= (kMaxContainers - 25000))
        {
            return;
        }

        // Calculate position
        retries = 0;
        x = 0;
        y = 0;

        while (retries < 10 && x == 0 && y == 0)
        {
            x = tb_Rnd(5, kMapWidth - 5);
            y = tb_Rnd(5, kMapHeight - 5);

            // Drop on specific tiles and not on container
            if (!(map[x][y] >= 256 && map[x][y] <= 263) || containerMap[x][y] != 0)
            {
                x = 0;
                y = 0;
                retries++;
            }
        }

        // Drop the item
        if (x != 0 && y != 0)
        {
            if (in_DropItem(0, drop, item, 1, x, y, 0, false, (char *)"") > 0)
            {
                id = containerMap[x][y];
                if (id != 0)
                {
                    (*amount)--;
                    containerSpawnType[id] = item;
                }
            }
        }
    }
}

void rs_ClearSpawnResourceContainer(int containerIndex)
{
    int i, item;

    item = containerSpawnType[containerIndex];
    if (item == 0)
    {
        return;
    }

    for (i = 0; i < spawnResourcesLength; i++)
    {
        if (spawnResources[i].item != item)
        {
            continue;
        }

        spawnResources[i].amount++;
        return;
    }
}

#endif

/*******************************************************************************
 * Initialise calendar
 ********************************************************************************/
void rs_InitCalendar(void)
{

    cycleDays[kWakingMoon] = 239;
    cycleDays[kGrowingMoon] = 250;
    cycleDays[kBleedingMoon] = 230;
    cycleDays[kRedMoon] = 242;
    cycleDays[kHarvestMoon] = 233;
    cycleDays[kDancingMoon] = 253;
    cycleDays[kLuckyMoon] = 232;
    cycleDays[kBlueMoon] = 249;
    cycleDays[kFightingMoon] = 230;
    cycleDays[kSleepingMoon] = 242;

    currentYear = currentCycle = currentCalDay = currentHour = currentMinute = 0;

    currentDate = 0;

#ifdef _SERVER
    fullMoon = false;
    threequartermoon = false;
    halfmoon = false;
    quartermoon = false;
    rs_GetCurrentCalendar();
#endif
}

/*******************************************************************************
 * Get current calendar
 ********************************************************************************/
void rs_GetCurrentCalendar(void)
{
    unsigned long calc;
    int cpt, totaldays = 0, cycle, cpt2, cpt3;
    UInt32 currentDate2;
#ifndef _SERVER
    UInt32 theTime, currentTime;
#endif

    UInt8 oldMinute = currentMinute;

    for (cpt = 0; cpt < kMooncycles; cpt++)
    {
        totaldays += cycleDays[cpt];
    }

#ifdef _SERVER
    unsigned long tempDate;
    GetDateTime(&tempDate); // Seconds since Mac epoch (January 1, 1904)
    // Subtract 556100 to set game Year 0 to a specific real-world date
    // Cast to UInt32 for network protocol compatibility (POMME uses unsigned long = 64-bit on LP64)
    currentDate = (UInt32)(tempDate - 556100);
#else
    if (currentDate == 0)
    {
        return;
    }

    currentTime = TickCount();
    theTime = currentTime - lastCalendarCheck;

    if (theTime < 60)
    {
        return;
    }

    theTime /= 60;
    currentDate += theTime;
    lastCalendarCheck = currentTime;

#endif
    currentDate2 = currentDate / 5; // Oberin minutes since Oberin year 0
    calc = currentDate2 / 1440; // Oberin days
    currentYear = calc / totaldays;
    calc %= totaldays; // Remaining days

    cpt = cycle = 0;

    while (true)
    {
        if (cpt + cycleDays[cycle] <= calc)
        {
            cpt += cycleDays[cycle];
            cycle++;
        }
        else
        {
            break;
        }
    }

    if (currentCycle != cycle)
    {
        currentCycle = cycle;
    }

    calc -= cpt;
    currentCalDay = calc + 1; // Days of the current cycle
    currentDate2 = currentDate / 5;
    currentDate2 -= (totaldays * currentYear * 1440);
    currentDate2 -= ((cpt + calc) * 1440);
    currentHour = currentDate2 / 60;
    currentMinute = currentDate2 % 60;

#ifdef _SERVER
    cpt3 = 0;
    cpt2 = cycleDays[currentCycle] / 8;

    while (cpt2 < currentCalDay)
    {
        cpt3++;
        cpt2 += cycleDays[currentCycle] / 8;
    }

    if (cpt3 == 4)
    {
        fullMoon = true;
    }
    else
    {
        fullMoon = false;
    }

    if (cpt3 == 3 || cpt3 == 5)
    {
        threequartermoon = true;
    }
    else
    {
        threequartermoon = false;
    }

    if (cpt3 == 2 || cpt3 == 6)
    {
        halfmoon = true;
    }
    else
    {
        halfmoon = false;
    }

    if (cpt3 == 1 || cpt3 == 7)
    {
        quartermoon = true;
    }
    else
    {
        quartermoon = false;
    }

    // Night
    if (currentHour < 4)
    {
        dayNight = 2;
    }
    // Dawn
    else if (currentHour < 7)
    {
        dayNight = 3;
    }
    // Day
    else if (currentHour < 19)
    {
        dayNight = 0;
    }
    // Dusk
    else if (currentHour < 22)
    {
        dayNight = 1;
    }
    // Night
    else
    {
        dayNight = 2;
    }
#endif

#ifndef _SERVERONLY
    if (currentMinute != oldMinute)
    {
        nw_SendCalendarRequest(); // Resynch
        gr_RenderCalendarWindow();
    }
#endif
}

#ifdef __cplusplus
}
#endif
