#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

extern "C" {
#include "Globals.h"
#include "OberinFXHelpers.h"
}

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#endif
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

#define GIF_TEMP_MALLOC(size) calloc(1, (size))
#define GIF_MALLOC(size) calloc(1, (size))
#define GIF_WRITE_NETSCAPE_LOOP_EXTENSION 1
#include "third_party/gif.h"

namespace
{
// Deterministic, headless synthetic renderer for FX archetype visualization.
// These tests are supplemental and intentionally do NOT execute live client
// runtime paths. Runtime-path coverage lives in oberin_fx_gamepath_adapter_runtime.
struct RGB16
{
    unsigned int red;
    unsigned int green;
    unsigned int blue;
};

struct Point
{
    int x;
    int y;
};

struct Image16
{
    int width;
    int height;
    std::vector<uint16_t> rgb;
};

struct SnapshotBounds
{
    int left;
    int top;
    int right;
    int bottom;
    bool hasContent;
};

struct CroppedFrames
{
    int width;
    int height;
    std::vector<std::vector<uint8_t>> frames;
};

struct EffectSnapshotCase
{
    int effectType;
    int frame;
    const char *name;
};

struct XorShift32
{
    explicit XorShift32(uint32_t seed)
    {
        state = (seed == 0u) ? 0x7f4a7c15u : seed;
    }

    uint32_t Next()
    {
        uint32_t x = state;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        state = x;
        return x;
    }

    int Range(int minInclusive, int maxInclusive)
    {
        const uint32_t span = static_cast<uint32_t>(maxInclusive - minInclusive + 1);
        return minInclusive + static_cast<int>(Next() % span);
    }

