// Automatic test timing wrapper - works everywhere including Xcode
// No configuration needed - timing is compiled directly into tests
// Tracks performance history in test_data/timings/ grouped by build + environment.
// Environment grouping: platform, architecture, toolchain (+ runtime when non-native),
// core count, CPU model, execution layer, and host platform metadata.

#pragma once
#include <catch2/catch_test_macros.hpp>
#include "test_config.h"  // For POMME_TEST_DATA_DIR
#include <chrono>
#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <algorithm>
#include <vector>
#include <map>
#include <ctime>
#include <iomanip>
#include <thread>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <cerrno>
#include <cmath>
#include <utility>
#include <sys/stat.h>

#ifdef _WIN32
#include <direct.h>
#define mkdir(path, mode) _mkdir(path)
#endif

#ifdef __APPLE__
#include <sys/sysctl.h>
#endif

#ifdef __linux__
#include <sys/utsname.h>
#endif

// Detect build type at compile time
// Check for ASan first, then Release, then Debug
#if defined(__has_feature)
  #if __has_feature(address_sanitizer)
    #define BUILD_TYPE_PREFIX "ASAN_"
    #define BUILD_TYPE_DISPLAY "[ASAN] "
  #elif defined(NDEBUG)
    #define BUILD_TYPE_PREFIX "RELEASE_"
    #define BUILD_TYPE_DISPLAY "[RELEASE] "
  #else
    #define BUILD_TYPE_PREFIX "DEBUG_"
    #define BUILD_TYPE_DISPLAY "[DEBUG] "
  #endif
#elif defined(__SANITIZE_ADDRESS__)
    #define BUILD_TYPE_PREFIX "ASAN_"
    #define BUILD_TYPE_DISPLAY "[ASAN] "
#elif defined(NDEBUG)
    #define BUILD_TYPE_PREFIX "RELEASE_"
    #define BUILD_TYPE_DISPLAY "[RELEASE] "
#else
    #define BUILD_TYPE_PREFIX "DEBUG_"
    #define BUILD_TYPE_DISPLAY "[DEBUG] "
#endif

// Performance history tracking
namespace PerformanceHistory {
    struct TimingEntry {
        std::string date;
        double timeMs;
        double deltaFromFirst;
        double deltaFromLast;
    };

    struct TimingEnvironment {
        std::string platform;
        std::string architecture;
        std::string toolchain;
        std::string runtime;
        std::string executionLayer;
        std::string hostPlatform;
        unsigned int coreCount = 0;
        std::string cpuModel;

        bool isComplete = false;
        std::string missingFields;
        std::string groupSlug;
        std::string displayLabel;
    };

    struct TimingSection {
        std::string groupSlug;
        std::string displayLabel;
        std::string platform;
        std::string architecture;
        std::string toolchain;
        std::string runtime;
        std::string executionLayer;
        std::string hostPlatform;
        unsigned int coreCount = 0;
        std::string cpuModel;
        std::vector<TimingEntry> entries;
    };

    struct TimingFileData {
        std::vector<TimingSection> sections;
    };

    struct SignificanceThresholds {
        double minAbsoluteChange = 0.0;
        double requiredPercentChange = 0.0;
    };

    enum class TimingPersistenceMode {
        DirectWrite,
        ProbeCandidate,
        ValidateCandidate
    };

    struct PendingTimingCandidate {
        std::string testName;
        std::string catchTestCaseName;
        bool isSection = false;
        double firstSampleMs = 0.0;
    };

    static constexpr const char* kLegacySectionKey = "legacy_unscoped";
    static constexpr const char* kSectionBeginPrefix = "# >>> ENV_SECTION ";
    static constexpr const char* kSectionEndPrefix = "# <<< ENV_SECTION ";
    static constexpr int kTimingFilePrecisionDigits = 6;

    inline std::string Trim(const std::string& s) {
        const auto first = s.find_first_not_of(" \t\r\n");
        if (first == std::string::npos) {
            return {};
        }
        const auto last = s.find_last_not_of(" \t\r\n");
        return s.substr(first, last - first + 1);
    }

    inline std::string SanitizeComponent(const std::string& value, size_t maxLen) {
        std::string out;
        out.reserve(std::min(value.size(), maxLen));

        for (unsigned char c : value) {
            if (std::isalnum(c)) {
                out.push_back(static_cast<char>(std::tolower(c)));
            } else if (c == '.' || c == '-' || c == '+') {
                out.push_back(static_cast<char>(c));
            } else {
                out.push_back('_');
            }
            if (out.size() >= maxLen) {
                break;
            }
        }

        while (!out.empty() && out.back() == '_') {
            out.pop_back();
        }
        if (out.empty()) {
            out = "unknown";
        }
        return out;
    }

    inline std::string ExtractToolchainFamily(const std::string& toolchain) {
        if (toolchain.empty()) {
            return "unknown";
        }

        const size_t firstSep = toolchain.find_first_of("-_");
        if (firstSep == std::string::npos) {
            return SanitizeComponent(toolchain, 16);
        }

        return SanitizeComponent(toolchain.substr(0, firstSep), 16);
    }

    inline std::string ExtractToolchainMajor(const std::string& toolchain) {
        if (toolchain.empty()) {
            return "unknown";
        }

        const size_t firstDigit = toolchain.find_first_of("0123456789");
        if (firstDigit == std::string::npos) {
            return "unknown";
        }

        size_t endDigit = firstDigit;
        while (endDigit < toolchain.size() && std::isdigit(static_cast<unsigned char>(toolchain[endDigit]))) {
            ++endDigit;
        }

        return toolchain.substr(firstDigit, endDigit - firstDigit);
    }

    inline bool IsMeaningfulMetadata(const std::string& value) {
        return !value.empty() && value != "unknown" && value != "legacy";
    }

