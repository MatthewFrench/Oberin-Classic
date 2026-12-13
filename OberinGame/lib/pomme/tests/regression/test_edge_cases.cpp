#include "test_helpers.h"
#include "test_timing.h"
#include "PommeGraphics.h"
#include <sstream>

using namespace Pomme::Graphics;

TEST_CASE("Truncated PICT stream does not crash and throws", "[regression][pict]") {
    START_TIMER("Truncated PICT stream does not crash and throws");
    std::string truncated = std::string(16, '\0'); // too short to be valid
    std::istringstream iss(truncated);
    REQUIRE_THROWS(ReadPICT(iss));
}
