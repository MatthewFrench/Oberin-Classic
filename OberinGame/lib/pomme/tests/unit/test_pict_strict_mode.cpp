#include "test_helpers.h"
#include "test_timing.h"
#include "PommeGraphics.h"
#include <sstream>
#include <vector>

using namespace Pomme::Graphics;

// Helper to create minimal valid PICT header
static std::vector<uint8_t> CreatePICTHeader(int width = 100, int height = 100) {
    std::vector<uint8_t> bytes;
    
    bytes.push_back(0x00); bytes.push_back(0x00); // Picture size
    
    // Canvas rect
    bytes.push_back(0x00); bytes.push_back(0x00); // top
    bytes.push_back(0x00); bytes.push_back(0x00); // left
    bytes.push_back((height >> 8) & 0xFF); bytes.push_back(height & 0xFF); // bottom
    bytes.push_back((width >> 8) & 0xFF); bytes.push_back(width & 0xFF);   // right
    
    // Version 2 header
    bytes.push_back(0x00); bytes.push_back(0x11); // version opcode
    bytes.push_back(0x02);                         // version
    bytes.push_back(0xFF);                         // header end
    
    return bytes;
}

TEST_CASE("PICT strict mode throws on malformed data", "[unit][pict][strict]") {
    START_TIMER("PICT strict mode throws on malformed data");
    TIMED_SECTION("PICT strict mode throws on malformed data", "Empty stream - strict mode") {
        std::istringstream empty_stream("");
        
        // Strict mode: Should throw on empty stream
        REQUIRE_THROWS_AS(ReadPICT(empty_stream, false, true), std::out_of_range);
    }
    
    TIMED_SECTION("PICT strict mode throws on malformed data", "Empty stream - graceful mode") {
        std::istringstream empty_stream("");
        
        // Graceful mode: May still throw on completely invalid data
        // (empty stream has no valid header at all)
        REQUIRE_THROWS(ReadPICT(empty_stream, false, false));
    }
    
    TIMED_SECTION("PICT strict mode throws on malformed data", "Truncated PixMap data - strict mode") {
        auto data = CreatePICTHeader(16, 16);
        
        // Add DirectBitsRect opcode
        data.push_back(0x00); data.push_back(0x9A);
        
        // Add rowBytes with PixMap flag
        data.push_back(0x80); data.push_back(0x10);
        
        // Add only 2 bytes of PixMap header (should be ~40+ bytes)
        data.push_back(0x00); data.push_back(0x00);
        
        std::string dataString(reinterpret_cast<char*>(data.data()), data.size());
        std::istringstream stream(dataString);
        
        // Strict mode: Must throw on truncated data
        REQUIRE_THROWS_AS(ReadPICT(stream, false, true), std::out_of_range);
    }
    
    TIMED_SECTION("PICT strict mode throws on malformed data", "Truncated PixMap data - graceful mode") {
        auto data = CreatePICTHeader(16, 16);
        
        // Add DirectBitsRect opcode
        data.push_back(0x00); data.push_back(0x9A);
        
        // Add rowBytes with PixMap flag
        data.push_back(0x80); data.push_back(0x10);
        
        // Add only 2 bytes (truncated)
        data.push_back(0x00); data.push_back(0x00);
        
        std::string dataString(reinterpret_cast<char*>(data.data()), data.size());
        std::istringstream stream(dataString);
        
        // Graceful mode: Should return partial result without throwing
        ARGBPixmap result;
        REQUIRE_NOTHROW(result = ReadPICT(stream, false, false));
        
        // Should have canvas dimensions even if pixel data failed
        REQUIRE(result.width == 16);
        REQUIRE(result.height == 16);
    }
    
    TIMED_SECTION("PICT strict mode throws on malformed data", "Invalid PackBits data - strict mode") {
        auto data = CreatePICTHeader(4, 2);
        
        // Add DirectBitsRect opcode
        data.push_back(0x00); data.push_back(0x9A);
        
        // Add rowBytes (bitmap, no PixMap flag)
        data.push_back(0x00); data.push_back(0x04);
        
        // Add frameRect matching canvas
        data.push_back(0x00); data.push_back(0x00); // top
        data.push_back(0x00); data.push_back(0x00); // left
        data.push_back(0x00); data.push_back(0x02); // bottom
        data.push_back(0x00); data.push_back(0x04); // right
        
        // Add srcRect and dstRect
        for (int i = 0; i < 2; i++) {
            data.push_back(0x00); data.push_back(0x00); // top
            data.push_back(0x00); data.push_back(0x00); // left
            data.push_back(0x00); data.push_back(0x02); // bottom
            data.push_back(0x00); data.push_back(0x04); // right
        }
        
        // Add transfer mode
        data.push_back(0x00); data.push_back(0x00);
        
        // Add invalid PackBits data (length byte without following data)
        data.push_back(0xFF);
        
        // No end opcode - will hit EOF
        
        std::string dataString(reinterpret_cast<char*>(data.data()), data.size());
        std::istringstream stream(dataString);
        
        // Strict mode: Should throw on invalid compressed data
        REQUIRE_THROWS_AS(ReadPICT(stream, false, true), std::out_of_range);
    }
    
    TIMED_SECTION("PICT strict mode throws on malformed data", "Invalid PackBits data - graceful mode") {
        auto data = CreatePICTHeader(4, 2);
        
        // Add DirectBitsRect opcode
        data.push_back(0x00); data.push_back(0x9A);
        
        // Add rowBytes (bitmap)
        data.push_back(0x00); data.push_back(0x04);
        
        // Add frameRect
        data.push_back(0x00); data.push_back(0x00); // top
        data.push_back(0x00); data.push_back(0x00); // left
        data.push_back(0x00); data.push_back(0x02); // bottom
        data.push_back(0x00); data.push_back(0x04); // right
        
        // Add srcRect and dstRect
        for (int i = 0; i < 2; i++) {
            data.push_back(0x00); data.push_back(0x00);
            data.push_back(0x00); data.push_back(0x00);
            data.push_back(0x00); data.push_back(0x02);
            data.push_back(0x00); data.push_back(0x04);
        }
        
        // Add transfer mode
        data.push_back(0x00); data.push_back(0x00);
        
        // Invalid PackBits data
        data.push_back(0xFF);
        
        std::string dataString(reinterpret_cast<char*>(data.data()), data.size());
        std::istringstream stream(dataString);
        
        // Graceful mode: Should handle gracefully and return white canvas
        ARGBPixmap result;
        REQUIRE_NOTHROW(result = ReadPICT(stream, false, false));
        
        // Should have valid dimensions
        REQUIRE(result.width == 4);
        REQUIRE(result.height == 2);
    }
    
    TIMED_SECTION("PICT strict mode throws on malformed data", "Missing EOF opcode - strict mode") {
        auto data = CreatePICTHeader(8, 8);
        
        // Add some valid opcodes but no EOF
        data.push_back(0x00); data.push_back(0x01); // Clip opcode
        data.push_back(0x00); data.push_back(0x0A); // Region size
        // Add clip rect
        data.push_back(0x00); data.push_back(0x00); // top
        data.push_back(0x00); data.push_back(0x00); // left  
        data.push_back(0x00); data.push_back(0x08); // bottom
        data.push_back(0x00); data.push_back(0x08); // right
        
        // No EOF opcode (0x00FF) - file ends abruptly
        
        std::string dataString(reinterpret_cast<char*>(data.data()), data.size());
        std::istringstream stream(dataString);
        
        // Strict mode: Should throw when reaching EOF without proper end opcode
        REQUIRE_THROWS_AS(ReadPICT(stream, false, true), std::out_of_range);
    }
    
    TIMED_SECTION("PICT strict mode throws on malformed data", "Missing EOF opcode - graceful mode") {
        auto data = CreatePICTHeader(8, 8);
        
        // Add clip opcode
        data.push_back(0x00); data.push_back(0x01);
        data.push_back(0x00); data.push_back(0x0A);
        data.push_back(0x00); data.push_back(0x00);
        data.push_back(0x00); data.push_back(0x00);
        data.push_back(0x00); data.push_back(0x08);
        data.push_back(0x00); data.push_back(0x08);
        
        // No EOF opcode
        
        std::string dataString(reinterpret_cast<char*>(data.data()), data.size());
        std::istringstream stream(dataString);
        
        // Graceful mode: Should succeed and return white canvas
        ARGBPixmap result;
        REQUIRE_NOTHROW(result = ReadPICT(stream, false, false));
        
        REQUIRE(result.width == 8);
        REQUIRE(result.height == 8);
        
        // Should be white (default initialization)
        uint32_t* pixel = result.GetPtr(0, 0);
        REQUIRE(pixel != nullptr);
        
        // Check pixel is initialized (alpha should be 0xFF)
        uint8_t alpha = (*pixel >> 24) & 0xFF;
        REQUIRE(alpha == 0xFF);
    }
    
    TIMED_SECTION("PICT strict mode throws on malformed data", "Zero-size canvas - both modes") {
        std::vector<uint8_t> data;
        
        data.push_back(0x00); data.push_back(0x00); // size
        
        // Zero-size canvas
        data.push_back(0x00); data.push_back(0x00); // top = 0
        data.push_back(0x00); data.push_back(0x00); // left = 0
        data.push_back(0x00); data.push_back(0x00); // bottom = 0 (height = 0!)
        data.push_back(0x00); data.push_back(0x00); // right = 0 (width = 0!)
        
        std::string dataString(reinterpret_cast<char*>(data.data()), data.size());
        std::istringstream strictStream(dataString);
        std::istringstream gracefulStream(dataString);
        
        // Both modes should reject zero-size canvas (invalid by PICT spec)
        // This is caught before the try-catch block, so both modes throw
        REQUIRE_THROWS(ReadPICT(strictStream, false, true));
        REQUIRE_THROWS(ReadPICT(gracefulStream, false, false));
    }
}

