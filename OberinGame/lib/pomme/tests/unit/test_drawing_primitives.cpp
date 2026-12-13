#include "test_helpers.h"
#include "Pomme.h"
#include "PommeGraphics.h"

using namespace PommeTest;

TEST_CASE("LineTo draws with correct foreground color", "[unit][drawing][lineto]") {
    EnsurePommeInit();
    
    Rect bounds = {0, 0, 50, 50};
    GWorldPtr gw;
    REQUIRE(NewGWorld(&gw, 32, &bounds, nullptr, nullptr, 0) == noErr);
    
    CGrafPtr savedPort;
    GDHandle savedDevice;
    GetGWorld(&savedPort, &savedDevice);
    SetGWorld(gw, nullptr);
    
    // Set red foreground and draw a line
    RGBColor red = {65535, 0, 0};
    RGBForeColor(&red);
    MoveTo(10, 10);
    LineTo(40, 10);
    
    // Verify pixels along the line are red
    PixMapHandle pm = GetGWorldPixMap(gw);
    uint32_t* pixels = (uint32_t*)GetPixBaseAddr(pm);
    
    for (int x = 10; x <= 40; x++) {
        uint32_t pixel = pixels[10 * 50 + x];
        uint8_t r = (pixel >> 16) & 0xFF;
        uint8_t g = (pixel >> 8) & 0xFF;
        uint8_t b = pixel & 0xFF;
        
        INFO("Pixel (" << x << ", 10): R=" << (int)r << " G=" << (int)g << " B=" << (int)b);
        REQUIRE(r > 200);  // Should be red
        REQUIRE(g < 50);
        REQUIRE(b < 50);
    }
    
    SetGWorld(savedPort, savedDevice);
    DisposeGWorld(gw);
}

TEST_CASE("PenSize controls LineTo stroke thickness", "[unit][drawing][pensize]") {
    EnsurePommeInit();

    Rect bounds = {0, 0, 60, 60};
    GWorldPtr gw;
    REQUIRE(NewGWorld(&gw, 32, &bounds, nullptr, nullptr, 0) == noErr);

    CGrafPtr savedPort;
    GDHandle savedDevice;
    GetGWorld(&savedPort, &savedDevice);
    SetGWorld(gw, nullptr);

    RGBColor red = {65535, 0, 0};
    RGBForeColor(&red);
    PenSize(4, 4);
    MoveTo(10, 20);
    LineTo(40, 20);

    PixMapHandle pm = GetGWorldPixMap(gw);
    uint32_t* pixels = (uint32_t*)GetPixBaseAddr(pm);

    auto isRed = [](uint32_t pixel) {
        const uint8_t r = (pixel >> 16) & 0xFF;
        const uint8_t g = (pixel >> 8) & 0xFF;
        const uint8_t b = pixel & 0xFF;
        return r > 200 && g < 50 && b < 50;
    };

    REQUIRE(isRed(pixels[20 * 60 + 25]));

    int redVerticalSpan = 0;
    for (int y = 0; y < 60; ++y) {
        if (isRed(pixels[y * 60 + 25])) {
            redVerticalSpan++;
        }
    }

    INFO("Vertical red span at x=25: " << redVerticalSpan);
    REQUIRE(redVerticalSpan >= 4);
    REQUIRE_FALSE(isRed(pixels[16 * 60 + 25]));

    SetGWorld(savedPort, savedDevice);
    DisposeGWorld(gw);
}

TEST_CASE("PenSize remains per-port state", "[unit][drawing][pensize][per-port]") {
    EnsurePommeInit();

    Rect bounds = {0, 0, 60, 60};
    GWorldPtr gw1;
    GWorldPtr gw2;
    REQUIRE(NewGWorld(&gw1, 32, &bounds, nullptr, nullptr, 0) == noErr);
    REQUIRE(NewGWorld(&gw2, 32, &bounds, nullptr, nullptr, 0) == noErr);

    CGrafPtr savedPort;
    GDHandle savedDevice;
    GetGWorld(&savedPort, &savedDevice);

    SetGWorld(gw1, nullptr);
    RGBColor red = {65535, 0, 0};
    RGBForeColor(&red);
    PenSize(5, 5);
    MoveTo(15, 10);
    LineTo(15, 40);

    SetGWorld(gw2, nullptr);
    RGBColor blue = {0, 0, 65535};
    RGBForeColor(&blue);
    MoveTo(20, 10);
    LineTo(20, 40);

    PixMapHandle pm2 = GetGWorldPixMap(gw2);
    uint32_t* pixels2 = (uint32_t*)GetPixBaseAddr(pm2);

    auto isBlue = [](uint32_t pixel) {
        const uint8_t r = (pixel >> 16) & 0xFF;
        const uint8_t g = (pixel >> 8) & 0xFF;
        const uint8_t b = pixel & 0xFF;
        return b > 200 && r < 50 && g < 50;
    };

    REQUIRE(isBlue(pixels2[25 * 60 + 20]));
    REQUIRE_FALSE(isBlue(pixels2[25 * 60 + 22]));

    SetGWorld(savedPort, savedDevice);
    DisposeGWorld(gw1);
    DisposeGWorld(gw2);
}

