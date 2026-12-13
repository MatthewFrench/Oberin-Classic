// Match the production bridge's Windows SDK exclusions. OpenPlay includes
// Windows.h, whose drawing and window names otherwise collide with Pomme.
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

#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

#include "AccountPasswordHash.h"
#include "AccountPersistence.h"
#include "AccountPersistenceCBridge.h"
#include "Items.h"
#include "OberinPasswordPolicy.h"
#include "Players.h"
#include "Creatures.h"
#include "PlayerHotkeys.h"
#include "RuntimePaths.h"

namespace fs = std::filesystem;

extern "C" UInt32 TickCount()
{
    return 1000;
}

extern "C" unsigned int oberin_Random(void)
{
    return 0;
}

extern "C" UInt8 sk_GetSkillLevel(UInt32 points)
{
    return static_cast<UInt8>(points);
}

extern "C" TBoolean in_CanGroup(int item)
{
    return item == 1 ? true : false;
}

extern "C" {
int maxSkillLevel[7][kMaxSkills];
itemDurabilitySetting itemDurabilitySettings[kMaxItems];
itemType itemList[kMaxItems];
}

extern "C" void plh_Initialize(PlayerHotkeyArray* array)
{
    array->array = nullptr;
    array->used = 0;
    array->size = 0;
}

extern "C" void plh_Free(PlayerHotkeyArray* array)
{
    free(array->array);
    array->array = nullptr;
    array->used = 0;
    array->size = 0;
}

extern "C" void plh_InsertHotkey(PlayerHotkeyArray* array, PlayerHotkeyItem item)
{
    if (array->used == array->size)
    {
        array->size = array->size == 0 ? 2 : array->size * 2;
        array->array = static_cast<PlayerHotkeyItem*>(realloc(array->array, array->size * sizeof(PlayerHotkeyItem)));
    }
    array->array[array->used++] = item;
}

extern "C" void plh_AddOrChangeHotkey(PlayerHotkeyArray* array, PlayerHotkeyItem item)
{
    for (std::size_t index = 0; index < array->used; ++index)
    {
        if (array->array[index].modifierKey == item.modifierKey &&
            array->array[index].keyCode == item.keyCode)
        {
            array->array[index] = item;
            return;
        }
    }

    plh_InsertHotkey(array, item);
}

namespace
{
class ScopedEnvVar
{
public:
    ScopedEnvVar(const char* name, const std::string& value)
        : name_(name)
    {
        const char* existing = std::getenv(name_);
        if (existing != nullptr)
        {
            hadOldValue_ = true;
            oldValue_ = existing;
        }
#if defined(_WIN32)
        _putenv_s(name_, value.c_str());
#else
        setenv(name_, value.c_str(), 1);
#endif
    }

    ~ScopedEnvVar()
    {
        if (hadOldValue_)
        {
#if defined(_WIN32)
            _putenv_s(name_, oldValue_.c_str());
#else
            setenv(name_, oldValue_.c_str(), 1);
#endif
        }
        else
        {
#if defined(_WIN32)
            _putenv_s(name_, "");
#else
            unsetenv(name_);
#endif
        }
    }

private:
    const char* name_;
    bool hadOldValue_ = false;
    std::string oldValue_;
};

class ScopedWorkingDirectory
{
public:
    explicit ScopedWorkingDirectory(const fs::path& path)
        : original_(fs::current_path())
    {
        fs::current_path(path);
    }

    ~ScopedWorkingDirectory()
    {
        Restore();
    }

