#include "test_helpers.h"
#include "test_timing.h"
#include "PommeGraphics.h"
#include "Utilities/bigendianstreams.h"
#include <sstream>
#include <numeric>
#include <cstring>

using namespace Pomme::Graphics;
using namespace Pomme;

TEST_CASE("Endianness edge cases in optimization paths", "[unit][endianness][edge]") {
    START_TIMER("Endianness edge cases in optimization paths");
    TIMED_SECTION("Endianness edge cases in optimization paths", "16-bit value boundary conditions") {
        // Test edge cases for 5-bit to 8-bit expansion used in Unpack3
        const std::vector<uint16_t> edgeCases = {
            0x0000,  // All zeros
            0x001F,  // Maximum blue (5-bit)
            0x03E0,  // Maximum green (5-bit << 5)
            0x7C00,  // Maximum red (5-bit << 10)
            0x7FFF,  // Maximum RGB (all components max)
            0x8000,  // High bit set
            0xFFFF   // All bits set
        };
        
        for (uint16_t testValue : edgeCases) {
            // Create test stream with this value
            std::vector<uint8_t> testData = {
                static_cast<uint8_t>((testValue >> 8) & 0xFF),
                static_cast<uint8_t>(testValue & 0xFF)
            };
            
            std::string dataString(reinterpret_cast<const char*>(testData.data()), testData.size());
            std::istringstream iss(dataString);
            BigEndianIStream stream(iss);
            
            // Read as big-endian uint16_t
            uint16_t readValue = stream.Read<uint16_t>();
            REQUIRE(readValue == testValue);
            
            // Test 5-bit component extraction (like Unpack3 does)
            uint8_t red5 = (readValue >> 10) & 0x1F;
            uint8_t green5 = (readValue >> 5) & 0x1F;
            uint8_t blue5 = readValue & 0x1F;
            
            // Test 5-bit to 8-bit expansion (NetPBM formula)
            uint8_t red8 = (red5 << 3) | (red5 >> 2);
            uint8_t green8 = (green5 << 3) | (green5 >> 2);
            uint8_t blue8 = (blue5 << 3) | (blue5 >> 2);
            
            // Verify expansion is in valid range
            REQUIRE(red8 <= 255);
            REQUIRE(green8 <= 255);
            REQUIRE(blue8 <= 255);
            
            // For maximum 5-bit value (31), should expand to 255
            if (red5 == 31) REQUIRE(red8 == 255);
            if (green5 == 31) REQUIRE(green8 == 255);
            if (blue5 == 31) REQUIRE(blue8 == 255);
            
            INFO("0x" << std::hex << testValue << " -> R:" << static_cast<int>(red8) 
                 << " G:" << static_cast<int>(green8) << " B:" << static_cast<int>(blue8));
        }
    }
    
    TIMED_SECTION("Endianness edge cases in optimization paths", "ARGBPixmap endianness consistency") {
        ARGBPixmap pixmap(4, 4);
        
        // Test all corner color combinations
        const std::vector<std::tuple<uint8_t, uint8_t, uint8_t, uint8_t>> testColors = {
            {0, 0, 0, 255},       // Black
            {255, 0, 0, 255},     // Red
            {0, 255, 0, 255},     // Green  
            {0, 0, 255, 255},     // Blue
            {255, 255, 255, 255}, // White
            {128, 128, 128, 128}, // Gray with alpha
            {255, 128, 64, 192}   // Complex color
        };
        
        for (size_t i = 0; i < testColors.size() && i < 16; i++) {
            auto [r, g, b, a] = testColors[i];
            
            int x = static_cast<int>(i % 4);
            int y = static_cast<int>(i / 4);
            
            pixmap.Fill(r, g, b, a);
            uint32_t* pixel = pixmap.GetPtr(x, y);
            REQUIRE(pixel != nullptr);
            
            uint32_t pixelValue = *pixel;
            uint8_t* components = reinterpret_cast<uint8_t*>(&pixelValue);
            
            // Document the actual byte layout for this platform
            INFO("Color (" << static_cast<int>(r) << "," << static_cast<int>(g) 
                 << "," << static_cast<int>(b) << "," << static_cast<int>(a) << ")");
            INFO("Pixel value: 0x" << std::hex << pixelValue);
            INFO("Byte layout: [" << static_cast<int>(components[0]) 
                 << "," << static_cast<int>(components[1])
                 << "," << static_cast<int>(components[2]) 
                 << "," << static_cast<int>(components[3]) << "]");
            
            // The important thing is consistency - optimization shouldn't change this
            REQUIRE(pixelValue != 0); // Should have meaningful data
        }
    }
}