TEST_CASE("PICT graceful mode returns partial results", "[unit][pict][graceful]") {
    START_TIMER("PICT graceful mode returns partial results");
    TIMED_SECTION("PICT graceful mode returns partial results", "Well-formed PICT without pixel data") {
        auto data = CreatePICTHeader(10, 10);
        
        // Add end opcode immediately (no pixel data)
        data.push_back(0x00); data.push_back(0xFF);
        
        std::string dataString(reinterpret_cast<char*>(data.data()), data.size());
        std::istringstream stream(dataString);
        
        // Both modes succeed - this is valid PICT (just empty)
        ARGBPixmap strict, graceful;
        REQUIRE_NOTHROW(strict = ReadPICT(stream, false, true));
        
        std::istringstream stream2(dataString);
        REQUIRE_NOTHROW(graceful = ReadPICT(stream2, false, false));
        
        // Both should produce white 10x10 canvas
        REQUIRE(strict.width == 10);
        REQUIRE(strict.height == 10);
        REQUIRE(graceful.width == 10);
        REQUIRE(graceful.height == 10);
    }
    
    TIMED_SECTION("PICT graceful mode returns partial results", "Corrupted data mid-parse - behavior difference") {
        auto data = CreatePICTHeader(16, 16);
        
        // Add DirectBitsRect that will fail partway through
        data.push_back(0x00); data.push_back(0x9A);
        data.push_back(0x80); data.push_back(0x10); // rowBytes with PixMap
        
        // Truncate immediately - only 2 bytes follow
        data.push_back(0xAA); data.push_back(0xBB);
        
        std::string dataString(reinterpret_cast<char*>(data.data()), data.size());
        
        // Strict mode: Throws exception
        std::istringstream strictStream(dataString);
        REQUIRE_THROWS_AS(ReadPICT(strictStream, false, true), std::out_of_range);
        
        // Graceful mode: Returns white canvas (no pixel data was successfully parsed)
        std::istringstream gracefulStream(dataString);
        ARGBPixmap result;
        REQUIRE_NOTHROW(result = ReadPICT(gracefulStream, false, false));
        
        REQUIRE(result.width == 16);
        REQUIRE(result.height == 16);
        
        // Verify canvas is initialized (white)
        uint32_t* topLeft = result.GetPtr(0, 0);
        uint32_t* bottomRight = result.GetPtr(15, 15);
        REQUIRE(topLeft != nullptr);
        REQUIRE(bottomRight != nullptr);
        
        // Check alpha channel is initialized
        REQUIRE(((*topLeft) >> 24) == 0xFF);
        REQUIRE(((*bottomRight) >> 24) == 0xFF);
    }
}

