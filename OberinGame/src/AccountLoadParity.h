// Shared account-load parity rules.
// Keeps JSON and legacy account logon paths aligned on the same runtime-state
// validation and normalization semantics.

#ifndef OBERIN_ACCOUNT_LOAD_PARITY_H
#define OBERIN_ACCOUNT_LOAD_PARITY_H

#include <stdio.h>
#include <string.h>

#include "Players.h"
#include "Creatures.h"
#include "Items.h"
#include "Inventory.h"
#include "Skills.h"
#include "Toolbox.h"

#ifdef __cplusplus
extern "C" {
#endif

extern int maxSkillLevel[7][kMaxSkills];

static inline void alp_SetLoadError(char errorMessage[kStringLength], const char* message)
{
    if (errorMessage == NULL)
    {
        return;
    }

    if (message == NULL)
    {
        errorMessage[0] = '\0';
        return;
    }

    snprintf(errorMessage, kStringLength, "%s", message);
}

static inline void alp_ApplyCategoryRuntimeFlags(playerType* player)
{
    player->noTrack = false;
    player->stealth = false;

    if (player->category == 4 || player->category == 5)
    {
        player->noTrack = true;
    }

    if (player->category != 0 && player->category != 8)
    {
        player->stealth = true;
    }
}

static inline void alp_TruncateLegacyField(char* value, size_t maxChars)
{
    if (value == NULL)
    {
        return;
    }

    if (strlen(value) > maxChars)
    {
        value[maxChars] = '\0';
    }
}

static inline int alp_GetDurabilityMaxCount(UInt16 itemID)
{
    if (itemDurabilitySettings[itemID].maxDurability == -1)
    {
        return 255;
    }

    return itemDurabilitySettings[itemID].maxDurability + 1 + itemDurabilitySettings[itemID].maxDurabilityGM;
}

static inline void alp_NormalizeItemSlot(inventoryType* slot, int slotIndex)
{
    if (slot == NULL || slotIndex <= 0)
    {
        return;
    }

    if (slot->itemID == 0)
    {
        slot->itemCount = 0;
    }
}

static inline void alp_NormalizePetSlot(playerType* player, int petIndex)
{
    if (player == NULL)
    {
        return;
    }

    player->pet[petIndex] = 0;

    if (player->petType[petIndex] == 0)
    {
        player->petInStable[petIndex] = false;
        player->petExperience[petIndex] = 0;
        snprintf(player->petName[petIndex], sizeof(player->petName[petIndex]), "%s", "None");
        return;
    }

    player->petInStable[petIndex] = true;

    if (strlen(player->petName[petIndex]) >= 15)
    {
        snprintf(player->petName[petIndex], sizeof(player->petName[petIndex]), "%s", "None");
    }
}

static inline TBoolean alp_ApplyLegacyLoadParity(playerType* player,
                                                 creatureType* creature,
                                                 char errorMessage[kStringLength])
{
    int skillIndex;
    int itemIndex;
    int petIndex;

    alp_SetLoadError(errorMessage, "");

    if (player == NULL || creature == NULL)
    {
        alp_SetLoadError(errorMessage, "Invalid account load state.");
        return false;
    }

    alp_TruncateLegacyField(player->playerName, 14);
    alp_TruncateLegacyField(player->playerNameTemp, 14);
    alp_TruncateLegacyField(player->guildName, 20);
    alp_TruncateLegacyField(player->titleCustom, 20);

    if (creature->row > kMapHeight)
    {
        alp_SetLoadError(errorMessage, "Corrupt row location");
        return false;
    }

    if (creature->col > kMapWidth)
    {
        alp_SetLoadError(errorMessage, "Corrupt col location");
        return false;
    }

    if (player->gender > 1)
    {
        alp_SetLoadError(errorMessage, "Corrupt gender");
        return false;
    }

    if (player->dead > 1)
    {
        alp_SetLoadError(errorMessage, "Corrupt dead field");
        return false;
    }

    if (creature->skinTone <= 0 || creature->skinTone >= kSkinToneLimit)
    {
        creature->skinTone = kSkinToneWhite;
    }

    if (player->hairColor == 99)
    {
        const int randomHairColor = tb_Rnd(1, 3);
        if (randomHairColor == 1)
        {
            player->hairColor = kBlack;
        }
        else if (randomHairColor == 2)
        {
            player->hairColor = kBrown;
        }
        else
        {
            player->hairColor = kYellow;
        }
    }

    alp_ApplyCategoryRuntimeFlags(player);

    for (petIndex = 0; petIndex < kMaxPets; ++petIndex)
    {
        alp_NormalizePetSlot(player, petIndex);
    }

    if ((player->category == 0 || player->category == 8) &&
        player->characterClass > 0 &&
        player->characterClass < 7)
    {
        for (skillIndex = 0; skillIndex < kMaxSkills; ++skillIndex)
        {
            if (player->skill[skillIndex].level > 0 &&
                sk_GetSkillLevel(player->skill[skillIndex].level) > maxSkillLevel[player->characterClass][skillIndex])
            {
                int currentMax = maxSkillLevel[player->characterClass][skillIndex];
                player->skill[skillIndex].level = 100;

                for (itemIndex = 2; itemIndex < currentMax; ++itemIndex)
                {
                    player->skill[skillIndex].level *= 2;
                }

                player->skill[skillIndex].level--;
            }
        }
    }

    for (itemIndex = 1; itemIndex < kMaxInventorySize; ++itemIndex)
    {
        alp_NormalizeItemSlot(&(creature->inventory[itemIndex]), itemIndex);

        if (in_CanGroup(creature->inventory[itemIndex].itemID))
        {
            if (creature->inventory[itemIndex].itemCount > kMaxInventoryItemCount)
            {
                creature->inventory[itemIndex].itemCount = kMaxInventoryItemCount;
            }
        }
        else if (creature->inventory[itemIndex].itemCount > alp_GetDurabilityMaxCount(creature->inventory[itemIndex].itemID))
        {
            creature->inventory[itemIndex].itemCount = alp_GetDurabilityMaxCount(creature->inventory[itemIndex].itemID);
        }
    }

    for (itemIndex = 1; itemIndex < kMaxInventorySize; ++itemIndex)
    {
        alp_NormalizeItemSlot(&(player->bank[itemIndex]), itemIndex);

        if (in_CanGroup(player->bank[itemIndex].itemID))
        {
            if (player->bank[itemIndex].itemCount > kMaxInventoryItemCount)
            {
                player->bank[itemIndex].itemCount = kMaxInventoryItemCount;
            }
        }
        else if (player->bank[itemIndex].itemCount > alp_GetDurabilityMaxCount(player->bank[itemIndex].itemID))
        {
            player->bank[itemIndex].itemCount = alp_GetDurabilityMaxCount(player->bank[itemIndex].itemID);
        }
    }

    for (itemIndex = 1; itemIndex < 13; ++itemIndex)
    {
        int expectedLocation;
        UInt16 armedSlot;

        if (player->arm[itemIndex] == 0)
        {
            continue;
        }

        armedSlot = player->arm[itemIndex];
        if (armedSlot >= kMaxInventorySize)
        {
            player->arm[itemIndex] = 0;
            continue;
        }

        expectedLocation = itemIndex;
        if (expectedLocation == kLeftFinger)
        {
            expectedLocation = kRightFinger;
        }

        if (itemList[creature->inventory[armedSlot].itemID].useLocation != expectedLocation)
        {
            player->arm[itemIndex] = 0;
        }
    }

    return true;
}

#ifdef __cplusplus
}
#endif

#endif
