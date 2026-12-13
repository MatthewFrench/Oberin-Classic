#include <catch2/catch_test_macros.hpp>

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

#include "ServerDirectoryBootstrapService.h"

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

std::filesystem::path CreateTempRoot(const char* suffix)
{
    const std::filesystem::path tempRoot = std::filesystem::temp_directory_path() / std::filesystem::path(std::string("oberin_server_directory_bootstrap_") + suffix);
    std::filesystem::remove_all(tempRoot);
    std::filesystem::create_directories(tempRoot);
    return tempRoot;
}

void WriteTextFile(const std::filesystem::path& path, const std::string& content)
{
    std::filesystem::create_directories(path.parent_path());
    std::ofstream stream(path);
    REQUIRE(stream.is_open());
    stream << content;
    stream.close();
}

} // namespace

TEST_CASE("Native server directory is opt-in for an independent installation", "[oberin][bootstrap][server-directory]")
{
    const std::filesystem::path tempRoot = CreateTempRoot("independent-installation");
    const ScopedEnvironmentOverride forceRole("OBERIN_RUNTIME_FORCE_ROLE", "client");
    const ScopedEnvironmentOverride clientRoot("OBERIN_RUNTIME_CLIENT_ROOT", tempRoot.string());
    const ScopedEnvironmentOverride serverDirectoryOverridePath("OBERIN_SERVER_DIRECTORY_OVERRIDE_PATH", "");
    const ScopedEnvironmentOverride serverDirectoryUrl("OBERIN_SERVER_DIRECTORY_URL", "");

    OberinServerDirectoryBootstrapInternal::ResetStateForTests();
    sdbsvc_RefreshIfStaleForSplash();

    sdbsvcSplashServerOption options[4] = {};
    CHECK(sdbsvc_CopySplashServerOptions(options, 4) == 0);
    CHECK_FALSE(std::filesystem::exists(tempRoot / "Oberin Cache" / "Server Directory Cache.json"));
}

TEST_CASE("Native directory opt-in ignores existing cache without deleting it", "[oberin][bootstrap][server-directory]")
{
    const std::filesystem::path tempRoot = CreateTempRoot("independent-existing-cache");
    const std::filesystem::path cachePath = tempRoot / "Oberin Cache" / "Server Directory Cache.json";
    const ScopedEnvironmentOverride forceRole("OBERIN_RUNTIME_FORCE_ROLE", "client");
    const ScopedEnvironmentOverride clientRoot("OBERIN_RUNTIME_CLIENT_ROOT", tempRoot.string());
    const ScopedEnvironmentOverride serverDirectoryOverridePath("OBERIN_SERVER_DIRECTORY_OVERRIDE_PATH", "");
    const ScopedEnvironmentOverride serverDirectoryUrl("OBERIN_SERVER_DIRECTORY_URL", "");
    const std::string cachedJson = R"JSON({"servers":[{
      "id":"previous", "label":"Previous Directory Server",
      "native":{"tcpHost":"previous.example.test","tcpPort":55001}
    }]})JSON";
    WriteTextFile(cachePath, cachedJson);

    OberinServerDirectoryBootstrapInternal::ResetStateForTests();
    sdbsvcSplashServerOption options[4] = {};
    char resolvedHost[256] = "";
    UInt16 resolvedPort = 0;
    CHECK(sdbsvc_CopySplashServerOptions(options, 4) == 0);
    CHECK_FALSE(sdbsvc_ResolveNativeServerId("previous", resolvedHost, sizeof(resolvedHost), &resolvedPort));

    // An explicitly configured but unavailable source may still use its cache.
    {
        const ScopedEnvironmentOverride optedInPath("OBERIN_SERVER_DIRECTORY_OVERRIDE_PATH", "/definitely-missing-server-directory.json");
        REQUIRE(sdbsvc_CopySplashServerOptions(options, 4) == 1);
        REQUIRE(sdbsvc_ResolveNativeServerId("previous", resolvedHost, sizeof(resolvedHost), &resolvedPort));
        CHECK(std::string(resolvedHost) == "previous.example.test");
        CHECK(resolvedPort == 55001);
    }

    // Removing opt-in also discards already-loaded choices, even while fresh.
    const int versionBeforeOptOut = sdbsvc_GetVersion();
    CHECK(sdbsvc_CopySplashServerOptions(options, 4) == 0);
    CHECK(sdbsvc_GetVersion() > versionBeforeOptOut);
    CHECK_FALSE(sdbsvc_ResolveNativeServerId("previous", resolvedHost, sizeof(resolvedHost), &resolvedPort));
    std::ifstream cacheStream(cachePath);
    REQUIRE(cacheStream.is_open());
    std::string cacheAfterOptOut;
    std::getline(cacheStream, cacheAfterOptOut, '\0');
    CHECK(cacheAfterOptOut == cachedJson);
}

