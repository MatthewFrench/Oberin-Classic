#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <future>
#include <random>
#include <string>
#include <unordered_set>
#include <vector>

#include "AccountPersistence.h"
#include "AccountPasswordHash.h"
#include "CharacterCreationCore.h"
#include "OberinPasswordPolicy.h"

namespace
{

class ScopedEnvironmentOverride
{
public:
    ScopedEnvironmentOverride(const char* key, const std::string& value)
    : key_(key)
    {
        const char* existing = std::getenv(key_);
        if (existing != nullptr)
        {
            hadOriginalValue_ = true;
            originalValue_ = existing;
        }

#if defined(_WIN32)
        _putenv_s(key_, value.c_str());
#else
        setenv(key_, value.c_str(), 1);
#endif
    }

    ~ScopedEnvironmentOverride()
    {
        if (hadOriginalValue_)
        {
#if defined(_WIN32)
            _putenv_s(key_, originalValue_.c_str());
#else
            setenv(key_, originalValue_.c_str(), 1);
#endif
            return;
        }

#if defined(_WIN32)
        _putenv_s(key_, "");
#else
        unsetenv(key_);
#endif
    }

private:
    const char* key_;
    bool hadOriginalValue_ = false;
    std::string originalValue_;
};

std::string BuildValidCreatePayload(const std::string& characterName, const std::string& password = "secret-pass")
{
    return
        "{"
        "\"characterName\":\"" + characterName + "\","
        "\"characterSex\":\"Male\","
        "\"password\":\"" + password + "\","
        "\"email\":\"" + characterName + "@example.com\","
        "\"characterClass\":\"Fighter\","
        "\"skillSheet\":{"
        "\"Anatomy\":2,"
        "\"Blacksmithing\":1,"
        "\"Cooking\":1,"
        "\"Detecting Hidden\":1,"
        "\"Fishing\":1,"
        "\"Healing\":1,"
        "\"Hiding\":1,"
        "\"Lockpicking\":1,"
        "\"Lumberjacking\":1,"
        "\"Melee\":4,"
        "\"Mining\":1,"
        "\"Parrying\":4,"
        "\"Resisting Magic\":1,"
        "\"Special/Fighter\":4,"
        "\"Tailoring\":1,"
        "\"Tinkering\":1,"
        "\"Woodworking\":1,"
        "\"Wrestling\":1"
        "}"
        "}";
}

std::filesystem::path CreateTempServerRoot()
{
    const auto base = std::filesystem::temp_directory_path();
    static std::mt19937_64 randomGenerator{std::random_device{}()};
    const auto uniqueName = std::filesystem::path("oberin_character_creation_core_tests")
        / ("case_" + std::to_string(randomGenerator()));
    const auto fullPath = base / uniqueName;
    std::filesystem::create_directories(fullPath);
    return fullPath;
}

std::string ReadAccountFile(const std::filesystem::path& path)
{
    std::ifstream stream(path, std::ios::binary);
    REQUIRE(stream.is_open());
    return {std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
}

void CheckOriginalStarterKit(const OberinAccountPersistence::AccountRecord& account)
{
    // Independent fixture from the archived OS9 creator's main.c. Slot zero is
    // gold; the knife's 127 is its condition encoding, not a stack of knives.
    const std::array<OberinAccountPersistence::ItemSlot, 39> expectedInventory = {{
        {0, 0}, {39, 1}, {44, 1}, {45, 1}, {46, 1}, {76, 1}, {3, 1},
        {346, 3}, {21, 1}, {256, 20}, {31, 127}, {282, 5}, {342, 5},
        {294, 7}, {301, 7}, {297, 7},
    }};
    REQUIRE(account.inventory.size() == expectedInventory.size());
    for (std::size_t slot = 0; slot < expectedInventory.size(); ++slot)
    {
        INFO("Inventory slot " << slot);
        CHECK(account.inventory[slot].itemId == expectedInventory[slot].itemId);
        CHECK(account.inventory[slot].itemCount == expectedInventory[slot].itemCount);
        CHECK(account.bank[slot].itemId == 0);
        CHECK(account.bank[slot].itemCount == 0);
    }
    REQUIRE(account.equipment.size() == 13);
    for (std::size_t slot = 0; slot < account.equipment.size(); ++slot)
    {
        INFO("Equipment slot " << slot);
        CHECK(account.equipment[slot] == (slot == 3 ? 8 : 0));
    }
}

nlohmann::json BuildCreatePayloadFromOptions(const nlohmann::json& options,
                                            const nlohmann::json& classOptions,
                                            const std::string& sex)
{
    nlohmann::json skills = nlohmann::json::object();
    int pointsRemaining = options.at("skillPointBudget").get<int>();
    for (const auto& skill : classOptions.at("skills"))
    {
        skills[skill.at("name").get<std::string>()] = 1;
    }
    for (const bool prioritizeLevelSkills : {true, false})
    {
        for (const auto& skill : classOptions.at("skills"))
        {
            if (skill.at("levelImpacting").get<bool>() != prioritizeLevelSkills)
            {
                continue;
            }
            const int points = std::min(pointsRemaining, skill.at("maxLevel").get<int>() - 1);
            skills[skill.at("name").get<std::string>()] = 1 + points;
            pointsRemaining -= points;
        }
    }
    REQUIRE(pointsRemaining == 0);
    return {
        {"characterName", "Opt" + classOptions.at("name").get<std::string>() + sex.substr(0, 1)},
        {"characterSex", sex},
        {"password", "test-secret"},
        {"email", "options@example.com"},
        {"characterClass", classOptions.at("name")},
        {"skillSheet", skills},
    };
}

} // namespace

TEST_CASE("Character creation options expose only public choices and effective skill limits", "[oberin][character_creation][core]")
{
    const std::filesystem::path serverRoot = CreateTempServerRoot();
    const ScopedEnvironmentOverride forceRole("OBERIN_RUNTIME_FORCE_ROLE", "server");
    const ScopedEnvironmentOverride serverRootOverride("OBERIN_RUNTIME_SERVER_ROOT", serverRoot.string());
    const nlohmann::json options = nlohmann::json::parse(
        OberinCharacterCreation::BuildCharacterCreationOptionsJson());

    REQUIRE(options.is_object());
    CHECK(options.size() == 4);
    CHECK(options.at("status") == "OK");
    CHECK(options.at("skillPointBudget") == 10);
    CHECK(options.at("sexes") == nlohmann::json::array({"Male", "Female"}));
    REQUIRE(options.at("classes").is_array());
    REQUIRE(options.at("classes").size() == 6);
    const std::vector<std::string> expectedClasses = {"Fighter", "Ranger", "Rogue", "Wizard", "Cleric", "Druid"};
    const std::vector<size_t> expectedSkillCounts = {18, 21, 21, 18, 18, 18};
    for (size_t classIndex = 0; classIndex < expectedClasses.size(); ++classIndex)
    {
        const auto& classOptions = options.at("classes").at(classIndex);
        INFO(expectedClasses[classIndex]);
        CHECK(classOptions.size() == 2);
        CHECK(classOptions.at("name") == expectedClasses[classIndex]);
        REQUIRE(classOptions.at("skills").is_array());
        REQUIRE(classOptions.at("skills").size() == expectedSkillCounts[classIndex]);
        std::unordered_set<std::string> names;
        int levelImpactingSkills = 0;
        for (const auto& skill : classOptions.at("skills"))
        {
            CHECK(skill.size() == 3);
            REQUIRE(skill.at("name").is_string());
            CHECK(names.insert(skill.at("name").get<std::string>()).second);
            REQUIRE(skill.at("maxLevel").is_number_integer());
            CHECK(skill.at("maxLevel").get<int>() >= 1);
            CHECK(skill.at("maxLevel").get<int>() <= 4);
            REQUIRE(skill.at("levelImpacting").is_boolean());
            if (skill.at("levelImpacting").get<bool>())
            {
                ++levelImpactingSkills;
            }
        }
        CHECK(levelImpactingSkills == 3);
    }
    const auto& fighterSkills = options.at("classes").at(0).at("skills");
    CHECK(fighterSkills.at(3).at("name") == "Detecting Hidden");
    CHECK(fighterSkills.at(3).at("maxLevel") == 1);
    CHECK(fighterSkills.at(5).at("name") == "Healing");
    CHECK(fighterSkills.at(5).at("maxLevel") == 4);
    CHECK(options.at("classes").at(4).at("skills").at(9).at("name") == "Margery/Cleric");
    CHECK_FALSE(std::filesystem::exists(serverRoot / "Accounts"));
    std::filesystem::remove_all(serverRoot);
}

TEST_CASE("Advertised character creation choices produce valid accounts for every class and sex", "[oberin][character_creation][core]")
{
    const std::filesystem::path serverRoot = CreateTempServerRoot();
    const ScopedEnvironmentOverride forceRole("OBERIN_RUNTIME_FORCE_ROLE", "server");
    const ScopedEnvironmentOverride serverRootOverride("OBERIN_RUNTIME_SERVER_ROOT", serverRoot.string());
    const nlohmann::json options = nlohmann::json::parse(
        OberinCharacterCreation::BuildCharacterCreationOptionsJson());

    for (const auto& classOptions : options.at("classes"))
    {
        for (const auto& sex : options.at("sexes"))
        {
            const nlohmann::json payload = BuildCreatePayloadFromOptions(options, classOptions, sex.get<std::string>());
            INFO(payload.at("characterName").get<std::string>());
            const auto result = OberinCharacterCreation::CreateCharacterFromJson(payload.dump());
            INFO(result.errorMessage);
            REQUIRE(result.success);
            CHECK(result.characterClass == classOptions.at("name").get<std::string>());
            const auto accountPath = serverRoot / "Accounts" / result.characterName;
            REQUIRE(std::filesystem::is_regular_file(accountPath));
            const std::string accountText = ReadAccountFile(accountPath);
            const auto parsed = OberinAccountPersistence::ParseJsonAccount(accountText);
            INFO(parsed.errorMessage);
            REQUIRE(parsed.success);
            const auto& account = parsed.account;
            CheckOriginalStarterKit(account);
            CHECK(account.schemaVersion == 2);
            CHECK(account.gender == (sex == "Male" ? 0 : 1));
            CHECK(account.row == 1932);
            CHECK(account.col == 1715);
            CHECK(account.category == 3);
            CHECK(account.newPlayer);
            CHECK_FALSE(account.isDead);
            CHECK_FALSE(account.sharing);
            CHECK(account.retaliate);
            CHECK(account.orbOfSeeing);
            CHECK(account.demo == 0);
            CHECK(account.cursed == 0);
            CHECK_FALSE(account.mute);
            CHECK(account.poison == 0);
            CHECK(account.title == 4999);
            CHECK(account.hunger == 7000);
            const auto& storedSkillNames = OberinAccountPersistence::StoredSkillNames();
            const std::array<int, 5> experienceByLevel = {0, 0, 100, 300, 700};
            for (std::size_t skill = 0; skill < storedSkillNames.size(); ++skill)
            {
                const int level = payload.at("skillSheet").value(storedSkillNames[skill], 1);
                CHECK(account.skillLevels[skill] == experienceByLevel.at(level));
            }

            // Saving and loading the typed modern record preserves all slots,
            // including the knife encoding and the equipped robe's slot index.
            std::string error;
            REQUIRE(OberinAccountPersistence::WriteAccountJsonFile(accountPath.string(), account, error));
            const std::string savedText = ReadAccountFile(accountPath);
            CHECK(nlohmann::json::parse(savedText) == nlohmann::json::parse(accountText));
            const auto reloaded = OberinAccountPersistence::ParseJsonAccount(savedText);
            REQUIRE(reloaded.success);
            CheckOriginalStarterKit(reloaded.account);

            const auto duplicate = OberinCharacterCreation::CreateCharacterFromJson(payload.dump());
            CHECK_FALSE(duplicate.success);
            CHECK(duplicate.errorMessage == "Character name already exists.");
            CHECK(ReadAccountFile(accountPath) == savedText);
        }
    }
    std::filesystem::remove_all(serverRoot);
}

TEST_CASE("Character creation rejects levels above every advertised cap and incomplete allocation", "[oberin][character_creation][core]")
{
    const std::filesystem::path serverRoot = CreateTempServerRoot();
    const ScopedEnvironmentOverride forceRole("OBERIN_RUNTIME_FORCE_ROLE", "server");
    const ScopedEnvironmentOverride serverRootOverride("OBERIN_RUNTIME_SERVER_ROOT", serverRoot.string());
    const nlohmann::json options = nlohmann::json::parse(
        OberinCharacterCreation::BuildCharacterCreationOptionsJson());

    for (const auto& classOptions : options.at("classes"))
    {
        const nlohmann::json validPayload = BuildCreatePayloadFromOptions(options, classOptions, "Female");
        INFO(classOptions.at("name").get<std::string>());
        for (const auto& skill : classOptions.at("skills"))
        {
            const std::string name = skill.at("name").get<std::string>();
            INFO(name);
            nlohmann::json invalidPayload = validPayload;
            invalidPayload["skillSheet"][name] = skill.at("maxLevel").get<int>() + 1;
            const auto result = OberinCharacterCreation::CreateCharacterFromJson(invalidPayload.dump());
            CHECK_FALSE(result.success);
            CHECK(result.errorMessage == "Invalid level values for class.");
        }

        nlohmann::json unallocated = validPayload;
        for (auto& level : unallocated["skillSheet"])
        {
            level = 1;
        }
        const auto result = OberinCharacterCreation::CreateCharacterFromJson(unallocated.dump());
        CHECK_FALSE(result.success);
        CHECK(result.errorMessage == "Invalid number of points used.");
    }
    CHECK_FALSE(std::filesystem::exists(serverRoot / "Accounts"));
    std::filesystem::remove_all(serverRoot);
}

TEST_CASE("Character creation core writes a native account file into the server runtime root", "[oberin][character_creation][core]")
{
    const std::filesystem::path serverRoot = CreateTempServerRoot();
    const std::filesystem::path accountsDir = serverRoot / "Accounts";
    const std::string characterName = "Coreproof";
    const std::filesystem::path accountFile = accountsDir / characterName;

    const ScopedEnvironmentOverride forceRole("OBERIN_RUNTIME_FORCE_ROLE", "server");
    const ScopedEnvironmentOverride serverRootOverride("OBERIN_RUNTIME_SERVER_ROOT", serverRoot.string());

    const OberinCharacterCreation::CreateCharacterResult result =
        OberinCharacterCreation::CreateCharacterFromJson(BuildValidCreatePayload(characterName));

    REQUIRE(result.success);
    REQUIRE(result.errorMessage.empty());
    REQUIRE(std::filesystem::exists(accountFile));

    const std::string fileText = ReadAccountFile(accountFile);

    CHECK(fileText.find("secret-pass") == std::string::npos);

    const auto parsed = OberinAccountPersistence::ParseJsonAccount(fileText);
    REQUIRE(parsed.success);
    CHECK(parsed.account.schemaVersion == 2);
    CHECK(parsed.account.userName == characterName);
    CHECK(parsed.account.playerName == characterName);
    CHECK(parsed.account.email == characterName + std::string("@example.com"));
    CHECK_FALSE(parsed.account.passwordPhc.empty());
    CHECK(parsed.account.passwordPhc.rfind("$argon2id$", 0) == 0);

    std::filesystem::remove_all(serverRoot);
}

TEST_CASE("Character creation core rejects duplicates in the resolved server runtime root", "[oberin][character_creation][core]")
{
    const std::filesystem::path serverRoot = CreateTempServerRoot();
    const std::string characterName = "Duplicateproof";

    const ScopedEnvironmentOverride forceRole("OBERIN_RUNTIME_FORCE_ROLE", "server");
    const ScopedEnvironmentOverride serverRootOverride("OBERIN_RUNTIME_SERVER_ROOT", serverRoot.string());

    const OberinCharacterCreation::CreateCharacterResult firstResult =
        OberinCharacterCreation::CreateCharacterFromJson(BuildValidCreatePayload(characterName));
    REQUIRE(firstResult.success);

    const OberinCharacterCreation::CreateCharacterResult secondResult =
        OberinCharacterCreation::CreateCharacterFromJson(BuildValidCreatePayload(characterName));

    CHECK_FALSE(secondResult.success);
    CHECK(secondResult.errorMessage == "Character name already exists.");

    std::filesystem::remove_all(serverRoot);
}

TEST_CASE("Concurrent creators cannot replace the same account", "[oberin][character_creation][core]")
{
    const auto serverRoot = CreateTempServerRoot();
    const ScopedEnvironmentOverride forceRole("OBERIN_RUNTIME_FORCE_ROLE", "server");
    const ScopedEnvironmentOverride serverRootOverride("OBERIN_RUNTIME_SERVER_ROOT", serverRoot.string());
    const auto accounts = serverRoot / "Accounts";
    std::filesystem::create_directory(accounts);
    // Use alternate spelling only when both paths mean the same file on this volume.
    const std::string firstName = "Raceproof";
    const std::string secondName = std::filesystem::exists(serverRoot / "accounts") ? "raceproof" : firstName;
    auto pending = std::async(std::launch::async, [&] {
        return OberinCharacterCreation::CreateCharacterFromJson(BuildValidCreatePayload(firstName, "first-pass"));
    });
    const auto second = OberinCharacterCreation::CreateCharacterFromJson(BuildValidCreatePayload(secondName, "second-pass"));
    const auto first = pending.get();
    REQUIRE(first.success != second.success);
    CHECK((first.success ? second : first).errorMessage == "Character name already exists.");
    const auto saved = OberinAccountPersistence::ParseJsonAccount(ReadAccountFile(accounts / firstName));
    REQUIRE(saved.success);
    CHECK(saved.account.userName == (first.success ? firstName : secondName));
    CHECK(OberinAccountPasswordHash::VerifyPasswordArgon2id(
        first.success ? "first-pass" : "second-pass", saved.account.passwordPhc).matches);
    std::filesystem::remove_all(serverRoot);
}

TEST_CASE("Character creation leaves existing inventory untouched instead of regranting starter items", "[oberin][character_creation][core]")
{
    const std::filesystem::path serverRoot = CreateTempServerRoot();
    const ScopedEnvironmentOverride forceRole("OBERIN_RUNTIME_FORCE_ROLE", "server");
    const ScopedEnvironmentOverride serverRootOverride("OBERIN_RUNTIME_SERVER_ROOT", serverRoot.string());
    const std::string name = "Existingproof";
    const auto accountPath = serverRoot / "Accounts" / name;
    REQUIRE(OberinCharacterCreation::CreateCharacterFromJson(BuildValidCreatePayload(name)).success);
    auto parsed = OberinAccountPersistence::ParseJsonAccount(ReadAccountFile(accountPath));
    REQUIRE(parsed.success);
    parsed.account.inventory = {};
    parsed.account.equipment = {};
    SECTION("An older empty account stays empty")
    {
    }
    SECTION("Spent supplies and unequipped gear stay changed")
    {
        parsed.account.inventory[0] = {0, 125};
        parsed.account.inventory[9] = {256, 12};
        parsed.account.inventory[10] = {31, 80};
        parsed.account.bank[1] = {256, 3};
    }
    std::string error;
    REQUIRE(OberinAccountPersistence::WriteAccountJsonFile(accountPath.string(), parsed.account, error));
    const std::string existingText = ReadAccountFile(accountPath);

    const auto duplicate = OberinCharacterCreation::CreateCharacterFromJson(BuildValidCreatePayload(name));
    CHECK_FALSE(duplicate.success);
    CHECK(duplicate.errorMessage == "Character name already exists.");
    CHECK(ReadAccountFile(accountPath) == existingText);
    REQUIRE(OberinCharacterCreation::CreateCharacterFromJson(BuildValidCreatePayload("Anotherproof")).success);
    CHECK(ReadAccountFile(accountPath) == existingText);
    std::filesystem::remove_all(serverRoot);
}

TEST_CASE("Character creation core rejects invalid payloads before file creation", "[oberin][character_creation][core]")
{
    const std::filesystem::path serverRoot = CreateTempServerRoot();
    const std::filesystem::path accountsDir = serverRoot / "Accounts";

    const ScopedEnvironmentOverride forceRole("OBERIN_RUNTIME_FORCE_ROLE", "server");
    const ScopedEnvironmentOverride serverRootOverride("OBERIN_RUNTIME_SERVER_ROOT", serverRoot.string());

    const OberinCharacterCreation::CreateCharacterResult result =
        OberinCharacterCreation::CreateCharacterFromJson(
            "{"
            "\"characterName\":\"Bad123\","
            "\"characterSex\":\"Male\","
            "\"password\":\"123\","
            "\"email\":\"broken\","
            "\"characterClass\":\"Fighter\","
            "\"skillSheet\":{\"Melee\":4}"
            "}");

    CHECK_FALSE(result.success);
    CHECK(result.errorMessage == "Invalid character name.");
    CHECK_FALSE(std::filesystem::exists(accountsDir));

    std::filesystem::remove_all(serverRoot);
}

TEST_CASE("Character creation core accepts passwords up to the gameplay login wire contract", "[oberin][character_creation][core]")
{
    const std::filesystem::path serverRoot = CreateTempServerRoot();
    const std::filesystem::path accountsDir = serverRoot / "Accounts";
    const std::string characterName = "Maxpassproof";
    const std::filesystem::path accountFile = accountsDir / characterName;

    const ScopedEnvironmentOverride forceRole("OBERIN_RUNTIME_FORCE_ROLE", "server");
    const ScopedEnvironmentOverride serverRootOverride("OBERIN_RUNTIME_SERVER_ROOT", serverRoot.string());

    const OberinCharacterCreation::CreateCharacterResult result =
        OberinCharacterCreation::CreateCharacterFromJson(BuildValidCreatePayload(characterName, "12345678901234567890"));

    REQUIRE(result.success);
    REQUIRE(result.errorMessage.empty());
    REQUIRE(std::filesystem::exists(accountFile));

    std::filesystem::remove_all(serverRoot);
}

TEST_CASE("Character creation preserves UTF-8 password bytes for native login verification", "[oberin][character_creation][core]")
{
    const std::filesystem::path serverRoot = CreateTempServerRoot();
    const ScopedEnvironmentOverride forceRole("OBERIN_RUNTIME_FORCE_ROLE", "server");
    const ScopedEnvironmentOverride serverRootOverride("OBERIN_RUNTIME_SERVER_ROOT", serverRoot.string());
    const std::string password = "caf\xC3\xA9\xF0\x9F\x8C\xB2";
    const auto result = OberinCharacterCreation::CreateCharacterFromJson(BuildValidCreatePayload("Utfpass", password));
    REQUIRE(result.success);

    std::ifstream stream(serverRoot / "Accounts" / "Utfpass");
    REQUIRE(stream.is_open());
    const std::string accountText((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
    const auto account = OberinAccountPersistence::ParseJsonAccount(accountText);
    REQUIRE(account.success);
    const auto verification = OberinAccountPasswordHash::VerifyPasswordArgon2id(password, account.account.passwordPhc);
    CHECK(verification.success);
    CHECK(verification.matches);
    const auto changedPassword = OberinAccountPasswordHash::VerifyPasswordArgon2id("cafe", account.account.passwordPhc);
    CHECK(changedPassword.success);
    CHECK_FALSE(changedPassword.matches);
    CHECK(accountText.find(password) == std::string::npos);
    stream.close();
    std::filesystem::remove_all(serverRoot);
}

TEST_CASE("Character creation core rejects passwords longer than the gameplay login wire contract", "[oberin][character_creation][core]")
{
    const std::filesystem::path serverRoot = CreateTempServerRoot();
    const std::filesystem::path accountsDir = serverRoot / "Accounts";

    const ScopedEnvironmentOverride forceRole("OBERIN_RUNTIME_FORCE_ROLE", "server");
    const ScopedEnvironmentOverride serverRootOverride("OBERIN_RUNTIME_SERVER_ROOT", serverRoot.string());

    const OberinCharacterCreation::CreateCharacterResult result =
        OberinCharacterCreation::CreateCharacterFromJson(
            "{"
            "\"characterName\":\"Longpass\","
            "\"characterSex\":\"Male\","
            "\"password\":\"123456789012345678901\","
            "\"email\":\"longpass@example.com\","
            "\"characterClass\":\"Fighter\","
            "\"skillSheet\":{\"Melee\":4}"
            "}");

    CHECK_FALSE(result.success);
    CHECK(result.errorMessage == "Invalid password.");
    CHECK_FALSE(std::filesystem::exists(accountsDir));

    std::filesystem::remove_all(serverRoot);
}

TEST_CASE("Character creation core rejects passwords with control characters", "[oberin][character_creation][core]")
{
    const std::filesystem::path serverRoot = CreateTempServerRoot();
    const std::filesystem::path accountsDir = serverRoot / "Accounts";

    const ScopedEnvironmentOverride forceRole("OBERIN_RUNTIME_FORCE_ROLE", "server");
    const ScopedEnvironmentOverride serverRootOverride("OBERIN_RUNTIME_SERVER_ROOT", serverRoot.string());

    const OberinCharacterCreation::CreateCharacterResult result =
        OberinCharacterCreation::CreateCharacterFromJson(
            "{"
            "\"characterName\":\"Controlpass\","
            "\"characterSex\":\"Male\","
            "\"password\":\"line\\nfeed\","
            "\"email\":\"controlpass@example.com\","
            "\"characterClass\":\"Fighter\","
            "\"skillSheet\":{"
            "\"Anatomy\":2,"
            "\"Blacksmithing\":1,"
            "\"Cooking\":1,"
            "\"Detecting Hidden\":1,"
            "\"Fishing\":1,"
            "\"Healing\":1,"
            "\"Hiding\":1,"
            "\"Lockpicking\":1,"
            "\"Lumberjacking\":1,"
            "\"Melee\":4,"
            "\"Mining\":1,"
            "\"Parrying\":4,"
            "\"Resisting Magic\":1,"
            "\"Special/Fighter\":4,"
            "\"Tailoring\":1,"
            "\"Tinkering\":1,"
            "\"Woodworking\":1,"
            "\"Wrestling\":1"
            "}"
            "}");

    CHECK_FALSE(result.success);
    CHECK(result.errorMessage == "Invalid password.");
    CHECK_FALSE(std::filesystem::exists(accountsDir));

    std::filesystem::remove_all(serverRoot);
}

TEST_CASE("Character creation core rejects overflowing skill integers", "[oberin][character_creation][core]")
{
    const std::filesystem::path serverRoot = CreateTempServerRoot();
    const std::filesystem::path accountsDir = serverRoot / "Accounts";

    const ScopedEnvironmentOverride forceRole("OBERIN_RUNTIME_FORCE_ROLE", "server");
    const ScopedEnvironmentOverride serverRootOverride("OBERIN_RUNTIME_SERVER_ROOT", serverRoot.string());

    const OberinCharacterCreation::CreateCharacterResult result =
        OberinCharacterCreation::CreateCharacterFromJson(
            "{"
            "\"characterName\":\"Overflowing\","
            "\"characterSex\":\"Male\","
            "\"password\":\"secret-pass\","
            "\"email\":\"overflowing@example.com\","
            "\"characterClass\":\"Fighter\","
            "\"skillSheet\":{"
            "\"Anatomy\":2,"
            "\"Blacksmithing\":1,"
            "\"Cooking\":1,"
            "\"Detecting Hidden\":1,"
            "\"Fishing\":1,"
            "\"Healing\":1,"
            "\"Hiding\":1,"
            "\"Lockpicking\":1,"
            "\"Lumberjacking\":1,"
            "\"Melee\":999999999999999999999999999999,"
            "\"Mining\":1,"
            "\"Parrying\":4,"
            "\"Resisting Magic\":1,"
            "\"Special/Fighter\":4,"
            "\"Tailoring\":1,"
            "\"Tinkering\":1,"
            "\"Woodworking\":1,"
            "\"Wrestling\":1"
            "}"
            "}");

    CHECK_FALSE(result.success);
    CHECK(result.errorMessage == "JSON integer is out of range.");
    CHECK_FALSE(std::filesystem::exists(accountsDir));

    std::filesystem::remove_all(serverRoot);
}
