#include "CreatureSnapshotRuntime.h"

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

#include <SDL3/SDL.h>
#if defined(outline)
#pragma push_macro("outline")
#undef outline
#define OBERIN_CRSNAP_RESTORE_OUTLINE_MACRO 1
#endif
#include <SDL3_ttf/SDL_ttf.h>
#if defined(OBERIN_CRSNAP_RESTORE_OUTLINE_MACRO)
#pragma pop_macro("outline")
#undef OBERIN_CRSNAP_RESTORE_OUTLINE_MACRO
#endif

#include "PommeFiles.h"
#include "PommeGraphics.h"
#include "PommeInit.h"
#include "CreatureRenderPlanner.h"
#include "CreatureRuntimeHarnessSupport.h"
#include "Graphics.h"
#include "MissingFunctionality.h"
#include "Toolbox.h"

#ifdef end
#undef end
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

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#endif
#include "../lib/stb_image.h"
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

namespace
{
struct RuntimeFixtureManifestEntry
{
    std::filesystem::path relativePath;
    uint64_t expectedHash = 0;
};

struct RuntimeCreatureCase
{
    std::string name;
    UInt16 creatureType = 0;
    int screenIndex = 90;
    UInt8 creatureDirection = 4;
    UInt8 creatureFacing = 0;
    int xOffset = 0;
    int yOffset = 0;
    std::string displayName;
    int drawName = 1;
    int drawHealthBars = 1;
    UInt8 creatureHealth = 18;
    int localTarget = 90;
    int standingOnContainer = 1;
    UInt8 localClass = 2;
    UInt8 localMagicPoints = 10;
    UInt8 localIntelligence = 20;
    UInt8 localStamina = 0;
    UInt8 localDexterity = 1;
    CreatureRenderTerrainType terrain = kCreatureRenderTerrainDefault;
    int animationFrame2 = 0;
    int isPet = 0;
    int questChar = 0;
    int gmChar = 0;
    int stealthChar = 0;
    int creatureAttacking = 0;
    int colorOwnName = 0;
    int festering = 0;
    int poisoned = 0;
    int regenerating = 0;
    int humanNameRules = 0;
};

struct RuntimeProfileConfig
{
    bool loaded = false;
    bool valid = true;
    int requirePictureAssetsOverride = -1;
    int canvasWidth = 384;
    int canvasHeight = 224;
    std::vector<std::filesystem::path> requiredAssetPaths;
    std::filesystem::path fixtureManifestPath;
    std::vector<RuntimeFixtureManifestEntry> fixtureManifestEntries;
    std::filesystem::path caseManifestPath;
    std::vector<RuntimeCreatureCase> cases;
};

struct RuntimeConfigOverrides
{
    std::filesystem::path runtimeDataRoot;
    std::filesystem::path baselineRoot;
    std::filesystem::path artifactRoot;
    std::filesystem::path profilePath;
    int updateBaselines = -1;
    int requirePictureAssets = -1;
};

constexpr int kDefaultCanvasWidth = 384;
constexpr int kDefaultCanvasHeight = 224;
constexpr int kMinimumCanvasWidth = 64;
constexpr int kMinimumCanvasHeight = 64;
constexpr int kMaximumCanvasWidth = 2048;
constexpr int kMaximumCanvasHeight = 2048;
constexpr uint8_t kBackgroundRed8 = 125u;
constexpr uint8_t kBackgroundGreen8 = 112u;
constexpr uint8_t kBackgroundBlue8 = 97u;
constexpr unsigned int kBackgroundRed16 = 32125u;
constexpr unsigned int kBackgroundGreen16 = 28784u;
constexpr unsigned int kBackgroundBlue16 = 24929u;
constexpr std::size_t kRgbaPixelStride = 4u;
constexpr std::size_t kRgbaAlphaOffset = 3u;

short gRuntimeGeneralResRef = -1;
short gRuntimeClientResRef = -1;
bool gRuntimePommeInitialized = false;
bool gRuntimeTtfInitialized = false;
RuntimeConfigOverrides gRuntimeConfigOverrides{};

struct ForegroundBounds
{
    int left = 0;
    int top = 0;
    int right = -1;
    int bottom = -1;
};

std::string TrimString(const std::string &input)
{
    std::size_t start = 0;
    while (start < input.size() && std::isspace(static_cast<unsigned char>(input[start])) != 0)
    {
        ++start;
    }

    std::size_t end = input.size();
    while (end > start && std::isspace(static_cast<unsigned char>(input[end - 1])) != 0)
    {
        --end;
    }

    return input.substr(start, end - start);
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

bool ParseBoolean(const std::string &input, bool *outValue)
{
    if (outValue == nullptr)
    {
        return false;
    }

    const std::string lower = [&input]() {
        std::string transformed = input;
        std::transform(transformed.begin(), transformed.end(), transformed.begin(), [](unsigned char c) {
            return static_cast<char>(std::tolower(c));
        });
        return transformed;
    }();

    if (lower == "1" || lower == "true" || lower == "yes")
    {
        *outValue = true;
        return true;
    }

    if (lower == "0" || lower == "false" || lower == "no")
    {
        *outValue = false;
        return true;
    }

    return false;
}

bool GetFlagEnv(const char *name)
{
    const char *value = std::getenv(name);
    if (value == nullptr || value[0] == '\0')
    {
        return false;
    }

    bool parsed = false;
    if (ParseBoolean(value, &parsed))
    {
        return parsed;
    }
    return false;
}

bool FileExists(const std::filesystem::path &path)
{
    std::error_code ec;
    return std::filesystem::exists(path, ec);
}

bool DirectoryExists(const std::filesystem::path &path)
{
    std::error_code ec;
    return std::filesystem::is_directory(path, ec);
}

uint64_t ComputeFnv1a64(const std::vector<uint8_t> &bytes)
{
    constexpr uint64_t kFnvOffset = 14695981039346656037ULL;
    constexpr uint64_t kFnvPrime = 1099511628211ULL;

    uint64_t hash = kFnvOffset;
    for (uint8_t byte : bytes)
    {
        hash ^= static_cast<uint64_t>(byte);
        hash *= kFnvPrime;
    }
    return hash;
}

std::vector<uint8_t> ReadBinaryFile(const std::filesystem::path &path)
{
    std::ifstream stream(path, std::ios::binary);
    if (!stream)
    {
        return {};
    }

    stream.seekg(0, std::ios::end);
    const std::streamoff size = stream.tellg();
    if (size < 0)
    {
        return {};
    }

    stream.seekg(0, std::ios::beg);
    std::vector<uint8_t> data(static_cast<std::size_t>(size));
    if (!data.empty() && !stream.read(reinterpret_cast<char *>(data.data()), size))
    {
        return {};
    }

    return data;
}

std::vector<std::string> SplitByTab(const std::string &line)
{
    std::vector<std::string> fields;
    std::size_t cursor = 0;

    while (cursor <= line.size())
    {
        const std::size_t separator = line.find('\t', cursor);
        if (separator == std::string::npos)
        {
            fields.push_back(line.substr(cursor));
            break;
        }

        fields.push_back(line.substr(cursor, separator - cursor));
        cursor = separator + 1;
    }

    return fields;
}

std::string NormalizeRelativeKey(const std::filesystem::path &path)
{
    return path.lexically_normal().generic_string();
}

bool LoadFixtureManifest(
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
        printf("[CRSNAP] failed to open fixture manifest: %s\n", manifestPath.string().c_str());
        return false;
    }

    std::set<std::string> seenPaths;
    std::string line;
    int lineNumber = 0;
    while (std::getline(stream, line))
    {
        ++lineNumber;
        const std::string trimmed = TrimString(line);
        if (trimmed.empty() || trimmed[0] == '#')
        {
            continue;
        }

        const std::size_t separator = trimmed.find('\t');
        if (separator == std::string::npos)
        {
            printf("[CRSNAP] invalid fixture manifest line %d (expected path<TAB>hash): %s\n", lineNumber, trimmed.c_str());
            return false;
        }

        const std::string rawPath = TrimString(trimmed.substr(0, separator));
        const std::string rawHash = TrimString(trimmed.substr(separator + 1));
        if (rawPath.empty() || rawHash.empty())
        {
            printf("[CRSNAP] invalid fixture manifest line %d (empty path/hash)\n", lineNumber);
            return false;
        }

        uint64_t expectedHash = 0;
        if (!TryParseUint64String(rawHash, &expectedHash))
        {
            printf("[CRSNAP] invalid fixture manifest hash at line %d: %s\n", lineNumber, rawHash.c_str());
            return false;
        }

        const std::filesystem::path relativePath = std::filesystem::path(rawPath);
        const std::string normalizedKey = NormalizeRelativeKey(relativePath);
        if (!seenPaths.insert(normalizedKey).second)
        {
            printf("[CRSNAP] duplicate fixture manifest path at line %d: %s\n", lineNumber, rawPath.c_str());
            return false;
        }

        RuntimeFixtureManifestEntry entry;
        entry.relativePath = relativePath;
        entry.expectedHash = expectedHash;
        outEntries->push_back(entry);
    }

    if (outEntries->empty())
    {
        printf("[CRSNAP] fixture manifest has no entries: %s\n", manifestPath.string().c_str());
        return false;
    }

    return true;
}

CreatureRenderTerrainType ParseTerrainOrDefault(const std::string &rawTerrain)
{
    std::string terrain = rawTerrain;
    std::transform(terrain.begin(), terrain.end(), terrain.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });

