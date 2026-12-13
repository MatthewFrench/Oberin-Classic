#include "test_helpers.h"
#include "test_timing.h"
#include "PommeGraphics.h"
#include "Utilities/bigendianstreams.h"
#include <chrono>
#include <fstream>
#include <vector>
#include <random>

using namespace Pomme::Graphics;
using namespace Pomme;

// Performance timer helper
class PerformanceTimer {
public:
    void Start() {
        start_time = std::chrono::high_resolution_clock::now();
    }
    
    double ElapsedMilliseconds() {
        auto end_time = std::chrono::high_resolution_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end_time - start_time);
        return duration.count() / 1000.0; // Convert to milliseconds
    }
    
private:
    std::chrono::high_resolution_clock::time_point start_time;
};

TEST_CASE("ARGBPixmap performance baselines", "[performance][argbpixmap]") {
    START_TIMER("ARGBPixmap performance baselines");
    TIMED_SECTION("ARGBPixmap performance baselines", "Constructor performance - optimization baseline") {
        const int sizes[] = {64, 256, 512, 1024};
        
        for (int size : sizes) {
            PerformanceTimer timer;
            
            // Measure constructor time
            timer.Start();
            ARGBPixmap pixmap(size, size);
            double constructorTime = timer.ElapsedMilliseconds();
            
            INFO("ARGBPixmap(" << size << "x" << size << ") constructor: " << constructorTime << "ms");
            
            // Performance expectation: should be under reasonable limits
            if (size <= 512) {
                REQUIRE(constructorTime < 150.0); // 512x512 should be under 150ms
            }
            
            // Verify proper initialization
            REQUIRE(pixmap.width == size);
            REQUIRE(pixmap.height == size);
            REQUIRE(pixmap.data.size() == size * size * 4);
        }
    }
    
    TIMED_SECTION("ARGBPixmap performance baselines", "Fill operation performance") {
        const std::vector<std::pair<int, int>> testSizes = {
            {256, 256},   // 256KB
            {512, 512},   // 1MB
            {1024, 1024}, // 4MB
        };
        
        for (auto [width, height] : testSizes) {
            ARGBPixmap pixmap(width, height);
            
            PerformanceTimer timer;
            timer.Start();
            
            pixmap.Fill(255, 128, 64, 192);
            
            double fillTime = timer.ElapsedMilliseconds();
            double pixelCount = width * height;
            double pixelsPerMs = pixelCount / fillTime;
            
            INFO("Fill " << width << "x" << height << " (" << (pixelCount/1000000.0) << "M pixels): " 
                 << fillTime << "ms (" << pixelsPerMs/1000.0 << "K pixels/ms)");
            
            // Performance requirement: should handle at least 100K pixels/ms
            // Performance is recorded automatically - no hard throughput requirements
            
            // Verify correctness - check a few pixels
            uint32_t* pixel = pixmap.GetPtr(0, 0);
            REQUIRE(pixel != nullptr);
            
            uint32_t* lastPixel = pixmap.GetPtr(width-1, height-1);
            REQUIRE(lastPixel != nullptr);
            REQUIRE(*pixel == *lastPixel); // All pixels should be same
        }
    }
    
    TIMED_SECTION("ARGBPixmap performance baselines", "Plot operation performance") {
        ARGBPixmap pixmap(1024, 1024);
        const int numPlots = 10000;
        
        // Generate random plot positions
        std::random_device rd;
        std::mt19937 gen(rd());
        std::uniform_int_distribution<int> xDist(0, 1023);
        std::uniform_int_distribution<int> yDist(0, 1023);
        std::uniform_int_distribution<uint32_t> colorDist(0, 0xFFFFFFFF);
        
        std::vector<std::tuple<int, int, uint32_t>> plotData;
        for (int i = 0; i < numPlots; i++) {
            plotData.emplace_back(xDist(gen), yDist(gen), colorDist(gen));
        }
        
        PerformanceTimer timer;
        timer.Start();
        
        for (auto [x, y, color] : plotData) {
            pixmap.Plot(x, y, color);
        }
        
        double plotTime = timer.ElapsedMilliseconds();
        double plotsPerMs = numPlots / plotTime;
        
        INFO("Plot " << numPlots << " pixels: " << plotTime << "ms (" << plotsPerMs << " plots/ms)");
        
        // Performance is recorded automatically - no hard throughput requirements
    }
}

