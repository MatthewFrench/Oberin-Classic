#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#if !defined(_WIN32)
#include <csignal>
#include <sys/resource.h>
#endif

#include <catch2/catch_test_macros.hpp>

extern "C" {
#include "RuntimePaths.h"
#include "TextLog.h"
}

namespace fs = std::filesystem;

namespace
{
#if defined(_WIN32)
constexpr const char* kTextWriteNewline = "\r\n";
#else
constexpr const char* kTextWriteNewline = "\n";
#endif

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
        Set(value);
    }

    ScopedEnvVar(const char* name)
        : name_(name)
    {
        const char* existing = std::getenv(name_);
        if (existing != nullptr)
        {
            hadOldValue_ = true;
            oldValue_ = existing;
        }
        Unset();
    }

    ~ScopedEnvVar()
    {
        if (hadOldValue_)
        {
            Set(oldValue_);
        }
        else
        {
            Unset();
        }
    }

private:
    void Set(const std::string& value) const
    {
#if defined(_WIN32)
        _putenv_s(name_, value.c_str());
#else
        setenv(name_, value.c_str(), 1);
#endif
    }

    void Unset() const
    {
#if defined(_WIN32)
        _putenv_s(name_, "");
#else
        unsetenv(name_);
#endif
    }

    const char* name_ = nullptr;
    bool hadOldValue_ = false;
    std::string oldValue_;
};

class ScopedWorkingDirectory
{
public:
    explicit ScopedWorkingDirectory(const fs::path& path)
    {
        original_ = fs::current_path();
        fs::current_path(path);
    }

    ~ScopedWorkingDirectory()
    {
        fs::current_path(original_);
    }

private:
    fs::path original_;
};

class ScopedTempDir
{
public:
    explicit ScopedTempDir(const std::string& stem)
    {
        path_ = fs::temp_directory_path() /
                fs::path("oberin_runtime_paths_" + stem + "_" + std::to_string(std::rand()));
        fs::remove_all(path_);
        fs::create_directories(path_);
    }

    ~ScopedTempDir()
    {
        std::error_code ignoreError;
        fs::remove_all(path_, ignoreError);
    }

    const fs::path& path() const
    {
        return path_;
    }

private:
    fs::path path_;
};

void WriteFile(const fs::path& path, const std::string& bytes)
{
    fs::create_directories(path.parent_path());
    std::ofstream output(path, std::ios::binary);
    REQUIRE(output.is_open());
    output.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    output.close();
    REQUIRE(output.good());
}

#if !defined(_WIN32)
class ScopedFileSizeLimit
{
public:
    explicit ScopedFileSizeLimit(rlim_t limit)
    {
        REQUIRE(getrlimit(RLIMIT_FSIZE, &oldLimit_) == 0);
        struct sigaction ignoreAction{};
        ignoreAction.sa_handler = SIG_IGN;
        sigemptyset(&ignoreAction.sa_mask);
        REQUIRE(sigaction(SIGXFSZ, &ignoreAction, &oldAction_) == 0);
        struct rlimit limited = oldLimit_;
        limited.rlim_cur = limit;
        const int result = setrlimit(RLIMIT_FSIZE, &limited);
        if (result != 0)
        {
            sigaction(SIGXFSZ, &oldAction_, nullptr);
        }
        REQUIRE(result == 0);
    }

    ~ScopedFileSizeLimit()
    {
        CHECK(setrlimit(RLIMIT_FSIZE, &oldLimit_) == 0);
        CHECK(sigaction(SIGXFSZ, &oldAction_, nullptr) == 0);
    }

private:
    struct rlimit oldLimit_{};
    struct sigaction oldAction_{};
};
#endif

std::string ReadFile(const fs::path& path)
{
    std::ifstream input(path, std::ios::binary);
    REQUIRE(input.is_open());
    return std::string(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>());
}
} // namespace

TEST_CASE("Native preference directories follow explicit client and server roots", "[oberin][runtime_paths][unit]")
{
    ScopedTempDir temp("native_prefs");
    const fs::path clientRoot = temp.path() / "client" / "nested";
    const fs::path serverRoot = temp.path() / "server" / "nested";
    ScopedEnvVar client("OBERIN_RUNTIME_CLIENT_ROOT", clientRoot.string());
    ScopedEnvVar server("OBERIN_RUNTIME_SERVER_ROOT", serverRoot.string());
    for (const char* selectedRole : {"client", "server"})
    {
        ScopedEnvVar role("OBERIN_RUNTIME_FORCE_ROLE", selectedRole);
        const fs::path expected = std::string(selectedRole) == "client" ? clientRoot : serverRoot;
        char directory[4096]{};
        REQUIRE(rp_GetPreferencesDirectory(directory, sizeof(directory)) == 1);
        REQUIRE(fs::path(directory) == expected);
        REQUIRE(fs::is_directory(expected));
        WriteFile(expected / "native prefs", "saved preferences");
        REQUIRE(rp_GetPreferencesDirectory(directory, sizeof(directory)) == 1);
        REQUIRE(ReadFile(expected / "native prefs") == "saved preferences");
    }
}

TEST_CASE("Native preference directory failures do not fall back to another root", "[oberin][runtime_paths][unit]")
{
    ScopedTempDir temp("native_prefs_error");
    const fs::path blockedRoot = temp.path() / "file";
    WriteFile(blockedRoot, "preserve this file");
    ScopedEnvVar role("OBERIN_RUNTIME_FORCE_ROLE", "client");
    ScopedEnvVar client("OBERIN_RUNTIME_CLIENT_ROOT", blockedRoot.string());
    char directory[4096]{};
    REQUIRE(rp_GetPreferencesDirectory(directory, sizeof(directory)) == 0);
    REQUIRE(ReadFile(blockedRoot) == "preserve this file");
    REQUIRE(rp_GetPreferencesDirectory(directory, 1) == 0);
    REQUIRE(rp_GetPreferencesDirectory(nullptr, 0) == 0);
}