    void Restore() const
    {
        fs::current_path(original_);
    }

private:
    fs::path original_;
};

fs::path CreateTempDir(const std::string& stem)
{
    const fs::path path = fs::temp_directory_path() / fs::path("oberin_account_bridge_" + stem + "_" + std::to_string(std::rand()));
    fs::remove_all(path);
    fs::create_directories(path);
    return path;
}

std::string ReadFile(const fs::path& path)
{
    std::ifstream input(path, std::ios::binary);
    REQUIRE(input.is_open());
    return std::string(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>());
}

void ResetParityFixtures()
{
    std::memset(maxSkillLevel, 0, sizeof(maxSkillLevel));
    std::memset(itemDurabilitySettings, 0, sizeof(itemDurabilitySettings));
    std::memset(itemList, 0, sizeof(itemList));
}

OberinAccountPersistence::AccountRecord BuildJsonAccount(const std::string& name, const std::string& password = "secret-pass")
{
    OberinAccountPersistence::AccountRecord account;
    account.kind = "oberin-account";
    account.schemaVersion = OberinAccountPersistence::kJsonAccountSchemaVersion;
    account.userName = name;
    account.email = name + "@example.com";
    const auto hashResult = OberinAccountPasswordHash::HashPasswordArgon2id(password);
    REQUIRE(hashResult.success);
    account.passwordPhc = hashResult.encodedHash;
    account.playerName = name;
    account.playerNameTemp = "None";
    account.guildName = "Guild";
    account.titleCustom = "Title";
    account.characterClass = 3;
    account.gender = 0;
    account.category = 3;
    account.sharing = false;
    account.retaliate = true;
    account.demo = 0;
    account.newPlayer = true;
    account.row = 1932;
    account.col = 1715;
    account.skinTone = 1;
    account.title = 4999;
    account.hunger = 7000;
    account.strength = 40;
    account.intelligence = 20;
    account.dexterity = 40;
    account.hitPoints = 40;
    account.magicPoints = 20;
    account.stamina = 40;
    account.preservedRoot = OberinAccountPersistence::ordered_json{{"metadata", OberinAccountPersistence::ordered_json{{"note", "keep-me"}}}};
    return account;
}
}

TEST_CASE("JSON bridge logon populates runtime state and saves preserve metadata", "[oberin][account][bridge]")
{
    ResetParityFixtures();

    const fs::path legacyRoot = CreateTempDir("cwd");
    const fs::path serverRoot = CreateTempDir("server");
    const fs::path clientRoot = CreateTempDir("client");
    const fs::path accountPath = serverRoot / "Accounts" / "Bridgeuser";
    fs::create_directories(accountPath.parent_path());

    const ScopedWorkingDirectory cwd(legacyRoot);
    const ScopedEnvVar role("OBERIN_RUNTIME_FORCE_ROLE", "server");
    const ScopedEnvVar server("OBERIN_RUNTIME_SERVER_ROOT", serverRoot.string());
    const ScopedEnvVar client("OBERIN_RUNTIME_CLIENT_ROOT", clientRoot.string());

    auto account = BuildJsonAccount("Bridgeuser");
    account.pets[0].petType = 17;
    account.pets[0].petName = "Stablefang";
    account.pets[0].petExperience = 12345;
    account.pets[0].petHealth = 67;
    account.pets[0].lastActive = true;
    account.hotkeys.push_back(OberinAccountPersistence::HotkeyRecord{"first", 1, 44, 0});
    account.hotkeys.push_back(OberinAccountPersistence::HotkeyRecord{"second", 2, 44, 0});
    std::string writeError;
    REQUIRE(OberinAccountPersistence::WriteAccountJsonFile(accountPath.string(), account, writeError));

    playerType player = {};
    creatureType creature = {};
    char password[kStringLength] = "secret-pass";
    TBoolean handled = false;
    char errorMessage[kStringLength] = "";

    REQUIRE(apb_TryLogonJsonAccount(const_cast<char*>("Bridgeuser"), password, &player, &creature, true, &handled, errorMessage));
    REQUIRE(handled);
    CHECK(std::string(player.userName) == "Bridgeuser");
    CHECK(std::string(player.playerName) == "Bridgeuser");
    CHECK(std::string(player.guildName) == "Guild");
    CHECK(std::string(player.password).rfind("$argon2id$", 0) == 0);
    CHECK(std::string(password) == "secret-pass");
    CHECK(player.pet[0] == 0);
    CHECK(player.petType[0] == 17);
    CHECK(player.petInStable[0]);
    CHECK(player.petLastActive[0]);
    CHECK(std::string(player.petName[0]) == "Stablefang");
    REQUIRE(player.hotkeys.used == 1);
    CHECK(std::string(player.hotkeys.array[0].text) == "second");
    CHECK(player.hotkeys.array[0].actionId == 2);

    player.title = 1234;
    creature.hitPoints = 37;

    REQUIRE(apb_TrySaveJsonAccount(&player, &creature, &handled, errorMessage));
    REQUIRE(handled);

    const auto parsed = OberinAccountPersistence::ParseJsonAccount(ReadFile(accountPath));
    REQUIRE(parsed.success);
    CHECK(parsed.account.title == 1234);
    CHECK(parsed.account.hitPoints == 37);
    CHECK(parsed.account.email == "Bridgeuser@example.com");
    REQUIRE(parsed.account.preservedRoot.contains("metadata"));
    CHECK(parsed.account.preservedRoot["metadata"]["note"] == "keep-me");

    plh_Free(&player.hotkeys);
    cwd.Restore();
    fs::remove_all(legacyRoot);
    fs::remove_all(serverRoot);
    fs::remove_all(clientRoot);
}

