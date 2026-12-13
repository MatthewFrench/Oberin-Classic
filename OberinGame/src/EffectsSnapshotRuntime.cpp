#include "EffectsSnapshotRuntime.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <set>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

#include "PommeFiles.h"
#include "PommeGraphics.h"
#include "PommeInit.h"
#include "FX.h"
#include "FXRuntimeContext.h"
#include "Graphics.h"
#include "MissingFunctionality.h"
#include "OberinFXHelpers.h"
#include "Toolbox.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#endif
#include "../lib/stb_image.h"
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#endif
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../lib/stb_image_write.h"
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

#define GIF_TEMP_MALLOC(size) calloc(1, (size))
#define GIF_MALLOC(size) calloc(1, (size))
#define GIF_WRITE_NETSCAPE_LOOP_EXTENSION 1
#include "../tests/oberin/third_party/gif.h"

extern "C" {
extern UInt8 localEffectsDestination[kMaxLocalFX];
extern TBoolean localEffectsServiced[kMaxLocalFX];
extern int fxFrames[kMaxFX];
}

namespace
{
struct RuntimeEffectCase
{
    int effectType;
    const char *name;
};

struct RuntimeCursorSnapshotCase
{
    short cursorID;
    const char *name;
};

struct RuntimeFixtureManifestEntry
{
    std::filesystem::path relativePath;
    uint64_t expectedHash = 0;
};

struct RuntimeProfileConfig
{
    bool loaded = false;
    bool valid = true;
    int requirePictureAssetsOverride = -1;
    std::vector<std::filesystem::path> requiredAssetPaths;
    std::filesystem::path fixtureManifestPath;
    std::vector<RuntimeFixtureManifestEntry> fixtureManifestEntries;
    std::vector<RuntimeEffectCase> effectCases;
};

struct RuntimeConfigOverrides
{
    std::filesystem::path runtimeDataRoot;
    std::filesystem::path baselineRoot;
    std::filesystem::path artifactRoot;
    std::filesystem::path profilePath;
    std::string backgroundPreset;
    int updateBaselines = -1;
    int requirePictureAssets = -1;
    int exportReviewArtifacts = -1;
    int reviewExposurePercent = 0;
    int opaqueBackgroundOutput = -1;
};

constexpr int kDefaultImageWidth = 384;
constexpr int kDefaultImageHeight = 224;
constexpr int kMaxImageWidth = 1536;
constexpr int kMaxImageHeight = 896;
constexpr int kMaxCanvasExpansionAttempts = 4;
constexpr int kCropPaddingPixels = 4;
// Live client render cadence is TickCount-driven with a 2-tick minimum.
// TickCount is 60Hz, so the fastest stable FX advancement is ~33ms/frame.
constexpr int kGameTickRateHz = 60;
constexpr int kGameMinRenderTicksPerFrame = 2;
// GIF delay units are whole centiseconds; use a 3,3,4cs cadence so average frame
// time matches the live 2-tick floor (33.333ms) without rounding too fast/slow.
constexpr int kAnimationDelayFastCentiSeconds = 3;
constexpr int kAnimationDelaySlowCentiSeconds = 4;
constexpr int kAnimationDelayPatternFrameCount = 3;
constexpr int kAnimationDelayPatternTotalCentiSeconds =
    (kAnimationDelayFastCentiSeconds * (kAnimationDelayPatternFrameCount - 1)) +
    kAnimationDelaySlowCentiSeconds;
constexpr int kAnimationLoopCycles = 2;
constexpr int kContinuousAnimationFrameCount = 24;
constexpr int kMaximumAnimationDurationSeconds = 20;
constexpr int kMaximumAnimationTotalFrameCount =
    (kMaximumAnimationDurationSeconds * 100 * kAnimationDelayPatternFrameCount) / kAnimationDelayPatternTotalCentiSeconds;
constexpr int kMaximumAnimationFrameCount = kMaximumAnimationTotalFrameCount / kAnimationLoopCycles;
constexpr int kRuntimeBoundsSettleFrameCount = 24;
constexpr int kDefaultReviewExposurePercent = 135;
constexpr int kMinimumReviewExposurePercent = 25;
constexpr int kMaximumReviewExposurePercent = 400;
constexpr UInt8 kSourcePosition = 10;
constexpr UInt8 kDestinationPosition = 11;
constexpr unsigned int kRuntimeBackgroundDarkRed = 257u;
constexpr unsigned int kRuntimeBackgroundDarkGreen = 771u;
constexpr unsigned int kRuntimeBackgroundDarkBlue = 1541u;
constexpr unsigned int kRuntimeBackgroundNeutralTanRed = 32125u;
constexpr unsigned int kRuntimeBackgroundNeutralTanGreen = 28784u;
constexpr unsigned int kRuntimeBackgroundNeutralTanBlue = 24929u;
constexpr const char *kRuntimeBackgroundPresetDark = "dark";
constexpr const char *kRuntimeBackgroundPresetNeutralTan = "neutral_tan";
constexpr std::size_t kRgbaAlphaOffset = 3u;
constexpr std::size_t kRgbaPixelStride = 4u;
short gRuntimeGeneralResRef = -1;
short gRuntimeClientResRef = -1;
bool gRuntimePommeInitialized = false;
RuntimeConfigOverrides gRuntimeConfigOverrides{};
int gRuntimeContextGameTime = 0;
TBoolean gRuntimeContextNightVision = false;
TBoolean gRuntimeContextDarkness = false;
TBoolean gRuntimeContextInDungeon = false;
TRect gRuntimeContextDestRect[kMaxScreenElements];
TRect gRuntimeContextDestCreatureRect[kMaxScreenElements];

struct RuntimeBackgroundConfig
{
    const char *presetName = kRuntimeBackgroundPresetDark;
    unsigned int red16 = kRuntimeBackgroundDarkRed;
    unsigned int green16 = kRuntimeBackgroundDarkGreen;
    unsigned int blue16 = kRuntimeBackgroundDarkBlue;
    uint8_t red8 = static_cast<uint8_t>(kRuntimeBackgroundDarkRed >> 8);
    uint8_t green8 = static_cast<uint8_t>(kRuntimeBackgroundDarkGreen >> 8);
    uint8_t blue8 = static_cast<uint8_t>(kRuntimeBackgroundDarkBlue >> 8);
    bool opaqueOutput = false;
};

constexpr std::array<RuntimeEffectCase, 46> kRuntimeEffectCases = {{
    {kTempleFire, "kTempleFire"},
    {kLightEllipse, "kLightEllipse"},
    {kLightExplosion, "kLightExplosion"},
    {kLightRing, "kLightRing"},
    {kLightningBoltX, "kLightningBoltX"},
    {kLightningBoltReverse, "kLightningBoltReverse"},
    {kFireField, "kFireField"},
    {kSmallFire, "kSmallFire"},
    {kLightningBolt, "kLightningBolt"},
    {kSparkle, "kSparkle"},
    {kWaterFountain, "kWaterFountain"},
    {kFireballX, "kFireballX"},
    {kFireballX2, "kFireballX2"},
    {kFireblastX, "kFireblastX"},
    {kMMX, "kMMX"},
    {kMMX2, "kMMX2"},
    {kFireblast3X, "kFireblast3X"},
    {kFireblast4X, "kFireblast4X"},
    {kFireblast5X, "kFireblast5X"},
    {kMassHealX, "kMassHealX"},
    {kBuffStrX, "kBuffStrX"},
    {kBuffAgiX, "kBuffAgiX"},
    {kBuffMindX, "kBuffMindX"},
    {kBuffMRX, "kBuffMRX"},
    {kBuffRDX, "kBuffRDX"},
    {kResX, "kResX"},
    {kExplosionX, "kExplosionX"},
    {kDomeX, "kDomeX"},
    {kDome2X, "kDome2X"},
    {kCreatureSummonX, "kCreatureSummonX"},
    {kFBFieldX, "kFBFieldX"},
    {kSpatSwordX, "kSpatSwordX"},
    {kBrackenRootX, "kBrackenRootX"},
    {kParaFX, "kParaFX"},
    {kSparkle2, "kSparkle2"},
    {kSparkle3, "kSparkle3"},
    {kSparkle4, "kSparkle4"},
    {kHealFountain, "kHealFountain"},
    {kSteamFX, "kSteamFX"},
    {kLightningFling, "kLightningFling"},
    {kLightningFlingReverse, "kLightningFlingReverse"},
    {kLightningField, "kLightningField"},
    {kGreenLightning, "kGreenLightning"},
    {kGreenLightningReverse, "kGreenLightningReverse"},
    {kDMMX, "kDMMX"},
    {kDMMX2, "kDMMX2"},
}};

constexpr std::array<RuntimeCursorSnapshotCase, 14> kRuntimeCursorSnapshotCases = {{
    {128, "crsr_128"}, // Legacy watch cursor resource (kept for parity snapshots).
    {129, "crsr_129"}, // Legacy auxiliary cursor resource (currently not gameplay-selected).
    {130, "crsr_130"}, // Directional movement/facing cursor: North.
    {131, "crsr_131"}, // Directional movement/facing cursor: South.
    {132, "crsr_132"}, // Directional movement/facing cursor: West.
    {133, "crsr_133"}, // Directional movement/facing cursor: East.
    {134, "crsr_134"}, // Directional movement/facing cursor: South-West.
    {135, "crsr_135"}, // Directional movement/facing cursor: South-East.
    {136, "crsr_136"}, // Directional movement/facing cursor: North-West.
    {137, "crsr_137"}, // Directional movement/facing cursor: North-East.
    {138, "crsr_138"}, // Target-selection cursor while targetMode is active.
    {139, "crsr_139"}, // Option override cursor (legacy sword/attack indicator).
    {140, "crsr_140"}, // Pathfinding/watch cursor while path mode is enabled.
    {228, "crsr_228"}, // Join/connect progress cursor (legacy hourglass).
}};

bool GetFlagEnv(const char *name)
{
    const char *value = std::getenv(name);
    if (value == nullptr || value[0] == '\0')
    {
        return false;
    }

    const std::string raw(value);
    return raw == "1" || raw == "true" || raw == "TRUE" || raw == "yes" || raw == "YES";
}

bool GetFlagEnvOrDefault(const char *name, bool defaultValue)
{
    const char *value = std::getenv(name);
    if (value == nullptr || value[0] == '\0')
    {
        return defaultValue;
    }

    const std::string raw(value);
    return raw == "1" || raw == "true" || raw == "TRUE" || raw == "yes" || raw == "YES";
}

bool TryParseIntString(const std::string &input, int *outValue)
{
    if (outValue == nullptr || input.empty())
    {
        return false;
    }

    char *parseEnd = nullptr;
    const long parsed = std::strtol(input.c_str(), &parseEnd, 10);
    if (parseEnd == nullptr || *parseEnd != '\0')
    {
        return false;
    }

    if (parsed < std::numeric_limits<int>::min() || parsed > std::numeric_limits<int>::max())
    {
        return false;
    }

    *outValue = static_cast<int>(parsed);
    return true;
}

bool TryParseUint64String(const std::string &input, uint64_t *outValue)
{
    if (outValue == nullptr || input.empty())
    {
        return false;
    }

    char *parseEnd = nullptr;
    const unsigned long long parsed = std::strtoull(input.c_str(), &parseEnd, 0);
    if (parseEnd == nullptr || *parseEnd != '\0')
    {
        return false;
    }

    *outValue = static_cast<uint64_t>(parsed);
    return true;
}

void ApplyRuntimeConfigOverrides(const FxSnapshotRuntimeConfig *config)
{
    gRuntimeConfigOverrides = RuntimeConfigOverrides{};
    if (config == nullptr)
    {
        return;
    }

    if (config->runtimeDataRoot != nullptr && config->runtimeDataRoot[0] != '\0')
    {
        gRuntimeConfigOverrides.runtimeDataRoot = std::filesystem::path(config->runtimeDataRoot);
    }
    if (config->baselineRoot != nullptr && config->baselineRoot[0] != '\0')
    {
        gRuntimeConfigOverrides.baselineRoot = std::filesystem::path(config->baselineRoot);
    }
    if (config->artifactRoot != nullptr && config->artifactRoot[0] != '\0')
    {
        gRuntimeConfigOverrides.artifactRoot = std::filesystem::path(config->artifactRoot);
    }
    if (config->profilePath != nullptr && config->profilePath[0] != '\0')
    {
        gRuntimeConfigOverrides.profilePath = std::filesystem::path(config->profilePath);
    }
    if (config->backgroundPreset != nullptr && config->backgroundPreset[0] != '\0')
    {
        gRuntimeConfigOverrides.backgroundPreset = config->backgroundPreset;
    }

    gRuntimeConfigOverrides.updateBaselines = config->updateBaselines;
    gRuntimeConfigOverrides.requirePictureAssets = config->requirePictureAssets;
    gRuntimeConfigOverrides.exportReviewArtifacts = config->exportReviewArtifacts;
    gRuntimeConfigOverrides.reviewExposurePercent = config->reviewExposurePercent;
    gRuntimeConfigOverrides.opaqueBackgroundOutput = config->opaqueBackgroundOutput;
}

bool IsRuntimeSnapshotRequested(void)
{
    return GetFlagEnv("OBERIN_FX_RUNTIME_SNAPSHOT");
}

bool IsBaselineUpdateRequested(void)
{
    if (gRuntimeConfigOverrides.updateBaselines == 0)
    {
        return false;
    }
    if (gRuntimeConfigOverrides.updateBaselines == 1)
    {
        return true;
    }
    return GetFlagEnv("OBERIN_UPDATE_EFFECT_BASELINES");
}

bool ShouldExportReviewArtifacts(void)
{
    if (gRuntimeConfigOverrides.exportReviewArtifacts == 0)
    {
        return false;
    }
    if (gRuntimeConfigOverrides.exportReviewArtifacts == 1)
    {
        return true;
    }
    return GetFlagEnv("OBERIN_FX_REVIEW_EXPORT");
}

int ResolveReviewExposurePercent(void)
{
    int exposurePercent = gRuntimeConfigOverrides.reviewExposurePercent;
    if (exposurePercent <= 0)
    {
        if (const char *envValue = std::getenv("OBERIN_FX_REVIEW_EXPOSURE_PERCENT"))
        {
            int parsedValue = 0;
            if (TryParseIntString(envValue, &parsedValue))
            {
                exposurePercent = parsedValue;
            }
        }
    }

    if (exposurePercent <= 0)
    {
        exposurePercent = kDefaultReviewExposurePercent;
    }

    if (exposurePercent < kMinimumReviewExposurePercent)
    {
        exposurePercent = kMinimumReviewExposurePercent;
    }
    else if (exposurePercent > kMaximumReviewExposurePercent)
    {
        exposurePercent = kMaximumReviewExposurePercent;
    }

    return exposurePercent;
}

std::string ResolveRuntimeBackgroundPresetRaw(void)
{
    if (!gRuntimeConfigOverrides.backgroundPreset.empty())
    {
        return gRuntimeConfigOverrides.backgroundPreset;
    }

    if (const char *envValue = std::getenv("OBERIN_FX_RUNTIME_BACKGROUND_PRESET"))
    {
        if (envValue[0] != '\0')
        {
            return std::string(envValue);
        }
    }

    return std::string(kRuntimeBackgroundPresetDark);
}

RuntimeBackgroundConfig ResolveRuntimeBackgroundConfig(void)
{
    RuntimeBackgroundConfig config{};

    std::string preset = ResolveRuntimeBackgroundPresetRaw();
    std::size_t beginIndex = 0;
    while (beginIndex < preset.size() && std::isspace(static_cast<unsigned char>(preset[beginIndex])) != 0)
    {
        ++beginIndex;
    }

    std::size_t finishIndex = preset.size();
    while (finishIndex > beginIndex && std::isspace(static_cast<unsigned char>(preset[finishIndex - 1u])) != 0)
    {
        --finishIndex;
    }

    preset = preset.substr(beginIndex, finishIndex - beginIndex);
    for (char &character : preset)
    {
        character = static_cast<char>(std::tolower(static_cast<unsigned char>(character)));
    }

    if (preset.empty())
    {
        preset = kRuntimeBackgroundPresetDark;
    }

    if (preset == kRuntimeBackgroundPresetNeutralTan)
    {
        config.presetName = kRuntimeBackgroundPresetNeutralTan;
        config.red16 = kRuntimeBackgroundNeutralTanRed;
        config.green16 = kRuntimeBackgroundNeutralTanGreen;
        config.blue16 = kRuntimeBackgroundNeutralTanBlue;
        config.red8 = static_cast<uint8_t>(config.red16 >> 8);
        config.green8 = static_cast<uint8_t>(config.green16 >> 8);
        config.blue8 = static_cast<uint8_t>(config.blue16 >> 8);
        config.opaqueOutput = true;
    }
    else if (preset != kRuntimeBackgroundPresetDark)
    {
        printf("[FXSNAP] unknown background preset '%s'; using '%s'\n", preset.c_str(), kRuntimeBackgroundPresetDark);
    }

    if (gRuntimeConfigOverrides.opaqueBackgroundOutput == 0)
    {
        config.opaqueOutput = false;
    }
    else if (gRuntimeConfigOverrides.opaqueBackgroundOutput == 1)
    {
        config.opaqueOutput = true;
    }
    else if (const char *envValue = std::getenv("OBERIN_FX_RUNTIME_OPAQUE_BACKGROUND"))
    {
        if (envValue[0] != '\0')
        {
            config.opaqueOutput = GetFlagEnv("OBERIN_FX_RUNTIME_OPAQUE_BACKGROUND");
        }
    }

    return config;
}

bool DirectoryExists(const std::filesystem::path &path)
{
    std::error_code ec;
    return std::filesystem::is_directory(path, ec);
}

bool FileExists(const std::filesystem::path &path)
{
    std::error_code ec;
    return std::filesystem::exists(path, ec);
}

std::vector<std::filesystem::path> GetDefaultRuntimeRequiredAssets(void)
{
    return {
        std::filesystem::path("Oberin Graphics") / "General.pxt",
        std::filesystem::path("Oberin Graphics") / "General.pxt.rsrc",
    };
}

bool ValidateRuntimeRequiredAssets(
    const std::filesystem::path &runtimeRoot,
    const std::vector<std::filesystem::path> &requiredAssets)
{
    for (const std::filesystem::path &relativeAsset : requiredAssets)
    {
        if (relativeAsset.empty())
        {
            continue;
        }

        const std::filesystem::path assetPath = runtimeRoot / relativeAsset;
        if (!FileExists(assetPath))
        {
            printf("[FXSNAP] missing required runtime asset: %s\n", assetPath.string().c_str());
            return false;
        }
    }

    return true;
}

bool HasExpectedRuntimeAssets(const std::filesystem::path &root)
{
    return DirectoryExists(root / "Oberin Graphics") &&
           FileExists(root / "Oberin Graphics" / "General.pxt");
}

std::vector<uint8_t> ReadBinaryFile(const std::filesystem::path &path);
uint64_t HashFNV1a64(const std::vector<uint8_t> &bytes);

bool ValidateRuntimeFixtureManifest(
    const std::filesystem::path &runtimeRoot,
    const std::vector<std::filesystem::path> &requiredAssets,
    const std::vector<RuntimeFixtureManifestEntry> &manifestEntries)
{
    if (manifestEntries.empty())
    {
        return true;
    }

    std::unordered_map<std::string, uint64_t> manifestHashByPath;
    manifestHashByPath.reserve(manifestEntries.size());
    for (const RuntimeFixtureManifestEntry &entry : manifestEntries)
    {
        const std::string key = entry.relativePath.generic_string();
        if (key.empty())
        {
            continue;
        }
        manifestHashByPath[key] = entry.expectedHash;
    }

    for (const std::filesystem::path &requiredAsset : requiredAssets)
    {
        const std::string key = requiredAsset.generic_string();
        if (manifestHashByPath.find(key) == manifestHashByPath.cend())
        {
            printf("[FXSNAP] fixture manifest missing required asset entry: %s\n", key.c_str());
            return false;
        }
    }

    for (const RuntimeFixtureManifestEntry &entry : manifestEntries)
    {
        const std::filesystem::path assetPath = runtimeRoot / entry.relativePath;
        if (!FileExists(assetPath))
        {
            printf("[FXSNAP] fixture manifest asset missing: %s\n", assetPath.string().c_str());
            return false;
        }

        std::error_code sizeError;
        const std::uintmax_t fileSize = std::filesystem::file_size(assetPath, sizeError);
        if (sizeError)
        {
            printf("[FXSNAP] fixture manifest asset size unreadable: %s (%s)\n",
                   assetPath.string().c_str(),
                   sizeError.message().c_str());
            return false;
        }

        uint64_t actualHash = 0;
        if (fileSize == 0)
        {
            actualHash = HashFNV1a64(std::vector<uint8_t>{});
        }
        else
        {
            const std::vector<uint8_t> assetBytes = ReadBinaryFile(assetPath);
            if (assetBytes.empty())
            {
                printf("[FXSNAP] fixture manifest asset unreadable: %s\n", assetPath.string().c_str());
                return false;
            }
            actualHash = HashFNV1a64(assetBytes);
        }

        if (actualHash != entry.expectedHash)
        {
            printf(
                "[FXSNAP] fixture manifest checksum mismatch: %s expected=0x%llx actual=0x%llx\n",
                assetPath.string().c_str(),
                static_cast<unsigned long long>(entry.expectedHash),
                static_cast<unsigned long long>(actualHash));
            return false;
        }
    }

    return true;
}

std::vector<std::filesystem::path> BuildRuntimeDataRootCandidates(void)
{
    std::vector<std::filesystem::path> candidates;
    candidates.reserve(2);

    if (!gRuntimeConfigOverrides.runtimeDataRoot.empty())
    {
        candidates.push_back(gRuntimeConfigOverrides.runtimeDataRoot);
        return candidates;
    }

    if (const char *dataRootEnv = std::getenv("OBERIN_FX_RUNTIME_DATA_ROOT"))
    {
        if (dataRootEnv[0] != '\0')
        {
            candidates.emplace_back(dataRootEnv);
        }
    }

    return candidates;
}

std::filesystem::path ResolveRuntimeDataRoot(void)
{
    const std::vector<std::filesystem::path> candidates = BuildRuntimeDataRootCandidates();
    for (const std::filesystem::path &candidate : candidates)
    {
        if (HasExpectedRuntimeAssets(candidate))
        {
            return candidate;
        }
    }

    return {};
}

bool OpenRequiredResourceFork(const char *path, short *refNum, bool required)
{
    if (refNum != nullptr && *refNum >= 0)
    {
        return true;
    }

    if (path == nullptr || path[0] == '\0')
    {
        if (required)
        {
            printf("[FXSNAP] required resource path is empty.\n");
        }
        return !required;
    }

    FSSpec spec{};
    const OSErr makeErr = FSMakeFSSpec(0, 0, path, &spec);
    if (makeErr != noErr)
    {
        if (required)
        {
            printf("[FXSNAP] required resource not found: %s (FSMakeFSSpec err=%d)\n", path, makeErr);
        }
        return !required;
    }

    const short openedRef = FSpOpenResFile(&spec, fsRdPerm);
    if (openedRef == -1)
    {
        if (required)
        {
            printf("[FXSNAP] failed to open required resource fork: %s\n", path);
        }
        return !required;
    }

    if (refNum != nullptr)
    {
        *refNum = openedRef;
    }
    return true;
}

bool OpenResourceForkFromCandidates(
    const std::vector<const char *> &paths,
    short *refNum,
    bool required,
    const char *label)
{
    if (refNum != nullptr && *refNum >= 0)
    {
        return true;
    }

    for (const char *path : paths)
    {
        short openedRef = -1;
        if (OpenRequiredResourceFork(path, &openedRef, false) && openedRef >= 0)
        {
            if (refNum != nullptr)
            {
                *refNum = openedRef;
            }
            return true;
        }
    }

    if (required)
    {
        printf("[FXSNAP] required resource not found for %s. Tried:\n", label ? label : "(unknown)");
        for (const char *path : paths)
        {
            if (path && path[0] != '\0')
            {
                printf("[FXSNAP]   - %s\n", path);
            }
        }
    }
    return !required;
}

std::string FormatCursorIDSet(const std::set<short> &cursorIDs)
{
    if (cursorIDs.empty())
    {
        return "(none)";
    }

    std::ostringstream stream;
    bool first = true;
    for (short cursorID : cursorIDs)
    {
        if (!first)
        {
            stream << ", ";
        }
        stream << cursorID;
        first = false;
    }
    return stream.str();
}

std::set<short> EnumerateCursorIDsInResourceFork(short refNum)
{
    std::set<short> cursorIDs;
    if (refNum < 0 || !Pomme::Files::IsRefNumLegal(refNum))
    {
        return cursorIDs;
    }

    const short previousRefNum = CurResFile();
    const bool restorePrevious = previousRefNum > 0 && Pomme::Files::IsRefNumLegal(previousRefNum);

    UseResFile(refNum);
    const short cursorResourceCount = Count1Resources('crsr');
    for (short index = 1; index <= cursorResourceCount; ++index)
    {
        Handle cursorResource = Get1IndResource('crsr', index);
        if (!cursorResource)
        {
            continue;
        }

        short cursorID = 0;
        ResType cursorType = 0;
        GetResInfo(cursorResource, &cursorID, &cursorType, nullptr);
        ReleaseResource(cursorResource);
        if (cursorType == 'crsr')
        {
            cursorIDs.insert(cursorID);
        }
    }

    if (restorePrevious)
    {
        UseResFile(previousRefNum);
    }
    return cursorIDs;
}

bool ValidateRuntimeCursorSnapshotCoverage(void)
{
    std::set<short> resourceCursorIDs = EnumerateCursorIDsInResourceFork(gRuntimeGeneralResRef);
    const std::set<short> clientCursorIDs = EnumerateCursorIDsInResourceFork(gRuntimeClientResRef);
    resourceCursorIDs.insert(clientCursorIDs.cbegin(), clientCursorIDs.cend());
    if (resourceCursorIDs.empty())
    {
        printf("[CURSOR-SNAP] no 'crsr' resource IDs discovered in open runtime resource forks.\n");
        return false;
    }

    std::set<short> snapshotCaseCursorIDs;
    for (const RuntimeCursorSnapshotCase &cursorCase : kRuntimeCursorSnapshotCases)
    {
        snapshotCaseCursorIDs.insert(cursorCase.cursorID);
    }

    std::set<short> resourceOnlyCursorIDs;
    std::set_difference(
        resourceCursorIDs.cbegin(),
        resourceCursorIDs.cend(),
        snapshotCaseCursorIDs.cbegin(),
        snapshotCaseCursorIDs.cend(),
        std::inserter(resourceOnlyCursorIDs, resourceOnlyCursorIDs.begin()));

    std::set<short> missingResourceCursorIDs;
    std::set_difference(
        snapshotCaseCursorIDs.cbegin(),
        snapshotCaseCursorIDs.cend(),
        resourceCursorIDs.cbegin(),
        resourceCursorIDs.cend(),
        std::inserter(missingResourceCursorIDs, missingResourceCursorIDs.begin()));

    if (!resourceOnlyCursorIDs.empty())
    {
        printf(
            "[CURSOR-SNAP] discovered resource-backed cursor IDs without snapshot coverage: %s\n",
            FormatCursorIDSet(resourceOnlyCursorIDs).c_str());
        return false;
    }

    if (!missingResourceCursorIDs.empty())
    {
        printf(
            "[CURSOR-SNAP] snapshot case includes cursor IDs that are missing from open resources: %s\n",
            FormatCursorIDSet(missingResourceCursorIDs).c_str());
        return false;
    }

    printf("[CURSOR-SNAP] resource cursor IDs covered by snapshots: %s\n", FormatCursorIDSet(resourceCursorIDs).c_str());
    return true;
}

bool InitializeRuntimePommeCore(
    const std::vector<std::filesystem::path> &requiredAssets,
    const std::vector<RuntimeFixtureManifestEntry> &manifestEntries)
{
    const std::filesystem::path runtimeRoot = ResolveRuntimeDataRoot();
    if (runtimeRoot.empty())
    {
        printf("[FXSNAP] unable to resolve runtime data root containing Oberin assets.\n");
        return false;
    }

    if (!ValidateRuntimeRequiredAssets(runtimeRoot, requiredAssets))
    {
        return false;
    }

    if (!ValidateRuntimeFixtureManifest(runtimeRoot, requiredAssets, manifestEntries))
    {
        return false;
    }

    std::error_code ec;
    std::filesystem::current_path(runtimeRoot, ec);
    if (ec)
    {
        printf("[FXSNAP] failed to switch to runtime data root '%s': %s\n",
               runtimeRoot.string().c_str(),
               ec.message().c_str());
        return false;
    }

    if (!gRuntimePommeInitialized)
    {
        // Snapshot mode intentionally bypasses full game startup.
        // Initialize only the minimum core needed for offscreen FX rendering.
        if (!Pomme::Files::IsRefNumLegal(0))
        {
            Pomme::Files::Init();
            Pomme::Graphics::Init();
        }
        gRuntimePommeInitialized = true;
    }

    if (!OpenRequiredResourceFork("Oberin Graphics:General.pxt", &gRuntimeGeneralResRef, true))
    {
        return false;
    }
    // Cursor snapshots need client-side cursor resources (for example `crsr 228`).
    // Probe both packaged runtime and source-tree layouts.
    (void)OpenResourceForkFromCandidates(
        {
            "OberinClient.rsrc",
            "rsrc/OberinClient.rsrc",
            "../rsrc/OberinClient.rsrc"
        },
        &gRuntimeClientResRef,
        false,
        "OberinClient.rsrc");

    return true;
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

std::filesystem::path GetArtifactRootPath()
{
    std::filesystem::path artifactRoot;
    if (!gRuntimeConfigOverrides.artifactRoot.empty())
    {
        artifactRoot = gRuntimeConfigOverrides.artifactRoot;
    }

    if (const char *artifactDirEnv = std::getenv("OBERIN_EFFECTS_ARTIFACT_DIR"))
    {
        if (artifactDirEnv[0] != '\0' && artifactRoot.empty())
        {
            artifactRoot = std::filesystem::path(artifactDirEnv);
        }
    }

    if (artifactRoot.empty())
    {
        return {};
    }

    if (const char *artifactArchEnv = std::getenv("OBERIN_EFFECTS_ARTIFACT_ARCH"))
    {
        if (artifactArchEnv[0] != '\0')
        {
            return artifactRoot / artifactArchEnv;
        }
    }

    return artifactRoot / GetArchitecturePlatformTag();
}

std::filesystem::path GetRuntimeBaselinePath()
{
    std::filesystem::path baselineRoot;
    if (!gRuntimeConfigOverrides.baselineRoot.empty())
    {
        baselineRoot = gRuntimeConfigOverrides.baselineRoot;
    }

    if (const char *baselineEnv = std::getenv("OBERIN_EFFECTS_BASELINE_DIR"))
    {
        if (baselineEnv[0] != '\0' && baselineRoot.empty())
        {
            baselineRoot = std::filesystem::path(baselineEnv);
        }
    }

    if (baselineRoot.empty())
    {
        return {};
    }

    if (const char *baselineArchEnv = std::getenv("OBERIN_EFFECTS_BASELINE_ARCH"))
    {
        if (baselineArchEnv[0] != '\0')
        {
            return baselineRoot / baselineArchEnv;
        }
    }

    return baselineRoot / GetArchitecturePlatformTag();
}

std::filesystem::path GetRuntimeProfilePath()
{
    if (!gRuntimeConfigOverrides.profilePath.empty())
    {
        return gRuntimeConfigOverrides.profilePath;
    }
    if (const char *profileEnv = std::getenv("OBERIN_FX_RUNTIME_PROFILE"))
    {
        if (profileEnv[0] != '\0')
        {
            return std::filesystem::path(profileEnv);
        }
    }
    return {};
}

std::vector<uint8_t> ReadBinaryFile(const std::filesystem::path &path)
{
    std::ifstream stream(path, std::ios::binary | std::ios::ate);
    if (!stream)
    {
        return {};
    }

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

uint64_t HashFNV1a64(const std::vector<uint8_t> &bytes)
{
    uint64_t hash = 14695981039346656037ull;
    for (const uint8_t byte : bytes)
    {
        hash ^= byte;
        hash *= 1099511628211ull;
    }
    return hash;
}

std::string TrimAsciiWhitespace(const std::string &input)
{
    const std::size_t begin = input.find_first_not_of(" \t\r\n");
    if (begin == std::string::npos)
    {
        return {};
    }

    const std::size_t lastPos = input.find_last_not_of(" \t\r\n");
    return input.substr(begin, (lastPos - begin) + 1u);
}

bool TryParseBoolString(const std::string &input, bool *outValue)
{
    if (outValue == nullptr)
    {
        return false;
    }

    if (input.empty())
    {
        return false;
    }

    if (input == "1" || input == "true" || input == "TRUE" || input == "yes" || input == "YES")
    {
        *outValue = true;
        return true;
    }

    if (input == "0" || input == "false" || input == "FALSE" || input == "no" || input == "NO")
    {
        *outValue = false;
        return true;
    }

    return false;
}

const RuntimeEffectCase *FindRuntimeEffectCaseByName(const std::string &effectName)
{
    for (const RuntimeEffectCase &effectCase : kRuntimeEffectCases)
    {
        if (effectName == effectCase.name)
        {
            return &effectCase;
        }
    }

    return nullptr;
}

std::vector<RuntimeEffectCase> GetDefaultRuntimeEffectCases()
{
    std::vector<RuntimeEffectCase> effectCases;
    effectCases.reserve(kRuntimeEffectCases.size());
    for (std::size_t index = 0; index < kRuntimeEffectCases.size(); ++index)
    {
        effectCases.push_back(kRuntimeEffectCases[index]);
    }
    return effectCases;
}

bool LoadRuntimeFixtureManifest(
    const std::filesystem::path &manifestPath,
    std::vector<RuntimeFixtureManifestEntry> *outEntries)
{
    if (outEntries == nullptr)
    {
        return false;
    }

    outEntries->clear();

    std::ifstream stream(manifestPath, std::ios::in);
    if (!stream)
    {
        printf("[FXSNAP] failed to open fixture manifest: %s\n", manifestPath.string().c_str());
        return false;
    }

    std::string line;
    int lineNumber = 0;
    std::set<std::string> seenPaths;
    while (std::getline(stream, line))
    {
        ++lineNumber;
        const std::string trimmed = TrimAsciiWhitespace(line);
        if (trimmed.empty() || trimmed.rfind("#", 0) == 0)
        {
            continue;
        }

        const std::size_t delimiter = trimmed.find('\t');
        if (delimiter == std::string::npos)
        {
            printf("[FXSNAP] invalid fixture manifest line %d (expected path<TAB>hash): %s\n", lineNumber, trimmed.c_str());
            return false;
        }

        const std::string rawPath = TrimAsciiWhitespace(trimmed.substr(0, delimiter));
        const std::string rawHash = TrimAsciiWhitespace(trimmed.substr(delimiter + 1u));
        if (rawPath.empty() || rawHash.empty())
        {
            printf("[FXSNAP] invalid fixture manifest line %d (empty path/hash)\n", lineNumber);
            return false;
        }

        uint64_t expectedHash = 0;
        if (!TryParseUint64String(rawHash, &expectedHash))
        {
            printf("[FXSNAP] invalid fixture manifest hash at line %d: %s\n", lineNumber, rawHash.c_str());
            return false;
        }

        const std::string pathKey = std::filesystem::path(rawPath).generic_string();
        if (!seenPaths.insert(pathKey).second)
        {
            printf("[FXSNAP] duplicate fixture manifest asset at line %d: %s\n", lineNumber, rawPath.c_str());
            return false;
        }

        RuntimeFixtureManifestEntry entry{};
        entry.relativePath = std::filesystem::path(rawPath);
        entry.expectedHash = expectedHash;
        outEntries->push_back(entry);
    }

    if (outEntries->empty())
    {
        printf("[FXSNAP] fixture manifest has no entries: %s\n", manifestPath.string().c_str());
        return false;
    }

    return true;
}

RuntimeProfileConfig LoadRuntimeProfile(const std::filesystem::path &profilePath)
{
    RuntimeProfileConfig profile;
    profile.loaded = true;

    std::ifstream stream(profilePath, std::ios::in);
    if (!stream)
    {
        printf("[FXSNAP] failed to open runtime profile: %s\n", profilePath.string().c_str());
        profile.valid = false;
        return profile;
    }

    std::string line;
    int lineNumber = 0;
    while (std::getline(stream, line))
    {
        ++lineNumber;
        const std::string trimmed = TrimAsciiWhitespace(line);
        if (trimmed.empty() || trimmed.rfind("#", 0) == 0)
        {
            continue;
        }

        const std::size_t delimiter = trimmed.find('=');
        if (delimiter == std::string::npos)
        {
            printf("[FXSNAP] invalid profile line %d (expected key=value): %s\n", lineNumber, trimmed.c_str());
            profile.valid = false;
            continue;
        }

        const std::string key = TrimAsciiWhitespace(trimmed.substr(0, delimiter));
        const std::string value = TrimAsciiWhitespace(trimmed.substr(delimiter + 1u));
        if (key.empty())
        {
            printf("[FXSNAP] invalid profile line %d (empty key): %s\n", lineNumber, trimmed.c_str());
            profile.valid = false;
            continue;
        }

        if (key == "effect")
        {
            const RuntimeEffectCase *effectCase = FindRuntimeEffectCaseByName(value);
            if (effectCase == nullptr)
            {
                printf("[FXSNAP] unknown profile effect '%s' at line %d\n", value.c_str(), lineNumber);
                profile.valid = false;
                continue;
            }
            profile.effectCases.push_back(*effectCase);
            continue;
        }

        if (key == "require_picture_assets")
        {
            bool parsedValue = false;
            if (!TryParseBoolString(value, &parsedValue))
            {
                printf("[FXSNAP] invalid require_picture_assets value '%s' at line %d\n", value.c_str(), lineNumber);
                profile.valid = false;
                continue;
            }
            profile.requirePictureAssetsOverride = parsedValue ? 1 : 0;
            continue;
        }

        if (key == "asset")
        {
            if (value.empty())
            {
                printf("[FXSNAP] invalid asset value at line %d\n", lineNumber);
                profile.valid = false;
                continue;
            }
            profile.requiredAssetPaths.emplace_back(value);
            continue;
        }

        if (key == "asset_manifest")
        {
            if (value.empty())
            {
                printf("[FXSNAP] invalid asset_manifest value at line %d\n", lineNumber);
                profile.valid = false;
                continue;
            }
            profile.fixtureManifestPath = std::filesystem::path(value);
            continue;
        }

        // Unknown keys are ignored to permit forward-compatible profile additions.
        printf("[FXSNAP] ignoring unknown profile key '%s' at line %d\n", key.c_str(), lineNumber);
    }

    if (!profile.fixtureManifestPath.empty())
    {
        const std::filesystem::path manifestPath = profile.fixtureManifestPath.is_absolute()
                                                       ? profile.fixtureManifestPath
                                                       : (profilePath.parent_path() / profile.fixtureManifestPath);
        if (!LoadRuntimeFixtureManifest(manifestPath, &profile.fixtureManifestEntries))
        {
            profile.valid = false;
        }
        else
        {
            profile.fixtureManifestPath = manifestPath;
        }
    }

    return profile;
}

std::unordered_map<std::string, std::string> ReadAnimationBaselineSummary(const std::filesystem::path &summaryPath)
{
    std::unordered_map<std::string, std::string> summaryByEffect;

    std::ifstream stream(summaryPath, std::ios::in);
    if (!stream)
    {
        return summaryByEffect;
    }

    std::string line;
    while (std::getline(stream, line))
    {
        const std::string trimmed = TrimAsciiWhitespace(line);
        if (trimmed.empty() || trimmed.rfind("Runtime effect", 0) == 0)
        {
            continue;
        }

        const std::size_t delimiter = trimmed.find(':');
        if (delimiter == std::string::npos)
        {
            continue;
        }

        const std::string key = TrimAsciiWhitespace(trimmed.substr(0, delimiter));
        const std::string value = TrimAsciiWhitespace(trimmed.substr(delimiter + 1u));
        if (!key.empty() && !value.empty())
        {
            summaryByEffect[key] = value;
        }
    }

    return summaryByEffect;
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

std::string BuildAnimationSummaryValue(int frameCount, int uniqueFrameCount, bool noMotion, uint64_t sequenceHash)
{
    std::ostringstream value;
    value
        << "frames=" << frameCount
        << " duration_ms=" << AnimationDurationMillis(frameCount)
        << " unique_frames=" << uniqueFrameCount
        << " no_motion=" << (noMotion ? 1 : 0)
        << " sequence_hash=0x" << std::hex << sequenceHash << std::dec;
    return value.str();
}

struct SnapshotBounds
{
    int left;
    int top;
    int right;
    int bottom;
    bool hasContent;
};

struct RuntimeRenderResult
{
    std::vector<std::vector<uint8_t>> frames;
    int canvasWidth = 0;
    int canvasHeight = 0;
    int cycleFrameCount = 0;
    int expansionAttempts = 0;
    bool touchedCanvasEdge = false;
};

struct RuntimeEffectCanvasReportRow
{
    std::string effectName;
    int initialCanvasWidth = 0;
    int initialCanvasHeight = 0;
    int finalCanvasWidth = 0;
    int finalCanvasHeight = 0;
    int expansionAttempts = 0;
    int cycleFrames = 0;
    int replayCycles = 0;
    int totalFrames = 0;
    int durationMs = 0;
    int croppedWidth = 0;
    int croppedHeight = 0;
    int pictureMisses = 0;
    int touchedCanvasEdge = 0;
};

void RuntimeHarnessWriteErrorLog(const char *message)
{
    (void)message;
}

void ConfigureRuntimeFXContext(void)
{
    FXRuntimeContext context{};
    context.gameTime = &gRuntimeContextGameTime;
    context.destRect = gRuntimeContextDestRect;
    context.destCreatureRect = gRuntimeContextDestCreatureRect;
    context.nightVision = &gRuntimeContextNightVision;
    context.darkness = &gRuntimeContextDarkness;
    context.inDungeon = &gRuntimeContextInDungeon;
    context.writeErrorLog = RuntimeHarnessWriteErrorLog;
    fxrt_SetRuntimeContext(&context);
}

void SetupRuntimeGeometry(int canvasWidth, int canvasHeight)
{
    TRect *destRect = fxrt_GetDestRectArray();
    TRect *destCreatureRect = fxrt_GetDestCreatureRectArray();

    for (int i = 0; i < kMaxScreenElements; ++i)
    {
        tb_SetRect(&destRect[i], 0, 0, 0, 0);
        tb_SetRect(&destCreatureRect[i], 0, 0, 0, 0);
    }

    // Keep source/target spacing similar to in-game cast distance while centering
    // in a larger canvas so long effects do not clip.
    constexpr int kCreatureSize = 56;
    constexpr int kHalfCreatureSize = kCreatureSize / 2;
    constexpr int kHalfCastSpacing = 72;

    const int sourceCenterX = (canvasWidth / 2) - kHalfCastSpacing;
    const int destinationCenterX = (canvasWidth / 2) + kHalfCastSpacing;
    const int creatureCenterY = canvasHeight / 2;

    tb_SetRect(
        &destRect[kSourcePosition],
        sourceCenterX - kHalfCreatureSize,
        creatureCenterY - kHalfCreatureSize,
        sourceCenterX + kHalfCreatureSize,
        creatureCenterY + kHalfCreatureSize);
    tb_SetRect(
        &destCreatureRect[kSourcePosition],
        sourceCenterX - kHalfCreatureSize,
        creatureCenterY - kHalfCreatureSize,
        sourceCenterX + kHalfCreatureSize,
        creatureCenterY + kHalfCreatureSize);

    tb_SetRect(
        &destRect[kDestinationPosition],
        destinationCenterX - kHalfCreatureSize,
        creatureCenterY - kHalfCreatureSize,
        destinationCenterX + kHalfCreatureSize,
        creatureCenterY + kHalfCreatureSize);
    tb_SetRect(
        &destCreatureRect[kDestinationPosition],
        destinationCenterX - kHalfCreatureSize,
        creatureCenterY - kHalfCreatureSize,
        destinationCenterX + kHalfCreatureSize,
        creatureCenterY + kHalfCreatureSize);
}

void ResetLocalEffectSlots(void)
{
    for (int i = 0; i < kMaxLocalFX; ++i)
    {
        localEffectsServiced[i] = false;
        localEffectsDestination[i] = 255;
    }
    gr_KillLocalFX();
}

void FillRuntimeBackground(TBitmap bitmap, const RuntimeBackgroundConfig &backgroundConfig)
{
    TRect rect{};
    tb_GetBitmapRect(bitmap, &rect);

    const int width = rect.right - rect.left;
    const int height = rect.bottom - rect.top;

    for (int y = 0; y < height; ++y)
    {
        for (int x = 0; x < width; ++x)
        {
            tb_SetPixelRGB(bitmap, x, y, backgroundConfig.red16, backgroundConfig.green16, backgroundConfig.blue16);
        }
    }
}

std::vector<uint8_t> CaptureBitmapRgb(TBitmap bitmap)
{
    TRect rect{};
    tb_GetBitmapRect(bitmap, &rect);
    const int width = rect.right - rect.left;
    const int height = rect.bottom - rect.top;

    std::vector<uint8_t> rgb(static_cast<std::size_t>(width * height * 3), 0);

    for (int y = 0; y < height; ++y)
    {
        for (int x = 0; x < width; ++x)
        {
            unsigned int red = 0;
            unsigned int green = 0;
            unsigned int blue = 0;
            tb_GetPixelRGB(bitmap, x, y, &red, &green, &blue);

            const std::size_t pixelIndex = (static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)) * 3u;
            rgb[pixelIndex] = static_cast<uint8_t>(red >> 8);
            rgb[pixelIndex + 1u] = static_cast<uint8_t>(green >> 8);
            rgb[pixelIndex + 2u] = static_cast<uint8_t>(blue >> 8);
        }
    }

    return rgb;
}

std::vector<uint8_t> CaptureBitmapRgba(TBitmap bitmap, const std::vector<uint8_t> &backgroundRgb)
{
    TRect rect{};
    tb_GetBitmapRect(bitmap, &rect);
    const int width = rect.right - rect.left;
    const int height = rect.bottom - rect.top;

    if (backgroundRgb.size() != static_cast<std::size_t>(width * height * 3))
    {
        return {};
    }

    std::vector<uint8_t> rgba(static_cast<std::size_t>(width * height * static_cast<int>(kRgbaPixelStride)), 0);

    for (int y = 0; y < height; ++y)
    {
        for (int x = 0; x < width; ++x)
        {
            unsigned int red = 0;
            unsigned int green = 0;
            unsigned int blue = 0;
            tb_GetPixelRGB(bitmap, x, y, &red, &green, &blue);

            const uint8_t red8 = static_cast<uint8_t>(red >> 8);
            const uint8_t green8 = static_cast<uint8_t>(green >> 8);
            const uint8_t blue8 = static_cast<uint8_t>(blue >> 8);

            const std::size_t srcIndex = (static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)) * 3u;
            const bool isBackground =
                (red8 == backgroundRgb[srcIndex]) &&
                (green8 == backgroundRgb[srcIndex + 1u]) &&
                (blue8 == backgroundRgb[srcIndex + 2u]);

            const std::size_t dstIndex = (static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)) * kRgbaPixelStride;
            rgba[dstIndex] = isBackground ? 0u : red8;
            rgba[dstIndex + 1u] = isBackground ? 0u : green8;
            rgba[dstIndex + 2u] = isBackground ? 0u : blue8;
            rgba[dstIndex + kRgbaAlphaOffset] = isBackground ? 0u : 0xFFu;
        }
    }

    return rgba;
}

SnapshotBounds ComputeRawContentBounds(const std::vector<std::vector<uint8_t>> &frames, int width, int height)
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
                const std::size_t alphaIndex = (static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)) * kRgbaPixelStride + kRgbaAlphaOffset;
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

    return bounds;
}

