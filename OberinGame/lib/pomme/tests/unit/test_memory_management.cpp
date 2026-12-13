#include "test_helpers.h"
#include "test_timing.h"
#include "Pomme.h"
#include "PommeInit.h"
#include <vector>

TEST_CASE("Memory management comprehensive lifecycle tests", "[unit][memory][comprehensive]") {
    START_TIMER("Memory management comprehensive lifecycle tests");
    TIMED_SECTION("Memory management comprehensive lifecycle tests", "Handle allocation and deallocation") {
        PommeTest::EnsurePommeInit();
        
        const Size requestedSize = 1024;
        
        // Allocate handle
        Handle testHandle = NewHandle(requestedSize);
        REQUIRE(testHandle != nullptr);
        
        // Check size
        Size actualSize = GetHandleSize(testHandle);
        REQUIRE(actualSize == requestedSize);
        
        // Lock and write test data
        HLock(testHandle);
        char* ptr = *testHandle;
        REQUIRE(ptr != nullptr);
        
        // Write test pattern
        for (int i = 0; i < requestedSize; i++) {
            ptr[i] = static_cast<char>(i & 0xFF);
        }
        
        // Verify test pattern
        for (int i = 0; i < requestedSize; i++) {
            REQUIRE(ptr[i] == static_cast<char>(i & 0xFF));
        }
        
        HUnlock(testHandle);
        
        // Dispose handle
        REQUIRE_NOTHROW(DisposeHandle(testHandle));
    }
    
    TIMED_SECTION("Memory management comprehensive lifecycle tests", "NewHandleClear zeroes memory") {
        PommeTest::EnsurePommeInit();
        
        const Size size = 256;
        Handle clearHandle = NewHandleClear(size);
        REQUIRE(clearHandle != nullptr);
        
        HLock(clearHandle);
        char* ptr = *clearHandle;
        
        // Verify all bytes are zero
        for (int i = 0; i < size; i++) {
            REQUIRE(ptr[i] == 0);
        }
        
        HUnlock(clearHandle);
        DisposeHandle(clearHandle);
    }
    
    TIMED_SECTION("Memory management comprehensive lifecycle tests", "Multiple handle allocation") {
        PommeTest::EnsurePommeInit();
        
        const int numHandles = 50;
        const Size handleSize = 128;
        std::vector<Handle> handles(numHandles);
        
        // Allocate multiple handles
        for (int i = 0; i < numHandles; i++) {
            handles[i] = NewHandle(handleSize);
            REQUIRE(handles[i] != nullptr);
            REQUIRE(GetHandleSize(handles[i]) == handleSize);
        }
        
        // Verify all handles are distinct
        for (int i = 0; i < numHandles; i++) {
            for (int j = i + 1; j < numHandles; j++) {
                REQUIRE(handles[i] != handles[j]);
            }
        }
        
        // Write unique data to each handle
        for (int i = 0; i < numHandles; i++) {
            HLock(handles[i]);
            char* ptr = *handles[i];
            
            // Write handle index as pattern
            for (int j = 0; j < handleSize; j++) {
                ptr[j] = static_cast<char>((i + j) & 0xFF);
            }
            
            HUnlock(handles[i]);
        }
        
        // Verify data integrity
        for (int i = 0; i < numHandles; i++) {
            HLock(handles[i]);
            char* ptr = *handles[i];
            
            for (int j = 0; j < handleSize; j++) {
                REQUIRE(ptr[j] == static_cast<char>((i + j) & 0xFF));
            }
            
            HUnlock(handles[i]);
        }
        
        // Dispose all handles
        for (int i = 0; i < numHandles; i++) {
            DisposeHandle(handles[i]);
        }
    }
}