TEST_CASE("Offline developer category bootstrap survives native authentication and save", "[oberin][account][bridge]")
{
    ResetParityFixtures();

    const fs::path legacyRoot = CreateTempDir("admin-cwd");
    const fs::path serverRoot = CreateTempDir("admin-server");
    const fs::path clientRoot = CreateTempDir("admin-client");
    const fs::path accountPath = serverRoot / "Accounts" / "Firstadmin";
    fs::create_directories(accountPath.parent_path());

    const ScopedWorkingDirectory cwd(legacyRoot);
    const ScopedEnvVar role("OBERIN_RUNTIME_FORCE_ROLE", "server");
    const ScopedEnvVar server("OBERIN_RUNTIME_SERVER_ROOT", serverRoot.string());
    const ScopedEnvVar client("OBERIN_RUNTIME_CLIENT_ROOT", clientRoot.string());

    const auto original = BuildJsonAccount("Firstadmin");
    auto document = OberinAccountPersistence::ordered_json::parse(
        OberinAccountPersistence::SerializeAccountJson(original));
    // Exactly the schema-2 edit made by the offline bootstrap helper: staff
    // rank is a category, not a replacement for the underlying gameplay class.
    document["identity"]["category"] = 1;
    {
        std::ofstream stream(accountPath, std::ios::binary);
        REQUIRE(stream.is_open());
        stream << document.dump(2) << '\n';
        REQUIRE(stream.good());
    }

    playerType player = {};
    creatureType creature = {};
    TBoolean handled = false;
    char errorMessage[kStringLength] = "";

    REQUIRE(apb_TryLogonJsonAccount("Firstadmin", "secret-pass", &player, &creature, true, &handled, errorMessage));
    REQUIRE(handled);
    CHECK(player.category == 1);
    CHECK(player.characterClass == original.characterClass);
    CHECK(std::string(player.guildName) == original.guildName);
    CHECK(std::string(player.password) == original.passwordPhc);
    CHECK(player.stealth);

    REQUIRE(apb_TrySaveJsonAccount(&player, &creature, &handled, errorMessage));
    const auto saved = OberinAccountPersistence::ParseJsonAccount(ReadFile(accountPath));
    REQUIRE(saved.success);
    CHECK(saved.account.category == 1);
    CHECK(saved.account.characterClass == original.characterClass);
    CHECK(saved.account.guildName == original.guildName);
    CHECK(saved.account.passwordPhc == original.passwordPhc);
    CHECK(saved.account.preservedRoot["metadata"]["note"] == "keep-me");

    plh_Free(&player.hotkeys);
    cwd.Restore();
    fs::remove_all(legacyRoot);
    fs::remove_all(serverRoot);
    fs::remove_all(clientRoot);
}

