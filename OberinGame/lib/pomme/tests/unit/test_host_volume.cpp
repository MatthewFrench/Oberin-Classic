#include <catch2/catch_test_macros.hpp>
#include "Pomme.h"
#include "Files/HostVolume.h"
#include "PommeEnums.h"

#include <filesystem>
#include <fstream>
#if defined(_WIN32)
#include <chrono>

TEST_CASE("FSSpec opens Windows world paths with either separator", "[unit][file][paths]")
{
    namespace stdfs = std::filesystem;
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto root = stdfs::temp_directory_path() / ("pomme-world-" + std::to_string(stamp));
    REQUIRE(stdfs::create_directory(root));
    struct Cleanup
    {
        stdfs::path path;
        ~Cleanup()
        {
            std::error_code ignored;
            stdfs::remove_all(path, ignored);
        }
    } cleanup{root};
    const auto world = root / "Oberin World";
    std::ofstream(world, std::ios::binary) << "test world";
    Pomme::Files::HostVolume volume(0);
    for (const auto& name : {world.u8string(), world.generic_u8string()})
    {
        FSSpec spec{};
        REQUIRE(volume.FSMakeFSSpec(0, name, &spec) == noErr);
        std::unique_ptr<Pomme::Files::ForkHandle> handle;
        REQUIRE(volume.OpenFork(&spec, Pomme::Files::DataFork, fsRdPerm, handle) == noErr);
        std::string contents;
        std::getline(handle->GetStream(), contents);
        CHECK(contents == "test world");
    }
    FSSpec relative{};
    REQUIRE(volume.FSMakeFSSpec(volume.GetDirectoryID(root), u8":Oberin World", &relative) == noErr);
}
#else
#include <cstdlib>
#include <unistd.h>

TEST_CASE("FSSpec reports inaccessible paths without throwing", "[unit][file][permissions]")
{
    if (geteuid() == 0)
        SKIP("Root bypasses the directory permissions used by this test");

    namespace stdfs = std::filesystem;
    auto pattern = (stdfs::temp_directory_path() / "pomme-prefs-XXXXXX").string();
    char* created = mkdtemp(pattern.data());
    REQUIRE(created != nullptr);
    const stdfs::path root(created);
    struct Cleanup
    {
        stdfs::path path;
        ~Cleanup()
        {
            std::error_code ignored;
            stdfs::permissions(path, stdfs::perms::owner_all, ignored);
            stdfs::remove_all(path, ignored);
        }
    } cleanup{root};
    std::ofstream(root / "prefs") << "existing preferences";

    Pomme::Files::HostVolume volume(0);
    const long directory = volume.GetDirectoryID(root.string());
    stdfs::permissions(root, stdfs::perms::none);
    FSSpec spec{};
    OSErr result = noErr;
    REQUIRE_NOTHROW(result = volume.FSMakeFSSpec(directory, u8"prefs", &spec));
    REQUIRE(result == permErr);
    stdfs::permissions(root, stdfs::perms::owner_all);
    REQUIRE(volume.FSMakeFSSpec(directory, u8"prefs", &spec) == noErr);
}
#endif