TEST_CASE("Native preference roots reject relative overrides without creating directories", "[oberin][runtime_paths][unit]")
{
    ScopedTempDir temp("native_prefs_relative");
    ScopedWorkingDirectory cwd(temp.path());
    for (const char* selectedRole : {"client", "server"})
    {
        ScopedEnvVar role("OBERIN_RUNTIME_FORCE_ROLE", selectedRole);
        for (const char* invalidRoot : {"relative-prefs", "C:relative-prefs"})
        {
            ScopedEnvVar client("OBERIN_RUNTIME_CLIENT_ROOT", invalidRoot);
            ScopedEnvVar server("OBERIN_RUNTIME_SERVER_ROOT", invalidRoot);
            char directory[4096]{};
            REQUIRE(rp_GetPreferencesDirectory(directory, sizeof(directory)) == 0);
            REQUIRE(fs::is_empty(temp.path()));
        }
    }
}

TEST_CASE("Server mutable files redirect and append mode seeds legacy content", "[oberin][runtime_paths][unit]")
{
    ScopedTempDir temp("server_seed");
    const fs::path legacyRoot = temp.path() / "legacy";
    const fs::path serverRoot = temp.path() / "server_root";
    const fs::path clientRoot = temp.path() / "client_root";
    fs::create_directories(legacyRoot);
    fs::create_directories(serverRoot);
    fs::create_directories(clientRoot);

    const fs::path legacyBan = legacyRoot / "ban";
    {
        std::ofstream output(legacyBan, std::ios::binary);
        REQUIRE(output.is_open());
        output << "legacy\n";
    }

    ScopedWorkingDirectory cwd(legacyRoot);
    ScopedEnvVar role("OBERIN_RUNTIME_FORCE_ROLE", "server");
    ScopedEnvVar server("OBERIN_RUNTIME_SERVER_ROOT", serverRoot.string());
    ScopedEnvVar client("OBERIN_RUNTIME_CLIENT_ROOT", clientRoot.string());

    char resolved[4096] = {0};
    RuntimePathResolutionInfo info{};
    REQUIRE(rp_ResolvePathForOpen("ban", "a", resolved, sizeof(resolved), &info) == 1);
    REQUIRE(info.redirected == 1);
    REQUIRE(info.legacyFallback == 0);

    FILE* file = rp_FOpen("ban", "a", "test_server_seed");
    REQUIRE(file != nullptr);
    std::fputs("new\n", file);
    std::fclose(file);

    const fs::path redirectedBan = serverRoot / "ban";
    REQUIRE(fs::exists(redirectedBan));
    REQUIRE(ReadFile(redirectedBan) == std::string("legacy\nnew") + kTextWriteNewline);
    REQUIRE(ReadFile(legacyBan) == "legacy\n");
}

TEST_CASE("Fresh worlds enable character creation once, existing worlds keep operator settings",
          "[oberin][runtime_paths][unit][character_creation]")
{
    ScopedTempDir temp("startup_creation");
    const auto source = temp.path() / "seed";
    const auto world = temp.path() / "new world";
    const auto marker = world / "CC Status";
    WriteFile(source / "Server Settings", "example\n");
    ScopedEnvVar role("OBERIN_RUNTIME_FORCE_ROLE", "server");
    ScopedEnvVar seed("OBERIN_RUNTIME_SERVER_SEED_ROOT", source.string());
    ScopedEnvVar server("OBERIN_RUNTIME_SERVER_ROOT", world.string());

    SECTION("missing directory")
    {
        REQUIRE_FALSE(fs::exists(world));
        REQUIRE(rp_RunServerStartupMigration() == 1);
        CHECK(ReadFile(marker) == "On\n");
    }
    SECTION("empty directory already created for preferences")
    {
        fs::create_directories(world);
        REQUIRE(rp_RunServerStartupMigration() == 1);
        REQUIRE(ReadFile(marker) == "On\n");
        REQUIRE(fs::remove(marker));
        WriteFile(source / "CC Status", "On\n");
        REQUIRE(rp_RunServerStartupMigration() == 1);
        CHECK_FALSE(fs::exists(marker));
    }
    SECTION("only desktop metadata")
    {
        WriteFile(world / ".DS_Store", "metadata");
        REQUIRE(rp_RunServerStartupMigration() == 1);
        CHECK(ReadFile(marker) == "On\n");
    }
    SECTION("server preferences before a world exists")
    {
        const char* names[] = {"Server Recently Online.bin", "Oberin Prefs (cb)", ".DS_Store"};
        for (const char* name : names)
        {
            fs::remove_all(world);
            WriteFile(world / name, "prior UI preferences");
            REQUIRE(rp_RunServerStartupMigration() == 1);
            CHECK(ReadFile(marker) == "On\n");
            CHECK(ReadFile(world / name) == "prior UI preferences");
            REQUIRE(fs::remove(marker));
            REQUIRE(rp_RunServerStartupMigration() == 1);
            CHECK_FALSE(fs::exists(marker));
        }
    }
    SECTION("preferences and desktop metadata together")
    {
        WriteFile(world / "Server Recently Online.bin", "recent players");
        WriteFile(world / "Oberin Prefs (cb)", "UI preferences");
        WriteFile(world / ".DS_Store", "Finder metadata");
        REQUIRE(rp_RunServerStartupMigration() == 1);
        CHECK(ReadFile(marker) == "On\n");
    }
    SECTION("a folder with a preference filename still counts as world data")
    {
        fs::create_directories(world / "Server Recently Online.bin");
        REQUIRE(rp_RunServerStartupMigration() == 1);
        CHECK_FALSE(fs::exists(marker));
    }
    SECTION("older world with registration disabled")
    {
        WriteFile(world / "Accounts" / "Fern", "saved");
        WriteFile(world / "Server Recently Online.bin", "recent players");
        WriteFile(world / "Oberin Prefs (cb)", "UI preferences");
        REQUIRE(rp_RunServerStartupMigration() == 1);
        CHECK_FALSE(fs::exists(marker));
        CHECK(ReadFile(world / "Accounts" / "Fern") == "saved");
    }
    SECTION("preserve the operator's existing marker")
    {
        WriteFile(marker, "On");
        REQUIRE(rp_RunServerStartupMigration() == 1);
        CHECK(ReadFile(marker) == "On");
    }
}