    inline std::string BuildGroupingSlugFromValues(
        const std::string& platform,
        const std::string& architecture,
        const std::string& toolchain,
        const std::string& runtime = "native")
    {
        if (!IsMeaningfulMetadata(platform) ||
            !IsMeaningfulMetadata(architecture) ||
            !IsMeaningfulMetadata(toolchain))
        {
            return {};
        }

        const std::string toolchainFamily = ExtractToolchainFamily(toolchain);
        const std::string toolchainMajor = ExtractToolchainMajor(toolchain);
        const std::string toolchainGroup = toolchainFamily + "-" + toolchainMajor;
        const std::string normalizedRuntime = SanitizeComponent(
            runtime.empty() ? "native" : runtime, 16);

        std::string slug = "env_" +
                           SanitizeComponent(platform, 16) +
                           "__" + SanitizeComponent(architecture, 16) +
                           "__" + SanitizeComponent(toolchainGroup, 24);
        if (!normalizedRuntime.empty() && normalizedRuntime != "native") {
            slug += "__rt-" + normalizedRuntime;
        }
        return slug;
    }

    inline std::string DetectPlatformName() {
#if defined(_WIN32)
        return "windows";
#elif defined(__APPLE__)
        return "macos";
#elif defined(__linux__)
        return "linux";
#else
        return {};
#endif
    }

    inline std::string DetectArchitectureName() {
#if defined(__aarch64__) || defined(_M_ARM64)
        return "arm64";
#elif defined(__x86_64__) || defined(_M_X64)
        return "x86_64";
#elif defined(__i386__) || defined(_M_IX86)
        return "x86";
#elif defined(__arm__) || defined(_M_ARM)
        return "arm";
#else
        return {};
#endif
    }

    inline std::string DetectToolchainName() {
#if defined(__clang__)
        std::ostringstream oss;
        oss << "clang-" << __clang_major__ << "." << __clang_minor__ << "." << __clang_patchlevel__;
        return oss.str();
#elif defined(_MSC_VER)
        std::ostringstream oss;
        oss << "msvc-" << _MSC_VER;
        return oss.str();
#elif defined(__GNUC__)
        std::ostringstream oss;
        oss << "gcc-" << __GNUC__ << "." << __GNUC_MINOR__ << "." << __GNUC_PATCHLEVEL__;
        return oss.str();
#else
        return {};
#endif
    }

    inline unsigned int DetectCoreCount() {
        return std::thread::hardware_concurrency();
    }

    inline std::string GetEnvString(const char* name) {
#if defined(_WIN32)
        char* value = nullptr;
        size_t valueLen = 0;
        if (_dupenv_s(&value, &valueLen, name) != 0 || value == nullptr) {
            return {};
        }
        std::string result = Trim(value);
        std::free(value);
        return result;
#else
        if (const char* value = std::getenv(name)) {
            if (value[0] != '\0') {
                return Trim(value);
            }
        }
        return {};
#endif
    }

