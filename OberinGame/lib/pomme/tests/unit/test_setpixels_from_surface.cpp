#include "test_helpers.h"
#include "test_timing.h"
#include "Pomme.h"
#include "PommeGraphics.h"

using namespace Pomme::Graphics;
using namespace PommeTest;

TEST_CASE("SetPixelsFromSurface standalone copy and damage functionality", "[unit][surface]")
{
    START_TIMER("SetPixelsFromSurface standalone copy and damage functionality");
    Pomme::Graphics::Init();

    // Prepare a 2x2 source with distinct pixels
    uint32_t src[4] = {
        CreateTestPixel(10,20,30,255), CreateTestPixel(40,50,60,255),
        CreateTestPixel(70,80,90,255), CreateTestPixel(100,110,120,255)
    };

    // Clear damage
    ClearPortDamage();

    // Place at (1,1)
    SetPixelsFromSurface(src, 2, 2, 1, 1);

    // Verify damage
    REQUIRE(IsPortDamaged());
    Rect r; GetPortDamageRegion(&r);
    REQUIRE(r.left == 1);
    REQUIRE(r.top == 1);
    REQUIRE(r.right == 3);
    REQUIRE(r.bottom == 3);

    // Verify pixels copied
    int W=0,H=0,RB=0; auto* base = static_cast<uint32_t*>(GetCurrentPortPixelBuffer(&W,&H,&RB));
    REQUIRE(base[1*W + 1] == src[0]);
    REQUIRE(base[1*W + 2] == src[1]);
    REQUIRE(base[2*W + 1] == src[2]);
    REQUIRE(base[2*W + 2] == src[3]);
}

TEST_CASE("SetPixelsFromSurface standalone outside bounds behavior", "[unit][surface][clip]")
{
    START_TIMER("SetPixelsFromSurface standalone outside bounds behavior");
    Pomme::Graphics::Init();
    ClearPortDamage();

    uint32_t src[1] = { CreateTestPixel(1,2,3,255) };

    // Put outside: destX/destY beyond large positive coordinates
    SetPixelsFromSurface(src, 1, 1, 10000, 10000);
    REQUIRE_FALSE(IsPortDamaged());
}
