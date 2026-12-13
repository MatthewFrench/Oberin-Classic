#include "test_helpers.h"
#include "test_timing.h"
#include "PommeGraphics.h"
#include <fstream>

using namespace Pomme::Graphics;
using namespace PommeTest;

// Planar-format test using a generated true planar (packType=4) PICT v2 file
TEST_CASE("24-bit planar PICT (packType=4) decodes correctly", "[unit][pict][planar]")
{
    START_TIMER("24-bit planar PICT (packType=4) decodes correctly");
    const std::string path = GetTemporaryTestDataPath("planar_format_test_16x12.pict");

    // Generate a minimal true planar PICT (16x12 with R/G gradients)
    REQUIRE(GenerateMinimalPlanarPICT(path, 16, 12));
    REQUIRE(FileExists(path));

    // Inspect header to ensure we actually wrote planar pixmap fields
    PICTPixmapInfo info{};
    REQUIRE(InspectPlanarPICTHeader(path, info));
    REQUIRE(info.packType == 4);            // planar
    REQUIRE(info.pixelSize == 24);          // 24-bit (no alpha)
    REQUIRE(info.componentCount == 3);      // R,G,B
    REQUIRE(info.componentSize == 8);       // 8 bits per component

    // Decode via Pomme and validate dimensions/memory (must succeed)
    std::ifstream f(path, std::ios::binary);
    REQUIRE(f.is_open());
    ARGBPixmap pm = ReadPICT(f, false);  // Don't skip 512 bytes - our test data starts immediately
    REQUIRE(ValidatePixmapDimensions(pm, 16, 12));
    REQUIRE(ValidatePixmapMemory(pm));
    
    // Clean up temporary file
    std::remove(path.c_str());
}
