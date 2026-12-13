#include "test_helpers.h"
#include "test_timing.h"
#include "PommeGraphics.h"
#include <fstream>

using namespace Pomme::Graphics;
using namespace PommeTest;

TEST_CASE("PICT end-to-end load if fixture present", "[integration][pict]") {
    START_TIMER("PICT end-to-end load if fixture present");
    const std::string path = GetTestDataPath("formats/misc/pict_2305x593_a.pict");
    REQUIRE(FileExists(path));

    std::ifstream f(path, std::ios::binary);
    REQUIRE(f.is_open());

    ARGBPixmap pm = ReadPICT(f);
    REQUIRE(pm.width > 0);
    REQUIRE(pm.height > 0);
    REQUIRE(pm.data.size() == static_cast<size_t>(pm.width * pm.height * 4));
    
    // Pixel-perfect validation (not just dimension check)
    ValidateReference(pm, "pict_2305x593_a", "PICT_to_ARGB");
}