    uint32_t state;
};

constexpr int kImageWidth = 384;
constexpr int kImageHeight = 224;
constexpr int kCropPaddingPixels = 4;
// Match the live client render floor: TickCount (60Hz) with 2-tick minimum.
constexpr int kGameTickRateHz = 60;
constexpr int kGameMinRenderTicksPerFrame = 2;
// GIF timing is centisecond-quantized; use 3,3,4cs to approximate 33.333ms.
constexpr int kAnimationDelayFastCentiSeconds = 3;
constexpr int kAnimationDelaySlowCentiSeconds = 4;
constexpr int kAnimationDelayPatternFrameCount = 3;
constexpr int kAnimationDelayPatternTotalCentiSeconds =
    (kAnimationDelayFastCentiSeconds * (kAnimationDelayPatternFrameCount - 1)) +
    kAnimationDelaySlowCentiSeconds;
constexpr int kAnimationCadenceAverageMillis =
    (kAnimationDelayPatternTotalCentiSeconds * 10) / kAnimationDelayPatternFrameCount;
constexpr int kGameRenderFloorMillis =
    (kGameMinRenderTicksPerFrame * 1000) / kGameTickRateHz;
static_assert(kAnimationCadenceAverageMillis == kGameRenderFloorMillis,
              "Synthetic GIF cadence must track the runtime render floor.");
constexpr int kAnimationLoopCycles = 2;
constexpr int kContinuousAnimationFrameCount = 24;
constexpr int kMaximumAnimationDurationSeconds = 20;
constexpr int kMaximumAnimationTotalFrameCount =
    (kMaximumAnimationDurationSeconds * 100 * kAnimationDelayPatternFrameCount) / kAnimationDelayPatternTotalCentiSeconds;
constexpr int kMaximumAnimationFrameCount = kMaximumAnimationTotalFrameCount / kAnimationLoopCycles;
constexpr int kGamePathBoundsSettleFrameCount = 24;

constexpr std::array<EffectSnapshotCase, 49> kEffectCases = {{
    {kTempleFire, 0, "kTempleFire_f00"},
    {kLightEllipse, 0, "kLightEllipse_f00"},
    {kLightExplosion, 0, "kLightExplosion_f00"},
    {kLightRing, 0, "kLightRing_f00"},
    {kLightningBoltX, 0, "kLightningBoltX_f00"},
    {kLightningBoltReverse, 0, "kLightningBoltReverse_f00"},
    {kFireField, 0, "kFireField_f00"},
    {kSmallFire, 0, "kSmallFire_f00"},
    {kLightningBolt, 0, "kLightningBolt_f00"},
    {kLightningBolt, 1, "kLightningBolt_f01"},
    {kLightningBolt, 2, "kLightningBolt_f02"},
    {kSparkle, 0, "kSparkle_f00"},
    {kWaterFountain, 0, "kWaterFountain_f00"},
    {kFireballX, 0, "kFireballX_f00"},
    {kFireballX2, 0, "kFireballX2_f00"},
    {kFireblastX, 0, "kFireblastX_f00"},
    {kMMX, 0, "kMMX_f00"},
    {kMMX2, 0, "kMMX2_f00"},
    {kFireblast3X, 0, "kFireblast3X_f00"},
    {kFireblast4X, 0, "kFireblast4X_f00"},
    {kFireblast5X, 0, "kFireblast5X_f00"},
    {kMassHealX, 0, "kMassHealX_f00"},
    {kBuffStrX, 0, "kBuffStrX_f00"},
    {kBuffAgiX, 0, "kBuffAgiX_f00"},
    {kBuffMindX, 0, "kBuffMindX_f00"},
    {kBuffMRX, 0, "kBuffMRX_f00"},
    {kBuffRDX, 0, "kBuffRDX_f00"},
    {kResX, 0, "kResX_f00"},
    {kExplosionX, 0, "kExplosionX_f00"},
    {kDomeX, 0, "kDomeX_f00"},
    {kDome2X, 0, "kDome2X_f00"},
    {kCreatureSummonX, 0, "kCreatureSummonX_f00"},
    {kFBFieldX, 0, "kFBFieldX_f00"},
    {kSpatSwordX, 0, "kSpatSwordX_f00"},
    {kBrackenRootX, 0, "kBrackenRootX_f00"},
    {kParaFX, 0, "kParaFX_f00"},
    {kSparkle2, 0, "kSparkle2_f00"},
    {kSparkle3, 0, "kSparkle3_f00"},
    {kSparkle4, 0, "kSparkle4_f00"},
    {kHealFountain, 0, "kHealFountain_f00"},
    {kSteamFX, 0, "kSteamFX_f00"},
    {kLightningFling, 0, "kLightningFling_f00"},
    {kLightningFlingReverse, 0, "kLightningFlingReverse_f00"},
    {kLightningField, 0, "kLightningField_f00"},
    {kGreenLightning, 0, "kGreenLightning_f00"},
    {kGreenLightningReverse, 0, "kGreenLightningReverse_f00"},
    {kDMMX, 0, "kDMMX_f00"},
    {kDMMX2, 0, "kDMMX2_f00"},
    {kLightEllipse, 1, "kLightEllipse_f01"},
}};

constexpr std::array<int, 46> kAllRenderableEffectTypes = {{
    kTempleFire,
    kLightEllipse,
    kLightExplosion,
    kLightRing,
    kLightningBoltX,
    kLightningBoltReverse,
    kFireField,
    kSmallFire,
    kLightningBolt,
    kSparkle,
    kWaterFountain,
    kFireballX,
    kFireballX2,
    kFireblastX,
    kMMX,
    kMMX2,
    kFireblast3X,
    kFireblast4X,
    kFireblast5X,
    kMassHealX,
    kBuffStrX,
    kBuffAgiX,
    kBuffMindX,
    kBuffMRX,
    kBuffRDX,
    kResX,
    kExplosionX,
    kDomeX,
    kDome2X,
    kCreatureSummonX,
    kFBFieldX,
    kSpatSwordX,
    kBrackenRootX,
    kParaFX,
    kSparkle2,
    kSparkle3,
    kSparkle4,
    kHealFountain,
    kSteamFX,
    kLightningFling,
    kLightningFlingReverse,
    kLightningField,
    kGreenLightning,
    kGreenLightningReverse,
    kDMMX,
    kDMMX2,
}};

int FiniteFrameCountForEffectType(int effectType)
{
    switch (effectType)
    {
    case kFireblastX:
        return 9;
    case kMMX:
    case kMMX2:
    case kDMMX:
    case kDMMX2:
    case kFireblast3X:
    case kFireblast4X:
    case kFireblast5X:
        return 12;
    case kMassHealX:
        return 14;
    case kExplosionX:
        return 19;
    case kFireballX:
    case kFireballX2:
        return 20;
    case kDomeX:
    case kDome2X:
        return 21;
    case kResX:
        return 23;
    case kBuffStrX:
    case kBuffAgiX:
    case kBuffMindX:
    case kBuffMRX:
    case kBuffRDX:
    case kParaFX:
        return 30;
    case kCreatureSummonX:
    case kSpatSwordX:
        return 7;
    case kFBFieldX:
        return 6;
    case kBrackenRootX:
        return 1;
    default:
        return 0;
    }
}

std::string EffectTypeName(int effectType)
{
    for (const EffectSnapshotCase &effectCase : kEffectCases)
    {
        if (effectCase.effectType != effectType)
        {
            continue;
        }

        const std::string name = effectCase.name;
        const std::size_t frameMarker = name.find("_f");
        return (frameMarker == std::string::npos) ? name : name.substr(0, frameMarker);
    }

    return std::string("effect_") + std::to_string(effectType);
}

std::size_t PixelChannelIndex(int width, int x, int y, int channel);
std::filesystem::path GetSourceRootDirectory();
uint64_t HashFNV1a64(const std::vector<uint8_t> &bytes);
uint64_t HashFrameRgbaIgnoringTransparentRgb(const std::vector<uint8_t> &frame);
SnapshotBounds ComputeFrameContentBounds(const std::vector<uint8_t> &frame, int width, int height);
std::vector<uint8_t> CropFrameRgba(const std::vector<uint8_t> &frame, int sourceWidth, int sourceHeight, const SnapshotBounds &bounds);

// Local constants mirror FX.h fire configuration values.
constexpr int kfxRandomLocal = -1;
constexpr int kfxFireConeLocal = 0;
constexpr int kfxFireWallLocal = 1;
constexpr int kfxWhiteFireLocal = -1;
constexpr int kfxRedFireLocal = 0;
constexpr int kfxBlueFireLocal = 2;
constexpr int kfxBlendAllLocal = 1;
constexpr int kfxBlendVertLocal = 2;
constexpr int kfxRoundBottomLocal = 1;

struct FireRect
{
    int left;
    int top;
    int right;
    int bottom;
};

struct GamePathFireCase
{
    int effectType;
    const char *name;
    int shape;
    int color;
    int blend;
    bool invert;
    int bottomShape;
    bool prime;
    int createRightInset;
    int createBottomInset;
    int drawOffsetX;
    int drawOffsetY;
    int frameCount;
};

struct GamePathFramePlan
{
    int frameCount;
    SnapshotBounds cropBounds;
    bool repeatedCycleDetected;
    bool durationCapReached;
};

struct GameFireParticle
{
    int life;
    int age;
    unsigned int ri;
    unsigned int gi;
    unsigned int bi;
    unsigned int rn;
    unsigned int gn;
    unsigned int bn;
    int x;
    int y;
};

struct GameFireState
{
    int width;
    int height;
    int shape;
    int color;
    int blend;
    bool invert;
    int bottomShape;
    int drawLeft;
    int drawTop;
    XorShift32 rng;
    std::vector<GameFireParticle> particles;
};

constexpr std::array<GamePathFireCase, 4> kGamePathFireCases = {{
    {kFireField, "kFireField_gamepath", kfxFireWallLocal, kfxRedFireLocal, kfxBlendVertLocal, false, kfxRoundBottomLocal, false, 0, 0, 0, 0, 24},
    {kSmallFire, "kSmallFire_gamepath", kfxFireWallLocal, kfxRedFireLocal, kfxBlendVertLocal, false, kfxRoundBottomLocal, true, 0, 0, 0, 0, 24},
    {kTempleFire, "kTempleFire_gamepath", kfxFireWallLocal, kfxBlueFireLocal, kfxBlendVertLocal, false, kfxRoundBottomLocal, true, 30, 30, 16, -2, 24},
    {kSteamFX, "kSteamFX_gamepath", kfxFireConeLocal, kfxRandomLocal, kfxBlendAllLocal, true, kfxRoundBottomLocal, true, 0, 0, 0, -30, 24},
}};

int FireRound(double value)
{
    // Match the production lightning helper's biased rounding so tiny libm and
    // codegen differences do not move synthetic FX pixels across platforms.
    if (value >= 0.0)
    {
        return static_cast<int>(value + 0.500001);
    }
    return static_cast<int>(value - 0.500001);
}

int FireRandomRange(XorShift32 &rng, int minInclusive, int maxInclusive)
{
    if (maxInclusive <= minInclusive)
    {
        return minInclusive;
    }
    return rng.Range(minInclusive, maxInclusive);
}

int ComputeFireYMin(int bottomShape, int x, int width, int height)
{
    if (bottomShape == 0) // kfxFlatBottom
    {
        return 0;
    }

    const int halfWidth = width / 2;
    const int halfHeight = height / 2;
    int ymin = 0;

    if (bottomShape == 2) // kfxCornerBottom
    {
        if (x < halfWidth)
        {
            ymin = FireRound((static_cast<float>(height) / 2.0f) - static_cast<float>(x));
        }
        else
        {
            ymin = FireRound((static_cast<float>(height) / 2.0f) - static_cast<float>(width - x));
        }
    }
    else if (bottomShape == kfxRoundBottomLocal)
    {
        const float halfW = static_cast<float>(width) / 2.0f;
        const float halfH = static_cast<float>(height) / 2.0f;
        const float dx = (x < halfWidth) ? (halfW - static_cast<float>(x)) : (static_cast<float>(x) - halfW);
        const float inside = std::max(0.0f, halfW * halfW - dx * dx);
        ymin = FireRound(halfH - std::sqrt(inside));
    }
    else if (bottomShape == 4) // kfxSlantRBottom
    {
        ymin = FireRound((static_cast<float>(height) / 2.0f) - static_cast<float>(x));
    }
    else if (bottomShape == 3) // kfxSlantLBottom
    {
        ymin = FireRound((static_cast<float>(height) / 2.0f) - static_cast<float>(width - x));
    }

    if (ymin < 1)
    {
        ymin = 1;
    }
    if (ymin > halfHeight)
    {
        ymin = halfHeight;
    }
    return ymin;
}

void ComputeFireLifeRange(const GameFireState &state, int x, int &low, int &high)
{
    const int width = state.width;
    const int height = state.height;

    low = 1;
    high = std::max(1, height - 1);

    if (state.shape == kfxFireConeLocal)
    {
        if (x < width / 2)
        {
            low = FireRound((height / 2.0f) * ((x * x) / (width * width / 4.0f)));
            high = FireRound((height - 1) * ((x * x) / (width * width / 4.0f)));
        }
        else
        {
            const int x2 = width - x;
            low = FireRound((height / 2.0f) * ((x2 * x2) / (width * width / 4.0f)));
            high = FireRound((height - 1) * ((x2 * x2) / (width * width / 4.0f)));
        }
    }

    if (state.shape == kfxFireWallLocal)
    {
        if (x < FireRound(static_cast<float>(width) / 8.0f))
        {
            low = FireRound((height / 2.0f) * ((x * x) / (width * width / 64.0f)));
            high = FireRound((height - 1) * ((x * x) / (width * width / 64.0f)));
        }
        else if (x > (width - FireRound(static_cast<float>(width) / 8.0f)))
        {
            const int x2 = width - x;
            low = FireRound((height / 2.0f) * ((x2 * x2) / (width * width / 64.0f)));
            high = FireRound((height - 1) * ((x2 * x2) / (width * width / 64.0f)));
        }
        else
        {
            low = FireRound(height / 2.0f);
            high = FireRound(height - 1.0f);
        }
    }

    if (state.bottomShape == 4 || state.bottomShape == 3)
    {
        low = FireRound(2.0f * low / 3.0f);
        high = FireRound(2.0f * high / 3.0f);
    }

    low = std::max(1, low);
    high = std::max(low, high);
}

void CoolFireParticle(GameFireParticle &particle, int color)
{
    if ((particle.life > 0) && ((particle.life - particle.age) >= 0))
    {
        const float remaining = static_cast<float>(particle.life - particle.age) / static_cast<float>(particle.life);

        if (color == kfxRedFireLocal)
        {
            particle.rn = static_cast<unsigned int>(FireRound(static_cast<float>(particle.ri) * remaining * 1.5f));
            particle.gn = static_cast<unsigned int>(FireRound(static_cast<float>(particle.gi) * remaining / 1.5f));
            particle.bn = static_cast<unsigned int>(FireRound(static_cast<float>(particle.bi) * remaining / 3.0f));
        }
        else if (color == 1) // kfxGreenFire
        {
            particle.rn = static_cast<unsigned int>(FireRound(static_cast<float>(particle.ri) * remaining / 1.5f));
            particle.gn = static_cast<unsigned int>(FireRound(static_cast<float>(particle.gi) * remaining * 1.5f));
            particle.bn = static_cast<unsigned int>(FireRound(static_cast<float>(particle.bi) * remaining / 1.9f));
        }
        else if (color == kfxBlueFireLocal)
        {
            particle.rn = static_cast<unsigned int>(FireRound(static_cast<float>(particle.ri) * remaining / 1.9f));
            particle.gn = static_cast<unsigned int>(FireRound(static_cast<float>(particle.gi) * remaining / 1.5f));
            particle.bn = static_cast<unsigned int>(FireRound(static_cast<float>(particle.bi) * remaining * 1.5f));
        }
        else if (color == kfxWhiteFireLocal)
        {
            particle.rn = static_cast<unsigned int>(FireRound(static_cast<float>(particle.ri) * remaining / 2.0f));
            particle.gn = static_cast<unsigned int>(FireRound(static_cast<float>(particle.gi) * remaining / 2.0f));
            particle.bn = static_cast<unsigned int>(FireRound(static_cast<float>(particle.bi) * remaining / 2.0f));
        }

        if (particle.rn < 5000u)
        {
            particle.rn = 0;
        }
        if (particle.gn < 5000u)
        {
            particle.gn = 0;
        }
        if (particle.bn < 5000u)
        {
            particle.bn = 0;
        }

        particle.rn = std::min(particle.rn, 65535u);
        particle.gn = std::min(particle.gn, 65535u);
        particle.bn = std::min(particle.bn, 65535u);
    }
    else
    {
        particle.rn = 0;
        particle.gn = 0;
        particle.bn = 0;
    }
}

void AdvanceGameFireState(GameFireState &state)
{
    if (state.width < 2 || state.height < 2 || state.particles.empty())
    {
        return;
    }

    for (int x = 0; x < state.width - 1; x += 2)
    {
        for (int lane = 0; lane < 2; ++lane)
        {
            const int currentX = x + lane;
            const int ymin = ComputeFireYMin(state.bottomShape, currentX, state.width, state.height);

            for (int y = state.height - 1; y > ymin; --y)
            {
                GameFireParticle &dst = state.particles[static_cast<std::size_t>(y * state.width + currentX)];
                const GameFireParticle &src = state.particles[static_cast<std::size_t>((y - 1) * state.width + currentX)];
                dst = src;
                dst.age++;
                CoolFireParticle(dst, state.color);
            }

            int low = 1;
            int high = 1;
            ComputeFireLifeRange(state, currentX, low, high);

            GameFireParticle &seed = state.particles[static_cast<std::size_t>(ymin * state.width + currentX)];
            seed.life = FireRandomRange(state.rng, low, high);
            seed.age = 0;
            seed.ri = static_cast<unsigned int>(FireRound(65535.0f * static_cast<float>(FireRandomRange(state.rng, 90, 100)) / 100.0f));
            seed.gi = static_cast<unsigned int>(FireRound(65535.0f * static_cast<float>(FireRandomRange(state.rng, 80, 100)) / 100.0f));
            seed.bi = static_cast<unsigned int>(FireRound(65535.0f * static_cast<float>(FireRandomRange(state.rng, 50, 100)) / 100.0f));
            seed.rn = 0;
            seed.gn = 0;
            seed.bn = 0;
            seed.x = currentX;
            seed.y = ymin;
        }
    }
}

void DrawGameFireState(Image16 &image, const GameFireState &state)
{
    if (state.width < 2 || state.height < 2 || state.particles.empty())
    {
        return;
    }

    const auto particleAt = [&state](int x, int y) -> const GameFireParticle & {
        return state.particles[static_cast<std::size_t>(y * state.width + x)];
    };

    for (int y = 0; y < state.height; ++y)
    {
        for (int x = 0; x < state.width - 1; ++x)
        {
            const GameFireParticle &base = particleAt(x, y);
            if (!((base.age < base.life) && (base.rn > 0 || base.gn > 0 || base.bn > 0)))
            {
                continue;
            }

            unsigned int ra = base.rn;
            unsigned int ga = base.gn;
            unsigned int ba = base.bn;
            int sampleCount = 1;

            const auto addSample = [&](int sx, int sy) {
                const GameFireParticle &sample = particleAt(sx, sy);
                if (sample.age < sample.life)
                {
                    ra += sample.rn;
                    ga += sample.gn;
                    ba += sample.bn;
                    sampleCount++;
                }
            };

            if ((state.blend == kfxBlendVertLocal) || (state.blend == kfxBlendAllLocal))
            {
                if ((y - 1) > 0)
                {
                    addSample(x, y - 1);
                }
                if ((y + 1) < state.height)
                {
                    addSample(x, y + 1);
                }
                if ((y - 2) > 0)
                {
                    addSample(x, y - 2);
                }
                if ((y + 2) < state.height)
                {
                    addSample(x, y + 2);
                }
            }

            if ((state.blend == 3) || (state.blend == kfxBlendAllLocal)) // kfxBlendHorz
            {
                if ((x + 1) < state.width)
                {
                    addSample(x + 1, y);
                }
                if ((x - 1) > 0)
                {
                    addSample(x - 1, y);
                }
            }

            if ((state.blend == 5) || (state.blend == kfxBlendAllLocal)) // kfxBlendDiagR
            {
                if (((y - 1) > 0) && ((x - 1) > 0))
                {
                    addSample(x - 1, y - 1);
                }
                if (((y + 1) < state.height) && ((x + 1) < state.width))
                {
                    addSample(x + 1, y + 1);
                }
            }

            if ((state.blend == 4) || (state.blend == kfxBlendAllLocal)) // kfxBlendDiagL
            {
                if (((y - 1) > 0) && ((x + 1) < state.width))
                {
                    addSample(x + 1, y - 1);
                }
                if (((y + 1) < state.height) && ((x - 1) > 0))
                {
                    addSample(x - 1, y + 1);
                }
            }

            ra /= static_cast<unsigned int>(sampleCount);
            ga /= static_cast<unsigned int>(sampleCount);
            ba /= static_cast<unsigned int>(sampleCount);

            if (!(ra > 5000u || ga > 5000u || ba > 5000u))
            {
                continue;
            }

            const int px = state.drawLeft + x;
            const int py = state.invert ? (state.drawTop + y) : (state.drawTop + (state.height - y));

            if (px <= 0 || px >= image.width || py <= 0 || py >= image.height)
            {
                continue;
            }

            const std::size_t rIndex = PixelChannelIndex(image.width, px, py, 0);
            const std::size_t gIndex = PixelChannelIndex(image.width, px, py, 1);
            const std::size_t bIndex = PixelChannelIndex(image.width, px, py, 2);

            unsigned int rs = static_cast<unsigned int>(image.rgb[rIndex]) + ra;
            unsigned int gs = static_cast<unsigned int>(image.rgb[gIndex]) + ga;
            unsigned int bs = static_cast<unsigned int>(image.rgb[bIndex]) + ba;

            const float intensity = 0.6f + static_cast<float>(ra + ga + ba) / 196605.0f;
            rs = static_cast<unsigned int>(FireRound(static_cast<float>(rs) * intensity));
            gs = static_cast<unsigned int>(FireRound(static_cast<float>(gs) * intensity));
            bs = static_cast<unsigned int>(FireRound(static_cast<float>(bs) * intensity));

            image.rgb[rIndex] = static_cast<uint16_t>(oberin_ClampToMacRgb16(rs));
            image.rgb[gIndex] = static_cast<uint16_t>(oberin_ClampToMacRgb16(gs));
            image.rgb[bIndex] = static_cast<uint16_t>(oberin_ClampToMacRgb16(bs));
        }
    }
}

GameFireState BuildGameFireState(const GamePathFireCase &effectCase)
{
    const int centerX = kImageWidth / 2;
    const int centerY = kImageHeight / 2;
    const FireRect destinationRect{
        centerX - 28,
        centerY - 28,
        centerX - 28 + 56,
        centerY - 28 + 56,
    };
    const FireRect createRect{
        destinationRect.left,
        destinationRect.top,
        destinationRect.right - effectCase.createRightInset,
        destinationRect.bottom - effectCase.createBottomInset,
    };

    const int width = std::max(2, createRect.right - createRect.left);
    const int height = std::max(2, createRect.bottom - createRect.top);

    GameFireState state{
        width,
        height,
        effectCase.shape,
        effectCase.color,
        effectCase.blend,
        effectCase.invert,
        effectCase.bottomShape,
        destinationRect.left + effectCase.drawOffsetX,
        destinationRect.top + effectCase.drawOffsetY,
        XorShift32(0x4F3A2C1Du + static_cast<uint32_t>(effectCase.effectType) * 17u),
        std::vector<GameFireParticle>(static_cast<std::size_t>(width * height), GameFireParticle{0, 0, 0, 0, 0, 0, 0, 0, 0, 0}),
    };

    if (effectCase.prime)
    {
        const int warmup = std::max(1, FireRound(static_cast<float>(height) * 0.40f));
        for (int i = 0; i < warmup; ++i)
        {
            AdvanceGameFireState(state);
        }
    }

    return state;
}

std::vector<uint8_t> RenderGameFireFrameRgba(const GameFireState &state)
{
    Image16 image{
        kImageWidth,
        kImageHeight,
        std::vector<uint16_t>(static_cast<std::size_t>(kImageWidth * kImageHeight * 3), 0),
    };
    DrawGameFireState(image, state);

    std::vector<uint8_t> rgba(static_cast<std::size_t>(kImageWidth * kImageHeight * 4), 0);
    for (int y = 0; y < kImageHeight; ++y)
    {
        for (int x = 0; x < kImageWidth; ++x)
        {
            const std::size_t srcR = PixelChannelIndex(kImageWidth, x, y, 0);
            const std::size_t srcG = PixelChannelIndex(kImageWidth, x, y, 1);
            const std::size_t srcB = PixelChannelIndex(kImageWidth, x, y, 2);
            const std::size_t dst = (static_cast<std::size_t>(y) * static_cast<std::size_t>(kImageWidth) + static_cast<std::size_t>(x)) * 4u;

            const uint8_t red = static_cast<uint8_t>(image.rgb[srcR] >> 8);
            const uint8_t green = static_cast<uint8_t>(image.rgb[srcG] >> 8);
            const uint8_t blue = static_cast<uint8_t>(image.rgb[srcB] >> 8);
            const bool hasColor = (red != 0u) || (green != 0u) || (blue != 0u);

            rgba[dst] = hasColor ? red : 0u;
            rgba[dst + 1u] = hasColor ? green : 0u;
            rgba[dst + 2u] = hasColor ? blue : 0u;
            rgba[dst + 3u] = hasColor ? 0xFFu : 0u;
        }
    }

    return rgba;
}

SnapshotBounds ComputeFrameContentBounds(const std::vector<uint8_t> &frame, int width, int height)
{
    SnapshotBounds bounds{width, height, -1, -1, false};
    if (frame.size() != static_cast<std::size_t>(width * height * 4))
    {
        return bounds;
    }

    for (int y = 0; y < height; ++y)
    {
        for (int x = 0; x < width; ++x)
        {
            const std::size_t alphaIndex = (static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)) * 4u + 3u;
            if (frame[alphaIndex] == 0u)
            {
                continue;
            }

            bounds.left = std::min(bounds.left, x);
            bounds.top = std::min(bounds.top, y);
            bounds.right = std::max(bounds.right, x);
            bounds.bottom = std::max(bounds.bottom, y);
            bounds.hasContent = true;
        }
    }

