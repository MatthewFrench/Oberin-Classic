#include "test_helpers.h"
#include "test_timing.h"
#include "PommeGraphics.h"
#include <chrono>
#include <fstream>

using namespace Pomme::Graphics;

TEST_CASE("Light ReadPICT optimization tracker", "[performance][light][tracker]") {
    START_TIMER("Light ReadPICT optimization tracker");
    TIMED_SECTION("Light ReadPICT optimization tracker", "3x loop lightweight baseline for optimization tracking") {
        // Lightweight but meaningful test for regular optimization tracking
        const std::vector<std::pair<int, int>> lightSizes = {
            {128, 128},   // 64KB - Very fast
            {256, 256},   // 256KB - Fast baseline
            {512, 384}    // 768KB - Moderate test
        };
        
        auto totalStart = std::chrono::high_resolution_clock::now();
        
        double totalBaselineTime = 0;
        int totalCalls = 0;
        
        for (auto [w, h] : lightSizes) {
            std::string name = std::to_string(w) + "x" + std::to_string(h);
            std::string path = PommeTest::GetTemporaryTestDataPath("light_track_" + name + ".pict");
            
            bool generated = PommeTest::GenerateMinimalPlanarPICT(path, w, h);
            if (!generated) continue;
            
            auto sizeStart = std::chrono::high_resolution_clock::now();
            
            // Light 3x loop for quick but meaningful measurement
            const int LIGHT_LOOPS = 1;
            for (int loop = 0; loop < LIGHT_LOOPS; loop++) {
                std::ifstream file(path, std::ios::binary);
                REQUIRE(file.is_open());
                
                ARGBPixmap result = ReadPICT(file, false);
                
                REQUIRE(result.width == w);
                REQUIRE(result.height == h);
                
                totalCalls++;
            }
            
            auto sizeEnd = std::chrono::high_resolution_clock::now();
            auto sizeTime = std::chrono::duration_cast<std::chrono::milliseconds>(sizeEnd - sizeStart);
            
            double avgTime = static_cast<double>(sizeTime.count()) / LIGHT_LOOPS;
            double pixelCount = w * h;
            double pixelsPerMs = pixelCount / avgTime;
            
            INFO(name << " (3x avg): " << avgTime << "ms (" << (pixelsPerMs / 1000.0) << "K pixels/ms)");
            
            totalBaselineTime += avgTime;
            
            // Clean up immediately
            std::remove(path.c_str());
        }
        
        auto totalEnd = std::chrono::high_resolution_clock::now();
        auto totalTime = std::chrono::duration_cast<std::chrono::milliseconds>(totalEnd - totalStart);
        
        INFO("\n=== LIGHT OPTIMIZATION TRACKER BASELINE ===");
        INFO("Total test time: " << totalTime.count() << "ms (" << (totalTime.count() / 1000.0) << " seconds)");
        INFO("ReadPICT calls: " << totalCalls);
        INFO("Combined baseline: " << totalBaselineTime << "ms");
        
        INFO("\nOPTIMIZATION TARGET:");
        INFO("Current baseline: " << totalBaselineTime << "ms");
        INFO("90% target: " << (totalBaselineTime * 0.1) << "ms"); 
        INFO("Required speedup: 10x");
        
        // This light test should complete quickly while still showing meaningful data
        REQUIRE(totalTime.count() < 90000); // Should complete in under 90 seconds
        
        if (totalTime.count() > 1000) {
            INFO("Good baseline: " << (totalTime.count() / 1000.0) << "s provides measurable optimization target");
        }
        
        SUCCEED();
    }
}

TEST_CASE("Single image ReadPICT performance", "[performance][single][quick]") {
    START_TIMER("Single image ReadPICT performance");
    TIMED_SECTION("Single image ReadPICT performance", "Single 512x512 ReadPICT for quick optimization validation") {
        const int w = 512, h = 512; // 1MB image
        std::string path = PommeTest::GetTemporaryTestDataPath("single_perf_512x512.pict");
        
        bool generated = PommeTest::GenerateMinimalPlanarPICT(path, w, h);
        if (!generated) {
            INFO("Single performance test skipped - generation failed");
            SUCCEED();
            return;
        }
        
        // Single ReadPICT timing
        std::ifstream file(path, std::ios::binary);
        REQUIRE(file.is_open());
        
        auto start = std::chrono::high_resolution_clock::now();
        ARGBPixmap result = ReadPICT(file, false);
        auto end = std::chrono::high_resolution_clock::now();
        
        auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
        double pixelCount = w * h;
        double pixelsPerMs = pixelCount / duration.count();
        
        REQUIRE(result.width == w);
        REQUIRE(result.height == h);
        
        INFO("=== SINGLE READPICT PERFORMANCE ===");
        INFO("Image: " << w << "x" << h << " (" << (pixelCount / 1000000.0) << "M pixels)");
        INFO("Time: " << duration.count() << "ms");
        INFO("Throughput: " << (pixelsPerMs / 1000.0) << "K pixels/ms");
        
        INFO("Optimization target for this image:");
        INFO("Current: " << duration.count() << "ms");
        INFO("90% target: " << (duration.count() * 0.1) << "ms");
        
        // Clean up
        std::remove(path.c_str());
        
        // Even a single large ReadPICT should show the performance problem
        if (duration.count() > 100) {
            INFO("Performance issue confirmed: " << duration.count() << "ms for 1M pixels");
        }
        
        SUCCEED();
    }
}