TEST_CASE("JSON bridge logon does not overwrite auth-packet-sized password buffers", "[oberin][account][bridge]")
{
    ResetParityFixtures();

    const fs::path legacyRoot = CreateTempDir("packet_pwd_cwd");
    const fs::path serverRoot = CreateTempDir("packet_pwd_server");
    const fs::path clientRoot = CreateTempDir("packet_pwd_client");
    const fs::path accountPath = serverRoot / "Accounts" / "Packetuser";
    fs::create_directories(accountPath.parent_path());

    const ScopedWorkingDirectory cwd(legacyRoot);
    const ScopedEnvVar role("OBERIN_RUNTIME_FORCE_ROLE", "server");
    const ScopedEnvVar server("OBERIN_RUNTIME_SERVER_ROOT", serverRoot.string());
    const ScopedEnvVar client("OBERIN_RUNTIME_CLIENT_ROOT", clientRoot.string());

    const std::string packetPassword = "12345678901234567890";
    auto account = BuildJsonAccount("Packetuser", packetPassword);
    std::string writeError;
    REQUIRE(OberinAccountPersistence::WriteAccountJsonFile(accountPath.string(), account, writeError));

    playerType player = {};
    creatureType creature = {};
    struct AuthPacketLikePassword
    {
        char password[kOberinAuthPasswordFieldBytes];
        char canary[8];
    } auth = {};
    std::snprintf(auth.password, sizeof(auth.password), "%s", packetPassword.c_str());
    std::memcpy(auth.canary, "CANARY!", 8);
    TBoolean handled = false;
    char errorMessage[kStringLength] = "";

    REQUIRE(apb_TryLogonJsonAccount("Packetuser", auth.password, &player, &creature, true, &handled, errorMessage));
    REQUIRE(handled);
    CHECK(std::string(auth.password) == packetPassword);
    CHECK(std::memcmp(auth.canary, "CANARY!", 8) == 0);
    CHECK(std::string(player.password).rfind("$argon2id$", 0) == 0);

    plh_Free(&player.hotkeys);
    cwd.Restore();
    fs::remove_all(legacyRoot);
    fs::remove_all(serverRoot);
    fs::remove_all(clientRoot);
}