TEST_CASE("PICT strict mode compatibility with existing behavior", "[unit][pict][compat]") {
    START_TIMER("PICT strict mode compatibility with existing behavior");
    TIMED_SECTION("PICT strict mode compatibility with existing behavior", "Valid PICT works identically in both modes") {
        auto data = CreatePICTHeader(20, 20);
        
        // Add proper end opcode
        data.push_back(0x00); data.push_back(0xFF);
        
        std::string dataString(reinterpret_cast<char*>(data.data()), data.size());
        
        // Both modes should succeed identically
        std::istringstream stream1(dataString);
        ARGBPixmap strict = ReadPICT(stream1, false, true);
        
        std::istringstream stream2(dataString);
        ARGBPixmap graceful = ReadPICT(stream2, false, false);
        
        // Results should be identical
        REQUIRE(strict.width == graceful.width);
        REQUIRE(strict.height == graceful.height);
        REQUIRE(strict.data.size() == graceful.data.size());
        
        // Pixel data should match
        REQUIRE(std::equal(strict.data.begin(), strict.data.end(), graceful.data.begin()));
    }
    
    TIMED_SECTION("PICT strict mode compatibility with existing behavior", "Default strictMode=false maintains backward compatibility") {
        auto data = CreatePICTHeader(5, 5);
        
        // Truncate without EOF
        
        std::string dataString(reinterpret_cast<char*>(data.data()), data.size());
        std::istringstream stream(dataString);
        
        // Calling without strictMode parameter defaults to graceful (false)
        ARGBPixmap result;
        REQUIRE_NOTHROW(result = ReadPICT(stream, false)); // No third parameter
        
        REQUIRE(result.width == 5);
        REQUIRE(result.height == 5);
    }
}
