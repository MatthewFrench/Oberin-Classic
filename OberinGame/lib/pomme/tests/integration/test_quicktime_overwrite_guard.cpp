#include "test_helpers.h"
#include "test_timing.h"
#include "Pomme.h"
#include "PommeInit.h"
#include "PommeFiles.h"
#include <unordered_set>

using namespace PommeTest;

static int width_from_rect(const Rect& r){ return r.right - r.left; }
static int height_from_rect(const Rect& r){ return r.bottom - r.top; }

TEST_CASE("QuickTime images ignore subsequent raster ops (resource id 1239)", "[integration][pict][quicktime]")
{
    START_TIMER("QuickTime images ignore subsequent raster ops (resource id 1239)");
    const std::string generalPosix = GetTestDataPath("resources/General.pxt");
    REQUIRE(FileExists(generalPosix));

    // Initialize Pomme for resource subsystem
    PommeTest::EnsurePommeInit();
    FSSpec spec = Pomme::Files::HostPathToFSSpec(generalPosix);
    short refNum = FSpOpenResFile(&spec, fsRdPerm);
    REQUIRE(refNum > 0);
    UseResFile(refNum);

    // 1239 previously rendered QT symbol when raster ops overwrote QT image; ensure it's a real icon now
    const short id = 1239;
    PicHandle ph = GetPicture(id);
    REQUIRE(ph != nullptr);

    Picture* pic = *ph;
    const int w = width_from_rect(pic->picFrame);
    const int h = height_from_rect(pic->picFrame);
    REQUIRE(w > 0);
    REQUIRE(h > 0);

    const auto* pixels = reinterpret_cast<const uint32_t*>(pic->__pomme_pixelsARGB32);
    // Count unique RGB colors, QT symbol was strictly B/W; require > 2 colors to prove not monochrome logo
    std::unordered_set<uint32_t> colors;
    for (int i = 0; i < w*h; i++) colors.insert(pixels[i] & 0x00FFFFFF);
    REQUIRE(colors.size() > 2);

    CloseResFile(refNum);
}