TEST_CASE("JSON bridge logon applies legacy normalization rules", "[oberin][account][bridge]")
{
    ResetParityFixtures();

    const fs::path legacyRoot = CreateTempDir("parity-cwd");
    const fs::path serverRoot = CreateTempDir("parity-server");
    const fs::path clientRoot = CreateTempDir("parity-client");
    const fs::path accountPath = serverRoot / "Accounts" / "Parityuser";
    fs::create_directories(accountPath.parent_path());

    const ScopedWorkingDirectory cwd(legacyRoot);
    const ScopedEnvVar role("OBERIN_RUNTIME_FORCE_ROLE", "server");
    const ScopedEnvVar server("OBERIN_RUNTIME_SERVER_ROOT", serverRoot.string());
    const ScopedEnvVar client("OBERIN_RUNTIME_CLIENT_ROOT", clientRoot.string());

    auto account = BuildJsonAccount("Parityuser");
    account.playerName = "123456789012345";
    account.playerNameTemp = "abcdefghijklmno";
    account.guildName = "ABCDEFGHIJKLMNOPQRSTUV";
    account.titleCustom = "QRSTUVWXYZABCDEFGHIJK";
    account.category = 0;
    account.skinTone = 0;
    account.hairColor = 99;
    account.skillLevels[kAnatomy] = 6;
    account.inventory[1].itemId = 1;
    account.inventory[1].itemCount = 60000;
    account.inventory[2].itemId = 3;
    account.inventory[2].itemCount = 1;
    account.inventory[3].itemId = 2;
    account.inventory[3].itemCount = 3;
    account.inventory[4].itemId = 1;
    account.inventory[4].itemCount = 2;
    account.bank[0].itemId = 3;
    account.bank[0].itemCount = 1234;
    account.bank[1].itemId = 2;
    account.bank[1].itemCount = 99;
    account.bank[2].itemId = 0;
    account.bank[2].itemCount = 7;
    account.bank[3].itemId = 1;
    account.bank[3].itemCount = 60000;
    account.bank[4].itemId = 2;
    account.bank[4].itemCount = 99;
    account.equipment[kHead] = 2;
    account.pets[0].petType = 17;
    account.pets[0].petName = "123456789012345";
    account.pets[1].petType = 0;
    account.pets[1].petName = "Ghostpet";
    account.pets[1].petExperience = 77;

    maxSkillLevel[3][kAnatomy] = 5;
    itemDurabilitySettings[2].maxDurability = 5;
    itemDurabilitySettings[2].maxDurabilityGM = 2;
    itemList[3].useLocation = kFeet;

    std::string writeError;
    REQUIRE(OberinAccountPersistence::WriteAccountJsonFile(accountPath.string(), account, writeError));

    playerType player = {};
    creatureType creature = {};
    char password[kStringLength] = "secret-pass";
    TBoolean handled = false;
    char errorMessage[kStringLength] = "";

    REQUIRE(apb_TryLogonJsonAccount(const_cast<char*>("Parityuser"), password, &player, &creature, true, &handled, errorMessage));
    REQUIRE(handled);

    CHECK(std::string(player.playerName) == "12345678901234");
    CHECK(std::string(player.playerNameTemp) == "abcdefghijklmn");
    CHECK(std::string(player.guildName) == "ABCDEFGHIJKLMNOPQRST");
    CHECK(std::string(player.titleCustom) == "QRSTUVWXYZABCDEFGHIJ");
    CHECK(creature.skinTone == kSkinToneWhite);
    CHECK(player.hairColor == kBlack);
    CHECK(player.skill[kAnatomy].level == 799);
    CHECK(creature.inventory[1].itemCount == kMaxInventoryItemCount);
    CHECK(player.bank[1].itemCount == 8);
    CHECK(player.bank[2].itemCount == 0);
    // Bank normalization uses each bank slot's own item. The carried slots
    // deliberately have different item types and counts at these indexes.
    CHECK(player.bank[3].itemID == 1);
    CHECK(player.bank[3].itemCount == kMaxInventoryItemCount);
    CHECK(player.bank[4].itemID == 2);
    CHECK(player.bank[4].itemCount == 8);
    CHECK(creature.inventory[3].itemID == 2);
    CHECK(creature.inventory[3].itemCount == 3);
    CHECK(creature.inventory[4].itemID == 1);
    CHECK(creature.inventory[4].itemCount == 2);
    CHECK(player.bank[0].itemID == 3);
    CHECK(player.bank[0].itemCount == 1234);
    CHECK(player.arm[kHead] == 0);
    CHECK(player.petInStable[0]);
    CHECK(std::string(player.petName[0]) == "None");
    CHECK_FALSE(player.petInStable[1]);
    CHECK(std::string(player.petName[1]) == "None");
    CHECK(player.petExperience[1] == 0);

    REQUIRE(apb_TrySaveJsonAccount(&player, &creature, &handled, errorMessage));
    REQUIRE(handled);
    const auto saved = OberinAccountPersistence::ParseJsonAccount(ReadFile(accountPath));
    REQUIRE(saved.success);
    CHECK(saved.account.bank[0].itemCount == 1234);
    CHECK(saved.account.bank[3].itemId == 1);
    CHECK(saved.account.bank[3].itemCount == kMaxInventoryItemCount);
    CHECK(saved.account.bank[4].itemId == 2);
    CHECK(saved.account.bank[4].itemCount == 8);
    CHECK(saved.account.inventory[3].itemCount == 3);
    CHECK(saved.account.inventory[4].itemCount == 2);

    plh_Free(&player.hotkeys);
    cwd.Restore();
    fs::remove_all(legacyRoot);
    fs::remove_all(serverRoot);
    fs::remove_all(clientRoot);
}

