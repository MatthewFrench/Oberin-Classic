#include "test_helpers.h"
#include "Pomme.h"
#include "PommeGraphics.h"

using namespace PommeTest;

TEST_CASE("Per-port pen colors are independent", "[unit][port][colors]") {
    EnsurePommeInit();
    
    // Create two GWorlds
    Rect bounds1 = {0, 0, 10, 10};
    Rect bounds2 = {0, 0, 10, 10};
    
    GWorldPtr gw1, gw2;
    REQUIRE(NewGWorld(&gw1, 32, &bounds1, nullptr, nullptr, 0) == noErr);
    REQUIRE(NewGWorld(&gw2, 32, &bounds2, nullptr, nullptr, 0) == noErr);
    
    // Set GWorld 1 to black foreground
    CGrafPtr savedPort;
    GDHandle savedDevice;
    GetGWorld(&savedPort, &savedDevice);
    
    SetGWorld(gw1, nullptr);
    RGBColor black = {0, 0, 0};
    RGBForeColor(&black);
    Rect rect1 = {0, 0, 10, 10};
    PaintRect(&rect1);
    
    // Set GWorld 2 to white foreground
    SetGWorld(gw2, nullptr);
    RGBColor white = {65535, 65535, 65535};
    RGBForeColor(&white);
    Rect rect2 = {0, 0, 10, 10};
    PaintRect(&rect2);
    
    // Verify GWorld 1 still has black pixels (not affected by GWorld 2)
    SetGWorld(gw1, nullptr);
    PixMapHandle pm1 = GetGWorldPixMap(gw1);
    uint32_t* pixels1 = (uint32_t*)GetPixBaseAddr(pm1);
    
    // First pixel should be black (0xFF000000 in ARGB)
    uint32_t pixel1 = pixels1[0];
    uint8_t r1 = (pixel1 >> 16) & 0xFF;
    uint8_t g1 = (pixel1 >> 8) & 0xFF;
    uint8_t b1 = pixel1 & 0xFF;
    
    INFO("GWorld 1 pixel: R=" << (int)r1 << " G=" << (int)g1 << " B=" << (int)b1);
    
    REQUIRE(r1 < 10);  // Should be black (near 0), not white (near 255)
    REQUIRE(g1 < 10);
    REQUIRE(b1 < 10);
    
    SetGWorld(savedPort, savedDevice);
    DisposeGWorld(gw1);
    DisposeGWorld(gw2);
}