    if (terrain == "snow")
    {
        return kCreatureRenderTerrainSnow;
    }

    if (terrain == "sand")
    {
        return kCreatureRenderTerrainSand;
    }

    return kCreatureRenderTerrainDefault;
}

bool ParseRuntimeCase(const std::vector<std::string> &fields, RuntimeCreatureCase *outCase)
{
    // Field order:
    // 0 name
    // 1 creature_type
    // 2 screen_index
    // 3 creature_direction
    // 4 creature_facing
    // 5 x_offset
    // 6 y_offset
    // 7 display_name
    // 8 draw_name
    // 9 draw_health_bars
    // 10 creature_health
    // 11 local_target
    // 12 standing_on_container
    // 13 local_class
    // 14 local_magic_points
    // 15 local_intelligence
    // 16 local_stamina
    // 17 local_dexterity
    // 18 terrain (default|snow|sand)
    // 19 animation_frame2
    // 20 is_pet
    // 21 quest_char
    // 22 gm_char
    // 23 stealth_char
    // 24 creature_attacking
    // 25 color_own_name
    // 26 festering
    // 27 poisoned
    // 28 regenerating
    // 29 human_name_rules
    constexpr std::size_t kExpectedFieldCount = 30u;

    if (outCase == nullptr || fields.size() != kExpectedFieldCount)
    {
        return false;
    }

    RuntimeCreatureCase parsed;
    parsed.name = TrimString(fields[0]);
    parsed.displayName = fields[7];
    parsed.terrain = ParseTerrainOrDefault(TrimString(fields[18]));

    if (parsed.name.empty())
    {
        return false;
    }

    int value = 0;

    if (!TryParseIntString(TrimString(fields[1]), &value) || value <= 0 || value > std::numeric_limits<UInt16>::max())
    {
        return false;
    }
    parsed.creatureType = static_cast<UInt16>(value);

    if (!TryParseIntString(TrimString(fields[2]), &value))
    {
        return false;
    }
    parsed.screenIndex = value;

    if (!TryParseIntString(TrimString(fields[3]), &value) || value < 0 || value > std::numeric_limits<UInt8>::max())
    {
        return false;
    }
    parsed.creatureDirection = static_cast<UInt8>(value);

    if (!TryParseIntString(TrimString(fields[4]), &value) || value < 0 || value > std::numeric_limits<UInt8>::max())
    {
        return false;
    }
    parsed.creatureFacing = static_cast<UInt8>(value);

    if (!TryParseIntString(TrimString(fields[5]), &parsed.xOffset) ||
        !TryParseIntString(TrimString(fields[6]), &parsed.yOffset))
    {
        return false;
    }

    if (!TryParseIntString(TrimString(fields[8]), &parsed.drawName) ||
        !TryParseIntString(TrimString(fields[9]), &parsed.drawHealthBars))
    {
        return false;
    }

    if (!TryParseIntString(TrimString(fields[10]), &value) || value < 0 || value > std::numeric_limits<UInt8>::max())
    {
        return false;
    }
    parsed.creatureHealth = static_cast<UInt8>(value);

    if (!TryParseIntString(TrimString(fields[11]), &parsed.localTarget) ||
        !TryParseIntString(TrimString(fields[12]), &parsed.standingOnContainer))
    {
        return false;
    }

    if (!TryParseIntString(TrimString(fields[13]), &value) || value < 0 || value > std::numeric_limits<UInt8>::max())
    {
        return false;
    }
    parsed.localClass = static_cast<UInt8>(value);

    if (!TryParseIntString(TrimString(fields[14]), &value) || value < 0 || value > std::numeric_limits<UInt8>::max())
    {
        return false;
    }
    parsed.localMagicPoints = static_cast<UInt8>(value);

    if (!TryParseIntString(TrimString(fields[15]), &value) || value < 0 || value > std::numeric_limits<UInt8>::max())
    {
        return false;
    }
    parsed.localIntelligence = static_cast<UInt8>(value);

    if (!TryParseIntString(TrimString(fields[16]), &value) || value < 0 || value > std::numeric_limits<UInt8>::max())
    {
        return false;
    }
    parsed.localStamina = static_cast<UInt8>(value);

    if (!TryParseIntString(TrimString(fields[17]), &value) || value < 0 || value > std::numeric_limits<UInt8>::max())
    {
        return false;
    }
    parsed.localDexterity = static_cast<UInt8>(value);

    if (!TryParseIntString(TrimString(fields[19]), &parsed.animationFrame2) ||
        !TryParseIntString(TrimString(fields[20]), &parsed.isPet) ||
        !TryParseIntString(TrimString(fields[21]), &parsed.questChar) ||
        !TryParseIntString(TrimString(fields[22]), &parsed.gmChar) ||
        !TryParseIntString(TrimString(fields[23]), &parsed.stealthChar) ||
        !TryParseIntString(TrimString(fields[24]), &parsed.creatureAttacking) ||
        !TryParseIntString(TrimString(fields[25]), &parsed.colorOwnName) ||
        !TryParseIntString(TrimString(fields[26]), &parsed.festering) ||
        !TryParseIntString(TrimString(fields[27]), &parsed.poisoned) ||
        !TryParseIntString(TrimString(fields[28]), &parsed.regenerating) ||
        !TryParseIntString(TrimString(fields[29]), &parsed.humanNameRules))
    {
        return false;
    }

    *outCase = parsed;
    return true;
}

