#include "Inventory.h"
#include "Toolbox.h"
#include "Common.h"
#include "Creatures.h"
#include "Players.h"
#include "Graphics.h"
#include "Items.h"
#include "Shops.h"
#include "FileIO.h"
#include "Quest.h"
#include "Network.h"
#include "Npc.h"

#ifdef __cplusplus
extern "C" {
#endif

char questDescription[1024];
int questGold;
int questExperience;
int currentQuest;
int questItem;
int questCount;
questType quest[kMaxQuests];
int lastQuest;

extern int tbQuestWindow;
extern TBoolean windowVisible[kMaxWindows];
extern TBoolean canWalkOn[kMaxIcons];
extern UInt16 map[kMapWidth][kMapHeight];
extern TBoolean doorway[kMaxIcons];
extern TBoolean sign[kMaxIcons];

#ifdef _SERVER
// ----------------------------------------------------------------- //
int qu_GetQuestForSpawn(void)
// ----------------------------------------------------------------- //
{
    return (tb_Rnd(4000, lastQuest));
}

#endif

#ifdef _SERVER
// ----------------------------------------------------------------- //
void qu_SpawnQuest(void)
// ----------------------------------------------------------------- //
{
    int offRow;
    int offCol;
    int r;
    int row;
    int col;
    int timeToExitFunction = 0;

    while (timeToExitFunction < 1000)
    {
        timeToExitFunction++;
        r = tb_Rnd(1, 10);

        if (r == 1)
        {
            row = 2203;
            col = 1852;
        }
        else if (r == 2)
        {
            row = 2191;
            col = 1819;
        }
        else if (r == 3)
        {
            row = 2181;
            col = 1818;
        }
        else if (r == 4)
        {
            row = 2166;
            col = 1818;
        }
        else if (r == 5)
        {
            row = 2154;
            col = 1818;
        }
        else if (r == 6)
        {
            row = 2145;
            col = 1822;
        }
        else if (r == 7)
        {
            row = 2204;
            col = 1829;
        }
        else if (r == 8)
        {
            row = 2202;
            col = 1841;
        }
        else if (r == 9)
        {
            row = 2202;
            col = 1841;
        }
        else
        {
            row = 2153;
            col = 1868;
        }

        offRow = tb_Rnd(0, 20) - 10;

        offCol = tb_Rnd(0, 20) - 10;

        row = row + offRow;
        col = col + offCol;

        if ((canWalkOn[map[row][col]]) && (doorway[map[row][col]] == false) && (containerMap[row][col] == 0))
            if (in_DropItem(0, 1, qu_GetQuestForSpawn(), 1, row, col, 15, false, (char *) "") > 0)
                timeToExitFunction = 1000;
    }
}

#endif

#ifdef _SERVER
// ----------------------------------------------------------------- //
void qu_InitializeQuests(void)
// ----------------------------------------------------------------- //

{
    int i;

    for (i = 0; i < kMaxQuests; i++)
    {
        quest[i].active = false;
        quest[i].gold = 0;
        quest[i].itemID = 0;
        quest[i].itemCount = 0;
        quest[i].experience = 0;
        quest[i].npcGoal = 0;
        quest[i].itemGoal = 0;
        quest[i].itemCountGoal = 0;
        quest[i].description = 0;
        quest[i].id = 0;
    }

    for (i = 0; i < 7; i++)
        quest[i].active = true;
}

#endif

#ifdef _SERVER
// ----------------------------------------------------------------- //
void qu_SendQuestDescription(int p, int q)
// ----------------------------------------------------------------- //

{
    TBoolean found = false;
    char description[512];
    int d;

    if (q < 4000)
        return;

    q = q - 4000;

    strcpy(description, "");

    d = quest[q].description;

    //------------------------------------------------------------------------------

    if (d == 1) // --------------- rat hunt
        strcpy(description, "Giant rats have been spotted near the castle.  This infestation has put the castle food stores at risk.  The king as decreed that a bounty shall be paid to any holder of this scroll who aids in the extermination of these pests.  The reward will be paid upon delivering 15 rat tails to Oliver, the castle grounds keeper.");

    if (d == 2) // ---------------- lobster hunt
        strcpy(description, "The king's personal cook is preparing a lavish banquet for visiting dignitaries.  He needs 10 fresh lobsters for the banquet.  Deliver the lobsters to Baxter to collect the reward.");

    if (d == 3) // ---------------- scorpion stinger hunt
        strcpy(description, "Darious, owner of the town magic shop, is experimenting with new reagents.  He needs 15 scorpion stingers for his experiments.  The reward will be paid upon delivery.");

    if (d == 4) // ---------------- guard steak run
        strcpy(description, "The guard outpost north of town is running low on rations.  Deliver 15 cooked steaks to Brunius, the outpost leader.  The payment will be made upon delivery.");

    if (d == 5) // ---------------- leather hide
        strcpy(description, "Simon, the town tailor, has been chosen to sew a custom leather suit of armor for the king's personal guard.  He needs 5 leather hides.  The reward will be paid upon delivery.");

    if (d == 6) // ---------------- queens ruby
        strcpy(description, "A caravan transporting one of the Queen's prized rubies was highjacked by a band of Lizard Men.  It is suspected that the stolen ruby is somewhere with in the walls of the Lizard Stronghold.  Recover the jewel and return it to Colbert, the town jeweler, for the reward.");

    if (d == 7) // ---------------- holy dagger
        strcpy(description, "One of the king's high priests was attacked by a skeleton during a holy ritual in the cemetery.  The priest escaped unscathed, but his holy dagger was lost in the encounter.  The king has posted a reward for the dagger's return.  Bring it to Squire Gandar to collect the reward.");

    if (d == 8) // ---------------- freeble nails
        strcpy(description, "Freeble's provisioner shop is running low on nails.  He needs an additional 10 packs of nails.  The payment will be made upon delivery.");

    if (d == 9) // ---------------- freeble nails
        strcpy(description, "Freeble's provisioner shop is running low on mining axes.  He needs an additional 5 mining axes.  The payment will be made upon delivery.");

    if (d == 10) // ---------------- freeble nails
        strcpy(description, "Freeble's provisioner shop is running low on woodworking tools.  He needs an additional 5 sets of woodworking tools.  The payment will be made upon delivery.");

    if (d == 11) // ---------------- trince mining axe
        strcpy(description, "The Trince mining outpost has a shortage of mining axes.  They need an additional 10 mining axes delivered as soon as possible.  Deliver the shipment to Atter to collect the reward.");

    if (d == 12) // ---------------- trince coal
        strcpy(description, "The Trince mining outpost has a shortage of coal.  They need an additional 100 pieces of coal delivered as soon as possible.  Deliver the shipment to Mibble to collect the reward.");

    if (d == 13) // ---------------- skeleton hunt
        strcpy(description, "Hordes of skeletons have been spotted near the cemetery.  These unholy creatures are spreading fear and terror throughout the countryside.  The king has decreed that a bounty shall be paid upon delivery of 10 skeleton skulls to Squire Gandar.");

    if (d == 14) // ---------------- skeleton hunt
        strcpy(description, "Brenius the armorer is experimenting with new materials.  He needs 20 dragon scales to further his experiments.  The reward will be paid upon delivery of the scales.");

    if (d == 15) // ---------------- greater heal potion
        strcpy(description, "The king's guard needs 5 greater heal potions for an upcoming expedition.  Deliver the potions to Squire Gandar for payment.");

    if (d == 16) // ---------------- greature detoxify potion
        strcpy(description, "The king's guard needs 5 greater detoxify potions for an upcoming expedition.  Deliver the potions to Squire Gandar for payment.");

    if (d == 17) // ---------------- gaper stalk
        strcpy(description, "Vacken the alchemist is developing a new healing solution.  He is in dire need of 10 gaper stalks.  The reward will be paid upon delivery.");

    if (d == 18) // ---------------- Fur
        strcpy(description, "The king is sponsoring an expedition to the arctic region.  The group will need 10 furs to }ure the cold.  Deliver the furs to Gandar for payment.");

    if (d == 19) // ---------------- main town spice run
        strcpy(description, "A sack of rare spice needs to be picked up from the island town of Carth.  The spice can be purchased at the Carth provisioner shop.  Deliver the shipment to Grifon the dockworker for payment.");

    if (d == 20) // ---------------- mince spice run
        strcpy(description, "A sack of rare spice needs to be picked up from the island town of Carth and delivered to Mince.  The spice can be purchased at the Carth provisioner shop.  Deliver the shipment to Hathen the dockworker for payment.");

    if (d == 21) // ---------------- tome
        strcpy(description, "Rumors abound of an ancient tome of knowledge.  The king's scholars feel that much can be learned from this tome, if in fact, it does exist.  The king has posted a generous reward to anyone who brings the tome to Gais, the town librarian.");

    if (d == 22) // ---------------- ice crystal
        strcpy(description, "The king is seeking to expand his prized ice crystal collection.  He is offering a generous reward to anyone who can retrieve an ice crystal from the ice dungeon and return it to Colbert, the town jeweler.");

    //------------------------------------------------------------------------------

    if (strcmp(description, "") != 0)
        nw_SendQuestDescription(p, quest[q].gold, quest[q].experience, quest[q].itemID, quest[q].itemCount, description);
}

#endif

#ifdef _SERVER
// ----------------------------------------------------------------- //
int qu_QuestComplete(int p, int theNPC, int item, int count)
// ----------------------------------------------------------------- //

{
    int goldReward = 0;
    int goldAdded = 0;
    int itemReward = 0;
    int itemsAdded = 0;
    int itemCount = 0;
    int theQuest = 0;
    int gold1;
    int gold2;
    int questSlot;
    // int         experience;
    float shareGold;
    float shareExperience;
    float shareItem;
    float split;
    int theFriend[17];
    int fPtr;
    int i;
    int j;
    int experienceReward;
    float shareGoldRoundOff;
    float shareExperienceRoundOff;
    float shareItemRoundOff;

    // ------ search for quest completed ---------

    if (in_CanGroup(item))
    {
        questSlot = 0;

        for (i = 0; i < kMaxQuests; i++)
            if (quest[i].active)
                if (theNPC == quest[i].npcGoal)
                    if (item == quest[i].itemGoal)
                        if (count == quest[i].itemCountGoal)
                        {
                            questSlot = in_GetSlotOf_s(player[p].creatureIndex, (i + 4000));

                            if (questSlot > 0)
                            {
                                theQuest = i + 4000;
                                break;
                            }
                        }
    }
    else
    {
        questSlot = 0;

        for (i = 0; i < kMaxQuests; i++)
            if (quest[i].active)
                if (theNPC == quest[i].npcGoal)
                    if (item == quest[i].itemGoal)
                    {
                        questSlot = in_GetSlotOf_s(player[p].creatureIndex, (i + 4000));

                        if (questSlot > 0)
                        {
                            theQuest = i + 4000;
                            break;
                        }
                    }
    }

    // ----------------------------------

    if (theQuest == 0)
        return (theQuest);

    nw_SendDisplayMessage(p, kQuestFinished);

    goldReward = quest[theQuest - 4000].gold;

    itemReward = quest[theQuest - 4000].itemID;

    itemCount = quest[theQuest - 4000].itemCount;

    experienceReward = quest[theQuest - 4000].experience;

    // in_RemoveFromInventorySlot(p, questSlot, 1);
    in_RemoveFromInventorySlot(player[p].creatureIndex, questSlot, 1); // 018

    nw_SendToClientDropFromInventorySlot(p, kNoMessage, questSlot, 1, 0);

    // ----------------------------------

    if (theQuest == 0)
        return (theQuest);

    shareGold = goldReward;

    shareExperience = experienceReward;

    if (in_CanGroup(itemReward))
        shareItem = itemCount;
    else
        shareItem = 1;

    split = 1;

    for (i = 0; i < 17; i++)
        theFriend[i] = 0;

    theFriend[0] = p;

    fPtr = 1;

    if (player[p].sharing)
    {
        for (i = 1; i < kMaxPlayers; i++)
            if (player[i].online)
                if (player[i].stealth == false)
                    for (j = 0; j < 16; j++)
                        if (strcmp(player[p].friendName[j], player[i].playerNameLC) == 0)
                            if (strcmp(player[p].friendName[j], player[p].playerNameLC) != 0)
                            {
                                nw_SendDisplayMessage(i, kQuestFinished);
                                theFriend[fPtr] = i;
                                fPtr++;
                                split++;
                            }
    }

    shareGold = tb_Trunc(shareGold / split);

    shareExperience = tb_Trunc(shareExperience / split);
    shareItem = tb_Trunc(shareItem / split);

    shareGoldRoundOff = goldReward - (shareGold * split);
    shareExperienceRoundOff = experienceReward - (shareExperience * split);
    shareItemRoundOff = itemCount - (shareItem * split);

    // ------- Send reward -------

    // -------------------- divy up gold

    if (goldReward < split) // not enough gold to split
    {
        if (goldReward > 0)
        {
            goldAdded = in_AddGoldtoInventory(player[p].creatureIndex, goldReward);

            if (goldAdded > 0)
            {
                in_SetGoldTotal(goldAdded, &gold1, &gold2);
                nw_SendGoldAdd(p, kRewardItem, 0, gold1, gold2);
            }
        }
    }
    else
    {
        for (i = 0; i < 17; i++)
            if (theFriend[i] != 0)
            {
                goldReward = shareGold;

                if (i == 0)
                    goldReward = goldReward + shareGoldRoundOff;

                if (goldReward > 0)
                {
                    goldAdded = in_AddGoldtoInventory(player[theFriend[i]].creatureIndex, goldReward);

                    if (goldAdded > 0)
                    {
                        in_SetGoldTotal(goldAdded, &gold1, &gold2);
                        nw_SendGoldAdd(theFriend[i], kRewardItem, 0, gold1, gold2);
                    }
                }
            }
    }

    // -------------------- divy up experience points
    if (experienceReward < split) // not enough exp to split
    {
        player[theFriend[i]].title = player[theFriend[i]].title + experienceReward;
    }
    else
    {
        for (i = 0; i < 17; i++)
            if (theFriend[i] != 0)
            {
                player[theFriend[i]].title = player[theFriend[i]].title + shareExperience;

                if (i == 0)
                    player[theFriend[i]].title = player[theFriend[i]].title + shareExperienceRoundOff;
            }
    }

    // --------------------  divy up items
    if ((in_CanGroup(itemReward) == false) || (itemCount < split)) // single non groupable item or less than split
    {
        itemsAdded = in_AddtoInventory(player[p].creatureIndex, itemReward, itemCount);

        if (itemsAdded > 0)
            nw_SendInventoryAdd(p, itemReward, itemsAdded, kRewardItem, 0);
    }
    else
    {
        for (i = 0; i < 17; i++)
            if (theFriend[i] != 0)
            {
                if (i == 0)
                    itemsAdded = in_AddtoInventory(player[theFriend[i]].creatureIndex, itemReward, (shareItem + shareItemRoundOff));
                else
                    itemsAdded = in_AddtoInventory(player[theFriend[i]].creatureIndex, itemReward, shareItem);

                if (itemsAdded > 0)
                    nw_SendInventoryAdd(theFriend[i], itemReward, itemsAdded, kRewardItem, 0);
            }
    }

    // --------------------------

    // qu_SpawnQuest();

    return (theQuest);
}

#endif

// ----------------------------------------------------------------- //
void qu_GetQuestDescription(int q) // client
// ----------------------------------------------------------------- //
{
    currentQuest = q;
    strcpy(questDescription, "");

    // if (!fi_ReadQuestFile(currentQuest, &questGold, &questExperience, &questItem, &questCount, questDescription))
    {
        strcpy(questDescription, "");
        questGold = 0;
        questExperience = 0;
        questItem = 0;
        questCount = 0;
        // nw_SendRequestQuestDescription(currentQuest);
    }

    gr_OpenFloatingWindow(tbQuestWindow);

    windowVisible[kQuestWindow] = true;
    UpdateEvent(tbQuestWindow);
}

#ifdef __cplusplus
}
#endif
