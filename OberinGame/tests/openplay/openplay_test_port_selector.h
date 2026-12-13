#pragma once

#include <cstdint>
#include <cstdlib>
#include <functional>
#include <string>

namespace openplay::tests
{

constexpr int kDefaultPortAttempts = 12;
constexpr int kMinimumPortAttempts = 1;
constexpr int kMaximumPortAttempts = 64;

constexpr std::uint16_t kPortRangeStart = 42000;
constexpr std::uint32_t kPortRangeSize = 20000; // 42000-61999 inclusive.
constexpr std::uint32_t kPortStride = 7919; // Coprime with kPortRangeSize.

inline std::uint64_t MixSeed(std::uint64_t seed, std::uint64_t value)
{
    seed ^= value + 0x9e3779b97f4a7c15ULL + (seed << 6) + (seed >> 2);
    return seed;
}

inline std::uint64_t HashCString(const char* value)
{
    if (value == nullptr || *value == '\0')
    {
        return 0;
    }

    return static_cast<std::uint64_t>(std::hash<std::string>{}(std::string(value)));
}

inline std::string ReadEnvValue(const char* name)
{
    if (name == nullptr || *name == '\0')
    {
        return {};
    }

#if defined(_WIN32)
    char* value = nullptr;
    std::size_t value_len = 0;
    const errno_t err = _dupenv_s(&value, &value_len, name);
    if (err != 0 || value == nullptr || value_len == 0)
    {
        std::free(value);
        return {};
    }

    std::string out(value);
    std::free(value);
    return out;
#else
    const char* value = std::getenv(name);
    return value == nullptr ? std::string() : std::string(value);
#endif
}

inline int PortAttemptLimit()
{
    const std::string raw = ReadEnvValue("OBERIN_OPENPLAY_PORT_ATTEMPTS");
    if (raw.empty())
    {
        return kDefaultPortAttempts;
    }

    char* parse_end = nullptr;
    const char* raw_cstr = raw.c_str();
    const long parsed = std::strtol(raw_cstr, &parse_end, 10);
    if (parse_end == raw_cstr
        || *parse_end != '\0'
        || parsed < kMinimumPortAttempts
        || parsed > kMaximumPortAttempts)
    {
        return kDefaultPortAttempts;
    }

    return static_cast<int>(parsed);
}

inline std::uint64_t BuildPortSeed(const char* scenario_tag)
{
    std::uint64_t seed = 0x4F424552494E504FULL; // "OBERINPO"
    seed = MixSeed(seed, HashCString(scenario_tag));
    const std::string port_namespace = ReadEnvValue("OBERIN_OPENPLAY_PORT_NAMESPACE");
    seed = MixSeed(seed, HashCString(port_namespace.c_str()));
    const std::string github_run_id = ReadEnvValue("GITHUB_RUN_ID");
    const std::string github_run_attempt = ReadEnvValue("GITHUB_RUN_ATTEMPT");
    const std::string github_job = ReadEnvValue("GITHUB_JOB");
    seed = MixSeed(seed, HashCString(github_run_id.c_str()));
    seed = MixSeed(seed, HashCString(github_run_attempt.c_str()));
    seed = MixSeed(seed, HashCString(github_job.c_str()));
    return seed;
}

inline std::uint16_t PortForAttempt(std::uint64_t seed, int attempt_index)
{
    const std::uint64_t offset = (seed + static_cast<std::uint64_t>(attempt_index) * kPortStride) % kPortRangeSize;
    return static_cast<std::uint16_t>(kPortRangeStart + offset);
}

} // namespace openplay::tests