bool LoadCreatureCaseManifest(const std::filesystem::path &manifestPath, std::vector<RuntimeCreatureCase> *outCases)
{
    if (outCases == nullptr)
    {
        return false;
    }

    outCases->clear();
    std::ifstream stream(manifestPath, std::ios::in);
    if (!stream)
    {
        printf("[CRSNAP] failed to open case manifest: %s\n", manifestPath.string().c_str());
        return false;
    }

    std::set<std::string> seenCaseNames;
    std::string line;
    int lineNumber = 0;
    while (std::getline(stream, line))
    {
        ++lineNumber;
        if (!line.empty() && line.back() == '\r')
        {
            line.pop_back();
        }

        const std::string trimmed = TrimString(line);
        if (trimmed.empty() || trimmed[0] == '#')
        {
            continue;
        }

        const std::vector<std::string> fields = SplitByTab(line);
        RuntimeCreatureCase parsed;
        if (!ParseRuntimeCase(fields, &parsed))
        {
            printf("[CRSNAP] invalid case manifest line %d\n", lineNumber);
            return false;
        }

        if (!seenCaseNames.insert(parsed.name).second)
        {
            printf("[CRSNAP] duplicate case name in manifest line %d: %s\n", lineNumber, parsed.name.c_str());
            return false;
        }

        outCases->push_back(parsed);
    }

    if (outCases->empty())
    {
        printf("[CRSNAP] case manifest has no cases: %s\n", manifestPath.string().c_str());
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
        printf("[CRSNAP] failed to open runtime profile: %s\n", profilePath.string().c_str());
        profile.valid = false;
        return profile;
    }

    std::string line;
    int lineNumber = 0;
    while (std::getline(stream, line))
    {
        ++lineNumber;
        const std::string trimmed = TrimString(line);
        if (trimmed.empty() || trimmed[0] == '#')
        {
            continue;
        }

        const std::size_t separator = trimmed.find('=');
        if (separator == std::string::npos)
        {
            printf("[CRSNAP] invalid profile line %d (expected key=value): %s\n", lineNumber, trimmed.c_str());
            profile.valid = false;
            continue;
        }

        const std::string key = TrimString(trimmed.substr(0, separator));
        const std::string value = TrimString(trimmed.substr(separator + 1));
        if (key.empty())
        {
            printf("[CRSNAP] invalid profile line %d (empty key): %s\n", lineNumber, trimmed.c_str());
            profile.valid = false;
            continue;
        }

        if (key == "require_picture_assets")
        {
            bool parsedValue = false;
            if (!ParseBoolean(value, &parsedValue))
            {
                printf("[CRSNAP] invalid require_picture_assets value at line %d: %s\n", lineNumber, value.c_str());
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
                printf("[CRSNAP] invalid asset value at line %d\n", lineNumber);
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
                printf("[CRSNAP] invalid asset_manifest value at line %d\n", lineNumber);
                profile.valid = false;
                continue;
            }
            profile.fixtureManifestPath = std::filesystem::path(value);
            continue;
        }

        if (key == "case_manifest")
        {
            if (value.empty())
            {
                printf("[CRSNAP] invalid case_manifest value at line %d\n", lineNumber);
                profile.valid = false;
                continue;
            }
            profile.caseManifestPath = std::filesystem::path(value);
            continue;
        }

        if (key == "canvas_width")
        {
            int width = 0;
            if (!TryParseIntString(value, &width))
            {
                printf("[CRSNAP] invalid canvas_width at line %d\n", lineNumber);
                profile.valid = false;
                continue;
            }
            profile.canvasWidth = width;
            continue;
        }

        if (key == "canvas_height")
        {
            int height = 0;
            if (!TryParseIntString(value, &height))
            {
                printf("[CRSNAP] invalid canvas_height at line %d\n", lineNumber);
                profile.valid = false;
                continue;
            }
            profile.canvasHeight = height;
            continue;
        }

        printf("[CRSNAP] ignoring unknown profile key '%s' at line %d\n", key.c_str(), lineNumber);
    }

    if (profile.canvasWidth < kMinimumCanvasWidth || profile.canvasWidth > kMaximumCanvasWidth)
    {
        printf("[CRSNAP] canvas_width out of range: %d\n", profile.canvasWidth);
        profile.valid = false;
    }

    if (profile.canvasHeight < kMinimumCanvasHeight || profile.canvasHeight > kMaximumCanvasHeight)
    {
        printf("[CRSNAP] canvas_height out of range: %d\n", profile.canvasHeight);
        profile.valid = false;
    }

    if (!profile.fixtureManifestPath.empty())
    {
        const std::filesystem::path manifestPath = profile.fixtureManifestPath.is_absolute()
                                                       ? profile.fixtureManifestPath
                                                       : (profilePath.parent_path() / profile.fixtureManifestPath);
        if (!LoadFixtureManifest(manifestPath, &profile.fixtureManifestEntries))
        {
            profile.valid = false;
        }
        else
        {
            profile.fixtureManifestPath = manifestPath;
        }
    }

    if (!profile.caseManifestPath.empty())
    {
        const std::filesystem::path manifestPath = profile.caseManifestPath.is_absolute()
                                                       ? profile.caseManifestPath
                                                       : (profilePath.parent_path() / profile.caseManifestPath);
        if (!LoadCreatureCaseManifest(manifestPath, &profile.cases))
        {
            profile.valid = false;
        }
        else
        {
            profile.caseManifestPath = manifestPath;
        }
    }

    return profile;
}

std::vector<std::filesystem::path> DefaultRequiredAssets()
{
    return {
        std::filesystem::path("Oberin Graphics") / "General.pxt",
        std::filesystem::path("Oberin Graphics") / "General.pxt.rsrc",
        std::filesystem::path("..") / "rsrc" / "OberinClient.rsrc",
        std::filesystem::path("..") / "rsrc" / "OberinClient.rsrc.rsrc",
    };
}

bool HasAssetRootLayout(const std::filesystem::path &root)
{
    return DirectoryExists(root / "Oberin Graphics") &&
           FileExists(root / "Oberin Graphics" / "General.pxt");
}