TEST_CASE("JSON bridge logon rejects corrupt gender values like legacy logon", "[oberin][account][bridge]")
{
    ResetParityFixtures();

    const fs::path legacyRoot = CreateTempDir("corrupt-gender-cwd");
    const fs::path serverRoot = CreateTempDir("corrupt-gender-server");
    const fs::path clientRoot = CreateTempDir("corrupt-gender-client");
    const fs::path accountPath = serverRoot / "Accounts" / "Corruptuser";
    fs::create_directories(accountPath.parent_path());

    const ScopedWorkingDirectory cwd(legacyRoot);
    const ScopedEnvVar role("OBERIN_RUNTIME_FORCE_ROLE", "server");
    const ScopedEnvVar server("OBERIN_RUNTIME_SERVER_ROOT", serverRoot.string());
    const ScopedEnvVar client("OBERIN_RUNTIME_CLIENT_ROOT", clientRoot.string());

    auto account = BuildJsonAccount("Corruptuser");
    account.gender = 2;

    std::string writeError;
    REQUIRE(OberinAccountPersistence::WriteAccountJsonFile(accountPath.string(), account, writeError));

    playerType player = {};
    creatureType creature = {};
    char password[kStringLength] = "secret-pass";
    TBoolean handled = false;
    char errorMessage[kStringLength] = "";

    CHECK_FALSE(apb_TryLogonJsonAccount(const_cast<char*>("Corruptuser"), password, &player, &creature, true, &handled, errorMessage));
    CHECK(handled);
    CHECK(std::string(errorMessage) == "Corrupt gender");

    cwd.Restore();
    fs::remove_all(legacyRoot);
    fs::remove_all(serverRoot);
    fs::remove_all(clientRoot);
}

TEST_CASE("JSON bridge save reports missing account files with a concrete reason", "[oberin][account][bridge]")
{
    ResetParityFixtures();

    const fs::path legacyRoot = CreateTempDir("missing-save-cwd");
    const fs::path serverRoot = CreateTempDir("missing-save-server");
    const fs::path clientRoot = CreateTempDir("missing-save-client");

    const ScopedWorkingDirectory cwd(legacyRoot);
    const ScopedEnvVar role("OBERIN_RUNTIME_FORCE_ROLE", "server");
    const ScopedEnvVar server("OBERIN_RUNTIME_SERVER_ROOT", serverRoot.string());
    const ScopedEnvVar client("OBERIN_RUNTIME_CLIENT_ROOT", clientRoot.string());

    playerType player = {};
    creatureType creature = {};
    std::snprintf(player.userName, sizeof(player.userName), "%s", "Missinguser");
    std::snprintf(player.playerName, sizeof(player.playerName), "%s", "Missinguser");
    TBoolean handled = false;
    char errorMessage[kStringLength] = "";

    CHECK_FALSE(apb_TrySaveJsonAccount(&player, &creature, &handled, errorMessage));
    CHECK(handled);
    CHECK(std::string(errorMessage).find("unable to read existing account file") != std::string::npos);
    CHECK(std::string(errorMessage).find("Missinguser") != std::string::npos);

    cwd.Restore();
    fs::remove_all(legacyRoot);
    fs::remove_all(serverRoot);
    fs::remove_all(clientRoot);
}