TEST_CASE("BigEndianIStream performance baselines", "[performance][stream]") {
    START_TIMER("BigEndianIStream performance baselines");
    TIMED_SECTION("BigEndianIStream performance baselines", "Byte-by-byte reading baseline") {
        const int dataSize = 100000; // 100KB
        std::string testData(dataSize, 'A');
        
        // Add some variety to prevent optimization
        for (int i = 1000; i < dataSize; i += 1000) {
            testData[i] = 'M';
        }
        
        std::istringstream iss(testData);
        BigEndianIStream stream(iss);
        
        PerformanceTimer timer;
        timer.Start();
        
        // Read all bytes one by one
        std::vector<uint8_t> result;
        result.reserve(dataSize);
        
        for (int i = 0; i < dataSize; i++) {
            result.push_back(stream.Read<uint8_t>());
        }
        
        double readTime = timer.ElapsedMilliseconds();
        double bytesPerMs = dataSize / readTime;
        
        INFO("Byte-by-byte read " << dataSize << " bytes: " << readTime << "ms (" 
             << (bytesPerMs/1000.0) << "K bytes/ms)");
        
        // Verify correctness
        REQUIRE(result.size() == dataSize);
        REQUIRE(result[0] == 'A');
        REQUIRE(result[1000] == 'M');
        
        // Performance is recorded automatically - no hard throughput requirements
    }
    
    TIMED_SECTION("BigEndianIStream performance baselines", "ReadBulk performance comparison") {
        const int dataSize = 100000; // 100KB
        std::string testData(dataSize, 'B');
        
        std::istringstream iss(testData);
        BigEndianIStream stream(iss);
        
        PerformanceTimer timer;
        timer.Start();
        
        // Use bulk read
        std::vector<uint8_t> result(dataSize);
        stream.ReadBulk(result.data(), dataSize);
        
        double bulkTime = timer.ElapsedMilliseconds();
        double bytesPerMs = dataSize / bulkTime;
        
        INFO("Bulk read " << dataSize << " bytes: " << bulkTime << "ms (" 
             << (bytesPerMs/1000.0) << "K bytes/ms)");
        
        // Verify correctness
        REQUIRE(result[0] == 'B');
        REQUIRE(result[dataSize-1] == 'B');
        
        // Performance is recorded automatically - no hard throughput requirements
    }
    
    TIMED_SECTION("BigEndianIStream performance baselines", "Mixed read operations performance") {
        std::vector<uint8_t> testData;
        
        // Create test data with mixed content: headers + bulk data
        for (int i = 0; i < 1000; i++) {
            // Add "header" data (uint32_t values)
            uint32_t headerVal = 0x12345678 + i;
            testData.push_back((headerVal >> 24) & 0xFF);
            testData.push_back((headerVal >> 16) & 0xFF);
            testData.push_back((headerVal >> 8) & 0xFF);
            testData.push_back(headerVal & 0xFF);
            
            // Add bulk data
            for (int j = 0; j < 100; j++) {
                testData.push_back(static_cast<uint8_t>(i + j));
            }
        }
        
        std::string dataString(reinterpret_cast<char*>(testData.data()), testData.size());
        std::istringstream iss(dataString);
        BigEndianIStream stream(iss);
        
        PerformanceTimer timer;
        timer.Start();
        
        // Simulate typical PICT parsing pattern: read headers, then bulk data
        for (int i = 0; i < 1000; i++) {
            // Read header
            uint32_t header = stream.Read<uint32_t>();
            REQUIRE(header == (0x12345678u + i));
            
            // Read bulk data
            std::vector<uint8_t> bulkData(100);
            stream.ReadBulk(bulkData.data(), 100);
            
            // Verify bulk data
            REQUIRE(bulkData[0] == static_cast<uint8_t>(i));
            REQUIRE(bulkData[99] == static_cast<uint8_t>(i + 99));
        }
        
        double totalTime = timer.ElapsedMilliseconds();
        double bytesPerMs = testData.size() / totalTime;
        
        INFO("Mixed operations on " << testData.size() << " bytes: " << totalTime << "ms ("
             << (bytesPerMs/1000.0) << "K bytes/ms)");
        
        // Performance is recorded automatically - no hard throughput requirements
    }
}