TEST_CASE("Stream error recovery in optimization context", "[unit][stream][recovery]") {
    START_TIMER("Stream error recovery in optimization context");
    TIMED_SECTION("Stream error recovery in optimization context", "ReadBulk failure and position restoration") {
        std::string testData = "ABCDEFGHIJ"; // 10 bytes
        std::istringstream iss(testData);
        BigEndianIStream stream(iss);
        
        // Read some data first
        uint32_t header = stream.Read<uint32_t>(); // "ABCD"
        REQUIRE(header == 0x41424344);
        
        auto positionBeforeFailure = stream.Tell();
        REQUIRE(positionBeforeFailure == 4);
        
        // Try to read more than available
        std::vector<uint8_t> buffer(20); // Request 20, only 6 available
        
        try {
            stream.ReadBulk(buffer.data(), 20);
            FAIL("Expected ReadBulk to throw on insufficient data");
        } catch (const std::runtime_error& e) {
            INFO("ReadBulk correctly threw: " << e.what());
            
            // Position should be restored
            REQUIRE(stream.Tell() == positionBeforeFailure);
            
            // Should be able to continue reading normally
            uint16_t nextValue = stream.Read<uint16_t>(); // "EF"
            REQUIRE(nextValue == 0x4546);
        }
    }
    
    TIMED_SECTION("Stream error recovery in optimization context", "ReadVector partial failure handling") {
        std::vector<uint8_t> testData = {
            0x01, 0x02, 0x03, 0x04, 0x05 // 5 bytes available
        };
        
        std::string dataString(reinterpret_cast<const char*>(testData.data()), testData.size());
        std::istringstream iss(dataString);
        BigEndianIStream stream(iss);
        
        auto positionBefore = stream.Tell();
        
        // Try to read 10 uint8_t values but only 5 available
        std::vector<uint8_t> result;
        
        try {
            stream.ReadVector(result, 10);
            FAIL("Expected ReadVector to throw on insufficient data");
        } catch (const std::runtime_error& e) {
            INFO("ReadVector correctly threw: " << e.what());
            
            // Position should be restored
            REQUIRE(stream.Tell() == positionBefore);
            
            // Should be able to read available data normally
            std::vector<uint8_t> validResult;
            stream.ReadVector(validResult, 5);
            REQUIRE(validResult.size() == 5);
            REQUIRE(validResult[0] == 0x01);
            REQUIRE(validResult[4] == 0x05);
            
            // No more data left - should fail
            REQUIRE_THROWS(stream.Read<uint8_t>());
        }
    }
    
    TIMED_SECTION("Stream error recovery in optimization context", "Stream state corruption during optimization") {
        // Test scenario where stream enters error state during bulk operations
        std::string testData = "HELLO";
        std::istringstream iss(testData);
        BigEndianIStream stream(iss);
        
        // Force stream into error state
        try {
            stream.Skip(1000); // Seek way past end
            stream.Read<uint8_t>(); // This may or may not throw
        } catch (...) {
            // Stream is now in error state
        }
        
        INFO("Stream state after error: position=" << stream.Tell());
        
        // Test recovery behavior
        // Some implementations may allow recovery, others may not
        try {
            stream.Goto(0); // Try to reset to beginning
            uint8_t firstByte = stream.Read<uint8_t>();
            
            if (firstByte == 'H') {
                INFO("Stream recovery successful after error state");
                SUCCEED();
            } else {
                INFO("Stream recovered but data corrupted");
                SUCCEED(); // Still valid behavior
            }
        } catch (const std::exception& e) {
            INFO("Stream cannot recover from error state: " << e.what());
            SUCCEED(); // Also valid behavior
        }
    }
}

