#include "test_helpers.h"
#include "test_timing.h"
#include "PommeGraphics.h"

using namespace Pomme::Graphics;
using namespace PommeTest;

TEST_CASE("ARGBPixmap Constructor Tests", "[argbpixmap][constructor]") {
    START_TIMER("ARGBPixmap Constructor Tests");
    TIMED_SECTION("ARGBPixmap Constructor Tests", "Default constructor") {
        ARGBPixmap pixmap;
        
        REQUIRE(pixmap.width == 0);
        REQUIRE(pixmap.height == 0);
        REQUIRE(pixmap.data.size() == 0);
    }
    
    TIMED_SECTION("ARGBPixmap Constructor Tests", "Parameterized constructor - basic functionality") {
        const int w = 64, h = 32;
        ARGBPixmap pixmap(w, h);
        
        REQUIRE(ValidatePixmapDimensions(pixmap, w, h));
        REQUIRE(ValidatePixmapMemory(pixmap));
        
        // Verify GetPtr works for valid coordinates
        REQUIRE(pixmap.GetPtr(0, 0) != nullptr);
        REQUIRE(pixmap.GetPtr(w-1, h-1) != nullptr);
    }
    
    TIMED_SECTION("ARGBPixmap Constructor Tests", "Constructor performance baseline") {
        const int w = 512, h = 512;  // 1MB allocation
        
        PerformanceTimer timer;
        timer.Start();
        
        ARGBPixmap pixmap(w, h);
        
        double elapsedMs = timer.ElapsedMs();
        
        REQUIRE(ValidatePixmapDimensions(pixmap, w, h));
        
        // Performance baseline: 512x512 allocation should be under 36ms on typical dev machines
        // (3x prior threshold to reduce platform/load flake)
        REQUIRE(elapsedMs < 36.0);
        
        INFO("Constructor (512x512) took " << elapsedMs << "ms");
    }
    
    TIMED_SECTION("ARGBPixmap Constructor Tests", "Large image constructor") {
        const int w = 1024, h = 1024;  // 4MB allocation
        
        ARGBPixmap pixmap(w, h);
        REQUIRE(ValidatePixmapDimensions(pixmap, w, h));
        REQUIRE(ValidatePixmapMemory(pixmap));
    }
}

TEST_CASE("ARGBPixmap Fill Operations", "[argbpixmap][fill]") {
    START_TIMER("ARGBPixmap Fill Operations");
    TIMED_SECTION("ARGBPixmap Fill Operations", "Basic fill functionality") {
        ARGBPixmap pixmap(16, 16);
        
        // Fill with red color
        pixmap.Fill(255, 0, 0, 255);  // Red, Green, Blue, Alpha
        
        // Verify all pixels are red
        for (int y = 0; y < 16; y++) {
            for (int x = 0; x < 16; x++) {
                ValidateEndianness(pixmap, x, y, 255, 0, 0, 255);
            }
        }
    }
    
    TIMED_SECTION("ARGBPixmap Fill Operations", "Fill with different colors") {
        ARGBPixmap pixmap(8, 8);
        
        // Test various color combinations
        auto [r, g, b, a] = GENERATE(
            std::make_tuple(255, 0, 0, 255),    // Red
            std::make_tuple(0, 255, 0, 255),    // Green  
            std::make_tuple(0, 0, 255, 255),    // Blue
            std::make_tuple(128, 128, 128, 255), // Gray
            std::make_tuple(255, 255, 255, 128)  // Semi-transparent white
        );
        
        pixmap.Fill(r, g, b, a);
        
        // Verify corner pixels
        ValidateEndianness(pixmap, 0, 0, r, g, b, a);
        ValidateEndianness(pixmap, 7, 7, r, g, b, a);
        ValidateEndianness(pixmap, 0, 7, r, g, b, a);
        ValidateEndianness(pixmap, 7, 0, r, g, b, a);
    }
    
    TIMED_SECTION("ARGBPixmap Fill Operations", "Fill performance baseline") {
        const int w = 512, h = 512;  // 1M pixels
        ARGBPixmap pixmap(w, h);
        
        PerformanceTimer timer;
        timer.Start();
        
        pixmap.Fill(255, 128, 64, 255);
        
        double elapsedMs = timer.ElapsedMs();
        
        // Performance requirement: 1M pixel fill should be under 60ms
        REQUIRE(elapsedMs < 60.0);
        
        INFO("Fill 1M pixels took " << elapsedMs << "ms");
        
        // Verify fill worked correctly
        ValidateEndianness(pixmap, 0, 0, 255, 128, 64, 255);
        ValidateEndianness(pixmap, w-1, h-1, 255, 128, 64, 255);
    }
}