TEST_CASE("Server startup migration copies missing seed files before redirected reads", "[oberin][runtime_paths][unit]")
{
    ScopedTempDir temp("startup_migration_file");
    const fs::path legacyRoot = temp.path() / "cwd";
    const fs::path seedRoot = temp.path() / "seed_root";
    const fs::path serverRoot = temp.path() / "server_root";
    const fs::path clientRoot = temp.path() / "client_root";
    fs::create_directories(legacyRoot);
    fs::create_directories(seedRoot);
    fs::create_directories(serverRoot);
    fs::create_directories(clientRoot);

    const fs::path seedServerSettings = seedRoot / "Server Settings";
    {
        std::ofstream output(seedServerSettings, std::ios::binary);
        REQUIRE(output.is_open());
        output << "AllowGuests=1\n";
    }

    ScopedWorkingDirectory cwd(legacyRoot);
    ScopedEnvVar role("OBERIN_RUNTIME_FORCE_ROLE", "server");
    ScopedEnvVar server("OBERIN_RUNTIME_SERVER_ROOT", serverRoot.string());
    ScopedEnvVar client("OBERIN_RUNTIME_CLIENT_ROOT", clientRoot.string());
    ScopedEnvVar seed("OBERIN_RUNTIME_SERVER_SEED_ROOT", seedRoot.string());

    REQUIRE(rp_RunServerStartupMigration() == 1);
    REQUIRE(ReadFile(serverRoot / "Server Settings") == "AllowGuests=1\n");

    char resolved[4096] = {0};
    RuntimePathResolutionInfo info{};
    REQUIRE(rp_ResolvePathForOpen("Server Settings", "r", resolved, sizeof(resolved), &info) == 1);
    REQUIRE(info.redirected == 1);
    REQUIRE(info.legacyFallback == 0);
    REQUIRE(fs::path(resolved) == serverRoot / "Server Settings");

    FILE* file = rp_FOpen("Server Settings", "r", "test_server_settings_redirected_read");
    REQUIRE(file != nullptr);
    char line[128] = {0};
    REQUIRE(std::fgets(line, sizeof(line), file) != nullptr);
    std::fclose(file);
    REQUIRE(std::string(line) == "AllowGuests=1\n");
}

TEST_CASE("Server startup migration preserves existing writable files", "[oberin][runtime_paths][unit]")
{
    ScopedTempDir temp("startup_migration_preserve");
    const fs::path legacyRoot = temp.path() / "cwd";
    const fs::path seedRoot = temp.path() / "seed_root";
    const fs::path serverRoot = temp.path() / "server_root";
    const fs::path clientRoot = temp.path() / "client_root";
    fs::create_directories(legacyRoot);
    fs::create_directories(seedRoot);
    fs::create_directories(serverRoot);
    fs::create_directories(clientRoot);

    {
        std::ofstream output(seedRoot / "Server Settings", std::ios::binary);
        REQUIRE(output.is_open());
        output << "seed-value\n";
    }
    {
        std::ofstream output(serverRoot / "Server Settings", std::ios::binary);
        REQUIRE(output.is_open());
        output << "runtime-value\n";
    }

    ScopedWorkingDirectory cwd(legacyRoot);
    ScopedEnvVar role("OBERIN_RUNTIME_FORCE_ROLE", "server");
    ScopedEnvVar server("OBERIN_RUNTIME_SERVER_ROOT", serverRoot.string());
    ScopedEnvVar client("OBERIN_RUNTIME_CLIENT_ROOT", clientRoot.string());
    ScopedEnvVar seed("OBERIN_RUNTIME_SERVER_SEED_ROOT", seedRoot.string());

    REQUIRE(rp_RunServerStartupMigration() == 1);
    REQUIRE(ReadFile(serverRoot / "Server Settings") == "runtime-value\n");
}

TEST_CASE("Server startup migration creates writable directories and copies nested files", "[oberin][runtime_paths][unit]")
{
    ScopedTempDir temp("startup_migration_tree");
    const fs::path legacyRoot = temp.path() / "cwd";
    const fs::path seedRoot = temp.path() / "seed_root";
    const fs::path serverRoot = temp.path() / "server_root";
    const fs::path clientRoot = temp.path() / "client_root";
    fs::create_directories(legacyRoot);
    fs::create_directories(seedRoot / "Accounts" / "nested");
    fs::create_directories(seedRoot / "Creature Settings");
    fs::create_directories(serverRoot);
    fs::create_directories(clientRoot);

    {
        std::ofstream output(seedRoot / "Accounts" / "nested" / "player.txt", std::ios::binary);
        REQUIRE(output.is_open());
        output << "player-data\n";
    }
    {
        std::ofstream output(seedRoot / "Creature Settings" / "Wolf", std::ios::binary);
        REQUIRE(output.is_open());
        output << "creature-data\n";
    }

    ScopedWorkingDirectory cwd(legacyRoot);
    ScopedEnvVar role("OBERIN_RUNTIME_FORCE_ROLE", "server");
    ScopedEnvVar server("OBERIN_RUNTIME_SERVER_ROOT", serverRoot.string());
    ScopedEnvVar client("OBERIN_RUNTIME_CLIENT_ROOT", clientRoot.string());
    ScopedEnvVar seed("OBERIN_RUNTIME_SERVER_SEED_ROOT", seedRoot.string());

    REQUIRE(rp_RunServerStartupMigration() == 1);
    REQUIRE(fs::is_directory(serverRoot / "Oberin Containers"));
    REQUIRE(fs::is_directory(serverRoot / "Accounts"));
    REQUIRE(ReadFile(serverRoot / "Accounts" / "nested" / "player.txt") == "player-data\n");
    REQUIRE(ReadFile(serverRoot / "Creature Settings" / "Wolf") == "creature-data\n");
}

