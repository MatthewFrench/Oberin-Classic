#include "test_helpers.h"
#include "test_timing.h"
#include "Pomme.h"
#include "PommeGraphics.h"
#include "PommeMemory.h"

using namespace Pomme::Graphics;
using namespace PommeTest;

// Helper: create a PicHandle with embedded ARGB pixels (0xAARRGGBB invariant)
static PicHandle MakeSyntheticPicture(short width, short height, uint32_t fillPixel)
{
    const int totalPixels = width * height;
    const int bytes = totalPixels * 4;

    PicHandle ph = (PicHandle) NewHandle(int(sizeof(Picture) + bytes));
    REQUIRE(ph != nullptr);

    Picture& pic = **ph;
    Ptr pixels = (Ptr)*ph + sizeof(Picture);

    // Set geometry
    pic.picFrame.left = 0;
    pic.picFrame.top = 0;
    pic.picFrame.right = width;
    pic.picFrame.bottom = height;
    pic.picSize = -1;

    // Point Picture pixel pointer to our embedded storage
    pic.__pomme_pixelsARGB32 = pixels;

    // Fill with provided pixel value
    uint32_t* dst = reinterpret_cast<uint32_t*>(pic.__pomme_pixelsARGB32);
    for (int i = 0; i < totalPixels; i++) dst[i] = fillPixel;

    return ph;
}

TEST_CASE("ClonePicture performs deep copy and preserves metadata", "[unit][picture][clone]")
{
    START_TIMER("ClonePicture performs deep copy and preserves metadata");
    const short w = 8, h = 4;
    const uint32_t P0 = 0xFF112233; // AARRGGBB

    PicHandle original = MakeSyntheticPicture(w, h, P0);

    // Mutate a few pixels in original to non-uniform values
    {
        Picture* pic = *original;
        uint32_t* px = reinterpret_cast<uint32_t*>(pic->__pomme_pixelsARGB32);
        px[0] = 0xFF000000; // black
        px[1] = 0xFFFFFFFF; // white
        px[w + 2] = 0xFFFF0000; // red
    }

    PicHandle cloned = ClonePicture(original);
    REQUIRE(cloned != nullptr);

    Picture* opic = *original;
    Picture* cpic = *cloned;

    // Geometry preserved
    REQUIRE(cpic->picFrame.left == opic->picFrame.left);
    REQUIRE(cpic->picFrame.top == opic->picFrame.top);
    REQUIRE(cpic->picFrame.right == opic->picFrame.right);
    REQUIRE(cpic->picFrame.bottom == opic->picFrame.bottom);

    const int total = (opic->picFrame.right - opic->picFrame.left) * (opic->picFrame.bottom - opic->picFrame.top);

    // Distinct storage (deep copy)
    REQUIRE(cpic->__pomme_pixelsARGB32 != opic->__pomme_pixelsARGB32);

    // Pixel-for-pixel equality
    auto* osrc = reinterpret_cast<const uint32_t*>(opic->__pomme_pixelsARGB32);
    auto* csrc = reinterpret_cast<const uint32_t*>(cpic->__pomme_pixelsARGB32);
    for (int i = 0; i < total; i++) {
        REQUIRE(csrc[i] == osrc[i]);
    }
}

TEST_CASE("ClonePicture remains valid after original handle is disposed", "[unit][picture][clone]")
{
    START_TIMER("ClonePicture remains valid after original handle is disposed");
    const short w = 6, h = 3;

    PicHandle original = MakeSyntheticPicture(w, h, 0xFF556677);
    REQUIRE(original != nullptr);

    {
        Picture* pic = *original;
        uint32_t* px = reinterpret_cast<uint32_t*>(pic->__pomme_pixelsARGB32);
        px[0] = 0xFF000000;
        px[1] = 0xFFFFFFFF;
        px[2] = 0xFF00FF00;
    }

    PicHandle cloned = ClonePicture(original);
    REQUIRE(cloned != nullptr);

    DisposeHandle((Handle)original);

    Picture* cpic = *cloned;
    REQUIRE(cpic != nullptr);
    REQUIRE(cpic->picFrame.right - cpic->picFrame.left == w);
    REQUIRE(cpic->picFrame.bottom - cpic->picFrame.top == h);

    auto* csrc = reinterpret_cast<const uint32_t*>(cpic->__pomme_pixelsARGB32);
    REQUIRE(csrc[0] == 0xFF000000);
    REQUIRE(csrc[1] == 0xFFFFFFFF);
    REQUIRE(csrc[2] == 0xFF00FF00);

    DisposeHandle((Handle)cloned);
}
