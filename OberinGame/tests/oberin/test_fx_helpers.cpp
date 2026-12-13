#include <array>
#include <cstddef>
#include <cmath>
#include <cstdint>
#include <unordered_set>
#include <vector>

#include <catch2/catch_test_macros.hpp>

extern "C" {
#include "OberinFXHelpers.h"
#include "Remap.h"
}

extern "C" unsigned int Random(void)
{
    // Fixed-seed LCG keeps this test deterministic while exercising tb_Rnd().
    static uint32_t state = 0xC001D00Du;
    state = state * 1664525u + 1013904223u;
    return state;
}

TEST_CASE("FX ids decode as full 16-bit values", "[oberin][effects][unit]")
{
    struct DecodeCase
    {
        uint16_t high;
        uint16_t low;
        uint16_t expected;
    };

    const std::array<DecodeCase, 5> kCases = {{
        {0x00u, 0x00u, 0u},
        {0x00u, 0xFFu, 255u},
        {0x01u, 0x00u, 256u},
        {0x09u, 0xC4u, 2500u},
        {0xFFu, 0xFFu, 65535u},
    }};

    for (const DecodeCase &testCase : kCases)
    {
        const uint16_t decoded = oberin_DecodeFxIdFromBytes(testCase.high, testCase.low);
        REQUIRE(decoded == testCase.expected);
    }
}

TEST_CASE("Mocked refresh entry keeps distinct creature FX ids", "[oberin][effects][integration]")
{
    // Packet layout matches nw_ParseRefresh creature-FX entry:
    // [position][id-hi][id-lo][type][dest] * kMaxCreatureEffects
    const std::array<uint8_t, 13> entry = {
        42u, // screen position
        0x01u, 0x00u, 10u, 5u,   // id=256
        0x02u, 0x00u, 11u, 6u,   // id=512
        0x09u, 0xC4u, 12u, 7u,   // id=2500
    };

    std::vector<uint16_t> decodedIds;
    std::unordered_set<uint16_t> truncatedIds;

    for (std::size_t slot = 0; slot < 3; ++slot)
    {
        const std::size_t offset = 1u + slot * 4u;
        const uint8_t high = entry[offset];
        const uint8_t low = entry[offset + 1u];

        decodedIds.push_back(oberin_DecodeFxIdFromBytes(high, low));

        // Historical buggy decode path: assigned into UInt8 after hi/lo assembly.
        const uint8_t truncated = static_cast<uint8_t>(high * 256u + low);
        truncatedIds.insert(truncated);
    }

    REQUIRE(decodedIds.size() == 3);
    REQUIRE(decodedIds[0] == 256u);
    REQUIRE(decodedIds[1] == 512u);
    REQUIRE(decodedIds[2] == 2500u);
    REQUIRE(std::unordered_set<uint16_t>(decodedIds.begin(), decodedIds.end()).size() == decodedIds.size());
    REQUIRE(truncatedIds.size() < decodedIds.size());
}

TEST_CASE("16-bit clamp keeps blue channel in Mac RGB range", "[oberin][effects][unit]")
{
    REQUIRE(oberin_ClampToMacRgb16(0u) == 0u);
    REQUIRE(oberin_ClampToMacRgb16(255u) == 255u);
    REQUIRE(oberin_ClampToMacRgb16(65535u) == 65535u);
    REQUIRE(oberin_ClampToMacRgb16(65536u) == 65535u);
    REQUIRE(oberin_ClampToMacRgb16(99999u) == 65535u);
}

TEST_CASE("Lightning-style blend no longer hard-clips blue to 255", "[oberin][effects][unit]")
{
    const unsigned int srcBlue = 46000u;
    const unsigned int dstBlue = 500u;

    const unsigned int boostedBlue = static_cast<unsigned int>(
        std::lround(static_cast<double>(srcBlue) * (1.0 + static_cast<double>(srcBlue) / 65535.0)) / 2.0
    );
    const unsigned int blendedBlue = dstBlue + boostedBlue;
    const unsigned int clampedBlue = oberin_ClampToMacRgb16(blendedBlue);

    REQUIRE(clampedBlue > 255u);
    REQUIRE(clampedBlue <= 65535u);
}

TEST_CASE("tb_Rnd remains signed under negative multipliers used by lightning", "[oberin][effects][unit]")
{
    constexpr int kMin = 0;
    constexpr int kMax = 10;

    for (int i = 0; i < 128; ++i)
    {
        const int m = (i & 1) ? 1 : -1;
        const float offset = static_cast<float>(m * tb_Rnd(kMin, kMax));

        REQUIRE(offset >= -static_cast<float>(kMax));
        REQUIRE(offset <= static_cast<float>(kMax));

        if (m < 0)
        {
            REQUIRE(offset <= 0.0f);
        }
    }
}