    inline std::string ToLowerASCII(std::string text) {
        std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) {
            return static_cast<char>(std::tolower(c));
        });
        return text;
    }

    inline std::string NormalizeMetadataToken(const std::string& value) {
        std::string token = ToLowerASCII(Trim(value));
        if (token.empty()) {
            return {};
        }

        std::string normalized;
        normalized.reserve(token.size());
        bool prevDash = false;
        for (unsigned char c : token) {
            if (std::isalnum(c)) {
                normalized.push_back(static_cast<char>(c));
                prevDash = false;
            } else if (c == '-' || c == '_' || c == '+' || c == '.') {
                normalized.push_back(static_cast<char>(c));
                prevDash = false;
            } else {
                if (!prevDash) {
                    normalized.push_back('-');
                    prevDash = true;
                }
            }
        }

        while (!normalized.empty() && (normalized.front() == '-' || normalized.front() == '_')) {
            normalized.erase(normalized.begin());
        }
        while (!normalized.empty() && (normalized.back() == '-' || normalized.back() == '_')) {
            normalized.pop_back();
        }
        return normalized;
    }

    inline std::string DetectRuntimeName() {
        const std::string runtimeOverride = NormalizeMetadataToken(GetEnvString("POMME_TIMING_RUNTIME"));
        if (!runtimeOverride.empty()) {
            return runtimeOverride;
        }

#if defined(_WIN32)
        if (!GetEnvString("WINEPREFIX").empty() ||
            !GetEnvString("WINELOADERNOEXEC").empty() ||
            !GetEnvString("WINEDLLPATH").empty() ||
            !GetEnvString("WINEDEBUG").empty())
        {
            return "wine";
        }
#endif

#if !defined(_WIN32)
        std::ifstream dotDocker("/.dockerenv");
        if (dotDocker.good()) {
            return "container";
        }
        std::ifstream containerEnv("/run/.containerenv");
        if (containerEnv.good()) {
            return "container";
        }
        if (!GetEnvString("container").empty()) {
            return "container";
        }
#endif

        return "native";
    }

    inline std::string DetectExecutionLayer(const std::string& runtime) {
        const std::string executionOverride = NormalizeMetadataToken(
            GetEnvString("POMME_TIMING_EXECUTION_LAYER"));
        if (!executionOverride.empty()) {
            return executionOverride;
        }

        if (runtime == "wine") {
            return "emulated";
        }
        if (runtime == "container") {
            return "containerized";
        }
        return "native";
    }

    inline std::string DefaultExecutionLayerForRuntime(const std::string& runtime) {
        if (runtime == "wine") {
            return "emulated";
        }
        if (runtime == "container") {
            return "containerized";
        }
        return "native";
    }

    inline std::string DetectHostPlatform(const std::string& platform) {
        const std::string hostOverride = NormalizeMetadataToken(GetEnvString("POMME_TIMING_HOST_PLATFORM"));
        if (!hostOverride.empty()) {
            return hostOverride;
        }
        return platform.empty() ? "unknown" : platform;
    }

    inline bool FormatLocalTimestamp(char* out, size_t outSize, std::time_t now) {
        std::tm localTm{};
#if defined(_WIN32)
        if (localtime_s(&localTm, &now) != 0) {
            return false;
        }
#else
        std::tm* localPtr = std::localtime(&now);
        if (!localPtr) {
            return false;
        }
        localTm = *localPtr;
#endif
        return std::strftime(out, outSize, "%Y-%m-%dT%H:%M:%S", &localTm) != 0;
    }

    inline std::string DetectCpuModel() {
#if defined(__APPLE__)
        char buffer[256];
        size_t size = sizeof(buffer);
        if (sysctlbyname("machdep.cpu.brand_string", buffer, &size, nullptr, 0) == 0 && size > 0) {
            return Trim(buffer);
        }
        size = sizeof(buffer);
        if (sysctlbyname("hw.model", buffer, &size, nullptr, 0) == 0 && size > 0) {
            return Trim(buffer);
        }
        return {};
#elif defined(__linux__)
        std::ifstream cpuinfo("/proc/cpuinfo");
        if (cpuinfo.is_open()) {
            std::string line;
            while (std::getline(cpuinfo, line)) {
                const auto colon = line.find(':');
                if (colon == std::string::npos) {
                    continue;
                }

                const std::string key = Trim(line.substr(0, colon));
                const std::string value = Trim(line.substr(colon + 1));
                if (value.empty()) {
                    continue;
                }

                if (key == "model name" || key == "Hardware" || key == "Processor" || key == "cpu model") {
                    return value;
                }
            }
        }

        struct utsname uts {};
        if (uname(&uts) == 0 && uts.machine[0] != '\0') {
            return Trim(uts.machine);
        }
        return {};
#elif defined(_WIN32)
        const std::string procId = GetEnvString("PROCESSOR_IDENTIFIER");
        if (!procId.empty()) {
            return procId;
        }
        const std::string procName = GetEnvString("PROCESSOR_NAME");
        if (!procName.empty()) {
            return procName;
        }
        return {};
#else
        return {};
#endif
    }

    inline TimingEnvironment BuildTimingEnvironment() {
        TimingEnvironment env;
        env.platform = DetectPlatformName();
        env.architecture = DetectArchitectureName();
        env.toolchain = DetectToolchainName();
        env.runtime = DetectRuntimeName();
        env.executionLayer = DetectExecutionLayer(env.runtime);
        env.hostPlatform = DetectHostPlatform(env.platform);
        env.coreCount = DetectCoreCount();
        env.cpuModel = DetectCpuModel();
        if (env.cpuModel.empty()) {
            env.cpuModel = "unknown-cpu";
        }
        if (env.runtime.empty()) {
            env.runtime = "native";
        }
        if (env.executionLayer.empty()) {
            env.executionLayer = "native";
        }
        if (env.hostPlatform.empty()) {
            env.hostPlatform = env.platform.empty() ? "unknown" : env.platform;
        }

        std::vector<std::string> missing;
        if (env.platform.empty()) {
            missing.emplace_back("platform");
        }
        if (env.architecture.empty()) {
            missing.emplace_back("architecture");
        }
        if (env.toolchain.empty()) {
            missing.emplace_back("toolchain");
        }
        if (env.coreCount == 0) {
            missing.emplace_back("core_count");
        }

        env.isComplete = missing.empty();
        if (!env.isComplete) {
            for (size_t i = 0; i < missing.size(); ++i) {
                if (i > 0) {
                    env.missingFields += ", ";
                }
                env.missingFields += missing[i];
            }
            return env;
        }

        std::ostringstream label;
        label << "platform=" << env.platform
              << ", arch=" << env.architecture
              << ", toolchain=" << env.toolchain
              << ", runtime=" << env.runtime
              << ", execution=" << env.executionLayer
              << ", host=" << env.hostPlatform
              << ", cores=" << env.coreCount
              << ", cpu=" << env.cpuModel;
        env.displayLabel = label.str();

        env.groupSlug = BuildGroupingSlugFromValues(
            env.platform,
            env.architecture,
            env.toolchain,
            env.runtime);
        if (env.groupSlug.empty()) {
            env.isComplete = false;
            env.missingFields = "group_slug";
        }

        return env;
    }

    inline const TimingEnvironment& GetTimingEnvironment() {
        static const TimingEnvironment env = BuildTimingEnvironment();
        return env;
    }

    inline void PrintTimingEnvironmentBanner() {
        static bool printed = false;
        if (printed) {
            return;
        }
        printed = true;

        const auto& env = GetTimingEnvironment();
        if (env.isComplete) {
            std::cout << "[TIMING ENV] " << env.displayLabel << "\n";
        } else {
            std::cout << "[TIMING ENV] history disabled (missing metadata: "
                      << env.missingFields << ")\n";
        }
    }

    inline bool EnsureDirectoryExists(const std::string& path) {
        if (path.empty()) {
            return false;
        }
        if (mkdir(path.c_str(), 0755) == 0) {
            return true;
        }
        return errno == EEXIST;
    }

    inline std::string SanitizeTestName(const char* name) {
        std::string result(name);

        // Normalize dash variants and known mojibake sequences to ASCII '-'
        // so timing filenames remain stable and portable across toolchains.
        const auto replaceAll = [&result](const char* from, const char* to) {
            const std::string fromStr(from ? from : "");
            const std::string toStr(to ? to : "");
            if (fromStr.empty()) {
                return;
            }

            size_t pos = 0;
            while ((pos = result.find(fromStr, pos)) != std::string::npos) {
                result.replace(pos, fromStr.size(), toStr);
                pos += toStr.size();
            }
        };

        // "â€“" -> "-"
        replaceAll("\xC3\xA2\xE2\x82\xAC\xE2\x80\x9C", "-");
        // "â€”" -> "-"
        replaceAll("\xC3\xA2\xE2\x82\xAC\xE2\x80\x9D", "-");
        // "–" -> "-"
        replaceAll("\xE2\x80\x93", "-");
        // "—" -> "-"
        replaceAll("\xE2\x80\x94", "-");

        std::replace(result.begin(), result.end(), ' ', '_');
        std::replace(result.begin(), result.end(), '/', '_');
        std::replace(result.begin(), result.end(), '>', '_');
        std::replace(result.begin(), result.end(), '(', '_');
        std::replace(result.begin(), result.end(), ')', '_');
        std::replace(result.begin(), result.end(), ',', '_');
        std::replace(result.begin(), result.end(), ':', '_');
        std::replace(result.begin(), result.end(), '|', '_');
        std::replace(result.begin(), result.end(), '?', '_');
        return result;
    }

    inline TimingSection BuildSectionFromEnvironment(const TimingEnvironment& env) {
        TimingSection section;
        section.groupSlug = env.groupSlug;
        section.displayLabel = env.displayLabel;
        section.platform = env.platform;
        section.architecture = env.architecture;
        section.toolchain = env.toolchain;
        section.runtime = env.runtime;
        section.executionLayer = env.executionLayer;
        section.hostPlatform = env.hostPlatform;
        section.coreCount = env.coreCount;
        section.cpuModel = env.cpuModel;
        return section;
    }

    inline TimingSection* FindSection(TimingFileData& data, const std::string& groupSlug) {
        for (auto& section : data.sections) {
            if (section.groupSlug == groupSlug) {
                return &section;
            }
        }
        return nullptr;
    }

    inline const TimingSection* FindSection(const TimingFileData& data, const std::string& groupSlug) {
        for (const auto& section : data.sections) {
            if (section.groupSlug == groupSlug) {
                return &section;
            }
        }
        return nullptr;
    }

    inline bool ParseTimingEntryLine(const std::string& line, TimingEntry* entry) {
        if (!entry) {
            return false;
        }

        std::istringstream iss(line);
        char comma = '\0';
        char percent = '\0';

        if (!std::getline(iss, entry->date, ',')) {
            return false;
        }

        entry->date = Trim(entry->date);

        iss >> entry->timeMs >> comma
            >> entry->deltaFromFirst >> percent >> comma
            >> entry->deltaFromLast >> percent;

        return (iss || iss.eof());
    }

    inline void ApplySectionMetadata(TimingSection* section, const std::string& key, const std::string& value) {
        if (!section) {
            return;
        }

        if (key == "display") {
            section->displayLabel = value;
        } else if (key == "platform") {
            section->platform = value;
        } else if (key == "architecture") {
            section->architecture = value;
        } else if (key == "toolchain") {
            section->toolchain = value;
        } else if (key == "runtime") {
            section->runtime = value;
        } else if (key == "execution_layer") {
            section->executionLayer = value;
        } else if (key == "host_platform") {
            section->hostPlatform = value;
        } else if (key == "core_count") {
            try {
                section->coreCount = static_cast<unsigned int>(std::stoul(value));
            } catch (...) {
                section->coreCount = 0;
            }
        } else if (key == "cpu_model") {
            section->cpuModel = value;
        }
    }

    inline bool SameEntry(const TimingEntry& a, const TimingEntry& b) {
        constexpr double epsilon = 0.0005;
        return a.date == b.date &&
               std::abs(a.timeMs - b.timeMs) < epsilon &&
               std::abs(a.deltaFromFirst - b.deltaFromFirst) < epsilon &&
               std::abs(a.deltaFromLast - b.deltaFromLast) < epsilon;
    }

    inline void AppendUniqueEntries(std::vector<TimingEntry>* dst, const std::vector<TimingEntry>& src) {
        if (!dst) {
            return;
        }

        for (const auto& entry : src) {
            bool duplicate = false;
            for (const auto& existing : *dst) {
                if (SameEntry(existing, entry)) {
                    duplicate = true;
                    break;
                }
            }
            if (!duplicate) {
                dst->push_back(entry);
            }
        }
    }

    inline void MergeSectionMetadata(TimingSection* dst, const TimingSection& src) {
        if (!dst) {
            return;
        }

        if (IsMeaningfulMetadata(src.displayLabel)) {
            dst->displayLabel = src.displayLabel;
        }
        if (IsMeaningfulMetadata(src.platform)) {
            dst->platform = src.platform;
        }
        if (IsMeaningfulMetadata(src.architecture)) {
            dst->architecture = src.architecture;
        }
        if (IsMeaningfulMetadata(src.toolchain)) {
            dst->toolchain = src.toolchain;
        }
        if (IsMeaningfulMetadata(src.runtime)) {
            dst->runtime = src.runtime;
        }
        if (IsMeaningfulMetadata(src.executionLayer)) {
            dst->executionLayer = src.executionLayer;
        }
        if (IsMeaningfulMetadata(src.hostPlatform)) {
            dst->hostPlatform = src.hostPlatform;
        }
        if (src.coreCount > 0) {
            dst->coreCount = src.coreCount;
        }
        if (IsMeaningfulMetadata(src.cpuModel)) {
            dst->cpuModel = src.cpuModel;
        }
    }

    inline void NormalizeAndMergeSections(TimingFileData* data) {
        if (!data) {
            return;
        }

        std::vector<TimingSection> merged;
        merged.reserve(data->sections.size());

        for (auto section : data->sections) {
            if (section.groupSlug != kLegacySectionKey) {
                if (!IsMeaningfulMetadata(section.runtime)) {
                    section.runtime = "native";
                }
                if (!IsMeaningfulMetadata(section.executionLayer)) {
                    section.executionLayer = DefaultExecutionLayerForRuntime(section.runtime);
                }
                if (!IsMeaningfulMetadata(section.hostPlatform)) {
                    section.hostPlatform = IsMeaningfulMetadata(section.platform) ? section.platform : "unknown";
                }
            } else {
                if (section.runtime.empty()) {
                    section.runtime = "legacy";
                }
                if (section.executionLayer.empty()) {
                    section.executionLayer = "legacy";
                }
                if (section.hostPlatform.empty()) {
                    section.hostPlatform = "legacy";
                }
            }

            if (section.groupSlug != kLegacySectionKey) {
                const std::string canonicalSlug =
                    BuildGroupingSlugFromValues(
                        section.platform,
                        section.architecture,
                        section.toolchain,
                        section.runtime);
                if (!canonicalSlug.empty()) {
                    section.groupSlug = canonicalSlug;
                }
            }

            TimingSection* existing = nullptr;
            for (auto& mergedSection : merged) {
                if (mergedSection.groupSlug == section.groupSlug) {
                    existing = &mergedSection;
                    break;
                }
            }

            if (!existing) {
                merged.push_back(std::move(section));
                continue;
            }

            MergeSectionMetadata(existing, section);
            AppendUniqueEntries(&existing->entries, section.entries);
        }

        for (auto& section : merged) {
            std::sort(section.entries.begin(), section.entries.end(),
                      [](const TimingEntry& a, const TimingEntry& b) {
                          if (a.date != b.date) {
                              return a.date < b.date;
                          }
                          return a.timeMs < b.timeMs;
                      });

            if (section.entries.size() > 50) {
                section.entries.erase(
                    section.entries.begin(),
                    section.entries.begin() + (section.entries.size() - 50));
            }
        }

        data->sections = std::move(merged);
    }

    inline TimingFileData LoadTimingFile(const std::string& path) {
        TimingFileData data;
        std::ifstream file(path);
        if (!file.is_open()) {
            return data;
        }

        std::vector<TimingEntry> legacyEntries;
        TimingSection* activeSection = nullptr;

        std::string line;
        while (std::getline(file, line)) {
            if (line.rfind(kSectionBeginPrefix, 0) == 0) {
                TimingSection section;
                section.groupSlug = Trim(line.substr(std::string(kSectionBeginPrefix).size()));
                if (section.groupSlug.empty()) {
                    activeSection = nullptr;
                    continue;
                }
                data.sections.push_back(std::move(section));
                activeSection = &data.sections.back();
                continue;
            }

            if (line.rfind(kSectionEndPrefix, 0) == 0) {
                activeSection = nullptr;
                continue;
            }

            if (activeSection) {
                if (line.rfind("# ", 0) == 0) {
                    const std::string meta = line.substr(2);
                    const size_t equalsPos = meta.find('=');
                    if (equalsPos != std::string::npos) {
                        const std::string key = Trim(meta.substr(0, equalsPos));
                        const std::string value = Trim(meta.substr(equalsPos + 1));
                        ApplySectionMetadata(activeSection, key, value);
                    }
                    continue;
                }

                if (line.empty() || line[0] == '#') {
                    continue;
                }

                TimingEntry entry;
                if (ParseTimingEntryLine(line, &entry)) {
                    activeSection->entries.push_back(entry);
                }
                continue;
            }

            if (line.empty() || line[0] == '#') {
                continue;
            }

            TimingEntry legacyEntry;
            if (ParseTimingEntryLine(line, &legacyEntry)) {
                legacyEntries.push_back(legacyEntry);
            }
        }

        if (!legacyEntries.empty() && !FindSection(data, kLegacySectionKey)) {
            TimingSection legacy;
            legacy.groupSlug = kLegacySectionKey;
            legacy.displayLabel = "legacy-unscoped";
            legacy.platform = "legacy";
            legacy.architecture = "legacy";
            legacy.toolchain = "legacy";
            legacy.runtime = "legacy";
            legacy.executionLayer = "legacy";
            legacy.hostPlatform = "legacy";
            legacy.coreCount = 0;
            legacy.cpuModel = "legacy";
            legacy.entries = std::move(legacyEntries);
            data.sections.push_back(std::move(legacy));
        }

        NormalizeAndMergeSections(&data);

        file.close();
        return data;
    }

    inline void WriteTimingFile(const char* testName, const std::string& path, const TimingFileData& data) {
        std::ofstream file(path);
        if (!file.is_open()) {
            return;
        }

        file << "# " << testName << "\n";
        file << "# Format: date, time_ms (fractional), delta_from_first_%, delta_from_last_%\n";
        file << "# Environment sections are stored in this file (no per-environment folders).\n";
        file << "# Section markers: \"# >>> ENV_SECTION <group>\" and \"# <<< ENV_SECTION <group>\"\n";

        for (const auto& section : data.sections) {
            file << "\n";
            file << kSectionBeginPrefix << section.groupSlug << "\n";
            file << "# display=" << (section.displayLabel.empty() ? "unknown" : section.displayLabel) << "\n";
            file << "# platform=" << (section.platform.empty() ? "unknown" : section.platform) << "\n";
            file << "# architecture=" << (section.architecture.empty() ? "unknown" : section.architecture) << "\n";
            file << "# toolchain=" << (section.toolchain.empty() ? "unknown" : section.toolchain) << "\n";
            file << "# runtime=" << (section.runtime.empty() ? "unknown" : section.runtime) << "\n";
            file << "# execution_layer=" << (section.executionLayer.empty() ? "unknown" : section.executionLayer) << "\n";
            file << "# host_platform=" << (section.hostPlatform.empty() ? "unknown" : section.hostPlatform) << "\n";
            file << "# core_count=" << section.coreCount << "\n";
            file << "# cpu_model=" << (section.cpuModel.empty() ? "unknown" : section.cpuModel) << "\n";

            if (!section.entries.empty()) {
                file << "# baseline=" << std::fixed << std::setprecision(kTimingFilePrecisionDigits)
                     << section.entries.front().timeMs << "ms on " << section.entries.front().date << "\n";
            }

            for (const auto& entry : section.entries) {
                file << entry.date << ", "
                     << std::fixed << std::setprecision(kTimingFilePrecisionDigits) << entry.timeMs << ", "
                     << std::fixed << std::setprecision(1) << entry.deltaFromFirst << "%, "
                     << std::fixed << std::setprecision(1) << entry.deltaFromLast << "%\n";
            }

            file << kSectionEndPrefix << section.groupSlug << "\n";
        }

        file.close();
    }

    inline std::string GetTimingFilePath(const char* testName, bool isSection = false) {
        const auto& env = GetTimingEnvironment();
        if (!env.isComplete) {
            return {};
        }

        // Use absolute path to test_data/timings/
        std::string prefix = isSection ? "SECTION_" : "OVERALL_";

        // Prepend build type to test name for separate Debug/Release tracking
        std::string fullTestName = std::string(BUILD_TYPE_PREFIX) + testName;
        std::string filename = prefix + SanitizeTestName(fullTestName.c_str()) + ".txt";

        // Use absolute path (defined in test_config.h by CMake)
        std::string timingsRoot = std::string(POMME_TEST_DATA_DIR) + "/timings";

        // Create directories once per process
        static bool dirsCreated = false;
        if (!dirsCreated) {
            EnsureDirectoryExists(timingsRoot);
            dirsCreated = true;
        }

        return timingsRoot + "/" + filename;
    }

    inline std::vector<TimingEntry> LoadHistory(const char* testName, bool isSection = false) {
        std::vector<TimingEntry> history;
        std::string path = GetTimingFilePath(testName, isSection);
        if (path.empty()) {
            return history;
        }

        const auto& env = GetTimingEnvironment();
        const TimingFileData data = LoadTimingFile(path);
        const TimingSection* section = FindSection(data, env.groupSlug);
        if (!section) {
            return history;
        }

        return section->entries;
    }

    inline TimingEntry BuildTimingEntry(const std::string& date, double timeMs, const std::vector<TimingEntry>& history) {
        TimingEntry entry;
        entry.date = date;
        entry.timeMs = timeMs;
        entry.deltaFromFirst = 0.0;
        entry.deltaFromLast = 0.0;

        if (history.empty()) {
            return entry;
        }

        const double baseline = history.front().timeMs;
        const double last = history.back().timeMs;

        if (baseline >= 0.001) {
            entry.deltaFromFirst = ((timeMs - baseline) / baseline) * 100.0;
        }
        if (last >= 0.001) {
            entry.deltaFromLast = ((timeMs - last) / last) * 100.0;
        }

        return entry;
    }

    inline SignificanceThresholds GetSignificanceThresholds(double timeMs) {
        SignificanceThresholds thresholds;

        if (timeMs < 50.0) {
            thresholds.minAbsoluteChange = 20.0;   // Fast tests: ignore <20ms changes
        } else if (timeMs < 500.0) {
            thresholds.minAbsoluteChange = 100.0;  // Medium tests: ignore <100ms changes
        } else if (timeMs < 2000.0) {
            thresholds.minAbsoluteChange = 200.0;  // Longer tests: ignore <200ms changes
        } else {
            thresholds.minAbsoluteChange = 500.0;  // Very long tests: ignore <500ms changes
        }

        if (timeMs < 100.0) {
            thresholds.requiredPercentChange = 100.0;  // Short tests need 100% change (2× faster/slower)
        } else if (timeMs < 500.0) {
            thresholds.requiredPercentChange = 50.0;   // Medium tests need 50% change
        } else if (timeMs < 2000.0) {
            thresholds.requiredPercentChange = 30.0;   // Longer tests need 30% change
        } else {
            thresholds.requiredPercentChange = 25.0;   // Very long tests need 25% change
        }

        return thresholds;
    }

    inline std::string BuildCandidateKey(const char* testName, bool isSection) {
        const char* safeName = testName ? testName : "<null>";
        return std::string(isSection ? "S:" : "O:") + safeName;
    }

    inline TimingPersistenceMode& TimingPersistenceModeState() {
        static TimingPersistenceMode mode = TimingPersistenceMode::DirectWrite;
        return mode;
    }

    inline std::map<std::string, PendingTimingCandidate>& ProbeTimingCandidatesState() {
        static std::map<std::string, PendingTimingCandidate> candidates;
        return candidates;
    }

    inline std::map<std::string, PendingTimingCandidate>& ValidationTimingCandidatesState() {
        static std::map<std::string, PendingTimingCandidate> candidates;
        return candidates;
    }

    inline std::string& CurrentCatchTestCaseNameState() {
        static std::string currentName;
        return currentName;
    }

    inline TimingPersistenceMode GetTimingPersistenceMode() {
        return TimingPersistenceModeState();
    }

    inline void BeginDirectTimingPersistence() {
        TimingPersistenceModeState() = TimingPersistenceMode::DirectWrite;
        CurrentCatchTestCaseNameState().clear();
        ProbeTimingCandidatesState().clear();
        ValidationTimingCandidatesState().clear();
    }

    inline void BeginProbeTimingPersistence() {
        TimingPersistenceModeState() = TimingPersistenceMode::ProbeCandidate;
        CurrentCatchTestCaseNameState().clear();
        ProbeTimingCandidatesState().clear();
        ValidationTimingCandidatesState().clear();
    }

    inline void SetCurrentCatchTestCaseName(const std::string& name) {
        CurrentCatchTestCaseNameState() = name;
    }

    inline void ClearCurrentCatchTestCaseName() {
        CurrentCatchTestCaseNameState().clear();
    }

    inline std::string DeriveCatchTestCaseNameForCandidate(const char* timingLabel) {
        const std::string currentCatchName = CurrentCatchTestCaseNameState();
        if (!currentCatchName.empty()) {
            return currentCatchName;
        }

        const char* safeLabel = timingLabel ? timingLabel : "<null>";
        std::string derived = safeLabel;
        const size_t sectionSep = derived.find(" > ");
        if (sectionSep != std::string::npos) {
            derived.resize(sectionSep);
        }
        return derived;
    }

    inline std::vector<PendingTimingCandidate> GetProbeTimingCandidates() {
        std::vector<PendingTimingCandidate> out;
        out.reserve(ProbeTimingCandidatesState().size());
        for (const auto& [key, candidate] : ProbeTimingCandidatesState()) {
            (void) key;
            out.push_back(candidate);
        }
        return out;
    }

    inline void BeginValidationTimingPersistence(const std::vector<PendingTimingCandidate>& candidates) {
        TimingPersistenceModeState() = TimingPersistenceMode::ValidateCandidate;
        ProbeTimingCandidatesState().clear();
        auto& validationMap = ValidationTimingCandidatesState();
        validationMap.clear();
        for (const auto& candidate : candidates) {
            validationMap[BuildCandidateKey(candidate.testName.c_str(), candidate.isSection)] = candidate;
        }
    }

    inline void RegisterProbeTimingCandidate(const char* testName, bool isSection, double firstSampleMs) {
        PendingTimingCandidate candidate;
        candidate.testName = testName ? testName : "<null>";
        candidate.catchTestCaseName = DeriveCatchTestCaseNameForCandidate(testName);
        candidate.isSection = isSection;
        candidate.firstSampleMs = firstSampleMs;
        ProbeTimingCandidatesState()[BuildCandidateKey(testName, isSection)] = std::move(candidate);
    }

    inline bool GetValidationCandidateFirstSample(
        const char* testName,
        bool isSection,
        double* outFirstSampleMs)
    {
        if (!outFirstSampleMs) {
            return false;
        }

        const auto& validationMap = ValidationTimingCandidatesState();
        const auto it = validationMap.find(BuildCandidateKey(testName, isSection));
        if (it == validationMap.end()) {
            return false;
        }

        *outFirstSampleMs = it->second.firstSampleMs;
        return true;
    }

    inline bool IsSignificantChange(
        double candidateMs,
        double previousMs,
        double candidateDeltaFromLast)
    {
        const double absoluteChange = std::abs(candidateMs - previousMs);
        const double percentChange = std::abs(candidateDeltaFromLast);
        const auto thresholds = GetSignificanceThresholds(candidateMs);

        if (absoluteChange < thresholds.minAbsoluteChange) {
            return false;  // System noise
        }
        if (percentChange < thresholds.requiredPercentChange) {
            return false;  // Not significant enough
        }
        return true;
    }

    inline void SaveTiming(const char* testName, double timeMs, bool isSection = false) {
        std::string path = GetTimingFilePath(testName, isSection);
        if (path.empty()) {
            return;  // Missing environment metadata - skip history tracking
        }

        const auto& env = GetTimingEnvironment();
        TimingFileData data = LoadTimingFile(path);
        TimingSection* currentSection = FindSection(data, env.groupSlug);
        if (!currentSection) {
            data.sections.push_back(BuildSectionFromEnvironment(env));
            currentSection = &data.sections.back();
        } else {
            currentSection->displayLabel = env.displayLabel;
            currentSection->platform = env.platform;
            currentSection->architecture = env.architecture;
            currentSection->toolchain = env.toolchain;
            currentSection->runtime = env.runtime;
            currentSection->executionLayer = env.executionLayer;
            currentSection->hostPlatform = env.hostPlatform;
            currentSection->coreCount = env.coreCount;
            currentSection->cpuModel = env.cpuModel;
        }

        auto history = currentSection->entries;

        // Get current timestamp
        auto now = std::time(nullptr);
        char dateStr[64];
        if (!FormatLocalTimestamp(dateStr, sizeof(dateStr), now)) {
            std::snprintf(dateStr, sizeof(dateStr), "%lld", static_cast<long long>(now));
        }

        const std::string currentDate = dateStr;

        if (history.empty()) {
            history.push_back(BuildTimingEntry(currentDate, timeMs, history));
            currentSection->entries = std::move(history);
            WriteTimingFile(testName, path, data);
            return;
        }

        const double lastMs = history.back().timeMs;
        const TimingEntry directEntry = BuildTimingEntry(currentDate, timeMs, history);

        if (!IsSignificantChange(timeMs, lastMs, directEntry.deltaFromLast)) {
            return;
        }

        const TimingPersistenceMode mode = GetTimingPersistenceMode();
        if (mode == TimingPersistenceMode::ProbeCandidate) {
            RegisterProbeTimingCandidate(testName, isSection, timeMs);
            return;
        }

        if (mode == TimingPersistenceMode::ValidateCandidate) {
            double firstSampleMs = 0.0;
            if (!GetValidationCandidateFirstSample(testName, isSection, &firstSampleMs)) {
                return;
            }

            const double averagedTimeMs = (firstSampleMs + timeMs) * 0.5;
            const TimingEntry averagedEntry = BuildTimingEntry(currentDate, averagedTimeMs, history);
            if (!IsSignificantChange(averagedTimeMs, lastMs, averagedEntry.deltaFromLast)) {
                return;
            }

            history.push_back(averagedEntry);

            // Keep only last 50 entries per test
            if (history.size() > 50) {
                history.erase(history.begin(), history.begin() + (history.size() - 50));
            }

            currentSection->entries = std::move(history);
            WriteTimingFile(testName, path, data);
            return;
        }

        history.push_back(directEntry);

        // Keep only last 50 entries per test
        if (history.size() > 50) {
            history.erase(history.begin(), history.begin() + (history.size() - 50));
        }

        currentSection->entries = std::move(history);
        WriteTimingFile(testName, path, data);
    }

    inline void PrintComparison(const char* testName, double timeMs, bool isSection = false) {
        auto history = LoadHistory(testName, isSection);
        if (history.empty()) return;

        double baseline = history[0].timeMs;
        double last = history.back().timeMs;

        // Avoid division by zero
        double deltaFirst = 0.0;
        if (baseline >= 0.001) {
            deltaFirst = ((timeMs - baseline) / baseline) * 100.0;
        }

        double deltaLast = 0.0;
        if (last >= 0.001) {
            deltaLast = ((timeMs - last) / last) * 100.0;
        }

        // Print comparison if we have history
        printf(" (baseline: %.6fs %+.1f%%, last: %.6fs %+.1f%%)",
               baseline / 1000.0, deltaFirst, last / 1000.0, deltaLast);
    }
}