TEST_CASE("PenNormal resets pen size to 1x1", "[unit][drawing][pensize][pennormal]") {
    EnsurePommeInit();

    Rect bounds = {0, 0, 60, 60};
    GWorldPtr gw;
    REQUIRE(NewGWorld(&gw, 32, &bounds, nullptr, nullptr, 0) == noErr);

    CGrafPtr savedPort;
    GDHandle savedDevice;
    GetGWorld(&savedPort, &savedDevice);
    SetGWorld(gw, nullptr);

    RGBColor red = {65535, 0, 0};
    RGBForeColor(&red);
    PenSize(5, 5);
    PenNormal();
    MoveTo(20, 10);
    LineTo(20, 40);

    PixMapHandle pm = GetGWorldPixMap(gw);
    uint32_t* pixels = (uint32_t*)GetPixBaseAddr(pm);

    auto isRed = [](uint32_t pixel) {
        const uint8_t r = (pixel >> 16) & 0xFF;
        const uint8_t g = (pixel >> 8) & 0xFF;
        const uint8_t b = pixel & 0xFF;
        return r > 200 && g < 50 && b < 50;
    };

    REQUIRE(isRed(pixels[25 * 60 + 20]));
    REQUIRE_FALSE(isRed(pixels[25 * 60 + 22]));

    SetGWorld(savedPort, savedDevice);
    DisposeGWorld(gw);
}

TEST_CASE("SetPortClipRect clips draw primitives", "[unit][drawing][clip]") {
    EnsurePommeInit();

    Rect bounds = {0, 0, 40, 40};
    GWorldPtr gw;
    REQUIRE(NewGWorld(&gw, 32, &bounds, nullptr, nullptr, 0) == noErr);

    CGrafPtr savedPort;
    GDHandle savedDevice;
    GetGWorld(&savedPort, &savedDevice);
    SetGWorld(gw, nullptr);

    RGBColor white = {65535, 65535, 65535};
    RGBBackColor(&white);
    EraseRect(&bounds);

    Rect clip = {10, 10, 30, 30};
    Pomme::Graphics::SetPortClipRect(&clip);

    RGBColor red = {65535, 0, 0};
    RGBForeColor(&red);
    PaintRect(&bounds);

    PixMapHandle pm = GetGWorldPixMap(gw);
    uint32_t* pixels = (uint32_t*)GetPixBaseAddr(pm);

    auto isRed = [](uint32_t pixel) {
        const uint8_t r = (pixel >> 16) & 0xFF;
        const uint8_t g = (pixel >> 8) & 0xFF;
        const uint8_t b = pixel & 0xFF;
        return r > 200 && g < 50 && b < 50;
    };

    auto isWhite = [](uint32_t pixel) {
        const uint8_t r = (pixel >> 16) & 0xFF;
        const uint8_t g = (pixel >> 8) & 0xFF;
        const uint8_t b = pixel & 0xFF;
        return r > 200 && g > 200 && b > 200;
    };

    REQUIRE(isRed(pixels[20 * 40 + 20]));
    REQUIRE(isWhite(pixels[5 * 40 + 5]));

    Pomme::Graphics::SetPortClipRect(&bounds);
    RGBColor blue = {0, 0, 65535};
    RGBForeColor(&blue);
    Rect topLeft = {0, 0, 8, 8};
    PaintRect(&topLeft);

    const uint32_t bluePixel = pixels[4 * 40 + 4];
    const uint8_t blueChannel = bluePixel & 0xFF;
    REQUIRE(blueChannel > 200);

    SetGWorld(savedPort, savedDevice);
    DisposeGWorld(gw);
}

TEST_CASE("FrameRect draws with correct foreground color", "[unit][drawing][framerect]") {
    EnsurePommeInit();
    
    Rect bounds = {0, 0, 50, 50};
    GWorldPtr gw;
    REQUIRE(NewGWorld(&gw, 32, &bounds, nullptr, nullptr, 0) == noErr);
    
    CGrafPtr savedPort;
    GDHandle savedDevice;
    GetGWorld(&savedPort, &savedDevice);
    SetGWorld(gw, nullptr);
    
    // Set green foreground and draw rectangle frame
    RGBColor green = {0, 65535, 0};
    RGBForeColor(&green);
    Rect rect = {10, 10, 40, 40};
    FrameRect(&rect);
    
    // Verify pixels on frame edges are green
    PixMapHandle pm = GetGWorldPixMap(gw);
    uint32_t* pixels = (uint32_t*)GetPixBaseAddr(pm);
    
    // Check top edge
    uint32_t pixel = pixels[10 * 50 + 25];
    uint8_t r = (pixel >> 16) & 0xFF;
    uint8_t g = (pixel >> 8) & 0xFF;
    uint8_t b = pixel & 0xFF;
    
    INFO("Top edge pixel: R=" << (int)r << " G=" << (int)g << " B=" << (int)b);
    REQUIRE(r < 50);
    REQUIRE(g > 200);  // Should be green
    REQUIRE(b < 50);
    
    // Check left edge
    pixel = pixels[25 * 50 + 10];
    r = (pixel >> 16) & 0xFF;
    g = (pixel >> 8) & 0xFF;
    b = pixel & 0xFF;
    
    REQUIRE(g > 200);  // Should be green
    
    SetGWorld(savedPort, savedDevice);
    DisposeGWorld(gw);
}

