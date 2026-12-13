// Exercise the production definition writers with isolated item tables.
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
#include <climits>
#include <cstring>
#include <string>
#include <vector>

#include "Toolbox.h"
#include "Items.h"

namespace
{
std::vector<std::string> errors;
int classificationCalls = 0;
bool classifyArmor = false;
bool classifyClothing = false;
}

extern "C" {
itemType itemList[kMaxItems];
UInt16 rareItem[kMaxRareItems];
int rareItemPtr;

void fi_WriteToErrorLog(const char* message)
{
    errors.emplace_back(message);
}

TBoolean it_IsArmor(int item, TBoolean magic)
{
    REQUIRE(item >= 0);
    REQUIRE(item < kMaxItems);
    REQUIRE_FALSE(magic);
    ++classificationCalls;
    return classifyArmor;
}

TBoolean it_IsClothing(int item)
{
    REQUIRE(item >= 0);
    REQUIRE(item < kMaxItems);
    ++classificationCalls;
    return classifyClothing;
}
}

namespace
{
using ItemBytes = std::vector<unsigned char>;

ItemBytes Snapshot(const void* value, std::size_t size)
{
    ItemBytes bytes(size);
    std::memcpy(bytes.data(), value, size);
    return bytes;
}

struct Fixture
{
    Fixture()
    {
        std::memset(itemList, 0, sizeof(itemList));
        std::memset(rareItem, 0, sizeof(rareItem));
        errors.clear();
        classificationCalls = 0;
        classifyArmor = false;
        classifyClothing = false;
        rareItemPtr = 0;
        itemList[0].price = 123;
        itemList[kMaxItems - 1].price = 456;
    }

    void OnlySelectedItemChanged(const ItemBytes& before, int selected)
    {
        const auto after = Snapshot(itemList, sizeof(itemList));
        const std::size_t slotStart = selected * sizeof(itemType);
        const std::size_t slotEnd = slotStart + sizeof(itemType);
        CHECK(std::memcmp(before.data(), after.data(), slotStart) == 0);
        CHECK(std::memcmp(before.data() + slotEnd, after.data() + slotEnd, before.size() - slotEnd) == 0);
    }
};

void CreateItem(int item, int parent = -1)
{
    it_CreateItem(item, kBothHands, kArmorType, 1088, 7, 150, kGray, 2, 3, parent);
}

void CreateWeapon(int item, int parent = -1)
{
    it_CreateWeapon(item, kBothHands, kMiscWeaponType, 1000, 8, 200, 2, 301, 4, 30, 2, 1, parent, true);
}

void Ingredients(int item)
{
    it_Ingredients(item, 3, 4, 1, 258, 2, 292, 3, 301, 4, 297, 5, 304, 6);
}
}

TEST_CASE("Item definition writers reject invalid indexes before touching tables", "[oberin][items][definitions]")
{
    for (int invalid : {-1, INT_MIN, kMaxItems, kMaxItems + 1, INT_MAX})
    {
        CAPTURE(invalid);
        for (int writer = 0; writer != 3; ++writer)
        {
            CAPTURE(writer);
            Fixture fixture;
            const auto items = Snapshot(itemList, sizeof(itemList));
            const auto rares = Snapshot(rareItem, sizeof(rareItem));
            if (writer == 0) CreateItem(invalid);
            if (writer == 1) CreateWeapon(invalid);
            if (writer == 2) Ingredients(invalid);
            CHECK(std::memcmp(itemList, items.data(), items.size()) == 0);
            CHECK(std::memcmp(rareItem, rares.data(), rares.size()) == 0);
            CHECK(rareItemPtr == 0);
            CHECK(classificationCalls == 0);
            REQUIRE(errors.size() == 1);
            const char* names[] = {"it_CreateItem", "it_CreateWeapon", "it_Ingredients"};
            CHECK(errors[0] == std::string("Out of Range - ") + names[writer]);
        }
    }
}

TEST_CASE("Item creation accepts both ends of the table and keeps normal defaults", "[oberin][items][definitions]")
{
    for (int item : {0, 1, kMaxItems - 1})
    {
        CAPTURE(item);
        Fixture fixture;
        const auto before = Snapshot(itemList, sizeof(itemList));
        CreateItem(item);
        const auto& value = itemList[item];
        CHECK(errors.empty());
        CHECK(value.twoHandItem);
        CHECK(value.useLocation == kRightHand);
        CHECK(value.itemType == kArmorType);
        CHECK(value.pictID == 1088);
        CHECK(value.weight == 7);
        CHECK(value.price == 150);
        CHECK(value.itemColor == kGray);
        CHECK(value.weaponRange == 1);
        CHECK(value.weaponSpeed == 300);
        CHECK(value.weaponDamage == 3);
        CHECK(value.useSkill == 0);
        CHECK(value.durability == 20);
        CHECK(value.parent == item);
        fixture.OnlySelectedItemChanged(before, item);
    }
}

TEST_CASE("Item definitions preserve armor parameters, explicit parents and hand use", "[oberin][items][definitions]")
{
    for (bool armor : {true, false})
    {
        Fixture fixture;
        classifyArmor = armor;
        classifyClothing = !armor;
        it_CreateItem(20, kTorso, kArmorType, 1088, 7, 150, kGray, 8, 9, 10);
        CHECK(itemList[20].armorRating == 8);
        CHECK(itemList[20].dexPenalty == 9);
        CHECK(itemList[20].parent == 10);
        CHECK_FALSE(itemList[20].twoHandItem);
        CHECK(itemList[20].useLocation == kTorso);
        CHECK(errors.empty());
    }
}

