#include "test_helpers.h"
#include "test_timing.h"
#include "PommeGraphics.h"
#include <fstream>
#include <stdexcept>

using namespace Pomme::Graphics;
using namespace PommeTest;

static bool LoadRGBA(const std::string& path, std::vector<uint8_t>& out) {
    std::ifstream f(path, std::ios::binary);
    if (!f.is_open()) return false;
    out.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    return true;
}

TEST_CASE("Pixel-perfect regression for provided fixtures", "[regression][pict]") {
    START_TIMER("Pixel-perfect regression for provided fixtures");
    struct Case { const char* pict; const char* rgba; };
    // Add pairs under tests/test_data when fixtures are available
    const Case cases[] = {
        {"formats/misc/pict_2305x593_a.pict", "reference_outputs/pict_2305x593_a.rgba"},
        {"formats/misc/pict_2305x593_b.pict", "reference_outputs/pict_2305x593_b.rgba"},
        {"formats/misc/pict_1500x792_5148.pict", "reference_outputs/pict_1500x792_5148.rgba"},
        {"formats/misc/pict_1500x792_5149.pict", "reference_outputs/pict_1500x792_5149.rgba"},
    };

    for (const auto& c : cases) {
        const std::string pictPath = GetTestDataPath(c.pict);
        const std::string rgbaPath = GetTestDataPath(c.rgba);

        REQUIRE(FileExists(pictPath));
        REQUIRE(FileExists(rgbaPath));

        std::ifstream f(pictPath, std::ios::binary);
        REQUIRE(f.is_open());
        ARGBPixmap pm = ReadPICT(f);
        REQUIRE(pm.data.size() > 0);

        std::vector<uint8_t> expected;
        REQUIRE(LoadRGBA(rgbaPath, expected));
        REQUIRE(expected.size() == pm.data.size());

        for (size_t i = 0; i < expected.size(); i++) {
            if (pm.data[i] != expected[i]) {
                SaveMismatchPNG(pm, expected, "pixel_perfect", static_cast<int>(i / 4));  // Save actual + expected PNGs
                FAIL("Pixel mismatch at byte " << i << " got=" << (int)pm.data[i] << " exp=" << (int)expected[i]);
            }
        }
    }
}

TEST_CASE("Missing pixel references fail without creating baselines", "[unit][regression][references]") {
    const std::string name = "missing_reference_contract";
    const std::string rawPath = GetTestDataPath("reference_outputs/" + name + ".rgba");
    const std::string pngPath = GetTestDataPath("reference_outputs_png/" + name + ".png");
    REQUIRE_FALSE(FileExists(rawPath));
    REQUIRE_FALSE(FileExists(pngPath));
    ARGBPixmap pixels(2, 2);
    REQUIRE_THROWS_AS(ValidateReference(pixels, name, "MissingReference"), std::runtime_error);
    REQUIRE_FALSE(FileExists(rawPath));
    REQUIRE_FALSE(FileExists(pngPath));
}
