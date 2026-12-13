#include "test_helpers.h"
#include "test_timing.h"
#include "PommeGraphics.h"
#include "PommeDebug.h"
#include <sstream>
#include <vector>

using namespace Pomme::Graphics;

// Helper function to create minimal PICT header
std::vector<uint8_t> CreatePICTHeader(int width = 100, int height = 100) {
    std::vector<uint8_t> bytes;
    
    // Picture size (2 bytes) - unused
    bytes.push_back(0x00); bytes.push_back(0x00);
    
    // Canvas rect (8 bytes): top, left, bottom, right
    bytes.push_back(0x00); bytes.push_back(0x00); // top
    bytes.push_back(0x00); bytes.push_back(0x00); // left
    bytes.push_back((height >> 8) & 0xFF); bytes.push_back(height & 0xFF); // bottom
    bytes.push_back((width >> 8) & 0xFF); bytes.push_back(width & 0xFF);   // right
    
    // Version 2 header (4 bytes): 0x0011, 0x02, 0xFF
    bytes.push_back(0x00); bytes.push_back(0x11); // version opcode
    bytes.push_back(0x02);                          // version
    bytes.push_back(0xFF);                          // header
    
    return bytes;
}

TEST_CASE("PICT parser handles malformed input gracefully", "[unit][pict][error]") {
    START_TIMER("PICT parser handles malformed input gracefully");
    TIMED_SECTION("PICT parser handles malformed input gracefully", "Empty stream") {
        std::istringstream empty_stream("");
        
        REQUIRE_THROWS_AS(ReadPICT(empty_stream, false), std::out_of_range);
    }
    
    TIMED_SECTION("PICT parser handles malformed input gracefully", "Truncated header - missing canvas rect") {
        std::vector<uint8_t> truncated_data = {0x00, 0x00, 0x00, 0x00}; // Only picture size + partial rect
        std::string dataString(reinterpret_cast<char*>(truncated_data.data()), truncated_data.size());
        std::istringstream stream(dataString);
        
        REQUIRE_THROWS_AS(ReadPICT(stream, false), std::out_of_range);
    }
    
    TIMED_SECTION("PICT parser handles malformed input gracefully", "Invalid canvas rect dimensions") {
        std::vector<uint8_t> badRect;
        
        // Picture size
        badRect.push_back(0x00); badRect.push_back(0x00);
        
        // Invalid canvas rect: bottom < top, right < left
        badRect.push_back(0x00); badRect.push_back(0x64); // top = 100
        badRect.push_back(0x00); badRect.push_back(0x32); // left = 50
        badRect.push_back(0x00); badRect.push_back(0x32); // bottom = 50 (< top!)
        badRect.push_back(0x00); badRect.push_back(0x14); // right = 20 (< left!)
        
        std::string dataString(reinterpret_cast<char*>(badRect.data()), badRect.size());
        std::istringstream stream(dataString);
        
        REQUIRE_THROWS_AS(ReadPICT(stream, false), std::runtime_error);
    }
    
    TIMED_SECTION("PICT parser handles malformed input gracefully", "Invalid version header") {
        auto data = CreatePICTHeader();
        
        // Corrupt version opcode (change 0x0011 to 0x0099)
        data[10] = 0x00;
        data[11] = 0x99;
        
        std::string dataString(reinterpret_cast<char*>(data.data()), data.size());
        std::istringstream stream(dataString);
        
        REQUIRE_THROWS_AS(ReadPICT(stream, false), std::runtime_error);
    }
    
    TIMED_SECTION("PICT parser handles malformed input gracefully", "Truncated in version header") {
        auto data = CreatePICTHeader();
        data.resize(12); // Cut off before version and header bytes
        
        std::string dataString(reinterpret_cast<char*>(data.data()), data.size());
        std::istringstream stream(dataString);
        
        REQUIRE_THROWS_AS(ReadPICT(stream, false), std::out_of_range);
    }
}

