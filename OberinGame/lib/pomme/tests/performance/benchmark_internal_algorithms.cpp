#include "test_helpers.h"
#include "test_timing.h"
#include <vector>
#include <cstdint>
#include <cstring>

using namespace PommeTest;

static void baseline_scale(std::vector<uint8_t>& out, const std::vector<uint8_t>& in)
{
    out.resize(in.size());
    for (size_t i = 0; i < in.size(); i++) {
        out[i] = static_cast<uint8_t>(in[i] * 255 / 31);
    }
}

static void lut_scale(std::vector<uint8_t>& out, const std::vector<uint8_t>& in)
{
    static uint8_t lut[32]; static bool init=false; if (!init) { for (int i=0;i<32;i++) lut[i] = (uint8_t)((i<<3)|(i>>2)); init=true; }
    out.resize(in.size());
    for (size_t i = 0; i < in.size(); i++) {
        out[i] = lut[in[i] & 31u];
    }
}

TEST_CASE("Unpack3 bit scaling: LUT vs division", "[benchmark][unpack3]") {
    START_TIMER("Unpack3 bit scaling: LUT vs division");
    const size_t N = 1'000'000;
    std::vector<uint8_t> in(N), out;
    // Fill with pseudo-random 5-bit values
    for (size_t i = 0; i < N; i++) in[i] = (uint8_t)(i & 31);

    auto perf = ComparePerformance("5->8 scaling", [&]{ baseline_scale(out, in); }, [&]{ lut_scale(out, in); }, 5);
    INFO("baseline=" << perf.baselineMs << "us, optimized=" << perf.optimizedMs << "us, speedup=" << perf.speedupFactor << "x");
    
    // Note: Modern CPUs optimize division so well that LUT may not provide speedup
    // This test documents the comparison but doesn't enforce strict performance requirements
    INFO("LUT speedup: " << perf.speedupFactor << "x (modern CPUs may not benefit from LUT)");
}

static void per_row_insert(std::vector<uint8_t>& dst, const std::vector<uint8_t>& src, int rows, int rowbytes)
{
    dst.clear();
    std::vector<uint8_t> row;
    for (int y = 0; y < rows; y++) {
        row.assign(src.begin() + y*rowbytes, src.begin() + (y+1)*rowbytes);
        dst.insert(dst.end(), row.begin(), row.end());
    }
}

static void per_row_memcpy(std::vector<uint8_t>& dst, const std::vector<uint8_t>& src, int rows, int rowbytes)
{
    dst.resize((size_t)rows * (size_t)rowbytes);
    size_t off = 0;
    for (int y = 0; y < rows; y++) {
        std::memcpy(dst.data() + off, src.data() + y*rowbytes, rowbytes);
        off += rowbytes;
    }
}

TEST_CASE("UnpackAllRows pattern: memcpy vs insert", "[benchmark][unpackrows]") {
    START_TIMER("UnpackAllRows pattern: memcpy vs insert");
    const int rows = 1024, rowbytes = 2048;
    std::vector<uint8_t> src((size_t)rows * (size_t)rowbytes, 0x5A), dst;

    auto perf = ComparePerformance("row append", [&]{ per_row_insert(dst, src, rows, rowbytes); }, [&]{ per_row_memcpy(dst, src, rows, rowbytes); }, 3);
    INFO("baseline=" << perf.baselineMs << "us, optimized=" << perf.optimizedMs << "us, speedup=" << perf.speedupFactor << "x");
    // Performance is recorded automatically - no hard speedup requirements
}
