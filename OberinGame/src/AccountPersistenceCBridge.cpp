#include "AccountPasswordHash.h"
#include "AccountPersistence.h"
#include "AccountPersistenceCBridge.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

#include "Toolbox.h"
#include "AccountLoadParity.h"
#include "Players.h"
#include "Creatures.h"
#include "OberinPasswordPolicy.h"
#include "PlayerHotkeys.h"
#include "RuntimePaths.h"

#ifdef end
#undef end
#endif

namespace
{
namespace fs = std::filesystem;


std::string ResolveAccountPath(const char* userName, const char* mode)
{
    char requestedPath[256];
    char resolvedPath[4096];
    RuntimePathResolutionInfo info = {};

    if (userName == nullptr)
    {
        return {};
    }

    if (snprintf(requestedPath, sizeof(requestedPath), "Accounts/%s", userName) >= static_cast<int>(sizeof(requestedPath)))
    {
        return {};
    }

    if (rp_ResolvePathForOpen(requestedPath, mode, resolvedPath, sizeof(resolvedPath), &info) == 0)
    {
        return {};
    }

    return std::string(resolvedPath);
}

void SetErrorMessage(char errorMessage[kStringLength], const std::string& message)
{
    if (errorMessage != nullptr)
    {
        std::snprintf(errorMessage, kStringLength, "%s", message.c_str());
    }
}

std::string ResolveAccountsDirectoryPath()
{
    char requestedPath[256];
    char resolvedPath[4096];
    RuntimePathResolutionInfo info = {};

    if (std::snprintf(requestedPath, sizeof(requestedPath), "%s", "Accounts/.migration_probe") >= static_cast<int>(sizeof(requestedPath)))
    {
        return {};
    }

    if (rp_ResolvePathForOpen(requestedPath, "w", resolvedPath, sizeof(resolvedPath), &info) == 0)
    {
        return {};
    }

    return fs::path(resolvedPath).parent_path().string();
}

bool IsBlockedLegacyPasswordLength(std::string_view plaintextPassword)
{
    return plaintextPassword.size() > kOberinPasswordMaxLength;
}

bool ReadFileText(const std::string& path, std::string& fileText)
{
    std::ifstream stream(path, std::ios::in | std::ios::binary);
    if (!stream.is_open())
    {
        return false;
    }

    fileText.assign(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
    return true;
}

void CopyStringTruncated(char* destination, std::size_t destinationSize, const std::string& source)
{
    if (destination == nullptr || destinationSize == 0)
    {
        return;
    }

    std::snprintf(destination, destinationSize, "%s", source.c_str());
}

int ComputeStoredThiefHours(unsigned long thiefUntil)
{
    if (thiefUntil > 0)
    {
        const unsigned long now = TickCount();
        if (thiefUntil < now)
        {
            return 0;
        }
        return static_cast<int>((thiefUntil - now) / 3600);
    }
    return 0;
}

void PopulateRuntimeStateFromAccount(const OberinAccountPersistence::AccountRecord& account,
                                     playerType* player,
                                     creatureType* creature)
{
    CopyStringTruncated(player->userName, sizeof(player->userName), account.userName);
    CopyStringTruncated(player->password, sizeof(player->password), account.passwordPhc);
    CopyStringTruncated(player->playerName, sizeof(player->playerName), account.playerName);
    CopyStringTruncated(player->playerNameTemp, sizeof(player->playerNameTemp), account.playerNameTemp);
    CopyStringTruncated(player->guildName, sizeof(player->guildName), account.guildName);
    CopyStringTruncated(player->titleCustom, sizeof(player->titleCustom), account.titleCustom);

    player->characterClass = static_cast<UInt8>(account.characterClass);
    player->sharing = static_cast<TBoolean>(account.sharing);
    player->retaliate = static_cast<TBoolean>(account.retaliate);
    player->demo = static_cast<TBoolean>(account.demo);
    player->newPlayer = static_cast<TBoolean>(account.newPlayer);
    player->accountNumber = account.legacyAccountNumber;
    player->title = account.title;
    player->gender = static_cast<UInt8>(account.gender);
    player->category = static_cast<UInt8>(account.category);
    player->dead = static_cast<UInt8>(account.isDead);
    player->curse = static_cast<UInt16>(account.cursed);
    player->hairColor = static_cast<UInt8>(account.hairColor);
    player->hairStyle = static_cast<UInt8>(account.hairStyle);
    player->orbOfSeeingEnabled = static_cast<TBoolean>(account.orbOfSeeing);
    player->thiefUntil = TickCount() + static_cast<unsigned long>(account.thiefUntil * 3600);

    creature->row = static_cast<UInt16>(account.row);
    creature->col = static_cast<UInt16>(account.col);
    creature->skinTone = account.skinTone;
    creature->mute = static_cast<TBoolean>(account.mute);
    creature->poison = static_cast<UInt8>(account.poison);
    creature->hunger = account.hunger;
    creature->strength = static_cast<UInt8>(account.strength);
    creature->intelligence = static_cast<UInt8>(account.intelligence);
    creature->dexterity = static_cast<UInt8>(account.dexterity);
    creature->hitPoints = account.hitPoints;
    creature->magicPoints = account.magicPoints;
    creature->stamina = account.stamina;

    for (std::size_t index = 0; index < account.equipment.size(); ++index)
    {
        player->arm[index] = static_cast<UInt16>(account.equipment[index]);
    }
    for (std::size_t index = 0; index < account.skillLevels.size(); ++index)
    {
        player->skill[index].level = account.skillLevels[index];
    }
    for (std::size_t index = 0; index < account.inventory.size(); ++index)
    {
        creature->inventory[index].itemID = account.inventory[index].itemId;
        creature->inventory[index].itemCount = account.inventory[index].itemCount;
        player->bank[index].itemID = account.bank[index].itemId;
        player->bank[index].itemCount = account.bank[index].itemCount;
    }
    for (std::size_t index = 0; index < account.pets.size(); ++index)
    {
        player->petType[index] = account.pets[index].petType;
        player->petExperience[index] = account.pets[index].petExperience;
        player->petHealth[index] = account.pets[index].petHealth;
        player->petLastActive[index] = static_cast<TBoolean>(account.pets[index].lastActive);
        CopyStringTruncated(player->petName[index], sizeof(player->petName[index]), account.pets[index].petName);
    }

    player->hotkeys.array = nullptr;
    player->hotkeys.used = 0;
    player->hotkeys.size = 0;
    plh_Initialize(&player->hotkeys);
    for (const auto& hotkey : account.hotkeys)
    {
        PlayerHotkeyItem item = {};
        CopyStringTruncated(item.text, sizeof(item.text), hotkey.text);
        item.actionId = hotkey.actionId;
        item.keyCode = hotkey.keyCode;
        item.modifierKey = hotkey.modifierKey;
        plh_AddOrChangeHotkey(&player->hotkeys, item);
    }

}

void UpdateAccountFromRuntimeState(const playerType* player,
                                   const creatureType* creature,
                                   OberinAccountPersistence::AccountRecord& account)
{
    account.kind = "oberin-account";
    account.schemaVersion = OberinAccountPersistence::kJsonAccountSchemaVersion;
    account.userName = player->userName;
    account.playerName = player->playerName;
    account.playerNameTemp = player->playerNameTemp;
    account.guildName = player->guildName;
    account.titleCustom = player->titleCustom;
    account.characterClass = player->characterClass;
    account.gender = player->gender;
    account.category = player->category;
    account.sharing = player->sharing;
    account.retaliate = player->retaliate;
    account.demo = player->demo;
    account.newPlayer = player->newPlayer;
    account.legacyAccountNumber = player->accountNumber;
    account.isDead = player->dead;
    account.cursed = player->curse;
    account.mute = creature->mute;
    account.poison = creature->poison;
    account.orbOfSeeing = player->orbOfSeeingEnabled;
    account.row = creature->row;
    account.col = creature->col;
    account.skinTone = creature->skinTone;
    account.thiefUntil = ComputeStoredThiefHours(player->thiefUntil);
    account.title = player->title;
    account.hairColor = player->hairColor;
    account.hairStyle = player->hairStyle;
    account.hunger = creature->hunger;
    account.strength = creature->strength;
    account.intelligence = creature->intelligence;
    account.dexterity = creature->dexterity;
    account.hitPoints = creature->hitPoints;
    account.magicPoints = creature->magicPoints;
    account.stamina = creature->stamina;

    for (std::size_t index = 0; index < account.equipment.size(); ++index)
    {
        account.equipment[index] = player->arm[index];
    }
    for (std::size_t index = 0; index < account.skillLevels.size(); ++index)
    {
        account.skillLevels[index] = player->skill[index].level;
    }
    for (std::size_t index = 0; index < account.inventory.size(); ++index)
    {
        account.inventory[index].itemId = creature->inventory[index].itemID;
        account.inventory[index].itemCount = creature->inventory[index].itemCount;
        account.bank[index].itemId = player->bank[index].itemID;
        account.bank[index].itemCount = player->bank[index].itemCount;
    }
    for (std::size_t index = 0; index < account.pets.size(); ++index)
    {
        account.pets[index].petType = player->petType[index];
        account.pets[index].petExperience = player->petExperience[index];
        account.pets[index].petHealth = player->petHealth[index];
        account.pets[index].lastActive = player->petLastActive[index];
        account.pets[index].petName = player->petName[index];
    }

    account.hotkeys.clear();
    account.hotkeys.reserve(player->hotkeys.used);
    for (std::size_t index = 0; index < player->hotkeys.used; ++index)
    {
        const PlayerHotkeyItem& item = player->hotkeys.array[index];
        account.hotkeys.push_back(OberinAccountPersistence::HotkeyRecord{
            item.text,
            item.actionId,
            item.keyCode,
            item.modifierKey,
        });
    }
}

} // namespace

extern "C" TBoolean apb_TryLogonJsonAccount(const char* userName,
                                             const char* password,
                                             playerType* player,
                                             creatureType* creature,
                                             TBoolean passwordRequired,
                                             TBoolean* handled,
                                             char errorMessage[kStringLength])
{
    if (handled != nullptr)
    {
        *handled = false;
    }
    if (errorMessage != nullptr)
    {
        errorMessage[0] = '\0';
    }

    const std::string resolvedPath = ResolveAccountPath(userName, "r");
    if (resolvedPath.empty())
    {
        return false;
    }

    std::string fileText;
    if (!ReadFileText(resolvedPath, fileText))
    {
        return false;
    }

    if (!OberinAccountPersistence::LooksLikeJsonAccountFile(fileText))
    {
        return false;
    }

    if (handled != nullptr)
    {
        *handled = true;
    }

    const auto parsed = OberinAccountPersistence::ParseJsonAccount(fileText);
    if (!parsed.success)
    {
        if (errorMessage != nullptr)
        {
            CopyStringTruncated(errorMessage, kStringLength, parsed.errorMessage);
        }
        return false;
    }

    if (passwordRequired)
    {
        const auto verify = OberinAccountPasswordHash::VerifyPasswordArgon2id(password, parsed.account.passwordPhc);
        if (!verify.success || !verify.matches)
        {
            if (errorMessage != nullptr)
            {
                const std::string message = verify.errorMessage.empty() ? "Invalid user name or password." : verify.errorMessage;
                CopyStringTruncated(errorMessage, kStringLength, message);
            }
            return false;
        }
    }

    if (parsed.account.passwordPhc.size() >= sizeof(player->password))
    {
        if (errorMessage != nullptr)
        {
            CopyStringTruncated(
                errorMessage,
                kStringLength,
                "Stored password hash exceeded player password buffer.");
        }
        return false;
    }

    PopulateRuntimeStateFromAccount(parsed.account, player, creature);
    if (!alp_ApplyLegacyLoadParity(player, creature, errorMessage))
    {
        return false;
    }
    return true;
}

extern "C" TBoolean apb_TrySaveJsonAccount(const playerType* player,
                                            const creatureType* creature,
                                            TBoolean* handled,
                                            char errorMessage[kStringLength])
{
    if (handled != nullptr)
    {
        *handled = false;
    }
    if (errorMessage != nullptr)
    {
        errorMessage[0] = '\0';
    }
    if (player == nullptr || creature == nullptr || player->userName[0] == '\0')
    {
        SetErrorMessage(errorMessage, "JSON account save failed: player state is missing or has no user name.");
        if (handled != nullptr)
        {
            *handled = true;
        }
        return false;
    }

    const std::string resolvedReadPath = ResolveAccountPath(player->userName, "r");
    if (resolvedReadPath.empty())
    {
        SetErrorMessage(errorMessage, std::string("JSON account save failed: unable to resolve account read path for user '") + player->userName + "'.");
        if (handled != nullptr)
        {
            *handled = true;
        }
        return false;
    }

    std::string fileText;
    if (!ReadFileText(resolvedReadPath, fileText))
    {
        SetErrorMessage(errorMessage,
                        std::string("JSON account save failed for user '") +
                            player->userName +
                            "': unable to read existing account file '" +
                            resolvedReadPath +
                            "'.");
        if (handled != nullptr)
        {
            *handled = true;
        }
        return false;
    }

    if (handled != nullptr)
    {
        *handled = true;
    }

    const std::string resolvedWritePath = ResolveAccountPath(player->userName, "w");
    if (resolvedWritePath.empty())
    {
        SetErrorMessage(errorMessage, std::string("JSON account save failed: unable to resolve account write path for user '") + player->userName + "'.");
        return false;
    }

    OberinAccountPersistence::AccountRecord account;
    if (OberinAccountPersistence::LooksLikeJsonAccountFile(fileText))
    {
        auto parsed = OberinAccountPersistence::ParseJsonAccount(fileText);
        if (!parsed.success)
        {
            SetErrorMessage(errorMessage,
                            std::string("JSON account save failed for user '") +
                                player->userName +
                                "': existing JSON account file could not be parsed: " +
                                parsed.errorMessage);
            return false;
        }
        account = std::move(parsed.account);
    }
    else
    {
        // Legacy reads remain supported during migration, but every successful
        // save now rewrites the account file as version-2 JSON.
        auto parsed = OberinAccountPersistence::ParseLegacyAccountV1(fileText);
        if (!parsed.success)
        {
            SetErrorMessage(errorMessage,
                            std::string("JSON account save failed for user '") +
                                player->userName +
                                "': existing legacy account file could not be parsed: " +
                                parsed.errorMessage);
            return false;
        }

        const auto hashResult = OberinAccountPasswordHash::HashPasswordArgon2id(parsed.account.legacyPlaintextPassword);
        if (!hashResult.success)
        {
            const std::string message = hashResult.errorMessage.empty()
                ? "Unable to hash legacy account password during JSON save."
                : hashResult.errorMessage;
            SetErrorMessage(errorMessage,
                            std::string("JSON account save failed for user '") +
                                player->userName +
                                "': " +
                                message);
            return false;
        }

        account = OberinAccountPersistence::CreateVersion2AccountFromLegacy(parsed.account, hashResult.encodedHash);
    }

    UpdateAccountFromRuntimeState(player, creature, account);

    std::string writeError;
    if (!OberinAccountPersistence::WriteAccountJsonFile(resolvedWritePath, account, writeError))
    {
        SetErrorMessage(errorMessage,
                        std::string("JSON account save failed for user '") +
                            player->userName +
                            "': unable to write updated account file at '" +
                            resolvedWritePath +
                            "': " +
                            writeError);
        return false;
    }

    return true;
}


extern "C" TBoolean apb_TryUpgradeLegacyAccountToJson(const char* userName,
                                                       const char* password,
                                                       const playerType* player,
                                                       const creatureType* creature,
                                                       char errorMessage[kStringLength])
{
    if (errorMessage != nullptr)
    {
        errorMessage[0] = '\0';
    }
    if (userName == nullptr || player == nullptr || creature == nullptr)
    {
        return false;
    }

    const std::string resolvedPath = ResolveAccountPath(userName, "r");
    if (resolvedPath.empty())
    {
        if (errorMessage != nullptr)
        {
            CopyStringTruncated(errorMessage, kStringLength, "Unable to resolve legacy account path for upgrade.");
        }
        return false;
    }

    std::string fileText;
    if (!ReadFileText(resolvedPath, fileText))
    {
        if (errorMessage != nullptr)
        {
            CopyStringTruncated(errorMessage, kStringLength, "Unable to read legacy account file for upgrade.");
        }
        return false;
    }

    if (OberinAccountPersistence::LooksLikeJsonAccountFile(fileText))
    {
        return true;
    }

    const auto hashResult = OberinAccountPasswordHash::HashPasswordArgon2id(password);
    if (!hashResult.success)
    {
        if (errorMessage != nullptr)
        {
            const std::string message = hashResult.errorMessage.empty() ? "Unable to hash legacy account password." : hashResult.errorMessage;
            CopyStringTruncated(errorMessage, kStringLength, message);
        }
        return false;
    }

    OberinAccountPersistence::AccountRecord account;
    UpdateAccountFromRuntimeState(player, creature, account);
    account.userName = userName;
    if (account.playerName.empty())
    {
        account.playerName = userName;
    }
    account.passwordPhc = hashResult.encodedHash;

    std::string writeError;
    if (!OberinAccountPersistence::WriteAccountJsonFile(resolvedPath, account, writeError))
    {
        if (errorMessage != nullptr)
        {
            CopyStringTruncated(errorMessage, kStringLength, writeError);
        }
        return false;
    }

    return true;
}


extern "C" TBoolean apb_AuditAccountMigration(int* totalAccounts,
                                               int* jsonAccounts,
                                               int* legacyAccounts,
                                               int* blockedAccounts,
                                               char errorMessage[kStringLength])
{
    if (totalAccounts != nullptr) *totalAccounts = 0;
    if (jsonAccounts != nullptr) *jsonAccounts = 0;
    if (legacyAccounts != nullptr) *legacyAccounts = 0;
    if (blockedAccounts != nullptr) *blockedAccounts = 0;
    if (errorMessage != nullptr) errorMessage[0] = '\0';

    const std::string accountsDir = ResolveAccountsDirectoryPath();
    if (accountsDir.empty())
    {
        if (errorMessage != nullptr)
            CopyStringTruncated(errorMessage, kStringLength, "Unable to resolve Accounts directory.");
        return false;
    }

    std::error_code ec;
    for (const fs::directory_entry& entry : fs::directory_iterator(accountsDir, ec))
    {
        if (ec)
        {
            if (errorMessage != nullptr)
                CopyStringTruncated(errorMessage, kStringLength, "Failed while scanning Accounts directory.");
            return false;
        }
        if (!entry.is_regular_file())
            continue;

        if (totalAccounts != nullptr)
            (*totalAccounts)++;

        std::string fileText;
        if (!ReadFileText(entry.path().string(), fileText))
            continue;

        if (OberinAccountPersistence::LooksLikeJsonAccountFile(fileText))
        {
            if (jsonAccounts != nullptr)
                (*jsonAccounts)++;
            continue;
        }

        const auto parsed = OberinAccountPersistence::ParseLegacyAccountV1(fileText);
        if (!parsed.success)
            continue;

        if (legacyAccounts != nullptr)
            (*legacyAccounts)++;
        if (blockedAccounts != nullptr && IsBlockedLegacyPasswordLength(parsed.account.legacyPlaintextPassword))
            (*blockedAccounts)++;
    }

    return true;
}

extern "C" TBoolean apb_UpgradeAllLegacyAccounts(int* convertedAccounts,
                                                  int* alreadyJsonAccounts,
                                                  int* blockedAccounts,
                                                  int* failedAccounts,
                                                  char errorMessage[kStringLength])
{
    if (convertedAccounts != nullptr) *convertedAccounts = 0;
    if (alreadyJsonAccounts != nullptr) *alreadyJsonAccounts = 0;
    if (blockedAccounts != nullptr) *blockedAccounts = 0;
    if (failedAccounts != nullptr) *failedAccounts = 0;
    if (errorMessage != nullptr) errorMessage[0] = '\0';

    const std::string accountsDir = ResolveAccountsDirectoryPath();
    if (accountsDir.empty())
    {
        if (errorMessage != nullptr)
            CopyStringTruncated(errorMessage, kStringLength, "Unable to resolve Accounts directory.");
        return false;
    }

    std::error_code ec;
    for (const fs::directory_entry& entry : fs::directory_iterator(accountsDir, ec))
    {
        if (ec)
        {
            if (errorMessage != nullptr)
                CopyStringTruncated(errorMessage, kStringLength, "Failed while scanning Accounts directory.");
            return false;
        }
        if (!entry.is_regular_file())
            continue;

        std::string fileText;
        if (!ReadFileText(entry.path().string(), fileText))
        {
            if (failedAccounts != nullptr)
                (*failedAccounts)++;
            continue;
        }

        if (OberinAccountPersistence::LooksLikeJsonAccountFile(fileText))
        {
            if (alreadyJsonAccounts != nullptr)
                (*alreadyJsonAccounts)++;
            continue;
        }

        const auto parsed = OberinAccountPersistence::ParseLegacyAccountV1(fileText);
        if (!parsed.success)
        {
            if (failedAccounts != nullptr)
                (*failedAccounts)++;
            continue;
        }

        if (IsBlockedLegacyPasswordLength(parsed.account.legacyPlaintextPassword))
        {
            if (blockedAccounts != nullptr)
                (*blockedAccounts)++;
            continue;
        }

        const auto hashResult = OberinAccountPasswordHash::HashPasswordArgon2id(parsed.account.legacyPlaintextPassword);
        if (!hashResult.success)
        {
            if (failedAccounts != nullptr)
                (*failedAccounts)++;
            continue;
        }

        auto upgraded = OberinAccountPersistence::CreateVersion2AccountFromLegacy(parsed.account, hashResult.encodedHash);
        std::string writeError;
        if (!OberinAccountPersistence::WriteAccountJsonFile(entry.path().string(), upgraded, writeError))
        {
            if (failedAccounts != nullptr)
                (*failedAccounts)++;
            continue;
        }

        if (convertedAccounts != nullptr)
            (*convertedAccounts)++;
    }

    return true;
}
