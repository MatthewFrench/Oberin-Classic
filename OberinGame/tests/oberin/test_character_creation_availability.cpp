#include <catch2/catch_test_macros.hpp>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <random>
#include <string>

extern "C" {
#include "CharacterCreationAvailability.h"
}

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

std::filesystem::path CreateTempServerRoot()
{
    const auto base = std::filesystem::temp_directory_path();
    static std::mt19937_64 randomGenerator{std::random_device{}()};
    const auto uniqueName = std::filesystem::path("oberin_character_creation_availability_tests")
        / ("case_" + std::to_string(randomGenerator()));
    const auto fullPath = base / uniqueName;
    std::filesystem::create_directories(fullPath);
    return fullPath;
}

} // namespace

TEST_CASE("Character Creator availability loads offline when no persisted status exists", "[oberin][character_creation][availability]")
{
    const std::filesystem::path serverRoot = CreateTempServerRoot();
    const std::filesystem::path statusPath = serverRoot / "CC Status";

    const ScopedEnvironmentOverride forceRole("OBERIN_RUNTIME_FORCE_ROLE", "server");
    const ScopedEnvironmentOverride serverRootOverride("OBERIN_RUNTIME_SERVER_ROOT", serverRoot.string());

    std::filesystem::remove(statusPath);
    ccavail_LoadPersistedState();

    CHECK(ccavail_IsEnabled() == 0);

    std::filesystem::remove_all(serverRoot);
}

TEST_CASE("Character Creator availability persists live toggles and survives reload", "[oberin][character_creation][availability]")
{
    const std::filesystem::path serverRoot = CreateTempServerRoot();
    const std::filesystem::path statusPath = serverRoot / "CC Status";

    const ScopedEnvironmentOverride forceRole("OBERIN_RUNTIME_FORCE_ROLE", "server");
    const ScopedEnvironmentOverride serverRootOverride("OBERIN_RUNTIME_SERVER_ROOT", serverRoot.string());

    std::filesystem::remove(statusPath);
    ccavail_LoadPersistedState();
    REQUIRE(ccavail_IsEnabled() == 0);

    REQUIRE(ccavail_SetEnabled(1) == 0);
    CHECK(ccavail_IsEnabled() == 1);
    CHECK(std::filesystem::exists(statusPath));

    ccavail_LoadPersistedState();
    CHECK(ccavail_IsEnabled() == 1);

    REQUIRE(ccavail_SetEnabled(0) == 0);
    CHECK(ccavail_IsEnabled() == 0);
    CHECK_FALSE(std::filesystem::exists(statusPath));

    ccavail_LoadPersistedState();
    CHECK(ccavail_IsEnabled() == 0);

    std::filesystem::remove_all(serverRoot);
}

TEST_CASE("Character Creator availability ignores external file edits until runtime state is reloaded", "[oberin][character_creation][availability]")
{
    const std::filesystem::path serverRoot = CreateTempServerRoot();
    const std::filesystem::path statusPath = serverRoot / "CC Status";

    const ScopedEnvironmentOverride forceRole("OBERIN_RUNTIME_FORCE_ROLE", "server");
    const ScopedEnvironmentOverride serverRootOverride("OBERIN_RUNTIME_SERVER_ROOT", serverRoot.string());

    std::filesystem::remove(statusPath);
    ccavail_LoadPersistedState();
    REQUIRE(ccavail_SetEnabled(0) == 0);
    REQUIRE(ccavail_IsEnabled() == 0);

    {
        std::ofstream stream(statusPath);
        REQUIRE(stream.is_open());
        stream << "On";
    }

    CHECK(ccavail_IsEnabled() == 0);

    ccavail_LoadPersistedState();
    CHECK(ccavail_IsEnabled() == 1);

    std::filesystem::remove_all(serverRoot);
}