SnapshotBounds ComputeFrameContentBounds(const std::vector<uint8_t> &frame, int width, int height)
{
    SnapshotBounds bounds{width, height, -1, -1, false};
    if (frame.size() != static_cast<std::size_t>(width * height * static_cast<int>(kRgbaPixelStride)))
    {
        return bounds;
    }

    for (int y = 0; y < height; ++y)
    {
        for (int x = 0; x < width; ++x)
        {
            const std::size_t alphaIndex =
                (static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)) * kRgbaPixelStride + kRgbaAlphaOffset;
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

SnapshotBounds ComputeContentBounds(const std::vector<std::vector<uint8_t>> &frames, int width, int height)
{
    SnapshotBounds bounds = ComputeRawContentBounds(frames, width, height);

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

bool BoundsTouchCanvasEdge(const SnapshotBounds &bounds, int width, int height)
{
    if (!bounds.hasContent)
    {
        return false;
    }

    return bounds.left <= 0 ||
           bounds.top <= 0 ||
           bounds.right >= (width - 1) ||
           bounds.bottom >= (height - 1);
}

std::vector<uint8_t> CropFrameRgba(const std::vector<uint8_t> &frame, int sourceWidth, int sourceHeight, const SnapshotBounds &bounds)
{
    if (frame.size() != static_cast<std::size_t>(sourceWidth * sourceHeight * static_cast<int>(kRgbaPixelStride)))
    {
        return {};
    }

    const int cropWidth = (bounds.right - bounds.left) + 1;
    const int cropHeight = (bounds.bottom - bounds.top) + 1;
    std::vector<uint8_t> cropped(static_cast<std::size_t>(cropWidth * cropHeight * static_cast<int>(kRgbaPixelStride)), 0);

    for (int y = 0; y < cropHeight; ++y)
    {
        const int sourceY = bounds.top + y;
        for (int x = 0; x < cropWidth; ++x)
        {
            const int sourceX = bounds.left + x;
            const std::size_t sourceIndex = (static_cast<std::size_t>(sourceY) * static_cast<std::size_t>(sourceWidth) + static_cast<std::size_t>(sourceX)) * kRgbaPixelStride;
            const std::size_t destIndex = (static_cast<std::size_t>(y) * static_cast<std::size_t>(cropWidth) + static_cast<std::size_t>(x)) * kRgbaPixelStride;
            cropped[destIndex] = frame[sourceIndex];
            cropped[destIndex + 1u] = frame[sourceIndex + 1u];
            cropped[destIndex + 2u] = frame[sourceIndex + 2u];
            cropped[destIndex + kRgbaAlphaOffset] = frame[sourceIndex + kRgbaAlphaOffset];
        }
    }

    return cropped;
}

std::vector<std::vector<uint8_t>> CropFramesToContent(const std::vector<std::vector<uint8_t>> &frames, int sourceWidth, int sourceHeight, int *croppedWidth, int *croppedHeight)
{
    const SnapshotBounds bounds = ComputeContentBounds(frames, sourceWidth, sourceHeight);
    const int width = (bounds.right - bounds.left) + 1;
    const int height = (bounds.bottom - bounds.top) + 1;
    if (croppedWidth != nullptr)
    {
        *croppedWidth = width;
    }
    if (croppedHeight != nullptr)
    {
        *croppedHeight = height;
    }

    std::vector<std::vector<uint8_t>> croppedFrames;
    croppedFrames.reserve(frames.size());
    for (const std::vector<uint8_t> &frame : frames)
    {
        const std::vector<uint8_t> cropped = CropFrameRgba(frame, sourceWidth, sourceHeight, bounds);
        if (cropped.empty())
        {
            return {};
        }
        croppedFrames.push_back(cropped);
    }
    return croppedFrames;
}

void ApplyOpaqueBackgroundToFrames(
    std::vector<std::vector<uint8_t>> *frames,
    uint8_t backgroundRed,
    uint8_t backgroundGreen,
    uint8_t backgroundBlue)
{
    if (frames == nullptr)
    {
        return;
    }

    for (std::vector<uint8_t> &frame : *frames)
    {
        for (std::size_t offset = 0; offset + 3u < frame.size(); offset += kRgbaPixelStride)
        {
            const bool wasTransparent = frame[offset + kRgbaAlphaOffset] == 0u;
            if (wasTransparent)
            {
                frame[offset] = backgroundRed;
                frame[offset + 1u] = backgroundGreen;
                frame[offset + 2u] = backgroundBlue;
            }
            frame[offset + kRgbaAlphaOffset] = 0xFFu;
        }
    }
}

bool FramesContainVisibleContent(const std::vector<std::vector<uint8_t>> &frames)
{
    for (const std::vector<uint8_t> &frame : frames)
    {
        for (std::size_t offset = kRgbaAlphaOffset; offset < frame.size(); offset += kRgbaPixelStride)
        {
            if (frame[offset] != 0u)
            {
                return true;
            }
        }
    }

    return false;
}

void SetCursorOverlayPixel(
    std::vector<uint8_t> *rgba,
    int width,
    int height,
    int x,
    int y,
    uint8_t red,
    uint8_t green,
    uint8_t blue,
    uint8_t alpha)
{
    if (rgba == nullptr || width <= 0 || height <= 0)
    {
        return;
    }
    if (x < 0 || x >= width || y < 0 || y >= height)
    {
        return;
    }

    const std::size_t pixelIndex =
        (static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)) * kRgbaPixelStride;
    if (pixelIndex + kRgbaAlphaOffset >= rgba->size())
    {
        return;
    }

    const uint8_t dstRed = (*rgba)[pixelIndex + 0u];
    const uint8_t dstGreen = (*rgba)[pixelIndex + 1u];
    const uint8_t dstBlue = (*rgba)[pixelIndex + 2u];
    const uint8_t dstAlpha = (*rgba)[pixelIndex + kRgbaAlphaOffset];

    const uint32_t srcA = (uint32_t)alpha;
    const uint32_t dstA = (uint32_t)dstAlpha;
    const uint32_t outA = srcA + ((dstA * (255u - srcA) + 127u) / 255u);
    if (outA == 0u)
    {
        return;
    }

    const uint32_t invSrcA = 255u - srcA;
    const uint32_t outRedPremul = (uint32_t)red * srcA + (((uint32_t)dstRed * dstA * invSrcA) + 127u) / 255u;
    const uint32_t outGreenPremul = (uint32_t)green * srcA + (((uint32_t)dstGreen * dstA * invSrcA) + 127u) / 255u;
    const uint32_t outBluePremul = (uint32_t)blue * srcA + (((uint32_t)dstBlue * dstA * invSrcA) + 127u) / 255u;

    (*rgba)[pixelIndex + 0u] = (uint8_t)((outRedPremul + (outA / 2u)) / outA);
    (*rgba)[pixelIndex + 1u] = (uint8_t)((outGreenPremul + (outA / 2u)) / outA);
    (*rgba)[pixelIndex + 2u] = (uint8_t)((outBluePremul + (outA / 2u)) / outA);
    (*rgba)[pixelIndex + kRgbaAlphaOffset] = (uint8_t)outA;
}

void DrawCursorHotspotMarker(std::vector<uint8_t> *rgba, int width, int height, int hotX, int hotY)
{
    constexpr uint8_t kHalfOpacity = 128u;

    // Draw a compact red dot plus white cardinal pixels so hotspot location
    // remains visible against both dark and bright cursor art.
    for (int dy = -1; dy <= 1; ++dy)
    {
        for (int dx = -1; dx <= 1; ++dx)
        {
            SetCursorOverlayPixel(rgba, width, height, hotX + dx, hotY + dy, 255u, 0u, 0u, kHalfOpacity);
        }
    }

    SetCursorOverlayPixel(rgba, width, height, hotX - 2, hotY, 255u, 255u, 255u, kHalfOpacity);
    SetCursorOverlayPixel(rgba, width, height, hotX + 2, hotY, 255u, 255u, 255u, kHalfOpacity);
    SetCursorOverlayPixel(rgba, width, height, hotX, hotY - 2, 255u, 255u, 255u, kHalfOpacity);
    SetCursorOverlayPixel(rgba, width, height, hotX, hotY + 2, 255u, 255u, 255u, kHalfOpacity);

    // Exact click pixel marker: purple at 50% opacity.
    SetCursorOverlayPixel(rgba, width, height, hotX, hotY, 160u, 32u, 240u, kHalfOpacity);
}

bool WritePng(const std::filesystem::path &path, const std::vector<uint8_t> &rgba, int width, int height)
{
    return stbi_write_png(path.string().c_str(), width, height, 4, rgba.data(), width * 4) != 0;
}

std::vector<uint8_t> ReadPngRgba(const std::filesystem::path &path, int *outWidth, int *outHeight)
{
    if (outWidth != nullptr)
    {
        *outWidth = 0;
    }
    if (outHeight != nullptr)
    {
        *outHeight = 0;
    }

    const std::vector<uint8_t> encoded = ReadBinaryFile(path);
    if (encoded.empty())
    {
        return {};
    }

    int width = 0;
    int height = 0;
    int channels = 0;
    stbi_uc *decoded = stbi_load_from_memory(
        encoded.data(),
        static_cast<int>(encoded.size()),
        &width,
        &height,
        &channels,
        4);
    if (decoded == nullptr)
    {
        return {};
    }

    const std::size_t byteCount = static_cast<std::size_t>(width * height * static_cast<int>(kRgbaPixelStride));
    std::vector<uint8_t> rgba(decoded, decoded + byteCount);
    stbi_image_free(decoded);

    if (outWidth != nullptr)
    {
        *outWidth = width;
    }
    if (outHeight != nullptr)
    {
        *outHeight = height;
    }
    return rgba;
}

std::vector<uint8_t> BuildPngMismatchDiffRgba(
    const std::vector<uint8_t> &actualRgba,
    const std::vector<uint8_t> &baselineRgba)
{
    if (actualRgba.size() != baselineRgba.size())
    {
        return {};
    }

    std::vector<uint8_t> diff(actualRgba.size(), 0u);
    for (std::size_t i = 0; i < actualRgba.size(); i += kRgbaPixelStride)
    {
        const int dr = std::abs(static_cast<int>(actualRgba[i]) - static_cast<int>(baselineRgba[i]));
        const int dg = std::abs(static_cast<int>(actualRgba[i + 1u]) - static_cast<int>(baselineRgba[i + 1u]));
        const int db = std::abs(static_cast<int>(actualRgba[i + 2u]) - static_cast<int>(baselineRgba[i + 2u]));
        const int da = std::abs(static_cast<int>(actualRgba[i + kRgbaAlphaOffset]) - static_cast<int>(baselineRgba[i + kRgbaAlphaOffset]));

        diff[i] = static_cast<uint8_t>(std::clamp(dr, 0, 255));
        diff[i + 1u] = static_cast<uint8_t>(std::clamp(dg, 0, 255));
        diff[i + 2u] = static_cast<uint8_t>(std::clamp(std::max(db, da), 0, 255));
        diff[i + kRgbaAlphaOffset] = 0xFFu;
    }

    return diff;
}

void WriteRuntimePngMismatchDiagnostics(
    const std::filesystem::path &diagnosticsRoot,
    const std::string &effectName,
    const std::filesystem::path &artifactPath,
    const std::filesystem::path &baselinePath,
    const std::vector<uint8_t> &artifactPngBytes,
    const std::vector<uint8_t> &baselinePngBytes)
{
    const std::filesystem::path effectDir = diagnosticsRoot / effectName;
    std::error_code ec;
    std::filesystem::create_directories(effectDir, ec);

    const std::filesystem::path actualCopyPath = effectDir / "actual.png";
    const std::filesystem::path baselineCopyPath = effectDir / "baseline.png";
    std::filesystem::copy_file(artifactPath, actualCopyPath, std::filesystem::copy_options::overwrite_existing, ec);
    std::filesystem::copy_file(baselinePath, baselineCopyPath, std::filesystem::copy_options::overwrite_existing, ec);

    int actualWidth = 0;
    int actualHeight = 0;
    int baselineWidth = 0;
    int baselineHeight = 0;
    const std::vector<uint8_t> actualRgba = ReadPngRgba(artifactPath, &actualWidth, &actualHeight);
    const std::vector<uint8_t> baselineRgba = ReadPngRgba(baselinePath, &baselineWidth, &baselineHeight);

    std::size_t mismatchedPixels = 0;
    bool wroteDiff = false;
    if (!actualRgba.empty() &&
        !baselineRgba.empty() &&
        actualWidth == baselineWidth &&
        actualHeight == baselineHeight)
    {
        const std::vector<uint8_t> diffRgba = BuildPngMismatchDiffRgba(actualRgba, baselineRgba);
        if (!diffRgba.empty())
        {
            for (std::size_t i = 0; i < diffRgba.size(); i += kRgbaPixelStride)
            {
                if (diffRgba[i] != 0u || diffRgba[i + 1u] != 0u || diffRgba[i + 2u] != 0u)
                {
                    ++mismatchedPixels;
                }
            }

            const std::filesystem::path diffPath = effectDir / "diff.png";
            wroteDiff = WritePng(diffPath, diffRgba, actualWidth, actualHeight);
        }
    }

    const std::filesystem::path reportPath = effectDir / "report.txt";
    std::ofstream report(reportPath, std::ios::out | std::ios::trunc | std::ios::binary);
    if (!report)
    {
        return;
    }

    report << "effect=" << effectName << '\n';
    report << "artifact_png=" << artifactPath.string() << '\n';
    report << "baseline_png=" << baselinePath.string() << '\n';
    report << "artifact_hash=0x" << std::hex << HashFNV1a64(artifactPngBytes) << std::dec << '\n';
    report << "baseline_hash=0x" << std::hex << HashFNV1a64(baselinePngBytes) << std::dec << '\n';
    report << "artifact_size=" << artifactPngBytes.size() << '\n';
    report << "baseline_size=" << baselinePngBytes.size() << '\n';
    report << "artifact_dims=" << actualWidth << "x" << actualHeight << '\n';
    report << "baseline_dims=" << baselineWidth << "x" << baselineHeight << '\n';
    report << "mismatched_pixels=" << mismatchedPixels << '\n';
    report << "wrote_diff=" << (wroteDiff ? 1 : 0) << '\n';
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
    if (!GifBegin(&writer, path.string().c_str(), width, height, static_cast<uint32_t>(AnimationDelayForFrameOrdinal(0u))))
    {
        return false;
    }

    std::size_t frameOrdinal = 0u;
    for (int cycle = 0; cycle < cycleCount; ++cycle)
    {
        for (const std::vector<uint8_t> &frame : frames)
        {
            if (frame.size() != static_cast<std::size_t>(width * height * static_cast<int>(kRgbaPixelStride)))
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

uint8_t ClampByte(int value)
{
    if (value < 0)
    {
        return 0u;
    }
    if (value > 255)
    {
        return 255u;
    }
    return static_cast<uint8_t>(value);
}

uint8_t ReviewNeutralBackgroundChannel(int x, int y)
{
    constexpr int kTileSize = 8;
    const int tileParity = ((x / kTileSize) + (y / kTileSize)) & 1;
    return static_cast<uint8_t>(tileParity == 0 ? 32 : 22);
}

std::vector<uint8_t> BuildReviewFrame(const std::vector<uint8_t> &frame, int width, int height, int exposurePercent)
{
    if (frame.size() != static_cast<std::size_t>(width * height * static_cast<int>(kRgbaPixelStride)))
    {
        return {};
    }

    std::vector<uint8_t> review(frame.size(), 0u);
    for (int y = 0; y < height; ++y)
    {
        for (int x = 0; x < width; ++x)
        {
            const std::size_t index = (static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)) * kRgbaPixelStride;
            const uint8_t alpha = frame[index + kRgbaAlphaOffset];
            const uint8_t neutral = ReviewNeutralBackgroundChannel(x, y);
            if (alpha == 0u)
            {
                review[index] = neutral;
                review[index + 1u] = neutral;
                review[index + 2u] = neutral;
                review[index + kRgbaAlphaOffset] = 0xFFu;
                continue;
            }

            const int red = (static_cast<int>(frame[index]) * exposurePercent) / 100;
            const int green = (static_cast<int>(frame[index + 1u]) * exposurePercent) / 100;
            const int blue = (static_cast<int>(frame[index + 2u]) * exposurePercent) / 100;
            review[index] = ClampByte(red);
            review[index + 1u] = ClampByte(green);
            review[index + 2u] = ClampByte(blue);
            review[index + kRgbaAlphaOffset] = 0xFFu;
        }
    }
    return review;
}

std::vector<std::vector<uint8_t>> BuildReviewFrames(
    const std::vector<std::vector<uint8_t>> &frames,
    int width,
    int height,
    int exposurePercent)
{
    std::vector<std::vector<uint8_t>> reviewFrames;
    reviewFrames.reserve(frames.size());
    for (const std::vector<uint8_t> &frame : frames)
    {
        const std::vector<uint8_t> review = BuildReviewFrame(frame, width, height, exposurePercent);
        if (review.empty())
        {
            return {};
        }
        reviewFrames.push_back(review);
    }
    return reviewFrames;
}

void WriteRuntimeCanvasReport(
    const std::filesystem::path &reportPath,
    const std::vector<RuntimeEffectCanvasReportRow> &rows)
{
    std::ofstream stream(reportPath, std::ios::out | std::ios::trunc | std::ios::binary);
    if (!stream)
    {
        return;
    }

    stream << "effect\tinitial_canvas\tfinal_canvas\texpansion_attempts\tcycle_frames\treplay_cycles\ttotal_frames\tduration_ms\tcropped_size\tpicture_misses\ttouched_edge\n";
    for (const RuntimeEffectCanvasReportRow &row : rows)
    {
        stream
            << row.effectName << '\t'
            << row.initialCanvasWidth << "x" << row.initialCanvasHeight << '\t'
            << row.finalCanvasWidth << "x" << row.finalCanvasHeight << '\t'
            << row.expansionAttempts << '\t'
            << row.cycleFrames << '\t'
            << row.replayCycles << '\t'
            << row.totalFrames << '\t'
            << row.durationMs << '\t'
            << row.croppedWidth << "x" << row.croppedHeight << '\t'
            << row.pictureMisses << '\t'
            << row.touchedCanvasEdge
            << '\n';
    }
}

void WriteRuntimeCanvasExpansionSummary(
    const std::filesystem::path &summaryPath,
    const std::vector<RuntimeEffectCanvasReportRow> &rows)
{
    std::ofstream stream(summaryPath, std::ios::out | std::ios::trunc | std::ios::binary);
    if (!stream)
    {
        return;
    }

    stream << "Runtime effects requiring canvas expansion\n";
    for (const RuntimeEffectCanvasReportRow &row : rows)
    {
        if (row.expansionAttempts <= 0)
        {
            continue;
        }
        stream
            << row.effectName
            << " final_canvas=" << row.finalCanvasWidth << "x" << row.finalCanvasHeight
            << " expansions=" << row.expansionAttempts
            << " cycle_frames=" << row.cycleFrames
            << " duration_ms=" << row.durationMs
            << '\n';
    }
}

int RuntimeFrameCountForEffect(int effectType)
{
    if (effectType == kBrackenRootX)
    {
        return 1;
    }

    if (effectType >= 0 && effectType < kMaxFX && fxFrames[effectType] > 0)
    {
        return std::max(1, fxFrames[effectType] - 1);
    }

    return kContinuousAnimationFrameCount;
}

bool IsGrowthTrackedRuntimeEffect(int effectType)
{
    return effectType == kFireField ||
           effectType == kSmallFire ||
           effectType == kTempleFire ||
           effectType == kSteamFX;
}

int DetermineRuntimeFrameCountForEffect(
    TBitmap bitmap,
    const RuntimeEffectCase &effectCase,
    int canvasWidth,
    int canvasHeight,
    const RuntimeBackgroundConfig &backgroundConfig)
{
    const int minFrames = std::max(1, RuntimeFrameCountForEffect(effectCase.effectType));
    if (!IsGrowthTrackedRuntimeEffect(effectCase.effectType))
    {
        return minFrames;
    }

    const int maxFrames = std::max(minFrames, kMaximumAnimationFrameCount);
    const int settleWindowFrames = std::max(kRuntimeBoundsSettleFrameCount, minFrames);

    ResetLocalEffectSlots();
    SetupRuntimeGeometry(canvasWidth, canvasHeight);
    gr_AddLocalFX(kSourcePosition, static_cast<UInt16>(2000 + effectCase.effectType), static_cast<UInt8>(effectCase.effectType), kDestinationPosition);

    SnapshotBounds unionBounds{canvasWidth, canvasHeight, -1, -1, false};
    int lastGrowthFrame = -1;

    for (int frameIndex = 0; frameIndex < maxFrames; ++frameIndex)
    {
        FillRuntimeBackground(bitmap, backgroundConfig);
        const std::vector<uint8_t> backgroundRgb = CaptureBitmapRgb(bitmap);
        gr_RenderLocalFXForDestination(bitmap, kDestinationPosition);
        const std::vector<uint8_t> frameRgba = CaptureBitmapRgba(bitmap, backgroundRgb);
        if (frameRgba.empty())
        {
            ResetLocalEffectSlots();
            return 0;
        }

        const SnapshotBounds frameBounds = ComputeFrameContentBounds(frameRgba, canvasWidth, canvasHeight);
        if (ExtendUnionBounds(unionBounds, frameBounds))
        {
            lastGrowthFrame = frameIndex;
        }

        const int capturedFrameCount = frameIndex + 1;
        if (capturedFrameCount < minFrames)
        {
            continue;
        }

        const bool settled = (lastGrowthFrame >= 0) && ((capturedFrameCount - 1 - lastGrowthFrame) >= settleWindowFrames);
        if (settled)
        {
            ResetLocalEffectSlots();
            return capturedFrameCount;
        }
    }

    ResetLocalEffectSlots();
    return maxFrames;
}

std::vector<std::vector<uint8_t>> RenderRuntimeEffectFrames(
    TBitmap bitmap,
    const RuntimeEffectCase &effectCase,
    int frameCount,
    int canvasWidth,
    int canvasHeight,
    const RuntimeBackgroundConfig &backgroundConfig)
{
    ResetLocalEffectSlots();
    SetupRuntimeGeometry(canvasWidth, canvasHeight);
    gr_AddLocalFX(kSourcePosition, static_cast<UInt16>(2000 + effectCase.effectType), static_cast<UInt8>(effectCase.effectType), kDestinationPosition);

    std::vector<std::vector<uint8_t>> frames;
    frames.reserve(static_cast<std::size_t>(frameCount));

    for (int frameIndex = 0; frameIndex < frameCount; ++frameIndex)
    {
        FillRuntimeBackground(bitmap, backgroundConfig);
        const std::vector<uint8_t> backgroundRgb = CaptureBitmapRgb(bitmap);
        gr_RenderLocalFXForDestination(bitmap, kDestinationPosition);
        const std::vector<uint8_t> frameRgba = CaptureBitmapRgba(bitmap, backgroundRgb);
        if (frameRgba.empty())
        {
            return {};
        }
        frames.push_back(frameRgba);
    }

    ResetLocalEffectSlots();
    return frames;
}

RuntimeRenderResult RenderRuntimeEffectFramesWithAdaptiveCanvas(
    const RuntimeEffectCase &effectCase,
    const RuntimeBackgroundConfig &backgroundConfig)
{
    RuntimeRenderResult result{};
    int canvasWidth = kDefaultImageWidth;
    int canvasHeight = kDefaultImageHeight;

    for (int attempt = 0; attempt < kMaxCanvasExpansionAttempts; ++attempt)
    {
        TRect canvasRect{};
        tb_SetRect(&canvasRect, 0, 0, canvasWidth, canvasHeight);
        const TBitmap snapshotBitmap = tb_CreateBitmap(&canvasRect, 0, kScreenDepth);
        if (snapshotBitmap < 0)
        {
            return {};
        }

        const int frameCount = DetermineRuntimeFrameCountForEffect(
            snapshotBitmap,
            effectCase,
            canvasWidth,
            canvasHeight,
            backgroundConfig);
        if (frameCount <= 0)
        {
            tb_DisposeBitmap(snapshotBitmap);
            return {};
        }

        const std::vector<std::vector<uint8_t>> frames =
            RenderRuntimeEffectFrames(snapshotBitmap, effectCase, frameCount, canvasWidth, canvasHeight, backgroundConfig);
        tb_DisposeBitmap(snapshotBitmap);
        if (frames.empty())
        {
            return {};
        }

        const SnapshotBounds rawBounds = ComputeRawContentBounds(frames, canvasWidth, canvasHeight);
        SnapshotBounds paddedBounds = rawBounds;
        if (paddedBounds.hasContent)
        {
            paddedBounds.left = std::max(0, paddedBounds.left - kCropPaddingPixels);
            paddedBounds.top = std::max(0, paddedBounds.top - kCropPaddingPixels);
            paddedBounds.right = std::min(canvasWidth - 1, paddedBounds.right + kCropPaddingPixels);
            paddedBounds.bottom = std::min(canvasHeight - 1, paddedBounds.bottom + kCropPaddingPixels);
        }
        const bool touchedEdge = BoundsTouchCanvasEdge(paddedBounds, canvasWidth, canvasHeight);

        result.frames = frames;
        result.canvasWidth = canvasWidth;
        result.canvasHeight = canvasHeight;
        result.cycleFrameCount = frameCount;
        result.expansionAttempts = attempt;
        result.touchedCanvasEdge = touchedEdge;

        if (!touchedEdge)
        {
            break;
        }

        const int nextWidth = std::min(kMaxImageWidth, canvasWidth * 2);
        const int nextHeight = std::min(kMaxImageHeight, canvasHeight * 2);
        if (nextWidth == canvasWidth && nextHeight == canvasHeight)
        {
            break;
        }
        canvasWidth = nextWidth;
        canvasHeight = nextHeight;
    }

    return result;
}

} // namespace

extern "C" size_t fxsnap_GetRuntimeCursorSnapshotCaseCount(void)
{
    return kRuntimeCursorSnapshotCases.size();
}

extern "C" Boolean fxsnap_GetRuntimeCursorSnapshotCase(size_t index, FxRuntimeCursorSnapshotCase *outCase)
{
    if (outCase == nullptr || index >= kRuntimeCursorSnapshotCases.size())
    {
        return false;
    }

    outCase->cursorID = kRuntimeCursorSnapshotCases[index].cursorID;
    outCase->name = kRuntimeCursorSnapshotCases[index].name;
    return true;
}

extern "C" TBoolean fxsnap_ShouldRunClientRuntimeSnapshotMode(void)
{
    return IsRuntimeSnapshotRequested() ? true : false;
}

extern "C" int fxsnap_RunClientRuntimeSnapshotMode(void)
{
#if defined(_SERVERONLY)
    printf("Runtime FX snapshot mode is only available for the client build.\n");
    return 2;
#else
    try
    {
    const bool updateBaselines = IsBaselineUpdateRequested();
    RuntimeProfileConfig runtimeProfile;
    const std::filesystem::path runtimeProfilePath = GetRuntimeProfilePath();
    if (runtimeProfilePath.empty())
    {
        printf("[FXSNAP] missing runtime profile path (use --fx-profile or OBERIN_FX_RUNTIME_PROFILE)\n");
        return 7;
    }
    if (!runtimeProfilePath.empty())
    {
        runtimeProfile = LoadRuntimeProfile(runtimeProfilePath);
        if (!runtimeProfile.valid)
        {
            return 7;
        }
    }

    std::vector<RuntimeEffectCase> effectCases =
        runtimeProfile.effectCases.empty() ? GetDefaultRuntimeEffectCases() : runtimeProfile.effectCases;
    std::vector<std::filesystem::path> requiredAssets =
        runtimeProfile.requiredAssetPaths.empty() ? GetDefaultRuntimeRequiredAssets() : runtimeProfile.requiredAssetPaths;

    bool requirePictureAssets = GetFlagEnvOrDefault("OBERIN_FX_RUNTIME_REQUIRE_PICTURES", true);
    if (runtimeProfile.requirePictureAssetsOverride != -1)
    {
        requirePictureAssets = runtimeProfile.requirePictureAssetsOverride == 1;
    }
    if (gRuntimeConfigOverrides.requirePictureAssets != -1)
    {
        requirePictureAssets = gRuntimeConfigOverrides.requirePictureAssets == 1;
    }
    const bool exportReviewArtifacts = ShouldExportReviewArtifacts();
    const int reviewExposurePercent = ResolveReviewExposurePercent();
    const RuntimeBackgroundConfig backgroundConfig = ResolveRuntimeBackgroundConfig();

    printf("[FXSNAP] starting runtime snapshot mode (update=%d)\n", updateBaselines ? 1 : 0);
    if (runtimeProfile.loaded)
    {
        printf("[FXSNAP] profile=%s effects=%zu required_assets=%zu\n",
               runtimeProfilePath.string().c_str(),
               effectCases.size(),
               requiredAssets.size());
        if (!runtimeProfile.fixtureManifestPath.empty())
        {
            printf("[FXSNAP] fixture_manifest=%s entries=%zu\n",
                   runtimeProfile.fixtureManifestPath.string().c_str(),
                   runtimeProfile.fixtureManifestEntries.size());
        }
    }
    const std::filesystem::path artifactRoot = GetArtifactRootPath();
    if (artifactRoot.empty())
    {
        printf("[FXSNAP] missing artifact root (use --fx-artifact-root or OBERIN_EFFECTS_ARTIFACT_DIR)\n");
        return 7;
    }
    const std::filesystem::path baselineRoot = GetRuntimeBaselinePath();
    if (baselineRoot.empty())
    {
        printf("[FXSNAP] missing baseline root (use --fx-baseline-root or OBERIN_EFFECTS_BASELINE_DIR)\n");
        return 7;
    }
    const std::filesystem::path artifactDir = artifactRoot / "effects_runtime";
    const std::filesystem::path baselineDir = baselineRoot;
    const std::filesystem::path animationArtifactDir = artifactDir / "animations";
    const std::filesystem::path diagnosticsArtifactDir = artifactDir / "diagnostics";
    const std::filesystem::path reviewArtifactDir = artifactDir / "review";
    const std::filesystem::path reviewAnimationArtifactDir = reviewArtifactDir / "animations";
    const std::filesystem::path animationBaselineDir = baselineDir / "animations";
    const std::filesystem::path baselinePngSummaryPath = baselineDir / "runtime_effect_hashes.txt";
    const std::filesystem::path baselineAnimationSummaryPath = animationBaselineDir / "runtime_effect_animation_hashes.txt";

    printf("[FXSNAP] artifactDir=%s\n", artifactDir.string().c_str());
    printf("[FXSNAP] baselineDir=%s\n", baselineDir.string().c_str());
    fflush(stdout);

    std::filesystem::create_directories(artifactDir);
    std::filesystem::create_directories(animationArtifactDir);
    if (exportReviewArtifacts)
    {
        std::filesystem::create_directories(reviewArtifactDir);
        std::filesystem::create_directories(reviewAnimationArtifactDir);
    }
    if (updateBaselines)
    {
        std::filesystem::create_directories(baselineDir);
        std::filesystem::create_directories(animationBaselineDir);
    }
    printf("[FXSNAP] directories ready\n");
    fflush(stdout);

    const std::unordered_map<std::string, std::string> baselineAnimationSummary =
        updateBaselines ? std::unordered_map<std::string, std::string>{}
                        : ReadAnimationBaselineSummary(baselineAnimationSummaryPath);

    if (!InitializeRuntimePommeCore(requiredAssets, runtimeProfile.fixtureManifestEntries))
    {
        return 3;
    }
    printf("[FXSNAP] strict_picture_assets=%d\n", requirePictureAssets ? 1 : 0);
    printf(
        "[FXSNAP] background_preset=%s opaque_background=%d (rgb16=%u,%u,%u)\n",
        backgroundConfig.presetName,
        backgroundConfig.opaqueOutput ? 1 : 0,
        backgroundConfig.red16,
        backgroundConfig.green16,
        backgroundConfig.blue16);
    printf(
        "[FXSNAP] frame_delay_pattern=%d,%d,%dcs (~33.3ms avg), game_floor=%dticks@%dHz, review_export=%d review_exposure=%d%%\n",
        kAnimationDelayFastCentiSeconds,
        kAnimationDelayFastCentiSeconds,
        kAnimationDelaySlowCentiSeconds,
        kGameMinRenderTicksPerFrame,
        kGameTickRateHz,
        exportReviewArtifacts ? 1 : 0,
        reviewExposurePercent);
    fflush(stdout);

    oberin_SetDeterministicRandomSeed(0xC0FFEE11u);
    printf("[FXSNAP] deterministic seed set\n");
    fflush(stdout);

    ConfigureRuntimeFXContext();
    fx_Initialize();
    gr_InitializeLocalFXState();
    SetupRuntimeGeometry(kDefaultImageWidth, kDefaultImageHeight);
    printf("[FXSNAP] fx/graphics init done\n");
    fflush(stdout);

    if (!tb_InitializeBitmapHarness())
    {
        printf("Failed to initialize runtime bitmap harness.\n");
        oberin_ClearDeterministicRandomSeed();
        fxrt_ClearRuntimeContext();
        return 3;
    }

    std::ostringstream pngSummary;
    pngSummary << "Runtime effect PNG hashes\n";

    std::ostringstream animationSummary;
    animationSummary << "Runtime effect animation sequence hashes\n";
    std::vector<RuntimeEffectCanvasReportRow> canvasReportRows;
    canvasReportRows.reserve(effectCases.size());

    bool allOk = true;
    printf("[FXSNAP] beginning effect loop (%zu effects)\n", effectCases.size());
    fflush(stdout);
    for (const RuntimeEffectCase &effectCase : effectCases)
    {
        printf("[FXSNAP] effect=%s type=%d\n", effectCase.name, effectCase.effectType);
        fflush(stdout);
        ResetGetPictureCachedMissCount();
        const RuntimeRenderResult renderResult = RenderRuntimeEffectFramesWithAdaptiveCanvas(effectCase, backgroundConfig);
        const std::vector<std::vector<uint8_t>> &rawFrames = renderResult.frames;
        const int pictureMisses = GetGetPictureCachedMissCount();

        if (requirePictureAssets && pictureMisses > 0)
        {
            printf("Runtime FX resource miss for %s: GetPictureCached misses=%d\n", effectCase.name, pictureMisses);
            allOk = false;
            break;
        }

        if (renderResult.canvasWidth <= 0 || renderResult.canvasHeight <= 0)
        {
            printf("Runtime FX render failed before frame capture for %s\n", effectCase.name);
            allOk = false;
            break;
        }

        if (renderResult.touchedCanvasEdge)
        {
            printf(
                "Runtime FX still touches canvas edge after expansion for %s (canvas=%dx%d)\n",
                effectCase.name,
                renderResult.canvasWidth,
                renderResult.canvasHeight);
            allOk = false;
            break;
        }

        if (!FramesContainVisibleContent(rawFrames))
        {
            printf("Runtime FX produced no visible pixels for %s\n", effectCase.name);
            allOk = false;
            break;
        }

        int outputWidth = 0;
        int outputHeight = 0;
        std::vector<std::vector<uint8_t>> frames =
            CropFramesToContent(rawFrames, renderResult.canvasWidth, renderResult.canvasHeight, &outputWidth, &outputHeight);
        const int replayCycles = (frames.size() > 1u) ? kAnimationLoopCycles : 1;

        if (frames.empty())
        {
            printf("Runtime FX frame generation failed for %s\n", effectCase.name);
            allOk = false;
            break;
        }

        if (backgroundConfig.opaqueOutput)
        {
            ApplyOpaqueBackgroundToFrames(
                &frames,
                backgroundConfig.red8,
                backgroundConfig.green8,
                backgroundConfig.blue8);
        }

        const std::filesystem::path pngArtifactPath = artifactDir / (std::string(effectCase.name) + "_f00.png");
        if (!WritePng(pngArtifactPath, frames.front(), outputWidth, outputHeight))
        {
            printf("Failed writing runtime PNG artifact %s\n", pngArtifactPath.string().c_str());
            allOk = false;
            break;
        }

        const std::filesystem::path pngBaselinePath = baselineDir / (std::string(effectCase.name) + "_f00.png");
        if (updateBaselines)
        {
            WritePng(pngBaselinePath, frames.front(), outputWidth, outputHeight);
        }

        const std::filesystem::path gifArtifactPath = animationArtifactDir / (std::string(effectCase.name) + ".gif");
        if (!WriteAnimatedGif(gifArtifactPath, frames, outputWidth, outputHeight, replayCycles))
        {
            printf("Failed writing runtime GIF artifact %s\n", gifArtifactPath.string().c_str());
            allOk = false;
            break;
        }

        const std::filesystem::path gifBaselinePath = animationBaselineDir / (std::string(effectCase.name) + ".gif");
        if (updateBaselines)
        {
            WriteAnimatedGif(gifBaselinePath, frames, outputWidth, outputHeight, replayCycles);
        }

        if (exportReviewArtifacts)
        {
            const std::vector<std::vector<uint8_t>> reviewFrames =
                BuildReviewFrames(frames, outputWidth, outputHeight, reviewExposurePercent);
            if (reviewFrames.empty())
            {
                printf("Runtime review frame generation failed for %s\n", effectCase.name);
                allOk = false;
                break;
            }

            const std::filesystem::path reviewPngPath = reviewArtifactDir / (std::string(effectCase.name) + "_f00.png");
            if (!WritePng(reviewPngPath, reviewFrames.front(), outputWidth, outputHeight))
            {
                printf("Failed writing runtime review PNG artifact %s\n", reviewPngPath.string().c_str());
                allOk = false;
                break;
            }

            const std::filesystem::path reviewGifPath = reviewAnimationArtifactDir / (std::string(effectCase.name) + ".gif");
            if (!WriteAnimatedGif(reviewGifPath, reviewFrames, outputWidth, outputHeight, replayCycles))
            {
                printf("Failed writing runtime review GIF artifact %s\n", reviewGifPath.string().c_str());
                allOk = false;
                break;
            }
        }

        if (!updateBaselines && (!std::filesystem::exists(pngBaselinePath) || !std::filesystem::exists(gifBaselinePath)))
        {
            printf("Missing runtime baseline for %s (set OBERIN_UPDATE_EFFECT_BASELINES=1 to create)\n", effectCase.name);
            allOk = false;
            break;
        }

        const std::vector<uint8_t> pngArtifactBytes = ReadBinaryFile(pngArtifactPath);
        const std::vector<uint8_t> pngBaselineBytes = ReadBinaryFile(pngBaselinePath);

        if (pngArtifactBytes.empty() || pngBaselineBytes.empty())
        {
            printf("Runtime PNG baseline/artifact read failed for %s\n", effectCase.name);
            allOk = false;
            break;
        }

        const uint64_t pngHash = HashFNV1a64(pngArtifactBytes);
        pngSummary << effectCase.name << "_f00: 0x" << std::hex << pngHash << std::dec << '\n';

        std::vector<uint64_t> frameHashes;
        frameHashes.reserve(frames.size());
        std::set<uint64_t> uniqueFrameHashes;
        for (const std::vector<uint8_t> &frame : frames)
        {
            const uint64_t frameHash = HashFNV1a64(frame);
            frameHashes.push_back(frameHash);
            uniqueFrameHashes.insert(frameHash);
        }

        const bool noMotion = frames.size() > 1u && uniqueFrameHashes.size() <= 1u;
        if (noMotion)
        {
            printf("[FXSNAP] no-motion animation sequence for %s (frames=%zu)\n", effectCase.name, frames.size());
        }

        uint64_t sequenceHash = 14695981039346656037ull;
        for (int cycle = 0; cycle < replayCycles; ++cycle)
        {
            for (const uint64_t frameHash : frameHashes)
            {
                for (int byteIndex = 0; byteIndex < 8; ++byteIndex)
                {
                    const uint8_t byte = static_cast<uint8_t>((frameHash >> (byteIndex * 8)) & 0xFFull);
                    sequenceHash ^= byte;
                    sequenceHash *= 1099511628211ull;
                }
            }
        }
        const int totalFrames = static_cast<int>(frames.size()) * replayCycles;
        const std::string animationSummaryValue = BuildAnimationSummaryValue(
            totalFrames,
            static_cast<int>(uniqueFrameHashes.size()),
            noMotion,
            sequenceHash);
        animationSummary
            << effectCase.name
            << ": " << animationSummaryValue << '\n';

        RuntimeEffectCanvasReportRow reportRow{};
        reportRow.effectName = effectCase.name;
        reportRow.initialCanvasWidth = kDefaultImageWidth;
        reportRow.initialCanvasHeight = kDefaultImageHeight;
        reportRow.finalCanvasWidth = renderResult.canvasWidth;
        reportRow.finalCanvasHeight = renderResult.canvasHeight;
        reportRow.expansionAttempts = renderResult.expansionAttempts;
        reportRow.cycleFrames = renderResult.cycleFrameCount;
        reportRow.replayCycles = replayCycles;
        reportRow.totalFrames = totalFrames;
        reportRow.durationMs = AnimationDurationMillis(totalFrames);
        reportRow.croppedWidth = outputWidth;
        reportRow.croppedHeight = outputHeight;
        reportRow.pictureMisses = pictureMisses;
        reportRow.touchedCanvasEdge = renderResult.touchedCanvasEdge ? 1 : 0;
        canvasReportRows.push_back(reportRow);

        if (pngArtifactBytes != pngBaselineBytes)
        {
            WriteRuntimePngMismatchDiagnostics(
                diagnosticsArtifactDir,
                effectCase.name,
                pngArtifactPath,
                pngBaselinePath,
                pngArtifactBytes,
                pngBaselineBytes);
            printf("Runtime PNG baseline mismatch: %s\n", effectCase.name);
            printf("Artifact: %s\n", pngArtifactPath.string().c_str());
            printf("Baseline: %s\n", pngBaselinePath.string().c_str());
            printf("Diagnostics: %s\n", (diagnosticsArtifactDir / effectCase.name).string().c_str());
            allOk = false;
            break;
        }

        if (!updateBaselines)
        {
            const auto baselineEntry = baselineAnimationSummary.find(effectCase.name);
            if (baselineEntry == baselineAnimationSummary.cend())
            {
                printf("Runtime animation baseline summary missing entry for %s\n", effectCase.name);
                allOk = false;
                break;
            }

            if (baselineEntry->second != animationSummaryValue)
            {
                printf("Runtime animation sequence mismatch: %s\n", effectCase.name);
                printf("Expected: %s\n", baselineEntry->second.c_str());
                printf("Actual:   %s\n", animationSummaryValue.c_str());
                allOk = false;
                break;
            }
        }
    }

    oberin_ClearDeterministicRandomSeed();
    fxrt_ClearRuntimeContext();

    // These files are compared byte-for-byte with LF baselines on all hosts.
    const std::filesystem::path pngSummaryPath = artifactDir / "runtime_effect_hashes.txt";
    const std::filesystem::path animationSummaryPath = animationArtifactDir / "runtime_effect_animation_hashes.txt";
    {
        std::ofstream pngSummaryFile(pngSummaryPath, std::ios::out | std::ios::trunc | std::ios::binary);
        pngSummaryFile << pngSummary.str();
    }
    {
        std::ofstream animationSummaryFile(animationSummaryPath, std::ios::out | std::ios::trunc | std::ios::binary);
        animationSummaryFile << animationSummary.str();
    }
    const std::filesystem::path canvasReportPath = artifactDir / "runtime_effect_canvas_report.tsv";
    const std::filesystem::path expansionSummaryPath = artifactDir / "runtime_effect_canvas_expansions.txt";
    const std::filesystem::path baselineCanvasReportPath = baselineDir / "runtime_effect_canvas_report.tsv";
    const std::filesystem::path baselineExpansionSummaryPath = baselineDir / "runtime_effect_canvas_expansions.txt";
    WriteRuntimeCanvasReport(canvasReportPath, canvasReportRows);
    WriteRuntimeCanvasExpansionSummary(expansionSummaryPath, canvasReportRows);

    if (updateBaselines)
    {
        {
            std::ofstream baselinePngSummaryFile(baselinePngSummaryPath, std::ios::out | std::ios::trunc | std::ios::binary);
            baselinePngSummaryFile << pngSummary.str();
        }
        {
            std::ofstream baselineAnimationSummaryFile(baselineAnimationSummaryPath, std::ios::out | std::ios::trunc | std::ios::binary);
            baselineAnimationSummaryFile << animationSummary.str();
        }
        WriteRuntimeCanvasReport(baselineCanvasReportPath, canvasReportRows);
        WriteRuntimeCanvasExpansionSummary(baselineExpansionSummaryPath, canvasReportRows);
    }

    printf("Runtime FX artifact root: %s\n", artifactDir.string().c_str());
    printf("Runtime FX baseline root: %s\n", baselineDir.string().c_str());
    printf("Runtime FX canvas report: %s\n", canvasReportPath.string().c_str());
    if (exportReviewArtifacts)
    {
        printf("Runtime FX review artifact root: %s\n", reviewArtifactDir.string().c_str());
    }
    printf("[FXSNAP] completed runtime snapshot mode (ok=%d)\n", allOk ? 1 : 0);

    return allOk ? 0 : 4;
    }
    catch (const std::exception &error)
    {
        fxrt_ClearRuntimeContext();
        printf("[FXSNAP] exception: %s\n", error.what());
        return 5;
    }
    catch (...)
    {
        fxrt_ClearRuntimeContext();
        printf("[FXSNAP] unknown exception\n");
        return 6;
    }
#endif
}

extern "C" int fxsnap_RunClientRuntimeSnapshotModeWithConfig(const FxSnapshotRuntimeConfig *config)
{
    ApplyRuntimeConfigOverrides(config);
    const int status = fxsnap_RunClientRuntimeSnapshotMode();
    ApplyRuntimeConfigOverrides(nullptr);
    return status;
}

extern "C" int fxsnap_RunCursorSnapshotModeWithConfig(const FxSnapshotRuntimeConfig *config)
{
#if defined(_SERVERONLY)
    (void)config;
    printf("Runtime cursor snapshot mode is only available for the client build.\n");
    return 2;
#else
    ApplyRuntimeConfigOverrides(config);
    const int status = [&]() -> int
    {
        try
        {
            const bool updateBaselines = IsBaselineUpdateRequested();

            RuntimeProfileConfig runtimeProfile;
            const std::filesystem::path runtimeProfilePath = GetRuntimeProfilePath();
            if (runtimeProfilePath.empty())
            {
                printf("[CURSOR-SNAP] missing runtime profile path (use --fx-profile or OBERIN_FX_RUNTIME_PROFILE)\n");
                return 7;
            }

            runtimeProfile = LoadRuntimeProfile(runtimeProfilePath);
            if (!runtimeProfile.valid)
            {
                return 7;
            }

            std::vector<std::filesystem::path> requiredAssets =
                runtimeProfile.requiredAssetPaths.empty() ? GetDefaultRuntimeRequiredAssets() : runtimeProfile.requiredAssetPaths;

            const std::filesystem::path artifactRoot = GetArtifactRootPath();
            if (artifactRoot.empty())
            {
                printf("[CURSOR-SNAP] missing artifact root (use --fx-artifact-root or OBERIN_EFFECTS_ARTIFACT_DIR)\n");
                return 7;
            }

            const std::filesystem::path baselineRoot = GetRuntimeBaselinePath();
            if (baselineRoot.empty())
            {
                printf("[CURSOR-SNAP] missing baseline root (use --fx-baseline-root or OBERIN_EFFECTS_BASELINE_DIR)\n");
                return 7;
            }

            const std::filesystem::path artifactDir = artifactRoot / "cursor_runtime";
            const std::filesystem::path artifactHotspotDir = artifactRoot / "cursor_runtime_hotspots";
            const std::filesystem::path baselineDir = baselineRoot;
            const std::filesystem::path repoVisibleHotspotDir = baselineDir / "hotspots";
            const std::filesystem::path baselineSummaryPath = baselineDir / "runtime_cursor_hashes.txt";
            const std::filesystem::path artifactSummaryPath = artifactDir / "runtime_cursor_hashes.txt";
            const std::filesystem::path artifactHotspotSummaryPath = artifactHotspotDir / "runtime_cursor_hotspot_markers.txt";
            const std::filesystem::path repoVisibleHotspotSummaryPath = repoVisibleHotspotDir / "runtime_cursor_hotspot_markers.txt";

            std::filesystem::create_directories(artifactDir);
            std::filesystem::create_directories(artifactHotspotDir);
            std::filesystem::create_directories(repoVisibleHotspotDir);
            if (updateBaselines)
            {
                std::filesystem::create_directories(baselineDir);
            }

            if (!InitializeRuntimePommeCore(requiredAssets, runtimeProfile.fixtureManifestEntries))
            {
                return 3;
            }

            if (!ValidateRuntimeCursorSnapshotCoverage())
            {
                return 3;
            }

            printf("[CURSOR-SNAP] starting cursor snapshot mode (update=%d)\n", updateBaselines ? 1 : 0);
            printf("[CURSOR-SNAP] artifactDir=%s\n", artifactDir.string().c_str());
            printf("[CURSOR-SNAP] baselineDir=%s\n", baselineDir.string().c_str());

            bool allOk = true;
            std::ostringstream summary;
            std::ostringstream hotspotSummary;
            summary << "Runtime cursor PNG hashes\n";
            hotspotSummary << "Runtime cursor hotspot overlays\n";

            for (const RuntimeCursorSnapshotCase &cursorCase : kRuntimeCursorSnapshotCases)
            {
                OberinCursorImage cursorImage{};
                const Boolean loaded = oberin_LoadCCursorImage(cursorCase.cursorID, &cursorImage);
                if (!loaded || cursorImage.rgba == nullptr || cursorImage.width <= 0 || cursorImage.height <= 0)
                {
                    if (loaded)
                    {
                        oberin_FreeCursorImage(&cursorImage);
                    }

                    printf("[CURSOR-SNAP] failed to decode cursor resource %d (%s)\n",
                           cursorCase.cursorID,
                           cursorCase.name);
                    allOk = false;
                    break;
                }

                const size_t byteCount = (size_t)cursorImage.width * (size_t)cursorImage.height * 4u;
                if (byteCount == 0)
                {
                    oberin_FreeCursorImage(&cursorImage);
                    printf("[CURSOR-SNAP] invalid decoded byte count for %s\n", cursorCase.name);
                    allOk = false;
                    break;
                }

                std::vector<uint8_t> rgba(
                    cursorImage.rgba,
                    cursorImage.rgba + byteCount);
                const std::filesystem::path artifactPath = artifactDir / (std::string(cursorCase.name) + ".png");
                if (!WritePng(artifactPath, rgba, cursorImage.width, cursorImage.height))
                {
                    oberin_FreeCursorImage(&cursorImage);
                    printf("[CURSOR-SNAP] failed writing artifact %s\n", artifactPath.string().c_str());
                    allOk = false;
                    break;
                }

                std::vector<uint8_t> hotspotOverlayRgba = rgba;
                DrawCursorHotspotMarker(&hotspotOverlayRgba, cursorImage.width, cursorImage.height, cursorImage.hotX, cursorImage.hotY);
                const std::filesystem::path hotspotArtifactPath = artifactHotspotDir / (std::string(cursorCase.name) + "_hotspot.png");
                if (!WritePng(hotspotArtifactPath, hotspotOverlayRgba, cursorImage.width, cursorImage.height))
                {
                    oberin_FreeCursorImage(&cursorImage);
                    printf("[CURSOR-SNAP] failed writing hotspot artifact %s\n", hotspotArtifactPath.string().c_str());
                    allOk = false;
                    break;
                }
                const std::filesystem::path repoVisibleHotspotPath = repoVisibleHotspotDir / (std::string(cursorCase.name) + "_hotspot.png");
                if (!WritePng(repoVisibleHotspotPath, hotspotOverlayRgba, cursorImage.width, cursorImage.height))
                {
                    printf("[CURSOR-SNAP] warning: failed writing repo-visible hotspot %s\n", repoVisibleHotspotPath.string().c_str());
                }

                const std::filesystem::path baselinePath = baselineDir / (std::string(cursorCase.name) + ".png");
                if (updateBaselines && !WritePng(baselinePath, rgba, cursorImage.width, cursorImage.height))
                {
                    oberin_FreeCursorImage(&cursorImage);
                    printf("[CURSOR-SNAP] failed writing baseline %s\n", baselinePath.string().c_str());
                    allOk = false;
                    break;
                }

                if (!updateBaselines && !std::filesystem::exists(baselinePath))
                {
                    oberin_FreeCursorImage(&cursorImage);
                    printf("[CURSOR-SNAP] missing baseline %s (set OBERIN_UPDATE_EFFECT_BASELINES=1 to create)\n",
                           baselinePath.string().c_str());
                    allOk = false;
                    break;
                }

                const std::vector<uint8_t> artifactBytes = ReadBinaryFile(artifactPath);
                const std::vector<uint8_t> baselineBytes = ReadBinaryFile(baselinePath);
                if (artifactBytes.empty() || baselineBytes.empty())
                {
                    oberin_FreeCursorImage(&cursorImage);
                    printf("[CURSOR-SNAP] failed reading artifact/baseline bytes for %s\n", cursorCase.name);
                    allOk = false;
                    break;
                }

                const uint64_t artifactHash = HashFNV1a64(artifactBytes);
                summary
                    << cursorCase.name
                    << ": 0x" << std::hex << artifactHash << std::dec
                    << " dims=" << cursorImage.width << "x" << cursorImage.height
                    << " hotspot=" << cursorImage.hotX << "," << cursorImage.hotY
                    << " mono_fallback=" << cursorImage.usedMonochromeFallback
                    << '\n';

                hotspotSummary
                    << cursorCase.name
                    << ": hotspot=" << cursorImage.hotX << "," << cursorImage.hotY
                    << " overlay=" << hotspotArtifactPath.filename().string()
                    << '\n';

                if (artifactBytes != baselineBytes)
                {
                    oberin_FreeCursorImage(&cursorImage);
                    printf("[CURSOR-SNAP] baseline mismatch: %s\n", cursorCase.name);
                    printf("[CURSOR-SNAP] artifact=%s\n", artifactPath.string().c_str());
                    printf("[CURSOR-SNAP] baseline=%s\n", baselinePath.string().c_str());
                    allOk = false;
                    break;
                }

                oberin_FreeCursorImage(&cursorImage);
            }

            {
                std::ofstream artifactSummary(artifactSummaryPath, std::ios::out | std::ios::trunc | std::ios::binary);
                artifactSummary << summary.str();
            }
            {
                std::ofstream artifactHotspotSummary(artifactHotspotSummaryPath, std::ios::out | std::ios::trunc | std::ios::binary);
                artifactHotspotSummary << hotspotSummary.str();
            }
            {
                std::ofstream repoVisibleHotspotSummary(repoVisibleHotspotSummaryPath, std::ios::out | std::ios::trunc | std::ios::binary);
                if (repoVisibleHotspotSummary)
                {
                    repoVisibleHotspotSummary << hotspotSummary.str();
                }
                else
                {
                    printf("[CURSOR-SNAP] warning: failed writing repo-visible hotspot summary %s\n",
                           repoVisibleHotspotSummaryPath.string().c_str());
                }
            }

            if (updateBaselines)
            {
                std::ofstream baselineSummary(baselineSummaryPath, std::ios::out | std::ios::trunc | std::ios::binary);
                baselineSummary << summary.str();
            }

            if (!std::filesystem::exists(baselineSummaryPath))
            {
                printf("[CURSOR-SNAP] missing baseline summary %s\n", baselineSummaryPath.string().c_str());
                return 4;
            }

            const std::vector<uint8_t> artifactSummaryBytes = ReadBinaryFile(artifactSummaryPath);
            const std::vector<uint8_t> baselineSummaryBytes = ReadBinaryFile(baselineSummaryPath);
            if (artifactSummaryBytes.empty() || baselineSummaryBytes.empty())
            {
                printf("[CURSOR-SNAP] failed reading cursor hash summaries\n");
                return 4;
            }

            if (artifactSummaryBytes != baselineSummaryBytes)
            {
                printf("[CURSOR-SNAP] cursor hash summary mismatch\n");
                printf("[CURSOR-SNAP] artifact=%s\n", artifactSummaryPath.string().c_str());
                printf("[CURSOR-SNAP] baseline=%s\n", baselineSummaryPath.string().c_str());
                return 4;
            }

            printf("[CURSOR-SNAP] hotspot overlays=%s\n", artifactHotspotDir.string().c_str());
            printf("[CURSOR-SNAP] repo hotspot overlays=%s\n", repoVisibleHotspotDir.string().c_str());
            printf("[CURSOR-SNAP] completed cursor snapshot mode (ok=%d)\n", allOk ? 1 : 0);
            return allOk ? 0 : 4;
        }
        catch (const std::exception &error)
        {
            printf("[CURSOR-SNAP] exception: %s\n", error.what());
            return 5;
        }
        catch (...)
        {
            printf("[CURSOR-SNAP] unknown exception\n");
            return 6;
        }
    }();

    ApplyRuntimeConfigOverrides(nullptr);
    return status;
#endif
}