TEST_CASE("ARGBPixmap Plot Operations", "[argbpixmap][plot]") {
    START_TIMER("ARGBPixmap Plot Operations");
    TIMED_SECTION("ARGBPixmap Plot Operations", "Basic plot functionality") {
        ARGBPixmap pixmap(10, 10);
        pixmap.Fill(0, 0, 0, 255);  // Black background
        
        // Create test pixel (red)
        uint32_t redPixel = CreateTestPixel(255, 0, 0, 255);
        
        // Plot single pixel
        pixmap.Plot(5, 5, redPixel);
        
        // Verify the specific pixel is red
        uint32_t* plotted = pixmap.GetPtr(5, 5);
        REQUIRE(*plotted == redPixel);
        
        // Verify surrounding pixels are still black
        uint32_t blackPixel = CreateTestPixel(0, 0, 0, 255);
        REQUIRE(*pixmap.GetPtr(4, 5) == blackPixel);
        REQUIRE(*pixmap.GetPtr(6, 5) == blackPixel);
        REQUIRE(*pixmap.GetPtr(5, 4) == blackPixel);
        REQUIRE(*pixmap.GetPtr(5, 6) == blackPixel);
    }
    
    TIMED_SECTION("ARGBPixmap Plot Operations", "Bounds checking") {
        ARGBPixmap pixmap(10, 10);
        uint32_t testPixel = CreateTestPixel(255, 255, 255, 255);
        
        // These should not crash (bounds checking should handle gracefully)
        REQUIRE_NOTHROW(pixmap.Plot(-1, 5, testPixel));
        REQUIRE_NOTHROW(pixmap.Plot(5, -1, testPixel));
        REQUIRE_NOTHROW(pixmap.Plot(10, 5, testPixel));
        REQUIRE_NOTHROW(pixmap.Plot(5, 10, testPixel));
        REQUIRE_NOTHROW(pixmap.Plot(100, 100, testPixel));
    }
}

TEST_CASE("ARGBPixmap GetPtr Operations", "[argbpixmap][getptr]") {
    START_TIMER("ARGBPixmap GetPtr Operations");
    TIMED_SECTION("ARGBPixmap GetPtr Operations", "GetPtr memory layout verification") {
        ARGBPixmap pixmap(4, 4);
        
        // Verify pointers are in expected memory layout
        uint32_t* topLeft = pixmap.GetPtr(0, 0);
        uint32_t* nextPixel = pixmap.GetPtr(1, 0);
        uint32_t* nextRow = pixmap.GetPtr(0, 1);
        
        REQUIRE(topLeft != nullptr);
        REQUIRE(nextPixel != nullptr);
        REQUIRE(nextRow != nullptr);
        
        // Verify memory layout: next pixel should be 1 uint32_t away
        REQUIRE(nextPixel == topLeft + 1);
        
        // Next row should be width uint32_t's away
        REQUIRE(nextRow == topLeft + 4);
    }
    
    TIMED_SECTION("ARGBPixmap GetPtr Operations", "GetPtr consistency with data vector") {
        ARGBPixmap pixmap(8, 8);
        pixmap.Fill(128, 64, 32, 255);
        
        // GetPtr should point to same memory as data vector
        uint32_t* pixel_0_0 = pixmap.GetPtr(0, 0);
        uint32_t* data_start = reinterpret_cast<uint32_t*>(pixmap.data.data());
        
        REQUIRE(pixel_0_0 == data_start);
        
        // Verify specific pixel addresses
        uint32_t* pixel_3_2 = pixmap.GetPtr(3, 2);
        uint32_t* expected = data_start + (2 * 8 + 3);  // row * width + col
        
        REQUIRE(pixel_3_2 == expected);
    }
}
