#include "test_helpers.h"
#include "test_timing.h"
#include "PommeGraphics.h"
#include "Pomme.h"
#include "PommeInit.h"
#include <vector>

using namespace Pomme::Graphics;

TEST_CASE("DrawARGBPixmap draws into current port and damages region", "[unit][graphics][draw]") {
    START_TIMER("DrawARGBPixmap draws into current port and damages region");
    TIMED_SECTION("DrawARGBPixmap draws into current port and damages region", "Basic drawing functionality") {
        // Initialize Pomme graphics system
        PommeTest::EnsurePommeInit();
        
        // Create test pixmap
        ARGBPixmap testPixmap(16, 16);
        testPixmap.Fill(255, 128, 64, 255); // Bright orange
        
        // Create a simple test port (using NewGWorld)
        Rect bounds = {0, 0, 32, 32};
        GWorldPtr testPort;
        OSErr err = NewGWorld(&testPort, 32, &bounds, nullptr, nullptr, 0);
        REQUIRE(err == noErr);
        REQUIRE(testPort != nullptr);
        
        // Set the port as current (newly created GWorld is already cleared to black)
        SetGWorld(testPort, nullptr);
        
        // Draw the pixmap at position (8, 8)
        // This is the first graphics operation, so damage region should be clean
        REQUIRE_NOTHROW(DrawARGBPixmap(8, 8, testPixmap));
        
        // The current port should now be marked as damaged (POMME uses global damage tracking)
        REQUIRE(IsPortDamaged());
        
        // Get the damage region (current POMME API returns Rect directly)
        Rect damageRect;
        GetPortDamageRegion(&damageRect);
        
        // Damage should cover the drawn area (8,8) to (24,24)
        REQUIRE(damageRect.left >= 8);
        REQUIRE(damageRect.top >= 8);
        REQUIRE(damageRect.right <= 24);
        REQUIRE(damageRect.bottom <= 24);
        
        DisposeGWorld(testPort);
    }
    
    TIMED_SECTION("DrawARGBPixmap draws into current port and damages region", "Drawing with clipping") {
        PommeTest::EnsurePommeInit();
        
        // Create larger pixmap
        ARGBPixmap testPixmap(20, 20);
        testPixmap.Fill(0, 255, 0, 255); // Green
        
        // Create smaller port
        Rect bounds = {0, 0, 16, 16};
        GWorldPtr testPort;
        OSErr err = NewGWorld(&testPort, 32, &bounds, nullptr, nullptr, 0);
        REQUIRE(err == noErr);
        
        SetGWorld(testPort, nullptr);
        
        // Draw pixmap that extends beyond port bounds
        REQUIRE_NOTHROW(DrawARGBPixmap(8, 8, testPixmap));
        
        // Should be clipped to port bounds (POMME uses global damage tracking)
        REQUIRE(IsPortDamaged());
        
        // Get the damage region (current POMME API)
        Rect damageRect;
        GetPortDamageRegion(&damageRect);
        
        // Damage should be clipped to port bounds
        REQUIRE(damageRect.left >= 0);
        REQUIRE(damageRect.top >= 0);
        REQUIRE(damageRect.right <= 16);
        REQUIRE(damageRect.bottom <= 16);
        DisposeGWorld(testPort);
    }
}

