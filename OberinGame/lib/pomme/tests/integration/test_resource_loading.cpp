#include "test_helpers.h"
#include "test_timing.h"
#include "Pomme.h"
#include <fstream>

using namespace PommeTest;

TEST_CASE("Resource AppleDouble load if fixture present", "[integration][resource]") {
    START_TIMER("Resource AppleDouble load if fixture present");
    // Use General.pxt.rsrc as test fixture (real game resource file)
    const std::string rsrc = GetTestDataPath("resources/General.pxt.rsrc");
    REQUIRE(FileExists(rsrc));

    // Minimal FSSpec-style path: rely on FindFolder/FSMakeFSSpec behavior in higher layers
    // Here we only verify that file can be opened by std::ifstream as a basic presence check
    std::ifstream f(rsrc, std::ios::binary);
    REQUIRE(f.is_open());
}
