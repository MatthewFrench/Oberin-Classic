#include "test_helpers.h"
#include "Pomme.h"
#include "PommeGraphics.h"

using namespace PommeTest;
using namespace Pomme::Graphics;

TEST_CASE("CopyMask handles destination rect beyond pixmap bounds", "[unit][copymask][bounds]") {
    EnsurePommeInit();
    
    // Create source, mask, and destination pixmaps
    Rect srcBounds = {0, 0, 64, 63};
    Rect maskBounds = {0, 0, 64, 63};
    Rect dstBounds = {0, 0, 562, 562};
    
    ARGBPixmap srcPM(63, 64);
    ARGBPixmap maskPM(63, 64);
    ARGBPixmap dstPM(562, 562);
    
    // Fill with test data
    srcPM.Fill(255, 0, 0);   // Red source
    maskPM.Fill(0, 0, 0);     // Black mask (should copy)
    dstPM.Fill(0, 255, 0);   // Green destination
    
    // Create PixMap structures
    PixMap srcPixMap = {srcBounds, 32, 0, (Ptr)&srcPM};
    PixMap maskPixMap = {maskBounds, 32, 0, (Ptr)&maskPM};
    PixMap dstPixMap = {dstBounds, 32, 0, (Ptr)&dstPM};
    
    // Reproduce crash scenario: destination rect extends beyond pixmap bounds
    Rect srcRect = {347, 321, 411, 384};   // 63×64
    Rect maskRect = {347, 321, 411, 384};  // 63×64
    Rect dstRect = {575, 544, 639, 607};   // Starts at Y=575, ends at Y=639 (beyond 562!)
    
    // This should NOT crash - should clip to valid bounds
    REQUIRE_NOTHROW(CopyMask(&srcPixMap, &maskPixMap, &dstPixMap, &srcRect, &maskRect, &dstRect));
    
    // Verify partial copy occurred where valid (top portion before out-of-bounds)
    // The clipped region should be from Y=575 to Y=561 (last valid row)
    // Nothing should be copied since entire dstRect is out of bounds (starts at 575, pixmap ends at 561)
}

TEST_CASE("CopyMask handles partial overlap with pixmap bounds", "[unit][copymask][bounds]") {
    EnsurePommeInit();
    
    // Scenario: destination rect partially overlaps pixmap
    Rect srcBounds = {0, 0, 100, 100};
    Rect dstBounds = {0, 0, 200, 200};
    
    ARGBPixmap srcPM(100, 100);
    ARGBPixmap maskPM(100, 100);
    ARGBPixmap dstPM(200, 200);
    
    srcPM.Fill(255, 0, 0);    // Red
    maskPM.Fill(0, 0, 0);      // Black mask
    dstPM.Fill(0, 255, 0);    // Green
    
    PixMap srcPixMap = {srcBounds, 32, 0, (Ptr)&srcPM};
    PixMap maskPixMap = {srcBounds, 32, 0, (Ptr)&maskPM};
    PixMap dstPixMap = {dstBounds, 32, 0, (Ptr)&dstPM};
    
    // Destination rect extends beyond pixmap (150-250 when pixmap is 0-200)
    Rect srcRect = {0, 0, 100, 100};
    Rect maskRect = {0, 0, 100, 100};
    Rect dstRect = {150, 150, 250, 250};  // Bottom-right extends 50 pixels beyond bounds
    
    // Should clip and copy only the valid region (150-200)
    REQUIRE_NOTHROW(CopyMask(&srcPixMap, &maskPixMap, &dstPixMap, &srcRect, &maskRect, &dstRect));
    
    // Verify the valid region (150-199) was copied
    // Pixel at (150, 150) should be red (from source)
    uint32_t pixel = *dstPM.GetPtr(150, 150);
    uint8_t r = (pixel >> 16) & 0xFF;
    REQUIRE(r > 200);  // Should be red, not green
}