TEST_CASE("JSON bridge save upgrades legacy account files instead of rewriting version-1 text", "[oberin][account][bridge]")
{
    ResetParityFixtures();

    const fs::path legacyRoot = CreateTempDir("legacy-save-upgrade-cwd");
    const fs::path serverRoot = CreateTempDir("legacy-save-upgrade-server");
    const fs::path clientRoot = CreateTempDir("legacy-save-upgrade-client");
    const fs::path accountPath = serverRoot / "Accounts" / "Savelegacy";
    fs::create_directories(accountPath.parent_path());

    const ScopedWorkingDirectory cwd(legacyRoot);
    const ScopedEnvVar role("OBERIN_RUNTIME_FORCE_ROLE", "server");
    const ScopedEnvVar server("OBERIN_RUNTIME_SERVER_ROOT", serverRoot.string());
    const ScopedEnvVar client("OBERIN_RUNTIME_CLIENT_ROOT", clientRoot.string());

    const std::string legacyText =
        "1\n"
        "secret-pass\n"
        "Savelegacy\n"
        "None\n"
        "None\n"
        "None\n"
        "3\n"
        "0\n"
        "1\n"
        "1\n"
        "1\n"
        "0\n"
        "1932\n"
        "1715\n"
        "1\n"
        "1\n"
        "0\n"
        "4999\n"
        "0\n"
        "3\n"
        "0\n"
        "0\n"
        "0\n"
        "0\n"
        "0\n"
        "0\n"
        "------Begin-Armed-----\n";

    std::ofstream out(accountPath, std::ios::binary);
    REQUIRE(out.is_open());
    out << legacyText;
    for (int i = 0; i < 13; ++i) out << "0\n";
    out << "7000\n";
    out << "------Begin-Stats-----\n40\n20\n40\n40\n20\n40\n";
    out << "------Begin-Skills-----\n";
    for (int i = 0; i < 33; ++i) out << "0\n";
    out << "-------Begin-Inventory------\n";
    for (int i = 0; i < 39; ++i) out << "0\n0\n";
    out << "-------Begin-Bank------\n";
    for (int i = 0; i < 39; ++i) out << "0\n0\n";
    out << "-------Begin-Pets------\n";
    for (int i = 0; i < 7; ++i) out << "0\nNone\n0\n0\n0\n";
    out << "-------Begin-Hotkeys------\n0\n";
    out.close();

    playerType player = {};
    creatureType creature = {};
    std::snprintf(player.userName, sizeof(player.userName), "%s", "Savelegacy");
    std::snprintf(player.playerName, sizeof(player.playerName), "%s", "Savelegacy");
    std::snprintf(player.password, sizeof(player.password), "%s", "secret-pass");
    player.characterClass = 9;
    player.category = 2;
    player.demo = false;
    player.newPlayer = false;
    player.retaliate = true;
    player.title = 6000;
    creature.row = 925;
    creature.col = 530;
    creature.skinTone = 2;
    creature.hunger = 0;
    creature.strength = 150;
    creature.intelligence = 150;
    creature.dexterity = 150;
    creature.hitPoints = 150;
    creature.magicPoints = 150;
    creature.stamina = 150;

    TBoolean handled = false;
    char errorMessage[kStringLength] = "";
    REQUIRE(apb_TrySaveJsonAccount(&player, &creature, &handled, errorMessage));
    REQUIRE(handled);

    const std::string saved = ReadFile(accountPath);
    CHECK(saved.find("\nsecret-pass\n") == std::string::npos);
    const auto parsed = OberinAccountPersistence::ParseJsonAccount(saved);
    REQUIRE(parsed.success);
    CHECK(parsed.account.schemaVersion == 2);
    CHECK(parsed.account.characterClass == 9);
    CHECK(parsed.account.category == 2);
    CHECK(parsed.account.demo == 0);
    CHECK(parsed.account.newPlayer == false);
    CHECK(parsed.account.passwordPhc.rfind("$argon2id$", 0) == 0);

    cwd.Restore();
    fs::remove_all(legacyRoot);
    fs::remove_all(serverRoot);
    fs::remove_all(clientRoot);
}

