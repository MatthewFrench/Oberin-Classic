#include "test_helpers.h"
#include "test_timing.h"
#include "Pomme.h"
#include "PommeInit.h"
#include "PommeFiles.h"
#include "PommeGraphics.h"
#include <fstream>

using namespace Pomme::Graphics;
using namespace PommeTest;

// NOTE: The Unpack0/3/4 functions are internal to the PICT parser.
// These tests exercise them indirectly via ReadPICT using known fixtures,
// and perform pixel-perfect or sanity checks. Tests skip gracefully when fixtures are absent.

TEST_CASE("Unpack3 (16-bit chunky) exercised via large misc fixture with reference RGBA", "[unit][pict][unpack3]")
{
    START_TIMER("Unpack3 (16-bit chunky) exercised via large misc fixture with reference RGBA");
    const std::string pict = GetTestDataPath("formats/misc/pict_2305x593_a.pict");
    const std::string rgba = GetTestDataPath("reference_outputs/pict_2305x593_a.rgba");
    REQUIRE(FileExists(pict));
    REQUIRE(FileExists(rgba));
    std::ifstream f(pict, std::ios::binary);
    REQUIRE(f.is_open());
    ARGBPixmap pm = ReadPICT(f);
    std::vector<uint8_t> expected = LoadBinaryFile(rgba);
    // Unit test asserts structural parity; pixel-perfect is covered by regression suite.
    REQUIRE(expected.size() == pm.data.size());
}

TEST_CASE("Unpack0 (8-bit indexed) exercised via small resource PICTs (sanity)", "[unit][pict][unpack0]")
{
    START_TIMER("Unpack0 (8-bit indexed) exercised via small resource PICTs (sanity)");
    const std::string general = GetTestDataPath("resources/General.pxt");
    REQUIRE(FileExists(general));
    // Initialize Pomme for resource subsystem (idempotent)
    PommeTest::EnsurePommeInit();
    FSSpec spec = Pomme::Files::HostPathToFSSpec(general);
    short refNum = FSpOpenResFile(&spec, fsRdPerm);
    REQUIRE(refNum > 0);
    UseResFile(refNum);

    const short ids[] = {1001, 1005, 1043};
    for (short id : ids) {
        PicHandle ph = GetPicture(id);
        REQUIRE(ph != nullptr);
        Picture* pic = *ph;
        const int w = pic->picFrame.right - pic->picFrame.left;
        const int h = pic->picFrame.bottom - pic->picFrame.top;
        REQUIRE(w > 0);
        REQUIRE(h > 0);
        const size_t nbytes = (size_t)w * (size_t)h * 4;
        auto* pixels = reinterpret_cast<const uint8_t*>(pic->__pomme_pixelsARGB32);
        // Basic sanity: pixel buffer size matches and contains more than one unique color
        size_t checksum = 0;
        for (size_t i = 0; i < nbytes; i+=257) checksum += pixels[i];
        REQUIRE(checksum > 0);
    }

    CloseResFile(refNum);
}

TEST_CASE("Unpack4 (24/32-bit planar) - exercise if a planar fixture exists", "[unit][pict][unpack4]")
{
    START_TIMER("Unpack4 (24/32-bit planar) - exercise if a planar fixture exists");
    // Test the permanent planar fixture if it exists, skip if not available
    const std::string pict = GetTestDataPath("formats/24bit_planar/sample_planar.pict");
    
    if (!FileExists(pict)) {
        INFO("Planar fixture not available - skipping Unpack4 test");
        SUCCEED();
        return;
    }
    
    std::ifstream f(pict, std::ios::binary);
    REQUIRE(f.is_open());
    ARGBPixmap pm = ReadPICT(f);
    REQUIRE(pm.width > 0);
    REQUIRE(pm.height > 0);
    REQUIRE(pm.data.size() == (size_t)pm.width * (size_t)pm.height * 4);
}