// Global tracking for overall test suite timing
namespace TestTiming {
    using TimerClock = std::chrono::steady_clock;
    static_assert(TimerClock::is_steady, "Test timing requires a monotonic steady clock");

    static std::chrono::time_point<TimerClock> suiteStart;
    static bool suiteStarted = false;
    static int testCount = 0;
    static int totalTests = 0;
    
    inline void RecordSuiteStart() {
        if (!suiteStarted) {
            suiteStart = TimerClock::now();
            suiteStarted = true;
        }
    }
    
    inline int GetNextTestNumber() {
        return ++totalTests;
    }
    
    inline void RecordTestEnd() {
        testCount++;
    }
    
    inline void PrintSummary() {
        if (suiteStarted && testCount > 0) {
            const auto end = TimerClock::now();
            const double durationSeconds = std::chrono::duration<double>(end - suiteStart).count();
            std::cout << "\n========================================\n";
            std::cout << "Total: " << testCount << " tests in "
                      << std::fixed << std::setprecision(3) << durationSeconds << "s\n";
            std::cout << "========================================\n";
        }
    }
}

// Timer that prints on destruction
struct AutoTimer {
    const char* name;
    int testNumber;
    std::chrono::time_point<TestTiming::TimerClock> start;
    
    AutoTimer(const char* testName) : name(testName) {
        TestTiming::RecordSuiteStart();
        testNumber = TestTiming::GetNextTestNumber();
        PerformanceHistory::PrintTimingEnvironmentBanner();
        
        // Print start message with build type so user knows what's running
        const char* safeName = name ? name : "<null>";
        printf("[TEST %3d] %sRunning: %s...\n", testNumber, BUILD_TYPE_DISPLAY, safeName);
        fflush(stdout);
        
        start = TestTiming::TimerClock::now();
    }
    