std::filesystem::path ResolveEffectiveRuntimeDataRoot(const std::filesystem::path &runtimeRoot)
{
    if (runtimeRoot.empty())
    {
        return runtimeRoot;
    }

    if (HasAssetRootLayout(runtimeRoot))
    {
        return runtimeRoot;
    }

    const std::filesystem::path nestedAssetsRoot = runtimeRoot / "assets";
    if (HasAssetRootLayout(nestedAssetsRoot))
    {
        return nestedAssetsRoot;
    }

    return runtimeRoot;
}

static std::filesystem::path ResolveFixturePath(const std::filesystem::path &root,
                                                const std::filesystem::path &relative)
{
#ifdef OBERIN_SYSTEM_GENEVA_PATH
    // Check the bytes being rendered even when the font is absent from the export.
    if (relative == "fonts/Geneva.ttf")
        return OBERIN_SYSTEM_GENEVA_PATH;
#endif
    return root / relative;
}

bool ValidateRequiredAssets(
    const std::filesystem::path &runtimeRoot,
    const std::vector<std::filesystem::path> &requiredAssets)
{
    bool allPresent = true;
    for (const std::filesystem::path &relativeAsset : requiredAssets)
    {
        const std::filesystem::path absoluteAsset = ResolveFixturePath(runtimeRoot, relativeAsset);
        if (!FileExists(absoluteAsset))
        {
            printf("[CRSNAP] missing required asset: %s\n", absoluteAsset.string().c_str());
            allPresent = false;
        }
    }
    return allPresent;
}

bool ValidateFixtureManifest(
    const std::filesystem::path &runtimeRoot,
    const std::vector<std::filesystem::path> &requiredAssets,
    const std::vector<RuntimeFixtureManifestEntry> &manifestEntries)
{
    if (manifestEntries.empty())
    {
        return true;
    }

    std::unordered_map<std::string, uint64_t> manifestHashes;
    manifestHashes.reserve(manifestEntries.size());
    for (const RuntimeFixtureManifestEntry &entry : manifestEntries)
    {
        manifestHashes[NormalizeRelativeKey(entry.relativePath)] = entry.expectedHash;
    }

    bool allValid = true;

    for (const std::filesystem::path &requiredAsset : requiredAssets)
    {
        const std::string key = NormalizeRelativeKey(requiredAsset);
        if (manifestHashes.find(key) == manifestHashes.cend())
        {
            printf("[CRSNAP] fixture manifest missing required asset entry: %s\n", key.c_str());
            allValid = false;
        }
    }

    for (const RuntimeFixtureManifestEntry &entry : manifestEntries)
    {
        const std::filesystem::path absolutePath = ResolveFixturePath(runtimeRoot, entry.relativePath);
        if (!FileExists(absolutePath))
        {
            printf("[CRSNAP] fixture manifest asset missing: %s\n", absolutePath.string().c_str());
            allValid = false;
            continue;
        }

        std::error_code sizeError;
        const auto declaredSize = std::filesystem::file_size(absolutePath, sizeError);
        if (sizeError)
        {
            printf("[CRSNAP] fixture manifest asset unreadable: %s (%s)\n",
                   absolutePath.string().c_str(),
                   sizeError.message().c_str());
            allValid = false;
            continue;
        }

        const std::vector<uint8_t> bytes = ReadBinaryFile(absolutePath);
        if (bytes.size() != static_cast<std::size_t>(declaredSize))
        {
            printf("[CRSNAP] fixture manifest asset unreadable: %s\n", absolutePath.string().c_str());
            allValid = false;
            continue;
        }

        const uint64_t actualHash = ComputeFnv1a64(bytes);
        if (actualHash != entry.expectedHash)
        {
            printf("[CRSNAP] fixture hash mismatch: %s expected=0x%llx actual=0x%llx\n",
                   absolutePath.string().c_str(),
                   static_cast<unsigned long long>(entry.expectedHash),
                   static_cast<unsigned long long>(actualHash));
            allValid = false;
        }
    }

    return allValid;
}

void ApplyRuntimeConfigOverrides(const CreatureSnapshotRuntimeConfig *config)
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

    if (config->updateBaselines >= -1 && config->updateBaselines <= 1)
    {
        gRuntimeConfigOverrides.updateBaselines = config->updateBaselines;
    }

    if (config->requirePictureAssets >= -1 && config->requirePictureAssets <= 1)
    {
        gRuntimeConfigOverrides.requirePictureAssets = config->requirePictureAssets;
    }
}

std::filesystem::path GetRuntimeDataRootPath()
{
    if (!gRuntimeConfigOverrides.runtimeDataRoot.empty())
    {
        return gRuntimeConfigOverrides.runtimeDataRoot;
    }

    if (const char *override = std::getenv("OBERIN_CREATURE_RUNTIME_DATA_ROOT"))
    {
        if (override[0] != '\0')
        {
            return std::filesystem::path(override);
        }
    }

#ifdef OBERIN_SOURCE_DIR
    return std::filesystem::path(OBERIN_SOURCE_DIR);
#else
    return std::filesystem::current_path();
#endif
}

std::string GetArchitecturePlatformTag()
{
#if defined(_WIN32)
#if defined(_M_X64) || defined(__x86_64__)
    return "x86_64-windows";
#elif defined(_M_ARM64) || defined(__aarch64__)
    return "arm64-windows";
#else
    return "unknown-windows";
#endif
#elif defined(__APPLE__)
#if defined(__aarch64__)
    return "arm64-macos";
#elif defined(__x86_64__)
    return "x86_64-macos";
#else
    return "unknown-macos";
#endif
#elif defined(__linux__)
#if defined(__x86_64__)
    return "x86_64-linux";
#elif defined(__aarch64__)
    return "arm64-linux";
#else
    return "unknown-linux";
#endif
#else
    return "unknown-platform";
#endif
}

std::filesystem::path GetBaselineRootPath()
{
    std::filesystem::path baselineRoot;
    if (!gRuntimeConfigOverrides.baselineRoot.empty())
    {
        baselineRoot = gRuntimeConfigOverrides.baselineRoot;
    }
    else if (const char *baselineEnv = std::getenv("OBERIN_CREATURES_BASELINE_DIR"))
    {
        if (baselineEnv[0] != '\0')
        {
            baselineRoot = std::filesystem::path(baselineEnv);
        }
    }

    if (baselineRoot.empty())
    {
#ifdef OBERIN_SOURCE_DIR
        baselineRoot = std::filesystem::path(OBERIN_SOURCE_DIR) / "tests" / "oberin" / "snapshots" / "creatures" / "runtime";
#else
        baselineRoot = std::filesystem::current_path() / "tests" / "oberin" / "snapshots" / "creatures" / "runtime";
#endif
    }

    // Explicit historical-reference selection does not change the actual
    // platform tag used by rendered artifacts.
    if (const char* baselineArch = std::getenv("OBERIN_CREATURES_BASELINE_ARCH"))
    {
        if (baselineArch[0] != '\0')
        {
            return baselineRoot / baselineArch;
        }
    }

    return baselineRoot / GetArchitecturePlatformTag();
}