TEST_CASE("Server directory seeding preserves binary sidecars, empty files and historical ownership bytes", "[oberin][runtime_paths][migration][unit]")
{
    ScopedTempDir temp("seed tree with spaces");
    const fs::path seedRoot = temp.path() / "read only seed";
    const fs::path serverRoot = temp.path() / "live server state";
    std::string binaryPayload;
    for (unsigned int i = 0; i < 12000; ++i)
    {
        binaryPayload.push_back(static_cast<char>(i % 256));
    }
    // Synthetic byte fixtures exercise copying, not gameplay/save-format validity.
    const std::vector<std::pair<fs::path, std::string>> fixtures = {
        {"Accounts/nested player/fixture", binaryPayload},
        {"Accounts Check/fixture", "checked\n"},
        {"Oberin Signs/Sign 1-2", "sign text\r\n"},
        {"Oberin Halls/Halls Locations", "1-2\n"},
        {"Oberin Halls/Archive with spaces/Hall 1-2", "historical guild name\nowner unchanged\n"},
        {"Oberin Halls/Guild emblem", ""},
        {"Oberin Halls/Guild emblem.rsrc", binaryPayload},
        {"Oberin Halls/._Guild emblem", binaryPayload},
        {"Oberin Halls/.metadata", "hidden fixture\n"},
        {"Oberin Containers/Con 1-2", "historical owner\ninventory unchanged\n"},
        {"Creature Settings/Grey Wolf", "creature fixture\n"},
        {"Oberin World", binaryPayload},
        {"Oberin World 2", ""},
    };
    for (const auto& fixture : fixtures)
    {
        WriteFile(seedRoot / fixture.first, fixture.second);
    }
    fs::create_directories(seedRoot / "Oberin Halls" / "Empty archive");

    ScopedEnvVar role("OBERIN_RUNTIME_FORCE_ROLE", "server");
    ScopedEnvVar server("OBERIN_RUNTIME_SERVER_ROOT", serverRoot.string());
    ScopedEnvVar seed("OBERIN_RUNTIME_SERVER_SEED_ROOT", seedRoot.string());

    REQUIRE(rp_RunServerStartupMigration() == 1);
    for (const auto& fixture : fixtures)
    {
        INFO(fixture.first.string());
        REQUIRE(fs::is_regular_file(serverRoot / fixture.first));
        REQUIRE(ReadFile(serverRoot / fixture.first) == fixture.second);
        REQUIRE(ReadFile(seedRoot / fixture.first) == fixture.second);
    }
    REQUIRE(fs::is_directory(serverRoot / "Oberin Halls" / "Empty archive"));
    REQUIRE(fs::is_directory(serverRoot / "GM Logs"));

    // Repeat without deleting any live files: first-run migration is idempotent.
    REQUIRE(rp_RunServerStartupMigration() == 1);
    for (const auto& fixture : fixtures)
    {
        REQUIRE(ReadFile(serverRoot / fixture.first) == fixture.second);
        REQUIRE(ReadFile(seedRoot / fixture.first) == fixture.second);
    }
}

TEST_CASE("Server reseeding fills missing nested files without replacing live world or guild state", "[oberin][runtime_paths][migration][unit]")
{
    ScopedTempDir temp("preserve nested state");
    const fs::path seedRoot = temp.path() / "seed";
    const fs::path serverRoot = temp.path() / "live";
    const std::vector<std::pair<fs::path, std::string>> liveFiles = {
        {"Oberin Halls/Halls Locations", ""},
        {"Oberin Halls/nested/Hall 1-2", "live guild owner\n"},
        {"Oberin Halls/nested/Hall 1-2.rsrc", "live sidecar\n"},
        {"Oberin Containers/Con 1-2", "live contents and owner\n"},
        {"Accounts/nested/fixture", "live account fixture\n"},
        {"Oberin World", "live world\n"},
    };
    for (const auto& file : liveFiles)
    {
        WriteFile(seedRoot / file.first, "different seed bytes\n");
        WriteFile(serverRoot / file.first, file.second);
    }
    ScopedEnvVar role("OBERIN_RUNTIME_FORCE_ROLE", "server");
    ScopedEnvVar server("OBERIN_RUNTIME_SERVER_ROOT", serverRoot.string());
    ScopedEnvVar seed("OBERIN_RUNTIME_SERVER_SEED_ROOT", seedRoot.string());

    REQUIRE(rp_RunServerStartupMigration() == 1);
    WriteFile(seedRoot / "Oberin Halls" / "nested" / "new missing hall", "new seed\n");
    REQUIRE(rp_RunServerStartupMigration() == 1);
    REQUIRE(ReadFile(serverRoot / "Oberin Halls" / "nested" / "new missing hall") == "new seed\n");
    for (const auto& file : liveFiles)
    {
        INFO(file.first.string());
        REQUIRE(ReadFile(serverRoot / file.first) == file.second);
        REQUIRE(ReadFile(seedRoot / file.first) == "different seed bytes\n");
    }
}

TEST_CASE("Server seeding rejects file and directory conflicts without replacing either side", "[oberin][runtime_paths][migration][unit]")
{
    ScopedTempDir temp("seed type conflict");
    const fs::path seedRoot = temp.path() / "seed";
    const fs::path serverRoot = temp.path() / "live";
    fs::create_directories(seedRoot);
    fs::create_directories(serverRoot);
    fs::path preservedFile;

    SECTION("A live file cannot stand in for a seed directory")
    {
        WriteFile(seedRoot / "Oberin Halls" / "nested" / "hall", "seed\n");
        preservedFile = serverRoot / "Oberin Halls" / "nested";
    }
    SECTION("A live directory cannot stand in for a seed file")
    {
        WriteFile(seedRoot / "Oberin Containers" / "container", "seed\n");
        preservedFile = serverRoot / "Oberin Containers" / "container" / "live child";
    }
    SECTION("A live file cannot stand in for a top level directory")
    {
        fs::create_directories(seedRoot / "Oberin Halls");
        preservedFile = serverRoot / "Oberin Halls";
    }
    SECTION("A live directory cannot stand in for a top level file")
    {
        WriteFile(seedRoot / "Oberin World", "seed\n");
        preservedFile = serverRoot / "Oberin World" / "live child";
    }
    WriteFile(preservedFile, "preserve this live data\n");
    ScopedEnvVar role("OBERIN_RUNTIME_FORCE_ROLE", "server");
    ScopedEnvVar server("OBERIN_RUNTIME_SERVER_ROOT", serverRoot.string());
    ScopedEnvVar seed("OBERIN_RUNTIME_SERVER_SEED_ROOT", seedRoot.string());

    errno = 0;
    REQUIRE(rp_RunServerStartupMigration() == 0);
    REQUIRE(errno == EIO);
    REQUIRE(ReadFile(preservedFile) == "preserve this live data\n");
}