TEST_CASE("CopyMask handles non-zero destination bounds origin", "[unit][copymask][bounds]") {
    EnsurePommeInit();
    
    // Destination with non-zero origin (like Oberin's offset graphics)
    Rect srcBounds = {0, 0, 50, 50};
    Rect maskBounds = {0, 0, 50, 50};
    Rect dstBounds = {100, 100, 300, 300};  // Origin at (100, 100), not (0, 0)
    
    ARGBPixmap srcPM(50, 50);
    ARGBPixmap maskPM(50, 50);
    ARGBPixmap dstPM(200, 200);  // 200×200 pixmap
    
    srcPM.Fill(255, 0, 0);    // Red source
    maskPM.Fill(0, 0, 0);      // Black mask (copy all)
    dstPM.Fill(0, 255, 0);    // Green background
    
    PixMap srcPixMap = {srcBounds, 32, 0, (Ptr)&srcPM};
    PixMap maskPixMap = {maskBounds, 32, 0, (Ptr)&maskPM};
    PixMap dstPixMap = {dstBounds, 32, 0, (Ptr)&dstPM};
    
    // Copy to destination with offset origin
    // srcRect: (0,0,50,50) in source space
    // dstRect: (150,150,200,200) in destination space (origin 100,100)
    Rect srcRect = {0, 0, 50, 50};
    Rect maskRect = {0, 0, 50, 50};
    Rect dstRect = {150, 150, 200, 200};
    
    // Should handle non-zero origin correctly without crash
    REQUIRE_NOTHROW(CopyMask(&srcPixMap, &maskPixMap, &dstPixMap, &srcRect, &maskRect, &dstRect));
    
    // Verify copy occurred at correct position
    // In destination coordinate space (150, 150) maps to pixmap position (50, 50)
    // because dstBounds origin is (100, 100)
    uint32_t pixel = *dstPM.GetPtr(50, 50);
    uint8_t r = (pixel >> 16) & 0xFF;
    REQUIRE(r > 200);  // Should be red from source, not green
}

TEST_CASE("CopyMask handles srcRect/maskRect beyond their pixmap bounds", "[unit][copymask][bounds]") {
    EnsurePommeInit();
    
    // Critical regression test: srcRect and maskRect extend beyond their pixmap bounds
    // This caused crashes with negative GetPtr coordinates before the fix
    Rect srcBounds = {0, 0, 50, 50};
    Rect maskBounds = {0, 0, 50, 50};
    Rect dstBounds = {0, 0, 100, 100};
    
    ARGBPixmap srcPM(50, 50);
    ARGBPixmap maskPM(50, 50);
    ARGBPixmap dstPM(100, 100);
    
    srcPM.Fill(255, 0, 0);
    maskPM.Fill(0, 0, 0);
    dstPM.Fill(0, 255, 0);
    
    PixMap srcPixMap = {srcBounds, 32, 0, (Ptr)&srcPM};
    PixMap maskPixMap = {maskBounds, 32, 0, (Ptr)&maskPM};
    PixMap dstPixMap = {dstBounds, 32, 0, (Ptr)&dstPM};
    
    // srcRect and maskRect have negative top/left (extends beyond bounds)
    // This tests that GetPtr is called with clamped absolute coordinates
    Rect srcRect = {-10, -10, 40, 40};
    Rect maskRect = {-10, -10, 40, 40};
    Rect dstRect = {10, 10, 60, 60};
    
    // Should NOT crash with negative GetPtr coordinates
    REQUIRE_NOTHROW(CopyMask(&srcPixMap, &maskPixMap, &dstPixMap, &srcRect, &maskRect, &dstRect));
    
    // Verify partial copy occurred (only valid region was copied)
    // The valid src region is (0,0,40,40) which maps to dst (20,20,60,60)
    uint32_t pixel = *dstPM.GetPtr(30, 30);
    uint8_t r = (pixel >> 16) & 0xFF;
    REQUIRE(r > 200);  // Should be red from source
}

TEST_CASE("CopyMask clips all four edges correctly", "[unit][copymask][bounds]") {
    EnsurePommeInit();
    
    // Test clipping on all edges: top, left, bottom, right
    Rect srcBounds = {0, 0, 100, 100};
    Rect dstBounds = {0, 0, 50, 50};  // Smaller destination
    
    ARGBPixmap srcPM(100, 100);
    ARGBPixmap maskPM(100, 100);
    ARGBPixmap dstPM(50, 50);
    
    srcPM.Fill(255, 0, 0);
    maskPM.Fill(0, 0, 0);
    dstPM.Fill(0, 255, 0);
    
    PixMap srcPixMap = {srcBounds, 32, 0, (Ptr)&srcPM};
    PixMap maskPixMap = {srcBounds, 32, 0, (Ptr)&maskPM};
    PixMap dstPixMap = {dstBounds, 32, 0, (Ptr)&dstPM};
    
    // Destination rect extends beyond all four edges
    Rect srcRect = {0, 0, 100, 100};
    Rect maskRect = {0, 0, 100, 100};
    Rect dstRect = {-10, -10, 60, 60};  // Extends beyond all edges
    
    // Should clip to (0, 0, 50, 50) and copy without crash
    REQUIRE_NOTHROW(CopyMask(&srcPixMap, &maskPixMap, &dstPixMap, &srcRect, &maskRect, &dstRect));
    
    // Verify center pixel was copied
    uint32_t pixel = *dstPM.GetPtr(25, 25);
    uint8_t r = (pixel >> 16) & 0xFF;
    REQUIRE(r > 200);
}
