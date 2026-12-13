#include <array>

#include <catch2/catch_test_macros.hpp>

extern "C" {
#include "MusicVolume.h"
}

TEST_CASE("Audio volume levels span from two percent to full scale", "[oberin][audio][unit]")
{
    const std::array<int, 8> expectedAmplitudes = {
        0,
        5,
        47,
        88,
        130,
        172,
        213,
        255,
    };

    for (size_t level = 0; level < expectedAmplitudes.size(); ++level)
    {
        const int requestedLevel = static_cast<int>(level);

        CHECK(mv_GetAudioAmplitude(requestedLevel) == expectedAmplitudes[level]);
        CHECK(mv_GetMusicAmplitude(requestedLevel) == expectedAmplitudes[level]);
    }

    CHECK(mv_GetAudioAmplitude(-1) == 0);
    CHECK(mv_GetAudioAmplitude(8) == 255);
    CHECK(mv_GetMusicAmplitude(-1) == 0);
    CHECK(mv_GetMusicAmplitude(8) == 255);
}

TEST_CASE("Audio volume steps between levels one and seven stay evenly spaced", "[oberin][audio][unit]")
{
    int previousAmplitude = mv_GetAudioAmplitude(1);

    for (int level = 2; level <= 7; ++level)
    {
        const int amplitude = mv_GetAudioAmplitude(level);
        const int step = amplitude - previousAmplitude;

        CHECK((step == 41 || step == 42));
        previousAmplitude = amplitude;
    }
}