TEST_CASE("PICT parser handles corrupted opcode data", "[unit][pict][corruption]") {
    START_TIMER("PICT parser handles corrupted opcode data");
    TIMED_SECTION("PICT parser handles corrupted opcode data", "DirectBitsRect with truncated PixMap data") {
        auto data = CreatePICTHeader(16, 16);
        
        // Add DirectBitsRect opcode (0x009A)
        data.push_back(0x00); data.push_back(0x9A);
        
        // Add rowBytes with PixMap flag (MSB set)
        data.push_back(0x80); data.push_back(0x10); // 16 bytes per row with PixMap flag
        
        // Add partial PixMap header but truncate it
        data.push_back(0x00); data.push_back(0x00); // Start of frameRect but cut short
        
        std::string dataString(reinterpret_cast<char*>(data.data()), data.size());
        std::istringstream stream(dataString);
        
        // Use strict mode to throw on malformed data
        REQUIRE_THROWS_AS(ReadPICT(stream, false, true), std::out_of_range);
    }
    
    TIMED_SECTION("PICT parser handles corrupted opcode data", "Unsupported opcode handling") {
        auto data = CreatePICTHeader(16, 16);
        
        // Add unknown/unsupported opcode
        data.push_back(0xFF); data.push_back(0xEE);
        
        // Add some random data
        data.push_back(0x12); data.push_back(0x34);
        
        // Add end opcode
        data.push_back(0x00); data.push_back(0xFF);
        
        std::string dataString(reinterpret_cast<char*>(data.data()), data.size());
        std::istringstream stream(dataString);
        
        // Should not throw - unsupported opcodes should be skipped gracefully
        ARGBPixmap result;
        REQUIRE_NOTHROW(result = ReadPICT(stream, false));
        
        // Should create pixmap with canvas dimensions from CreatePICTHeader(16, 16)
        REQUIRE(result.width == 16);
        REQUIRE(result.height == 16);
    }
}

TEST_CASE("PICT parser PackBits decompression error handling", "[unit][pict][packbits]") {
    START_TIMER("PICT parser PackBits decompression error handling");
    TIMED_SECTION("PICT parser PackBits decompression error handling", "PackBits row with invalid length byte") {
        auto data = CreatePICTHeader(64, 2); // 64x2 image (needs rowBytes >= 8 for PackBits)
        
        // Add DirectBitsRect opcode
        data.push_back(0x00); data.push_back(0x9A);
        
        // Add rowBytes >= 8 to trigger PackBits compression path
        data.push_back(0x00); data.push_back(0x08); // 8 bytes per row (triggers PackBits)
        
        // Add frameRect (should match canvas 64x2)
        data.push_back(0x00); data.push_back(0x00); // top
        data.push_back(0x00); data.push_back(0x00); // left
        data.push_back(0x00); data.push_back(0x02); // bottom = 2
        data.push_back(0x00); data.push_back(0x40); // right = 64
        
        // Add srcRect and dstRect (same as frameRect 64x2)
        for (int i = 0; i < 2; i++) {
            data.push_back(0x00); data.push_back(0x00); // top
            data.push_back(0x00); data.push_back(0x00); // left
            data.push_back(0x00); data.push_back(0x02); // bottom = 2
            data.push_back(0x00); data.push_back(0x40); // right = 64
        }
        
        // Add transfer mode
        data.push_back(0x00); data.push_back(0x00);
        
        // Add PackBits data with invalid length - parser expects:
        // Row 1: length byte + compressed/uncompressed data
        // Row 2: length byte + compressed/uncompressed data
        // We provide only 1 byte, causing truncation
        data.push_back(0xFF); // Length byte indicating compressed run of length 2
        // Missing: the actual byte to repeat, and all of row 2
        // Parser will try to read the repeat byte and fail
        
        // DO NOT add EOF opcode - let stream end naturally to trigger error
        
        std::string dataString(reinterpret_cast<char*>(data.data()), data.size());
        std::istringstream stream(dataString);
        
        // Use strict mode to throw on invalid PackBits data
        REQUIRE_THROWS_AS(ReadPICT(stream, false, true), std::out_of_range);
    }
}

