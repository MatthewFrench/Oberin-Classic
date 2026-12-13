//********************************************************************************/
//* INCLUDES
//********************************************************************************/
#include "Inventory.h"
#include "Toolbox.h"
#include "Common.h"
#include "Creatures.h"
#include "Players.h"
#include "Graphics.h"
#include "Items.h"
#include "CustomTrades.h"
#include "FileIO.h"
#include "Npc.h"
#include "Network.h"

#ifdef __cplusplus
extern "C" {
#endif

#ifdef _SERVER
extern UInt16 creatureMap[kMapWidth][kMapHeight];
#endif

//********************************************************************************/
//* GLOBAL CUSTOM TRADE PROPERTIES
//********************************************************************************/
customTradeType customTrades[kMaxCustomTrades];
customTradeForetellerType customTradeForetellers[kMaxCustomTrades];

customTradeType localCustomTrade;
customTradeForetellerType localCustomTradeForeteller;

//********************************************************************************/
//* Clear all the local data
//********************************************************************************/
void ct_ClearClientContents(void)
{
    // Clear trade
    localCustomTrade.type = kCustomTradeNone;
    strcpy(localCustomTrade.name, "");

    // Clear foreteller
    localCustomTradeForeteller.cost = 0;
}

//********************************************************************************/
//* Verify the trades
//********************************************************************************/
void ct_VerifyTrades(void)
{
    int i;

    for (i = 0; i < kMaxCustomTrades; i++)
    {
        if (customTrades[i].type == kCustomTradeForeteller)
        {
            if (customTradeForetellers[i].cost == 0)
            {
                // Todo: Double check this is correct, it was ==
                customTrades[i].type = kCustomTradeNone;
            }
        }
        else if (customTrades[i].type != kCustomTradeExchangeOldRings)
        {
            // Todo: Double check this is correct, it was ==
            customTrades[i].type = kCustomTradeNone;
        }
    }
}

//********************************************************************************/
//* Add a foreteller
//********************************************************************************/
TBoolean ct_AddForeTeller(int id, UInt32 cost, char messages[33][kStringLength])
{
    // Initialise props
    int i;

    // Verify type
    if (customTrades[id].type != kCustomTradeForeteller)
    {
        return false;
    }

    // Set cost
    customTradeForetellers[id].cost = cost;

    // Set messages
    for (i = 0; i < 33; i++)
    {
        strcpy(customTradeForetellers[id].messages[i], messages[i]);
    }

    return true;
}

#ifdef _SERVER
//********************************************************************************/
//* Clear all the items in the custom trades container
//********************************************************************************/
void ct_ClearCustomTrades()
{
    // Do the same logic as initialising the custom trades
    ct_InitializeCustomTrades();
}

//********************************************************************************/
//* Initialise the custom trades container
//********************************************************************************/
void ct_InitializeCustomTrades()
{
    // Initialise properties
    int i;
    int j;

    // Loop over all the custom trades
    for (i = 0; i < kMaxCustomTrades; i++)
    {
        // Clear trade
        strcpy(customTrades[i].name, "");
        customTrades[i].type = kCustomTradeNone;

        // Clear foreteller
        customTradeForetellers[i].cost = 0;
        for (j = 0; j < 33; j++)
        {
            strcpy(customTradeForetellers[i].messages[j], "");
        }
    }
}

//********************************************************************************/
//* Verify wether we're standing next to a trader or not
//********************************************************************************/
TBoolean ct_StandingNextToTrader(int i)
{
    // Initialise properties
    int j;
    int row;
    int col;
    char trader[kNPCNameLength];
    char text[kStringLength];
    char temp[kStringLength];

    // Find the position
    row = creature[player[i].creatureIndex].row;
    col = creature[player[i].creatureIndex].col;

    // Initialise the name
    strcpy(trader, "");

    // Find the trader name by position
    if ((creature[creatureMap[row - 1][col - 1]].npcIndex != 0))
        strcpy(trader, npc[creature[creatureMap[row - 1][col - 1]].npcIndex].name);

    if ((creature[creatureMap[row - 1][col]].npcIndex != 0))
        strcpy(trader, npc[creature[creatureMap[row - 1][col]].npcIndex].name);

    if ((creature[creatureMap[row - 1][col + 1]].npcIndex != 0))
        strcpy(trader, npc[creature[creatureMap[row - 1][col + 1]].npcIndex].name);

    if ((creature[creatureMap[row][col - 1]].npcIndex != 0))
        strcpy(trader, npc[creature[creatureMap[row][col - 1]].npcIndex].name);

    if ((creature[creatureMap[row][col + 1]].npcIndex != 0))
        strcpy(trader, npc[creature[creatureMap[row][col + 1]].npcIndex].name);

    if ((creature[creatureMap[row + 1][col - 1]].npcIndex != 0))
        strcpy(trader, npc[creature[creatureMap[row + 1][col - 1]].npcIndex].name);

    if ((creature[creatureMap[row + 1][col]].npcIndex != 0))
        strcpy(trader, npc[creature[creatureMap[row + 1][col]].npcIndex].name);

    if ((creature[creatureMap[row + 1][col + 1]].npcIndex != 0))
        strcpy(trader, npc[creature[creatureMap[row + 1][col + 1]].npcIndex].name);

    // Verify if a name was found
    if (strcmp(trader, "") == 0)
    {
        return false;
    }

    // If trader found, loop over the custom trades to see if one was found
    for (j = 0; j < kMaxCustomTrades; j++)
    {
        if (customTrades[j].type == kCustomTradeForeteller || customTrades[j].type == kCustomTradeExchangeOldRings)
        {
            if (strcmp(trader, customTrades[j].name) == 0)
            {
                return true;
            }
        }
    }

    return false;
}

//********************************************************************************/
//* Get the custom trade by player id (Server)
//********************************************************************************/
int ct_GetCustomTradeIndex(int playerId)
{

    // Properties
    int j;
    char trader[kNPCNameLength];
    int row = creature[player[playerId].creatureIndex].row;
    int col = creature[player[playerId].creatureIndex].col;

    // Find the trader name by position
    if ((creature[creatureMap[row - 1][col - 1]].npcIndex != 0))
        strcpy(trader, npc[creature[creatureMap[row - 1][col - 1]].npcIndex].name);

    if ((creature[creatureMap[row - 1][col]].npcIndex != 0))
        strcpy(trader, npc[creature[creatureMap[row - 1][col]].npcIndex].name);

    if ((creature[creatureMap[row - 1][col + 1]].npcIndex != 0))
        strcpy(trader, npc[creature[creatureMap[row - 1][col + 1]].npcIndex].name);

    if ((creature[creatureMap[row][col - 1]].npcIndex != 0))
        strcpy(trader, npc[creature[creatureMap[row][col - 1]].npcIndex].name);

    if ((creature[creatureMap[row][col + 1]].npcIndex != 0))
        strcpy(trader, npc[creature[creatureMap[row][col + 1]].npcIndex].name);

    if ((creature[creatureMap[row + 1][col - 1]].npcIndex != 0))
        strcpy(trader, npc[creature[creatureMap[row + 1][col - 1]].npcIndex].name);

    if ((creature[creatureMap[row + 1][col]].npcIndex != 0))
        strcpy(trader, npc[creature[creatureMap[row + 1][col]].npcIndex].name);

    if ((creature[creatureMap[row + 1][col + 1]].npcIndex != 0))
        strcpy(trader, npc[creature[creatureMap[row + 1][col + 1]].npcIndex].name);

    // Verify if a name was found
    if (strcmp(trader, "") == 0)
    {
        return -1;
    }

    // If trader found, loop over the custom trades to see if one was found
    for (j = 0; j < kMaxCustomTrades; j++)
    {
        if (customTrades[j].type == kCustomTradeForeteller || customTrades[j].type == kCustomTradeExchangeOldRings)
        {
            if (strcmp(trader, customTrades[j].name) == 0)
            {
                return j;
            }
        }
    }

    return -1;
}

#endif

#ifdef __cplusplus
}
#endif