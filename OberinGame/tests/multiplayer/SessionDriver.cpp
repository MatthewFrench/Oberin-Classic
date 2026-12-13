// Test-only main-thread seam. No additional game packets or network listener.
// The controller replaces one local JSON file and watches tagged stdout lines.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
#include <nlohmann/json.hpp>
#include <SDL3/SDL.h>

#include "../../src/Toolbox.h"
#include "../../src/Common.h"
#include "../../src/Network.h"
#include "../../src/Creatures.h"
#include "../../src/Items.h"
#include "../../src/Players.h"
#include "../../src/Shops.h"

#ifndef _SERVERONLY
extern "C" {
extern UInt16 state[kMaxScreenElements];
extern int creatureID[kMaxScreenElements];
extern UInt8 creatureHealth[kMaxScreenElements];
extern UInt8 creatureAttacking[kMaxScreenElements];
extern char playerNames[kMaxPlayers][kStringLength];
extern UInt8 localHitPoints, localStrength, localMagicPoints;
extern TBoolean gotFirstRefresh;
extern inventoryType bankInventory[kMaxInventorySize];
extern char playerText[kStringLength];
extern char localParty[16][kStringLength];
extern char chatString[kMaxChatSlots][kStringLength];
extern UInt16 chatCreatureID[kMaxChatSlots];
extern unsigned long chatDecay[kMaxChatSlots];
}
#endif

