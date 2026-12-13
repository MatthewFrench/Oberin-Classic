//********************************************************************************/
//* INCLUDES
//********************************************************************************/
#include "CreatureSpecialAttacks.h"
#include "Globals.h"
#include "Toolbox.h"
#include "Creatures.h"
#include "CreatureTriggers.h"
#include "FileIO.h"
#include "Network.h"
#include "FX.h"
#include "GroundEffects.h"

#ifdef __cplusplus
extern "C" {
#endif

#ifdef _SERVER
    extern UInt16 creatureMap[kMapWidth][kMapHeight];
#endif

//********************************************************************************/
//* Lightning Field (Zephyr)
//********************************************************************************/
void cpa_StartLightningField(int ci, int cid, int j, unsigned long currentTime)
{
#ifdef _SERVER
    int cntRow;
    int cntCol;

    // Set properties
    creature[ci].triggers[j].executionTime = currentTime + 60; // 1 second time to get out
    creature[ci].currentTrigger = j;

    // Give warning to players
    pl_MakeSay(0, ci, true, (char *) "* Lightning gathers around the elemental, cackling in the air *");

#endif
}

void cpa_ExecuteLightningField(int ci, int cid, int j, unsigned long currentTime)
{
#ifdef _SERVER
    // Initialise properties
    int totalExecutionTime = 3 * 60;
    int cntRow;
    int cntCol;

    // Set the trigger properties
    creature[ci].triggers[j].finishTime = currentTime + totalExecutionTime;
    creature[ci].triggers[j].executed = true;

    // Start graphics
    fx_CreatureServerFX(ci, ci, kLightningField, totalExecutionTime, 0);

    // Add the ground effect
    for (cntRow = -2; cntRow < 3; cntRow++)
    {
        for (cntCol = -2; cntCol < 3; cntCol++)
        {
            // Calculate row & col
            int row = creature[ci].row + cntRow;
            int col = creature[ci].col + cntCol;

            // Verify corners
            if ((cntRow == 2 || cntRow == -2) && (cntCol == 2 && cntCol == -2))
            {
                continue;
            }

            // Verify map boundaries
            if (row < 0 || col < 0 || row >= kMapWidth || col >= kMapHeight)
            {
                continue;
            }

            ge_AddGroundEffect(row, col, kGroundEffectLightningField, totalExecutionTime);
        }
    }
#endif
}

//********************************************************************************/
//* Pull (Night Harpie)
//********************************************************************************/
void cpa_StartPull(int ci, int cid, int j, unsigned long currentTime)
{
#ifdef _SERVER

    // This is an instant attack, so simply execute it
    creature[ci].triggers[j].executionTime = currentTime + 1;
    creature[ci].currentTrigger = j;

#endif
}

void cpa_ExecutePull(int ci, int cid, int j, unsigned long currentTime)
{
#ifdef _SERVER
    int c2 = creature[ci].attackTarget;
    int range = creatureInfo[cid].attackRange / 2;
    int distance = 0;
    int attackTarget = 0;
    int row = 0;
    int col = 0;
    unsigned long paraTime = 0;

    // Set the trigger properties
    creature[ci].triggers[j].finishTime = currentTime + 1;
    creature[ci].triggers[j].executed = true;

    // Verify if we have a target
    if (c2 == 0)
    {
        return;
    }

    // Get target properties
    distance = cr_DistanceBetween(ci, c2);
    attackTarget = creature[c2].attackTarget;
    row = creature[c2].row;
    col = creature[c2].col;

    // Verify initial distance
    if (distance == 1)
    {
        return;
    }

    // Calculate range
    if (range < 2)
    {
        range = 2;
    }

    // Verify size & mobile
    if (creatureInfo[creature[c2].id].mobile == false || creatureInfo[creature[c2].id].size > 3)
    {
        return;
    }

    // Check distance
    distance--;
    if (distance < range)
    {
        range = distance;
    }

    // Calculate row & col
    switch (creature[ci].facing)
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

    // Start the graphics
    cr_ClearSpat(ci, true);
    fx_CreatureServerFX(ci, ci, kSpatSwordX, 120, 0);

    // Move
    cr_CreatureMoveTo(c2, row, col);
    creature[c2].attackTarget = attackTarget;

    // Paralyze
    paraTime = currentTime + 90;
    if (paraTime > creature[c2].paralyzed)
        creature[c2].paralyzed = paraTime;

    if (creature[c2].playerIndex != 0)
    {
        nw_SendDisplayMessage(creature[c2].playerIndex, kYouAreParalyzed);
    }

#endif
}

#ifdef __cplusplus
}
#endif
