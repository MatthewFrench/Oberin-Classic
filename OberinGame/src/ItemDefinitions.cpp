// Shared item-definition writers. Keep index validation before every array access.
#include "Toolbox.h"
#include "Items.h"
#include "FileIO.h"

extern "C" {
extern UInt16 rareItem[kMaxRareItems];
extern int rareItemPtr;

void it_CreateItem(int item, int use, int type, int pictID, int weight, int price, int color, int param1, int param2, int parent) // server
{
    if (item < 0 || item >= kMaxItems)
    {
        fi_WriteToErrorLog("Out of Range - it_CreateItem");
        return;
    }

    if (parent < 0)
        parent = item;

    if (use == kBothHands)
    {
        use = kRightHand;
        itemList[item].twoHandItem = true;
    }
    else
        itemList[item].twoHandItem = false;
    itemList[item].useLocation = (UInt8)use;
    itemList[item].itemType = (UInt16)type;
    itemList[item].pictID = (UInt16)pictID;
    itemList[item].weight = (UInt8)weight;
    itemList[item].price = (UInt16)price;
    itemList[item].itemColor = (UInt8)color;

    if ((it_IsArmor(item, false)) || (it_IsClothing(item)))
    {
        itemList[item].armorRating = (UInt8)param1;
        itemList[item].dexPenalty = (UInt8)param2;
    }

    itemList[item].weaponRange = (UInt8)1;
    itemList[item].weaponSpeed = (UInt16)300;
    itemList[item].weaponDamage = (UInt8)3;
    itemList[item].useSkill = (UInt8)0;
    itemList[item].durability = (UInt8)20;
    itemList[item].parent = parent;
}

void it_CreateWeapon(int item, int use, int type, int pictID, int weight, int price, int range, int speed, int damage, int durability, int skill, long count, int parent, TBoolean metal) // server
{
    if (item < 0 || item >= kMaxItems)
    {
        fi_WriteToErrorLog("Out of Range - it_CreateWeapon");
        return;
    }

    if (count > 0 && (rareItemPtr < 0 || rareItemPtr >= kMaxRareItems))
    {
        fi_WriteToErrorLog("Out of Range - it_CreateWeapon rareItemPtr");
        return;
    }

    if (parent < 0)
        parent = item;

    if (use == kBothHands)
    {
        use = kRightHand;
        itemList[item].twoHandItem = true;
    }
    else
        itemList[item].twoHandItem = false;
    itemList[item].useLocation = (UInt8)use;
    itemList[item].itemType = (UInt16)type;
    itemList[item].pictID = (UInt16)pictID;
    itemList[item].weight = (UInt8)weight;
    itemList[item].price = (UInt16)price;
    itemList[item].itemColor = (UInt8)kNoColor;
    itemList[item].weaponRange = (UInt8)range;
    itemList[item].weaponSpeed = (UInt16)speed;
    itemList[item].weaponDamage = (UInt8)damage;
    itemList[item].useSkill = (UInt8)skill;
    itemList[item].durability = (UInt8)durability;
    itemList[item].desiredCount = count;
    itemList[item].parent = parent;
    itemList[item].metal = metal;

    if (count > 0)
    {
        rareItem[rareItemPtr] = item;
        rareItemPtr++;
    }
}

void it_Ingredients(int item, int skill, int skillLevel, int c1, int i1, int c2, int i2, int c3, int i3, int c4, int i4, int c5, int i5, int count)
{
    if (item < 0 || item >= kMaxItems)
    {
        fi_WriteToErrorLog("Out of Range - it_Ingredients");
        return;
    }

    itemList[item].makeSkill = (UInt8)skill;
    itemList[item].makeSkillLevel = (UInt8)skillLevel;
    itemList[item].makeCount = (UInt8)count;
    itemList[item].ingredientCount[0] = (UInt8)c1;
    itemList[item].ingredientID[0] = (UInt16)i1;
    itemList[item].ingredientCount[1] = (UInt8)c2;
    itemList[item].ingredientID[1] = (UInt16)i2;
    itemList[item].ingredientCount[2] = (UInt8)c3;
    itemList[item].ingredientID[2] = (UInt16)i3;
    itemList[item].ingredientCount[3] = (UInt8)c4;
    itemList[item].ingredientID[3] = (UInt16)i4;
    itemList[item].ingredientCount[4] = (UInt8)c5;
    itemList[item].ingredientID[4] = (UInt16)i5;
}

} // extern "C"