TEST_CASE("Server directory bootstrap fails closed without live or cached production data", "[oberin][bootstrap][server-directory]")
{
    const std::filesystem::path tempRoot = CreateTempRoot("generated-fallback");
    const ScopedEnvironmentOverride forceRole("OBERIN_RUNTIME_FORCE_ROLE", "client");
    const ScopedEnvironmentOverride clientRoot("OBERIN_RUNTIME_CLIENT_ROOT", tempRoot.string());
    const ScopedEnvironmentOverride serverDirectoryOverridePath("OBERIN_SERVER_DIRECTORY_OVERRIDE_PATH", "/definitely-missing-server-directory.json");

    OberinServerDirectoryBootstrapInternal::ResetStateForTests();

    char resolvedHost[256] = "";
    UInt16 resolvedPort = 0;
    CHECK_FALSE(sdbsvc_ResolveNativeServerId("modern", resolvedHost, sizeof(resolvedHost), &resolvedPort));
}

TEST_CASE("Server directory bootstrap loads cached last-known-good records", "[oberin][bootstrap][server-directory]")
{
    const std::filesystem::path tempRoot = CreateTempRoot("cache-fallback");
    const ScopedEnvironmentOverride forceRole("OBERIN_RUNTIME_FORCE_ROLE", "client");
    const ScopedEnvironmentOverride clientRoot("OBERIN_RUNTIME_CLIENT_ROOT", tempRoot.string());
    const ScopedEnvironmentOverride serverDirectoryOverridePath("OBERIN_SERVER_DIRECTORY_OVERRIDE_PATH", "/definitely-missing-server-directory.json");

    WriteTextFile(
        tempRoot / "Oberin Cache" / "Server Directory Cache.json",
        R"JSON({
  "servers": [
    {
      "id": "modern",
      "label": "Modern Server",
      "native": {
        "tcpHost": "cached-modern.example.test",
        "tcpPort": 55001
      }
    }
  ]
}
)JSON");

    OberinServerDirectoryBootstrapInternal::ResetStateForTests();

    char resolvedHost[256] = "";
    UInt16 resolvedPort = 0;
    REQUIRE(sdbsvc_ResolveNativeServerId("modern", resolvedHost, sizeof(resolvedHost), &resolvedPort));
    CHECK(std::string(resolvedHost) == "cached-modern.example.test");
    CHECK(resolvedPort == 55001);
}

TEST_CASE("Server directory bootstrap tolerates records without legacy world metadata", "[oberin][bootstrap][server-directory]")
{
    const std::filesystem::path tempRoot = CreateTempRoot("cache-no-world");
    const ScopedEnvironmentOverride forceRole("OBERIN_RUNTIME_FORCE_ROLE", "client");
    const ScopedEnvironmentOverride clientRoot("OBERIN_RUNTIME_CLIENT_ROOT", tempRoot.string());
    const ScopedEnvironmentOverride serverDirectoryOverridePath("OBERIN_SERVER_DIRECTORY_OVERRIDE_PATH", "/definitely-missing-server-directory.json");

    WriteTextFile(
        tempRoot / "Oberin Cache" / "Server Directory Cache.json",
        R"JSON({
  "servers": [
    {
      "id": "classic",
      "label": "Classic Server",
      "native": {
        "tcpHost": "cached-classic.example.test",
        "tcpPort": 54002
      }
    }
  ]
}
)JSON");

    OberinServerDirectoryBootstrapInternal::ResetStateForTests();

    char resolvedHost[256] = "";
    UInt16 resolvedPort = 0;
    REQUIRE(sdbsvc_ResolveNativeServerId("classic", resolvedHost, sizeof(resolvedHost), &resolvedPort));
    CHECK(std::string(resolvedHost) == "cached-classic.example.test");
    CHECK(resolvedPort == 54002);
}