TEST_CASE("Server seeding reports invalid roots and source types", "[oberin][runtime_paths][migration][unit]")
{
    ScopedTempDir temp("invalid seed");
    const fs::path seedRoot = temp.path() / "seed";
    const fs::path serverRoot = temp.path() / "live";
    fs::create_directories(seedRoot);
    fs::path preservedFile;

    SECTION("Missing explicit seed root")
    {
        fs::remove(seedRoot);
    }
    SECTION("Writable root is a file")
    {
        preservedFile = serverRoot;
        WriteFile(preservedFile, "preserve fixture\n");
    }
    SECTION("Directory seed rule is a file")
    {
        preservedFile = seedRoot / "Oberin Halls";
        WriteFile(preservedFile, "preserve fixture\n");
    }
    SECTION("File seed rule is a directory")
    {
        preservedFile = seedRoot / "Oberin World" / "seed child";
        WriteFile(preservedFile, "preserve fixture\n");
    }
    ScopedEnvVar role("OBERIN_RUNTIME_FORCE_ROLE", "server");
    ScopedEnvVar server("OBERIN_RUNTIME_SERVER_ROOT", serverRoot.string());
    ScopedEnvVar seed("OBERIN_RUNTIME_SERVER_SEED_ROOT", seedRoot.string());

    errno = 0;
    REQUIRE(rp_RunServerStartupMigration() == 0);
    REQUIRE(errno == EIO);
    if (!preservedFile.empty())
    {
        REQUIRE(ReadFile(preservedFile) == "preserve fixture\n");
    }
}

TEST_CASE("Client role does not migrate server seeds", "[oberin][runtime_paths][migration][unit]")
{
    ScopedTempDir temp("client no server seed");
    const fs::path seedRoot = temp.path() / "seed";
    const fs::path serverRoot = temp.path() / "live";
    WriteFile(seedRoot / "Oberin Halls" / "hall", "seed\n");
    ScopedEnvVar role("OBERIN_RUNTIME_FORCE_ROLE", "client");
    ScopedEnvVar server("OBERIN_RUNTIME_SERVER_ROOT", serverRoot.string());
    ScopedEnvVar seed("OBERIN_RUNTIME_SERVER_SEED_ROOT", seedRoot.string());

    REQUIRE(rp_RunServerStartupMigration() == 1);
    REQUIRE_FALSE(fs::exists(serverRoot));
    REQUIRE(ReadFile(seedRoot / "Oberin Halls" / "hall") == "seed\n");
}

#if !defined(_WIN32)
TEST_CASE("Server seeding does not follow a dangling live-file symlink", "[oberin][runtime_paths][migration][unit]")
{
    ScopedTempDir temp("preserve dangling destination");
    const fs::path seedRoot = temp.path() / "seed";
    const fs::path serverRoot = temp.path() / "live";
    const fs::path relativePath = fs::path("Oberin Halls") / "Hall 1-2";
    const fs::path unrelatedTarget = temp.path() / "must not be created";
    WriteFile(seedRoot / relativePath, "seed fixture\n");
    fs::create_directories((serverRoot / relativePath).parent_path());
    fs::create_symlink(unrelatedTarget, serverRoot / relativePath);
    ScopedEnvVar role("OBERIN_RUNTIME_FORCE_ROLE", "server");
    ScopedEnvVar server("OBERIN_RUNTIME_SERVER_ROOT", serverRoot.string());
    ScopedEnvVar seed("OBERIN_RUNTIME_SERVER_SEED_ROOT", seedRoot.string());

    REQUIRE(rp_RunServerStartupMigration() == 0);
    REQUIRE_FALSE(fs::exists(unrelatedTarget));
    REQUIRE(fs::is_symlink(fs::symlink_status(serverRoot / relativePath)));
    REQUIRE(ReadFile(seedRoot / relativePath) == "seed fixture\n");
}
#endif

#if !defined(_WIN32)
TEST_CASE("Failed seed writes are removed and a later startup can retry", "[oberin][runtime_paths][migration][unit]")
{
    ScopedTempDir temp("failed seed write");
    const fs::path seedRoot = temp.path() / "seed";
    const fs::path serverRoot = temp.path() / "live";
    std::string payload;
    SECTION("Failure flushing the stdio buffer at close")
    {
        payload.assign(100, 'c');
    }
    SECTION("Failure writing a full copy buffer")
    {
        payload.assign(16384, 'w');
    }
    const fs::path relativePath = fs::path("Oberin Containers") / "container fixture";
    WriteFile(seedRoot / relativePath, payload);
    WriteFile(serverRoot / "Oberin World", "live world\n");
    ScopedEnvVar role("OBERIN_RUNTIME_FORCE_ROLE", "server");
    ScopedEnvVar server("OBERIN_RUNTIME_SERVER_ROOT", serverRoot.string());
    ScopedEnvVar seed("OBERIN_RUNTIME_SERVER_SEED_ROOT", seedRoot.string());

    int result;
    int error;
    {
        // A real filesystem write limit, with no replacement implementation.
        ScopedFileSizeLimit limit(32);
        errno = 0;
        result = rp_RunServerStartupMigration();
        error = errno;
    }
    REQUIRE(result == 0);
    REQUIRE(error == EIO);
    REQUIRE_FALSE(fs::exists(serverRoot / relativePath));
    REQUIRE(ReadFile(seedRoot / relativePath) == payload);
    REQUIRE(ReadFile(serverRoot / "Oberin World") == "live world\n");
    REQUIRE(rp_RunServerStartupMigration() == 1);
    REQUIRE(ReadFile(serverRoot / relativePath) == payload);
    REQUIRE(ReadFile(seedRoot / relativePath) == payload);
}
#endif

