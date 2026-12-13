#include "test_helpers.h"
#include "test_timing.h"
#include "Pomme.h"
#include "PommeGraphics.h"
#include "PommeEnums.h"

using namespace Pomme;
using namespace Pomme::Graphics;

static Rect R(short l, short t, short r, short b) { Rect rc{t,l,b,r}; return rc; }

TEST_CASE("CopyMask standalone black mask selective copying", "[unit][copymask]") {
    START_TIMER("CopyMask standalone black mask selective copying");
    Pomme::Graphics::Init();

    // 2x1 images
    Rect bounds = R(0,0,2,1);
    GWorldPtr srcGW=nullptr, dstGW=nullptr, maskGW=nullptr;
    REQUIRE(NewGWorld(&srcGW, 32, &bounds, nullptr, nullptr, 0) == noErr);
    REQUIRE(NewGWorld(&dstGW, 32, &bounds, nullptr, nullptr, 0) == noErr);
    REQUIRE(NewGWorld(&maskGW,32, &bounds, nullptr, nullptr, 0) == noErr);

    auto* src = reinterpret_cast<UInt32*>(GetPixBaseAddr(GetGWorldPixMap(srcGW)));
    auto* dst = reinterpret_cast<UInt32*>(GetPixBaseAddr(GetGWorldPixMap(dstGW)));
    auto* msk = reinterpret_cast<UInt32*>(GetPixBaseAddr(GetGWorldPixMap(maskGW)));

    const UInt32 RED  = 0xFFFF0000;
    const UInt32 BLUE = 0xFF0000FF;
    const UInt32 WHITE= 0xFFFFFFFF;
    const UInt32 BLACK= 0xFF000000;

    // src: [RED, RED]
    src[0]=RED; src[1]=RED;
    // dst: [BLUE, BLUE]
    dst[0]=BLUE; dst[1]=BLUE;
    // mask: [WHITE, BLACK] => keep dst[0], copy src[1]
    msk[0]=WHITE; msk[1]=BLACK;

    Rect srcRect=bounds, dstRect=bounds, maskRect=bounds;
    CopyMask(*GetGWorldPixMap(srcGW), *GetGWorldPixMap(maskGW), *GetGWorldPixMap(dstGW), &srcRect, &maskRect, &dstRect);

    REQUIRE(dst[0] == BLUE);
    REQUIRE(dst[1] == RED);
}

TEST_CASE("CopyMask preserves grayscale threshold semantics", "[unit][copymask]") {
    START_TIMER("CopyMask preserves grayscale threshold semantics");
    Pomme::Graphics::Init();

    Rect bounds = R(0,0,2,1);
    GWorldPtr srcGW=nullptr, dstGW=nullptr, maskGW=nullptr;
    REQUIRE(NewGWorld(&srcGW, 32, &bounds, nullptr, nullptr, 0) == noErr);
    REQUIRE(NewGWorld(&dstGW, 32, &bounds, nullptr, nullptr, 0) == noErr);
    REQUIRE(NewGWorld(&maskGW,32, &bounds, nullptr, nullptr, 0) == noErr);

    auto* src = reinterpret_cast<UInt32*>(GetPixBaseAddr(GetGWorldPixMap(srcGW)));
    auto* dst = reinterpret_cast<UInt32*>(GetPixBaseAddr(GetGWorldPixMap(dstGW)));
    auto* msk = reinterpret_cast<UInt32*>(GetPixBaseAddr(GetGWorldPixMap(maskGW)));

    const UInt32 RED   = 0xFFFF0000;
    const UInt32 BLUE  = 0xFF0000FF;
    const UInt32 DARK  = 0xFF7F7F7F; // average 127 -> copy
    const UInt32 LIGHT = 0xFF808080; // average 128 -> keep destination

    src[0]=RED; src[1]=RED;
    dst[0]=BLUE; dst[1]=BLUE;
    msk[0]=DARK; msk[1]=LIGHT;

    Rect srcRect=bounds, dstRect=bounds, maskRect=bounds;
    CopyMask(*GetGWorldPixMap(srcGW), *GetGWorldPixMap(maskGW), *GetGWorldPixMap(dstGW), &srcRect, &maskRect, &dstRect);

    REQUIRE(dst[0] == RED);
    REQUIRE(dst[1] == BLUE);
}