TEST_CASE("DrawChar renders with correct foreground color", "[unit][drawing][drawchar]") {
    EnsurePommeInit();
    
    Rect bounds = {0, 0, 100, 100};
    GWorldPtr gw;
    REQUIRE(NewGWorld(&gw, 32, &bounds, nullptr, nullptr, 0) == noErr);
    
    CGrafPtr savedPort;
    GDHandle savedDevice;
    GetGWorld(&savedPort, &savedDevice);
    SetGWorld(gw, nullptr);
    
    // Set blue foreground
    RGBColor blue = {0, 0, 65535};
    RGBForeColor(&blue);
    
    // Draw a character
    MoveTo(20, 30);
    DrawChar('A');
    
    // Verify at least some pixels in the glyph area are blue
    PixMapHandle pm = GetGWorldPixMap(gw);
    uint32_t* pixels = (uint32_t*)GetPixBaseAddr(pm);
    
    bool foundBlue = false;
    int blueCount = 0;
    
    // Check area where 'A' glyph should be rendered
    for (int y = 20; y < 40; y++) {
        for (int x = 15; x < 35; x++) {
            uint32_t pixel = pixels[y * 100 + x];
            uint8_t r = (pixel >> 16) & 0xFF;
            uint8_t g = (pixel >> 8) & 0xFF;
            uint8_t b = pixel & 0xFF;
            
            if (b > 200 && r < 50 && g < 50) {
                foundBlue = true;
                blueCount++;
            }
        }
    }
    
    INFO("Blue pixels found: " << blueCount);
    REQUIRE(foundBlue);  // Should have rendered some blue pixels for the 'A' glyph
    REQUIRE(blueCount > 5);  // Should be multiple pixels
    
    SetGWorld(savedPort, savedDevice);
    DisposeGWorld(gw);
}

TEST_CASE("Multiple drawing primitives maintain per-port colors", "[unit][drawing][integration]") {
    EnsurePommeInit();
    
    // Create two GWorlds
    Rect bounds1 = {0, 0, 50, 50};
    Rect bounds2 = {0, 0, 50, 50};
    
    GWorldPtr gw1, gw2;
    REQUIRE(NewGWorld(&gw1, 32, &bounds1, nullptr, nullptr, 0) == noErr);
    REQUIRE(NewGWorld(&gw2, 32, &bounds2, nullptr, nullptr, 0) == noErr);
    
    CGrafPtr savedPort;
    GDHandle savedDevice;
    GetGWorld(&savedPort, &savedDevice);
    
    // Draw red line in GWorld 1
    SetGWorld(gw1, nullptr);
    RGBColor red = {65535, 0, 0};
    RGBForeColor(&red);
    MoveTo(10, 25);
    LineTo(40, 25);
    
    // Draw blue rect in GWorld 2
    SetGWorld(gw2, nullptr);
    RGBColor blue = {0, 0, 65535};
    RGBForeColor(&blue);
    Rect rect = {15, 15, 35, 35};
    FrameRect(&rect);
    
    // Verify GWorld 1 line is still red (not affected by GWorld 2)
    SetGWorld(gw1, nullptr);
    PixMapHandle pm1 = GetGWorldPixMap(gw1);
    uint32_t* pixels1 = (uint32_t*)GetPixBaseAddr(pm1);
    uint32_t pixel1 = pixels1[25 * 50 + 25];
    uint8_t r1 = (pixel1 >> 16) & 0xFF;
    
    REQUIRE(r1 > 200);  // Should still be red
    
    // Verify GWorld 2 rect is blue (not affected by GWorld 1)
    SetGWorld(gw2, nullptr);
    PixMapHandle pm2 = GetGWorldPixMap(gw2);
    uint32_t* pixels2 = (uint32_t*)GetPixBaseAddr(pm2);
    uint32_t pixel2 = pixels2[15 * 50 + 25];
    uint8_t b2 = pixel2 & 0xFF;
    
    REQUIRE(b2 > 200);  // Should be blue
    
    SetGWorld(savedPort, savedDevice);
    DisposeGWorld(gw1);
    DisposeGWorld(gw2);
}