TEST_CASE("Redirected reads do not fall back to seed or legacy files once strict semantics are active", "[oberin][runtime_paths][unit]")
{
    ScopedTempDir temp("no_read_fallback");
    const fs::path legacyRoot = temp.path() / "cwd";
    const fs::path seedRoot = temp.path() / "seed_root";
    const fs::path serverRoot = temp.path() / "server_root";
    const fs::path clientRoot = temp.path() / "client_root";
    fs::create_directories(legacyRoot);
    fs::create_directories(seedRoot);
    fs::create_directories(serverRoot);
    fs::create_directories(clientRoot);

    {
        std::ofstream output(seedRoot / "Server Settings", std::ios::binary);
        REQUIRE(output.is_open());
        output << "AllowGuests=1\n";
    }

    ScopedWorkingDirectory cwd(legacyRoot);
    ScopedEnvVar role("OBERIN_RUNTIME_FORCE_ROLE", "server");
    ScopedEnvVar server("OBERIN_RUNTIME_SERVER_ROOT", serverRoot.string());
    ScopedEnvVar client("OBERIN_RUNTIME_CLIENT_ROOT", clientRoot.string());
    ScopedEnvVar seed("OBERIN_RUNTIME_SERVER_SEED_ROOT", seedRoot.string());

    char resolved[4096] = {0};
    RuntimePathResolutionInfo info{};
    REQUIRE(rp_ResolvePathForOpen("Server Settings", "r", resolved, sizeof(resolved), &info) == 1);
    REQUIRE(info.redirected == 1);
    REQUIRE(info.legacyFallback == 0);
    REQUIRE(fs::path(resolved) == serverRoot / "Server Settings");

    errno = 0;
    FILE* file = rp_FOpen("Server Settings", "r", "test_no_read_fallback");
    REQUIRE(file == nullptr);
    REQUIRE(errno == ENOENT);
}

TEST_CASE("Classic colon paths resolve through redirect rules", "[oberin][runtime_paths][unit]")
{
    ScopedTempDir temp("colon_path");
    const fs::path legacyRoot = temp.path() / "legacy";
    const fs::path serverRoot = temp.path() / "server_root";
    const fs::path clientRoot = temp.path() / "client_root";
    fs::create_directories(legacyRoot);
    fs::create_directories(serverRoot);
    fs::create_directories(clientRoot);

    ScopedWorkingDirectory cwd(legacyRoot);
    ScopedEnvVar role("OBERIN_RUNTIME_FORCE_ROLE", "server");
    ScopedEnvVar server("OBERIN_RUNTIME_SERVER_ROOT", serverRoot.string());
    ScopedEnvVar client("OBERIN_RUNTIME_CLIENT_ROOT", clientRoot.string());

    char resolved[4096] = {0};
    RuntimePathResolutionInfo info{};
    REQUIRE(rp_ResolvePathForOpen(":Oberin Logs:Oberin Error Log", "a", resolved, sizeof(resolved), &info) == 1);
    REQUIRE(info.redirected == 1);
    REQUIRE(std::string(resolved).find("Oberin Logs/Oberin Error Log") != std::string::npos);
}

TEST_CASE("Server CC status redirects and remove works on redirected target", "[oberin][runtime_paths][unit]")
{
    ScopedTempDir temp("server_cc_status");
    const fs::path legacyRoot = temp.path() / "legacy";
    const fs::path serverRoot = temp.path() / "server_root";
    const fs::path clientRoot = temp.path() / "client_root";
    fs::create_directories(legacyRoot);
    fs::create_directories(serverRoot);
    fs::create_directories(clientRoot);

    ScopedWorkingDirectory cwd(legacyRoot);
    ScopedEnvVar role("OBERIN_RUNTIME_FORCE_ROLE", "server");
    ScopedEnvVar server("OBERIN_RUNTIME_SERVER_ROOT", serverRoot.string());
    ScopedEnvVar client("OBERIN_RUNTIME_CLIENT_ROOT", clientRoot.string());

    FILE* file = rp_FOpen("CC Status", "a", "test_server_cc_status");
    REQUIRE(file != nullptr);
    std::fputs("online\n", file);
    std::fclose(file);

    const fs::path redirected = serverRoot / "CC Status";
    REQUIRE(fs::exists(redirected));
    REQUIRE(rp_Remove("CC Status", "test_server_cc_status_remove") == 0);
    REQUIRE_FALSE(fs::exists(redirected));
}

TEST_CASE("Server account renames stay inside redirected writable root", "[oberin][runtime_paths][unit]")
{
    ScopedTempDir temp("rename");
    const fs::path legacyRoot = temp.path() / "legacy";
    const fs::path serverRoot = temp.path() / "server_root";
    const fs::path clientRoot = temp.path() / "client_root";
    fs::create_directories(legacyRoot);
    fs::create_directories(serverRoot / "Accounts");
    fs::create_directories(clientRoot);

    const fs::path oldAccount = serverRoot / "Accounts" / "oldname";
    {
        std::ofstream output(oldAccount, std::ios::binary);
        REQUIRE(output.is_open());
        output << "account-data\n";
    }

    ScopedWorkingDirectory cwd(legacyRoot);
    ScopedEnvVar role("OBERIN_RUNTIME_FORCE_ROLE", "server");
    ScopedEnvVar server("OBERIN_RUNTIME_SERVER_ROOT", serverRoot.string());
    ScopedEnvVar client("OBERIN_RUNTIME_CLIENT_ROOT", clientRoot.string());

    REQUIRE(rp_Rename("Accounts/oldname", "Accounts/newname", "test_account_rename") == 0);
    REQUIRE_FALSE(fs::exists(oldAccount));
    REQUIRE(fs::exists(serverRoot / "Accounts" / "newname"));
}

