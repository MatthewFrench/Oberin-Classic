// WARNING: This file contains legacy source-text contract checks.
// Do not add new tests here that parse checked-in repository files to assert
// raw lines, tokens, calls, or ordering. Replace touched cases with behavioral
// harness coverage or proper lint/static-analysis enforcement instead.

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

#include <catch2/catch_test_macros.hpp>

#include "BuildCompatibility.h"
#include "OberinBuildProvenance.h"

namespace fs = std::filesystem;

namespace
{
std::string ReadTextFile(const fs::path& path)
{
    std::ifstream input(path, std::ios::binary);
    REQUIRE(input.is_open());
    return std::string((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
}

std::string ExtractFunctionBody(const std::string& sourceText, const std::string& signature)
{
    const size_t signaturePos = sourceText.find(signature);
    REQUIRE(signaturePos != std::string::npos);

    const size_t bodyStart = sourceText.find('{', signaturePos);
    REQUIRE(bodyStart != std::string::npos);

    int braceDepth = 0;
    for (size_t i = bodyStart; i < sourceText.size(); ++i)
    {
        if (sourceText[i] == '{')
        {
            ++braceDepth;
            continue;
        }

        if (sourceText[i] == '}')
        {
            --braceDepth;
            if (braceDepth == 0)
            {
                return sourceText.substr(bodyStart + 1, i - bodyStart - 1);
            }
        }
    }

    FAIL("Failed to extract function body for signature: " << signature);
    return std::string();
}
} // namespace

TEST_CASE("Build compatibility helpers use the configured token", "[oberin][network][compatibility]")
{
    REQUIRE(std::string(bc_GetNetworkCompatibilityToken()) == kNetworkCompatibilityToken);
    REQUIRE(std::string(bc_GetBuildProvenance()) == kBuildProvenance);

    char copiedToken[128];
    bc_CopyNetworkCompatibilityToken(copiedToken, sizeof(copiedToken));
    CHECK(std::string(copiedToken) == kNetworkCompatibilityToken);

    char copiedBuildProvenance[128];
    bc_CopyBuildProvenance(copiedBuildProvenance, sizeof(copiedBuildProvenance));
    CHECK(std::string(copiedBuildProvenance) == kBuildProvenance);

    CHECK(bc_IsNetworkCompatibilityMatch(kNetworkCompatibilityToken) == 1);
    CHECK(bc_IsNetworkCompatibilityMatch("intentionally-mismatched-token") == 0);
    CHECK(bc_IsNetworkCompatibilityMatch(nullptr) == 0);
}

TEST_CASE("Build compatibility mismatch formatter is explicit about peers", "[oberin][network][compatibility]")
{
    char message[256];

    bc_FormatNetworkCompatibilityMismatch(message, sizeof(message), "server", "client", "peer-token", 14);
    CHECK(std::string(message) == ("Network compatibility mismatch: server=" + std::string(kNetworkCompatibilityToken) + " client=peer-token player=14 local_build=" + std::string(kBuildProvenance)));

    bc_FormatNetworkCompatibilityMismatch(message, sizeof(message), "client", "server", "peer-token", 0);
    CHECK(std::string(message) == ("Network compatibility mismatch: client=" + std::string(kNetworkCompatibilityToken) + " server=peer-token local_build=" + std::string(kBuildProvenance)));
}

TEST_CASE("Build compatibility source of truth separates protocol version from build provenance", "[oberin][network][compatibility][contracts]")
{
    const fs::path cmakeListsPath = fs::path(OBERIN_SOURCE_DIR) / "CMakeLists.txt";
    const std::string cmakeListsText = ReadTextFile(cmakeListsPath);

    CHECK(cmakeListsText.find("OBERIN_NETWORK_PROTOCOL_VERSION_OVERRIDE") != std::string::npos);
    CHECK(cmakeListsText.find("OBERIN_BUILD_PROVENANCE_OVERRIDE") != std::string::npos);
    CHECK(cmakeListsText.find("git describe --always --dirty --abbrev=12") == std::string::npos);
    CHECK(cmakeListsText.find("rev-parse --short=12 HEAD") != std::string::npos);
}

TEST_CASE("Network authorization paths route through shared compatibility helpers", "[oberin][network][compatibility][contracts]")
{
    const fs::path sourceRoot = fs::path(OBERIN_SOURCE_DIR) / "src";
    const std::string networkText = ReadTextFile(sourceRoot / "Network.c");

    CHECK(networkText.find("bc_CopyNetworkCompatibilityToken(gPlayerAuthorizeMessage.version") != std::string::npos);
    CHECK(networkText.find("bc_CopyNetworkCompatibilityToken(gVersionToClientMessage.version") != std::string::npos);
    CHECK(networkText.find("bc_IsNetworkCompatibilityMatch(theMessage->version)") != std::string::npos);
    CHECK(networkText.find("bc_FormatNetworkCompatibilityMismatch(") != std::string::npos);
    CHECK(networkText.find("nw_SendUpdateRequired(playerID);") != std::string::npos);
}

TEST_CASE("GM command audit labels stay aligned with dedicated network handlers", "[oberin][network][audit][contracts]")
{
    const fs::path sourceRoot = fs::path(OBERIN_SOURCE_DIR) / "src";
    const std::string networkText = ReadTextFile(sourceRoot / "Network.c");

    const std::string summonBody = ExtractFunctionBody(networkText, "void nw_GetSummonFromClient(int i, NSpMessageHeader *inMessage)");
    const std::string guildBody = ExtractFunctionBody(networkText, "void nw_GetGuildFromClient(int i, NSpMessageHeader *inMessage)");
    const std::string signBody = ExtractFunctionBody(networkText, "void nw_GetSignFromClient(int i, NSpMessageHeader *inMessage)");
    const std::string msayBody = ExtractFunctionBody(networkText, "void nw_GetMsayFromClient(int i, NSpMessageHeader *inMessage)");
    const std::string noteBody = ExtractFunctionBody(networkText, "void nw_GetNoteFromClient(int i, NSpMessageHeader *inMessage)");
    const std::string hallBody = ExtractFunctionBody(networkText, "void nw_GetHallFromClient(int i, NSpMessageHeader *inMessage)");
    const std::string expBody = ExtractFunctionBody(networkText, "void nw_GetExpFromClient(int i, NSpMessageHeader *inMessage)");

    CHECK(summonBody.find("nw_EmitGMCommandAudit(i, \"/guild\", theMessage->theText);") == std::string::npos);
    CHECK(summonBody.find("summonCommand = (theMessage->direction == 2) ? \"/return\" : \"/summon\";") != std::string::npos);
    CHECK(guildBody.find("nw_EmitGMCommandAudit(i, \"/guild\", theMessage->theText);") != std::string::npos);
    CHECK(signBody.find("nw_EmitGMCommandAudit(i, \"/sign\", theMessage->theText);") != std::string::npos);
    CHECK(msayBody.find("nw_EmitGMCommandAudit(i, \"/msay\", theMessage->theText);") != std::string::npos);
    CHECK(noteBody.find("nw_EmitGMCommandAudit(i, \"/note\", theMessage->theText);") != std::string::npos);
    CHECK(hallBody.find("nw_EmitGMCommandAudit(i, \"/hall\", theMessage->theText);") != std::string::npos);
    CHECK(expBody.find("nw_EmitGMCommandAudit(i, \"/exp\", theMessage->theText);") != std::string::npos);
}

TEST_CASE("Shop list receivers swap network-order payloads before validation", "[oberin][network][compatibility][contracts]")
{
    const fs::path sourceRoot = fs::path(OBERIN_SOURCE_DIR) / "src";
    const std::string networkText = ReadTextFile(sourceRoot / "Network.c");

    const std::string shopContentsBody = ExtractFunctionBody(networkText, "void nw_GetShopContents(NSpMessageHeader *inMessage)");
    const std::string sellListBody = ExtractFunctionBody(networkText, "void nw_GetSellList(NSpMessageHeader *inMessage)");

    const std::string swapPattern = "theMessage->item[i] = CFSwapInt16BigToHost(theMessage->item[i]);";
    const std::string validationPattern = "if (theMessage->item[i] > kMaxItemsUsed)";
    const std::string hostStorePattern = "sellList[i].itemID = theMessage->item[i];";

    const size_t shopContentsSwapPos = shopContentsBody.find(swapPattern);
    const size_t shopContentsValidationPos = shopContentsBody.find(validationPattern);
    REQUIRE(shopContentsSwapPos != std::string::npos);
    REQUIRE(shopContentsValidationPos != std::string::npos);
    CHECK(shopContentsSwapPos < shopContentsValidationPos);

    const size_t sellListSwapPos = sellListBody.find(swapPattern);
    const size_t sellListValidationPos = sellListBody.find(validationPattern);
    REQUIRE(sellListSwapPos != std::string::npos);
    REQUIRE(sellListValidationPos != std::string::npos);
    CHECK(sellListSwapPos < sellListValidationPos);
    CHECK(sellListBody.find(hostStorePattern) != std::string::npos);
}

TEST_CASE("Player saves snapshot active pet state before delegating to account persistence", "[oberin][pets][contracts]")
{
    const fs::path sourceRoot = fs::path(OBERIN_SOURCE_DIR) / "src";
    const std::string fileIOText = ReadTextFile(sourceRoot / "FileIO.c");
    const std::string saveBody = ExtractFunctionBody(fileIOText, "void fi_SavePlayerData(int i)");

    const size_t snapshotPos = saveBody.find("fi_SnapshotActivePetPersistenceState(i);");
    const size_t persistencePos = saveBody.find("apb_TrySaveJsonAccount(&player[i], &creature[player[i].creatureIndex], &handled, saveError)");

    REQUIRE(snapshotPos != std::string::npos);
    REQUIRE(persistencePos != std::string::npos);
    CHECK(snapshotPos < persistencePos);
    CHECK(saveBody.find("fprintf(stream, \"%s\", \"-------Begin-Pets------\");") == std::string::npos);
}

TEST_CASE("Pet slot handling uses kMaxPets for death cleanup and client-side naming", "[oberin][pets][contracts]")
{
    const fs::path sourceRoot = fs::path(OBERIN_SOURCE_DIR) / "src";
    const std::string creaturesText = ReadTextFile(sourceRoot / "Creatures.c");
    const std::string commonText = ReadTextFile(sourceRoot / "Common.c");
    const std::string deadBody = ExtractFunctionBody(creaturesText, "void cr_Dead(int c)");
    const std::string parseInputBody = ExtractFunctionBody(commonText, "void ParseInputString(void)");

    const size_t petDeathPos = deadBody.find("if (creature[c].master != 0) // pets always stable with 1hp instead of dying");
    REQUIRE(petDeathPos != std::string::npos);
    const size_t petDeathEnd = deadBody.find("for (j = 0; j < kMaxCreatureEffects; j++)", petDeathPos);
    REQUIRE(petDeathEnd != std::string::npos);
    const std::string petDeathBody = deadBody.substr(petDeathPos, petDeathEnd - petDeathPos);

    CHECK(petDeathBody.find("for (j = 0; j < kMaxPets; j++)") != std::string::npos);
    CHECK(petDeathBody.find("for (j = 0; j < 5; j++)") == std::string::npos);

    CHECK(parseInputBody.find("if ((playerText[0] == '/') && (playerText[1] == 'p') && (playerText[2] == 'e') && (playerText[3] == 't'))") != std::string::npos);
    CHECK(parseInputBody.find("if ((petIndex < 0) || (petIndex >= kMaxPets) || (localPetType[petIndex] == 0))") != std::string::npos);
    CHECK(parseInputBody.find("strcpy(localPetName[petIndex], systemMessage);") != std::string::npos);
    CHECK(parseInputBody.find("nw_SendPetName(petIndex, systemMessage);") != std::string::npos);
    CHECK(parseInputBody.find("playerText[4] == '5'") == std::string::npos);
}

TEST_CASE("Server installs graceful quit signal handling for native shutdown paths", "[oberin][server][signals][contracts]")
{
    const fs::path sourceRoot = fs::path(OBERIN_SOURCE_DIR) / "src";
    const std::string shellText = ReadTextFile(sourceRoot / "Shell.c");

    CHECK(shellText.find("signal(SIGTERM, sh_RecordGracefulQuitSignal);") != std::string::npos);
    CHECK(shellText.find("signal(SIGINT, sh_RecordGracefulQuitSignal);") != std::string::npos);
    CHECK(shellText.find("sh_InstallGracefulQuitSignalHandlers();") != std::string::npos);
    CHECK(shellText.find("sh_ProcessPendingGracefulQuitSignal();") != std::string::npos);
}

TEST_CASE("Server startup and shop reload seed live shop availability immediately", "[oberin][shop][contracts]")
{
    const fs::path sourceRoot = fs::path(OBERIN_SOURCE_DIR) / "src";
    const std::string commonText = ReadTextFile(sourceRoot / "Common.c");
    const std::string networkText = ReadTextFile(sourceRoot / "Network.c");

    CHECK(commonText.find("nw_DoHost();\n    sh_RefreshShopInventoryNow();") != std::string::npos);
    CHECK(commonText.find("sh_AdjustShopPrices();\n    sh_RefreshShopInventoryNow();") != std::string::npos);
    CHECK(networkText.find("fi_GetShopSettings();\n            sh_RefreshShopInventoryNow();") != std::string::npos);
}

TEST_CASE("macOS client packaging mirrors runtime resources into bundle Resources", "[oberin][network][compatibility][contracts]")
{
    const fs::path cmakePath = fs::path(OBERIN_SOURCE_DIR) / "cmake" / "client" / "CMakeLists.txt";
    const std::string clientCMakeText = ReadTextFile(cmakePath);

    CHECK(clientCMakeText.find("\"$<TARGET_BUNDLE_CONTENT_DIR:${TARGET}>/Resources\"") != std::string::npos);
    CHECK(clientCMakeText.find("\"$<TARGET_BUNDLE_CONTENT_DIR:${TARGET}>/Resources/Healthbar Settings.txt\"") != std::string::npos);
    CHECK(clientCMakeText.find("\"${CMAKE_SOURCE_DIR}/assets/Oberin World\"") != std::string::npos);
    CHECK(clientCMakeText.find("\"$<TARGET_BUNDLE_CONTENT_DIR:${TARGET}>/Resources\"") != std::string::npos);
    CHECK(clientCMakeText.find("\"$<TARGET_BUNDLE_CONTENT_DIR:${TARGET}>/Resources/fonts\"") != std::string::npos);
    CHECK(clientCMakeText.find("Contents/Resources") != std::string::npos);
}

TEST_CASE("macOS server packaging keeps graphics and server resources in bundle Resources without client audio", "[oberin][server][compatibility][contracts]")
{
    const fs::path shellPath = fs::path(OBERIN_SOURCE_DIR) / "src" / "Shell.c";
    const std::string shellText = ReadTextFile(shellPath);
    const std::string runtimeBody = ExtractFunctionBody(shellText, "static bool HasExpectedRuntimeResources(const char* root)");
    const fs::path serverCMakePath = fs::path(OBERIN_SOURCE_DIR) / "cmake" / "server" / "CMakeLists.txt";
    const std::string serverCMakeText = ReadTextFile(serverCMakePath);

    CHECK(runtimeBody.find("#ifndef _SERVER") != std::string::npos);
    CHECK(runtimeBody.find("\"%s/Oberin Sounds\"") != std::string::npos);
    CHECK(runtimeBody.find("\"%s/OberinServer.rsrc\"") != std::string::npos);
    CHECK(serverCMakeText.find("rm -rf\n      \"${server_bundle_resources}/Oberin Sounds\"") != std::string::npos);
    CHECK(serverCMakeText.find("\"${CMAKE_SOURCE_DIR}/rsrc/OberinServer.rsrc\"") != std::string::npos);
    CHECK(serverCMakeText.find("\"-DOBERIN_STAGE_DEST_DIR=${server_bundle_resources}/Oberin Graphics\"") != std::string::npos);
}

// Preference root resolution and preservation are exercised behaviorally in
// test_runtime_paths.cpp; inaccessible FSSpec paths in test_host_volume.cpp.
