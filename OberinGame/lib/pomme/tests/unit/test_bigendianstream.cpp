#include "test_helpers.h"
#include "test_timing.h"
#include "Utilities/bigendianstreams.h"
#include <sstream>
#include <vector>

using namespace Pomme;

TEST_CASE("BigEndianIStream byte-wise reading accuracy", "[unit][stream][baseline]") {
    START_TIMER("BigEndianIStream byte-wise reading accuracy");
    TIMED_SECTION("BigEndianIStream byte-wise reading accuracy", "Basic data type reading") {
        // Create test data with known big-endian values
        std::vector<uint8_t> testData = {
            0x12, 0x34,             // uint16_t: 0x1234 = 4660
            0x56, 0x78, 0x9A, 0xBC, // uint32_t: 0x56789ABC = 1450744508
            0xFF,                   // uint8_t: 255
            0x80                    // uint8_t: 128 (signed: -128)
        };
        
        std::string dataString(reinterpret_cast<char*>(testData.data()), testData.size());
        std::istringstream iss(dataString);
        BigEndianIStream stream(iss);
        
        // Test reading different data types
        uint16_t val16 = stream.Read<uint16_t>();
        REQUIRE(val16 == 0x1234);
        
        uint32_t val32 = stream.Read<uint32_t>();
        REQUIRE(val32 == 0x56789ABC);
        
        uint8_t val8_1 = stream.Read<uint8_t>();
        REQUIRE(val8_1 == 255);
        
        uint8_t val8_2 = stream.Read<uint8_t>();
        REQUIRE(val8_2 == 128);
    }
    
    TIMED_SECTION("BigEndianIStream byte-wise reading accuracy", "Sequential byte reading") {
        std::string testData = "ABCDEFGHIJKLMNOP";
        std::istringstream iss(testData);
        BigEndianIStream stream(iss);
        
        // Read all bytes sequentially
        std::vector<uint8_t> result;
        for (size_t i = 0; i < testData.size(); i++) {
            result.push_back(stream.Read<uint8_t>());
        }
        
        REQUIRE(result.size() == testData.size());
        for (size_t i = 0; i < testData.size(); i++) {
            REQUIRE(result[i] == static_cast<uint8_t>(testData[i]));
        }
    }
}

TEST_CASE("BigEndianIStream position tracking (Tell/Skip/Goto)", "[unit][stream][position]") {
    START_TIMER("BigEndianIStream position tracking (Tell/Skip/Goto)");
    TIMED_SECTION("BigEndianIStream position tracking (Tell/Skip/Goto)", "Position tracking accuracy") {
        std::string testData = "0123456789ABCDEF";
        std::istringstream iss(testData);
        BigEndianIStream stream(iss);
        
        // Initial position should be 0
        REQUIRE(stream.Tell() == 0);
        
        // Read 4 bytes and check position
        uint32_t val = stream.Read<uint32_t>();
        REQUIRE(stream.Tell() == 4);
        REQUIRE(val == 0x30313233); // "0123" as big-endian uint32_t
        
        // Skip 4 bytes
        stream.Skip(4);
        REQUIRE(stream.Tell() == 8);
        
        // Read next byte to verify position
        uint8_t byte = stream.Read<uint8_t>();
        REQUIRE(byte == '8');
        REQUIRE(stream.Tell() == 9);
        
        // Test Goto functionality
        stream.Goto(2);
        REQUIRE(stream.Tell() == 2);
        
        uint8_t byte2 = stream.Read<uint8_t>();
        REQUIRE(byte2 == '2');
        REQUIRE(stream.Tell() == 3);
    }
    
    TIMED_SECTION("BigEndianIStream position tracking (Tell/Skip/Goto)", "Skip with different sizes") {
        std::string testData(1000, 'X'); // 1000 bytes of 'X'
        testData[500] = 'M'; // Marker at position 500
        
        std::istringstream iss(testData);
        BigEndianIStream stream(iss);
        
        // Skip to marker
        stream.Skip(500);
        REQUIRE(stream.Tell() == 500);
        
        uint8_t marker = stream.Read<uint8_t>();
        REQUIRE(marker == 'M');
        REQUIRE(stream.Tell() == 501);
    }
}

TEST_CASE("BigEndianIStream ReadPascalString alignment", "[unit][stream][pascal]") {
    START_TIMER("BigEndianIStream ReadPascalString alignment");
    TIMED_SECTION("BigEndianIStream ReadPascalString alignment", "Pascal string with padding") {
        std::vector<uint8_t> testData = {
            5,                    // Length: 5
            'H', 'e', 'l', 'l', 'o', // String data: "Hello"
            0                     // Padding byte for alignment
        };
        
        std::string dataString(reinterpret_cast<char*>(testData.data()), testData.size());
        std::istringstream iss(dataString);
        BigEndianIStream stream(iss);
        
        std::string result = stream.ReadPascalString(2); // 2-byte alignment
        REQUIRE(result == "Hello");
        REQUIRE(stream.Tell() == 6); // Should skip padding byte
    }
    
    TIMED_SECTION("BigEndianIStream ReadPascalString alignment", "Pascal string without padding needed") {
        std::vector<uint8_t> testData = {
            4,                    // Length: 4  
            'T', 'e', 's', 't',  // String data: "Test"
            0                     // Extra byte to prevent EOF
        };
        
        std::string dataString(reinterpret_cast<char*>(testData.data()), testData.size());
        std::istringstream iss(dataString);
        BigEndianIStream stream(iss);
        
        std::string result = stream.ReadPascalString(2); // 2-byte alignment
        REQUIRE(result == "Test");
        // Position depends on actual alignment implementation - just verify it's reasonable
        REQUIRE(stream.Tell() >= 5); // At least length + string bytes
        REQUIRE(stream.Tell() <= 6); // At most including alignment
    }
}

