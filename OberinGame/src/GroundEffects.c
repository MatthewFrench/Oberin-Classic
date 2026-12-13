//********************************************************************************/
//* INCLUDES
//********************************************************************************/
#include "GroundEffects.h"
#include "Toolbox.h"
#include "Creatures.h"
#include "Skills.h"
#include "FileIO.h"

#ifdef __cplusplus
extern "C" {
#endif

#ifdef _SERVER

//********************************************************************************/
//* GLOBAL GROUND EFFECT PROPERTIES
//********************************************************************************/
groundEffectContainerType** groundEffectContainer;  // Dynamically allocated 2D array

//********************************************************************************/
//* Initialise the ground effects
//********************************************************************************/
void ge_Initialise()
{
    int i, j, k;

    // Allocate 2D array dynamically to avoid ARM64 static data limits, this is massive and likely needs reduced or made in a better structure
    groundEffectContainer = (groundEffectContainerType**)malloc(kMapWidth * sizeof(groundEffectContainerType*));
    if (!groundEffectContainer) {
        fprintf(stderr, "FATAL: Cannot allocate ground effects row pointers\n");
        exit(1);
    }
    
    for (i = 0; i < kMapWidth; i++) {
        groundEffectContainer[i] = (groundEffectContainerType*)calloc(kMapHeight, sizeof(groundEffectContainerType));
        if (!groundEffectContainer[i]) {
            fprintf(stderr, "FATAL: Cannot allocate ground effects row %d\n", i);
            exit(1);
        }
    }

    for (i = 0; i < kMapWidth; i++)
    {
        for (j = 0; j < kMapHeight; j++)
        {
            groundEffectContainer[i][j].hasActiveEffects = false;

            for (k = 0; k < kMaxGroundEffectsPerTile; k++)
            {
                groundEffectContainer[i][j].groundEffects[k].type = kNoGroundEffect;
                groundEffectContainer[i][j].groundEffects[k].timer = 0;
            }
        }
    }
}

//********************************************************************************/
//* Verify if there is a ground effect
//* If there is none: do nothing
//* If there is one: execute the correct effect
//********************************************************************************/
TBoolean ge_HandlePossibleGroundEffect(int creatureIndex, unsigned long currentTime)
{
    // Get the row & column
    TBoolean died = false;
    int row = creature[creatureIndex].row;
    int col = creature[creatureIndex].col;
    int i;

    char temp[kStringLength], text[kStringLength];

    // Verify if there is in fact a ground effect at all
    if (groundEffectContainer[row][col].hasActiveEffects == false)
    {
        return false;
    }

    // Look what to do
    for (i = 0; i < kMaxGroundEffectsPerTile; i++)
    {
        TBoolean diedDuringEffect = false;

        // Execute logic based on type
        switch (groundEffectContainer[row][col].groundEffects[i].type)
        {
        case kGroundEffectLightningField:
            diedDuringEffect = ge_HandleLightningFieldGroundEffect(creatureIndex, row, col, i, currentTime);
            break;
        case kNoGroundEffect:
            break;
        default:
            groundEffectContainer[row][col].groundEffects[i].type = kNoGroundEffect;
            break;
        }

        // Verify if died
        if (diedDuringEffect == true && died == false)
        {
            died = true;
        }

        // Verify if cleanup
        if (groundEffectContainer[row][col].groundEffects[i].type != kNoGroundEffect && groundEffectContainer[row][col].groundEffects[i].finish <= currentTime)
        {
            ge_RemoveGroundEffect(row, col, i);
        }
    }

    return died;
}

TBoolean ge_HandleLightningFieldGroundEffect(int ci, int row, int col, int gei, unsigned long currentTime)
{
    double level = 0.0;
    double damage = 0.0;

    // Deal damage if time permits
    if (currentTime > groundEffectContainer[row][col].groundEffects[gei].timer && currentTime <= groundEffectContainer[row][col].groundEffects[gei].finish + 1)
    {
        if (creature[ci].playerIndex != 0)
        {
            level = sk_GetSkillLevel(player[creature[ci].playerIndex].skill[kResistingMagic].level);
            damage = ((90.0 - level) * creature[ci].strength) / 100.0;
            damage = damage / 18;

            // Increment timer
            groundEffectContainer[row][col].groundEffects[gei].timer = currentTime + 10;

            // Verify if dead
            if (creature[ci].hitPoints <= damage)
            {
                cr_Dead(ci);
                return true;
            }
            else
            {
                // Deal damage
                creature[ci].hitPoints -= damage;
            }
        }
        else if (creature[ci].npcIndex == 00 && creature[ci].master != 0)
        {
            level = creature[ci].level;
            damage = ((65.0 - level) * creatureInfo[creature[ci].id].maxHitPoints) / 100.0;
            damage = damage / 18;

            // Increment timer
            groundEffectContainer[row][col].groundEffects[gei].timer = currentTime + 10;

            // Verify if dead
            if (creature[ci].hitPoints <= damage)
            {
                cr_Dead(ci);
                return true;
            }
            else
            {
                // Deal damage
                creature[ci].hitPoints -= damage;
            }
        }
    }

    return false;
}

void ge_RemoveGroundEffect(int row, int col, int gei)
{
    // Init properties
    int i;
    TBoolean cleanup = true;

    // Set to type none
    groundEffectContainer[row][col].groundEffects[i].type = kNoGroundEffect;

    // Loop over
    for (i = 0; i < kMaxGroundEffectsPerTile; i++)
    {
        if (groundEffectContainer[row][col].groundEffects[i].type != kNoGroundEffect)
        {
            cleanup = false;
        }
    }

    // Set to inactive if necessary
    if (cleanup == true)
    {
        groundEffectContainer[row][col].hasActiveEffects = false;
    }
}

void ge_AddGroundEffect(int row, int col, int type, unsigned long length)
{
    int i;
    TBoolean addedGroundEffect = false;
    unsigned long currentTime = TickCount();

    char temp[kStringLength], text[kStringLength];

    for (i = 0; i < kMaxGroundEffectsPerTile; i++)
    {
        if (addedGroundEffect)
        {
            break;
        }

        if (groundEffectContainer[row][col].groundEffects[i].type == kNoGroundEffect)
        {
            addedGroundEffect = true;
            groundEffectContainer[row][col].groundEffects[i].type = type;
            groundEffectContainer[row][col].groundEffects[i].finish = currentTime + length;
            groundEffectContainer[row][col].groundEffects[i].timer = currentTime;

            break;
        }
    }

    if (addedGroundEffect == true && groundEffectContainer[row][col].hasActiveEffects == false)
    {
        groundEffectContainer[row][col].hasActiveEffects = true;
    }
}

#endif

#ifdef __cplusplus
}
#endif
