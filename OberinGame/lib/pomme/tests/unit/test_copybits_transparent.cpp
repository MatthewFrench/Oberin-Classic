#include "test_helpers.h"
#include "test_timing.h"
#include "Pomme.h"
#include "PommeGraphics.h"
#include "PommeEnums.h"

using namespace Pomme;
using namespace Pomme::Graphics;

static Rect MakeRect(short l, short t, short r, short b) {
    Rect rc; rc.left=l; rc.top=t; rc.right=r; rc.bottom=b; return rc;
}

TEST_CASE("CopyBits standalone transparent mode with penBG", "[unit][copybits]") {
    START_TIMER("CopyBits standalone transparent mode with penBG");
    // Initialize graphics subsystem
    Pomme::Graphics::Init();

    // Create 2x1 source and destination offscreen worlds
    GWorldPtr srcGW = nullptr; GWorldPtr dstGW = nullptr;
    Rect bounds = MakeRect(0, 0, 2, 1);
    REQUIRE(NewGWorld(&srcGW, /*pixelDepth*/32, &bounds, nullptr, nullptr, 0) == noErr);
    REQUIRE(NewGWorld(&dstGW, /*pixelDepth*/32, &bounds, nullptr, nullptr, 0) == noErr);

    // Access pixmaps
    PixMapHandle srcPMH = GetGWorldPixMap(srcGW);
    PixMapHandle dstPMH = GetGWorldPixMap(dstGW);
    auto* srcPixels = reinterpret_cast<UInt32*>(GetPixBaseAddr(srcPMH));
    auto* dstPixels = reinterpret_cast<UInt32*>(GetPixBaseAddr(dstPMH));

    // Set background color (opaque green) and prepare source pixels
    RGBBackColor2(0x00FF00); // 0xFF00FF00 ARGB-packed
    const UInt32 bgARGB = 0xFF00FF00;
    const UInt32 redARGB = 0xFFFF0000;
    const UInt32 blueARGB = 0xFF0000FF;

    // src: [ bg , red ]
    srcPixels[0] = bgARGB;
    srcPixels[1] = redARGB;

    // dst initial: [ blue , blue ]
    dstPixels[0] = blueARGB;
    dstPixels[1] = blueARGB;

    // Copy with transparency
    Rect srcRect = bounds;
    Rect dstRect = bounds;
    CopyBits(*GetGWorldPixMap(srcGW), *GetGWorldPixMap(dstGW), &srcRect, &dstRect, srcCopy | transparent, nullptr);

    // Verify: dst[0] unchanged (bg should not overwrite), dst[1] replaced with red
    REQUIRE(dstPixels[0] == blueARGB);
    REQUIRE(dstPixels[1] == redARGB);
}