    return bounds;
}

SnapshotBounds ApplyCropPadding(SnapshotBounds bounds, int width, int height)
{
    if (!bounds.hasContent)
    {
        bounds.left = 0;
        bounds.top = 0;
        bounds.right = width - 1;
        bounds.bottom = height - 1;
        return bounds;
    }

    bounds.left = std::max(0, bounds.left - kCropPaddingPixels);
    bounds.top = std::max(0, bounds.top - kCropPaddingPixels);
    bounds.right = std::min(width - 1, bounds.right + kCropPaddingPixels);
    bounds.bottom = std::min(height - 1, bounds.bottom + kCropPaddingPixels);
    return bounds;
}

bool ExtendUnionBounds(SnapshotBounds &bounds, const SnapshotBounds &frameBounds)
{
    if (!frameBounds.hasContent)
    {
        return false;
    }

    if (!bounds.hasContent)
    {
        bounds = frameBounds;
        return true;
    }

    const int prevLeft = bounds.left;
    const int prevTop = bounds.top;
    const int prevRight = bounds.right;
    const int prevBottom = bounds.bottom;

    bounds.left = std::min(bounds.left, frameBounds.left);
    bounds.top = std::min(bounds.top, frameBounds.top);
    bounds.right = std::max(bounds.right, frameBounds.right);
    bounds.bottom = std::max(bounds.bottom, frameBounds.bottom);
    return bounds.left != prevLeft || bounds.top != prevTop || bounds.right != prevRight || bounds.bottom != prevBottom;
}

bool BoundsEqual(const SnapshotBounds &lhs, const SnapshotBounds &rhs)
{
    if (lhs.hasContent != rhs.hasContent)
    {
        return false;
    }
    if (!lhs.hasContent)
    {
        return true;
    }
    return lhs.left == rhs.left && lhs.top == rhs.top && lhs.right == rhs.right && lhs.bottom == rhs.bottom;
}

int DetectRepeatedPrefixCycleLength(const std::vector<uint64_t> &hashes, const std::vector<SnapshotBounds> &bounds, int minCycleLength)
{
    const std::size_t frameCount = hashes.size();
    if (frameCount < 2 || bounds.size() != frameCount || minCycleLength < 1)
    {
        return 0;
    }

    const std::size_t maxCycleLength = frameCount / 2u;
    const std::size_t minCycle = static_cast<std::size_t>(minCycleLength);
    if (maxCycleLength < minCycle)
    {
        return 0;
    }

    for (std::size_t cycleLength = minCycle; cycleLength <= maxCycleLength; ++cycleLength)
    {
        bool matches = true;
        for (std::size_t i = 0; i < cycleLength; ++i)
        {
            const std::size_t repeatIndex = cycleLength + i;
            if (repeatIndex >= frameCount || hashes[i] != hashes[repeatIndex] || !BoundsEqual(bounds[i], bounds[repeatIndex]))
            {
                matches = false;
                break;
            }
        }

        if (matches)
        {
            return static_cast<int>(cycleLength);
        }
    }

    return 0;
}

GamePathFramePlan DetermineGamePathFramePlan(const GamePathFireCase &effectCase)
{
    const int minFrames = std::max(1, effectCase.frameCount);
    const int maxFrames = std::max(minFrames, kMaximumAnimationFrameCount);
    const int settleWindowFrames = std::max(kGamePathBoundsSettleFrameCount, minFrames);
    GameFireState state = BuildGameFireState(effectCase);

    std::vector<uint64_t> hashes;
    std::vector<SnapshotBounds> boundsByFrame;
    hashes.reserve(static_cast<std::size_t>(maxFrames));
    boundsByFrame.reserve(static_cast<std::size_t>(maxFrames));

    SnapshotBounds unionBounds{kImageWidth, kImageHeight, -1, -1, false};
    int lastGrowthFrame = -1;

    for (int frameIndex = 0; frameIndex < maxFrames; ++frameIndex)
    {
        AdvanceGameFireState(state);
        const std::vector<uint8_t> frameRgba = RenderGameFireFrameRgba(state);
        const SnapshotBounds frameBounds = ComputeFrameContentBounds(frameRgba, kImageWidth, kImageHeight);

        hashes.push_back(HashFrameRgbaIgnoringTransparentRgb(frameRgba));
        boundsByFrame.push_back(frameBounds);
        if (ExtendUnionBounds(unionBounds, frameBounds))
        {
            lastGrowthFrame = frameIndex;
        }

        const int capturedFrameCount = frameIndex + 1;
        if (capturedFrameCount < minFrames)
        {
            continue;
        }

        const int repeatedCycleLength = DetectRepeatedPrefixCycleLength(hashes, boundsByFrame, minFrames);
        if (repeatedCycleLength > 0)
        {
            return GamePathFramePlan{
                repeatedCycleLength,
                ApplyCropPadding(unionBounds, kImageWidth, kImageHeight),
                true,
                false,
            };
        }

        const bool settled = (lastGrowthFrame >= 0) && ((capturedFrameCount - 1 - lastGrowthFrame) >= settleWindowFrames);
        if (settled)
        {
            return GamePathFramePlan{
                capturedFrameCount,
                ApplyCropPadding(unionBounds, kImageWidth, kImageHeight),
                false,
                false,
            };
        }
    }

    return GamePathFramePlan{
        maxFrames,
        ApplyCropPadding(unionBounds, kImageWidth, kImageHeight),
        false,
        true,
    };
}