namespace {
using Json = nlohmann::json;

template<typename Party>
Json partyNames(const Party& names)
{
    Json result = Json::array();
    for (const auto& name : names)
        if (name[0]) result.push_back(name);
    return result;
}

Json inventory(const inventoryType* slots)
{
    Json items = Json::object();
    for (int slot = 1; slot < kMaxInventorySize; ++slot)
    {
        if (slots[slot].itemID == 0) continue;
        const auto id = std::to_string(slots[slot].itemID);
        items[id] = items.value(id, 0) + slots[slot].itemCount;
    }
    return items;
}

#ifdef _SERVERONLY
int encounter = 0;

Json observe()
{
    Json actors = Json::object();
    for (int i = 1; i < kMaxPlayers; ++i)
    {
        const auto& p = player[i];
        if (!p.active || !p.online || !p.creatureIndex) continue;
        const auto& c = creature[p.creatureIndex];
        actors[p.playerName] = {{"id",p.creatureIndex}, {"row",c.row}, {"col",c.col},
            {"hp",c.hitPoints}, {"max",c.strength}, {"mp",c.magicPoints}, {"max_mp",c.intelligence}, {"target",c.attackTarget},
            {"right",p.arm[kRightHand]}, {"hunger",c.hunger}, {"party",partyNames(p.friendName)},
            {"gold",in_GetGoldTotal(c.inventory[0].itemID,c.inventory[0].itemCount)},
            {"bank",inventory(p.bank)}, {"bank_gold",in_GetGoldTotal(p.bank[0].itemID,p.bank[0].itemCount)},
            {"shop",sh_GetShopID(i)},
            {"stealth",bool(p.stealth)}, {"dead",bool(p.dead)}, {"items",inventory(c.inventory)}};
    }
    Json destinations = Json::array();
    for (int i = 0; i < kMaxBanks && bankRect[i].right; ++i)
        destinations.push_back({{"kind","bank"}, {"left",bankRect[i].left}, {"right",bankRect[i].right},
            {"top",bankRect[i].top}, {"bottom",bankRect[i].bottom}});
    for (int i = 1; i < kMaxShops; ++i)
    {
        if (!shopRect[i].right) continue;
        for (int slot = 1; slot < kMaxInventorySize; ++slot)
            if (shop[i][slot].itemID == kLoafOfBread && shop[i][slot].forSale)
            {
                destinations.push_back({{"kind","bread_shop"}, {"shop",i}, {"left",shopRect[i].left},
                    {"right",shopRect[i].right}, {"top",shopRect[i].top}, {"bottom",shopRect[i].bottom}});
                break;
            }
    }
    Json result = {{"players",actors}, {"destinations",destinations}};
    if (encounter > 0)
    {
        const auto& c = creature[encounter];
        result["mob"] = {{"id",encounter}, {"kind",c.id}, {"hp",c.hitPoints}, {"row",c.row},
            {"col",c.col}, {"target",c.attackTarget}, {"dying",c.dieTime != 0}};
    }
    return result;
}

bool perform(const Json& cmd)
{
    const char* local = std::getenv("OBERIN_OPENPLAY_LOOPBACK_ONLY");
    if (!local || std::strcmp(local, "1") != 0 || cmd.at("op") != "spawn" || encounter > 0)
        return false;
    // One ordinary creature beside the new-character spawn. Production AI,
    // hit resolution, resistances, rewards and regeneration are untouched.
    encounter = cr_SpawnCreature(kGreyWolf, 1931, 1714);
    return encounter > 0;
}
#else
Json observe()
{
    if (!onLine) return {{"online",false}};
    Json visible = Json::array(), speech = Json::array();
    for (int i = 0; i < kMaxScreenElements; ++i)
    {
        int id = creatureID[i];
        if (!state[i] || id <= 0) continue;
        const char* name = state[i] == kHuman && id < kMaxPlayers ? playerNames[id] : "";
        visible.push_back({{"id",id}, {"name",name}, {"kind",state[i]},
                           {"health",creatureHealth[i]}, {"attacking",bool(creatureAttacking[i])}});
    }
    for (int i = 1; i < kMaxChatSlots; ++i)
        if (chatString[i][0] && chatDecay[i] > TickCount())
            speech.push_back({{"id",chatCreatureID[i]}, {"text",chatString[i]}});
    Json stock = Json::object();
    for (int i = 1; i < kMaxInventorySize; ++i)
        if (shopInventory[i].itemID)
            stock[std::to_string(shopInventory[i].itemID)] = {{"slot",i}, {"cost",shopInventory[i].cost}};
    return {{"party",partyNames(localParty)}, {"gold",in_GetGoldTotal(localInventory[0].itemID,localInventory[0].itemCount)},
            {"bank",inventory(bankInventory)}, {"bank_gold",in_GetGoldTotal(bankInventory[0].itemID,bankInventory[0].itemCount)},
            {"ground",inventory(pickUpInventory)}, {"shop",stock}, {"online",true}, {"world_ready",bool(gotFirstRefresh)}, {"hp",localHitPoints}, {"max",localStrength}, {"mp",localMagicPoints},
            {"row",playerRow}, {"col",playerCol}, {"items",inventory(localInventory)},
            {"visible",visible}, {"speech",speech}};
}

bool perform(const Json& cmd)
{
    const auto op = cmd.at("op").get<std::string>();
    if (op == "quit")
    {
        sh_RequestGracefulQuit();
        return true;
    }
    if (!onLine) return false;
    if (op == "party_add" || op == "party_remove")
    {
        std::snprintf(playerText, kStringLength, "%s Winoak", op == "party_add" ? "/add" : "/remove");
        ParseInputString();
        return true;
    }
    if (op == "craft")
    {
        const int item = cmd.at("item").get<int>();
        if (item != kKindling && item != kBandage) return false;
        return it_TryToMakeItem(item, true);
    }
    if (op == "deposit_gold" || op == "withdraw_gold")
    {
        const int count = cmd.at("count").get<int>();
        if (count < 1 || count > 1000) return false;
        if (op == "deposit_gold") nw_SendGiveGold(255, count);
        else nw_SendTakeFromBank(0, count);
        return true;
    }
    if (op == "inspect")
    {
        const auto what = cmd.at("what").get<std::string>();
        const int action = what == "ground" ? kGetContainerContents : what == "bank" ? kGetBankContents :
            what == "shop" ? kGetShopContents : what == "sell" ? kGetSellList : -1;
        if (action < 0) return false;
        nw_SendAction(action, kNormalPriority, kSendNow, true);
        return true;
    }
    if (op == "drop" || op == "use" || op == "sell" || op == "take" || op == "withdraw" || op == "buy")
    {
        const int item = cmd.at("item").get<int>();
        const int count = cmd.value("count", 1);
        if (count < 1 || count > 20 || (item != kLoafOfBread && item != kAmber && item != kCoal &&
            item != kLesserHealPotion && item != kLesserManaPotion && item != kEmptyBottle)) return false;
        const auto* slots = op == "take" ? pickUpInventory : op == "withdraw" ? bankInventory : localInventory;
        if (op == "buy")
        {
            for (int slot = 1; slot < kMaxInventorySize; ++slot)
                if (shopInventory[slot].itemID == item)
                {
                    nw_SendBuyFromList(slot, count);
                    return true;
                }
            return false;
        }
        for (int slot = 1; slot < kMaxInventorySize; ++slot)
            if (slots[slot].itemID == item && slots[slot].itemCount >= count)
            {
                if (op == "use") in_UseItem(slot);
                else if (op == "take") nw_SendTakeFromList(slot, count);
                else if (op == "withdraw") nw_SendTakeFromBank(slot, count);
                else nw_SendItemTransferMessage(op == "sell" ? 254 : 255, slot, count);
                return true;
            }
        return false;
    }
    if (op == "equip")
    {
        for (int slot = 1; slot < kMaxInventorySize; ++slot)
            if (localInventory[slot].itemID == kKnife)
            {
                in_UseItem(slot);
                return true;
            }
        return false;
    }
    if (op == "say")
    {
        const auto text = cmd.at("text").get<std::string>();
        if (text.empty() || text.size() >= 48 || text.front() == '/') return false;
        char line[kStringLength] = {};
        std::memcpy(line, text.data(), text.size());
        nw_SendTextToHost(line);
        return true;
    }
    const int target = cmd.at("id").get<int>();
    if (target <= 0) return false;
    for (int i = 0; i < kMaxScreenElements; ++i)
    {
        if (creatureID[i] != target || !state[i]) continue;
        if (op == "attack" && state[i] == kGreyWolf)
        {
            nw_SendTargetMessage(target, kAttackTarget);
            return true;
        }
        if (state[i] != kHuman || target >= kMaxPlayers) return false;
        if (op == "heal")
        {
            nw_SendTargetMessage(target, kLesserHealTarget);
            return true;
        }
        if (op == "give")
        {
            int count = cmd.at("count").get<int>();
            int item = cmd.at("item").get<int>();
            if (count <= 0 || (item != kLoafOfBread && item != kAmber && item != kCoal)) return false;
            for (int slot = 1; slot < kMaxInventorySize; ++slot)
                if (localInventory[slot].itemID == item && localInventory[slot].itemCount >= count)
                {
                    nw_SendItemTransferMessage(target, slot, count);
                    return true;
                }
        }
        return false;
    }
    return false;
}
#endif
} // namespace

extern "C" void mp_PumpSessionDriver(void)
{
    static const std::string path = [] {
        const char* value = std::getenv("OBERIN_TEST_COMMAND");
        return std::string(value ? value : "");
    }();
    static Uint64 next = 0;
    static int sequence = 0;
    static bool accepted = true;
    static std::string last;
    if (path.empty() || SDL_GetTicks() < next) return;
    next = SDL_GetTicks() + 100;
    std::ifstream input(path);
    std::string line;
    if (input && std::getline(input, line))
    {
        const auto command = Json::parse(line, nullptr, false);
        if (command.is_object() && command.contains("seq") && command["seq"].is_number_integer()
            && command["seq"].get<int>() > sequence)
        {
            sequence = command["seq"].get<int>();
            try { accepted = perform(command); }
            catch (const Json::exception&) { accepted = false; }
        }
    }
    auto snapshot = observe();
    snapshot["seq"] = sequence;
    snapshot["accepted"] = accepted;
    auto data = snapshot.dump(-1, ' ', false, Json::error_handler_t::replace);
    if (data != last)
    {
        std::printf("\nOBERIN_TEST %s\n", data.c_str());
        std::fflush(stdout);
        last = data;
    }
}
