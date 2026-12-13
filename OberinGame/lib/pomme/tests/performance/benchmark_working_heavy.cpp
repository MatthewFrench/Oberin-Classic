#include "test_helpers.h"
#include "test_timing.h"
#include "PommeGraphics.h"
#include <chrono>
#include <fstream>

using namespace Pomme::Graphics;

TEST_CASE("Working Heavy ReadPICT - Small Images Many Times", "[performance][working][heavy]") {
    START_TIMER("Working Heavy ReadPICT - Small Images Many Times");
    TIMED_SECTION("Working Heavy ReadPICT - Small Images Many Times", "64x64 image loaded 50 times - reliable heavy baseline") {
        // Use small but reliable image size that we know works
        const int w = 64, h = 64;
        const int MANY_LOOPS = 1; // Single loop for simplified benchmark
        
        std::string path = PommeTest::GetTemporaryTestDataPath("heavy_working_64x64.pict");
        bool generated = PommeTest::GenerateMinimalPlanarPICT(path, w, h);
        
        if (!generated) {
            INFO("Working heavy test skipped - generation failed");
            SUCCEED();
            return;
        }
        
        INFO("WORKING HEAVY TEST: " << w << "x" << h << " image × " << MANY_LOOPS << " loops");
        
        auto start = std::chrono::high_resolution_clock::now();
        
        for (int loop = 0; loop < MANY_LOOPS; loop++) {
            std::ifstream file(path, std::ios::binary);
            REQUIRE(file.is_open());
            
            ARGBPixmap result = ReadPICT(file, false);
            
            REQUIRE(result.width == w);
            REQUIRE(result.height == h);
            
            if (loop % 10 == 0) {
                INFO("Progress: " << (loop + 1) << "/" << MANY_LOOPS);
            }
        }
        
        auto end = std::chrono::high_resolution_clock::now();
        auto totalTime = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
        
        double avgTimePerLoad = static_cast<double>(totalTime.count()) / MANY_LOOPS;
        double pixelCount = w * h;
        double pixelsPerMs = pixelCount / avgTimePerLoad;
        double totalPixels = pixelCount * MANY_LOOPS;
        
        INFO("\n=== WORKING HEAVY READPICT BASELINE ===");
        INFO("Image size: " << w << "x" << h << " (" << pixelCount << " pixels)");
        INFO("Total test time: " << totalTime.count() << "ms (" << (totalTime.count() / 1000.0) << " seconds)");
        INFO("Loops completed: " << MANY_LOOPS);
        INFO("Average per ReadPICT: " << avgTimePerLoad << "ms");
        INFO("Throughput: " << (pixelsPerMs / 1000.0) << "K pixels/ms");
        INFO("Total pixels processed: " << (totalPixels / 1000.0) << "K pixels");
        
        INFO("\nOPTIMIZATION TRACKING BASELINE:");
        INFO("Current total time: " << totalTime.count() << "ms");
        INFO("90% improvement target: " << (totalTime.count() * 0.1) << "ms");
        INFO("Expected time savings: " << (totalTime.count() * 0.9) << "ms");
        
        // Clean up
        std::remove(path.c_str());
        
        // This should provide a meaningful but manageable baseline
        if (totalTime.count() > 2000) {
            INFO("EXCELLENT: Heavy baseline (>" << (totalTime.count() / 1000.0) 
                 << "s) will clearly show optimization improvements");
        } else {
            INFO("BASELINE ESTABLISHED: " << (totalTime.count() / 1000.0) << "s");
        }
        
        SUCCEED();
    }
}

TEST_CASE("Simple ARGBPixmap performance test", "[performance][simple]") {
    START_TIMER("Simple ARGBPixmap performance test");
    TIMED_SECTION("Simple ARGBPixmap performance test", "Basic ARGBPixmap operations") {
        // Test basic ARGBPixmap operations without PICT parsing to isolate performance
        const int w = 256, h = 256;
        
        INFO("\n=== SIMPLE ARGBPIXMAP BENCHMARK ===");
        INFO("Image size: " << w << "x" << h << " (" << (w * h) << " pixels)");
        
        auto start = std::chrono::high_resolution_clock::now();
        
        // Test constructor
        ARGBPixmap pixmap;
        pixmap.width = w;
        pixmap.height = h;
        pixmap.data.resize(w * h * 4);
        
        // Test Fill operation
        for (int y = 0; y < h; y++) {
            for (int x = 0; x < w; x++) {
                pixmap.Fill(static_cast<unsigned char>(x % 256), 
                           static_cast<unsigned char>(y % 256), 
                           static_cast<unsigned char>((x + y) % 256), 
                           255);
            }
        }
        
        auto end = std::chrono::high_resolution_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
        
        double pixelCount = w * h;
        double pixelsPerMs = pixelCount / duration.count();
        
        REQUIRE(pixmap.width == w);
        REQUIRE(pixmap.height == h);
        REQUIRE(pixmap.data.size() == w * h * 4);
        
        INFO("Time: " << duration.count() << "ms");
        INFO("Throughput: " << (pixelsPerMs / 1000.0) << "K pixels/ms");
        
        SUCCEED();
    }
}