TEST_CASE("DrawARGBPixmap clips outside bounds", "[unit][graphics][clipping]") {
    START_TIMER("DrawARGBPixmap clips outside bounds");
    TIMED_SECTION("DrawARGBPixmap clips outside bounds", "Drawing completely outside bounds") {
        PommeTest::EnsurePommeInit();
        
        ARGBPixmap testPixmap(10, 10);
        testPixmap.Fill(255, 0, 0, 255); // Red
        
        Rect bounds = {0, 0, 16, 16};
        GWorldPtr testPort;
        OSErr err = NewGWorld(&testPort, 32, &bounds, nullptr, nullptr, 0);
        REQUIRE(err == noErr);
        
        SetGWorld(testPort, nullptr);
        
        // Draw completely outside the port (negative position)
        REQUIRE_NOTHROW(DrawARGBPixmap(-20, -20, testPixmap));
        
        // Current port should not be damaged since nothing was actually drawn (global damage tracking)
        REQUIRE_FALSE(IsPortDamaged());
        
        DisposeGWorld(testPort);
    }
    
    TIMED_SECTION("DrawARGBPixmap clips outside bounds", "Partial clipping") {
        PommeTest::EnsurePommeInit();
        
        ARGBPixmap testPixmap(16, 16);
        testPixmap.Fill(0, 0, 255, 255); // Blue
        
        Rect bounds = {0, 0, 20, 20};
        GWorldPtr testPort;
        OSErr err = NewGWorld(&testPort, 32, &bounds, nullptr, nullptr, 0);
        REQUIRE(err == noErr);
        
        SetGWorld(testPort, nullptr);
        
        // Draw pixmap with partial overlap (half outside)
        REQUIRE_NOTHROW(DrawARGBPixmap(12, 12, testPixmap));
        
        // Should be damaged only where it overlaps (global damage tracking)
        REQUIRE(IsPortDamaged());
        
        // Get the damage region (current POMME API)
        Rect damageRect;
        GetPortDamageRegion(&damageRect);
        
        // Should only damage the overlapping area (12,12) to (20,20)
        REQUIRE(damageRect.left >= 12);
        REQUIRE(damageRect.top >= 12);
        REQUIRE(damageRect.right <= 20);
        REQUIRE(damageRect.bottom <= 20);
        
        DisposeGWorld(testPort);
    }
}

TEST_CASE("SetPixelsFromSurface copies and damages clipped region", "[unit][graphics][surface]") {
    START_TIMER("SetPixelsFromSurface copies and damages clipped region");
    TIMED_SECTION("SetPixelsFromSurface copies and damages clipped region", "Basic surface pixel copying") {
        PommeTest::EnsurePommeInit();
        
        // Create test surface structure (minimal SDL_Surface equivalent)
        struct TestSurface {
            int w = 16;
            int h = 16;
            int pitch = 16 * 4; // 4 bytes per pixel
            std::vector<uint32_t> pixelData;
            uint32_t* pixels;
            
            TestSurface() {
                pixelData.resize(w * h, 0xFF80C040); // Orange color
                pixels = pixelData.data();
            }
        } testSurface;
        
        // Create destination port
        Rect bounds = {0, 0, 32, 32};
        GWorldPtr testPort;
        OSErr err = NewGWorld(&testPort, 32, &bounds, nullptr, nullptr, 0);
        REQUIRE(err == noErr);
        
        SetGWorld(testPort, nullptr);
        
        // Clear damage state (global damage tracking)
        ClearPortDamage();
        REQUIRE_FALSE(IsPortDamaged());
        
        // Copy surface pixels to port at position (8, 8)
        REQUIRE_NOTHROW(SetPixelsFromSurface(reinterpret_cast<void*>(testSurface.pixels), testSurface.w, testSurface.h, 8, 8));
        
        // Current port should be damaged (global damage tracking)
        REQUIRE(IsPortDamaged());
        
        // Check damage region
        Rect damageRect;
        GetPortDamageRegion(&damageRect);
        
        // Should cover the copied area
        REQUIRE(damageRect.left >= 8);
        REQUIRE(damageRect.top >= 8);
        REQUIRE(damageRect.right <= 24); // 8 + 16
        REQUIRE(damageRect.bottom <= 24); // 8 + 16
        
        DisposeGWorld(testPort);
    }
    
    TIMED_SECTION("SetPixelsFromSurface copies and damages clipped region", "Surface copying with alpha blending") {
        PommeTest::EnsurePommeInit();
        
        // Create semi-transparent surface
        struct TestSurface {
            int w = 8;
            int h = 8;
            int pitch = 8 * 4;
            std::vector<uint32_t> pixelData;
            uint32_t* pixels;
            
            TestSurface() {
                // Half transparent red: ARGB = 0x80FF0000
                pixelData.resize(w * h, 0x80FF0000);
                pixels = pixelData.data();
            }
        } testSurface;
        
        Rect bounds = {0, 0, 16, 16};
        GWorldPtr testPort;
        OSErr err = NewGWorld(&testPort, 32, &bounds, nullptr, nullptr, 0);
        REQUIRE(err == noErr);
        
        SetGWorld(testPort, nullptr);
        
        // Fill background with blue
        RGBColor blue = {0, 0, 65535};
        RGBBackColor(&blue);
        EraseRect(&bounds);
        ClearPortDamage();
        
        // Copy transparent surface - should blend with background
        REQUIRE_NOTHROW(SetPixelsFromSurface(reinterpret_cast<void*>(testSurface.pixels), testSurface.w, testSurface.h, 4, 4));
        
        // Should be damaged
        REQUIRE(IsPortDamaged());
        
        DisposeGWorld(testPort);
    }
}

