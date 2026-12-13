#include "test_helpers.h"
#include "test_timing.h"
#include "PommeGraphics.h"
#include <fstream>

using namespace Pomme::Graphics;
using namespace PommeTest;

TEST_CASE("Long-run PICT load baseline (fixed-iteration loop)", "[performance][long][baseline]") {
    START_TIMER("Long-run PICT load baseline (fixed-iteration loop)");
    const std::string path = "OberinGame/lib/pomme/tests/test_data/formats/misc/pict_2305x593_a.pict";
    if (!FileExists(path)) {
        INFO("Fixture missing: " << path);
        SUCCEED();
        return;
    }
    // Load file once into memory
    std::ifstream f(path, std::ios::binary);
    REQUIRE(f.is_open());
    std::string data((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());

    // Baseline note:
    // 2025-09-22: On dev machine, 100 iterations ~5.0–5.5s before major optimizations.
    // Update this comment with date + new time after optimizations.
    const size_t kIterations = 100;

    auto t0 = std::chrono::steady_clock::now();
    size_t bytesProcessed = 0;
    for (size_t i = 0; i < kIterations; i++) {
        std::istringstream iss(data);
        ARGBPixmap pm = ReadPICT(iss);
        bytesProcessed += pm.data.size();
    }
    auto t1 = std::chrono::steady_clock::now();
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(t1 - t0).count();

    INFO("Long-run baseline: iters=" << kIterations << ", elapsed=" << ms << " ms, bytesProcessed=" << bytesProcessed);
    // No assertion on timing; this test is intended to show trend over time as optimizations land.
    REQUIRE(kIterations > 0);
}