TEST_CASE("Pointer management comprehensive lifecycle tests", "[unit][memory][ptr][comprehensive]") {
    START_TIMER("Pointer management comprehensive lifecycle tests");
    TIMED_SECTION("Pointer management comprehensive lifecycle tests", "Pointer allocation and deallocation") {
        PommeTest::EnsurePommeInit();
        
        const Size requestedSize = 2048;
        
        // Allocate pointer
        Ptr testPtr = NewPtr(requestedSize);
        REQUIRE(testPtr != nullptr);
        
        // Check size
        Size actualSize = GetPtrSize(testPtr);
        REQUIRE(actualSize == requestedSize);
        
        // Write test data
        for (int i = 0; i < requestedSize; i++) {
            testPtr[i] = static_cast<char>((i * 17) & 0xFF); // Pattern with some variety
        }
        
        // Verify test data
        for (int i = 0; i < requestedSize; i++) {
            REQUIRE(testPtr[i] == static_cast<char>((i * 17) & 0xFF));
        }
        
        // Dispose pointer
        REQUIRE_NOTHROW(DisposePtr(testPtr));
    }
    
    TIMED_SECTION("Pointer management comprehensive lifecycle tests", "NewPtrClear initialization") {
        PommeTest::EnsurePommeInit();
        
        const Size size = 512;
        Ptr clearPtr = NewPtrClear(size);
        REQUIRE(clearPtr != nullptr);
        REQUIRE(GetPtrSize(clearPtr) == size);
        
        // Verify all bytes are zero
        for (int i = 0; i < size; i++) {
            REQUIRE(clearPtr[i] == 0);
        }
        
        DisposePtr(clearPtr);
    }
    
    TIMED_SECTION("Pointer management comprehensive lifecycle tests", "Large pointer allocation") {
        PommeTest::EnsurePommeInit();
        
        const Size largeSize = 1024 * 1024; // 1MB
        Ptr largePtr = NewPtr(largeSize);
        REQUIRE(largePtr != nullptr);
        REQUIRE(GetPtrSize(largePtr) == largeSize);
        
        // Test writing to beginning, middle, and end
        largePtr[0] = 'S';
        largePtr[largeSize / 2] = 'M';
        largePtr[largeSize - 1] = 'E';
        
        REQUIRE(largePtr[0] == 'S');
        REQUIRE(largePtr[largeSize / 2] == 'M');
        REQUIRE(largePtr[largeSize - 1] == 'E');
        
        DisposePtr(largePtr);
    }
    
    TIMED_SECTION("Pointer management comprehensive lifecycle tests", "Error handling for zero-size allocation") {
        PommeTest::EnsurePommeInit();
        
        // Allocating zero bytes should return non-null handle/pointer 
        // but with zero size (Mac Classic behavior)
        Handle zeroHandle = NewHandle(0);
        REQUIRE(zeroHandle != nullptr);
        REQUIRE(GetHandleSize(zeroHandle) == 0);
        DisposeHandle(zeroHandle);
        
        Ptr zeroPtr = NewPtr(0);
        REQUIRE(zeroPtr != nullptr);
        REQUIRE(GetPtrSize(zeroPtr) == 0);
        DisposePtr(zeroPtr);
    }
}

TEST_CASE("Memory allocation stress testing", "[unit][memory][stress]") {
    START_TIMER("Memory allocation stress testing");
    TIMED_SECTION("Memory allocation stress testing", "Rapid allocation and deallocation") {
        PommeTest::EnsurePommeInit();
        
        const int iterations = 100;
        const Size baseSize = 1024;
        
        for (int iter = 0; iter < iterations; iter++) {
            Size size = baseSize + (iter * 100); // Varying sizes
            
            // Allocate
            Handle h = NewHandle(size);
            REQUIRE(h != nullptr);
            REQUIRE(GetHandleSize(h) == size);
            
            // Use the memory briefly
            HLock(h);
            char* ptr = *h;
            ptr[0] = static_cast<char>(iter);
            ptr[size - 1] = static_cast<char>(iter + 1);
            HUnlock(h);
            
            // Verify
            HLock(h);
            ptr = *h;
            REQUIRE(ptr[0] == static_cast<char>(iter));
            REQUIRE(ptr[size - 1] == static_cast<char>(iter + 1));
            HUnlock(h);
            
            // Dispose immediately
            DisposeHandle(h);
        }
    }
    
    TIMED_SECTION("Memory allocation stress testing", "Large handle management") {
        PommeTest::EnsurePommeInit();
        
        // Test progressively larger handles
        const Size sizes[] = {
            1024,        // 1KB
            64 * 1024,   // 64KB
            1024 * 1024, // 1MB
            4 * 1024 * 1024 // 4MB
        };
        
        for (Size size : sizes) {
            Handle largeHandle = NewHandle(size);
            REQUIRE(largeHandle != nullptr);
            REQUIRE(GetHandleSize(largeHandle) == size);
            
            // Test memory access at key positions
            HLock(largeHandle);
            char* ptr = *largeHandle;
            
            ptr[0] = 'A';
            ptr[size / 4] = 'B';
            ptr[size / 2] = 'C';
            ptr[3 * size / 4] = 'D';
            ptr[size - 1] = 'E';
            
            REQUIRE(ptr[0] == 'A');
            REQUIRE(ptr[size / 4] == 'B');
            REQUIRE(ptr[size / 2] == 'C');
            REQUIRE(ptr[3 * size / 4] == 'D');
            REQUIRE(ptr[size - 1] == 'E');
            
            HUnlock(largeHandle);
            DisposeHandle(largeHandle);
            
            INFO("Successfully allocated and tested " << (size / 1024) << "KB handle");
        }
    }
}