    ~AutoTimer() {
        const auto end = TestTiming::TimerClock::now();
        
        TestTiming::RecordTestEnd();
        
        const double timeMs = std::chrono::duration<double, std::milli>(end - start).count();
        const char* safeName = name ? name : "<null>";
        
        // Always print timing (even for fast tests)
        printf("[TEST %3d] %9.6fs - %s", testNumber, timeMs / 1000.0, safeName);
        
        // Print performance history comparison
        PerformanceHistory::PrintComparison(safeName, timeMs, false);  // isSection=false
        printf("\n");
        
        // Save timing to history
        PerformanceHistory::SaveTiming(safeName, timeMs, false);  // isSection=false
        
        // Print summary after last test
        static bool summaryPrinted = false;
        if (!summaryPrinted) {
            std::atexit(TestTiming::PrintSummary);
            summaryPrinted = true;
        }
    }
};

// Simple macro that adds timing to TEST_CASE
#define START_TIMER(name) AutoTimer _auto_timer(name)

// Timer for sections (shows as "Test > Section")
struct SectionTimer {
    const char* testName;
    const char* sectionName;
    int testNumber;
    std::chrono::time_point<TestTiming::TimerClock> start;
    
    SectionTimer(const char* test, const char* section) : testName(test), sectionName(section) {
        testNumber = TestTiming::GetNextTestNumber();
        PerformanceHistory::PrintTimingEnvironmentBanner();
        
        // Print start message with nullptr safety
        const char* safeTest = testName ? testName : "<null>";
        const char* safeSection = sectionName ? sectionName : "<null>";
        printf("[SECT %3d] Running: %s > %s...\n", testNumber, safeTest, safeSection);
        fflush(stdout);
        
        start = TestTiming::TimerClock::now();
    }
    