TEST_CASE("PICT loading performance benchmarks", "[performance][pict]") {
    START_TIMER("PICT loading performance benchmarks");
    TIMED_SECTION("PICT loading performance benchmarks", "Synthetic PICT loading performance") {
        // Create synthetic PICT data for consistent benchmarking
        const std::vector<std::pair<int, int>> testSizes = {
            {64, 64},     // Small - 16KB
            {256, 256},   // Medium - 256KB  
            {512, 512},   // Large - 1MB
        };
        
        for (auto [width, height] : testSizes) {
            // Generate minimal PICT with actual image data  
            std::string tempPath = PommeTest::GetTemporaryTestDataPath("test_perf_" + std::to_string(width) + "x" + std::to_string(height) + ".pict");
            bool result = PommeTest::GenerateMinimalPlanarPICT(tempPath, width, height);
            REQUIRE(result);
            
            std::ifstream file(tempPath, std::ios::binary);
            REQUIRE(file.is_open());
            
            PerformanceTimer timer;
            timer.Start();
            
            ARGBPixmap pixmap = ReadPICT(file, false);
            
            double loadTime = timer.ElapsedMilliseconds();
            double pixelCount = width * height;
            double pixelsPerMs = pixelCount / loadTime;
            
            INFO("Load " << width << "x" << height << " PICT: " << loadTime << "ms ("
                 << (pixelsPerMs/1000.0) << "K pixels/ms)");
            
            // Verify correctness
            REQUIRE(pixmap.width == width);
            REQUIRE(pixmap.height == height);
            
            // Performance baseline - this establishes current performance
            // The 25-second loading issue suggests very poor performance for large images
            if (width <= 256) {
                REQUIRE(loadTime < 300.0); // Small images should load quickly
            }
            
            // Clean up
            std::remove(tempPath.c_str());
        }
    }
    
    TIMED_SECTION("PICT loading performance benchmarks", "PICT format comparison benchmark") {
        // Compare different PICT formats to identify bottlenecks
        const int size = 128; // Keep reasonable for testing
        
        // Test planar format (current implementation)
        std::string planarPath = PommeTest::GetTemporaryTestDataPath("test_planar.pict");
        bool planarResult = PommeTest::GenerateMinimalPlanarPICT(planarPath, size, size);
        REQUIRE(planarResult);
        
        PerformanceTimer timer;
        
        // Benchmark planar PICT loading
        std::ifstream planarFile(planarPath, std::ios::binary);
        REQUIRE(planarFile.is_open());
        
        timer.Start();
        ARGBPixmap planarPixmap = ReadPICT(planarFile, false);
        double planarTime = timer.ElapsedMilliseconds();
        
        INFO("Planar PICT " << size << "x" << size << ": " << planarTime << "ms");
        
        REQUIRE(planarPixmap.width == size);
        REQUIRE(planarPixmap.height == size);
        
        // Clean up
        std::remove(planarPath.c_str());
        
        // Performance expectation: should be reasonable for small images
        REQUIRE(planarTime < 150.0); // 128x128 should load in under 150ms
    }
}

