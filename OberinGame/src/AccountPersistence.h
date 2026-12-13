// Account persistence codec.
// Owns the version-1 line-format reader and version-2 JSON serializer/parser so
// later login/save/create paths can share one typed account-file model.

#ifndef OBERIN_ACCOUNT_PERSISTENCE_H
#define OBERIN_ACCOUNT_PERSISTENCE_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

namespace OberinAccountPersistence
{

inline constexpr std::size_t kAccountEquipmentSlots = 13;
inline constexpr std::size_t kAccountInventorySlots = 39;
inline constexpr std::size_t kAccountPetSlots = 7;
inline constexpr std::size_t kAccountSkillCount = 33;
inline constexpr int kLegacyAccountSchemaVersion = 1;
inline constexpr int kJsonAccountSchemaVersion = 2;

using ordered_json = nlohmann::ordered_json;

struct ItemSlot
{
    std::uint16_t itemId = 0;
    std::uint16_t itemCount = 0;
};

struct PetRecord
{
    std::uint16_t petType = 0;
    std::string petName = "None";
    std::uint32_t petExperience = 0;
    int petHealth = 0;
    bool lastActive = false;
};

struct HotkeyRecord
{
    std::string text;
    std::uint16_t actionId = 0;
    std::uint16_t keyCode = 0;
    std::uint16_t modifierKey = 0;
};

struct AccountRecord
{
    ordered_json preservedRoot = ordered_json::object();

    std::string kind = "oberin-account";
    int schemaVersion = kJsonAccountSchemaVersion;

    std::string userName;
    std::string email;
    int legacyAccountNumber = 0;

    std::string passwordPhc;
    std::string legacyPlaintextPassword;

    std::string playerName;
    std::string playerNameTemp = "None";
    std::string guildName = "None";
    std::string titleCustom = "None";
    int characterClass = 0;
    int gender = 0;
    int category = 0;

    bool sharing = false;
    bool retaliate = true;
    int demo = 0;
    bool newPlayer = true;
    bool isDead = false;
    int cursed = 0;
    bool mute = false;
    int poison = 0;
    bool orbOfSeeing = true;

    int row = 1932;
    int col = 1715;
    int skinTone = 1;
    int thiefUntil = 0;
    int title = 0;
    int hairColor = 0;
    int hairStyle = 0;

    int hunger = 7000;
    int strength = 0;
    int intelligence = 0;
    int dexterity = 0;
    int hitPoints = 0;
    int magicPoints = 0;
    int stamina = 0;

    std::array<int, kAccountEquipmentSlots> equipment = {};
    std::array<int, kAccountSkillCount> skillLevels = {};
    std::array<ItemSlot, kAccountInventorySlots> inventory = {};
    std::array<ItemSlot, kAccountInventorySlots> bank = {};
    std::array<PetRecord, kAccountPetSlots> pets = {};
    std::vector<HotkeyRecord> hotkeys;
};

struct ParseAccountResult
{
    bool success = false;
    int sourceSchemaVersion = 0;
    std::string errorMessage;
    AccountRecord account;
};

ParseAccountResult ParseLegacyAccountV1(std::string_view fileText, std::string_view email = {});
ParseAccountResult ParseJsonAccount(std::string_view fileText);
AccountRecord CreateVersion2AccountFromLegacy(const AccountRecord& legacyAccount, std::string_view encodedPasswordPhc);
std::string SerializeAccountJson(const AccountRecord& account);
bool WriteAccountJsonFile(std::string_view resolvedPath, const AccountRecord& account, std::string& errorMessage);
bool LooksLikeJsonAccountFile(std::string_view fileText);
const std::array<const char*, kAccountSkillCount>& StoredSkillNames();

} // namespace OberinAccountPersistence

#endif // OBERIN_ACCOUNT_PERSISTENCE_H
