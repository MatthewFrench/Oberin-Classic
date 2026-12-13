#include "test_helpers.h"
#include "test_timing.h"
#include "Pomme.h"
#include "PommeGraphics.h"

using namespace Pomme::Graphics;
using namespace PommeTest;

static void FillCurrentPort(uint32_t pixel)
{
    int w=0,h=0,rb=0; 
    auto* buf = static_cast<uint32_t*>(GetCurrentPortPixelBuffer(&w,&h,&rb));
    REQUIRE(buf != nullptr);
    for (int i=0;i<w*h;i++) buf[i]=pixel;
}

TEST_CASE("DrawARGBPixmap standalone draw and damage functionality", "[unit][draw]")
{
    START_TIMER("DrawARGBPixmap standalone draw and damage functionality");
    Pomme::Graphics::Init();

    const uint32_t BG = CreateTestPixel(1,2,3,255); // 0xFF010203
    FillCurrentPort(BG);

    // Create a 3x2 pixmap filled with red
    ARGBPixmap pm(3,2);
    pm.Fill(255,0,0,255);

    // Draw at (5,7)
    DrawARGBPixmap(5,7, pm);

    // Verify pixels in drawn area are red
    int W=0,H=0,RB=0; auto* base = static_cast<uint32_t*>(GetCurrentPortPixelBuffer(&W,&H,&RB));
    for (int dy=0; dy<2; dy++) {
        for (int dx=0; dx<3; dx++) {
            REQUIRE(base[(7+dy)*W + (5+dx)] == CreateTestPixel(255,0,0,255));
        }
    }
    // Verify a pixel outside stayed background
    REQUIRE(base[0] == BG);

    // Verify damage region equals drawn rect
    REQUIRE(IsPortDamaged());
    Rect r; GetPortDamageRegion(&r);
    REQUIRE(r.left == 5);
    REQUIRE(r.top == 7);
    REQUIRE(r.right == 8);
    REQUIRE(r.bottom == 9);
}

TEST_CASE("DrawARGBPixmap standalone clipping boundaries", "[unit][draw][clip]")
{
    START_TIMER("DrawARGBPixmap standalone clipping boundaries");
    Pomme::Graphics::Init();
    const uint32_t BG = CreateTestPixel(9,9,9,255);
    FillCurrentPort(BG);

    ARGBPixmap pm(4,3);
    pm.Fill(0,255,0,255); // green

    // Draw partly outside (negative coordinates)
    DrawARGBPixmap(-1,-1, pm);

    int W=0,H=0,RB=0; auto* base = static_cast<uint32_t*>(GetCurrentPortPixelBuffer(&W,&H,&RB));
    // Only pixels (0..2,0..1) should be drawn
    for (int y=0; y<2; y++) {
        for (int x=0; x<3; x++) {
            REQUIRE(base[y*W + x] == CreateTestPixel(0,255,0,255));
        }
    }
    // A pixel outside drawn area remains background
    REQUIRE(base[2*W + 3] == BG);
}