TEST_CASE("Memory allocation performance", "[performance][memory]") {
    START_TIMER("Memory allocation performance");
    TIMED_SECTION("Memory allocation performance", "Large memory allocation patterns") {
        const std::vector<size_t> allocSizes = {
            1024 * 1024,      // 1MB
            4 * 1024 * 1024,  // 4MB  
            16 * 1024 * 1024, // 16MB
        };
        
        for (size_t allocSize : allocSizes) {
            PerformanceTimer timer;
            
            // Test vector allocation (what ARGBPixmap uses)
            timer.Start();
            std::vector<uint8_t> testAlloc(allocSize);
            double allocTime = timer.ElapsedMilliseconds();
            
            // Fill with test pattern to ensure allocation is real
            timer.Start();
            std::fill(testAlloc.begin(), testAlloc.end(), 0xAA);
            double fillTime = timer.ElapsedMilliseconds();
            
            INFO("Allocate " << (allocSize/1024/1024) << "MB: " << allocTime << "ms, "
                 << "Fill: " << fillTime << "ms");
            
            // Performance requirement: allocation should be reasonable (machine-dependent)
            // Relaxed threshold to account for system load and modern security features
            REQUIRE(allocTime < 450.0); // Should allocate large blocks in reasonable time
            
            // Verify allocation worked
            REQUIRE(testAlloc[0] == 0xAA);
            REQUIRE(testAlloc[allocSize-1] == 0xAA);
        }
    }
    
    TIMED_SECTION("Memory allocation performance", "push_back vs bulk initialization performance") {
        const int pixelCount = 512 * 512; // 1M bytes total
        
        // Test push_back approach (current ARGBPixmap Fill implementation)
        PerformanceTimer timer;
        std::vector<uint8_t> pushBackVector;
        pushBackVector.reserve(pixelCount * 4);
        
        timer.Start();
        for (int i = 0; i < pixelCount; i++) {
            pushBackVector.push_back(255); // Alpha
            pushBackVector.push_back(128); // Red
            pushBackVector.push_back(64);  // Green
            pushBackVector.push_back(32);  // Blue
        }
        double pushBackTime = timer.ElapsedMilliseconds();
        
        // Test bulk approach (potential optimization)
        std::vector<uint8_t> bulkVector(pixelCount * 4);
        
        timer.Start();
        for (int i = 0; i < pixelCount; i++) {
            bulkVector[i * 4 + 0] = 255; // Alpha
            bulkVector[i * 4 + 1] = 128; // Red
            bulkVector[i * 4 + 2] = 64;  // Green
            bulkVector[i * 4 + 3] = 32;  // Blue
        }
        double bulkTime = timer.ElapsedMilliseconds();
        
        const double slowerTime = pushBackTime > bulkTime ? pushBackTime : bulkTime;
        const double fasterTime = pushBackTime < bulkTime ? pushBackTime : bulkTime;
        const double relativeGap = slowerTime / fasterTime;
        const char* fasterApproach = pushBackTime < bulkTime ? "push_back" : "bulk assignment";
        
        INFO("push_back approach: " << pushBackTime << "ms");
        INFO("Bulk assignment: " << bulkTime << "ms");
        INFO("Faster approach: " << fasterApproach);
        INFO("Relative gap (slower/faster): " << relativeGap << "x");
        
        // Both strategies are implementation-dependent across architectures and toolchains.
        // Keep this test as a regression guard for extreme slowdowns instead of requiring
        // one approach to always beat the other.
        REQUIRE(pushBackTime > 0.0);
        REQUIRE(bulkTime > 0.0);
        REQUIRE(slowerTime < 600.0);
        
        // Verify correctness
        REQUIRE(pushBackVector.size() == pixelCount * 4);
        REQUIRE(bulkVector.size() == pixelCount * 4);
        REQUIRE(pushBackVector[0] == bulkVector[0]);
        REQUIRE(pushBackVector[pixelCount * 4 - 1] == bulkVector[pixelCount * 4 - 1]);
    }
}