TEST_CASE("Server directory bootstrap fetches live file URL and persists cache", "[oberin][bootstrap][server-directory]")
{
    const std::filesystem::path tempRoot = CreateTempRoot("live-fetch");
    const std::filesystem::path liveDirectoryPath = tempRoot / "live" / "server-directory.json";
    const ScopedEnvironmentOverride forceRole("OBERIN_RUNTIME_FORCE_ROLE", "client");
    const ScopedEnvironmentOverride clientRoot("OBERIN_RUNTIME_CLIENT_ROOT", tempRoot.string());
    const ScopedEnvironmentOverride serverDirectoryOverridePath("OBERIN_SERVER_DIRECTORY_OVERRIDE_PATH", liveDirectoryPath.string());

    WriteTextFile(
        liveDirectoryPath,
        R"JSON({
  "servers": [
    {
      "id": "classic",
      "label": "Classic Server",
      "native": {
        "tcpHost": "live-classic.example.test",
        "tcpPort": 56002
      }
    }
  ]
}
)JSON");

    OberinServerDirectoryBootstrapInternal::ResetStateForTests();

    char resolvedHost[256] = "";
    UInt16 resolvedPort = 0;
    REQUIRE(sdbsvc_ResolveNativeServerId("classic", resolvedHost, sizeof(resolvedHost), &resolvedPort));
    CHECK(std::string(resolvedHost) == "live-classic.example.test");
    CHECK(resolvedPort == 56002);

    const std::filesystem::path cachePath = tempRoot / "Oberin Cache" / "Server Directory Cache.json";
    CHECK(std::filesystem::exists(cachePath));

    const ScopedEnvironmentOverride missingServerDirectoryOverridePath("OBERIN_SERVER_DIRECTORY_OVERRIDE_PATH", "/definitely-missing-server-directory.json");
    OberinServerDirectoryBootstrapInternal::ResetStateForTests();

    char cachedResolvedHost[256] = "";
    UInt16 cachedResolvedPort = 0;
    REQUIRE(sdbsvc_ResolveNativeServerId("classic", cachedResolvedHost, sizeof(cachedResolvedHost), &cachedResolvedPort));
    CHECK(std::string(cachedResolvedHost) == "live-classic.example.test");
    CHECK(cachedResolvedPort == 56002);
}

TEST_CASE("Server directory bootstrap exposes region labels for splash selectors", "[oberin][bootstrap][server-directory]")
{
    const std::filesystem::path tempRoot = CreateTempRoot("splash-region-label");
    const std::filesystem::path liveDirectoryPath = tempRoot / "live" / "server-directory.json";
    const ScopedEnvironmentOverride forceRole("OBERIN_RUNTIME_FORCE_ROLE", "client");
    const ScopedEnvironmentOverride clientRoot("OBERIN_RUNTIME_CLIENT_ROOT", tempRoot.string());
    const ScopedEnvironmentOverride serverDirectoryOverridePath("OBERIN_SERVER_DIRECTORY_OVERRIDE_PATH", liveDirectoryPath.string());

    WriteTextFile(
        liveDirectoryPath,
        R"JSON({
  "servers": [
    {
      "id": "classic-jp",
      "label": "Classic",
      "regionLabel": "JP",
      "native": {
        "tcpHost": "classic-jp.example.test",
        "tcpPort": 56003
      }
    }
  ]
}
)JSON");

    OberinServerDirectoryBootstrapInternal::ResetStateForTests();

    sdbsvcSplashServerOption splashOptions[4] = {};
    REQUIRE(sdbsvc_CopySplashServerOptions(splashOptions, 4) == 1);
    CHECK(std::string(splashOptions[0].label) == "Classic");
    CHECK(std::string(splashOptions[0].regionLabel) == "JP");
    CHECK(std::string(splashOptions[0].serverId) == "classic-jp");
    CHECK(std::string(splashOptions[0].host) == "classic-jp.example.test");
    CHECK(splashOptions[0].tcpPort == 56003);
}

TEST_CASE("Server directory bootstrap resolves native loopback server entries", "[oberin][bootstrap][server-directory]")
{
    const std::filesystem::path tempRoot = CreateTempRoot("native-loopback");
    const std::filesystem::path liveDirectoryPath = tempRoot / "live" / "server-directory.json";
    const ScopedEnvironmentOverride forceRole("OBERIN_RUNTIME_FORCE_ROLE", "client");
    const ScopedEnvironmentOverride clientRoot("OBERIN_RUNTIME_CLIENT_ROOT", tempRoot.string());
    const ScopedEnvironmentOverride serverDirectoryOverridePath("OBERIN_SERVER_DIRECTORY_OVERRIDE_PATH", liveDirectoryPath.string());

    WriteTextFile(
        liveDirectoryPath,
        R"JSON({
  "servers": [
    {
      "id": "development-2",
      "label": "Development 2",
      "native": {
        "tcpHost": "localhost",
        "tcpPort": 44777
      }
    }
  ]
}
)JSON");

    OberinServerDirectoryBootstrapInternal::ResetStateForTests();

    char resolvedHost[256] = "";
    UInt16 resolvedPort = 0;
    REQUIRE(sdbsvc_ResolveNativeServerId(
        "development-2",
        resolvedHost,
        sizeof(resolvedHost),
        &resolvedPort));
    CHECK(std::string(resolvedHost) == "localhost");
    CHECK(resolvedPort == 44777);
}
