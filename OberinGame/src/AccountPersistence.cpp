// Account persistence codec.
// Keeps legacy line-format parsing and version-2 JSON encoding in one place so
// later migration/login/save paths can share the same typed account-file model.

#include "AccountPersistence.h"

#include <algorithm>
#include <charconv>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <utility>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace OberinAccountPersistence
{
namespace
{

const std::array<const char*, kAccountSkillCount> kStoredSkillNames = {
    "Alchemy/Cleric",
    "Alchemy/Druid",
    "Anatomy",
    "Archery",
    "Blacksmithing",
    "Cooking",
    "Detecting Hidden",
    "Enchanting",
    "Fishing",
    "Healing",
    "Hiding",
    "Lockpicking",
    "Lumberjacking",
    "Margery/Cleric",
    "Magery/Druid",
    "Magery/Wizard",
    "Meditation",
    "Melee",
    "Mining",
    "Parrying",
    "Poisoning",
    "Removing Traps",
    "Resisting Magic",
    "Special/Fighter",
    "Special/Ranger",
    "Special/Rogue",
    "Stealth",
    "Tailoring",
    "Taming",
    "Tinkering",
    "Tracking",
    "Woodworking",
    "Wrestling",
};

std::string TrimTrailingCarriageReturn(std::string value)
{
    if (!value.empty() && value.back() == '\r')
    {
        value.pop_back();
    }
    return value;
}

std::vector<std::string> SplitLines(std::string_view fileText)
{
    std::vector<std::string> lines;
    std::stringstream stream{std::string(fileText)};
    std::string line;
    while (std::getline(stream, line))
    {
        lines.push_back(TrimTrailingCarriageReturn(line));
    }
    return lines;
}

bool ReplaceAccountFile(std::string_view tempPath, std::string_view finalPath)
{
#if defined(_WIN32)
    return MoveFileExA(
        std::string(tempPath).c_str(),
        std::string(finalPath).c_str(),
        MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
    return std::rename(std::string(tempPath).c_str(), std::string(finalPath).c_str()) == 0;
#endif
}

bool ParseInt(std::string_view text, int& destination)
{
    const char* begin = text.data();
    const char* end = text.data() + text.size();
    auto result = std::from_chars(begin, end, destination);
    return result.ec == std::errc() && result.ptr == end;
}

bool ParseUnsigned16(std::string_view text, std::uint16_t& destination)
{
    unsigned int value = 0;
    const char* begin = text.data();
    const char* end = text.data() + text.size();
    auto result = std::from_chars(begin, end, value);
    if (result.ec != std::errc() || result.ptr != end || value > 0xFFFFu)
    {
        return false;
    }
    destination = static_cast<std::uint16_t>(value);
    return true;
}

bool ParseUnsigned32(std::string_view text, std::uint32_t& destination)
{
    unsigned long value = 0;
    const char* begin = text.data();
    const char* end = text.data() + text.size();
    auto result = std::from_chars(begin, end, value);
    if (result.ec != std::errc() || result.ptr != end || value > 0xFFFFFFFFul)
    {
        return false;
    }
    destination = static_cast<std::uint32_t>(value);
    return true;
}

bool ParseBoolLike(std::string_view text, bool& destination)
{
    int value = 0;
    if (!ParseInt(text, value))
    {
        return false;
    }
    destination = value != 0;
    return true;
}

bool RequireLine(const std::vector<std::string>& lines, std::size_t index, std::string& error)
{
    if (index >= lines.size())
    {
        error = "Account file ended unexpectedly.";
        return false;
    }
    return true;
}

bool RequireMarker(const std::vector<std::string>& lines, std::size_t& index, std::string_view marker, std::string& error)
{
    if (!RequireLine(lines, index, error))
    {
        return false;
    }
    if (lines[index] != marker)
    {
        error = std::string("Expected marker: ") + std::string(marker);
        return false;
    }
    ++index;
    return true;
}

ordered_json SerializeItemSlots(const std::array<ItemSlot, kAccountInventorySlots>& slots)
{
    ordered_json array = ordered_json::array();
    for (const ItemSlot& slot : slots)
    {
        array.push_back(ordered_json{
            {"itemId", slot.itemId},
            {"count", slot.itemCount},
        });
    }
    return array;
}

ordered_json SerializePets(const std::array<PetRecord, kAccountPetSlots>& pets)
{
    ordered_json array = ordered_json::array();
    for (const PetRecord& pet : pets)
    {
        array.push_back(ordered_json{
            {"petType", pet.petType},
            {"petName", pet.petName},
            {"petExperience", pet.petExperience},
            {"petHealth", pet.petHealth},
            {"lastActive", pet.lastActive},
        });
    }
    return array;
}

ordered_json SerializeHotkeys(const std::vector<HotkeyRecord>& hotkeys)
{
    ordered_json array = ordered_json::array();
    for (const HotkeyRecord& hotkey : hotkeys)
    {
        array.push_back(ordered_json{
            {"text", hotkey.text},
            {"actionId", hotkey.actionId},
            {"keyCode", hotkey.keyCode},
            {"modifierKey", hotkey.modifierKey},
        });
    }
    return array;
}

void ReadJsonString(const ordered_json& object, const char* key, std::string& destination)
{
    const auto it = object.find(key);
    if (it != object.end() && it->is_string())
    {
        destination = it->get<std::string>();
    }
}

void ReadJsonInt(const ordered_json& object, const char* key, int& destination)
{
    const auto it = object.find(key);
    if (it != object.end() && it->is_number_integer())
    {
        destination = it->get<int>();
    }
}

void ReadJsonBool(const ordered_json& object, const char* key, bool& destination)
{
    const auto it = object.find(key);
    if (it != object.end() && it->is_boolean())
    {
        destination = it->get<bool>();
    }
}

void ReadJsonItemSlots(const ordered_json& array, std::array<ItemSlot, kAccountInventorySlots>& destination)
{
    if (!array.is_array())
    {
        return;
    }

    for (std::size_t index = 0; index < std::min<std::size_t>(array.size(), destination.size()); ++index)
    {
        const ordered_json& entry = array[index];
        if (!entry.is_object())
        {
            continue;
        }
        const auto itemId = entry.find("itemId");
        const auto itemCount = entry.find("count");
        if (itemId != entry.end() && itemId->is_number_unsigned())
        {
            destination[index].itemId = itemId->get<std::uint16_t>();
        }
        if (itemCount != entry.end() && itemCount->is_number_unsigned())
        {
            destination[index].itemCount = itemCount->get<std::uint16_t>();
        }
    }
}

void ReadJsonPets(const ordered_json& array, std::array<PetRecord, kAccountPetSlots>& destination)
{
    if (!array.is_array())
    {
        return;
    }

    for (std::size_t index = 0; index < std::min<std::size_t>(array.size(), destination.size()); ++index)
    {
        const ordered_json& entry = array[index];
        if (!entry.is_object())
        {
            continue;
        }
        const auto petType = entry.find("petType");
        const auto petExperience = entry.find("petExperience");
        const auto petHealth = entry.find("petHealth");
        const auto lastActive = entry.find("lastActive");
        if (petType != entry.end() && petType->is_number_unsigned())
        {
            destination[index].petType = petType->get<std::uint16_t>();
        }
        ReadJsonString(entry, "petName", destination[index].petName);
        if (petExperience != entry.end() && petExperience->is_number_unsigned())
        {
            destination[index].petExperience = petExperience->get<std::uint32_t>();
        }
        if (petHealth != entry.end() && petHealth->is_number_integer())
        {
            destination[index].petHealth = petHealth->get<int>();
        }
        if (lastActive != entry.end() && lastActive->is_boolean())
        {
            destination[index].lastActive = lastActive->get<bool>();
        }
    }
}

void ReadJsonHotkeys(const ordered_json& array, std::vector<HotkeyRecord>& destination)
{
    destination.clear();
    if (!array.is_array())
    {
        return;
    }

    for (const ordered_json& entry : array)
    {
        if (!entry.is_object())
        {
            continue;
        }
        HotkeyRecord hotkey;
        ReadJsonString(entry, "text", hotkey.text);
        const auto actionId = entry.find("actionId");
        const auto keyCode = entry.find("keyCode");
        const auto modifierKey = entry.find("modifierKey");
        if (actionId != entry.end() && actionId->is_number_unsigned())
        {
            hotkey.actionId = actionId->get<std::uint16_t>();
        }
        if (keyCode != entry.end() && keyCode->is_number_unsigned())
        {
            hotkey.keyCode = keyCode->get<std::uint16_t>();
        }
        if (modifierKey != entry.end() && modifierKey->is_number_unsigned())
        {
            hotkey.modifierKey = modifierKey->get<std::uint16_t>();
        }
        destination.push_back(std::move(hotkey));
    }
}

} // namespace

const std::array<const char*, kAccountSkillCount>& StoredSkillNames()
{
    return kStoredSkillNames;
}

bool LooksLikeJsonAccountFile(std::string_view fileText)
{
    const auto first = fileText.find_first_not_of(" \t\r\n");
    return first != std::string_view::npos && fileText[first] == '{';
}

ParseAccountResult ParseLegacyAccountV1(std::string_view fileText, std::string_view email)
{
    ParseAccountResult result;
    std::string error;
    const std::vector<std::string> lines = SplitLines(fileText);
    std::size_t index = 0;

    auto fail = [&](std::string message) -> ParseAccountResult {
        result.errorMessage = std::move(message);
        return result;
    };

    if (!RequireLine(lines, index, error))
    {
        return fail(error);
    }
    int version = 0;
    if (!ParseInt(lines[index++], version))
    {
        return fail("Legacy account version was not an integer.");
    }
    if (version != kLegacyAccountSchemaVersion)
    {
        return fail("Unsupported legacy account version.");
    }

    AccountRecord account;
    account.schemaVersion = kLegacyAccountSchemaVersion;
    account.email = std::string(email);
    account.preservedRoot = ordered_json::object();

    if (!RequireLine(lines, index, error)) return fail(error);
    account.legacyPlaintextPassword = lines[index++];
    if (!RequireLine(lines, index, error)) return fail(error);
    account.userName = lines[index++];
    account.playerName = account.userName;
    if (!RequireLine(lines, index, error)) return fail(error);
    account.playerNameTemp = lines[index++];
    if (!RequireLine(lines, index, error)) return fail(error);
    account.guildName = lines[index++];
    if (!RequireLine(lines, index, error)) return fail(error);
    account.titleCustom = lines[index++];

    int intValue = 0;
    if (!RequireLine(lines, index, error)) return fail(error);
    if (!ParseInt(lines[index++], account.characterClass)) return fail("Invalid character class.");
    if (!RequireLine(lines, index, error)) return fail(error);
    if (!ParseBoolLike(lines[index++], account.sharing)) return fail("Invalid sharing flag.");
    if (!RequireLine(lines, index, error)) return fail(error);
    if (!ParseBoolLike(lines[index++], account.retaliate)) return fail("Invalid retaliate flag.");
    if (!RequireLine(lines, index, error)) return fail(error);
    if (!ParseInt(lines[index++], account.demo)) return fail("Invalid demo value.");
    if (!RequireLine(lines, index, error)) return fail(error);
    if (!ParseBoolLike(lines[index++], account.newPlayer)) return fail("Invalid newPlayer flag.");
    if (!RequireLine(lines, index, error)) return fail(error);
    if (!ParseInt(lines[index++], account.legacyAccountNumber)) return fail("Invalid legacy account number.");
    if (!RequireLine(lines, index, error)) return fail(error);
    if (!ParseInt(lines[index++], account.row)) return fail("Invalid row.");
    if (!RequireLine(lines, index, error)) return fail(error);
    if (!ParseInt(lines[index++], account.col)) return fail("Invalid col.");
    if (!RequireLine(lines, index, error)) return fail(error);
    if (!ParseInt(lines[index++], account.skinTone)) return fail("Invalid skin tone.");
    if (!RequireLine(lines, index, error)) return fail(error);
    if (!ParseBoolLike(lines[index++], account.orbOfSeeing)) return fail("Invalid orb of seeing flag.");
    if (!RequireLine(lines, index, error)) return fail(error);
    if (!ParseInt(lines[index++], account.thiefUntil)) return fail("Invalid thiefUntil value.");
    if (!RequireLine(lines, index, error)) return fail(error);
    if (!ParseInt(lines[index++], account.title)) return fail("Invalid title value.");
    if (!RequireLine(lines, index, error)) return fail(error);
    if (!ParseInt(lines[index++], account.gender)) return fail("Invalid gender value.");
    if (!RequireLine(lines, index, error)) return fail(error);
    if (!ParseInt(lines[index++], account.category)) return fail("Invalid category value.");
    if (!RequireLine(lines, index, error)) return fail(error);
    if (!ParseBoolLike(lines[index++], account.isDead)) return fail("Invalid dead flag.");
    if (!RequireLine(lines, index, error)) return fail(error);
    if (!ParseInt(lines[index++], account.cursed)) return fail("Invalid cursed value.");
    if (!RequireLine(lines, index, error)) return fail(error);
    if (!ParseBoolLike(lines[index++], account.mute)) return fail("Invalid mute value.");
    if (!RequireLine(lines, index, error)) return fail(error);
    if (!ParseInt(lines[index++], account.poison)) return fail("Invalid poison value.");
    if (!RequireLine(lines, index, error)) return fail(error);
    if (!ParseInt(lines[index++], account.hairColor)) return fail("Invalid hair color.");
    if (!RequireLine(lines, index, error)) return fail(error);
    if (!ParseInt(lines[index++], account.hairStyle)) return fail("Invalid hair style.");

    if (!RequireMarker(lines, index, "------Begin-Armed-----", error)) return fail(error);
    for (std::size_t slot = 0; slot < account.equipment.size(); ++slot)
    {
        if (!RequireLine(lines, index, error)) return fail(error);
        if (!ParseInt(lines[index++], account.equipment[slot])) return fail("Invalid equipment slot value.");
    }

    if (!RequireLine(lines, index, error)) return fail(error);
    if (!ParseInt(lines[index++], account.hunger)) return fail("Invalid hunger value.");

    if (!RequireMarker(lines, index, "------Begin-Stats-----", error)) return fail(error);
    if (!RequireLine(lines, index, error)) return fail(error);
    if (!ParseInt(lines[index++], account.strength)) return fail("Invalid strength value.");
    if (!RequireLine(lines, index, error)) return fail(error);
    if (!ParseInt(lines[index++], account.intelligence)) return fail("Invalid intelligence value.");
    if (!RequireLine(lines, index, error)) return fail(error);
    if (!ParseInt(lines[index++], account.dexterity)) return fail("Invalid dexterity value.");
    if (!RequireLine(lines, index, error)) return fail(error);
    if (!ParseInt(lines[index++], account.hitPoints)) return fail("Invalid hitPoints value.");
    if (!RequireLine(lines, index, error)) return fail(error);
    if (!ParseInt(lines[index++], account.magicPoints)) return fail("Invalid magicPoints value.");
    if (!RequireLine(lines, index, error)) return fail(error);
    if (!ParseInt(lines[index++], account.stamina)) return fail("Invalid stamina value.");

    if (!RequireMarker(lines, index, "------Begin-Skills-----", error)) return fail(error);
    for (std::size_t skill = 0; skill < account.skillLevels.size(); ++skill)
    {
        if (!RequireLine(lines, index, error)) return fail(error);
        if (!ParseInt(lines[index++], account.skillLevels[skill])) return fail("Invalid skill value.");
    }

    if (!RequireMarker(lines, index, "-------Begin-Inventory------", error)) return fail(error);
    for (ItemSlot& slot : account.inventory)
    {
        if (!RequireLine(lines, index, error)) return fail(error);
        if (!ParseUnsigned16(lines[index++], slot.itemId)) return fail("Invalid inventory item id.");
        if (!RequireLine(lines, index, error)) return fail(error);
        if (!ParseUnsigned16(lines[index++], slot.itemCount)) return fail("Invalid inventory item count.");
    }

    if (!RequireMarker(lines, index, "-------Begin-Bank------", error)) return fail(error);
    for (ItemSlot& slot : account.bank)
    {
        if (!RequireLine(lines, index, error)) return fail(error);
        if (!ParseUnsigned16(lines[index++], slot.itemId)) return fail("Invalid bank item id.");
        if (!RequireLine(lines, index, error)) return fail(error);
        if (!ParseUnsigned16(lines[index++], slot.itemCount)) return fail("Invalid bank item count.");
    }

    if (!RequireMarker(lines, index, "-------Begin-Pets------", error)) return fail(error);
    for (PetRecord& pet : account.pets)
    {
        if (!RequireLine(lines, index, error)) return fail(error);
        if (!ParseUnsigned16(lines[index++], pet.petType)) return fail("Invalid pet type.");
        if (!RequireLine(lines, index, error)) return fail(error);
        pet.petName = lines[index++];
        if (!RequireLine(lines, index, error)) return fail(error);
        if (!ParseUnsigned32(lines[index++], pet.petExperience)) return fail("Invalid pet experience.");
        if (!RequireLine(lines, index, error)) return fail(error);
        if (!ParseInt(lines[index++], pet.petHealth)) return fail("Invalid pet health.");
        if (!RequireLine(lines, index, error)) return fail(error);
        if (!ParseBoolLike(lines[index++], pet.lastActive)) return fail("Invalid pet lastActive flag.");
    }

    if (!RequireMarker(lines, index, "-------Begin-Hotkeys------", error)) return fail(error);
    int hotkeyCount = 0;
    if (!RequireLine(lines, index, error)) return fail(error);
    if (!ParseInt(lines[index++], hotkeyCount) || hotkeyCount < 0) return fail("Invalid hotkey count.");
    account.hotkeys.reserve(static_cast<std::size_t>(hotkeyCount));
    for (int hotkeyIndex = 0; hotkeyIndex < hotkeyCount; ++hotkeyIndex)
    {
        HotkeyRecord hotkey;
        if (!RequireLine(lines, index, error)) return fail(error);
        hotkey.text = lines[index++];
        if (!RequireLine(lines, index, error)) return fail(error);
        if (!ParseUnsigned16(lines[index++], hotkey.actionId)) return fail("Invalid hotkey actionId.");
        if (!RequireLine(lines, index, error)) return fail(error);
        if (!ParseUnsigned16(lines[index++], hotkey.keyCode)) return fail("Invalid hotkey keyCode.");
        if (!RequireLine(lines, index, error)) return fail(error);
        if (!ParseUnsigned16(lines[index++], hotkey.modifierKey)) return fail("Invalid hotkey modifierKey.");
        account.hotkeys.push_back(std::move(hotkey));
    }

    result.success = true;
    result.sourceSchemaVersion = kLegacyAccountSchemaVersion;
    result.account = std::move(account);
    return result;
}

ParseAccountResult ParseJsonAccount(std::string_view fileText)
{
    ParseAccountResult result;
    try
    {
        ordered_json root = ordered_json::parse(fileText.begin(), fileText.end());
        if (!root.is_object())
        {
            result.errorMessage = "Account JSON root must be an object.";
            return result;
        }

        AccountRecord account;
        account.preservedRoot = root;
        ReadJsonString(root, "kind", account.kind);
        ReadJsonInt(root, "schemaVersion", account.schemaVersion);
        if (account.schemaVersion == 0)
        {
            account.schemaVersion = kJsonAccountSchemaVersion;
        }

        if (const auto accountNode = root.find("account"); accountNode != root.end() && accountNode->is_object())
        {
            ReadJsonString(*accountNode, "userName", account.userName);
            ReadJsonString(*accountNode, "email", account.email);
            ReadJsonInt(*accountNode, "legacyAccountNumber", account.legacyAccountNumber);
        }
        if (const auto authNode = root.find("auth"); authNode != root.end() && authNode->is_object())
        {
            const auto passwordNode = authNode->find("password");
            if (passwordNode != authNode->end() && passwordNode->is_object())
            {
                ReadJsonString(*passwordNode, "phc", account.passwordPhc);
            }
        }
        if (const auto identityNode = root.find("identity"); identityNode != root.end() && identityNode->is_object())
        {
            ReadJsonString(*identityNode, "playerName", account.playerName);
            ReadJsonString(*identityNode, "playerNameTemp", account.playerNameTemp);
            ReadJsonString(*identityNode, "guildName", account.guildName);
            ReadJsonString(*identityNode, "titleCustom", account.titleCustom);
            ReadJsonInt(*identityNode, "characterClass", account.characterClass);
            ReadJsonInt(*identityNode, "gender", account.gender);
            ReadJsonInt(*identityNode, "category", account.category);
        }
        if (const auto flagsNode = root.find("flags"); flagsNode != root.end() && flagsNode->is_object())
        {
            ReadJsonBool(*flagsNode, "sharing", account.sharing);
            ReadJsonBool(*flagsNode, "retaliate", account.retaliate);
            ReadJsonInt(*flagsNode, "demo", account.demo);
            ReadJsonBool(*flagsNode, "newPlayer", account.newPlayer);
            ReadJsonBool(*flagsNode, "isDead", account.isDead);
            ReadJsonInt(*flagsNode, "cursed", account.cursed);
            ReadJsonBool(*flagsNode, "mute", account.mute);
            ReadJsonInt(*flagsNode, "poison", account.poison);
            ReadJsonBool(*flagsNode, "orbOfSeeing", account.orbOfSeeing);
        }
        if (const auto positionNode = root.find("position"); positionNode != root.end() && positionNode->is_object())
        {
            ReadJsonInt(*positionNode, "row", account.row);
            ReadJsonInt(*positionNode, "col", account.col);
            ReadJsonInt(*positionNode, "skinTone", account.skinTone);
            ReadJsonInt(*positionNode, "thiefUntil", account.thiefUntil);
            ReadJsonInt(*positionNode, "title", account.title);
            ReadJsonInt(*positionNode, "hairColor", account.hairColor);
            ReadJsonInt(*positionNode, "hairStyle", account.hairStyle);
        }
        if (const auto statsNode = root.find("stats"); statsNode != root.end() && statsNode->is_object())
        {
            ReadJsonInt(*statsNode, "hunger", account.hunger);
            ReadJsonInt(*statsNode, "strength", account.strength);
            ReadJsonInt(*statsNode, "intelligence", account.intelligence);
            ReadJsonInt(*statsNode, "dexterity", account.dexterity);
            ReadJsonInt(*statsNode, "hitPoints", account.hitPoints);
            ReadJsonInt(*statsNode, "magicPoints", account.magicPoints);
            ReadJsonInt(*statsNode, "stamina", account.stamina);
        }
        if (const auto equipmentNode = root.find("equipment"); equipmentNode != root.end() && equipmentNode->is_array())
        {
            for (std::size_t index = 0; index < std::min<std::size_t>(equipmentNode->size(), account.equipment.size()); ++index)
            {
                if ((*equipmentNode)[index].is_number_integer())
                {
                    account.equipment[index] = (*equipmentNode)[index].get<int>();
                }
            }
        }
        if (const auto skillsNode = root.find("skills"); skillsNode != root.end() && skillsNode->is_object())
        {
            for (std::size_t index = 0; index < kStoredSkillNames.size(); ++index)
            {
                const auto it = skillsNode->find(kStoredSkillNames[index]);
                if (it != skillsNode->end() && it->is_number_integer())
                {
                    account.skillLevels[index] = it->get<int>();
                }
            }
        }
        if (const auto inventoryNode = root.find("inventory"); inventoryNode != root.end())
        {
            ReadJsonItemSlots(*inventoryNode, account.inventory);
        }
        if (const auto bankNode = root.find("bank"); bankNode != root.end())
        {
            ReadJsonItemSlots(*bankNode, account.bank);
        }
        if (const auto petsNode = root.find("pets"); petsNode != root.end())
        {
            ReadJsonPets(*petsNode, account.pets);
        }
        if (const auto hotkeysNode = root.find("hotkeys"); hotkeysNode != root.end())
        {
            ReadJsonHotkeys(*hotkeysNode, account.hotkeys);
        }

        result.success = true;
        result.sourceSchemaVersion = account.schemaVersion;
        result.account = std::move(account);
        return result;
    }
    catch (const std::exception& exception)
    {
        result.errorMessage = exception.what();
        return result;
    }
}

AccountRecord CreateVersion2AccountFromLegacy(const AccountRecord& legacyAccount, std::string_view encodedPasswordPhc)
{
    AccountRecord account = legacyAccount;
    account.schemaVersion = kJsonAccountSchemaVersion;
    account.kind = "oberin-account";
    account.passwordPhc = std::string(encodedPasswordPhc);
    account.legacyPlaintextPassword.clear();
    account.preservedRoot = ordered_json::object();
    return account;
}

std::string SerializeAccountJson(const AccountRecord& account)
{
    ordered_json root = account.preservedRoot.is_object() ? account.preservedRoot : ordered_json::object();
    root["kind"] = account.kind;
    root["schemaVersion"] = account.schemaVersion;

    ordered_json& accountNode = root["account"];
    if (!accountNode.is_object())
    {
        accountNode = ordered_json::object();
    }
    accountNode["userName"] = account.userName;
    accountNode["email"] = account.email;
    accountNode["legacyAccountNumber"] = account.legacyAccountNumber;

    ordered_json& authNode = root["auth"];
    if (!authNode.is_object())
    {
        authNode = ordered_json::object();
    }
    ordered_json& passwordNode = authNode["password"];
    if (!passwordNode.is_object())
    {
        passwordNode = ordered_json::object();
    }
    passwordNode["scheme"] = "argon2id";
    passwordNode["phc"] = account.passwordPhc;

    ordered_json& identityNode = root["identity"];
    if (!identityNode.is_object())
    {
        identityNode = ordered_json::object();
    }
    identityNode["playerName"] = account.playerName;
    identityNode["playerNameTemp"] = account.playerNameTemp;
    identityNode["guildName"] = account.guildName;
    identityNode["titleCustom"] = account.titleCustom;
    identityNode["characterClass"] = account.characterClass;
    identityNode["gender"] = account.gender;
    identityNode["category"] = account.category;

    ordered_json& flagsNode = root["flags"];
    if (!flagsNode.is_object())
    {
        flagsNode = ordered_json::object();
    }
    flagsNode["sharing"] = account.sharing;
    flagsNode["retaliate"] = account.retaliate;
    flagsNode["demo"] = account.demo;
    flagsNode["newPlayer"] = account.newPlayer;
    flagsNode["isDead"] = account.isDead;
    flagsNode["cursed"] = account.cursed;
    flagsNode["mute"] = account.mute;
    flagsNode["poison"] = account.poison;
    flagsNode["orbOfSeeing"] = account.orbOfSeeing;

    ordered_json& positionNode = root["position"];
    if (!positionNode.is_object())
    {
        positionNode = ordered_json::object();
    }
    positionNode["row"] = account.row;
    positionNode["col"] = account.col;
    positionNode["skinTone"] = account.skinTone;
    positionNode["thiefUntil"] = account.thiefUntil;
    positionNode["title"] = account.title;
    positionNode["hairColor"] = account.hairColor;
    positionNode["hairStyle"] = account.hairStyle;

    ordered_json& statsNode = root["stats"];
    if (!statsNode.is_object())
    {
        statsNode = ordered_json::object();
    }
    statsNode["hunger"] = account.hunger;
    statsNode["strength"] = account.strength;
    statsNode["intelligence"] = account.intelligence;
    statsNode["dexterity"] = account.dexterity;
    statsNode["hitPoints"] = account.hitPoints;
    statsNode["magicPoints"] = account.magicPoints;
    statsNode["stamina"] = account.stamina;

    ordered_json equipmentArray = ordered_json::array();
    for (const int slot : account.equipment)
    {
        equipmentArray.push_back(slot);
    }
    root["equipment"] = std::move(equipmentArray);

    ordered_json skillsObject = ordered_json::object();
    for (std::size_t index = 0; index < kStoredSkillNames.size(); ++index)
    {
        skillsObject[kStoredSkillNames[index]] = account.skillLevels[index];
    }
    root["skills"] = std::move(skillsObject);
    root["inventory"] = SerializeItemSlots(account.inventory);
    root["bank"] = SerializeItemSlots(account.bank);
    root["pets"] = SerializePets(account.pets);
    root["hotkeys"] = SerializeHotkeys(account.hotkeys);

    return root.dump(2, ' ', false, nlohmann::json::error_handler_t::replace);
}


bool WriteAccountJsonFile(std::string_view resolvedPath, const AccountRecord& account, std::string& errorMessage)
{
    const std::string serialized = SerializeAccountJson(account);
    const ParseAccountResult verification = ParseJsonAccount(serialized);
    if (!verification.success)
    {
        errorMessage = std::string("Serialized account JSON failed verification: ") + verification.errorMessage;
        return false;
    }

    const std::string finalPath(resolvedPath);
    const std::string tempPath = finalPath + ".tmp";

    {
        std::ofstream stream(tempPath, std::ios::out | std::ios::trunc | std::ios::binary);
        if (!stream.is_open())
        {
            errorMessage = "Unable to open temporary account file for writing.";
            return false;
        }

        stream << serialized;
        stream << '\n';
        stream.flush();
        if (!stream.good())
        {
            stream.close();
            (void)std::remove(tempPath.c_str());
            errorMessage = "Writing temporary account JSON failed.";
            return false;
        }
    }

    if (!ReplaceAccountFile(tempPath, finalPath))
    {
        (void)std::remove(tempPath.c_str());
        errorMessage = "Replacing account file with JSON output failed.";
        return false;
    }

    return true;
}

} // namespace OberinAccountPersistence