std::filesystem::path GetArtifactRootPath()
{
    std::filesystem::path artifactRoot;
    if (!gRuntimeConfigOverrides.artifactRoot.empty())
    {
        artifactRoot = gRuntimeConfigOverrides.artifactRoot;
    }
    else if (const char *artifactEnv = std::getenv("OBERIN_CREATURES_ARTIFACT_DIR"))
    {
        if (artifactEnv[0] != '\0')
        {
            artifactRoot = std::filesystem::path(artifactEnv);
        }
    }

    if (artifactRoot.empty())
    {
#ifdef OBERIN_SOURCE_DIR
        artifactRoot = std::filesystem::path(OBERIN_SOURCE_DIR) / "oberin_creature_artifacts";
#else
        artifactRoot = std::filesystem::current_path() / "oberin_creature_artifacts";
#endif
    }

    return artifactRoot / GetArchitecturePlatformTag();
}

std::filesystem::path GetRuntimeProfilePath()
{
    if (!gRuntimeConfigOverrides.profilePath.empty())
    {
        return gRuntimeConfigOverrides.profilePath;
    }

    if (const char *profileEnv = std::getenv("OBERIN_CREATURE_RUNTIME_PROFILE"))
    {
        if (profileEnv[0] != '\0')
        {
            return std::filesystem::path(profileEnv);
        }
    }

#ifdef OBERIN_SOURCE_DIR
    return std::filesystem::path(OBERIN_SOURCE_DIR) / "tests" / "oberin" / "snapshots" / "creatures" / "runtime" / "creature_runtime_profile_v1.txt";
#else
    return std::filesystem::current_path() / "tests" / "oberin" / "snapshots" / "creatures" / "runtime" / "creature_runtime_profile_v1.txt";
#endif
}

bool ShouldUpdateBaselines()
{
    if (gRuntimeConfigOverrides.updateBaselines == 0)
    {
        return false;
    }
    if (gRuntimeConfigOverrides.updateBaselines == 1)
    {
        return true;
    }

    return GetFlagEnv("OBERIN_UPDATE_CREATURE_BASELINES") || GetFlagEnv("OBERIN_UPDATE_EFFECT_BASELINES");
}

bool ShouldRequirePictureAssets(const RuntimeProfileConfig &profile)
{
    if (gRuntimeConfigOverrides.requirePictureAssets == 0)
    {
        return false;
    }
    if (gRuntimeConfigOverrides.requirePictureAssets == 1)
    {
        return true;
    }

    if (profile.requirePictureAssetsOverride != -1)
    {
        return profile.requirePictureAssetsOverride == 1;
    }

    if (const char *requireEnv = std::getenv("OBERIN_CREATURE_RUNTIME_REQUIRE_PICTURES"))
    {
        bool parsed = false;
        if (ParseBoolean(requireEnv, &parsed))
        {
            return parsed;
        }
    }

    return true;
}

bool OpenResourceForkFromCandidates(
    const std::vector<std::string> &candidates,
    short *outRefNum,
    bool setAsCurrent)
{
    if (outRefNum == nullptr)
    {
        return false;
    }

    for (const std::string &candidate : candidates)
    {
        FSSpec spec{};
        if (FSMakeFSSpec(0, 0, candidate.c_str(), &spec) != noErr)
        {
            continue;
        }

        const short refNum = FSpOpenResFile(&spec, fsRdPerm);
        if (refNum == -1)
        {
            continue;
        }

        *outRefNum = refNum;
        if (setAsCurrent)
        {
            UseResFile(refNum);
        }
        return true;
    }

    return false;
}

void InitializeDefaultHealthbarSettings(void)
{
    healthbarColourSettings.healthTippingPoint = 5;

    healthbarColourSettings.defaultHealthColour.red = 0;
    healthbarColourSettings.defaultHealthColour.green = 65535;
    healthbarColourSettings.defaultHealthColour.blue = 0;

    healthbarColourSettings.defaultDangerousHealthColour.red = 65535;
    healthbarColourSettings.defaultDangerousHealthColour.green = 0;
    healthbarColourSettings.defaultDangerousHealthColour.blue = 0;

    healthbarColourSettings.defaultFesteringHealthColour.red = 65535;
    healthbarColourSettings.defaultFesteringHealthColour.green = 0;
    healthbarColourSettings.defaultFesteringHealthColour.blue = 0;

    healthbarColourSettings.defaultPoisonedHealthColour.red = 65535;
    healthbarColourSettings.defaultPoisonedHealthColour.green = 0;
    healthbarColourSettings.defaultPoisonedHealthColour.blue = 65535;

    healthbarColourSettings.defaultRegeneratingHealthColour.red = 65535;
    healthbarColourSettings.defaultRegeneratingHealthColour.green = 39578;
    healthbarColourSettings.defaultRegeneratingHealthColour.blue = 0;

    healthbarColourSettings.defaultFesteringAndPoisonedHealthColour.red = 32125;
    healthbarColourSettings.defaultFesteringAndPoisonedHealthColour.green = 0;
    healthbarColourSettings.defaultFesteringAndPoisonedHealthColour.blue = 12850;

    healthbarColourSettings.defaultStaminaColour.red = 65278;
    healthbarColourSettings.defaultStaminaColour.green = 64507;
    healthbarColourSettings.defaultStaminaColour.blue = 14392;

    healthbarColourSettings.defaultMagicPointsColour.red = 8481;
    healthbarColourSettings.defaultMagicPointsColour.green = 13621;
    healthbarColourSettings.defaultMagicPointsColour.blue = 64507;

    healthbarColourSettings.sandHealthColour = healthbarColourSettings.defaultHealthColour;
    healthbarColourSettings.sandDangerousHealthColour = healthbarColourSettings.defaultDangerousHealthColour;
    healthbarColourSettings.sandFesteringHealthColour = healthbarColourSettings.defaultFesteringHealthColour;
    healthbarColourSettings.sandPoisonedHealthColour = healthbarColourSettings.defaultPoisonedHealthColour;
    healthbarColourSettings.sandRegeneratingHealthColour = healthbarColourSettings.defaultRegeneratingHealthColour;
    healthbarColourSettings.sandFesteringAndPoisonedHealthColour = healthbarColourSettings.defaultFesteringAndPoisonedHealthColour;
    healthbarColourSettings.sandStaminaColour = healthbarColourSettings.defaultStaminaColour;
    healthbarColourSettings.sandMagicPointsColour = healthbarColourSettings.defaultMagicPointsColour;

    healthbarColourSettings.snowHealthColour = healthbarColourSettings.defaultHealthColour;
    healthbarColourSettings.snowDangerousHealthColour = healthbarColourSettings.defaultDangerousHealthColour;
    healthbarColourSettings.snowFesteringHealthColour = healthbarColourSettings.defaultFesteringHealthColour;
    healthbarColourSettings.snowPoisonedHealthColour = healthbarColourSettings.defaultPoisonedHealthColour;
    healthbarColourSettings.snowRegeneratingHealthColour = healthbarColourSettings.defaultRegeneratingHealthColour;
    healthbarColourSettings.snowFesteringAndPoisonedHealthColour = healthbarColourSettings.defaultFesteringAndPoisonedHealthColour;
    healthbarColourSettings.snowStaminaColour = healthbarColourSettings.defaultStaminaColour;
    healthbarColourSettings.snowMagicPointsColour = healthbarColourSettings.defaultMagicPointsColour;
}