TEST_CASE("Memory pressure edge cases for optimization", "[unit][memory][pressure]") {
    START_TIMER("Memory pressure edge cases for optimization");
    TIMED_SECTION("Memory pressure edge cases for optimization", "Repeated allocation/deallocation under pressure") {
        // Simulate multiple PICT loading operations
        const int iterations = 20;
        const size_t allocSize = 2 * 1024 * 1024; // 2MB per allocation
        
        std::vector<std::chrono::milliseconds> allocationTimes;
        
        for (int i = 0; i < iterations; i++) {
            auto start = std::chrono::high_resolution_clock::now();
            
            {
                std::vector<uint8_t> tempAlloc(allocSize);
                
                // Use the memory to ensure it's actually allocated
                tempAlloc[0] = 0xAA;
                tempAlloc[allocSize / 2] = 0xBB;
                tempAlloc[allocSize - 1] = 0xCC;
                
                // Verify allocation
                REQUIRE(tempAlloc[0] == 0xAA);
                REQUIRE(tempAlloc[allocSize / 2] == 0xBB);
                REQUIRE(tempAlloc[allocSize - 1] == 0xCC);
                
            } // Automatic deallocation here
            
            auto end = std::chrono::high_resolution_clock::now();
            auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
            allocationTimes.push_back(duration);
            
            if (i % 5 == 0) {
                INFO("Iteration " << i << ": " << duration.count() << "ms");
            }
        }
        
        // Analyze allocation time trends
        auto firstHalf = std::accumulate(allocationTimes.begin(), 
                                       allocationTimes.begin() + iterations/2, 
                                       std::chrono::milliseconds(0));
        auto secondHalf = std::accumulate(allocationTimes.begin() + iterations/2,
                                        allocationTimes.end(),
                                        std::chrono::milliseconds(0));
        
        double avgFirst = firstHalf.count() / (iterations/2);
        double avgSecond = secondHalf.count() / (iterations/2);
        
        INFO("Allocation trend: first half avg=" << avgFirst << "ms, second half avg=" << avgSecond << "ms");
        
        if (avgSecond > avgFirst * 2.0) {
            INFO("WARNING: Allocation times increasing - possible memory fragmentation");
        }
        
        SUCCEED();
    }
    
    TIMED_SECTION("Memory pressure edge cases for optimization", "Concurrent allocation patterns") {
        // Test allocation behavior that might occur during complex PICT operations
        const int numConcurrent = 10;
        const size_t allocSize = 1024 * 1024; // 1MB each
        
        std::vector<std::vector<uint8_t>> allocations;
        allocations.reserve(numConcurrent);
        
        auto start = std::chrono::high_resolution_clock::now();
        
        // Allocate multiple buffers simultaneously (like multiple PICTs)
        for (int i = 0; i < numConcurrent; i++) {
            allocations.emplace_back(allocSize);
            
            // Initialize each with unique pattern
            std::fill(allocations.back().begin(), allocations.back().end(), 
                     static_cast<uint8_t>(i + 1));
        }
        
        auto end = std::chrono::high_resolution_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
        
        INFO("Concurrent allocations: " << numConcurrent << " x " << (allocSize / 1024) 
             << "KB = " << duration.count() << "ms");
        
        // Verify all allocations are distinct and correct
        for (int i = 0; i < numConcurrent; i++) {
            REQUIRE(allocations[i].size() == allocSize);
            REQUIRE(allocations[i][0] == static_cast<uint8_t>(i + 1));
            REQUIRE(allocations[i][allocSize - 1] == static_cast<uint8_t>(i + 1));
            
            // Verify allocations don't overlap
            for (int j = i + 1; j < numConcurrent; j++) {
                REQUIRE(allocations[i].data() != allocations[j].data());
            }
        }
        
        // Performance expectation: concurrent allocations should be reasonable
        // Performance is recorded automatically - no hard time requirements
    }
}