std::vector<std::vector<uint8_t>> RenderGamePathFireFrames(const GamePathFireCase &effectCase, const GamePathFramePlan &plan)
{
    GameFireState state = BuildGameFireState(effectCase);
    std::vector<std::vector<uint8_t>> frames;
    frames.reserve(static_cast<std::size_t>(plan.frameCount));

    for (int frameIndex = 0; frameIndex < plan.frameCount; ++frameIndex)
    {
        AdvanceGameFireState(state);
        const std::vector<uint8_t> frameRgba = RenderGameFireFrameRgba(state);
        std::vector<uint8_t> croppedFrame = CropFrameRgba(frameRgba, kImageWidth, kImageHeight, plan.cropBounds);
        if (croppedFrame.empty())
        {
            return {};
        }
        croppedFrame.shrink_to_fit();
        frames.push_back(std::move(croppedFrame));
    }

    frames.shrink_to_fit();
    return frames;
}

std::size_t PixelChannelIndex(int width, int x, int y, int channel)
{
    return ((static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)) * 3u) + static_cast<std::size_t>(channel);
}

void SetPixel16(Image16 &image, int x, int y, unsigned int red, unsigned int green, unsigned int blue)
{
    if (x < 0 || y < 0 || x >= image.width || y >= image.height)
    {
        return;
    }

    image.rgb[PixelChannelIndex(image.width, x, y, 0)] = static_cast<uint16_t>(oberin_ClampToMacRgb16(red));
    image.rgb[PixelChannelIndex(image.width, x, y, 1)] = static_cast<uint16_t>(oberin_ClampToMacRgb16(green));
    image.rgb[PixelChannelIndex(image.width, x, y, 2)] = static_cast<uint16_t>(oberin_ClampToMacRgb16(blue));
}

void AddPixel16(Image16 &image, int x, int y, unsigned int red, unsigned int green, unsigned int blue)
{
    if (x < 0 || y < 0 || x >= image.width || y >= image.height)
    {
        return;
    }

    const std::size_t rIndex = PixelChannelIndex(image.width, x, y, 0);
    const std::size_t gIndex = PixelChannelIndex(image.width, x, y, 1);
    const std::size_t bIndex = PixelChannelIndex(image.width, x, y, 2);

    image.rgb[rIndex] = static_cast<uint16_t>(oberin_ClampToMacRgb16(static_cast<unsigned int>(image.rgb[rIndex]) + red));
    image.rgb[gIndex] = static_cast<uint16_t>(oberin_ClampToMacRgb16(static_cast<unsigned int>(image.rgb[gIndex]) + green));
    image.rgb[bIndex] = static_cast<uint16_t>(oberin_ClampToMacRgb16(static_cast<unsigned int>(image.rgb[bIndex]) + blue));
}

void DrawDisc(Image16 &image, int x, int y, int radius, RGB16 color)
{
    for (int dy = -radius; dy <= radius; ++dy)
    {
        for (int dx = -radius; dx <= radius; ++dx)
        {
            if ((dx * dx + dy * dy) <= (radius * radius))
            {
                AddPixel16(image, x + dx, y + dy, color.red, color.green, color.blue);
            }
        }
    }
}

void DrawGlow(Image16 &image, int centerX, int centerY, int radius, RGB16 color)
{
    const int radiusSq = radius * radius;
    for (int y = centerY - radius; y <= centerY + radius; ++y)
    {
        for (int x = centerX - radius; x <= centerX + radius; ++x)
        {
            const int dx = x - centerX;
            const int dy = y - centerY;
            const int distSq = dx * dx + dy * dy;
            if (distSq > radiusSq)
            {
                continue;
            }

            const unsigned int strength = static_cast<unsigned int>(radiusSq - distSq);
            AddPixel16(
                image,
                x,
                y,
                (color.red * strength) / static_cast<unsigned int>(radiusSq),
                (color.green * strength) / static_cast<unsigned int>(radiusSq),
                (color.blue * strength) / static_cast<unsigned int>(radiusSq));
        }
    }
}

void DrawRing(Image16 &image, int centerX, int centerY, int radius, int thickness, RGB16 color)
{
    const int outer = radius + thickness;
    const int inner = radius - thickness;
    const int outerSq = outer * outer;
    const int innerSq = (inner > 0) ? (inner * inner) : 0;

    for (int y = centerY - outer; y <= centerY + outer; ++y)
    {
        for (int x = centerX - outer; x <= centerX + outer; ++x)
        {
            const int dx = x - centerX;
            const int dy = y - centerY;
            const int distSq = dx * dx + dy * dy;
            if (distSq >= innerSq && distSq <= outerSq)
            {
                AddPixel16(image, x, y, color.red, color.green, color.blue);
            }
        }
    }
}

void DrawThickLine(Image16 &image, Point start, Point end, int thickness, RGB16 color)
{
    int x0 = start.x;
    int y0 = start.y;
    const int x1 = end.x;
    const int y1 = end.y;

    const int radius = (thickness <= 1) ? 0 : (thickness / 2);

    const int dx = std::abs(x1 - x0);
    const int sx = (x0 < x1) ? 1 : -1;
    const int dy = -std::abs(y1 - y0);
    const int sy = (y0 < y1) ? 1 : -1;
    int err = dx + dy;

    while (true)
    {
        DrawDisc(image, x0, y0, radius, color);
        if (x0 == x1 && y0 == y1)
        {
            break;
        }

        const int e2 = 2 * err;
        if (e2 >= dy)
        {
            err += dy;
            x0 += sx;
        }
        if (e2 <= dx)
        {
            err += dx;
            y0 += sy;
        }
    }
}

void DrawSparkles(Image16 &image, uint32_t seed, int frame, int count, RGB16 color, int spread)
{
    XorShift32 rng(seed + static_cast<uint32_t>(frame) * 0x9E3779B9u);
    const int cx = image.width / 2;
    const int cy = image.height / 2;

    for (int i = 0; i < count; ++i)
    {
        const int px = cx + rng.Range(-spread, spread);
        const int py = cy + rng.Range(-spread, spread);
        const int radius = rng.Range(1, 3);
        DrawGlow(image, px, py, radius + 1, color);
    }
}

void DrawFountain(Image16 &image, uint32_t seed, int frame, RGB16 color, int lift)
{
    XorShift32 rng(seed + static_cast<uint32_t>(frame) * 0x45d9f3bu);
    const int cx = image.width / 2;
    const int cy = image.height / 2 + 36;

    for (int i = 0; i < 140; ++i)
    {
        const int px = cx + rng.Range(-26, 26);
        const int py = cy - rng.Range(0, lift) - (frame * 6);
        const int radius = rng.Range(1, 2);
        DrawDisc(image, px, py, radius, color);
    }
}

void DrawFirePlume(Image16 &image, uint32_t seed, int frame, RGB16 hot, RGB16 cool)
{
    for (int y = image.height / 2 - 18; y < image.height / 2 + 60; ++y)
    {
        for (int x = image.width / 2 - 70; x < image.width / 2 + 70; ++x)
        {
            const int nx = x - image.width / 2;
            const int ny = (image.height / 2 + 60) - y;
            // Wrap the noise hash in 32 bits even for negative offsets.
            const uint32_t hash = (static_cast<uint32_t>(nx) * 73856093u)
                                ^ (static_cast<uint32_t>(ny) * 19349663u)
                                ^ (static_cast<uint32_t>(frame) * 83492791u) ^ seed;
            const int threshold = 72 - (ny / 2) + (std::abs(nx) / 4);
            if (static_cast<int>(hash & 0xFF) < threshold)
            {
                const unsigned int t = static_cast<unsigned int>(std::max(0, std::min(255, ny * 4)));
                const RGB16 c{
                    (hot.red * t + cool.red * (255u - t)) / 255u,
                    (hot.green * t + cool.green * (255u - t)) / 255u,
                    (hot.blue * t + cool.blue * (255u - t)) / 255u,
                };
                AddPixel16(image, x, y, c.red, c.green, c.blue);
            }
        }
    }
}

void DrawProjectileBurst(Image16 &image, uint32_t seed, int frame, RGB16 core, RGB16 shell)
{
    XorShift32 rng(seed + static_cast<uint32_t>(frame) * 0x27d4eb2du);
    const int cx = image.width / 2;
    const int cy = image.height / 2;

    DrawGlow(image, cx, cy, 16 + frame * 2, core);
    DrawRing(image, cx, cy, 24 + frame * 3, 2 + (frame % 2), shell);

    for (int i = 0; i < 24; ++i)
    {
        const int px = cx + rng.Range(-40, 40);
        const int py = cy + rng.Range(-30, 30);
        DrawDisc(image, px, py, 1 + (i % 2), shell);
    }
}

unsigned int BlendLightningChannel(unsigned int destination, unsigned int source)
{
    const unsigned int boosted = (source + ((source * source + 32767u) / 65535u)) / 2u;
    return oberin_ClampToMacRgb16(destination + boosted);
}

std::array<Point, 20> BuildMainBolt(Point start, Point end, int maxXOffset, int maxYOffset, XorShift32 &rng)
{
    std::array<Point, 20> points{};
    constexpr int kLast = static_cast<int>(points.size()) - 1;

    for (int i = 0; i <= kLast; ++i)
    {
        const int x = start.x + ((end.x - start.x) * i) / kLast;
        const int y = start.y + ((end.y - start.y) * i) / kLast;

        points[static_cast<std::size_t>(i)] = {x, y};
        if (i != 0 && i != kLast)
        {
            points[static_cast<std::size_t>(i)].x += rng.Range(-maxXOffset, maxXOffset);
            points[static_cast<std::size_t>(i)].y += rng.Range(-maxYOffset, maxYOffset);
        }
    }

    return points;
}

void DrawLightningArc(Image16 &image, Point start, Point end, int frame, RGB16 color, int thickness, uint32_t seed, int branchCount)
{
    XorShift32 rng(seed + static_cast<uint32_t>(frame) * 0x85ebca6bu);
    Image16 bolt{image.width, image.height, std::vector<uint16_t>(static_cast<std::size_t>(image.width * image.height * 3), 0)};

    const auto mainBolt = BuildMainBolt(start, end, 8, 10, rng);
    for (std::size_t i = 1; i < mainBolt.size(); ++i)
    {
        DrawThickLine(bolt, mainBolt[i - 1], mainBolt[i], thickness, color);
    }

    for (int branch = 0; branch < branchCount; ++branch)
    {
        const int anchor = rng.Range(4, 14);
        const Point branchStart = mainBolt[static_cast<std::size_t>(anchor)];
        const Point branchEnd{
            branchStart.x + rng.Range(-42, 42),
            branchStart.y + rng.Range(-34, 34),
        };
        DrawThickLine(bolt, branchStart, branchEnd, std::max(1, thickness - 1), color);
    }

    for (int y = 0; y < image.height; ++y)
    {
        for (int x = 0; x < image.width; ++x)
        {
            const std::size_t rIndex = PixelChannelIndex(image.width, x, y, 0);
            const std::size_t gIndex = PixelChannelIndex(image.width, x, y, 1);
            const std::size_t bIndex = PixelChannelIndex(image.width, x, y, 2);

            image.rgb[rIndex] = static_cast<uint16_t>(BlendLightningChannel(image.rgb[rIndex], bolt.rgb[rIndex]));
            image.rgb[gIndex] = static_cast<uint16_t>(BlendLightningChannel(image.rgb[gIndex], bolt.rgb[gIndex]));
            image.rgb[bIndex] = static_cast<uint16_t>(BlendLightningChannel(image.rgb[bIndex], bolt.rgb[bIndex]));
        }
    }
}