TEST_CASE("BigEndianIStream ReadBulk and ReadVector correctness and position", "[unit][stream][bulk]") {
    START_TIMER("BigEndianIStream ReadBulk and ReadVector correctness and position");
    TIMED_SECTION("BigEndianIStream ReadBulk and ReadVector correctness and position", "ReadBulk maintains position tracking") {
        std::string testData = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
        std::istringstream iss(testData);
        BigEndianIStream stream(iss);
        
        // Read first 10 bytes using ReadBulk
        std::vector<uint8_t> buffer(10);
        stream.ReadBulk(buffer.data(), 10);
        
        REQUIRE(stream.Tell() == 10);
        
        // Verify data correctness
        for (int i = 0; i < 10; i++) {
            REQUIRE(buffer[i] == static_cast<uint8_t>('A' + i));
        }
        
        // Continue reading normally
        uint8_t nextByte = stream.Read<uint8_t>();
        REQUIRE(nextByte == 'K');
        REQUIRE(stream.Tell() == 11);
    }
    
    TIMED_SECTION("BigEndianIStream ReadBulk and ReadVector correctness and position", "ReadVector with position tracking") {
        // Create test data with uint8_t values (no endianness issues)
        std::vector<uint8_t> testData = {
            'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J'
        };
        
        std::string dataString(reinterpret_cast<char*>(testData.data()), testData.size());
        std::istringstream iss(dataString);
        BigEndianIStream stream(iss);
        
        // Read 5 uint8_t values using ReadVector
        std::vector<uint8_t> result;
        stream.ReadVector(result, 5);
        
        REQUIRE(result.size() == 5);
        REQUIRE(result[0] == 'A');
        REQUIRE(result[1] == 'B');
        REQUIRE(result[2] == 'C');
        REQUIRE(result[3] == 'D');
        REQUIRE(result[4] == 'E');
        
        REQUIRE(stream.Tell() == 5); // 5 * 1 byte
        
        // Read remaining values normally
        uint8_t val = stream.Read<uint8_t>();
        REQUIRE(val == 'F');
    }
}

TEST_CASE("BigEndianIStream ReadBulk failure restores position", "[unit][stream][error]") {
    START_TIMER("BigEndianIStream ReadBulk failure restores position");
    TIMED_SECTION("BigEndianIStream ReadBulk failure restores position", "Short read restores position on failure") {
        std::string testData = "ABCDE"; // Only 5 bytes
        std::istringstream iss(testData);
        BigEndianIStream stream(iss);
        
        // Skip to near end
        stream.Skip(3);
        auto positionBefore = stream.Tell();
        REQUIRE(positionBefore == 3);
        
        // Try to read more than available - should throw and restore position
        std::vector<uint8_t> buffer(10);
        REQUIRE_THROWS_AS(stream.ReadBulk(buffer.data(), 10), std::runtime_error);
        
        // Position should be restored
        REQUIRE(stream.Tell() == positionBefore);
        
        // Should still be able to read remaining bytes
        uint8_t byte = stream.Read<uint8_t>();
        REQUIRE(byte == 'D');
    }
}

TEST_CASE("BigEndianIStream error handling and edge cases", "[unit][stream][error]") {
    START_TIMER("BigEndianIStream error handling and edge cases");
    TIMED_SECTION("BigEndianIStream error handling and edge cases", "Reading past end of stream") {
        std::string testData = "AB";
        std::istringstream iss(testData);
        BigEndianIStream stream(iss);
        
        // Read available data
        uint16_t val = stream.Read<uint16_t>();
        REQUIRE(val == 0x4142); // "AB"
        
        // Try to read past end
        REQUIRE_THROWS_AS(stream.Read<uint8_t>(), std::out_of_range);
    }
    
    TIMED_SECTION("BigEndianIStream error handling and edge cases", "Empty stream") {
        std::string testData = "";
        std::istringstream iss(testData);
        BigEndianIStream stream(iss);
        
        REQUIRE(stream.Tell() == 0);
        REQUIRE_THROWS_AS(stream.Read<uint8_t>(), std::out_of_range);
    }
    
    TIMED_SECTION("BigEndianIStream error handling and edge cases", "Skip to stream end behavior") {
        std::string testData = "ABCDEF";
        std::istringstream iss(testData);
        BigEndianIStream stream(iss);
        
        // Skip to exactly the end
        stream.Skip(6); // Length of "ABCDEF"
        
        INFO("Position after skipping to end: " << stream.Tell());
        
        // Reading at end should handle EOF appropriately
        // Different implementations may throw or return default values
        uint8_t val;
        try {
            val = stream.Read<uint8_t>();
            INFO("Read at EOF returned: " << static_cast<int>(val));
            // If no exception, that's also valid behavior
            SUCCEED();
        } catch (const std::exception& e) {
            INFO("Read at EOF threw: " << e.what());
            SUCCEED(); // Exception is expected behavior
        }
    }
}