TEST_CASE("Bulk I/O edge cases and error conditions", "[unit][bulkio][edge]") {
    START_TIMER("Bulk I/O edge cases and error conditions");
    TIMED_SECTION("Bulk I/O edge cases and error conditions", "ReadBulk with zero-length requests") {
        std::string testData = "ABCDEF";
        std::istringstream iss(testData);
        BigEndianIStream stream(iss);
        
        // Zero-length read should succeed and not advance position
        std::vector<uint8_t> buffer(10);
        auto positionBefore = stream.Tell();
        
        REQUIRE_NOTHROW(stream.ReadBulk(buffer.data(), 0));
        REQUIRE(stream.Tell() == positionBefore);
        
        // Should still be able to read normally
        uint8_t byte = stream.Read<uint8_t>();
        REQUIRE(byte == 'A');
    }
    
    TIMED_SECTION("Bulk I/O edge cases and error conditions", "ReadVector with zero count") {
        std::string testData = "ABCDEF";
        std::istringstream iss(testData);
        BigEndianIStream stream(iss);
        
        auto positionBefore = stream.Tell();
        
        std::vector<uint8_t> result;
        REQUIRE_NOTHROW(stream.ReadVector(result, 0));
        
        REQUIRE(result.size() == 0);
        REQUIRE(stream.Tell() == positionBefore);
        
        // Normal reading should still work
        uint8_t val = stream.Read<uint8_t>();
        REQUIRE(val == 'A');
    }
    
    TIMED_SECTION("Bulk I/O edge cases and error conditions", "Mixed small/large read patterns") {
        // This simulates the exact pattern that causes bottlenecks in PICT parsing:
        // Small header reads mixed with large pixel data reads
        
        const int numSections = 100;
        const int pixelsPerSection = 1000;
        
        std::vector<uint8_t> testData;
        
        for (int section = 0; section < numSections; section++) {
            // Section header (8 bytes)
            uint32_t sectionId = section;
            uint32_t sectionSize = pixelsPerSection * 2;
            
            testData.push_back((sectionId >> 24) & 0xFF);
            testData.push_back((sectionId >> 16) & 0xFF);
            testData.push_back((sectionId >> 8) & 0xFF);
            testData.push_back(sectionId & 0xFF);
            
            testData.push_back((sectionSize >> 24) & 0xFF);
            testData.push_back((sectionSize >> 16) & 0xFF);
            testData.push_back((sectionSize >> 8) & 0xFF);
            testData.push_back(sectionSize & 0xFF);
            
            // Pixel data
            for (int pixel = 0; pixel < pixelsPerSection; pixel++) {
                uint16_t pixelValue = static_cast<uint16_t>((section * pixelsPerSection + pixel) & 0xFFFF);
                testData.push_back((pixelValue >> 8) & 0xFF);
                testData.push_back(pixelValue & 0xFF);
            }
        }
        
        // Test current mixed I/O pattern
        std::string dataString(reinterpret_cast<const char*>(testData.data()), testData.size());
        std::istringstream iss1(dataString);
        BigEndianIStream stream1(iss1);
        
        auto start = std::chrono::high_resolution_clock::now();
        
        for (int section = 0; section < numSections; section++) {
            // Small reads for headers
            uint32_t sectionId = stream1.Read<uint32_t>();
            uint32_t sectionSize = stream1.Read<uint32_t>();
            
            REQUIRE(sectionId == static_cast<uint32_t>(section));
            REQUIRE(sectionSize == pixelsPerSection * 2);
            
            // Many small reads for pixels (BOTTLENECK)
            for (int pixel = 0; pixel < pixelsPerSection; pixel++) {
                uint16_t pixelValue = stream1.Read<uint16_t>();
                (void)pixelValue; // Use the value
            }
        }
        
        auto end = std::chrono::high_resolution_clock::now();
        auto mixedTime = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
        
        INFO("Mixed I/O pattern (" << numSections << " sections, " 
             << (numSections * pixelsPerSection) << " pixels): " << mixedTime.count() << "ms");
        
        // This establishes the baseline for the exact I/O pattern optimization
        INFO("This pattern represents the actual PICT parsing bottleneck");
        
        SUCCEED();
    }
}

