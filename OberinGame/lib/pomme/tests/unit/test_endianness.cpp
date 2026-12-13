#include "test_helpers.h"
#include "test_timing.h"
#include "PommeGraphics.h"

using namespace Pomme::Graphics;
using namespace PommeTest;

TEST_CASE("ARGB-packed invariant: GetPtr deref yields 0xAARRGGBB regardless of host endianness", "[unit][endianness][argb]")
{
    START_TIMER("ARGB-packed invariant: GetPtr deref yields 0xAARRGGBB regardless of host endianness");
    ARGBPixmap pm(2, 2);

    // Fill with a known color
    const uint8_t R = 0x12, G = 0x34, B = 0x56, A = 0xAB;
    pm.Fill(R, G, B, A);

    // Create expected ARGB-packed 32-bit value
    const uint32_t expected = CreateTestPixel(R, G, B, A); // 0xAARRGGBB

    // Verify a few pixels
    REQUIRE(*pm.GetPtr(0, 0) == expected);
    REQUIRE(*pm.GetPtr(1, 0) == expected);
    REQUIRE(*pm.GetPtr(0, 1) == expected);
    REQUIRE(*pm.GetPtr(1, 1) == expected);
}

TEST_CASE("Byte-level layout maps to invariant (helper validates both BE/LE)", "[unit][endianness][bytes]")
{
    START_TIMER("Byte-level layout maps to invariant (helper validates both BE/LE)");
    ARGBPixmap pm(1, 1);
    pm.Fill(0x9A, 0xBC, 0xDE, 0xF0);

    // ValidateEndianness checks the correct byte arrangement for host, while
    // CreateTestPixel defines the invariant 32-bit packed value.
    ValidateEndianness(pm, 0, 0, 0x9A, 0xBC, 0xDE, 0xF0);
    REQUIRE(*pm.GetPtr(0,0) == CreateTestPixel(0x9A,0xBC,0xDE,0xF0));
}
