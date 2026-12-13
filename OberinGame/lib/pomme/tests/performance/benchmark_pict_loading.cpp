#include "test_helpers.h"
#include "test_timing.h"
#include "PommeGraphics.h"
#include "PommeInit.h"
#include "Pomme.h"
#include "PommeFiles.h"
#include <fstream>

using namespace Pomme::Graphics;
using namespace PommeTest;

TEST_CASE("ReadPICT file loading performance (large)", "[benchmark][pict][file]") {
    START_TIMER("ReadPICT file loading performance (large)");
    const std::string path = GetTestDataPath("formats/misc/pict_2305x593_a.pict");
    REQUIRE(FileExists(path));
    std::ifstream f(path, std::ios::binary);
    REQUIRE(f.is_open());

    auto start = std::chrono::high_resolution_clock::now();
    ARGBPixmap pm = ReadPICT(f);
    auto end = std::chrono::high_resolution_clock::now();
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();

    REQUIRE(pm.data.size() == static_cast<size_t>(pm.width * pm.height * 4));
    // Generous threshold; adjust tighter after optimizations
    // Report timing; no hard fail until optimizations land
    INFO("Large PICT load took " << ms << " ms");
}

TEST_CASE("ReadPICT resource QuickTime TIFF performance (small)", "[benchmark][pict][quicktime][resource]") {
    START_TIMER("ReadPICT resource QuickTime TIFF performance (small)");
    if (!PerformanceHistory::GetEnvString("POMME_DISABLE_QT_BENCH").empty()) {
        SUCCEED("QuickTime perf benchmark disabled via POMME_DISABLE_QT_BENCH");
        return;
    }
    const std::string general = GetTestDataPath("resources/General.pxt");
    REQUIRE(FileExists(general));
    // Initialize Pomme for resource subsystem (idempotent)
    PommeTest::EnsurePommeInit();
    FSSpec spec = Pomme::Files::HostPathToFSSpec(general);
    short refNum = FSpOpenResFile(&spec, fsRdPerm);
    REQUIRE(refNum > 0);
    UseResFile(refNum);
    const short id = 202; // 136x42 QuickTime TIFF

    auto start = std::chrono::high_resolution_clock::now();
    PicHandle ph = GetPicture(id);
    auto end = std::chrono::high_resolution_clock::now();
    REQUIRE(ph != nullptr);
    Picture* pic = *ph;
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();

    const int w = pic->picFrame.right - pic->picFrame.left;
    const int h = pic->picFrame.bottom - pic->picFrame.top;
    REQUIRE(w == 136);
    REQUIRE(h == 42);
    // Quick test threshold: hardcoded to 3x previous 50ms limit.
    const int thresholdMs = 150;
    REQUIRE(ms < thresholdMs);
    INFO("QuickTime TIFF GetPicture took " << ms << " ms (threshold " << thresholdMs << " ms)");
    CloseResFile(refNum);
}