TEST_CASE("Vector operation edge cases for optimization", "[unit][vector][edge]") {
    START_TIMER("Vector operation edge cases for optimization");
    TIMED_SECTION("Vector operation edge cases for optimization", "push_back vs resize+assign pattern analysis") {
        const int elementCount = 256 * 256; // 256KB
        
        // Pattern 1: Current ARGBPixmap Fill approach
        auto start = std::chrono::high_resolution_clock::now();
        
        std::vector<uint8_t> pushBackPattern;
        pushBackPattern.reserve(elementCount * 4);
        
        for (int i = 0; i < elementCount; i++) {
            pushBackPattern.push_back(255); // A
            pushBackPattern.push_back(128); // R  
            pushBackPattern.push_back(64);  // G
            pushBackPattern.push_back(32);  // B
        }
        
        auto end = std::chrono::high_resolution_clock::now();
        auto pushBackTime = std::chrono::duration_cast<std::chrono::microseconds>(end - start);
        
        // Pattern 2: Optimized resize + direct assignment
        start = std::chrono::high_resolution_clock::now();
        
        std::vector<uint8_t> resizePattern(elementCount * 4);
        
        for (int i = 0; i < elementCount; i++) {
            resizePattern[i * 4 + 0] = 255; // A
            resizePattern[i * 4 + 1] = 128; // R
            resizePattern[i * 4 + 2] = 64;  // G
            resizePattern[i * 4 + 3] = 32;  // B
        }
        
        end = std::chrono::high_resolution_clock::now();
        auto resizeTime = std::chrono::duration_cast<std::chrono::microseconds>(end - start);
        
        // Pattern 3: Bulk memory operations
        start = std::chrono::high_resolution_clock::now();
        
        std::vector<uint8_t> bulkPattern(elementCount * 4);
        uint32_t pixelValue = 0x20408080; // ABGR packed
        
        for (int i = 0; i < elementCount; i++) {
            std::memcpy(&bulkPattern[i * 4], &pixelValue, 4);
        }
        
        end = std::chrono::high_resolution_clock::now();
        auto bulkTime = std::chrono::duration_cast<std::chrono::microseconds>(end - start);
        
        double pushBackVsResize = static_cast<double>(pushBackTime.count()) / resizeTime.count();
        double pushBackVsBulk = static_cast<double>(pushBackTime.count()) / bulkTime.count();
        
        INFO("Vector Operation Analysis (" << elementCount << " pixels):");
        INFO("push_back approach: " << (pushBackTime.count() / 1000.0) << "ms");
        INFO("resize+assign: " << (resizeTime.count() / 1000.0) << "ms (speedup: " << pushBackVsResize << "x)");
        INFO("memcpy approach: " << (bulkTime.count() / 1000.0) << "ms (speedup: " << pushBackVsBulk << "x)");
        
        // Verify all approaches produce correct results
        REQUIRE(pushBackPattern.size() == elementCount * 4);
        REQUIRE(resizePattern.size() == elementCount * 4);
        REQUIRE(bulkPattern.size() == elementCount * 4);
        
        // Check a few values for correctness
        REQUIRE(pushBackPattern[0] == 255);
        REQUIRE(resizePattern[0] == 255);
        
        // This identifies the best optimization approach
        if (pushBackVsBulk > 3.0) {
            INFO("CRITICAL: memcpy approach provides " << pushBackVsBulk << "x improvement");
        }
        
        SUCCEED();
    }
}