void DrawRoots(Image16 &image, uint32_t seed)
{
    XorShift32 rng(seed);
    const Point rootStart{image.width / 2, image.height / 2 + 12};
    for (int i = 0; i < 12; ++i)
    {
        const Point rootEnd{
            rootStart.x + rng.Range(-90, 90),
            rootStart.y + rng.Range(24, 88),
        };
        DrawThickLine(image, rootStart, rootEnd, 2, RGB16{26000u, 21000u, 12000u});
    }
}

void DrawDome(Image16 &image, int frame, RGB16 color)
{
    const int cx = image.width / 2;
    const int cy = image.height / 2 + 28;
    const int radius = 28 + frame * 2;

    for (int angle = 200; angle <= 340; ++angle)
    {
        const float rad = static_cast<float>(angle) * 3.14159265f / 180.0f;
        const int x = cx + static_cast<int>(std::cos(rad) * radius * 2.0f);
        const int y = cy + static_cast<int>(std::sin(rad) * radius);
        DrawDisc(image, x, y, 2, color);
    }

    DrawGlow(image, cx, cy - 30, 12, color);
}

void RenderEffectByType(Image16 &image, int effectType, int frame)
{
    const int cx = image.width / 2;
    const int cy = image.height / 2;

    switch (effectType)
    {
    case kTempleFire:
        DrawFirePlume(image, 0x1001u, frame, RGB16{65535u, 36000u, 12000u}, RGB16{20000u, 6000u, 1000u});
        break;
    case kFireField:
        DrawFirePlume(image, 0x1002u, frame, RGB16{65535u, 28000u, 9000u}, RGB16{22000u, 5000u, 1000u});
        break;
    case kSmallFire:
        DrawFirePlume(image, 0x1003u, frame, RGB16{62000u, 24000u, 7000u}, RGB16{18000u, 4000u, 500u});
        break;
    case kSteamFX:
        DrawFirePlume(image, 0x1004u, frame, RGB16{39000u, 51000u, 65000u}, RGB16{9000u, 13000u, 18000u});
        break;

    case kLightEllipse:
        DrawGlow(image, cx, cy, 36 + frame * 3, RGB16{64000u, 26000u, 26000u});
        break;
    case kLightExplosion:
        DrawGlow(image, cx, cy, 42, RGB16{65535u, 33000u, 22000u});
        DrawRing(image, cx, cy, 28 + frame * 2, 2, RGB16{65535u, 46000u, 34000u});
        break;
    case kLightRing:
        DrawRing(image, cx, cy, 34 + frame * 3, 3, RGB16{52000u, 52000u, 65535u});
        break;

    case kSparkle:
        DrawSparkles(image, 0x2001u, frame, 80, RGB16{65535u, 22000u, 22000u}, 66);
        break;
    case kSparkle2:
        DrawSparkles(image, 0x2002u, frame, 70, RGB16{16000u, 65535u, 22000u}, 54);
        break;
    case kSparkle3:
        DrawSparkles(image, 0x2003u, frame, 70, RGB16{65535u, 32000u, 26000u}, 58);
        break;
    case kSparkle4:
        DrawSparkles(image, 0x2004u, frame, 72, RGB16{24000u, 34000u, 65535u}, 62);
        break;

    case kHealFountain:
        DrawFountain(image, 0x3001u, frame, RGB16{42000u, 65535u, 44000u}, 94);
        break;
    case kWaterFountain:
        DrawFountain(image, 0x3002u, frame, RGB16{24000u, 46000u, 65535u}, 82);
        break;

    case kLightningBoltX:
        DrawLightningArc(image, Point{60, 42}, Point{260, 132}, frame, RGB16{65535u, 40000u, 40000u}, 4, 0x4001u, 2);
        DrawLightningArc(image, Point{260, 42}, Point{60, 132}, frame, RGB16{65535u, 40000u, 40000u}, 3, 0x4002u, 1);
        break;
    case kLightningBoltReverse:
    case kLightningFlingReverse:
        DrawLightningArc(image, Point{250, 90}, Point{80, 90 + frame * 4}, frame, RGB16{65535u, 40000u, 40000u}, 4, 0x4003u, 2);
        break;
    case kLightningBolt:
    case kLightningFling:
        DrawLightningArc(image, Point{70, 90}, Point{250, 90 - frame * 4}, frame, RGB16{65535u, 40000u, 40000u}, 4, 0x4004u, 2);
        break;
    case kGreenLightning:
        DrawLightningArc(image, Point{72, 92}, Point{252, 88}, frame, RGB16{40000u, 65535u, 40000u}, 4, 0x4005u, 2);
        break;
    case kGreenLightningReverse:
        DrawLightningArc(image, Point{250, 92}, Point{70, 88}, frame, RGB16{40000u, 65535u, 40000u}, 4, 0x4006u, 2);
        break;
    case kLightningField:
        for (int i = 0; i < 9; ++i)
        {
            const int tx = cx + ((i % 3) - 1) * 64;
            const int ty = cy + ((i / 3) - 1) * 44;
            DrawLightningArc(image, Point{cx, cy}, Point{tx, ty}, frame, RGB16{65535u, 42000u, 50000u}, 3, 0x4007u + static_cast<uint32_t>(i), 1);
        }
        break;

    case kFireballX:
    case kFireballX2:
        DrawProjectileBurst(image, 0x5001u + static_cast<uint32_t>(effectType), frame, RGB16{65535u, 43000u, 17000u}, RGB16{65535u, 56000u, 26000u});
        break;
    case kFireblastX:
    case kFireblast3X:
    case kFireblast4X:
    case kFireblast5X:
        DrawProjectileBurst(image, 0x5002u + static_cast<uint32_t>(effectType), frame, RGB16{65535u, 34000u, 10000u}, RGB16{61000u, 20000u, 6000u});
        break;
    case kMMX:
    case kMMX2:
        DrawProjectileBurst(image, 0x5003u + static_cast<uint32_t>(effectType), frame, RGB16{59000u, 59000u, 65535u}, RGB16{30000u, 36000u, 62000u});
        break;
    case kDMMX:
    case kDMMX2:
        DrawProjectileBurst(image, 0x5004u + static_cast<uint32_t>(effectType), frame, RGB16{22000u, 10000u, 38000u}, RGB16{9000u, 4000u, 18000u});
        break;
    case kMassHealX:
        DrawProjectileBurst(image, 0x5005u, frame, RGB16{58000u, 64000u, 65535u}, RGB16{42000u, 56000u, 65000u});
        break;
    case kExplosionX:
        DrawProjectileBurst(image, 0x5006u, frame, RGB16{65535u, 50000u, 24000u}, RGB16{65535u, 32000u, 12000u});
        break;
    case kCreatureSummonX:
        DrawProjectileBurst(image, 0x5007u, frame, RGB16{34000u, 65535u, 35000u}, RGB16{21000u, 43000u, 22000u});
        break;
    case kFBFieldX:
        DrawProjectileBurst(image, 0x5008u, frame, RGB16{65535u, 65000u, 33000u}, RGB16{57000u, 26000u, 9000u});
        break;
    case kSpatSwordX:
        DrawThickLine(image, Point{cx - 74, cy + 28}, Point{cx + 72, cy - 34}, 4, RGB16{56000u, 58000u, 65000u});
        DrawThickLine(image, Point{cx - 40, cy + 42}, Point{cx + 96, cy - 16}, 2, RGB16{26000u, 32000u, 43000u});
        break;
    case kBrackenRootX:
        DrawRoots(image, 0x5009u);
        break;
    case kResX:
        DrawGlow(image, cx, cy - 10, 30, RGB16{65535u, 62000u, 43000u});
        DrawRing(image, cx, cy, 34, 3, RGB16{65535u, 64500u, 53000u});
        break;
    case kDomeX:
        DrawDome(image, frame, RGB16{35000u, 65535u, 63000u});
        break;
    case kDome2X:
        DrawDome(image, frame, RGB16{60000u, 26000u, 46000u});
        break;
    case kBuffStrX:
        DrawRing(image, cx, cy, 30, 2, RGB16{57311u, 17733u, 16962u});
        DrawSparkles(image, 0x6001u, frame, 32, RGB16{57311u, 17733u, 16962u}, 38);
        break;
    case kBuffAgiX:
        DrawRing(image, cx, cy, 30, 2, RGB16{52171u, 41120u, 64764u});
        DrawSparkles(image, 0x6002u, frame, 32, RGB16{52171u, 41120u, 64764u}, 38);
        break;
    case kBuffMindX:
        DrawRing(image, cx, cy, 30, 2, RGB16{33924u, 42405u, 12593u});
        DrawSparkles(image, 0x6003u, frame, 32, RGB16{33924u, 42405u, 12593u}, 38);
        break;
    case kBuffMRX:
        DrawRing(image, cx, cy, 30, 2, RGB16{65021u, 39835u, 8738u});
        DrawSparkles(image, 0x6004u, frame, 32, RGB16{65021u, 39835u, 8738u}, 38);
        break;
    case kBuffRDX:
        DrawRing(image, cx, cy, 30, 2, RGB16{58853u, 64764u, 37522u});
        DrawSparkles(image, 0x6005u, frame, 32, RGB16{58853u, 64764u, 37522u}, 38);
        break;
    case kParaFX:
        DrawRing(image, cx, cy, 30, 2, RGB16{46000u, 46000u, 65535u});
        DrawSparkles(image, 0x6006u, frame, 34, RGB16{36000u, 36000u, 65535u}, 42);
        break;

    default:
        DrawProjectileBurst(image, 0x7000u + static_cast<uint32_t>(effectType), frame, RGB16{65535u, 65535u, 65535u}, RGB16{30000u, 30000u, 30000u});
        break;
    }
}