TEST_CASE("Weapon definitions accept valid boundary slots and register rarity once", "[oberin][items][definitions]")
{
    for (int item : {0, 1, kMaxItems - 1})
    {
        CAPTURE(item);
        Fixture fixture;
        const auto before = Snapshot(itemList, sizeof(itemList));
        CreateWeapon(item);
        const auto& value = itemList[item];
        CHECK(errors.empty());
        CHECK(value.twoHandItem);
        CHECK(value.useLocation == kRightHand);
        CHECK(value.itemType == kMiscWeaponType);
        CHECK(value.pictID == 1000);
        CHECK(value.weight == 8);
        CHECK(value.price == 200);
        CHECK(value.itemColor == kNoColor);
        CHECK(value.weaponRange == 2);
        CHECK(value.weaponSpeed == 301);
        CHECK(value.weaponDamage == 4);
        CHECK(value.useSkill == 2);
        CHECK(value.durability == 30);
        CHECK(value.desiredCount == 1);
        CHECK(value.parent == item);
        CHECK(value.metal);
        CHECK(rareItemPtr == 1);
        CHECK(rareItem[0] == item);
        fixture.OnlySelectedItemChanged(before, item);
    }
}

TEST_CASE("Ingredient definitions preserve all five recipe slots at valid boundaries", "[oberin][items][definitions]")
{
    for (int item : {0, 1, kMaxItems - 1})
    {
        CAPTURE(item);
        Fixture fixture;
        const auto before = Snapshot(itemList, sizeof(itemList));
        Ingredients(item);
        const auto& value = itemList[item];
        CHECK(errors.empty());
        CHECK(value.makeSkill == 3);
        CHECK(value.makeSkillLevel == 4);
        CHECK(value.makeCount == 6);
        const int expected[] = {258, 292, 301, 297, 304};
        for (int slot = 0; slot != 5; ++slot)
        {
            CHECK(value.ingredientCount[slot] == slot + 1);
            CHECK(value.ingredientID[slot] == expected[slot]);
        }
        CHECK(rareItemPtr == 0);
        fixture.OnlySelectedItemChanged(before, item);
    }
}

TEST_CASE("Ordinary weapons retain explicit parents without adding rare entries", "[oberin][items][definitions]")
{
    Fixture fixture;
    rareItem[0] = 42;
    rareItemPtr = 1;
    const auto rares = Snapshot(rareItem, sizeof(rareItem));
    it_CreateWeapon(20, kLeftHand, kMiscWeaponType, 1000, 8, 200, 2, 301, 4, 30, 2, 0, 10, false);
    CHECK(errors.empty());
    CHECK_FALSE(itemList[20].twoHandItem);
    CHECK(itemList[20].useLocation == kLeftHand);
    CHECK(itemList[20].parent == 10);
    CHECK_FALSE(itemList[20].metal);
    CHECK(itemList[20].desiredCount == 0);
    CHECK(rareItemPtr == 1);
    CHECK(std::memcmp(rareItem, rares.data(), rares.size()) == 0);
}

TEST_CASE("Rare weapon definitions reject invalid rare-list positions atomically", "[oberin][items][definitions]")
{
    for (int position : {-1, INT_MIN, kMaxRareItems, kMaxRareItems + 1, INT_MAX})
    {
        CAPTURE(position);
        Fixture fixture;
        rareItemPtr = position;
        const auto items = Snapshot(itemList, sizeof(itemList));
        const auto rares = Snapshot(rareItem, sizeof(rareItem));
        CreateWeapon(20);
        CHECK(std::memcmp(itemList, items.data(), items.size()) == 0);
        CHECK(std::memcmp(rareItem, rares.data(), rares.size()) == 0);
        CHECK(rareItemPtr == position);
        REQUIRE(errors.size() == 1);
        CHECK(errors[0] == "Out of Range - it_CreateWeapon rareItemPtr");
    }
}

TEST_CASE("Rare weapons fill the last available slot and reject the next write", "[oberin][items][definitions]")
{
    Fixture fixture;
    rareItemPtr = kMaxRareItems - 1;
    rareItem[0] = 42;
    CreateWeapon(20);
    CHECK(errors.empty());
    CHECK(rareItem[kMaxRareItems - 1] == 20);
    CHECK(rareItem[0] == 42);
    CHECK(rareItemPtr == kMaxRareItems);
    CHECK(itemList[20].desiredCount == 1);
    const auto items = Snapshot(itemList, sizeof(itemList));
    const auto rares = Snapshot(rareItem, sizeof(rareItem));
    CreateWeapon(21);
    CHECK(std::memcmp(itemList, items.data(), items.size()) == 0);
    CHECK(std::memcmp(rareItem, rares.data(), rares.size()) == 0);
    CHECK(rareItemPtr == kMaxRareItems);
    REQUIRE(errors.size() == 1);
    CHECK(errors[0] == "Out of Range - it_CreateWeapon rareItemPtr");
}

TEST_CASE("Ordinary weapon definitions do not require space in the rare list", "[oberin][items][definitions]")
{
    for (int position : {-1, kMaxRareItems, INT_MAX})
    {
        CAPTURE(position);
        Fixture fixture;
        rareItemPtr = position;
        const auto rares = Snapshot(rareItem, sizeof(rareItem));
        it_CreateWeapon(20, kLeftHand, kMiscWeaponType, 1000, 8, 200, 2, 301, 4, 30, 2, 0, 10, false);
        CHECK(errors.empty());
        CHECK(itemList[20].parent == 10);
        CHECK(itemList[20].pictID == 1000);
        CHECK(rareItemPtr == position);
        CHECK(std::memcmp(rareItem, rares.data(), rares.size()) == 0);
    }
}