    ~SectionTimer() {
        const auto end = TestTiming::TimerClock::now();
        
        TestTiming::RecordTestEnd();
        
        const double timeMs = std::chrono::duration<double, std::milli>(end - start).count();
        const char* safeTest = testName ? testName : "<null>";
        const char* safeSection = sectionName ? sectionName : "<null>";
        std::string fullName = std::string(safeTest) + " > " + safeSection;
        
        printf("[SECT %3d] %9.6fs - %s", testNumber, timeMs / 1000.0, fullName.c_str());
        
        // Print performance history comparison
        PerformanceHistory::PrintComparison(fullName.c_str(), timeMs, true);  // isSection=true
        printf("\n");
        
        // Save timing to history
        PerformanceHistory::SaveTiming(fullName.c_str(), timeMs, true);  // isSection=true
    }
};

// Wrapper for SECTION that adds timing
// Uses __LINE__ to create unique variable names for each section
#define TIMED_SECTION_CONCAT(a, b) a##b
#define TIMED_SECTION_UNIQUE(line) TIMED_SECTION_CONCAT(_section_timer_, line)
#define TIMED_SECTION(testName, sectionName) \
    SECTION(sectionName); \
    SectionTimer TIMED_SECTION_UNIQUE(__LINE__)(testName, sectionName); \
    if (true)