bool InitializeRuntimeGraphics(const std::filesystem::path &runtimeRoot)
{
    std::error_code ec;
    std::filesystem::current_path(runtimeRoot, ec);
    if (ec)
    {
        printf("[CRSNAP] failed to set runtime cwd to %s (%s)\n", runtimeRoot.string().c_str(), ec.message().c_str());
        return false;
    }

    if (!gRuntimeTtfInitialized)
    {
        if (!TTF_WasInit())
        {
            if (!TTF_Init())
            {
                printf("[CRSNAP] TTF_Init failed: %s\n", SDL_GetError());
                return false;
            }
        }
        gRuntimeTtfInitialized = true;
    }

    if (!gRuntimePommeInitialized)
    {
        if (!Pomme::Files::IsRefNumLegal(0))
        {
            Pomme::Files::Init();
            Pomme::Graphics::Init();
        }
        gRuntimePommeInitialized = true;
    }

    std::vector<std::string> generalCandidates = {
        "Oberin Graphics:General.pxt",
        "Oberin Graphics/General.pxt",
        "assets/Oberin Graphics/General.pxt",
        "assets:Oberin Graphics:General.pxt",
    };
    if (!OpenResourceForkFromCandidates(generalCandidates, &gRuntimeGeneralResRef, true))
    {
        printf("[CRSNAP] failed to open General.pxt resource fork from runtime root %s\n", runtimeRoot.string().c_str());
        return false;
    }

    std::vector<std::string> clientCandidates = {
        "../rsrc/OberinClient.rsrc",
        "rsrc/OberinClient.rsrc",
        "rsrc:OberinClient.rsrc",
        "OberinClient.rsrc",
    };
    if (!OpenResourceForkFromCandidates(clientCandidates, &gRuntimeClientResRef, false))
    {
        printf("[CRSNAP] failed to open OberinClient.rsrc resource fork from runtime root %s\n", runtimeRoot.string().c_str());
        return false;
    }

    if (!tb_InitializeBitmapHarness())
    {
        printf("[CRSNAP] tb_InitializeBitmapHarness failed\n");
        return false;
    }

    crh_InitializeCreatureRuntimeHarnessState();
    gr_InitializeRectangles();
    gr_InitializeLocalFXState();
    InitializeDefaultHealthbarSettings();
    gr_CreateBitmaps();
    return true;
}

void FillBackground(TBitmap bitmap)
{
    TRect rect{};
    tb_GetBitmapRect(bitmap, &rect);
    const int width = rect.right - rect.left;
    const int height = rect.bottom - rect.top;

    for (int y = 0; y < height; ++y)
    {
        for (int x = 0; x < width; ++x)
        {
            tb_SetPixelRGB(bitmap, x, y, kBackgroundRed16, kBackgroundGreen16, kBackgroundBlue16);
        }
    }
}

std::vector<uint8_t> CaptureBitmapRgbaOpaque(TBitmap bitmap)
{
    TRect rect{};
    tb_GetBitmapRect(bitmap, &rect);
    const int width = rect.right - rect.left;
    const int height = rect.bottom - rect.top;

    std::vector<uint8_t> rgba(static_cast<std::size_t>(width * height * static_cast<int>(kRgbaPixelStride)), 0);
    for (int y = 0; y < height; ++y)
    {
        for (int x = 0; x < width; ++x)
        {
            unsigned int red = 0;
            unsigned int green = 0;
            unsigned int blue = 0;
            tb_GetPixelRGB(bitmap, x, y, &red, &green, &blue);

            const std::size_t index = (static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)) * kRgbaPixelStride;
            rgba[index + 0u] = static_cast<uint8_t>(red >> 8);
            rgba[index + 1u] = static_cast<uint8_t>(green >> 8);
            rgba[index + 2u] = static_cast<uint8_t>(blue >> 8);
            rgba[index + kRgbaAlphaOffset] = 0xFFu;
        }
    }

    return rgba;
}

bool HasVisibleForeground(const std::vector<uint8_t> &rgba)
{
    for (std::size_t offset = 0; offset + 3u < rgba.size(); offset += kRgbaPixelStride)
    {
        if (rgba[offset + 0u] != kBackgroundRed8 ||
            rgba[offset + 1u] != kBackgroundGreen8 ||
            rgba[offset + 2u] != kBackgroundBlue8)
        {
            return true;
        }
    }

    return false;
}

bool IsBackgroundPixel(const std::vector<uint8_t> &rgba, std::size_t offset)
{
    return rgba[offset + 0u] == kBackgroundRed8 &&
           rgba[offset + 1u] == kBackgroundGreen8 &&
           rgba[offset + 2u] == kBackgroundBlue8;
}

bool ComputeForegroundBounds(
    const std::vector<uint8_t> &rgba,
    int width,
    int height,
    ForegroundBounds *outBounds)
{
    if (outBounds == nullptr || width <= 0 || height <= 0)
    {
        return false;
    }

    const std::size_t expectedBytes = static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * kRgbaPixelStride;
    if (rgba.size() != expectedBytes)
    {
        return false;
    }

    ForegroundBounds bounds;
    bounds.left = width;
    bounds.top = height;
    bounds.right = -1;
    bounds.bottom = -1;

    for (int y = 0; y < height; ++y)
    {
        for (int x = 0; x < width; ++x)
        {
            const std::size_t offset = (static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)) * kRgbaPixelStride;
            if (IsBackgroundPixel(rgba, offset))
            {
                continue;
            }

            if (x < bounds.left)
            {
                bounds.left = x;
            }
            if (x > bounds.right)
            {
                bounds.right = x;
            }
            if (y < bounds.top)
            {
                bounds.top = y;
            }
            if (y > bounds.bottom)
            {
                bounds.bottom = y;
            }
        }
    }

    if (bounds.right < bounds.left || bounds.bottom < bounds.top)
    {
        return false;
    }

    *outBounds = bounds;
    return true;
}

