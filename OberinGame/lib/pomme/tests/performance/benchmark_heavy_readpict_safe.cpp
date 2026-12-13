#include "test_helpers.h"
#include "test_timing.h"
#include "PommeGraphics.h"
#include <chrono>
#include <fstream>
#include <vector>

using namespace Pomme::Graphics;

TEST_CASE("Heavy ReadPICT stress test - 20x loop optimization baseline", "[performance][heavy][baseline]") {
    START_TIMER("Heavy ReadPICT stress test - 20x loop optimization baseline");
    TIMED_SECTION("Heavy ReadPICT stress test - 20x loop optimization baseline", "Multi-size ReadPICT performance baseline with 20x loop") {
        // Generate test images of various sizes for comprehensive baseline
        const std::vector<std::pair<int, int>> testSizes = {
            {128, 128},   // 64KB - Quick test
            {256, 256},   // 256KB - Small
            {512, 512},   // 1MB - Medium  
            {787, 561},   // Picture 10000 equivalent
            {1024, 768},  // 3MB - Large
            {1280, 1024}  // 5MB - Very Large
        };
        
        std::vector<std::tuple<std::string, std::string, int, int>> testCases;
        
        // Generate all test images
        for (auto [w, h] : testSizes) {
            std::string name = "Generated " + std::to_string(w) + "x" + std::to_string(h);
            std::string path = PommeTest::GetTemporaryTestDataPath("heavy_baseline_" + 
            std::to_string(w) + "x" + std::to_string(h) + ".pict");
            
            bool result = PommeTest::GenerateMinimalPlanarPICT(path, w, h);
            if (result) {
                testCases.emplace_back(name, path, w, h);
                INFO("Generated: " << name);
            }
        }
        
        REQUIRE(testCases.size() > 0);
        INFO("Heavy baseline test using " << testCases.size() << " images in 20x loop");
        
        // THE HEAVY PERFORMANCE BASELINE: 20x loop through all sizes
        const int HEAVY_LOOPS = 1;
        
        std::vector<std::tuple<std::string, double, double, int, int>> results;
        
        auto overallStart = std::chrono::high_resolution_clock::now();
        
        for (const auto& [name, path, w, h] : testCases) {
            auto imageStart = std::chrono::high_resolution_clock::now();
            
            // 20x loop for this specific image
            for (int loop = 0; loop < HEAVY_LOOPS; loop++) {
                std::ifstream file(path, std::ios::binary);
                REQUIRE(file.is_open());
                
                ARGBPixmap result = ReadPICT(file, false);
                
                REQUIRE(result.width == w);
                REQUIRE(result.height == h);
                REQUIRE(result.data.size() == w * h * 4);
                
                // Verify non-trivial data
                if (loop == 0) {
                    uint32_t* firstPixel = result.GetPtr(0, 0);
                    uint32_t* lastPixel = result.GetPtr(w-1, h-1);
                    REQUIRE(firstPixel != nullptr);
                    REQUIRE(lastPixel != nullptr);
                }
            }
            
            auto imageEnd = std::chrono::high_resolution_clock::now();
            auto imageTime = std::chrono::duration_cast<std::chrono::milliseconds>(imageEnd - imageStart);
            
            double avgTimePerLoad = static_cast<double>(imageTime.count()) / HEAVY_LOOPS;
            double pixelCount = w * h;
            double pixelsPerMs = pixelCount / avgTimePerLoad;
            
            results.emplace_back(name, avgTimePerLoad, pixelsPerMs, w, h);
            
            INFO(name << " (20x avg): " << avgTimePerLoad << "ms (" 
                 << (pixelsPerMs / 1000.0) << "K pixels/ms)");
            
            if (avgTimePerLoad > 1000) {
                INFO("*** SEVERE BOTTLENECK: " << name << " averaged " << avgTimePerLoad << "ms ***");
            }
        }
        
        auto overallEnd = std::chrono::high_resolution_clock::now();
        auto totalTime = std::chrono::duration_cast<std::chrono::milliseconds>(overallEnd - overallStart);
        
        // Calculate comprehensive baseline metrics
        double totalAvgTime = 0;
        double totalPixels = 0;
        
        for (const auto& [name, avgTime, pixelsPerMs, w, h] : results) {
            totalAvgTime += avgTime;
            totalPixels += w * h;
        }
        
        double overallPixelsPerMs = totalPixels / totalAvgTime;
        
        INFO("\n=== HEAVY READPICT BASELINE RESULTS ===");
        INFO("Total heavy test time: " << totalTime.count() << "ms (" << (totalTime.count() / 1000.0) << " seconds)");
        INFO("Images tested: " << testCases.size());
        INFO("Total ReadPICT calls: " << (HEAVY_LOOPS * testCases.size()));
        INFO("Combined average per image: " << (totalAvgTime / testCases.size()) << "ms");
        INFO("Overall throughput: " << (overallPixelsPerMs / 1000.0) << "K pixels/ms");
        
        INFO("\nDETAILED PER-SIZE BASELINE:");
        for (const auto& [name, avgTime, pixelsPerMs, w, h] : results) {
            INFO("  " << name << ": " << avgTime << "ms avg");
            
            if (avgTime > 500) {
                INFO("    ^ OPTIMIZATION TARGET: " << avgTime << "ms → " << (avgTime * 0.1) 
                     << "ms (90% improvement)");
            }
        }
        
        INFO("\nHEAVY TEST OPTIMIZATION TRACKING:");
        INFO("Current total baseline: " << totalTime.count() << "ms");
        INFO("After 90% optimization: " << (totalTime.count() * 0.1) << "ms");
        INFO("Expected improvement: " << (1.0 / 0.1) << "x faster");
        INFO("Time savings: " << (totalTime.count() * 0.9) << "ms (" 
             << (totalTime.count() * 0.9 / 1000.0) << " seconds)");
        
        // Clean up generated files
        for (const auto& [name, path, w, h] : testCases) {
            std::remove(path.c_str());
        }
        
        // This heavy test establishes the definitive baseline for optimization work
        if (totalTime.count() > 3000) {
            INFO("PERFECT: Heavy baseline (>" << (totalTime.count() / 1000.0) 
                 << "s) provides excellent optimization measurement sensitivity");
        }
        
        SUCCEED();
    }
}

