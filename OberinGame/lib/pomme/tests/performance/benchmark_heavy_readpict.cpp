#include "test_helpers.h"
#include "test_timing.h"
#include "PommeGraphics.h"
#include "Pomme.h"
#include "PommeInit.h"
#include "PommeFiles.h"
#include <chrono>
#include <fstream>
#include <vector>

using namespace Pomme::Graphics;

TEST_CASE("Simple timing test", "[performance][simple][readpict][.disabled]") {
    START_TIMER("Simple timing test");
    TIMED_SECTION("Simple timing test", "Basic performance timing without file generation") {
        // Skip complex file generation and just test basic operations
        INFO("=== SIMPLE TIMING TEST ===");
        INFO("Testing basic operations without PICT file generation");
        
        auto start = std::chrono::high_resolution_clock::now();
        
        // Simple operations to test timing
        std::vector<int> testData;
        for (int i = 0; i < 100000; i++) {
            testData.push_back(i * 2);
        }
        
        auto end = std::chrono::high_resolution_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
        
        INFO("Simple operation time: " << duration.count() << "ms");
        INFO("Operations: " << testData.size());
        
        REQUIRE(testData.size() == 100000);
        SUCCEED();
    }
}
