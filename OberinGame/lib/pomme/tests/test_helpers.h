#pragma once

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers.hpp>
#include <catch2/generators/catch_generators.hpp>
#include "PommeGraphics.h"
#include "test_config.h"
#include <vector>
#include <string>
#include <fstream>
#include <chrono>
#include <functional>

namespace PommeTest {

// Custom matcher for pixel comparison with tolerance
class PixelMatcher : public Catch::Matchers::MatcherBase<uint32_t> {
    uint32_t expected;
    uint8_t tolerance;
    
public:
    PixelMatcher(uint32_t expectedPixel, uint8_t tolerance = 0) 
        : expected(expectedPixel), tolerance(tolerance) {}
    
    bool match(uint32_t const& actual) const override {
        if (tolerance == 0) {
            return actual == expected;
        }
        
        // Extract ARGB components for tolerance comparison
        uint8_t actualA = (actual >> 24) & 0xFF;
        uint8_t actualR = (actual >> 16) & 0xFF;
        uint8_t actualG = (actual >> 8) & 0xFF;
        uint8_t actualB = actual & 0xFF;
        
        uint8_t expectedA = (expected >> 24) & 0xFF;
        uint8_t expectedR = (expected >> 16) & 0xFF;
        uint8_t expectedG = (expected >> 8) & 0xFF;
        uint8_t expectedB = expected & 0xFF;
        
        return (abs(actualA - expectedA) <= tolerance &&
                abs(actualR - expectedR) <= tolerance &&
                abs(actualG - expectedG) <= tolerance &&
                abs(actualB - expectedB) <= tolerance);
    }
    
    std::string describe() const override {
        return "equals pixel 0x" + Catch::Detail::stringify(expected) + 
               (tolerance > 0 ? " with tolerance " + std::to_string(tolerance) : "");
    }
};

// Factory function for pixel matcher
inline PixelMatcher EqualsPixel(uint32_t expected, uint8_t tolerance = 0) {
    return PixelMatcher(expected, tolerance);
}

// Helper class for performance measurement
class PerformanceTimer {
    std::chrono::high_resolution_clock::time_point start_time;
    
public:
    void Start() {
        start_time = std::chrono::high_resolution_clock::now();
    }
    
    double ElapsedMs() const {
        auto end_time = std::chrono::high_resolution_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end_time - start_time);
        return duration.count() / 1000.0;  // Convert to milliseconds
    }
    
    double ElapsedUs() const {
        auto end_time = std::chrono::high_resolution_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end_time - start_time);
        return duration.count();
    }
};

// Helper functions for test data loading
std::vector<uint8_t> LoadBinaryFile(const std::string& filename);
bool FileExists(const std::string& path);
std::string GetTestDataPath(const std::string& filename);
std::string GetTemporaryTestDataPath(const std::string& filename);

// ARGBPixmap validation helpers
bool ValidatePixmapDimensions(const Pomme::Graphics::ARGBPixmap& pixmap, int expectedWidth, int expectedHeight);
bool ValidatePixmapMemory(Pomme::Graphics::ARGBPixmap& pixmap);
void DumpPixmapInfo(Pomme::Graphics::ARGBPixmap& pixmap);

// Endianness testing utilities
uint32_t CreateTestPixel(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255);
void ValidateEndianness(Pomme::Graphics::ARGBPixmap& pixmap, int x, int y, 
                       uint8_t expectedR, uint8_t expectedG, uint8_t expectedB, uint8_t expectedA = 255);

// Performance comparison utilities
struct PerformanceComparison {
    double baselineMs;
    double optimizedMs;
    double speedupFactor;
    std::string description;
};

PerformanceComparison ComparePerformance(
    const std::string& description,
    std::function<void()> baselineFunction,
    std::function<void()> optimizedFunction,
    int iterations = 1
);

// Ensure Pomme is initialized once per test executable
bool EnsurePommeInit();

// Save mismatch image as PNG for visual inspection
// Creates /mismatch folder and saves both actual and expected PNGs
void SaveMismatchPNG(const Pomme::Graphics::ARGBPixmap& actual, const std::vector<uint8_t>& expected, 
                     const std::string& testName, int imageId);

// Validate pixels against a required, pre-existing reference. Never creates baselines.
// Missing references throw; pixel or size mismatches fail the calling test.
bool ValidateReference(const Pomme::Graphics::ARGBPixmap& pixmap,
                                  const std::string& refName,
                                  const std::string& testName);

// Generate a minimal valid PICT v2 file containing a planar (packType=4) pixmap.
// Writes a small WxH image with distinct R/G/B planes.
bool GenerateMinimalPlanarPICT(const std::string& path, int w = 8, int h = 8);

struct PICTPixmapInfo {
    uint16_t packType;
    uint16_t pixelSize;
    uint16_t componentCount;
    uint16_t componentSize;
};

bool InspectPlanarPICTHeader(const std::string& path, PICTPixmapInfo& out);

bool CopyFile(const std::string& src, const std::string& dst);

} // namespace PommeTest