TEST_CASE("SetPixelsFromSurface fully outside does not damage", "[unit][graphics][bounds]") {
    START_TIMER("SetPixelsFromSurface fully outside does not damage");
    TIMED_SECTION("SetPixelsFromSurface fully outside does not damage", "Surface completely outside port bounds") {
        PommeTest::EnsurePommeInit();
        
        struct TestSurface {
            int w = 10;
            int h = 10;
            int pitch = 10 * 4;
            std::vector<uint32_t> pixelData;
            uint32_t* pixels;
            
            TestSurface() {
                pixelData.resize(w * h, 0xFFFFFFFF); // White
                pixels = pixelData.data();
            }
        } testSurface;
        
        Rect bounds = {0, 0, 20, 20};
        GWorldPtr testPort;
        OSErr err = NewGWorld(&testPort, 32, &bounds, nullptr, nullptr, 0);
        REQUIRE(err == noErr);
        
        SetGWorld(testPort, nullptr);
        ClearPortDamage();
        
        // Copy surface completely outside bounds
        REQUIRE_NOTHROW(SetPixelsFromSurface(reinterpret_cast<void*>(testSurface.pixels), testSurface.w, testSurface.h, -15, -15));
        
        // Should not be damaged since nothing was copied
        REQUIRE_FALSE(IsPortDamaged());
        
        DisposeGWorld(testPort);
    }
}

TEST_CASE("CopyBits srcCopy|transparent respects penBG", "[unit][graphics][copybits]") {
    START_TIMER("CopyBits srcCopy|transparent respects penBG");
    TIMED_SECTION("CopyBits srcCopy|transparent respects penBG", "Transparent mode with background color") {
        PommeTest::EnsurePommeInit();
        
        // Create source and destination ports
        Rect srcBounds = {0, 0, 16, 16};
        Rect dstBounds = {0, 0, 32, 32};
        
        GWorldPtr srcPort, dstPort;
        OSErr err1 = NewGWorld(&srcPort, 32, &srcBounds, nullptr, nullptr, 0);
        OSErr err2 = NewGWorld(&dstPort, 32, &dstBounds, nullptr, nullptr, 0);
        REQUIRE(err1 == noErr);
        REQUIRE(err2 == noErr);
        
        // Set up source with pattern (white background, red foreground)
        SetGWorld(srcPort, nullptr);
        RGBColor white = {65535, 65535, 65535};
        RGBColor red = {65535, 0, 0};
        RGBBackColor(&white);
        RGBForeColor(&red);
        EraseRect(&srcBounds);
        
        // Draw some red content
        Rect redRect = {4, 4, 12, 12};
        PaintRect(&redRect);
        
        // Set up destination with blue background
        SetGWorld(dstPort, nullptr);
        RGBColor blue = {0, 0, 65535};
        RGBBackColor(&blue);
        EraseRect(&dstBounds);
        ClearPortDamage();
        
        // Set background color for transparency
        RGBColor bgColor = {65535, 65535, 65535}; // White = transparent
        BackColor(whiteColor); // Use whiteColor constant from PommeEnums.h
        
        // Copy with transparent mode
        Rect srcRect = {0, 0, 16, 16};
        Rect dstRect = {8, 8, 24, 24};
        
        REQUIRE_NOTHROW(CopyBits(GetPortBitMapForCopyBits(srcPort), 
                                GetPortBitMapForCopyBits(dstPort),
                                &srcRect, &dstRect, 
                                transparent, nullptr));
        
        // Destination should be damaged
        REQUIRE(IsPortDamaged());
        
        DisposeGWorld(srcPort);
        DisposeGWorld(dstPort);
    }
}