TEST_CASE("Redirected remove does not fall back to legacy files", "[oberin][runtime_paths][unit]")
{
    ScopedTempDir temp("remove_no_fallback");
    const fs::path legacyRoot = temp.path() / "legacy";
    const fs::path serverRoot = temp.path() / "server_root";
    const fs::path clientRoot = temp.path() / "client_root";
    fs::create_directories(legacyRoot);
    fs::create_directories(serverRoot);
    fs::create_directories(clientRoot);

    const fs::path legacyAccount = legacyRoot / "Accounts" / "oldname";
    fs::create_directories(legacyAccount.parent_path());
    {
        std::ofstream output(legacyAccount, std::ios::binary);
        REQUIRE(output.is_open());
        output << "legacy-account\n";
    }

    ScopedWorkingDirectory cwd(legacyRoot);
    ScopedEnvVar role("OBERIN_RUNTIME_FORCE_ROLE", "server");
    ScopedEnvVar server("OBERIN_RUNTIME_SERVER_ROOT", serverRoot.string());
    ScopedEnvVar client("OBERIN_RUNTIME_CLIENT_ROOT", clientRoot.string());

    errno = 0;
    REQUIRE(rp_Remove("Accounts/oldname", "test_remove_no_fallback") == -1);
    REQUIRE(errno == ENOENT);
    REQUIRE(fs::exists(legacyAccount));
}

TEST_CASE("Redirected rename does not fall back to legacy files", "[oberin][runtime_paths][unit]")
{
    ScopedTempDir temp("rename_no_fallback");
    const fs::path legacyRoot = temp.path() / "legacy";
    const fs::path serverRoot = temp.path() / "server_root";
    const fs::path clientRoot = temp.path() / "client_root";
    fs::create_directories(legacyRoot);
    fs::create_directories(serverRoot);
    fs::create_directories(clientRoot);

    const fs::path legacyAccount = legacyRoot / "Accounts" / "oldname";
    fs::create_directories(legacyAccount.parent_path());
    {
        std::ofstream output(legacyAccount, std::ios::binary);
        REQUIRE(output.is_open());
        output << "legacy-account\n";
    }

    ScopedWorkingDirectory cwd(legacyRoot);
    ScopedEnvVar role("OBERIN_RUNTIME_FORCE_ROLE", "server");
    ScopedEnvVar server("OBERIN_RUNTIME_SERVER_ROOT", serverRoot.string());
    ScopedEnvVar client("OBERIN_RUNTIME_CLIENT_ROOT", clientRoot.string());

    errno = 0;
    REQUIRE(rp_Rename("Accounts/oldname", "Accounts/newname", "test_rename_no_fallback") == -1);
    REQUIRE(errno == ENOENT);
    REQUIRE(fs::exists(legacyAccount));
    REQUIRE_FALSE(fs::exists(serverRoot / "Accounts" / "newname"));
}

TEST_CASE("Chat logs flush to portable client filenames without losing pending lines", "[oberin][runtime_paths][unit][text_log]")
{
    ScopedTempDir temp("chat_log");
    ScopedWorkingDirectory cwd(temp.path());
    const auto clientRoot = temp.path() / "client data";
    ScopedEnvVar role("OBERIN_RUNTIME_FORCE_ROLE", "client");
    ScopedEnvVar client("OBERIN_RUNTIME_CLIENT_ROOT", clientRoot.string());
    std::tm date{};
    date.tm_year = 126;
    date.tm_mon = 11;
    date.tm_mday = 12;
    date.tm_hour = 12;
    date.tm_isdst = -1;
    const time_t timestamp = std::mktime(&date);
    const auto path = clientRoot / "Oberin Logs" / "Log 2026-12-12";
    TextLogBuffer log{};
    const std::string newline = kTextWriteNewline;

    SECTION("logging disabled and early quit")
    {
        REQUIRE(tl_Flush(&log, 1, timestamp));
        REQUIRE_FALSE(fs::exists(path));
        REQUIRE(tl_Append(&log, "Hello", 2, timestamp));
        REQUIRE_FALSE(fs::exists(path));
        REQUIRE(tl_Flush(&log, 3, timestamp));
        REQUIRE(tl_Flush(&log, 4, timestamp));
        REQUIRE(ReadFile(path) == "Hello" + newline);
    }

    SECTION("reserve a newline and terminator before accepting another message")
    {
        const std::string line(99, 'x');
        std::string expected;
        for (int i = 0; i < 10; ++i)
        {
            REQUIRE(tl_Append(&log, line.c_str(), i, timestamp));
            expected += line + newline;
        }
        REQUIRE(fs::exists(path));
        REQUIRE(tl_Flush(&log, 12, timestamp));
        REQUIRE(ReadFile(path) == expected);
    }

    SECTION("temporary failure to open the destination")
    {
        fs::create_directories(path);
        REQUIRE(tl_Append(&log, "Pending", 1, timestamp));
        REQUIRE_FALSE(tl_Flush(&log, 2, timestamp));
        REQUIRE(fs::remove(path));
        REQUIRE(tl_Flush(&log, 3, timestamp));
        REQUIRE(ReadFile(path) == "Pending" + newline);
    }

    SECTION("periodic writes follow elapsed ticks across wraparound")
    {
        log.lastFlush = UINT32_MAX - 100;
        REQUIRE(tl_Append(&log, "First", 5, timestamp));
        REQUIRE_FALSE(fs::exists(path));
        REQUIRE(tl_Append(&log, "Second", 90 * 60, timestamp));
        REQUIRE(ReadFile(path) == "First" + newline + "Second" + newline);
    }
    REQUIRE_FALSE(fs::exists(temp.path() / "Oberin Logs"));
}