std::vector<uint8_t> RenderEffectFrameRgba(int effectType, int frame)
{
    Image16 image{
        kImageWidth,
        kImageHeight,
        std::vector<uint16_t>(static_cast<std::size_t>(kImageWidth * kImageHeight * 3), 0),
    };

    RenderEffectByType(image, effectType, frame);

    std::vector<uint8_t> rgba(static_cast<std::size_t>(kImageWidth * kImageHeight * 4), 0);
    for (int y = 0; y < kImageHeight; ++y)
    {
        for (int x = 0; x < kImageWidth; ++x)
        {
            const std::size_t srcR = PixelChannelIndex(kImageWidth, x, y, 0);
            const std::size_t srcG = PixelChannelIndex(kImageWidth, x, y, 1);
            const std::size_t srcB = PixelChannelIndex(kImageWidth, x, y, 2);
            const std::size_t dst = (static_cast<std::size_t>(y) * static_cast<std::size_t>(kImageWidth) + static_cast<std::size_t>(x)) * 4u;

            const uint8_t red = static_cast<uint8_t>(image.rgb[srcR] >> 8);
            const uint8_t green = static_cast<uint8_t>(image.rgb[srcG] >> 8);
            const uint8_t blue = static_cast<uint8_t>(image.rgb[srcB] >> 8);
            const bool hasColor = (red != 0u) || (green != 0u) || (blue != 0u);

            rgba[dst] = hasColor ? red : 0u;
            rgba[dst + 1u] = hasColor ? green : 0u;
            rgba[dst + 2u] = hasColor ? blue : 0u;
            rgba[dst + 3u] = hasColor ? 0xFFu : 0u;
        }
    }

    return rgba;
}

uint64_t HashFNV1a64(const std::vector<uint8_t> &bytes)
{
    uint64_t hash = 14695981039346656037ull;
    for (const uint8_t value : bytes)
    {
        hash ^= value;
        hash *= 1099511628211ull;
    }
    return hash;
}

uint64_t HashFrameRgbaIgnoringTransparentRgb(const std::vector<uint8_t> &frame)
{
    std::vector<uint8_t> normalized = frame;
    for (std::size_t index = 0; index + 3u < normalized.size(); index += 4u)
    {
        if (normalized[index + 3u] == 0u)
        {
            normalized[index] = 0u;
            normalized[index + 1u] = 0u;
            normalized[index + 2u] = 0u;
        }
    }

    return HashFNV1a64(normalized);
}

int BaseAnimationFrameCountForEffectType(int effectType)
{
    const int finiteFrameCount = FiniteFrameCountForEffectType(effectType);
    if (finiteFrameCount > 0)
    {
        return std::min(finiteFrameCount, kMaximumAnimationFrameCount);
    }

    const uint64_t frame0Hash = HashFrameRgbaIgnoringTransparentRgb(RenderEffectFrameRgba(effectType, 0));
    bool hasMotion = false;
    for (int probeFrame = 1; probeFrame <= 2; ++probeFrame)
    {
        if (HashFrameRgbaIgnoringTransparentRgb(RenderEffectFrameRgba(effectType, probeFrame)) != frame0Hash)
        {
            hasMotion = true;
            break;
        }
    }

    return hasMotion ? kContinuousAnimationFrameCount : 1;
}

std::vector<uint8_t> ReadBinaryFile(const std::filesystem::path &path)
{
    std::ifstream stream(path, std::ios::binary);
    if (!stream)
    {
        return {};
    }

    stream.seekg(0, std::ios::end);
    const std::streamsize size = stream.tellg();
    stream.seekg(0, std::ios::beg);

    if (size <= 0)
    {
        return {};
    }

    std::vector<uint8_t> bytes(static_cast<std::size_t>(size), 0);
    stream.read(reinterpret_cast<char *>(bytes.data()), size);
    return bytes;
}

std::vector<uint8_t> ReadPngRgba(const std::filesystem::path &path, int &width, int &height)
{
    width = 0;
    height = 0;
    int channels = 0;
    stbi_uc *loadedBytes = stbi_load(path.string().c_str(), &width, &height, &channels, 4);
    if (loadedBytes == nullptr)
    {
        return {};
    }

    const std::size_t byteCount = static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4u;
    std::vector<uint8_t> rgba(loadedBytes, loadedBytes + byteCount);
    stbi_image_free(loadedBytes);
    return rgba;
}

std::vector<uint8_t> TrimFrameToOpaqueContent(const std::vector<uint8_t> &frame, int width, int height, int &trimmedWidth, int &trimmedHeight)
{
    const SnapshotBounds contentBounds = ComputeFrameContentBounds(frame, width, height);
    if (!contentBounds.hasContent)
    {
        trimmedWidth = width;
        trimmedHeight = height;
        std::vector<uint8_t> normalized = frame;
        for (std::size_t index = 0; index + 3u < normalized.size(); index += 4u)
        {
            if (normalized[index + 3u] == 0u)
            {
                normalized[index] = 0u;
                normalized[index + 1u] = 0u;
                normalized[index + 2u] = 0u;
            }
        }
        return normalized;
    }

    trimmedWidth = (contentBounds.right - contentBounds.left) + 1;
    trimmedHeight = (contentBounds.bottom - contentBounds.top) + 1;
    return CropFrameRgba(frame, width, height, contentBounds);
}

SnapshotBounds ComputeContentBounds(const std::vector<std::vector<uint8_t>> &frames, int width, int height)
{
    SnapshotBounds bounds{width, height, -1, -1, false};

    for (const std::vector<uint8_t> &frame : frames)
    {
        if (frame.size() != static_cast<std::size_t>(width * height * 4))
        {
            continue;
        }

        for (int y = 0; y < height; ++y)
        {
            for (int x = 0; x < width; ++x)
            {
                const std::size_t alphaIndex = (static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)) * 4u + 3u;
                if (frame[alphaIndex] == 0u)
                {
                    continue;
                }

                bounds.left = std::min(bounds.left, x);
                bounds.top = std::min(bounds.top, y);
                bounds.right = std::max(bounds.right, x);
                bounds.bottom = std::max(bounds.bottom, y);
                bounds.hasContent = true;
            }
        }
    }

    if (!bounds.hasContent)
    {
        bounds.left = 0;
        bounds.top = 0;
        bounds.right = width - 1;
        bounds.bottom = height - 1;
    }
    else
    {
        bounds.left = std::max(0, bounds.left - kCropPaddingPixels);
        bounds.top = std::max(0, bounds.top - kCropPaddingPixels);
        bounds.right = std::min(width - 1, bounds.right + kCropPaddingPixels);
        bounds.bottom = std::min(height - 1, bounds.bottom + kCropPaddingPixels);
    }

    return bounds;
}

std::vector<uint8_t> CropFrameRgba(const std::vector<uint8_t> &frame, int sourceWidth, int sourceHeight, const SnapshotBounds &bounds)
{
    if (frame.size() != static_cast<std::size_t>(sourceWidth * sourceHeight * 4))
    {
        return {};
    }

    const int cropWidth = (bounds.right - bounds.left) + 1;
    const int cropHeight = (bounds.bottom - bounds.top) + 1;
    std::vector<uint8_t> cropped(static_cast<std::size_t>(cropWidth * cropHeight * 4), 0);

    for (int y = 0; y < cropHeight; ++y)
    {
        const int sourceY = bounds.top + y;
        for (int x = 0; x < cropWidth; ++x)
        {
            const int sourceX = bounds.left + x;
            const std::size_t sourceIndex = (static_cast<std::size_t>(sourceY) * static_cast<std::size_t>(sourceWidth) + static_cast<std::size_t>(sourceX)) * 4u;
            const std::size_t destIndex = (static_cast<std::size_t>(y) * static_cast<std::size_t>(cropWidth) + static_cast<std::size_t>(x)) * 4u;
            cropped[destIndex] = frame[sourceIndex];
            cropped[destIndex + 1u] = frame[sourceIndex + 1u];
            cropped[destIndex + 2u] = frame[sourceIndex + 2u];
            cropped[destIndex + 3u] = frame[sourceIndex + 3u];
        }
    }

    // PNG readers can preserve arbitrary RGB values under fully transparent
    // pixels. Zero them so visual-equivalent snapshots hash the same on every
    // platform.
    for (std::size_t index = 0; index + 3u < cropped.size(); index += 4u)
    {
        if (cropped[index + 3u] == 0u)
        {
            cropped[index] = 0u;
            cropped[index + 1u] = 0u;
            cropped[index + 2u] = 0u;
        }
    }

    return cropped;
}

CroppedFrames CropFramesToContent(std::vector<std::vector<uint8_t>> frames, int sourceWidth, int sourceHeight)
{
    const SnapshotBounds bounds = ComputeContentBounds(frames, sourceWidth, sourceHeight);
    const int width = (bounds.right - bounds.left) + 1;
    const int height = (bounds.bottom - bounds.top) + 1;

    for (std::vector<uint8_t> &frame : frames)
    {
        std::vector<uint8_t> frameCrop = CropFrameRgba(frame, sourceWidth, sourceHeight, bounds);
        if (frameCrop.empty())
        {
            return CroppedFrames{0, 0, {}};
        }
        frame = std::move(frameCrop);
    }

    return CroppedFrames{width, height, std::move(frames)};
}

bool WritePng(const std::filesystem::path &path, const std::vector<uint8_t> &rgba, int width, int height)
{
    return stbi_write_png(path.string().c_str(), width, height, 4, rgba.data(), width * 4) != 0;
}

int AnimationDelayForFrameOrdinal(std::size_t frameOrdinal)
{
    const std::size_t cadenceIndex = frameOrdinal % static_cast<std::size_t>(kAnimationDelayPatternFrameCount);
    return (cadenceIndex == static_cast<std::size_t>(kAnimationDelayPatternFrameCount - 1))
               ? kAnimationDelaySlowCentiSeconds
               : kAnimationDelayFastCentiSeconds;
}

int AnimationDurationMillis(int frameCount)
{
    int durationCentiSeconds = 0;
    for (int frameIndex = 0; frameIndex < frameCount; ++frameIndex)
    {
        durationCentiSeconds += AnimationDelayForFrameOrdinal(static_cast<std::size_t>(frameIndex));
    }
    return durationCentiSeconds * 10;
}

bool WriteAnimatedGif(
    const std::filesystem::path &path,
    const std::vector<std::vector<uint8_t>> &frames,
    int width,
    int height,
    int replayCycles)
{
    if (frames.empty())
    {
        return false;
    }

    const int cycleCount = (frames.size() > 1u) ? std::max(1, replayCycles) : 1;

    GifWriter writer{};
    if (!GifBegin(&writer, path.string().c_str(), width, height, static_cast<uint32_t>(AnimationDelayForFrameOrdinal(0))))
    {
        return false;
    }

    std::size_t frameOrdinal = 0;
    for (int cycle = 0; cycle < cycleCount; ++cycle)
    {
        for (const std::vector<uint8_t> &frame : frames)
        {
            if (frame.size() != static_cast<std::size_t>(width * height * 4))
            {
                GifEnd(&writer);
                return false;
            }

            if (!GifWriteFrame(
                    &writer,
                    frame.data(),
                    width,
                    height,
                    static_cast<uint32_t>(AnimationDelayForFrameOrdinal(frameOrdinal))))
            {
                GifEnd(&writer);
                return false;
            }
            ++frameOrdinal;
        }
    }

    return GifEnd(&writer);
}

std::string GetArchitecturePlatformTag()
{
#if defined(__aarch64__) || defined(_M_ARM64)
    constexpr const char *kArchTag = "arm64";
#elif defined(__x86_64__) || defined(_M_X64)
    constexpr const char *kArchTag = "x86_64";
#elif defined(__i386__) || defined(_M_IX86)
    constexpr const char *kArchTag = "x86";
#elif defined(__arm__) || defined(_M_ARM)
    constexpr const char *kArchTag = "arm";
#else
    constexpr const char *kArchTag = "unknown-arch";
#endif

#if defined(__APPLE__)
    constexpr const char *kPlatformTag = "macos";
#elif defined(_WIN32)
    constexpr const char *kPlatformTag = "windows";
#elif defined(__linux__)
    constexpr const char *kPlatformTag = "linux";
#else
    constexpr const char *kPlatformTag = "unknown-platform";
#endif

    return std::string(kArchTag) + "-" + kPlatformTag;
}

