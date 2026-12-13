#include "test_helpers.h"
#include "test_timing.h"
#include "PommeGraphics.h"
#include "Pomme.h"
#include "PommeFiles.h"
#include "PommeInit.h"
#include <fstream>

using namespace Pomme::Graphics;
using namespace PommeTest;

static bool LoadRGBA(const std::string& path, std::vector<uint8_t>& out) {
    std::ifstream f(path, std::ios::binary);
    if (!f.is_open()) return false;
    out.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    return true;
}

TEST_CASE("Client images (>5000) pixel-perfect validation", "[regression][client]") {
    START_TIMER("Client images (>5000) pixel-perfect validation");
    // Initialize Pomme for file system
    EnsurePommeInit();
    
    struct Case { int id; const char* rgba; };
    // All 70 successfully parseable client .pxt files (97.2% coverage)
    // 2 images excluded: 5130, 5131 (illegal frame rect)
    const Case cases[] = {
        {5128, "reference_outputs/client_images/pict_5128.rgba"},
        {5129, "reference_outputs/client_images/pict_5129.rgba"},
        {5144, "reference_outputs/client_images/pict_5144.rgba"},
        {5145, "reference_outputs/client_images/pict_5145.rgba"},
        {5148, "reference_outputs/client_images/pict_5148.rgba"},
        {5149, "reference_outputs/client_images/pict_5149.rgba"},
        {5150, "reference_outputs/client_images/pict_5150.rgba"},
        {5151, "reference_outputs/client_images/pict_5151.rgba"},
        {5152, "reference_outputs/client_images/pict_5152.rgba"},
        {5153, "reference_outputs/client_images/pict_5153.rgba"},
        {5173, "reference_outputs/client_images/pict_5173.rgba"},
        {5174, "reference_outputs/client_images/pict_5174.rgba"},
        {5180, "reference_outputs/client_images/pict_5180.rgba"},
        {5181, "reference_outputs/client_images/pict_5181.rgba"},
        {5182, "reference_outputs/client_images/pict_5182.rgba"},
        {5184, "reference_outputs/client_images/pict_5184.rgba"},
        {5185, "reference_outputs/client_images/pict_5185.rgba"},
        {5217, "reference_outputs/client_images/pict_5217.rgba"},
        {5218, "reference_outputs/client_images/pict_5218.rgba"},
        {5219, "reference_outputs/client_images/pict_5219.rgba"},
        {5221, "reference_outputs/client_images/pict_5221.rgba"},
        {5222, "reference_outputs/client_images/pict_5222.rgba"},
        {5224, "reference_outputs/client_images/pict_5224.rgba"},
        {5225, "reference_outputs/client_images/pict_5225.rgba"},
        {5226, "reference_outputs/client_images/pict_5226.rgba"},
        {5227, "reference_outputs/client_images/pict_5227.rgba"},
        {5228, "reference_outputs/client_images/pict_5228.rgba"},
        {5231, "reference_outputs/client_images/pict_5231.rgba"},
        {5232, "reference_outputs/client_images/pict_5232.rgba"},
        {5233, "reference_outputs/client_images/pict_5233.rgba"},
        {5234, "reference_outputs/client_images/pict_5234.rgba"},
        {5235, "reference_outputs/client_images/pict_5235.rgba"},
        {5236, "reference_outputs/client_images/pict_5236.rgba"},
        {5237, "reference_outputs/client_images/pict_5237.rgba"},
        {5238, "reference_outputs/client_images/pict_5238.rgba"},
        {5239, "reference_outputs/client_images/pict_5239.rgba"},
        {5300, "reference_outputs/client_images/pict_5300.rgba"},
        {5301, "reference_outputs/client_images/pict_5301.rgba"},
        {5500, "reference_outputs/client_images/pict_5500.rgba"},
        {5501, "reference_outputs/client_images/pict_5501.rgba"},
        {5550, "reference_outputs/client_images/pict_5550.rgba"},
        {5551, "reference_outputs/client_images/pict_5551.rgba"},
        {5552, "reference_outputs/client_images/pict_5552.rgba"},
        {5553, "reference_outputs/client_images/pict_5553.rgba"},
        {7080, "reference_outputs/client_images/pict_7080.rgba"},
        {7081, "reference_outputs/client_images/pict_7081.rgba"},
        {7090, "reference_outputs/client_images/pict_7090.rgba"},
        {7091, "reference_outputs/client_images/pict_7091.rgba"},
        {8080, "reference_outputs/client_images/pict_8080.rgba"},
        {8081, "reference_outputs/client_images/pict_8081.rgba"},
        {8082, "reference_outputs/client_images/pict_8082.rgba"},
        {8083, "reference_outputs/client_images/pict_8083.rgba"},
        {8084, "reference_outputs/client_images/pict_8084.rgba"},
        {8085, "reference_outputs/client_images/pict_8085.rgba"},
        {8086, "reference_outputs/client_images/pict_8086.rgba"},
        {8087, "reference_outputs/client_images/pict_8087.rgba"},
        {8088, "reference_outputs/client_images/pict_8088.rgba"},
        {8089, "reference_outputs/client_images/pict_8089.rgba"},
        {8090, "reference_outputs/client_images/pict_8090.rgba"},
        {8091, "reference_outputs/client_images/pict_8091.rgba"},
        {8092, "reference_outputs/client_images/pict_8092.rgba"},
        {8093, "reference_outputs/client_images/pict_8093.rgba"},
        {8094, "reference_outputs/client_images/pict_8094.rgba"},
        {8095, "reference_outputs/client_images/pict_8095.rgba"},
        {8096, "reference_outputs/client_images/pict_8096.rgba"},
        {8097, "reference_outputs/client_images/pict_8097.rgba"},
        {8098, "reference_outputs/client_images/pict_8098.rgba"},
        {8099, "reference_outputs/client_images/pict_8099.rgba"},
        {8100, "reference_outputs/client_images/pict_8100.rgba"},
        {8101, "reference_outputs/client_images/pict_8101.rgba"},
    };
    
    INFO("Testing " << sizeof(cases)/sizeof(Case) << " client images for pixel-perfect accuracy");
    
    int testedCount = 0;
    
    for (const auto& c : cases) {
        INFO("Testing client image " << c.id << ".pxt");
        
        const std::string pictPath = GetTestDataPath("client_images/" + std::to_string(c.id) + ".pxt");
        const std::string rgbaPath = GetTestDataPath(c.rgba);
        
        // Fail if source or reference is missing - all expected files should exist
        REQUIRE(FileExists(pictPath));
        REQUIRE(FileExists(rgbaPath));
        
        testedCount++;
        
        // Load PICT from individual file
        // skip512=false (raw PICT data, no 512-byte header)
        // deobfuscate=true (all client .pxt files use inverted canvas rect obfuscation)
        std::ifstream pictFile(pictPath, std::ios::binary);
        REQUIRE(pictFile.is_open());
        
        ARGBPixmap pm = ReadPICT(pictFile, false, false, true); // skip512=false, strictMode=false, deobfuscate=true
        const size_t nbytes = pm.data.size();
        
        // Load reference
        std::vector<uint8_t> expected;
        REQUIRE(LoadRGBA(rgbaPath, expected));
        REQUIRE(expected.size() == nbytes);
        
        // Byte-by-byte comparison
        for (size_t i = 0; i < nbytes; i++) {
            if (pm.data[i] != expected[i]) {
                SaveMismatchPNG(pm, expected, "client_images", c.id);  // Save actual + expected PNGs
                FAIL("Mismatch for id=" << c.id << " at byte " << i << 
                     " got=" << (int)pm.data[i] << " exp=" << (int)expected[i]);
            }
        }
    }
    
    INFO("Client image validation complete: " << testedCount << " images validated");
    REQUIRE(testedCount == sizeof(cases)/sizeof(Case)); // All expected images must be tested
}