TEST_CASE("Legacy bridge upgrade rewrites a version-1 account as JSON", "[oberin][account][bridge]")
{
    ResetParityFixtures();

    const fs::path legacyRoot = CreateTempDir("legacy-upgrade-cwd");
    const fs::path serverRoot = CreateTempDir("legacy-upgrade-server");
    const fs::path clientRoot = CreateTempDir("legacy-upgrade-client");
    const fs::path accountPath = serverRoot / "Accounts" / "Legacyuser";
    fs::create_directories(accountPath.parent_path());

    const ScopedWorkingDirectory cwd(legacyRoot);
    const ScopedEnvVar role("OBERIN_RUNTIME_FORCE_ROLE", "server");
    const ScopedEnvVar server("OBERIN_RUNTIME_SERVER_ROOT", serverRoot.string());
    const ScopedEnvVar client("OBERIN_RUNTIME_CLIENT_ROOT", clientRoot.string());

    const std::string legacyText =
        "1\n"
        "secret-pass\n"
        "Legacyuser\n"
        "None\n"
        "None\n"
        "None\n"
        "3\n"
        "0\n"
        "1\n"
        "0\n"
        "1\n"
        "0\n"
        "1932\n"
        "1715\n"
        "1\n"
        "1\n"
        "0\n"
        "4999\n"
        "0\n"
        "3\n"
        "0\n"
        "0\n"
        "0\n"
        "0\n"
        "0\n"
        "0\n"
        "------Begin-Armed-----\n";

    std::ofstream out(accountPath, std::ios::binary);
    REQUIRE(out.is_open());
    out << legacyText;
    for (int i = 0; i < 13; ++i) out << "0\n";
    out << "7000\n";
    out << "------Begin-Stats-----\n40\n20\n40\n40\n20\n40\n";
    out << "------Begin-Skills-----\n";
    for (int i = 0; i < 33; ++i) out << "0\n";
    out << "-------Begin-Inventory------\n";
    for (int i = 0; i < 39; ++i) out << "0\n0\n";
    out << "-------Begin-Bank------\n";
    for (int i = 0; i < 39; ++i) out << "0\n0\n";
    out << "-------Begin-Pets------\n";
    for (int i = 0; i < 7; ++i) out << "0\nNone\n0\n0\n0\n";
    out << "-------Begin-Hotkeys------\n0\n";
    out.close();

    playerType player = {};
    creatureType creature = {};
    std::snprintf(player.userName, sizeof(player.userName), "%s", "Legacyuser");
    std::snprintf(player.playerName, sizeof(player.playerName), "%s", "Legacyuser");
    player.characterClass = 3;
    player.retaliate = true;
    player.newPlayer = true;
    player.title = 4999;
    creature.row = 1932;
    creature.col = 1715;
    creature.skinTone = 1;
    creature.hunger = 7000;
    creature.strength = 40;
    creature.intelligence = 20;
    creature.dexterity = 40;
    creature.hitPoints = 40;
    creature.magicPoints = 20;
    creature.stamina = 40;

    char errorMessage[kStringLength] = "";
    REQUIRE(apb_TryUpgradeLegacyAccountToJson(const_cast<char*>("Legacyuser"), const_cast<char*>("secret-pass"), &player, &creature, errorMessage));

    const std::string upgraded = ReadFile(accountPath);
    CHECK(upgraded.find("secret-pass") == std::string::npos);
    const auto parsed = OberinAccountPersistence::ParseJsonAccount(upgraded);
    REQUIRE(parsed.success);
    CHECK(parsed.account.schemaVersion == 2);
    CHECK(parsed.account.userName == "Legacyuser");
    CHECK(parsed.account.passwordPhc.rfind("$argon2id$", 0) == 0);

    cwd.Restore();
    fs::remove_all(legacyRoot);
    fs::remove_all(serverRoot);
    fs::remove_all(clientRoot);
}
