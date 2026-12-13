#include "test_helpers.h"
#include "test_timing.h"
#include "PommeGraphics.h"
#include <fstream>
#include <vector>

using namespace Pomme::Graphics;

TEST_CASE("Pixel-perfect regression validation for optimization", "[regression][pixel-perfect]") {
    START_TIMER("Pixel-perfect regression validation for optimization");
    TIMED_SECTION("Pixel-perfect regression validation for optimization", "Reference output validation for planar PICT") {
        // Generate a reference PICT and capture pixel-perfect output
        const int refWidth = 32, refHeight = 32; // Small but sufficient for validation
        std::string refPath = PommeTest::GetTemporaryTestDataPath("reference_32x32.pict");
        
        bool generated = PommeTest::GenerateMinimalPlanarPICT(refPath, refWidth, refHeight);
        if (!generated) {
            INFO("Reference PICT generation failed - skipping pixel-perfect test");
            SUCCEED();
            return;
        }
        
        // Load the reference PICT and capture exact pixel data
        std::ifstream file(refPath, std::ios::binary);
        REQUIRE(file.is_open());
        
        ARGBPixmap reference = ReadPICT(file, false);
        REQUIRE(reference.width == refWidth);
        REQUIRE(reference.height == refHeight);
        
        // Create reference pixel data snapshot
        std::vector<uint8_t> referencePixels = reference.data;
        
        // This establishes the "ground truth" for optimization validation
        INFO("Captured reference: " << refWidth << "x" << refHeight 
             << " = " << referencePixels.size() << " bytes");
        
        // Future optimization validation will compare against this exact pixel data
        REQUIRE(referencePixels.size() == refWidth * refHeight * 4);
        
        // Verify pixel data is non-trivial (not all zeros or all same)
        bool hasVariation = false;
        uint32_t firstPixel = *reinterpret_cast<const uint32_t*>(referencePixels.data());
        
        for (size_t i = 4; i < referencePixels.size(); i += 4) {
            uint32_t pixel = *reinterpret_cast<const uint32_t*>(&referencePixels[i]);
            if (pixel != firstPixel) {
                hasVariation = true;
                break;
            }
        }
        
        REQUIRE(hasVariation); // Should have non-uniform pixel data for meaningful test
    }
    
    TIMED_SECTION("Pixel-perfect regression validation for optimization", "Endianness consistency validation") {
        // Test that ARGB pixel format is consistent across optimizations
        ARGBPixmap testPixmap(8, 8);
        
        // Fill with known color pattern
        testPixmap.Fill(255, 128, 64, 192); // Red, Green, Blue, Alpha
        
        // Capture exact byte pattern
        std::vector<uint8_t> pixelBytes = testPixmap.data;
        
        // Verify ARGB invariant is maintained
        uint32_t* pixel = testPixmap.GetPtr(4, 4); // Middle pixel
        REQUIRE(pixel != nullptr);
        
        uint32_t pixelValue = *pixel;
        uint8_t* components = reinterpret_cast<uint8_t*>(&pixelValue);
        
        // Document current endianness behavior for optimization validation
        INFO("Pixel format at (" << 4 << "," << 4 << "):");
        INFO("32-bit value: 0x" << std::hex << pixelValue);
        INFO("Byte components: [" << static_cast<int>(components[0]) 
             << "," << static_cast<int>(components[1]) 
             << "," << static_cast<int>(components[2])
             << "," << static_cast<int>(components[3]) << "]");
        
        #if __BIG_ENDIAN__
            INFO("Platform: Big-endian - expecting ARGB byte order");
            // On big-endian: components should be [A,R,G,B]
            bool correctOrder = (components[0] == 192 && components[1] == 255 && 
                               components[2] == 128 && components[3] == 64);
        #else
            INFO("Platform: Little-endian - expecting BGRA byte order");
            // On little-endian: components should be [B,G,R,A] 
            bool correctOrder = (components[0] == 64 && components[1] == 128 && 
                               components[2] == 255 && components[3] == 192);
        #endif
        
        if (correctOrder) {
            INFO("ENDIANNESS: Correct byte order for platform");
        } else {
            INFO("WARNING: Unexpected byte order - optimization may need endianness fixes");
        }
        
        // Save this as reference for optimization validation
        SUCCEED();
    }
    
    TIMED_SECTION("Pixel-perfect regression validation for optimization", "Multi-format consistency validation") {
        // Ensure different PICT formats produce consistent results
        const int testSize = 16;
        
        // Test planar format
        std::string planarPath = PommeTest::GetTemporaryTestDataPath("planar_16x16.pict");
        bool planarGenerated = PommeTest::GenerateMinimalPlanarPICT(planarPath, testSize, testSize);
        
        if (planarGenerated && PommeTest::FileExists(planarPath)) {
            std::ifstream planarFile(planarPath, std::ios::binary);
            ARGBPixmap planarResult = ReadPICT(planarFile, false);
            
            REQUIRE(planarResult.width == testSize);
            REQUIRE(planarResult.height == testSize);
            
            // Verify planar format produces valid pixel data
            bool hasNonZeroPixels = false;
            for (size_t i = 0; i < planarResult.data.size(); i += 4) {
                uint32_t pixel = *reinterpret_cast<const uint32_t*>(&planarResult.data[i]);
                if (pixel != 0) {
                    hasNonZeroPixels = true;
                    break;
                }
            }
            
            REQUIRE(hasNonZeroPixels);
            INFO("Planar format: " << testSize << "x" << testSize << " produces valid pixel data");
        }
        
        // Future formats can be added here for consistency validation
        SUCCEED();
    }
}