std::vector<uint8_t> CropRgbaToBounds(
    const std::vector<uint8_t> &rgba,
    int width,
    int height,
    const ForegroundBounds &bounds,
    int *outCroppedWidth,
    int *outCroppedHeight)
{
    if (outCroppedWidth != nullptr)
    {
        *outCroppedWidth = 0;
    }
    if (outCroppedHeight != nullptr)
    {
        *outCroppedHeight = 0;
    }

    if (width <= 0 || height <= 0 ||
        bounds.left < 0 || bounds.top < 0 ||
        bounds.right >= width || bounds.bottom >= height ||
        bounds.right < bounds.left || bounds.bottom < bounds.top)
    {
        return {};
    }

    const int croppedWidth = bounds.right - bounds.left + 1;
    const int croppedHeight = bounds.bottom - bounds.top + 1;
    if (croppedWidth <= 0 || croppedHeight <= 0)
    {
        return {};
    }

    std::vector<uint8_t> cropped(
        static_cast<std::size_t>(croppedWidth) * static_cast<std::size_t>(croppedHeight) * kRgbaPixelStride,
        0);

    for (int row = 0; row < croppedHeight; ++row)
    {
        const int sourceY = bounds.top + row;
        const std::size_t sourceOffset =
            (static_cast<std::size_t>(sourceY) * static_cast<std::size_t>(width) + static_cast<std::size_t>(bounds.left)) * kRgbaPixelStride;
        const std::size_t destinationOffset =
            static_cast<std::size_t>(row) * static_cast<std::size_t>(croppedWidth) * kRgbaPixelStride;
        const std::size_t rowBytes = static_cast<std::size_t>(croppedWidth) * kRgbaPixelStride;
        std::memcpy(cropped.data() + destinationOffset, rgba.data() + sourceOffset, rowBytes);
    }

    if (outCroppedWidth != nullptr)
    {
        *outCroppedWidth = croppedWidth;
    }
    if (outCroppedHeight != nullptr)
    {
        *outCroppedHeight = croppedHeight;
    }

    return cropped;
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

TRect BuildDefaultDestRect(int canvasWidth, int canvasHeight)
{
    const int centerX = canvasWidth / 2;
    const int centerY = canvasHeight / 2;

    TRect destRect;
    tb_SetRect(&destRect, centerX - 24, centerY - 24, centerX + 24, centerY + 24);
    return destRect;
}

void EnsureDirectory(const std::filesystem::path &path)
{
    std::error_code ec;
    std::filesystem::create_directories(path, ec);
    (void)ec;
}

bool RunSingleCreatureCase(
    const RuntimeCreatureCase &renderCase,
    int canvasWidth,
    int canvasHeight,
    const std::filesystem::path &artifactDir,
    const std::filesystem::path &baselineDir,
    bool updateBaselines,
    uint64_t *outHash)
{
    TRect canvasRect;
    tb_SetRect(&canvasRect, 0, 0, canvasWidth, canvasHeight);

    const TBitmap snapshotBitmap = tb_CreateBitmap(&canvasRect, 0, kScreenDepth);
    if (snapshotBitmap < 0)
    {
        printf("[CRSNAP] failed to allocate runtime bitmap for case %s\n", renderCase.name.c_str());
        return false;
    }

    FillBackground(snapshotBitmap);

    const TRect defaultDestRect = BuildDefaultDestRect(canvasWidth, canvasHeight);

    GrCreatureRenderInput input{};
    input.creatureType = renderCase.creatureType;
    input.screenIndex = renderCase.screenIndex;
    input.creatureDirection = renderCase.creatureDirection;
    input.creatureFacing = renderCase.creatureFacing;
    input.xOffset = renderCase.xOffset;
    input.yOffset = renderCase.yOffset;
    input.destRect = defaultDestRect;
    input.clampRect = canvasRect;
    input.displayName = renderCase.displayName.c_str();
    input.drawName = renderCase.drawName;
    input.humanNameRules = renderCase.humanNameRules;
    input.isPet = renderCase.isPet;
    input.questChar = renderCase.questChar;
    input.gmChar = renderCase.gmChar;
    input.stealthChar = renderCase.stealthChar;
    input.creatureAttacking = renderCase.creatureAttacking;
    input.colorOwnName = renderCase.colorOwnName;
    input.creatureHealth = renderCase.creatureHealth;
    input.festering = renderCase.festering;
    input.poisoned = renderCase.poisoned;
    input.regenerating = renderCase.regenerating;
    input.drawHealthBars = renderCase.drawHealthBars;
    input.localTarget = renderCase.localTarget;
    input.standingOnContainer = renderCase.standingOnContainer;
    input.localClass = renderCase.localClass;
    input.localMagicPoints = renderCase.localMagicPoints;
    input.localIntelligence = renderCase.localIntelligence;
    input.localStamina = renderCase.localStamina;
    input.localDexterity = renderCase.localDexterity;
    input.terrain = renderCase.terrain;
    input.animationFrame2 = renderCase.animationFrame2;

    GrCreatureRenderOutput renderOutput{};
    const TBoolean rendered = gr_RenderCreatureSnapshot(snapshotBitmap, &input, &renderOutput);
    if (!rendered)
    {
        tb_DisposeBitmap(snapshotBitmap);
        printf("[CRSNAP] gr_RenderCreatureSnapshot returned false for case %s\n", renderCase.name.c_str());
        return false;
    }

    if (!renderOutput.drewBody)
    {
        tb_DisposeBitmap(snapshotBitmap);
        printf("[CRSNAP] case %s did not draw creature body\n", renderCase.name.c_str());
        return false;
    }

    if (renderCase.drawName && !renderCase.displayName.empty() && !renderOutput.drewName)
    {
        tb_DisposeBitmap(snapshotBitmap);
        printf("[CRSNAP] case %s expected a name draw but none was emitted\n", renderCase.name.c_str());
        return false;
    }

    if (renderCase.drawName && !renderCase.displayName.empty())
    {
        int measuredNameWidth = 0;
        const int measuredBackdropWidth = renderOutput.nameBackdropRect.right - renderOutput.nameBackdropRect.left;

        tb_SetFont(snapshotBitmap, kFontIDGeneva);
        tb_SetFontSize(snapshotBitmap, 9);
        tb_SetFontStyle(snapshotBitmap, tb_Plain);
        measuredNameWidth = tb_StringWidth(snapshotBitmap, (char *)renderCase.displayName.c_str());

        if (measuredNameWidth <= 0)
        {
            tb_DisposeBitmap(snapshotBitmap);
            printf("[CRSNAP] case %s expected measurable name width, got %d\n", renderCase.name.c_str(), measuredNameWidth);
            return false;
        }

        if (measuredBackdropWidth < measuredNameWidth)
        {
            tb_DisposeBitmap(snapshotBitmap);
            printf("[CRSNAP] case %s has invalid name backdrop width (backdrop=%d text=%d)\n",
                   renderCase.name.c_str(),
                   measuredBackdropWidth,
                   measuredNameWidth);
            return false;
        }
    }

    if ((renderCase.drawHealthBars || renderCase.localTarget < 255 || renderCase.standingOnContainer) && !renderOutput.drewHealth)
    {
        tb_DisposeBitmap(snapshotBitmap);
        printf("[CRSNAP] case %s expected health rendering but none was emitted\n", renderCase.name.c_str());
        return false;
    }

    const std::vector<uint8_t> rgba = CaptureBitmapRgbaOpaque(snapshotBitmap);
    tb_DisposeBitmap(snapshotBitmap);

    if (rgba.empty())
    {
        printf("[CRSNAP] failed to capture rendered bitmap for case %s\n", renderCase.name.c_str());
        return false;
    }

    if (!HasVisibleForeground(rgba))
    {
        printf("[CRSNAP] rendered output for case %s is background-only\n", renderCase.name.c_str());
        return false;
    }

    ForegroundBounds foregroundBounds;
    if (!ComputeForegroundBounds(rgba, canvasWidth, canvasHeight, &foregroundBounds))
    {
        printf("[CRSNAP] failed to compute foreground bounds for case %s\n", renderCase.name.c_str());
        return false;
    }

    int croppedWidth = 0;
    int croppedHeight = 0;
    const std::vector<uint8_t> croppedRgba = CropRgbaToBounds(
        rgba,
        canvasWidth,
        canvasHeight,
        foregroundBounds,
        &croppedWidth,
        &croppedHeight);
    if (croppedRgba.empty())
    {
        printf("[CRSNAP] failed to crop rendered bitmap for case %s\n", renderCase.name.c_str());
        return false;
    }

    const std::filesystem::path artifactPath = artifactDir / (renderCase.name + ".png");
    if (!WritePng(artifactPath, croppedRgba, croppedWidth, croppedHeight))
    {
        printf("[CRSNAP] failed to write artifact PNG: %s\n", artifactPath.string().c_str());
        return false;
    }

    const std::filesystem::path baselinePath = baselineDir / (renderCase.name + ".png");
    if (!FileExists(baselinePath))
    {
        if (!updateBaselines)
        {
            printf("[CRSNAP] missing baseline for case %s: %s\n", renderCase.name.c_str(), baselinePath.string().c_str());
            return false;
        }

        if (!WritePng(baselinePath, croppedRgba, croppedWidth, croppedHeight))
        {
            printf("[CRSNAP] failed to write baseline PNG: %s\n", baselinePath.string().c_str());
            return false;
        }
    }
    else
    {
        int baselineWidth = 0;
        int baselineHeight = 0;
        const std::vector<uint8_t> baselineRgba = ReadPngRgba(baselinePath, &baselineWidth, &baselineHeight);
        if (baselineRgba.empty())
        {
            printf("[CRSNAP] failed to decode baseline PNG for case %s: %s\n", renderCase.name.c_str(), baselinePath.string().c_str());
            return false;
        }

        if (baselineWidth != croppedWidth || baselineHeight != croppedHeight || baselineRgba != croppedRgba)
        {
            if (!updateBaselines)
            {
                printf("[CRSNAP] baseline mismatch for case %s\n", renderCase.name.c_str());
                return false;
            }

            if (!WritePng(baselinePath, croppedRgba, croppedWidth, croppedHeight))
            {
                printf("[CRSNAP] failed to update baseline PNG: %s\n", baselinePath.string().c_str());
                return false;
            }
        }
    }

    if (outHash != nullptr)
    {
        *outHash = ComputeFnv1a64(croppedRgba);
    }

    return true;
}

bool WriteHashSummary(
    const std::filesystem::path &artifactDir,
    const std::vector<std::pair<std::string, uint64_t>> &hashes)
{
    const std::filesystem::path summaryPath = artifactDir / "runtime_creature_hashes.txt";
    std::ofstream stream(summaryPath, std::ios::out | std::ios::trunc | std::ios::binary);
    if (!stream)
    {
        printf("[CRSNAP] failed to write hash summary: %s\n", summaryPath.string().c_str());
        return false;
    }

    for (const auto &entry : hashes)
    {
        stream << entry.first << "\t0x" << std::hex << entry.second << std::dec << "\n";
    }

    return true;
}

} // namespace

