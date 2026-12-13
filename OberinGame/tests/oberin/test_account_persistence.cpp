#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "AccountPersistence.h"

namespace
{

std::string BuildLegacyAccountFixture()
{
    using namespace OberinAccountPersistence;
    std::vector<std::string> lines = {
        "1",
        "secret-pass",
        "Fixtureuser",
        "Fixtemp",
        "GuildName",
        "CustomTitle",
        "3",
        "1",
        "0",
        "0",
        "1",
        "42",
        "1932",
        "1715",
        "2",
        "1",
        "0",
        "4999",
        "1",
        "3",
        "0",
        "0",
        "0",
        "0",
        "5",
        "6",
        "------Begin-Armed-----",
    };

    for (int index = 0; index < static_cast<int>(kAccountEquipmentSlots); ++index)
    {
        lines.push_back(std::to_string(index + 10));
    }
    lines.push_back("7000");
    lines.push_back("------Begin-Stats-----");
    lines.push_back("40");
    lines.push_back("20");
    lines.push_back("30");
    lines.push_back("35");
    lines.push_back("15");
    lines.push_back("25");
    lines.push_back("------Begin-Skills-----");
    for (int index = 0; index < static_cast<int>(kAccountSkillCount); ++index)
    {
        lines.push_back(std::to_string(index));
    }
    lines.push_back("-------Begin-Inventory------");
    for (int index = 0; index < static_cast<int>(kAccountInventorySlots); ++index)
    {
        lines.push_back(std::to_string(index));
        lines.push_back(std::to_string(index + 1));
    }
    lines.push_back("-------Begin-Bank------");
    for (int index = 0; index < static_cast<int>(kAccountInventorySlots); ++index)
    {
        lines.push_back(std::to_string(index + 100));
        lines.push_back(std::to_string(index + 2));
    }
    lines.push_back("-------Begin-Pets------");
    for (int index = 0; index < static_cast<int>(kAccountPetSlots); ++index)
    {
        lines.push_back(std::to_string(index + 1));
        lines.push_back("Pet" + std::to_string(index));
        lines.push_back(std::to_string(index * 10));
        lines.push_back(std::to_string(index * 20));
        lines.push_back(index % 2 == 0 ? "1" : "0");
    }
    lines.push_back("-------Begin-Hotkeys------");
    lines.push_back("2");
    lines.push_back("Hello world");
    lines.push_back("1");
    lines.push_back("12");
    lines.push_back("3");
    lines.push_back("/wave");
    lines.push_back("2");
    lines.push_back("34");
    lines.push_back("4");

    std::string text;
    for (const std::string& line : lines)
    {
        text += line;
        text += '\n';
    }
    return text;
}

std::string ReadFileText(const std::filesystem::path& path)
{
    std::ifstream stream(path, std::ios::in | std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
}

} // namespace

TEST_CASE("Legacy version-1 account fixture parses into a typed account record", "[oberin][account][persistence]")
{
    const auto result = OberinAccountPersistence::ParseLegacyAccountV1(BuildLegacyAccountFixture(), "fixture@example.com");

    REQUIRE(result.success);
    CHECK(result.sourceSchemaVersion == 1);
    CHECK(result.account.userName == "Fixtureuser");
    CHECK(result.account.email == "fixture@example.com");
    CHECK(result.account.legacyPlaintextPassword == "secret-pass");
    CHECK(result.account.playerNameTemp == "Fixtemp");
    CHECK(result.account.guildName == "GuildName");
    CHECK(result.account.characterClass == 3);
    CHECK(result.account.equipment[0] == 10);
    CHECK(result.account.skillLevels[0] == 0);
    CHECK(result.account.skillLevels[32] == 32);
    CHECK(result.account.inventory[0].itemId == 0);
    CHECK(result.account.inventory[0].itemCount == 1);
    CHECK(result.account.bank[0].itemId == 100);
    CHECK(result.account.bank[0].itemCount == 2);
    CHECK(result.account.pets[0].petName == "Pet0");
    REQUIRE(result.account.hotkeys.size() == 2);
    CHECK(result.account.hotkeys[1].text == "/wave");
}

TEST_CASE("Version-2 JSON round-trip preserves unknown fields", "[oberin][account][persistence]")
{
    const auto legacy = OberinAccountPersistence::ParseLegacyAccountV1(BuildLegacyAccountFixture(), "fixture@example.com");
    REQUIRE(legacy.success);

    auto account = OberinAccountPersistence::CreateVersion2AccountFromLegacy(legacy.account, "$argon2id$v=19$m=65536,t=3,p=1$abc$def");
    account.preservedRoot = OberinAccountPersistence::ordered_json{
        {"metadata", OberinAccountPersistence::ordered_json{{"note", "keep-me"}}},
        {"identity", OberinAccountPersistence::ordered_json{{"legacyAlias", "keep-alias"}}},
    };

    const std::string jsonText = OberinAccountPersistence::SerializeAccountJson(account);
    const auto parsed = OberinAccountPersistence::ParseJsonAccount(jsonText);

    REQUIRE(parsed.success);
    CHECK(parsed.account.schemaVersion == 2);
    CHECK(parsed.account.passwordPhc == "$argon2id$v=19$m=65536,t=3,p=1$abc$def");
    CHECK(parsed.account.email == "fixture@example.com");
    CHECK(parsed.account.playerName == "Fixtureuser");
    REQUIRE(parsed.account.preservedRoot.contains("metadata"));
    CHECK(parsed.account.preservedRoot["metadata"]["note"] == "keep-me");
    REQUIRE(parsed.account.preservedRoot.contains("identity"));
    CHECK(parsed.account.preservedRoot["identity"]["legacyAlias"] == "keep-alias");
}

TEST_CASE("Legacy account promotion clears plaintext password and stores PHC hash", "[oberin][account][persistence]")
{
    const auto legacy = OberinAccountPersistence::ParseLegacyAccountV1(BuildLegacyAccountFixture());
    REQUIRE(legacy.success);

    const auto promoted = OberinAccountPersistence::CreateVersion2AccountFromLegacy(
        legacy.account,
        "$argon2id$v=19$m=65536,t=3,p=1$abc$def");

    CHECK(promoted.schemaVersion == 2);
    CHECK(promoted.legacyPlaintextPassword.empty());
    CHECK(promoted.passwordPhc == "$argon2id$v=19$m=65536,t=3,p=1$abc$def");
}

TEST_CASE("Writing JSON accounts replaces an existing file in place", "[oberin][account][persistence]")
{
    namespace fs = std::filesystem;

    const auto legacy = OberinAccountPersistence::ParseLegacyAccountV1(BuildLegacyAccountFixture(), "fixture@example.com");
    REQUIRE(legacy.success);

    auto account = OberinAccountPersistence::CreateVersion2AccountFromLegacy(
        legacy.account,
        "$argon2id$v=19$m=65536,t=3,p=1$abc$def");

    const fs::path tempDir = fs::temp_directory_path() / "oberin_account_persistence_replace_test";
    fs::create_directories(tempDir);
    const fs::path accountPath = tempDir / "Fixtureuser.json";

    std::string writeError;
    REQUIRE(OberinAccountPersistence::WriteAccountJsonFile(accountPath.string(), account, writeError));

    account.guildName = "UpdatedGuild";
    account.title = 1234;
    REQUIRE(OberinAccountPersistence::WriteAccountJsonFile(accountPath.string(), account, writeError));

    const auto parsed = OberinAccountPersistence::ParseJsonAccount(ReadFileText(accountPath));
    REQUIRE(parsed.success);
    CHECK(parsed.account.guildName == "UpdatedGuild");
    CHECK(parsed.account.title == 1234);

    fs::remove_all(tempDir);
}