std::string GetArchitectureTagOnly()
{
#if defined(__aarch64__) || defined(_M_ARM64)
    constexpr const char *kArchTag = "arm64";
#elif defined(__x86_64__) || defined(_M_X64)
    constexpr const char *kArchTag = "x86_64";
#elif defined(__i386__) || defined(_M_IX86)
    constexpr const char *kArchTag = "x86";
#elif defined(__arm__) || defined(_M_ARM)
    constexpr const char *kArchTag = "arm";
#else
    constexpr const char *kArchTag = "unknown-arch";
#endif

    return kArchTag;
}

std::string ReadEnvironmentVariable(const char *name)
{
#if defined(_WIN32)
    char *rawValue = nullptr;
    size_t requiredLength = 0;
    if (_dupenv_s(&rawValue, &requiredLength, name) != 0 || rawValue == nullptr || requiredLength == 0)
    {
        return {};
    }

    std::string value(rawValue);
    free(rawValue);
    return value;
#else
    if (const char *value = std::getenv(name))
    {
        return value;
    }
    return {};
#endif
}

std::filesystem::path GetArtifactDirectory()
{
    std::filesystem::path artifactRoot;
    if (const std::string artifactDirEnv = ReadEnvironmentVariable("OBERIN_EFFECTS_ARTIFACT_DIR");
        !artifactDirEnv.empty())
    {
        artifactRoot = std::filesystem::path(artifactDirEnv);
    }

    if (artifactRoot.empty())
    {
        artifactRoot = std::filesystem::current_path() / "oberin_effect_artifacts";
    }

    if (const std::string artifactArchEnv = ReadEnvironmentVariable("OBERIN_EFFECTS_ARTIFACT_ARCH");
        !artifactArchEnv.empty())
    {
        return artifactRoot / "synthetic" / artifactArchEnv;
    }

    return artifactRoot / "synthetic" / GetArchitecturePlatformTag();
}

std::filesystem::path GetBaselineDirectory()
{
    std::filesystem::path baselineRoot;
    if (const std::string baselineDirEnv = ReadEnvironmentVariable("OBERIN_EFFECTS_BASELINE_DIR");
        !baselineDirEnv.empty())
    {
        baselineRoot = std::filesystem::path(baselineDirEnv);
    }

    if (baselineRoot.empty())
    {
        baselineRoot = GetSourceRootDirectory() / "tests" / "oberin" / "snapshots" / "effects";
    }

    if (const std::string baselineArchEnv = ReadEnvironmentVariable("OBERIN_EFFECTS_BASELINE_ARCH");
        !baselineArchEnv.empty())
    {
        return baselineRoot / "synthetic" / baselineArchEnv;
    }

    const std::filesystem::path exactBaselineDir = baselineRoot / "synthetic" / GetArchitecturePlatformTag();
    if (std::filesystem::exists(exactBaselineDir))
    {
        return exactBaselineDir;
    }

    const std::filesystem::path sameArchMacosBaselineDir =
        baselineRoot / "synthetic" / (GetArchitectureTagOnly() + std::string("-macos"));
    if (std::filesystem::exists(sameArchMacosBaselineDir))
    {
        return sameArchMacosBaselineDir;
    }

    return exactBaselineDir;
}

std::filesystem::path GetSourceRootDirectory()
{
#ifdef OBERIN_SOURCE_DIR
    return std::filesystem::path(OBERIN_SOURCE_DIR);
#else
    return std::filesystem::current_path();
#endif
}

bool IsBaselineUpdateRequested()
{
    if (const std::string value = ReadEnvironmentVariable("OBERIN_UPDATE_EFFECT_BASELINES");
        !value.empty())
    {
        return value == "1" || value == "true" || value == "TRUE";
    }

    // Test runners may not forward arbitrary environment variables to std::getenv;
    // use a marker file in the CTest working directory as a deterministic fallback.
    const std::filesystem::path markerPath = std::filesystem::current_path() / ".oberin_update_effect_baselines";
    if (std::filesystem::exists(markerPath))
    {
        return true;
    }

    return false;
}

} // namespace

TEST_CASE("Synthetic Oberin effect archetype snapshots match checked-in baselines", "[oberin][effects][snapshot][synthetic]")
{
    const bool updateBaselines = IsBaselineUpdateRequested();

    const std::filesystem::path artifactDir = GetArtifactDirectory() / "effects";
    const std::filesystem::path baselineDir = GetBaselineDirectory();
    const std::filesystem::path animationArtifactDir = artifactDir / "animations";
    const std::filesystem::path animationBaselineDir = baselineDir / "animations";

    std::filesystem::create_directories(artifactDir);
    std::filesystem::create_directories(animationArtifactDir);
    if (updateBaselines)
    {
        std::filesystem::create_directories(baselineDir);
        std::filesystem::create_directories(animationBaselineDir);
    }

    std::ostringstream summary;
    summary << "Effect snapshot PNG hashes\n";
    std::ostringstream animationSummary;
    animationSummary << "Effect animation frame-sequence hashes\n";

    std::set<int> coveredEffectTypes;
    for (const EffectSnapshotCase &effectCase : kEffectCases)
    {
        coveredEffectTypes.insert(effectCase.effectType);
    }

    for (const int effectType : kAllRenderableEffectTypes)
    {
        INFO("Missing effect type coverage in snapshot cases: " << effectType);
        REQUIRE(coveredEffectTypes.find(effectType) != coveredEffectTypes.end());
    }
    REQUIRE(coveredEffectTypes.size() == kAllRenderableEffectTypes.size());

    for (const EffectSnapshotCase &effectCase : kEffectCases)
    {
        std::vector<std::vector<uint8_t>> rawFrame{RenderEffectFrameRgba(effectCase.effectType, effectCase.frame)};
        const CroppedFrames cropped = CropFramesToContent(std::move(rawFrame), kImageWidth, kImageHeight);
        REQUIRE(cropped.frames.size() == 1u);
        const std::vector<uint8_t> &rgba = cropped.frames.front();

        const std::filesystem::path artifactPath = artifactDir / (std::string(effectCase.name) + ".png");
        REQUIRE(WritePng(artifactPath, rgba, cropped.width, cropped.height));
        REQUIRE(std::filesystem::exists(artifactPath));

        const std::filesystem::path baselinePath = baselineDir / (std::string(effectCase.name) + ".png");
        if (updateBaselines)
        {
            REQUIRE(WritePng(baselinePath, rgba, cropped.width, cropped.height));
        }

        REQUIRE(std::filesystem::exists(baselinePath));

        int baselineWidth = 0;
        int baselineHeight = 0;
        const std::vector<uint8_t> baselineRgba = ReadPngRgba(baselinePath, baselineWidth, baselineHeight);
        REQUIRE_FALSE(baselineRgba.empty());
        int trimmedArtifactWidth = 0;
        int trimmedArtifactHeight = 0;
        int trimmedBaselineWidth = 0;
        int trimmedBaselineHeight = 0;
        const std::vector<uint8_t> trimmedArtifactRgba = TrimFrameToOpaqueContent(
            rgba,
            cropped.width,
            cropped.height,
            trimmedArtifactWidth,
            trimmedArtifactHeight);
        const std::vector<uint8_t> trimmedBaselineRgba = TrimFrameToOpaqueContent(
            baselineRgba,
            baselineWidth,
            baselineHeight,
            trimmedBaselineWidth,
            trimmedBaselineHeight);
        REQUIRE(trimmedBaselineWidth == trimmedArtifactWidth);
        REQUIRE(trimmedBaselineHeight == trimmedArtifactHeight);

        const uint64_t artifactHash = HashFNV1a64(trimmedArtifactRgba);
        const uint64_t baselineHash = HashFNV1a64(trimmedBaselineRgba);

        summary << effectCase.name << ": 0x" << std::hex << artifactHash << std::dec << '\n';

        INFO("Effect: " << effectCase.name << " type=" << effectCase.effectType << " frame=" << effectCase.frame);
        INFO("Artifact: " << artifactPath.string());
        INFO("Baseline: " << baselinePath.string());
        REQUIRE(artifactHash == baselineHash);
    }

    for (const int effectType : kAllRenderableEffectTypes)
    {
        const std::string effectName = EffectTypeName(effectType);
        const int cycleFrameCount = BaseAnimationFrameCountForEffectType(effectType);

        std::vector<std::vector<uint8_t>> cycleFrames;
        cycleFrames.reserve(static_cast<std::size_t>(cycleFrameCount));
        for (int frame = 0; frame < cycleFrameCount; ++frame)
        {
            cycleFrames.push_back(RenderEffectFrameRgba(effectType, frame));
        }
        const CroppedFrames cropped = CropFramesToContent(std::move(cycleFrames), kImageWidth, kImageHeight);
        REQUIRE_FALSE(cropped.frames.empty());
        const int replayCycles = (cropped.frames.size() > 1u) ? kAnimationLoopCycles : 1;

        const std::filesystem::path animationArtifactPath = animationArtifactDir / (effectName + ".gif");
        REQUIRE(WriteAnimatedGif(animationArtifactPath, cropped.frames, cropped.width, cropped.height, replayCycles));
        REQUIRE(std::filesystem::exists(animationArtifactPath));

        const std::filesystem::path animationBaselinePath = animationBaselineDir / (effectName + ".gif");
        if (updateBaselines)
        {
            REQUIRE(WriteAnimatedGif(animationBaselinePath, cropped.frames, cropped.width, cropped.height, replayCycles));
        }

        REQUIRE(std::filesystem::exists(animationBaselinePath));

        uint64_t sequenceHash = 14695981039346656037ull;
        std::set<uint64_t> uniqueFrameHashes;
        for (int cycle = 0; cycle < replayCycles; ++cycle)
        {
            for (const std::vector<uint8_t> &frame : cropped.frames)
            {
                const uint64_t frameHash = HashFrameRgbaIgnoringTransparentRgb(frame);
                uniqueFrameHashes.insert(frameHash);
                for (int byteIndex = 0; byteIndex < 8; ++byteIndex)
                {
                    const uint8_t byte = static_cast<uint8_t>((frameHash >> (byteIndex * 8)) & 0xFFull);
                    sequenceHash ^= byte;
                    sequenceHash *= 1099511628211ull;
                }
            }
        }
        const int totalFrames = static_cast<int>(cropped.frames.size()) * replayCycles;
        const int durationMs = AnimationDurationMillis(totalFrames);
        const bool noMotion = cropped.frames.size() > 1u && uniqueFrameHashes.size() <= 1u;

        animationSummary
            << effectName
            << ": frames=" << totalFrames
            << " duration_ms=" << durationMs
            << " unique_frames=" << uniqueFrameHashes.size()
            << " no_motion=" << (noMotion ? 1 : 0)
            << " sequence_hash=0x" << std::hex << sequenceHash << std::dec
            << '\n';

        INFO("Effect animation: " << effectName);
        INFO("Type: " << effectType << ", frames=" << totalFrames << ", duration_ms=" << durationMs);
        INFO("Artifact GIF: " << animationArtifactPath.string());
        INFO("Baseline GIF: " << animationBaselinePath.string());
    }

    const std::filesystem::path hashSummaryPath = artifactDir / "effect_hashes.txt";
    {
        std::ofstream summaryFile(hashSummaryPath, std::ios::out | std::ios::trunc | std::ios::binary);
        REQUIRE(summaryFile.is_open());
        summaryFile << summary.str();
    }
    const std::filesystem::path animationHashSummaryPath = animationArtifactDir / "effect_animation_hashes.txt";
    {
        std::ofstream animationSummaryFile(animationHashSummaryPath, std::ios::out | std::ios::trunc | std::ios::binary);
        REQUIRE(animationSummaryFile.is_open());
        animationSummaryFile << animationSummary.str();
    }
    const std::filesystem::path animationBaselineHashSummaryPath = animationBaselineDir / "effect_animation_hashes.txt";
    if (updateBaselines)
    {
        std::ofstream animationBaselineSummaryFile(animationBaselineHashSummaryPath, std::ios::out | std::ios::trunc | std::ios::binary);
        REQUIRE(animationBaselineSummaryFile.is_open());
        animationBaselineSummaryFile << animationSummary.str();
    }
    REQUIRE(std::filesystem::exists(animationBaselineHashSummaryPath));

    const std::vector<uint8_t> animationSummaryBytes = ReadBinaryFile(animationHashSummaryPath);
    const std::vector<uint8_t> animationBaselineSummaryBytes = ReadBinaryFile(animationBaselineHashSummaryPath);
    REQUIRE_FALSE(animationSummaryBytes.empty());
    REQUIRE_FALSE(animationBaselineSummaryBytes.empty());
    REQUIRE(animationSummaryBytes == animationBaselineSummaryBytes);

    INFO("Effect artifacts: " << artifactDir.string());
    INFO("Baseline snapshots: " << baselineDir.string());
    INFO("Animation artifacts: " << animationArtifactDir.string());
    INFO("Animation baselines: " << animationBaselineDir.string());
    INFO("Animation hash summary baseline: " << animationBaselineHashSummaryPath.string());
    REQUIRE(std::filesystem::exists(hashSummaryPath));
    REQUIRE(std::filesystem::exists(animationHashSummaryPath));
}