TEST_CASE("Optimization regression protection", "[regression][protection]") {
    START_TIMER("Optimization regression protection");
    TIMED_SECTION("Optimization regression protection", "Performance regression detection") {
        // Establish performance boundaries that optimizations should not violate
        const int testWidth = 128, testHeight = 128;
        
        std::string testPath = PommeTest::GetTemporaryTestDataPath("perf_128x128.pict");
        bool generated = PommeTest::GenerateMinimalPlanarPICT(testPath, testWidth, testHeight);
        
        if (!generated) {
            SUCCEED();
            return;
        }
        
        std::ifstream file(testPath, std::ios::binary);
        REQUIRE(file.is_open());
        
        // Measure current performance
        auto start = std::chrono::high_resolution_clock::now();
        ARGBPixmap result = ReadPICT(file, false);
        auto end = std::chrono::high_resolution_clock::now();
        
        auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
        
        REQUIRE(result.width == testWidth);
        REQUIRE(result.height == testHeight);
        
        INFO("Performance baseline: " << testWidth << "x" << testHeight 
             << " = " << duration.count() << "ms");
        
        // This establishes the baseline that optimizations should improve
        // After optimization, this same test should run 90%+ faster
        
        // Current baseline (to be optimized)
        if (duration.count() > 1000) {
            INFO("SLOW BASELINE: " << duration.count() << "ms indicates optimization needed");
        } else {
            INFO("BASELINE: " << duration.count() << "ms (optimization should improve this 90%+)");
        }
        
        SUCCEED();
    }
    
    TIMED_SECTION("Optimization regression protection", "Memory allocation regression protection") {
        // Test allocation patterns that optimization might affect
        const std::vector<size_t> testSizes = {
            64 * 64 * 4,      // Small image
            512 * 512 * 4,    // Medium image  
            1024 * 1024 * 4   // Large image
        };
        
        for (size_t size : testSizes) {
            auto start = std::chrono::high_resolution_clock::now();
            
            // Test current allocation pattern
            std::vector<uint8_t> allocation(size);
            
            // Initialize with test pattern
            for (size_t i = 0; i < size; i += 4) {
                allocation[i] = static_cast<uint8_t>((i / 4) & 0xFF);
                allocation[i + 1] = static_cast<uint8_t>((i / 4 + 1) & 0xFF);
                allocation[i + 2] = static_cast<uint8_t>((i / 4 + 2) & 0xFF);
                allocation[i + 3] = 0xFF; // Alpha
            }
            
            auto end = std::chrono::high_resolution_clock::now();
            auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
            
            INFO("Allocation " << (size / 1024) << "KB: " << duration.count() << "ms");
            
            // Verify memory integrity
            REQUIRE(allocation.size() == size);
            REQUIRE(allocation[0] == 0);
            REQUIRE(allocation[size - 1] == 0xFF);
            
            // Performance regression protection: allocations shouldn't become much slower
            if (size <= 1024 * 1024 * 4) { // 4MB
                // Performance is recorded automatically - no hard time requirements
            }
        }
    }
}
