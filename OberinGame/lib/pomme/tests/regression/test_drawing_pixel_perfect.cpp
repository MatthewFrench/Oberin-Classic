#include "test_helpers.h"
#include "Pomme.h"
#include "PommeGraphics.h"

using namespace PommeTest;

TEST_CASE("LineTo pixel-perfect rendering", "[regression][drawing][lineto]") {
    EnsurePommeInit();
    
    // Create 64x64 canvas for clear visual verification
    Rect bounds = {0, 0, 64, 64};
    GWorldPtr gw;
    REQUIRE(NewGWorld(&gw, 32, &bounds, nullptr, nullptr, 0) == noErr);
    
    CGrafPtr savedPort;
    GDHandle savedDevice;
    GetGWorld(&savedPort, &savedDevice);
    SetGWorld(gw, nullptr);
    
    // Clear to white background
    RGBColor white = {65535, 65535, 65535};
    RGBForeColor(&white);
    Rect fullRect = {0, 0, 64, 64};
    PaintRect(&fullRect);
    
    // Draw red lines in various directions
    RGBColor red = {65535, 0, 0};
    RGBForeColor(&red);
    
    // Horizontal line
    MoveTo(10, 10);
    LineTo(50, 10);
    
    // Vertical line
    MoveTo(10, 20);
    LineTo(10, 50);
    
    // Diagonal line
    MoveTo(20, 20);
    LineTo(50, 50);
    
    // Read pixels into ARGBPixmap for validation
    PixMapHandle pm = GetGWorldPixMap(gw);
    uint32_t* pixels = (uint32_t*)GetPixBaseAddr(pm);
    
    Pomme::Graphics::ARGBPixmap result(64, 64);
    memcpy(result.data.data(), pixels, 64 * 64 * 4);
    
    ValidateReference(result, "lineto_rendering", "LineTo");
    
    SetGWorld(savedPort, savedDevice);
    DisposeGWorld(gw);
}

TEST_CASE("FrameRect pixel-perfect rendering", "[regression][drawing][framerect]") {
    EnsurePommeInit();
    
    Rect bounds = {0, 0, 64, 64};
    GWorldPtr gw;
    REQUIRE(NewGWorld(&gw, 32, &bounds, nullptr, nullptr, 0) == noErr);
    
    CGrafPtr savedPort;
    GDHandle savedDevice;
    GetGWorld(&savedPort, &savedDevice);
    SetGWorld(gw, nullptr);
    
    // Clear to white
    RGBColor white = {65535, 65535, 65535};
    RGBForeColor(&white);
    Rect fullRect = {0, 0, 64, 64};
    PaintRect(&fullRect);
    
    // Draw nested blue rectangles
    RGBColor blue = {0, 0, 65535};
    RGBForeColor(&blue);
    
    Rect rect1 = {5, 5, 59, 59};
    FrameRect(&rect1);
    
    Rect rect2 = {15, 15, 49, 49};
    FrameRect(&rect2);
    
    Rect rect3 = {25, 25, 39, 39};
    FrameRect(&rect3);
    
    // Read pixels
    PixMapHandle pm = GetGWorldPixMap(gw);
    uint32_t* pixels = (uint32_t*)GetPixBaseAddr(pm);
    
    Pomme::Graphics::ARGBPixmap result(64, 64);
    memcpy(result.data.data(), pixels, 64 * 64 * 4);
    
    ValidateReference(result, "framerect_rendering", "FrameRect");
    
    SetGWorld(savedPort, savedDevice);
    DisposeGWorld(gw);
}

TEST_CASE("DrawChar pixel-perfect glyph rendering", "[regression][drawing][drawchar]") {
    // NOTE: DrawChar/DrawStringC have known spacing/positioning bugs (double pen advancement,
    // incorrect background clearing) but are NOT used by Oberin (Oberin uses tb_DrawString instead).
    // This test validates the endianness fix worked correctly - colors should be correct even if
    // positioning is wrong. The reference image will show visual artifacts from the spacing bugs.
    
    EnsurePommeInit();
    
    Rect bounds = {0, 0, 128, 64};
    GWorldPtr gw;
    REQUIRE(NewGWorld(&gw, 32, &bounds, nullptr, nullptr, 0) == noErr);
    
    CGrafPtr savedPort;
    GDHandle savedDevice;
    GetGWorld(&savedPort, &savedDevice);
    SetGWorld(gw, nullptr);
    
    // Clear to light gray
    RGBColor gray = {49152, 49152, 49152};
    RGBForeColor(&gray);
    Rect fullRect = {0, 0, 128, 64};
    PaintRect(&fullRect);
    
    // Draw green text
    RGBColor green = {0, 65535, 0};
    RGBForeColor(&green);
    
    MoveTo(10, 20);
    DrawChar('A');
    DrawChar('B');
    DrawChar('C');
    
    MoveTo(10, 40);
    const char* text = "Test123";
    DrawStringC(text);
    
    // Read pixels
    PixMapHandle pm = GetGWorldPixMap(gw);
    uint32_t* pixels = (uint32_t*)GetPixBaseAddr(pm);
    
    Pomme::Graphics::ARGBPixmap result(128, 64);
    memcpy(result.data.data(), pixels, 128 * 64 * 4);
    
    ValidateReference(result, "drawchar_rendering", "DrawChar");
    
    SetGWorld(savedPort, savedDevice);
    DisposeGWorld(gw);
}

TEST_CASE("Combined drawing primitives pixel-perfect", "[regression][drawing][combined]") {
    EnsurePommeInit();
    
    // Create a more complex test scene
    Rect bounds = {0, 0, 100, 100};
    GWorldPtr gw;
    REQUIRE(NewGWorld(&gw, 32, &bounds, nullptr, nullptr, 0) == noErr);
    
    CGrafPtr savedPort;
    GDHandle savedDevice;
    GetGWorld(&savedPort, &savedDevice);
    SetGWorld(gw, nullptr);
    
    // Clear to black
    RGBColor black = {0, 0, 0};
    RGBForeColor(&black);
    Rect fullRect = {0, 0, 100, 100};
    PaintRect(&fullRect);
    
    // Draw colored shapes
    // Red rectangle
    RGBColor red = {65535, 0, 0};
    RGBForeColor(&red);
    Rect redRect = {10, 10, 40, 40};
    FrameRect(&redRect);
    
    // Green lines
    RGBColor green = {0, 65535, 0};
    RGBForeColor(&green);
    MoveTo(50, 10);
    LineTo(90, 10);
    MoveTo(50, 20);
    LineTo(90, 30);
    
    // Blue text
    RGBColor blue = {0, 0, 65535};
    RGBForeColor(&blue);
    MoveTo(10, 60);
    DrawChar('X');
    
    // Read pixels
    PixMapHandle pm = GetGWorldPixMap(gw);
    uint32_t* pixels = (uint32_t*)GetPixBaseAddr(pm);
    
    Pomme::Graphics::ARGBPixmap result(100, 100);
    memcpy(result.data.data(), pixels, 100 * 100 * 4);
    
    ValidateReference(result, "combined_drawing", "CombinedDrawing");
    
    SetGWorld(savedPort, savedDevice);
    DisposeGWorld(gw);
}