TEST_CASE("Synthetic game-path fire effects match checked-in baselines", "[oberin][effects][snapshot][gamepath][synthetic]")
{
    const bool updateBaselines = IsBaselineUpdateRequested();

    const std::filesystem::path artifactDir = GetArtifactDirectory() / "effects_gamepath_fire";
    const std::filesystem::path baselineDir = GetBaselineDirectory() / "gamepath_fire";
    const std::filesystem::path animationArtifactDir = artifactDir / "animations";
    const std::filesystem::path animationBaselineDir = baselineDir / "animations";

    std::filesystem::create_directories(artifactDir);
    std::filesystem::create_directories(animationArtifactDir);
    if (updateBaselines)
    {
        std::filesystem::create_directories(baselineDir);
        std::filesystem::create_directories(animationBaselineDir);
    }

    std::ostringstream pngSummary;
    pngSummary << "Game-path fire PNG hashes\n";

    std::ostringstream animationSummary;
    animationSummary << "Game-path fire frame-sequence hashes\n";

    for (const GamePathFireCase &effectCase : kGamePathFireCases)
    {
        const GamePathFramePlan framePlan = DetermineGamePathFramePlan(effectCase);
        std::vector<std::vector<uint8_t>> frames = RenderGamePathFireFrames(effectCase, framePlan);
        REQUIRE_FALSE(frames.empty());

        const int outputWidth = (framePlan.cropBounds.right - framePlan.cropBounds.left) + 1;
        const int outputHeight = (framePlan.cropBounds.bottom - framePlan.cropBounds.top) + 1;
        const int replayCycles = (frames.size() > 1u) ? kAnimationLoopCycles : 1;

        const std::filesystem::path artifactPngPath = artifactDir / (std::string(effectCase.name) + ".png");
        REQUIRE(WritePng(artifactPngPath, frames.front(), outputWidth, outputHeight));
        REQUIRE(std::filesystem::exists(artifactPngPath));

        const std::filesystem::path baselinePngPath = baselineDir / (std::string(effectCase.name) + ".png");
        if (updateBaselines)
        {
            REQUIRE(WritePng(baselinePngPath, frames.front(), outputWidth, outputHeight));
        }

        REQUIRE(std::filesystem::exists(baselinePngPath));

        int baselinePngWidth = 0;
        int baselinePngHeight = 0;
        const std::vector<uint8_t> baselinePngRgba = ReadPngRgba(baselinePngPath, baselinePngWidth, baselinePngHeight);
        REQUIRE_FALSE(baselinePngRgba.empty());
        int trimmedArtifactPngWidth = 0;
        int trimmedArtifactPngHeight = 0;
        int trimmedBaselinePngWidth = 0;
        int trimmedBaselinePngHeight = 0;
        const std::vector<uint8_t> trimmedArtifactPngRgba = TrimFrameToOpaqueContent(
            frames.front(),
            outputWidth,
            outputHeight,
            trimmedArtifactPngWidth,
            trimmedArtifactPngHeight);
        const std::vector<uint8_t> trimmedBaselinePngRgba = TrimFrameToOpaqueContent(
            baselinePngRgba,
            baselinePngWidth,
            baselinePngHeight,
            trimmedBaselinePngWidth,
            trimmedBaselinePngHeight);
        REQUIRE(trimmedBaselinePngWidth == trimmedArtifactPngWidth);
        REQUIRE(trimmedBaselinePngHeight == trimmedArtifactPngHeight);

        const uint64_t artifactPngHash = HashFNV1a64(trimmedArtifactPngRgba);
        const uint64_t baselinePngHash = HashFNV1a64(trimmedBaselinePngRgba);
        pngSummary << effectCase.name << ": 0x" << std::hex << artifactPngHash << std::dec << '\n';
        INFO("Game-path PNG effect: " << effectCase.name);
        INFO("Artifact PNG: " << artifactPngPath.string());
        INFO("Baseline PNG: " << baselinePngPath.string());
        REQUIRE(artifactPngHash == baselinePngHash);

        const std::filesystem::path artifactGifPath = animationArtifactDir / (std::string(effectCase.name) + ".gif");
        REQUIRE(WriteAnimatedGif(artifactGifPath, frames, outputWidth, outputHeight, replayCycles));
        REQUIRE(std::filesystem::exists(artifactGifPath));

        const std::filesystem::path baselineGifPath = animationBaselineDir / (std::string(effectCase.name) + ".gif");
        if (updateBaselines)
        {
            REQUIRE(WriteAnimatedGif(baselineGifPath, frames, outputWidth, outputHeight, replayCycles));
        }
        REQUIRE(std::filesystem::exists(baselineGifPath));

        uint64_t sequenceHash = 14695981039346656037ull;
        for (int cycle = 0; cycle < replayCycles; ++cycle)
        {
            for (const std::vector<uint8_t> &frame : frames)
            {
                const uint64_t frameHash = HashFrameRgbaIgnoringTransparentRgb(frame);
                for (int byteIndex = 0; byteIndex < 8; ++byteIndex)
                {
                    const uint8_t byte = static_cast<uint8_t>((frameHash >> (byteIndex * 8)) & 0xFFull);
                    sequenceHash ^= byte;
                    sequenceHash *= 1099511628211ull;
                }
            }
        }

        std::set<uint64_t> uniqueFrameHashes;
        for (const std::vector<uint8_t> &frame : frames)
        {
            uniqueFrameHashes.insert(HashFrameRgbaIgnoringTransparentRgb(frame));
        }
        const bool noMotion = frames.size() > 1u && uniqueFrameHashes.size() <= 1u;

        const int totalFrames = static_cast<int>(frames.size()) * replayCycles;
        const int durationMs = AnimationDurationMillis(totalFrames);
        animationSummary
            << effectCase.name
            << ": frames=" << totalFrames
            << " duration_ms=" << durationMs
            << " cycle_frames=" << framePlan.frameCount
            << " unique_frames=" << uniqueFrameHashes.size()
            << " no_motion=" << (noMotion ? 1 : 0)
            << " repeated_cycle=" << (framePlan.repeatedCycleDetected ? 1 : 0)
            << " duration_cap=" << (framePlan.durationCapReached ? 1 : 0)
            << " sequence_hash=0x" << std::hex << sequenceHash << std::dec
            << '\n';

        INFO("Game-path animation effect: " << effectCase.name);
        INFO("Artifact GIF: " << artifactGifPath.string());
        INFO("Baseline GIF: " << baselineGifPath.string());
        INFO("Frame count: " << totalFrames << ", duration_ms=" << durationMs << ", cycle_frames=" << framePlan.frameCount);
    }

    const std::filesystem::path pngSummaryPath = artifactDir / "gamepath_fire_hashes.txt";
    {
        std::ofstream summaryFile(pngSummaryPath, std::ios::out | std::ios::trunc | std::ios::binary);
        REQUIRE(summaryFile.is_open());
        summaryFile << pngSummary.str();
    }

    const std::filesystem::path animationSummaryPath = animationArtifactDir / "gamepath_fire_animation_hashes.txt";
    {
        std::ofstream summaryFile(animationSummaryPath, std::ios::out | std::ios::trunc | std::ios::binary);
        REQUIRE(summaryFile.is_open());
        summaryFile << animationSummary.str();
    }

    const std::filesystem::path baselinePngSummaryPath = baselineDir / "gamepath_fire_hashes.txt";
    const std::filesystem::path baselineAnimationSummaryPath = animationBaselineDir / "gamepath_fire_animation_hashes.txt";
    if (updateBaselines)
    {
        std::ofstream baselinePngSummaryFile(baselinePngSummaryPath, std::ios::out | std::ios::trunc | std::ios::binary);
        REQUIRE(baselinePngSummaryFile.is_open());
        baselinePngSummaryFile << pngSummary.str();

        std::ofstream baselineAnimationSummaryFile(baselineAnimationSummaryPath, std::ios::out | std::ios::trunc | std::ios::binary);
        REQUIRE(baselineAnimationSummaryFile.is_open());
        baselineAnimationSummaryFile << animationSummary.str();
    }

    REQUIRE(std::filesystem::exists(baselineAnimationSummaryPath));

    const std::vector<uint8_t> artifactAnimationSummary = ReadBinaryFile(animationSummaryPath);
    const std::vector<uint8_t> baselineAnimationSummary = ReadBinaryFile(baselineAnimationSummaryPath);
    REQUIRE_FALSE(artifactAnimationSummary.empty());
    REQUIRE_FALSE(baselineAnimationSummary.empty());
    REQUIRE(artifactAnimationSummary == baselineAnimationSummary);

    INFO("Game-path fire artifact root: " << artifactDir.string());
    INFO("Game-path fire baseline root: " << baselineDir.string());
}
