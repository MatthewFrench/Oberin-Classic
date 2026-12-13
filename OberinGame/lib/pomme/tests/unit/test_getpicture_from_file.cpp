#include "test_helpers.h"
#include "test_timing.h"
#include "PommeGraphics.h"
#include "PommeFiles.h"
#include "Pomme.h"
#include <fstream>

using namespace Pomme::Graphics;
using namespace PommeTest;

// Test GetPictureFromFile API - loads PICT from disk via FSSpec
// Validates: file I/O path, Picture handle creation, pixel data integrity
// Fixed Nov 8, 2025: Added EnsurePommeInit() to prevent null pointer crash in HostPathToFSSpec
TEST_CASE("GetPictureFromFile loads PICT from disk when fixture present", "[unit][picture][file]")
{
    START_TIMER("GetPictureFromFile loads PICT from disk when fixture present");
    EnsurePommeInit();  // Required: initializes Pomme volume system for HostPathToFSSpec
    
    const std::string pict = GetTestDataPath("formats/misc/pict_2305x593_b.pict");
    REQUIRE(FileExists(pict));

    // Build FSSpec and call public API that wraps the internal GetPictureFromStream
    FSSpec spec = Pomme::Files::HostPathToFSSpec(pict);
    PicHandle ph = GetPictureFromFile(&spec);
    REQUIRE(ph != nullptr);

    Picture* pic = *ph;
    const int w = pic->picFrame.right - pic->picFrame.left;
    const int h = pic->picFrame.bottom - pic->picFrame.top;
    REQUIRE(w > 0);
    REQUIRE(h > 0);
    const size_t nbytes = (size_t)w * (size_t)h * 4;

    auto* pixels = reinterpret_cast<const uint8_t*>(pic->__pomme_pixelsARGB32);
    // Spot check: buffer appears valid and not all zeros
    size_t checksum = 0;
    for (size_t i = 0; i < nbytes; i += 1024) checksum += pixels[i];
    REQUIRE(checksum > 0);
}
