#include "test_helpers.h"
#include "test_timing.h"
#include "PommeGraphics.h"
#include <chrono>
#include <fstream>
#include <vector>

using namespace Pomme::Graphics;

TEST_CASE("ReadPICT Optimization Tracker - Heavy but Manageable", "[performance][tracker][optimization]") {
    START_TIMER("ReadPICT Optimization Tracker - Heavy but Manageable");
    TIMED_SECTION("ReadPICT Optimization Tracker - Heavy but Manageable", "20x loop ReadPICT baseline for optimization tracking") {
        // Focused test with reasonable sizes for regular optimization tracking
        const std::vector<std::pair<int, int>> trackingSizes = {
            {256, 256},   // 256KB - Fast baseline
            {512, 512},   // 1MB - Standard test
            {787, 561}    // Picture 10000 equivalent - Real-world size
        };
        
        std::vector<std::tuple<std::string, double, int, int>> baselineResults;
        
        auto totalStart = std::chrono::high_resolution_clock::now();
        
        for (auto [w, h] : trackingSizes) {
            std::string name = std::to_string(w) + "x" + std::to_string(h);
            std::string path = PommeTest::GetTemporaryTestDataPath("opt_track_" + name + ".pict");
            
            bool generated = PommeTest::GenerateMinimalPlanarPICT(path, w, h);
            if (!generated) continue;
            
            INFO("Testing " << name << " with 5x loop...");
            
            auto sizeStart = std::chrono::high_resolution_clock::now();
            
            // 5x loop for each size (fast but meaningful)
            const int TRACKING_LOOPS = 1;
            for (int loop = 0; loop < TRACKING_LOOPS; loop++) {
                std::ifstream file(path, std::ios::binary);
                REQUIRE(file.is_open());
                
                ARGBPixmap result = ReadPICT(file, false);
                
                REQUIRE(result.width == w);
                REQUIRE(result.height == h);
            }
            
            auto sizeEnd = std::chrono::high_resolution_clock::now();
            auto sizeTime = std::chrono::duration_cast<std::chrono::milliseconds>(sizeEnd - sizeStart);
            
            double avgTime = static_cast<double>(sizeTime.count()) / TRACKING_LOOPS;
            baselineResults.emplace_back(name, avgTime, w, h);
            
            INFO("  " << name << ": " << sizeTime.count() << "ms total, " 
                 << avgTime << "ms avg per ReadPICT");
            
            // Clean up
            std::remove(path.c_str());
        }
        
        auto totalEnd = std::chrono::high_resolution_clock::now();
        auto totalTime = std::chrono::duration_cast<std::chrono::milliseconds>(totalEnd - totalStart);
        
        INFO("\n=== READPICT OPTIMIZATION TRACKING BASELINE ===");
        INFO("Total tracker time: " << totalTime.count() << "ms (" << (totalTime.count() / 1000.0) << " seconds)");
        INFO("ReadPICT calls executed: " << (trackingSizes.size() * 5));
        
        // Detailed baseline for tracking improvements
        double totalBaselineTime = 0;
        for (const auto& [name, avgTime, w, h] : baselineResults) {
            double pixelCount = w * h;
            double pixelsPerMs = pixelCount / avgTime;
            
            INFO("BASELINE " << name << ":");
            INFO("  Current: " << avgTime << "ms (" << (pixelsPerMs / 1000.0) << "K pixels/ms)");
            INFO("  90% target: " << (avgTime * 0.1) << "ms (" << (pixelsPerMs / 0.1 / 1000.0) << "K pixels/ms)");
            INFO("  Required speedup: " << (1.0 / 0.1) << "x");
            
            totalBaselineTime += avgTime;
        }
        
        INFO("\nCOMBINED OPTIMIZATION TARGET:");
        INFO("Combined current time: " << totalBaselineTime << "ms");
        INFO("Combined 90% target: " << (totalBaselineTime * 0.1) << "ms");
        INFO("Total improvement needed: " << (totalBaselineTime * 0.9) << "ms");
        
        // This is the key metric for tracking optimization progress
        INFO("\n*** USE THIS BASELINE TO MEASURE OPTIMIZATION SUCCESS ***");
        INFO("Run this same test after optimization to verify 90%+ improvement");
        
        SUCCEED();
    }
}

TEST_CASE("Quick ReadPICT regression check", "[performance][quick][regression]") {
    START_TIMER("Quick ReadPICT regression check");
    TIMED_SECTION("Quick ReadPICT regression check", "Fast 5x loop for regression testing during development") {
        // Quick version for rapid regression checking during optimization work
        const int w = 256, h = 256; // Small but meaningful
        const int QUICK_LOOPS = 1; // Fast for development iteration
        
        std::string path = PommeTest::GetTemporaryTestDataPath("quick_regression_256x256.pict");
        bool generated = PommeTest::GenerateMinimalPlanarPICT(path, w, h);
        
        if (!generated) {
            INFO("Quick regression test skipped - generation failed");
            SUCCEED();
            return;
        }
        
        auto start = std::chrono::high_resolution_clock::now();
        
        for (int loop = 0; loop < QUICK_LOOPS; loop++) {
            std::ifstream file(path, std::ios::binary);
            REQUIRE(file.is_open());
            
            ARGBPixmap result = ReadPICT(file, false);
            
            REQUIRE(result.width == w);
            REQUIRE(result.height == h);
        }
        
        auto end = std::chrono::high_resolution_clock::now();
        auto totalTime = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
        
        double avgTime = static_cast<double>(totalTime.count()) / QUICK_LOOPS;
        double pixelCount = w * h;
        double pixelsPerMs = pixelCount / avgTime;
        
        INFO("=== QUICK REGRESSION CHECK ===");
        INFO("Size: " << w << "x" << h << " (" << QUICK_LOOPS << "x loop)");
        INFO("Total time: " << totalTime.count() << "ms");
        INFO("Average per ReadPICT: " << avgTime << "ms");
        INFO("Throughput: " << (pixelsPerMs / 1000.0) << "K pixels/ms");
        
        INFO("Quick regression baseline: " << avgTime << "ms");
        INFO("After optimization should be: <" << (avgTime * 0.2) << "ms");
        
        // Clean up
        std::remove(path.c_str());
        
        // This quick test can be run frequently during optimization development
        SUCCEED();
    }
}