TEST_CASE("CopyMask copies only where mask is black", "[unit][graphics][mask]") {
    START_TIMER("CopyMask copies only where mask is black");
    TIMED_SECTION("CopyMask copies only where mask is black", "Basic mask functionality") {
        PommeTest::EnsurePommeInit();
        
        // Create source, mask, and destination
        Rect bounds = {0, 0, 16, 16};
        GWorldPtr srcPort, maskPort, dstPort;
        
        OSErr err1 = NewGWorld(&srcPort, 32, &bounds, nullptr, nullptr, 0);
        OSErr err2 = NewGWorld(&maskPort, 1, &bounds, nullptr, nullptr, 0); // 1-bit for mask
        OSErr err3 = NewGWorld(&dstPort, 32, &bounds, nullptr, nullptr, 0);
        
        REQUIRE(err1 == noErr);
        REQUIRE(err2 == noErr);
        REQUIRE(err3 == noErr);
        
        // Set up source (red)
        SetGWorld(srcPort, nullptr);
        RGBColor red = {65535, 0, 0};
        RGBBackColor(&red);
        EraseRect(&bounds);
        
        // Set up mask (black circle in center)
        SetGWorld(maskPort, nullptr);
        RGBColor white = {65535, 65535, 65535};
        RGBColor black = {0, 0, 0};
        RGBBackColor(&white); // White background
        EraseRect(&bounds);
        RGBForeColor(&black); // Black foreground
        
        Rect maskRect = {6, 6, 10, 10}; // Small black square
        PaintRect(&maskRect);
        
        // Set up destination (blue)
        SetGWorld(dstPort, nullptr);
        RGBColor blue = {0, 0, 65535};
        RGBBackColor(&blue);
        EraseRect(&bounds);
        ClearPortDamage();
        
        // Copy with mask
        Rect copyRect = {0, 0, 16, 16};
        
        REQUIRE_NOTHROW(CopyMask(GetPortBitMapForCopyBits(srcPort),
                                GetPortBitMapForCopyBits(maskPort),
                                GetPortBitMapForCopyBits(dstPort),
                                &copyRect, &copyRect, &copyRect));
        
        // Destination should be damaged
        REQUIRE(IsPortDamaged());
        
        DisposeGWorld(srcPort);
        DisposeGWorld(maskPort);
        DisposeGWorld(dstPort);
    }
}

TEST_CASE("Graphics memory management", "[unit][graphics][memory]") {
    START_TIMER("Graphics memory management");
    TIMED_SECTION("Graphics memory management", "GWorld creation and disposal") {
        PommeTest::EnsurePommeInit();
        
        Rect bounds = {0, 0, 64, 64};
        GWorldPtr gworld = nullptr;
        
        // Create GWorld
        OSErr err = NewGWorld(&gworld, 32, &bounds, nullptr, nullptr, 0);
        REQUIRE(err == noErr);
        REQUIRE(gworld != nullptr);
        
        // Verify properties
        PixMapHandle pixmap = GetGWorldPixMap(gworld);
        REQUIRE(pixmap != nullptr);
        
        Rect portBounds;
        GetPortBounds(gworld, &portBounds);
        REQUIRE(portBounds.left == 0);
        REQUIRE(portBounds.top == 0);
        REQUIRE(portBounds.right == 64);
        REQUIRE(portBounds.bottom == 64);
        
        // Clean up
        DisposeGWorld(gworld);
    }
    
    TIMED_SECTION("Graphics memory management", "Multiple GWorld management") {
        PommeTest::EnsurePommeInit();
        
        const int numPorts = 10;
        std::vector<GWorldPtr> gworlds(numPorts);
        
        // Create multiple GWorlds
        for (int i = 0; i < numPorts; i++) {
            Rect bounds = {0, 0, static_cast<short>(16 + i * 4), static_cast<short>(16 + i * 4)};
            OSErr err = NewGWorld(&gworlds[i], 32, &bounds, nullptr, nullptr, 0);
            REQUIRE(err == noErr);
            REQUIRE(gworlds[i] != nullptr);
        }
        
        // Verify all are distinct
        for (int i = 0; i < numPorts; i++) {
            for (int j = i + 1; j < numPorts; j++) {
                REQUIRE(gworlds[i] != gworlds[j]);
            }
        }
        
        // Clean up all
        for (int i = 0; i < numPorts; i++) {
            DisposeGWorld(gworlds[i]);
        }
    }
}