extern "C" int crsnap_RunCreatureRuntimeSnapshotModeWithConfig(const CreatureSnapshotRuntimeConfig *config)
{
#ifdef _SERVER
    printf("Creature runtime snapshot mode is only available for the client build.\n");
    return 2;
#else
    ApplyRuntimeConfigOverrides(config);

    const std::filesystem::path runtimeRoot = GetRuntimeDataRootPath();
    if (runtimeRoot.empty())
    {
        printf("[CRSNAP] failed to resolve runtime data root\n");
        return 2;
    }
    const std::filesystem::path effectiveRuntimeRoot = ResolveEffectiveRuntimeDataRoot(runtimeRoot);

    const std::filesystem::path profilePath = GetRuntimeProfilePath();
    if (profilePath.empty())
    {
        printf("[CRSNAP] missing runtime profile path\n");
        return 2;
    }

    RuntimeProfileConfig profile = LoadRuntimeProfile(profilePath);
    if (!profile.valid)
    {
        printf("[CRSNAP] runtime profile load failed\n");
        return 2;
    }

    std::vector<std::filesystem::path> requiredAssets = profile.requiredAssetPaths;
    if (requiredAssets.empty())
    {
        requiredAssets = DefaultRequiredAssets();
    }

    const bool requirePictures = ShouldRequirePictureAssets(profile);
    const bool updateBaselines = ShouldUpdateBaselines();

    printf("[CRSNAP] runtime root=%s\n", runtimeRoot.string().c_str());
    printf("[CRSNAP] effective runtime root=%s\n", effectiveRuntimeRoot.string().c_str());
    printf("[CRSNAP] profile=%s cases=%zu require_pictures=%d update=%d\n",
           profilePath.string().c_str(),
           profile.cases.size(),
           requirePictures ? 1 : 0,
           updateBaselines ? 1 : 0);

    if (requirePictures)
    {
        if (!ValidateRequiredAssets(effectiveRuntimeRoot, requiredAssets))
        {
            return 1;
        }

        if (!ValidateFixtureManifest(effectiveRuntimeRoot, requiredAssets, profile.fixtureManifestEntries))
        {
            return 1;
        }
    }

    if (!InitializeRuntimeGraphics(effectiveRuntimeRoot))
    {
        return 1;
    }

    const std::filesystem::path artifactDir = GetArtifactRootPath();
    const std::filesystem::path baselineDir = GetBaselineRootPath();
    EnsureDirectory(artifactDir);
    EnsureDirectory(baselineDir);

    int canvasWidth = profile.canvasWidth;
    int canvasHeight = profile.canvasHeight;
    if (canvasWidth <= 0)
    {
        canvasWidth = kDefaultCanvasWidth;
    }
    if (canvasHeight <= 0)
    {
        canvasHeight = kDefaultCanvasHeight;
    }

    bool allOk = true;
    std::vector<std::pair<std::string, uint64_t>> hashes;
    hashes.reserve(profile.cases.size());

    for (const RuntimeCreatureCase &renderCase : profile.cases)
    {
        uint64_t hash = 0;
        const bool caseOk = RunSingleCreatureCase(
            renderCase,
            canvasWidth,
            canvasHeight,
            artifactDir,
            baselineDir,
            updateBaselines,
            &hash);

        if (!caseOk)
        {
            allOk = false;
            continue;
        }

        hashes.push_back({renderCase.name, hash});
    }

    if (!WriteHashSummary(artifactDir, hashes))
    {
        allOk = false;
    }

    printf("[CRSNAP] completed creature runtime snapshot mode (ok=%d)\n", allOk ? 1 : 0);
    return allOk ? 0 : 1;
#endif
}