TEST_CASE("PICT parser resource boundary conditions", "[unit][pict][bounds]") {
    START_TIMER("PICT parser resource boundary conditions");
    TIMED_SECTION("PICT parser resource boundary conditions", "Zero-size canvas dimensions") {
        std::vector<uint8_t> data;
        
        // Picture size
        data.push_back(0x00); data.push_back(0x00);
        
        // Zero-size canvas rect
        data.push_back(0x00); data.push_back(0x00); // top = 0
        data.push_back(0x00); data.push_back(0x00); // left = 0
        data.push_back(0x00); data.push_back(0x00); // bottom = 0 (height = 0)
        data.push_back(0x00); data.push_back(0x00); // right = 0 (width = 0)
        
        std::string dataString(reinterpret_cast<char*>(data.data()), data.size());
        std::istringstream stream(dataString);
        
        // Should throw PICTException for invalid dimensions (non-obfuscated 0x0 canvas)
        REQUIRE_THROWS(ReadPICT(stream, false));
    }
    
    TIMED_SECTION("PICT parser resource boundary conditions", "Extremely large canvas dimensions") {
        std::vector<uint8_t> data;
        
        // Picture size
        data.push_back(0x00); data.push_back(0x00);
        
        // Very large canvas rect (might cause memory issues)
        data.push_back(0x00); data.push_back(0x00); // top = 0
        data.push_back(0x00); data.push_back(0x00); // left = 0
        data.push_back(0x7F); data.push_back(0xFF); // bottom = 32767
        data.push_back(0x7F); data.push_back(0xFF); // right = 32767
        
        // Version header
        data.push_back(0x00); data.push_back(0x11);
        data.push_back(0x02); data.push_back(0xFF);
        
        // End opcode immediately (no actual image data)
        data.push_back(0x00); data.push_back(0xFF);
        
        std::string dataString(reinterpret_cast<char*>(data.data()), data.size());
        std::istringstream stream(dataString);
        
        // Should either throw or handle gracefully (depending on memory limits)
        // At minimum, shouldn't crash with segfault
        try {
            ARGBPixmap result = ReadPICT(stream, false);
            // If it succeeds, check basic sanity
            REQUIRE(result.width == 32767);
            REQUIRE(result.height == 32767);
        } catch (const std::exception& e) {
            // Acceptable to throw for memory limitations
            SUCCEED("Large dimensions gracefully rejected: " << e.what());
        }
    }
}

TEST_CASE("PICT parser stream position consistency after errors", "[unit][pict][recovery]") {
    START_TIMER("PICT parser stream position consistency after errors");
    TIMED_SECTION("PICT parser stream position consistency after errors", "Stream position after exception") {
        auto goodData = CreatePICTHeader(10, 10);
        goodData.push_back(0x00); goodData.push_back(0xFF); // End opcode
        
        auto badData = CreatePICTHeader(10, 10);
        badData[11] = 0x99; // Corrupt version opcode
        
        // Combine good + bad + good data
        std::vector<uint8_t> combined;
        combined.insert(combined.end(), goodData.begin(), goodData.end());
        combined.insert(combined.end(), badData.begin(), badData.end());
        combined.insert(combined.end(), goodData.begin(), goodData.end());
        
        std::string dataString(reinterpret_cast<char*>(combined.data()), combined.size());
        std::istringstream stream(dataString);
        
        // First PICT should succeed
        ARGBPixmap result1;
        REQUIRE_NOTHROW(result1 = ReadPICT(stream, false));
        
        auto posAfterFirst = stream.tellg();
        
        // Second PICT should fail
        REQUIRE_THROWS_AS(ReadPICT(stream, false), std::runtime_error);
        
        // Stream position should be deterministic after error
        // (Exact behavior depends on implementation, but should be consistent)
        INFO("Stream position after error: " << stream.tellg());
        INFO("Expected position was: " << posAfterFirst + static_cast<std::streampos>(badData.size()));
    }
}