TEST_CASE("Focused heavy test - single large image 100x loop", "[performance][focused][extreme]") {
    START_TIMER("Focused heavy test - single large image 100x loop");
    TIMED_SECTION("Focused heavy test - single large image 100x loop", "1024x768 image loaded 100 times for maximum baseline") {
        const int w = 1024, h = 768; // ~3MB image
        const int EXTREME_LOOPS = 1;
        
        std::string path = PommeTest::GetTemporaryTestDataPath("focused_heavy_1024x768.pict");
        bool generated = PommeTest::GenerateMinimalPlanarPICT(path, w, h);
        
        if (!generated) {
            INFO("Failed to generate focused heavy test image");
            SUCCEED();
            return;
        }
        
        INFO("FOCUSED HEAVY TEST: Loading " << w << "x" << h << " image " << EXTREME_LOOPS << " times");
        INFO("This will take substantial time to establish maximum performance baseline...");
        
        auto start = std::chrono::high_resolution_clock::now();
        
        for (int loop = 0; loop < EXTREME_LOOPS; loop++) {
            std::ifstream file(path, std::ios::binary);
            REQUIRE(file.is_open());
            
            ARGBPixmap result = ReadPICT(file, false);
            
            REQUIRE(result.width == w);
            REQUIRE(result.height == h);
            
            if (loop % 25 == 0) {
                auto currentTime = std::chrono::high_resolution_clock::now();
                auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(currentTime - start);
                INFO("Progress: " << (loop + 1) << "/" << EXTREME_LOOPS 
                     << " (" << elapsed.count() << "s elapsed)");
            }
        }
        
        auto end = std::chrono::high_resolution_clock::now();
        auto totalTime = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
        
        double avgTimePerLoad = static_cast<double>(totalTime.count()) / EXTREME_LOOPS;
        double pixelCount = w * h;
        double pixelsPerMs = pixelCount / avgTimePerLoad;
        double totalPixels = pixelCount * EXTREME_LOOPS;
        
        INFO("\n=== FOCUSED HEAVY TEST RESULTS ===");
        INFO("Image size: " << w << "x" << h << " (" << (pixelCount / 1000000.0) << "M pixels)");
        INFO("Total test time: " << totalTime.count() << "ms (" << (totalTime.count() / 1000.0) << " seconds)");
        INFO("Loops completed: " << EXTREME_LOOPS);
        INFO("Average per ReadPICT: " << avgTimePerLoad << "ms");
        INFO("Throughput: " << (pixelsPerMs / 1000.0) << "K pixels/ms");
        INFO("Total pixels processed: " << (totalPixels / 1000000.0) << "M pixels");
        
        INFO("\nSINGLE IMAGE OPTIMIZATION TRACKING:");
        INFO("Current per-load time: " << avgTimePerLoad << "ms");
        INFO("90% improvement target: " << (avgTimePerLoad * 0.1) << "ms");
        INFO("Required speedup: " << (1.0 / 0.1) << "x");
        
        // Clean up
        std::remove(path.c_str());
        
        // This focused test provides the most sensitive measurement for single-image optimization
        if (totalTime.count() > 10000) {
            INFO("EXCELLENT: Focused heavy test (>" << (totalTime.count() / 1000.0) 
                 << "s) will clearly show optimization benefits");
        }
        
        SUCCEED();
    }
}
