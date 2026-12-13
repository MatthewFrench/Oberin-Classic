// Exercise the production shop logic without starting a server or creating
// network connections. Only time, randomness and outbound notifications are
// supplied by this harness.
#if defined(_WIN32)
#ifndef NOGDI
#define NOGDI
#endif
#ifndef NOUSER
#define NOUSER
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#endif

#include <catch2/catch_test_macros.hpp>
#include <cstring>
#include <utility>
#include <vector>

#include "Creatures.h"
#include "Inventory.h"
#include "Items.h"
#include "Npc.h"
#include "Players.h"
#include "Shops.h"

namespace
{
UInt32 now = 100;
unsigned int randomValue = 0;
std::vector<std::pair<int, char>> notifications;
}

extern "C" {
creatureType creature[kMaxCreatures];
playerType player[kMaxPlayers];
UInt16 creatureMap[kMapWidth][kMapHeight];
TRect bankRect[kMaxBanks];
npcType npc[kMaxNPCs];
itemType itemList[kMaxItems];

// COFF linkers resolve these unused Shops.c dependencies before discarding
// their functions. A call would mean the tested refresh path has changed.
TBoolean in_CanGroup(int)
{
    FAIL("Shop rotation unexpectedly queried item grouping");
    return false;
}

void fi_WriteToErrorLog(const char*)
{
    FAIL("Shop rotation unexpectedly wrote an error log");
}

UInt32 TickCount()
{
    return now;
}

unsigned int oberin_Random()
{
    return randomValue;
}

void nw_SendShopContents(int index)
{
    notifications.emplace_back(index, 'b');
}

void nw_SendSellList(int index)
{
    notifications.emplace_back(index, 's');
}
}

extern "C" unsigned long nextInventoryRotate;

namespace
{
struct ShopFixture
{
    ShopFixture()
    {
        now = 100;
        randomValue = 0;
        nextInventoryRotate = 1000;
        notifications.clear();
        std::memset(shop, 0, sizeof(shop));
        std::memset(shopRect, 0, sizeof(shopRect));
        std::memset(bankRect, 0, sizeof(bankRect));
        // Only these creatures become humans. The real shop logic scans the
        // player-reserved creature indexes, and accesses player slots for them.
        for (int i = 1; i <= 4; ++i)
        {
            creature[i] = {};
            player[i] = {};
            player[i].creatureIndex = i;
            creature[i].id = kHuman;
        }
        shopRect[1] = {20, 10, 30, 15};
        shopRect[2] = {40, 30, 50, 35};
        bankRect[0] = {70, 70, 80, 80};
        creature[1].row = 12;
        creature[1].col = 22;
        creature[2].row = 32;
        creature[2].col = 42;
        creature[3].row = 60;
        creature[3].col = 60;
        creature[3].id = kGreyWolf;
        creature[4].row = 75;
        creature[4].col = 75;
        for (int index = 1; index <= 2; ++index)
        {
            // Three always-available items avoid probabilistic retries.
            for (int slot = 1; slot <= 3; ++slot)
            {
                shop[index][slot].itemID = static_cast<UInt16>(slot);
                shop[index][slot].availibility = 100;
                shop[index][slot].transactions = kBuyAndSell;
            }
            shop[index][4].itemID = 4;
            shop[index][4].availibility = 100;
            shop[index][4].transactions = kSellOnly;
            shop[index][5].itemID = 5;
            shop[index][5].availibility = 100;
            shop[index][5].transactions = kBuyOnly;
            shop[index][6].itemID = 6;
            shop[index][6].availibility = 0;
            shop[index][6].transactions = kBuyAndSell;
        }
    }

    void checkRefreshed()
    {
        const std::vector<std::pair<int, char>> expected = {{1, 'b'}, {1, 's'}, {2, 'b'}, {2, 's'}};
        CHECK(notifications == expected);
        CHECK(nextInventoryRotate > now);
        for (int index = 1; index <= 2; ++index)
        {
            CHECK(shop[index][1].forSale);
            CHECK(shop[index][1].willBuy);
            CHECK(shop[index][4].forSale);
            CHECK_FALSE(shop[index][4].willBuy);
            CHECK_FALSE(shop[index][5].forSale);
            CHECK(shop[index][5].willBuy);
            CHECK_FALSE(shop[index][6].forSale);
            CHECK_FALSE(shop[index][6].willBuy);
        }
    }
};
}

TEST_CASE("Explicit shop refresh updates both lists for each shop and skips bank visitors and creatures", "[oberin][shop][behavior]")
{
    ShopFixture fixture;
    sh_RefreshShopInventoryNow();
    fixture.checkRefreshed();
}

TEST_CASE("Scheduled shop rotation respects its deadline and clears stale stock", "[oberin][shop][behavior]")
{
    ShopFixture fixture;
    shop[1][6].forSale = true;
    shop[1][6].willBuy = true;
    sh_RotateShopInventory();
    CHECK(notifications.empty());
    CHECK(shop[1][6].forSale);
    CHECK(shop[1][6].willBuy);
    CHECK(nextInventoryRotate == 1000);

    now = 1001;
    sh_RotateShopInventory();
    fixture.checkRefreshed();
    notifications.clear();
    sh_RotateShopInventory();
    CHECK(notifications.empty());
}
