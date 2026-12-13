#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <system_error>
#include <string>

#include <catch2/catch_test_macros.hpp>

#ifdef end
#pragma push_macro("end")
#undef end
#define OBERIN_RESTORE_TEST_SERVER_RUNTIME_CONFIG_end 1
#endif

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wtautological-constant-out-of-range-compare"
#endif
#include <nlohmann/json.hpp>
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

#ifdef OBERIN_RESTORE_TEST_SERVER_RUNTIME_CONFIG_end
#pragma pop_macro("end")
#undef OBERIN_RESTORE_TEST_SERVER_RUNTIME_CONFIG_end
#endif

#include "ServerRuntimeConfig.h"

namespace fs = std::filesystem;

namespace
{

class ScopedTempDir
{
public:
    explicit ScopedTempDir(const std::string& stem)
    {
        path_ = fs::temp_directory_path() /
                fs::path("oberin_server_runtime_config_" + stem + "_" + std::to_string(std::rand()));
        fs::remove_all(path_);
        fs::create_directories(path_);
    }

    ~ScopedTempDir()
    {
        std::error_code ignored;
        fs::remove_all(path_, ignored);
    }

    const fs::path& path() const
    {
        return path_;
    }

private:
    fs::path path_;
};

class ScopedWorkingDirectory
{
public:
    explicit ScopedWorkingDirectory(const fs::path& nextPath)
        : originalPath_(fs::current_path())
    {
        fs::current_path(nextPath);
    }

    ~ScopedWorkingDirectory()
    {
        std::error_code ignored;
        fs::current_path(originalPath_, ignored);
    }

private:
    fs::path originalPath_;
};

class ScopedEnvironmentValue
{
public:
    ScopedEnvironmentValue(const char* key, const char* value)
        : key_(key == nullptr ? "" : key)
    {
        const char* originalValue = std::getenv(key_.c_str());
        if (originalValue != nullptr)
        {
            hadOriginalValue_ = true;
            originalValue_ = originalValue;
        }

        ApplyValue(value);
    }

    ~ScopedEnvironmentValue()
    {
        if (hadOriginalValue_)
        {
            ApplyValue(originalValue_.c_str());
            return;
        }

        UnsetValue();
    }

private:
    void ApplyValue(const char* value)
    {
#if defined(_WIN32)
        _putenv_s(key_.c_str(), value == nullptr ? "" : value);
#else
        if (value == nullptr)
        {
            unsetenv(key_.c_str());
        }
        else
        {
            setenv(key_.c_str(), value, 1);
        }
#endif
    }

    void UnsetValue()
    {
#if defined(_WIN32)
        _putenv_s(key_.c_str(), "");
#else
        unsetenv(key_.c_str());
#endif
    }

    std::string key_;
    bool hadOriginalValue_ = false;
    std::string originalValue_;
};

nlohmann::json ParseJsonText(const std::string& text)
{
    return nlohmann::json::parse(text);
}

} // namespace

TEST_CASE("Server runtime config reads login message and notification sections", "[oberin][server][runtime_config]")
{
    ScopedTempDir tempDir("reads_sections");
    const fs::path configDir = tempDir.path() / "Oberin Config";
    const fs::path configPath = configDir / "Server Runtime Config.json";

    fs::create_directories(configDir);
    std::ofstream(configPath) << R"json({
  "schemaVersion": 1,
  "server": {
    "id": "local-test",
    "featureFlags": {
      "classicRules": true
    },
    "runtimeConfig": {
      "regionVariant": "jp-preview"
    },
    "presentation": {
      "loginMessageLines": [
        "Welcome to Oberin.",
        "Behave."
      ]
    },
    "notifications": {
      "events": {
        "targets": {
          "default": {
            "ntfy": {}
          }
        },
        "routes": {
          "playerLogin": "default"
        }
      },
      "secretValues": {
        "default": {
          "ntfy": {
            "topicUrl": "https://ntfy.example.test/oberin"
          }
        }
      }
    }
  }
})json";

    ScopedWorkingDirectory scopedWorkingDirectory(tempDir.path());
    serverruntimeconfig_ResetForTests();

    CHECK(OberinServerRuntimeConfig::ReadServerIdText() == "local-test");
    CHECK(ParseJsonText(OberinServerRuntimeConfig::ReadServerFeatureFlagsJsonText()) == ParseJsonText(R"json({
  "classicRules": true
})json"));
    CHECK(ParseJsonText(OberinServerRuntimeConfig::ReadServerRuntimeConfigJsonText()) == ParseJsonText(R"json({
  "regionVariant": "jp-preview"
})json"));
    REQUIRE(std::string(serverruntimeconfig_GetConfiguredLoginMessageText()) == "Welcome to Oberin.\nBehave.");
    CHECK(ParseJsonText(OberinServerRuntimeConfig::ReadNotificationEventConfigJsonText()) == ParseJsonText(R"json({
  "targets": {
    "default": {
      "ntfy": {}
    }
  },
  "routes": {
    "playerLogin": "default"
  }
})json"));
    CHECK(ParseJsonText(OberinServerRuntimeConfig::ReadNotificationSecretValuesJsonText()) == ParseJsonText(R"json({
  "default": {
    "ntfy": {
      "topicUrl": "https://ntfy.example.test/oberin"
    }
  }
})json"));
}

