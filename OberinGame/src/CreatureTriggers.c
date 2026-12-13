//********************************************************************************/
//* INCLUDES
//********************************************************************************/
#include "CreatureTriggers.h"
#include "Toolbox.h"
#include "Creatures.h"
#include "CreatureSpecialAttacks.h"
#include "FileIO.h"

#ifdef __cplusplus
extern "C" {
#endif

//********************************************************************************/
//* Initialises a specific creature info for its triggers
//********************************************************************************/
void crt_InitialiseCreatureInfoTriggers(int i)
{
    int j;

    for (j = 0; j < kMaxCreatureSpells; j++)
    {
        creatureInfo[i].triggers[j].attackId = 0;
        creatureInfo[i].triggers[j].type = kNoCreatureTriggerType;
        creatureInfo[i].triggers[j].minimumHealth = 0;
        creatureInfo[i].triggers[j].maximumHealth = 0;
        creatureInfo[i].triggers[j].chance = 0;
        creatureInfo[i].triggers[j].cooldown = 0;
        creatureInfo[i].triggers[j].continuous = false;
    }
}
#ifdef _SERVER
/********************************************************************************
* Initialises a specific creature using the creature info triggers
********************************************************************************/
void crt_InitialiseCreatureTriggers(int ci)
{
    // Init properties
    int cid = creature[ci].id;
    int j;

    // Set default trigger information
    creature[ci].currentTrigger = -1;

    // Set all triggers
    for (j = 0; j < kMaxCreatureSpells; j++)
    {
        switch (creatureInfo[cid].triggers[j].type)
        {
        case kCreatureTriggerHealth:
            creature[ci].triggers[j].health = tb_Rnd(creatureInfo[cid].triggers[j].minimumHealth, creatureInfo[cid].triggers[j].maximumHealth);
            creature[ci].triggers[j].executed = false;
            creature[ci].triggers[j].finished = false;

        case kCreatureTriggerTimedHealth:
            creature[ci].triggers[j].executed = false;
            creature[ci].triggers[j].finished = false;
            creature[ci].triggers[j].cooldown = 0;

        default:
            break;
        }
    }
}

/********************************************************************************
* Verify if any trigger should be executed
********************************************************************************/
TBoolean crt_HandleTriggers(int ci, unsigned long currentTime)
{
    // Initialise properties
    int cid = creature[ci].id;
    int j;

    char temp[kStringLength], text[kStringLength];

    // Verify if there is an active trigger already
    if (creature[ci].currentTrigger != -1)
    {
        return true;
    }

    // Verify if player
    if (creature[ci].playerIndex != 0)
    {
        return false;
    }

    // Loop over the triggers
    for (j = 0; j < kMaxCreatureSpells; j++)
    {
        switch (creatureInfo[cid].triggers[j].type)
        {
        case kCreatureTriggerHealth:
            // Verify if executed
            if (creature[ci].triggers[j].executed == true)
            {
                break;
            }

            // Verify health
            if (creature[ci].hitPoints <= creature[ci].triggers[j].health)
            {
                // Verify chance
                if (tb_Rnd(1, 100) <= creatureInfo[cid].triggers[j].chance || creatureInfo[cid].triggers[j].chance == 100)
                {
                    return crt_StartTriggeredAttack(ci, cid, j, currentTime);
                }
                else
                {
                    // Note there was a bug here where it was == true, changed to =
                    creature[ci].triggers[j].executed = true;
                    creature[ci].triggers[j].finished = true;
                }
            }
            break;

        case kCreatureTriggerTimedHealth:
            // Verify if executed
            if (creature[ci].triggers[j].executed == true)
            {
                break;
            }

            // Verify health
            if (creature[ci].hitPoints <= creatureInfo[cid].triggers[j].maximumHealth && creature[ci].hitPoints >= creatureInfo[cid].triggers[j].minimumHealth)
            {
                if (creature[ci].triggers[j].cooldown == 0)
                {
                    creature[ci].triggers[j].cooldown = currentTime + creatureInfo[cid].triggers[j].cooldown;
                }
                else if (currentTime >= creature[ci].triggers[j].cooldown)
                {
                    creature[ci].triggers[j].cooldown = currentTime + creatureInfo[cid].triggers[j].cooldown;

                    if (tb_Rnd(0, 100) < creatureInfo[cid].triggers[j].chance)
                    {
                        return crt_StartTriggeredAttack(ci, cid, j, currentTime);
                    }
                }
            }

        default:
            break;
        }
    }

    return false;
}

/*
 * Start a specific trigger
 */
TBoolean crt_StartTriggeredAttack(int ci, int cid, int j, unsigned long currentTime)
{
    switch (creatureInfo[cid].triggers[j].attackId)
    {
    case kCPALightningField:
        cpa_StartLightningField(ci, cid, j, currentTime);
        break;

    case kCPAPull:
        cpa_StartPull(ci, cid, j, currentTime);
        break;

    // Unknown - don't execute this again
    default:
        creature[ci].triggers[j].executed = true;
        creature[ci].triggers[j].finished = true;
        return false;
    }

    return true;
}

/********************************************************************************
* Initialises a specific creature using the creature info triggers
********************************************************************************/
void crt_HandleActiveTrigger(int ci, unsigned long currentTime)
{
    // Get base properties
    int cid = creature[ci].id;
    int j = creature[ci].currentTrigger;
    unsigned long executionTime = creature[ci].triggers[j].executionTime;
    unsigned long finishTime = creature[ci].triggers[j].finishTime;

    // Verify if need to execute
    if (currentTime >= executionTime && creature[ci].triggers[j].executed == false)
    {
        switch (creatureInfo[cid].triggers[j].attackId)
        {
        case kCPALightningField:
            cpa_ExecuteLightningField(ci, cid, j, currentTime);
            break;

        case kCPAPull:
            cpa_ExecutePull(ci, cid, j, currentTime);
            break;

        // Unrecognized behaviour
        default:
            crt_FinishTrigger(ci, cid, j, currentTime);
            break;
        }
    }

    // Verify if need to finish
    else if (currentTime >= finishTime && creature[ci].triggers[j].finished == false && creature[ci].triggers[j].executed == true)
    {
        crt_FinishTrigger(ci, cid, j, currentTime);
    }
}

void crt_FinishTrigger(int ci, int cid, int j, unsigned long currentTime)
{
    int i;

    // Set trigger props
    if (creatureInfo[cid].triggers[j].continuous == true)
    {
        creature[ci].triggers[j].executed = false;
        creature[ci].triggers[j].finished = false;
    }
    else
    {
        creature[ci].triggers[j].executed = true;
        creature[ci].triggers[j].finished = true;
    }

    creature[ci].currentTrigger = -1;

    // Reset some triggers that haven't been triggered yet
    for (i = 0; i < kMaxCreatureSpells; i++)
    {
        if (creature[ci].triggers[j].executed == true)
        {
            continue;
        }

        switch (creatureInfo[cid].triggers[i].type)
        {
        case kCreatureTriggerTimedHealth:
            creature[ci].triggers[j].cooldown = 0;
            break;
        default:
            break;
        }
    }

    // Set attack and movement time for creature
    creature[ci].nextAttackTime = currentTime + creatureInfo[cid].physicalAttackSpeed;
    creature[ci].nextMagicAttackTime = currentTime + creatureInfo[cid].magicalAttackSpeed;
    creature[ci].nextMoveTime = currentTime + creatureInfo[cid].speed;
}

/********************************************************************************
* Add a trigger to a specific creature
********************************************************************************/
void crt_AddCreatureInfoTrigger(int i, char *line)
{
    // Initialise properties
    int j;
    SInt32 type;
    SInt32 attackId;
    int index = -1;
    int start = 0;
    char temp[kStringLength];

    // Find the index
    for (j = 0; j < kMaxCreatureSpells; j++)
    {
        if (creatureInfo[i].triggers[j].type == kNoCreatureTriggerType && index == -1)
        {
            index = j;
        }
    }

    // Verify the index
    if (index == -1)
    {
        return;
    }

    // Find opening paranthesis
    start = fi_GetFirstOccurence(line, '(', 0);
    if (start == -1 || start + 1 >= strlen(line))
        return;
    start++;

    // Find the type
    start = fi_GetString(temp, line, start, ',') + 1;
    tb_StringToNum(temp, &type);
    if (start >= strlen(line))
        return;

    // Find the attack id
    start = fi_GetString(temp, line, start, ',') + 1;
    tb_StringToNum(temp, &attackId);
    if (start >= strlen(line))
        return;

    if ((int)type == kCreatureTriggerHealth)
        crt_AddCreatureInfoHealthTrigger(i, (int)attackId, start, index, line);
    else if ((int)type == kCreatureTriggerTimedHealth)
        crt_AddCreatureInfoTimedHealthTrigger(i, (int)attackId, start, index, line);
}

/*
 * Add a health trigger
 */
void crt_AddCreatureInfoHealthTrigger(int ci, int attackId, int start, int index, char *line)
{
    SInt32 minimumHealth, maximumHealth, chance;
    char temp[kStringLength];

    // Get minimum health
    start = fi_GetString(temp, line, start, ',') + 1;
    tb_StringToNum(temp, &minimumHealth);
    if (start >= strlen(line))
        return;

    // Get maximum health
    start = fi_GetString(temp, line, start, ',') + 1;
    tb_StringToNum(temp, &maximumHealth);
    if (start >= strlen(line))
        return;

    // Get chance
    start = fi_GetString(temp, line, start, ')') + 1;
    tb_StringToNum(temp, &chance);
    if (start >= strlen(line))
        return;

    // Set data
    creatureInfo[ci].triggers[index].type = kCreatureTriggerHealth;
    creatureInfo[ci].triggers[index].attackId = attackId;
    creatureInfo[ci].triggers[index].minimumHealth = (int)minimumHealth;
    creatureInfo[ci].triggers[index].maximumHealth = (int)maximumHealth;
    creatureInfo[ci].triggers[index].chance = (int)chance;
}

/*
 * Add a timed health trigger
 */
void crt_AddCreatureInfoTimedHealthTrigger(int ci, int attackId, int start, int index, char *line)
{
    SInt32 minimumHealth, maximumHealth, chance, cooldown;
    TBoolean continuous = false;
    char temp[kStringLength];

    // Get minimum health
    start = fi_GetString(temp, line, start, ',') + 1;
    tb_StringToNum(temp, &minimumHealth);
    if (start >= strlen(line))
        return;

    // Get maximum health
    start = fi_GetString(temp, line, start, ',') + 1;
    tb_StringToNum(temp, &maximumHealth);
    if (start >= strlen(line))
        return;

    // Get chance
    start = fi_GetString(temp, line, start, ',') + 1;
    tb_StringToNum(temp, &chance);
    if (start >= strlen(line))
        return;

    // Get cooldown
    start = fi_GetString(temp, line, start, ',') + 1;
    tb_StringToNum(temp, &cooldown);
    if (start >= strlen(line))
        return;

    // Get continuous
    start = fi_GetString(temp, line, start, ')') + 1;
    if (start >= strlen(line))
        return;

    if (strcmp(temp, "TRUE") == 0)
    {
        continuous = true;
    }

    // Set data
    creatureInfo[ci].triggers[index].type = kCreatureTriggerTimedHealth;
    creatureInfo[ci].triggers[index].attackId = attackId;
    creatureInfo[ci].triggers[index].minimumHealth = (int)minimumHealth;
    creatureInfo[ci].triggers[index].maximumHealth = (int)maximumHealth;
    creatureInfo[ci].triggers[index].chance = (int)chance;
    creatureInfo[ci].triggers[index].cooldown = (int)cooldown;
    creatureInfo[ci].triggers[index].continuous = continuous;
}
#endif

#ifdef __cplusplus
}
#endif