TEST_CASE("Preferences round-trip across simulated restart uses redirected client root", "[oberin][runtime_paths][unit]")
{
    ScopedTempDir temp("prefs_roundtrip");
    const fs::path legacyRoot = temp.path() / "legacy";
    const fs::path serverRoot = temp.path() / "server_root";
    const fs::path clientRoot = temp.path() / "client_root";
    fs::create_directories(legacyRoot);
    fs::create_directories(serverRoot);
    fs::create_directories(clientRoot);

    ScopedWorkingDirectory cwd(legacyRoot);

    {
        ScopedEnvVar role("OBERIN_RUNTIME_FORCE_ROLE", "client");
        ScopedEnvVar server("OBERIN_RUNTIME_SERVER_ROOT", serverRoot.string());
        ScopedEnvVar client("OBERIN_RUNTIME_CLIENT_ROOT", clientRoot.string());

        char resolved[4096] = {0};
        RuntimePathResolutionInfo info{};
        REQUIRE(rp_ResolvePathForOpen("Healthbar Settings.txt", "w", resolved, sizeof(resolved), &info) == 1);
        REQUIRE(info.redirected == 1);
        REQUIRE(info.legacyFallback == 0);

        FILE* writeHandle = rp_FOpen("Healthbar Settings.txt", "w", "test_prefs_roundtrip_write");
        REQUIRE(writeHandle != nullptr);
        std::fputs("size=32\n", writeHandle);
        std::fclose(writeHandle);
    }

    {
        ScopedEnvVar role("OBERIN_RUNTIME_FORCE_ROLE", "client");
        ScopedEnvVar server("OBERIN_RUNTIME_SERVER_ROOT", serverRoot.string());
        ScopedEnvVar client("OBERIN_RUNTIME_CLIENT_ROOT", clientRoot.string());

        FILE* readHandle = rp_FOpen("Healthbar Settings.txt", "r", "test_prefs_roundtrip_read");
        REQUIRE(readHandle != nullptr);
        char line[128] = {0};
        REQUIRE(std::fgets(line, sizeof(line), readHandle) != nullptr);
        std::fclose(readHandle);
        REQUIRE(std::string(line) == "size=32\n");
    }

    REQUIRE(ReadFile(clientRoot / "Healthbar Settings.txt") == std::string("size=32") + kTextWriteNewline);
}

TEST_CASE("First-run client preference migration seeds redirected file from legacy content", "[oberin][runtime_paths][unit]")
{
    ScopedTempDir temp("prefs_seed");
    const fs::path legacyRoot = temp.path() / "legacy";
    const fs::path serverRoot = temp.path() / "server_root";
    const fs::path clientRoot = temp.path() / "client_root";
    fs::create_directories(legacyRoot);
    fs::create_directories(serverRoot);
    fs::create_directories(clientRoot);

    const fs::path legacyPrefs = legacyRoot / "Healthbar Settings.txt";
    {
        std::ofstream output(legacyPrefs, std::ios::binary);
        REQUIRE(output.is_open());
        output << "legacy=1\n";
    }

    ScopedWorkingDirectory cwd(legacyRoot);
    ScopedEnvVar role("OBERIN_RUNTIME_FORCE_ROLE", "client");
    ScopedEnvVar server("OBERIN_RUNTIME_SERVER_ROOT", serverRoot.string());
    ScopedEnvVar client("OBERIN_RUNTIME_CLIENT_ROOT", clientRoot.string());

    FILE* appendHandle = rp_FOpen("Healthbar Settings.txt", "a", "test_prefs_seed");
    REQUIRE(appendHandle != nullptr);
    std::fputs("new=2\n", appendHandle);
    std::fclose(appendHandle);

    const fs::path redirectedPrefs = clientRoot / "Healthbar Settings.txt";
    REQUIRE(fs::exists(redirectedPrefs));
    REQUIRE(ReadFile(redirectedPrefs) == std::string("legacy=1\nnew=2") + kTextWriteNewline);
    REQUIRE(ReadFile(legacyPrefs) == "legacy=1\n");
}

TEST_CASE("First-run server settings migration seeds redirected file on write-update open", "[oberin][runtime_paths][unit]")
{
    ScopedTempDir temp("server_settings_seed");
    const fs::path legacyRoot = temp.path() / "legacy";
    const fs::path serverRoot = temp.path() / "server_root";
    const fs::path clientRoot = temp.path() / "client_root";
    fs::create_directories(legacyRoot);
    fs::create_directories(serverRoot);
    fs::create_directories(clientRoot);

    const fs::path legacySettings = legacyRoot / "Server Settings";
    {
        std::ofstream output(legacySettings, std::ios::binary);
        REQUIRE(output.is_open());
        output << "AllowGuests=1\n";
    }

    ScopedWorkingDirectory cwd(legacyRoot);
    ScopedEnvVar role("OBERIN_RUNTIME_FORCE_ROLE", "server");
    ScopedEnvVar server("OBERIN_RUNTIME_SERVER_ROOT", serverRoot.string());
    ScopedEnvVar client("OBERIN_RUNTIME_CLIENT_ROOT", clientRoot.string());

    FILE* updateHandle = rp_FOpen("Server Settings", "r+", "test_server_settings_seed");
    REQUIRE(updateHandle != nullptr);

    char line[128] = {0};
    REQUIRE(std::fgets(line, sizeof(line), updateHandle) != nullptr);
    REQUIRE(std::string(line) == "AllowGuests=1\n");

    std::fseek(updateHandle, 0, SEEK_END);
    std::fputs("MaxPlayers=50\n", updateHandle);
    std::fclose(updateHandle);

    const fs::path redirectedSettings = serverRoot / "Server Settings";
    REQUIRE(fs::exists(redirectedSettings));
    REQUIRE(ReadFile(redirectedSettings) == std::string("AllowGuests=1\nMaxPlayers=50") + kTextWriteNewline);
    REQUIRE(ReadFile(legacySettings) == "AllowGuests=1\n");
}


#if defined(__APPLE__)
TEST_CASE("App bundle runtime flag honors explicit override", "[oberin][runtime_paths][unit]")
{
    {
        ScopedEnvVar forceBundle("OBERIN_RUNTIME_FORCE_APP_BUNDLE_MODE", "1");
        REQUIRE(rp_IsRunningFromAppBundle() == 1);
    }

    {
        ScopedEnvVar forceNonBundle("OBERIN_RUNTIME_FORCE_APP_BUNDLE_MODE", "0");
        REQUIRE(rp_IsRunningFromAppBundle() == 0);
    }
}

TEST_CASE("Bundle write guard blocks writes under .app Contents by default", "[oberin][runtime_paths][unit]")
{
    ScopedEnvVar forcedBundleMode("OBERIN_RUNTIME_FORCE_APP_BUNDLE_MODE", "1");
    ScopedEnvVar allowOverride("OBERIN_ALLOW_BUNDLE_WRITES");

    const char* blockedPath = "/tmp/Oberin Guard Test.app/Contents/Resources/write_guard_probe.txt";
    errno = 0;
    FILE* blocked = rp_FOpen(blockedPath, "w", "test_bundle_guard");
    REQUIRE(blocked == nullptr);
    REQUIRE(errno == EACCES);
}
#endif