TEST_CASE("Server runtime config treats missing file as empty", "[oberin][server][runtime_config]")
{
    ScopedTempDir tempDir("missing_file");
    ScopedWorkingDirectory scopedWorkingDirectory(tempDir.path());
    serverruntimeconfig_ResetForTests();

    CHECK(serverruntimeconfig_GetConfiguredLoginMessageText() == nullptr);
    CHECK(OberinServerRuntimeConfig::ReadNotificationEventConfigJsonText().empty());
    CHECK(OberinServerRuntimeConfig::ReadNotificationSecretValuesJsonText().empty());
}

TEST_CASE("Server runtime config honors explicit override path when present", "[oberin][server][runtime_config]")
{
    ScopedTempDir tempDir("override_file");
    const fs::path defaultConfigDir = tempDir.path() / "Oberin Config";
    const fs::path defaultConfigPath = defaultConfigDir / "Server Runtime Config.json";
    const fs::path overrideConfigPath = tempDir.path() / "local-server-runtime-config.json";

    fs::create_directories(defaultConfigDir);
    std::ofstream(defaultConfigPath) << R"json({
  "schemaVersion": 1,
  "server": {
    "id": "default-config",
    "featureFlags": {},
    "runtimeConfig": {},
    "presentation": {
      "loginMessageLines": ["Default"]
    },
    "notifications": {
      "events": {},
      "secretValues": {}
    }
  }
})json";
    std::ofstream(overrideConfigPath) << R"json({
  "schemaVersion": 1,
  "server": {
    "id": "override-config",
    "featureFlags": {},
    "runtimeConfig": {},
    "presentation": {
      "loginMessageLines": ["Override"]
    },
    "notifications": {
      "events": {},
      "secretValues": {}
    }
  }
})json";

    ScopedWorkingDirectory scopedWorkingDirectory(tempDir.path());
    ScopedEnvironmentValue runtimeConfigOverride("OBERIN_SERVER_RUNTIME_CONFIG_PATH", overrideConfigPath.string().c_str());
    serverruntimeconfig_ResetForTests();

    CHECK(OberinServerRuntimeConfig::ReadServerIdText() == "override-config");
    REQUIRE(std::string(serverruntimeconfig_GetConfiguredLoginMessageText()) == "Override");
}

TEST_CASE("Server runtime config falls back to packaged path when override file is missing", "[oberin][server][runtime_config]")
{
    ScopedTempDir tempDir("override_missing");
    const fs::path configDir = tempDir.path() / "Oberin Config";
    const fs::path configPath = configDir / "Server Runtime Config.json";
    const fs::path missingOverridePath = tempDir.path() / "missing-server-runtime-config.json";

    fs::create_directories(configDir);
    std::ofstream(configPath) << R"json({
  "schemaVersion": 1,
  "server": {
    "id": "fallback-config",
    "featureFlags": {},
    "runtimeConfig": {},
    "presentation": {
      "loginMessageLines": ["Fallback"]
    },
    "notifications": {
      "events": {},
      "secretValues": {}
    }
  }
})json";

    ScopedWorkingDirectory scopedWorkingDirectory(tempDir.path());
    ScopedEnvironmentValue runtimeConfigOverride("OBERIN_SERVER_RUNTIME_CONFIG_PATH", missingOverridePath.string().c_str());
    serverruntimeconfig_ResetForTests();

    CHECK(OberinServerRuntimeConfig::ReadServerIdText() == "fallback-config");
    REQUIRE(std::string(serverruntimeconfig_GetConfiguredLoginMessageText()) == "Fallback");
}

TEST_CASE("Server runtime config ignores override paths inside app bundle resources", "[oberin][server][runtime_config]")
{
    ScopedTempDir tempDir("bundle_override_guard");
    const fs::path packagedConfigDir = tempDir.path() / "Oberin Config";
    const fs::path packagedConfigPath = packagedConfigDir / "Server Runtime Config.json";
    const fs::path bundleOverrideConfigDir =
        tempDir.path() / "Oberin Server.app" / "Contents" / "Resources" / "Oberin Config";
    const fs::path bundleOverrideConfigPath = bundleOverrideConfigDir / "Server Runtime Config.json";

    fs::create_directories(packagedConfigDir);
    fs::create_directories(bundleOverrideConfigDir);
    std::ofstream(packagedConfigPath) << R"json({
  "schemaVersion": 1,
  "server": {
    "id": "packaged-safe",
    "featureFlags": {},
    "runtimeConfig": {},
    "presentation": {
      "loginMessageLines": ["Packaged"]
    },
    "notifications": {
      "events": {},
      "secretValues": {}
    }
  }
})json";
    std::ofstream(bundleOverrideConfigPath) << R"json({
  "schemaVersion": 1,
  "server": {
    "id": "bundle-override"
  }
})json";

    ScopedWorkingDirectory scopedWorkingDirectory(tempDir.path());
    ScopedEnvironmentValue runtimeConfigOverride("OBERIN_SERVER_RUNTIME_CONFIG_PATH", bundleOverrideConfigPath.string().c_str());
    serverruntimeconfig_ResetForTests();

    CHECK(OberinServerRuntimeConfig::ReadServerIdText() == "packaged-safe");
    REQUIRE(std::string(serverruntimeconfig_GetConfiguredLoginMessageText()) == "Packaged");
}
