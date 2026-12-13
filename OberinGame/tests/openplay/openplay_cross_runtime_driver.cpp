#include "OpenPlay.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <sstream>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>

// Direct OpenPlay process harness used by CI/scripts to validate transport parity
// without Oberin runtime/UI coupling. Keep scenario behavior deterministic and
// exit conditions explicit because these binaries are used as reliability gates.

namespace
{
constexpr NSpGameID kOpenPlayCrossRuntimeGameID = static_cast<NSpGameID>(0x6F435252); // 'oCRR'
constexpr NMSInt32 kClientToHostWhat = static_cast<NMSInt32>(0x4F503201); // 'OP2' + 0x01
constexpr NMSInt32 kHostToClientWhat = static_cast<NMSInt32>(0x4F503202); // 'OP2' + 0x02
constexpr NMSInt32 kClientAckWhat = static_cast<NMSInt32>(0x4F503203); // 'OP2' + 0x03
constexpr NMSInt32 kLatencyRequestWhat = static_cast<NMSInt32>(0x4F503211); // 'OP2' + 0x11
constexpr NMSInt32 kLatencyEchoWhat = static_cast<NMSInt32>(0x4F503212); // 'OP2' + 0x12
constexpr NMSInt32 kLatencyDoneWhat = static_cast<NMSInt32>(0x4F503213); // 'OP2' + 0x13
constexpr NMUInt32 kClientNonce = 0xC001CAFEu;
constexpr NMUInt32 kHostNonce = 0xFACEB00Cu;
constexpr NMUInt32 kLatencyNonce = 0xA11A7E00u;
constexpr int kDefaultTimeoutMs = 12000;
constexpr std::chrono::milliseconds kOpenPlayPumpInterval(2);
constexpr int kMaxTimeoutMs = 300000;
constexpr int kDefaultLatencyPayloadBytes = 32;
constexpr int kDefaultLatencyMessageCount = 500;
constexpr int kDefaultLatencyInflight = 1;
constexpr bool kDefaultLatencyVerifyPayload = true;
constexpr int kMaxLatencyPayloadBytes = 8 * 1024 * 1024;
constexpr int kMaxLatencyMessageCount = 50000;
constexpr int kMaxLatencyInflight = 4096;
constexpr const char* kCrossRuntimePingText = "cross-runtime-ping";
constexpr const char* kCrossRuntimePongText = "cross-runtime-pong";
constexpr const char* kCrossRuntimeAckText = "cross-runtime-ack";
constexpr const char* kRouteRequestPrefix = "route-request:";
constexpr const char* kRouteDirectPrefix = "route-direct:";
constexpr const char* kRouteBroadcastPrefix = "route-broadcast:";
constexpr const char* kRouteAckPrefix = "route-ack:";
constexpr std::size_t kMaxRouteTokenLength = 20;

struct TestWireMessage
{
    NSpMessageHeader header;
    NMUInt32 nonce;
    char text[48];
};

struct LatencyWirePrefix
{
    NSpMessageHeader header;
    NMUInt32 nonce;
    NMUInt32 sequence;
};

struct SessionResources
{
    NSpProtocolListReference protocol_list = nullptr;
    NSpAddressReference client_address = nullptr;
    NSpGameReference game = nullptr;
};

enum class Mode
{
    Server,
    Client,
};

struct Options
{
    Mode mode = Mode::Server;
    bool mode_explicit = false;
    std::string host = "127.0.0.1";
    std::uint16_t port = 0;
    int timeout_ms = kDefaultTimeoutMs;
    int required_clients = 1;
    bool require_join_events = false;
    bool require_route_acks = false;
    bool require_route_assertions = false;
    std::string route_token = "client-route";
    bool latency_benchmark = false;
    int latency_payload_bytes = kDefaultLatencyPayloadBytes;
    int latency_message_count = kDefaultLatencyMessageCount;
    int latency_inflight = kDefaultLatencyInflight;
    bool latency_verify_payload = kDefaultLatencyVerifyPayload;
    bool exit_on_complete = true;
};

struct LatencySummary
{
    int payload_bytes = 0;
    int message_count = 0;
    int inflight = 0;
    int64_t min_us = 0;
    double avg_us = 0.0;
    int64_t p50_us = 0;
    int64_t p90_us = 0;
    int64_t p95_us = 0;
    int64_t p99_us = 0;
    int64_t max_us = 0;
    int64_t total_us = 0;
    double messages_per_sec = 0.0;
    double app_bytes_per_sec = 0.0;
    int64_t send_min_us = 0;
    double send_avg_us = 0.0;
    int64_t send_p50_us = 0;
    int64_t send_p90_us = 0;
    int64_t send_p95_us = 0;
    int64_t send_p99_us = 0;
    int64_t send_max_us = 0;
    int64_t send_total_us = 0;
};

std::array<unsigned char, kNSpStr32Len> MakePascal32(const char* input)
{
    std::array<unsigned char, kNSpStr32Len> out{};
    const std::size_t len = std::min<std::size_t>(std::strlen(input), kNSpStr32Len - 1);
    out[0] = static_cast<unsigned char>(len);
    if (len > 0)
    {
        std::memcpy(out.data() + 1, input, len);
    }
    return out;
}

std::size_t BoundedLength(const char* text, std::size_t max_len)
{
    std::size_t len = 0;
    while (len < max_len && text[len] != '\0')
    {
        ++len;
    }
    return len;
}

bool StartsWith(const std::string& value, const char* prefix)
{
    if (prefix == nullptr)
    {
        return false;
    }
    const std::string prefix_text(prefix);
    return value.size() >= prefix_text.size() && value.compare(0, prefix_text.size(), prefix_text) == 0;
}

bool IsValidRouteToken(const std::string& token)
{
    if (token.empty() || token.size() > kMaxRouteTokenLength)
    {
        return false;
    }

    for (const char c : token)
    {
        const bool valid = (c >= 'a' && c <= 'z')
            || (c >= 'A' && c <= 'Z')
            || (c >= '0' && c <= '9')
            || c == '_'
            || c == '-';
        if (!valid)
        {
            return false;
        }
    }
    return true;
}

std::string ExtractRouteToken(const std::string& payload, const char* prefix)
{
    if (!StartsWith(payload, prefix))
    {
        return {};
    }

    const std::string token = payload.substr(std::strlen(prefix));
    if (!IsValidRouteToken(token))
    {
        return {};
    }
    return token;
}

bool BroadcastContainsToken(const std::string& payload, const std::string& token)
{
    if (!StartsWith(payload, kRouteBroadcastPrefix) || !IsValidRouteToken(token))
    {
        return false;
    }

    const std::string list = payload.substr(std::strlen(kRouteBroadcastPrefix));
    if (list.empty())
    {
        return false;
    }

    std::size_t start = 0;
    while (start <= list.size())
    {
        const std::size_t end = list.find(',', start);
        const std::size_t length = (end == std::string::npos) ? (list.size() - start) : (end - start);
        const std::string candidate = list.substr(start, length);
        if (candidate == token)
        {
            return true;
        }
        if (end == std::string::npos)
        {
            break;
        }
        start = end + 1;
    }
    return false;
}

std::string DescribePlayerSet(const std::unordered_set<NSpPlayerID>& players)
{
    std::vector<NSpPlayerID> sorted(players.begin(), players.end());
    std::sort(sorted.begin(), sorted.end());

    std::ostringstream stream;
    stream << "[";
    for (std::size_t i = 0; i < sorted.size(); ++i)
    {
        if (i > 0)
        {
            stream << ",";
        }
        stream << sorted[i];
    }
    stream << "]";
    return stream.str();
}

bool ParseBoundedPositiveInt(const std::string& value, int min_value, int max_value, int& out_value)
{
    if (value.empty())
    {
        return false;
    }

    long parsed = 0;
    try
    {
        std::size_t consumed = 0;
        parsed = std::stol(value, &consumed, 10);
        if (consumed != value.size())
        {
            return false;
        }
    }
    catch (...)
    {
        return false;
    }

    if (parsed < min_value || parsed > max_value)
    {
        return false;
    }

    out_value = static_cast<int>(parsed);
    return true;
}

std::vector<std::uint8_t> BuildLatencyWireMessage(NMSInt32 what,
                                                  NSpPlayerID to,
                                                  NMUInt32 sequence,
                                                  std::size_t payload_bytes)
{
    std::vector<std::uint8_t> wire(sizeof(LatencyWirePrefix) + payload_bytes, 0);
    auto* prefix = reinterpret_cast<LatencyWirePrefix*>(wire.data());
    NSpClearMessageHeader(&prefix->header);
    prefix->header.what = what;
    prefix->header.to = to;
    prefix->header.messageLen = static_cast<NMUInt32>(wire.size());
    prefix->nonce = kLatencyNonce;
    prefix->sequence = sequence;

    for (std::size_t i = 0; i < payload_bytes; ++i)
    {
        wire[sizeof(LatencyWirePrefix) + i] = static_cast<std::uint8_t>((sequence + static_cast<NMUInt32>(i)) & 0xFFu);
    }

    return wire;
}

bool ParseLatencyWireMessage(const NSpMessageHeader* message,
                             NMUInt32* out_sequence,
                             NMUInt32* out_payload_bytes)
{
    if (message == nullptr || message->messageLen < sizeof(LatencyWirePrefix))
    {
        return false;
    }

    const auto* prefix = reinterpret_cast<const LatencyWirePrefix*>(message);
    if (prefix->nonce != kLatencyNonce)
    {
        return false;
    }

    if (out_sequence != nullptr)
    {
        *out_sequence = prefix->sequence;
    }
    if (out_payload_bytes != nullptr)
    {
        *out_payload_bytes = message->messageLen - static_cast<NMUInt32>(sizeof(LatencyWirePrefix));
    }
    return true;
}

bool ValidateLatencyPayloadPattern(const NSpMessageHeader* message, NMUInt32 sequence)
{
    if (message == nullptr || message->messageLen < sizeof(LatencyWirePrefix))
    {
        return false;
    }

    const auto* payload = reinterpret_cast<const std::uint8_t*>(message) + sizeof(LatencyWirePrefix);
    const std::size_t payload_bytes = static_cast<std::size_t>(message->messageLen) - sizeof(LatencyWirePrefix);
    for (std::size_t i = 0; i < payload_bytes; ++i)
    {
        const std::uint8_t expected = static_cast<std::uint8_t>((sequence + static_cast<NMUInt32>(i)) & 0xFFu);
        if (payload[i] != expected)
        {
            return false;
        }
    }
    return true;
}

int64_t PercentileFromSortedSamples(const std::vector<int64_t>& sorted, double percentile)
{
    if (sorted.empty())
    {
        return 0;
    }

    const double clamped = std::clamp(percentile, 0.0, 1.0);
    const std::size_t index = static_cast<std::size_t>(std::llround(clamped * static_cast<double>(sorted.size() - 1)));
    return sorted[index];
}

LatencySummary SummarizeLatencySamples(const std::vector<int64_t>& samples,
                                       const std::vector<int64_t>& send_samples,
                                       int payload_bytes,
                                       int inflight,
                                       int64_t total_us)
{
    LatencySummary summary{};
    summary.payload_bytes = payload_bytes;
    summary.message_count = static_cast<int>(samples.size());
    summary.inflight = inflight;
    summary.total_us = total_us;

    if (samples.empty())
    {
        return summary;
    }

    std::vector<int64_t> sorted(samples.begin(), samples.end());
    std::sort(sorted.begin(), sorted.end());

    summary.min_us = sorted.front();
    summary.max_us = sorted.back();
    const auto total_sample_us = std::accumulate(sorted.begin(), sorted.end(), int64_t{0});
    summary.avg_us = static_cast<double>(total_sample_us) / static_cast<double>(sorted.size());
    summary.p50_us = PercentileFromSortedSamples(sorted, 0.50);
    summary.p90_us = PercentileFromSortedSamples(sorted, 0.90);
    summary.p95_us = PercentileFromSortedSamples(sorted, 0.95);
    summary.p99_us = PercentileFromSortedSamples(sorted, 0.99);

    if (total_us > 0)
    {
        const double seconds = static_cast<double>(total_us) / 1'000'000.0;
        summary.messages_per_sec = static_cast<double>(summary.message_count) / seconds;
        summary.app_bytes_per_sec = static_cast<double>(summary.message_count * payload_bytes) / seconds;
    }

    if (!send_samples.empty())
    {
        std::vector<int64_t> sorted_send(send_samples.begin(), send_samples.end());
        std::sort(sorted_send.begin(), sorted_send.end());
        summary.send_min_us = sorted_send.front();
        summary.send_max_us = sorted_send.back();
        summary.send_total_us = std::accumulate(sorted_send.begin(), sorted_send.end(), int64_t{0});
        summary.send_avg_us = static_cast<double>(summary.send_total_us) / static_cast<double>(sorted_send.size());
        summary.send_p50_us = PercentileFromSortedSamples(sorted_send, 0.50);
        summary.send_p90_us = PercentileFromSortedSamples(sorted_send, 0.90);
        summary.send_p95_us = PercentileFromSortedSamples(sorted_send, 0.95);
        summary.send_p99_us = PercentileFromSortedSamples(sorted_send, 0.99);
    }

    return summary;
}

std::string SerializeLatencySummaryJson(const char* runtime,
                                        const char* transport,
                                        const LatencySummary& summary)
{
    std::ostringstream stream;
    stream << std::fixed << std::setprecision(3);
    stream << "{"
           << "\"runtime\":\"" << runtime << "\","
           << "\"transport\":\"" << transport << "\","
           << "\"payloadBytes\":" << summary.payload_bytes << ","
           << "\"messageCount\":" << summary.message_count << ","
           << "\"inflight\":" << summary.inflight << ","
           << "\"minUs\":" << summary.min_us << ","
           << "\"avgUs\":" << summary.avg_us << ","
           << "\"p50Us\":" << summary.p50_us << ","
           << "\"p90Us\":" << summary.p90_us << ","
           << "\"p95Us\":" << summary.p95_us << ","
           << "\"p99Us\":" << summary.p99_us << ","
           << "\"maxUs\":" << summary.max_us << ","
           << "\"totalUs\":" << summary.total_us << ","
           << "\"messagesPerSec\":" << summary.messages_per_sec << ","
           << "\"appBytesPerSec\":" << summary.app_bytes_per_sec << ","
           << "\"sendMinUs\":" << summary.send_min_us << ","
           << "\"sendAvgUs\":" << summary.send_avg_us << ","
           << "\"sendP50Us\":" << summary.send_p50_us << ","
           << "\"sendP90Us\":" << summary.send_p90_us << ","
           << "\"sendP95Us\":" << summary.send_p95_us << ","
           << "\"sendP99Us\":" << summary.send_p99_us << ","
           << "\"sendMaxUs\":" << summary.send_max_us << ","
           << "\"sendTotalUs\":" << summary.send_total_us
           << "}";
    return stream.str();
}

void PrintUsage(const char* argv0)
{
    std::cerr
        << "Usage: " << argv0
        << " --mode <server|client> --port <1-65535> [--host <ip-or-hostname>] [--timeout-ms <positive-int>]"
        << " [--required-clients <1-8>] [--require-join-events <0|1>] [--require-route-acks <0|1>]"
        << " [--require-route-assertions <0|1>] [--route-token <[A-Za-z0-9_-]{1,20}>]"
        << " [--latency-benchmark <0|1>] [--latency-payload-bytes <1-" << kMaxLatencyPayloadBytes << ">]"
        << " [--latency-message-count <1-50000>] [--latency-inflight <1-4096>]"
        << " [--latency-verify-payload <0|1>] [--exit-on-complete <0|1>]\n"
        << "Examples:\n"
        << "  " << argv0 << " --mode server --port 44777\n"
        << "  " << argv0 << " --mode client --host 127.0.0.1 --port 44777\n"
        << "  " << argv0 << " --mode client --host 127.0.0.1 --port 44777"
        << " --latency-benchmark 1 --latency-payload-bytes 32 --latency-message-count 4000 --latency-inflight 64"
        << " --latency-verify-payload 0\n";
}

void ExitSuccessfullyIfRequested(const Options& options)
{
    if (!options.exit_on_complete)
    {
        return;
    }

    // This binary is orchestration-first (CI/local process harness), not an
    // end-user runtime. Fast success-exit avoids known platform teardown stalls
    // after all assertions already passed.
    std::this_thread::sleep_for(std::chrono::milliseconds(120));
    std::cout.flush();
    std::cerr.flush();
    std::fflush(nullptr);
    std::_Exit(0);
}

bool ParsePort(const std::string& value, std::uint16_t& out_port)
{
    if (value.empty())
    {
        return false;
    }

    unsigned long parsed = 0;
    try
    {
        std::size_t consumed = 0;
        parsed = std::stoul(value, &consumed, 10);
        if (consumed != value.size())
        {
            return false;
        }
    }
    catch (...)
    {
        return false;
    }

    if (parsed == 0 || parsed > 65535)
    {
        return false;
    }

    out_port = static_cast<std::uint16_t>(parsed);
    return true;
}

bool ParseTimeoutMs(const std::string& value, int& out_timeout)
{
    if (value.empty())
    {
        return false;
    }

    long parsed = 0;
    try
    {
        std::size_t consumed = 0;
        parsed = std::stol(value, &consumed, 10);
        if (consumed != value.size())
        {
            return false;
        }
    }
    catch (...)
    {
        return false;
    }

    if (parsed <= 0 || parsed > kMaxTimeoutMs)
    {
        return false;
    }

    out_timeout = static_cast<int>(parsed);
    return true;
}

bool ParseRequiredClients(const std::string& value, int& out_required_clients)
{
    return ParseBoundedPositiveInt(value, 1, 8, out_required_clients);
}

bool ParseBoolean0Or1(const std::string& value, bool& out_value)
{
    if (value == "0")
    {
        out_value = false;
        return true;
    }
    if (value == "1")
    {
        out_value = true;
        return true;
    }
    return false;
}

bool ParseArgs(int argc, char** argv, Options& options)
{
    for (int i = 1; i < argc; ++i)
    {
        const std::string arg = argv[i];
        auto require_value = [&](const char* flag) -> const char* {
            if (i + 1 >= argc)
            {
                std::cerr << "Missing value for " << flag << "\n";
                return nullptr;
            }
            return argv[++i];
        };

        if (arg == "--mode")
        {
            const char* value = require_value("--mode");
            if (value == nullptr)
            {
                return false;
            }

            const std::string mode_value(value);
            if (mode_value == "server")
            {
                options.mode = Mode::Server;
            }
            else if (mode_value == "client")
            {
                options.mode = Mode::Client;
            }
            else
            {
                std::cerr << "Unsupported mode '" << mode_value << "'\n";
                return false;
            }

            options.mode_explicit = true;
        }
        else if (arg == "--host")
        {
            const char* value = require_value("--host");
            if (value == nullptr)
            {
                return false;
            }
            options.host = value;
        }
        else if (arg == "--port")
        {
            const char* value = require_value("--port");
            if (value == nullptr)
            {
                return false;
            }
            if (!ParsePort(value, options.port))
            {
                std::cerr << "Invalid --port value '" << value << "'\n";
                return false;
            }
        }
        else if (arg == "--timeout-ms")
        {
            const char* value = require_value("--timeout-ms");
            if (value == nullptr)
            {
                return false;
            }
            if (!ParseTimeoutMs(value, options.timeout_ms))
            {
                std::cerr << "Invalid --timeout-ms value '" << value << "' (expected 1.." << kMaxTimeoutMs << ")\n";
                return false;
            }
        }
        else if (arg == "--required-clients")
        {
            const char* value = require_value("--required-clients");
            if (value == nullptr)
            {
                return false;
            }
            if (!ParseRequiredClients(value, options.required_clients))
            {
                std::cerr << "Invalid --required-clients value '" << value << "' (expected 1..8)\n";
                return false;
            }
        }
        else if (arg == "--require-join-events")
        {
            const char* value = require_value("--require-join-events");
            if (value == nullptr)
            {
                return false;
            }
            if (!ParseBoolean0Or1(value, options.require_join_events))
            {
                std::cerr << "Invalid --require-join-events value '" << value << "' (expected 0 or 1)\n";
                return false;
            }
        }
        else if (arg == "--require-route-acks")
        {
            const char* value = require_value("--require-route-acks");
            if (value == nullptr)
            {
                return false;
            }
            if (!ParseBoolean0Or1(value, options.require_route_acks))
            {
                std::cerr << "Invalid --require-route-acks value '" << value << "' (expected 0 or 1)\n";
                return false;
            }
        }
        else if (arg == "--require-route-assertions")
        {
            const char* value = require_value("--require-route-assertions");
            if (value == nullptr)
            {
                return false;
            }
            if (!ParseBoolean0Or1(value, options.require_route_assertions))
            {
                std::cerr << "Invalid --require-route-assertions value '" << value << "' (expected 0 or 1)\n";
                return false;
            }
        }
        else if (arg == "--route-token")
        {
            const char* value = require_value("--route-token");
            if (value == nullptr)
            {
                return false;
            }
            options.route_token = value;
            if (!IsValidRouteToken(options.route_token))
            {
                std::cerr << "Invalid --route-token value '" << options.route_token
                          << "' (expected 1-20 chars matching [A-Za-z0-9_-])\n";
                return false;
            }
        }
        else if (arg == "--latency-benchmark")
        {
            const char* value = require_value("--latency-benchmark");
            if (value == nullptr)
            {
                return false;
            }
            if (!ParseBoolean0Or1(value, options.latency_benchmark))
            {
                std::cerr << "Invalid --latency-benchmark value '" << value << "' (expected 0 or 1)\n";
                return false;
            }
        }
        else if (arg == "--latency-payload-bytes")
        {
            const char* value = require_value("--latency-payload-bytes");
            if (value == nullptr)
            {
                return false;
            }
            if (!ParseBoundedPositiveInt(value, 1, kMaxLatencyPayloadBytes, options.latency_payload_bytes))
            {
                std::cerr << "Invalid --latency-payload-bytes value '" << value
                          << "' (expected 1.." << kMaxLatencyPayloadBytes << ")\n";
                return false;
            }
        }
        else if (arg == "--latency-message-count")
        {
            const char* value = require_value("--latency-message-count");
            if (value == nullptr)
            {
                return false;
            }
            if (!ParseBoundedPositiveInt(value, 1, kMaxLatencyMessageCount, options.latency_message_count))
            {
                std::cerr << "Invalid --latency-message-count value '" << value
                          << "' (expected 1.." << kMaxLatencyMessageCount << ")\n";
                return false;
            }
        }
        else if (arg == "--latency-inflight")
        {
            const char* value = require_value("--latency-inflight");
            if (value == nullptr)
            {
                return false;
            }
            if (!ParseBoundedPositiveInt(value, 1, kMaxLatencyInflight, options.latency_inflight))
            {
                std::cerr << "Invalid --latency-inflight value '" << value
                          << "' (expected 1.." << kMaxLatencyInflight << ")\n";
                return false;
            }
        }
        else if (arg == "--latency-verify-payload")
        {
            const char* value = require_value("--latency-verify-payload");
            if (value == nullptr)
            {
                return false;
            }
            if (!ParseBoolean0Or1(value, options.latency_verify_payload))
            {
                std::cerr << "Invalid --latency-verify-payload value '" << value << "' (expected 0 or 1)\n";
                return false;
            }
        }
        else if (arg == "--exit-on-complete")
        {
            const char* value = require_value("--exit-on-complete");
            if (value == nullptr)
            {
                return false;
            }
            if (!ParseBoolean0Or1(value, options.exit_on_complete))
            {
                std::cerr << "Invalid --exit-on-complete value '" << value << "' (expected 0 or 1)\n";
                return false;
            }
        }
        else if (arg == "--help" || arg == "-h")
        {
            PrintUsage(argv[0]);
            return false;
        }
        else
        {
            std::cerr << "Unknown argument: " << arg << "\n";
            return false;
        }
    }

    if (!options.mode_explicit)
    {
        std::cerr << "--mode is required\n";
        return false;
    }
    if (options.port == 0)
    {
        std::cerr << "--port is required\n";
        return false;
    }
    if (!options.latency_benchmark
        && (options.latency_payload_bytes != kDefaultLatencyPayloadBytes
            || options.latency_message_count != kDefaultLatencyMessageCount
            || options.latency_inflight != kDefaultLatencyInflight
            || options.latency_verify_payload != kDefaultLatencyVerifyPayload))
    {
        std::cerr << "--latency-* options (including --latency-verify-payload) require --latency-benchmark 1\n";
        return false;
    }
    if (options.latency_inflight > options.latency_message_count)
    {
        std::cerr << "--latency-inflight must be <= --latency-message-count\n";
        return false;
    }

    return true;
}

NMErr EnsureNSpInitialized()
{
    static bool initialized = false;
    static NMErr init_result = kNMNoError;

    if (!initialized)
    {
        init_result = NSpInitialize(0, 0, 0, kOpenPlayCrossRuntimeGameID, 5000);
        if (init_result == kNSpAlreadyInitializedErr)
        {
            init_result = kNMNoError;
        }
        initialized = true;
    }

    return init_result;
}

void DisposeAddress(NSpAddressReference* address)
{
    if (address != nullptr && *address != nullptr)
    {
        NSpReleaseAddressReference(*address);
        *address = nullptr;
    }
}

void DisposeGame(NSpGameReference* game)
{
    if (game != nullptr && *game != nullptr)
    {
        (void) NSpGame_Dispose(*game, kNSpGameFlag_ForceTerminateGame);
        *game = nullptr;
    }
}

void DisposeProtocolList(NSpProtocolListReference* protocol_list)
{
    if (protocol_list == nullptr || *protocol_list == nullptr)
    {
        return;
    }

    NMUInt32 count = NSpProtocolList_GetCount(*protocol_list);
    while (count > 0)
    {
        --count;
        NSpProtocolReference protocol = NSpProtocolList_GetIndexedRef(*protocol_list, count);
        (void) NSpProtocolList_RemoveIndexed(*protocol_list, count);
        if (protocol != nullptr)
        {
            NSpProtocol_Dispose(protocol);
        }
    }

    NSpProtocolList_Dispose(*protocol_list);
    *protocol_list = nullptr;
}

void CleanupSession(SessionResources& session)
{
    DisposeGame(&session.game);
    DisposeAddress(&session.client_address);
    DisposeProtocolList(&session.protocol_list);
}

class SessionCleanupGuard
{
public:
    explicit SessionCleanupGuard(SessionResources& session)
        : session_(session)
    {
    }

    ~SessionCleanupGuard()
    {
        CleanupSession(session_);
    }

private:
    SessionResources& session_;
};

void EmitHarnessEvent(const char* event, const char* tag)
{
    if (event == nullptr || tag == nullptr)
    {
        return;
    }
    std::cout << "OPENPLAY_IPC_EVENT " << event << ":" << tag << "\n";
    std::cout.flush();
}

void PrepareWireMessage(TestWireMessage& message,
                        NMSInt32 what,
                        NSpPlayerID to,
                        NMUInt32 nonce,
                        const char* text)
{
    std::memset(&message, 0, sizeof(message));
    NSpClearMessageHeader(&message.header);
    message.header.what = what;
    message.header.to = to;
    message.header.messageLen = static_cast<NMUInt32>(sizeof(message));
    message.nonce = nonce;
    const std::size_t text_len = std::min<std::size_t>(std::strlen(text), sizeof(message.text) - 1);
    if (text_len > 0)
    {
        std::memcpy(message.text, text, text_len);
    }
    message.text[text_len] = '\0';
}

bool RunServer(const Options& options)
{
    // Keep handshake and latency benchmark handling in one poll loop so benchmark
    // runs measure the same OpenPlay session lifecycle path used by parity checks.
    const NMErr init_status = EnsureNSpInitialized();
    if (init_status != kNMNoError)
    {
        std::cerr << "NSpInitialize failed with " << init_status << "\n";
        return false;
    }

    NSpSetConnectTimeout(10);

    SessionResources session;
    SessionCleanupGuard session_cleanup(session);
    auto fail = [&](const std::string& reason) -> bool {
        std::cerr << reason << "\n";
        return false;
    };

    NMErr err = NSpProtocolList_New(nullptr, &session.protocol_list);
    if (err != kNMNoError)
    {
        return fail("NSpProtocolList_New failed with " + std::to_string(err));
    }

    NSpProtocolReference ip_protocol = NSpProtocol_CreateIP(options.port, 0, 0);
    if (ip_protocol == nullptr)
    {
        return fail("NSpProtocol_CreateIP returned null");
    }

    err = NSpProtocolList_Append(session.protocol_list, ip_protocol);
    if (err != kNMNoError)
    {
        NSpProtocol_Dispose(ip_protocol);
        return fail("NSpProtocolList_Append failed with " + std::to_string(err));
    }

    const auto game_name = MakePascal32("openplay-cross-runtime");
    const auto password = MakePascal32("password");
    const auto host_name = MakePascal32("host");

    err = NSpGame_Host(
        &session.game,
        session.protocol_list,
        8,
        game_name.data(),
        password.data(),
        host_name.data(),
        0,
        kNSpClientServer,
        0);
    if (err != kNMNoError)
    {
        return fail("NSpGame_Host failed with " + std::to_string(err));
    }
    EmitHarnessEvent("ready", "listener");

    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(options.timeout_ms);

    std::unordered_set<NSpPlayerID> joined_players;
    std::unordered_set<NSpPlayerID> pinged_players;
    std::unordered_set<NSpPlayerID> acked_players;
    std::unordered_set<NSpPlayerID> route_requested_players;
    std::unordered_set<NSpPlayerID> route_acked_players;
    std::unordered_set<NSpPlayerID> benchmark_done_players;
    int benchmark_echo_samples = 0;
    bool handshake_announced = false;

    auto send_host_message = [&](NSpPlayerID to, const std::string& payload) -> bool {
        TestWireMessage response{};
        PrepareWireMessage(response, kHostToClientWhat, to, kHostNonce, payload.c_str());
        err = NSpMessage_Send(session.game, &response.header, kNSpSendFlag_Registered);
        if (err != kNMNoError)
        {
            return false;
        }
        return true;
    };

    while (std::chrono::steady_clock::now() < deadline)
    {
        bool made_progress = false;
        while (NSpMessageHeader* message = NSpMessage_Get(session.game))
        {
            switch (message->what)
            {
                case kNSpPlayerJoined:
                    if (message->messageLen >= sizeof(NSpPlayerJoinedMessage))
                    {
                        const auto* joined = reinterpret_cast<const NSpPlayerJoinedMessage*>(message);
                        // kNSpPlayerJoined originates from the master endpoint; use payload
                        // playerInfo.id (joined player) instead of header.from for counting.
                        if (joined->playerInfo.id > kNSpHostID)
                        {
                            joined_players.insert(joined->playerInfo.id);
                        }
                    }
                    else if (message->from > kNSpHostID)
                    {
                        joined_players.insert(message->from);
                    }
                    break;
                case kNSpError:
                    if (message->messageLen >= sizeof(NSpErrorMessage))
                    {
                        const auto* error_message = reinterpret_cast<const NSpErrorMessage*>(message);
                        std::cerr << "Server received kNSpError with code " << error_message->error << "\n";
                    }
                    else
                    {
                        std::cerr << "Server received malformed kNSpError" << "\n";
                    }
                    break;
                case kClientToHostWhat:
                    if (message->messageLen >= sizeof(TestWireMessage))
                    {
                        const auto* wire = reinterpret_cast<const TestWireMessage*>(message);
                        const std::string text(wire->text, BoundedLength(wire->text, sizeof(wire->text)));
                        if (wire->nonce == kClientNonce && text == kCrossRuntimePingText)
                        {
                            pinged_players.insert(message->from);
                            if (!send_host_message(message->from, kCrossRuntimePongText))
                            {
                                NSpMessage_Release(session.game, message);
                                return fail("NSpMessage_Send(server->client) failed with " + std::to_string(err));
                            }
                        }
                        else if (wire->nonce == kClientNonce)
                        {
                            const std::string route_token = ExtractRouteToken(text, kRouteRequestPrefix);
                            if (!route_token.empty())
                            {
                                route_requested_players.insert(message->from);

                                const std::string direct_payload = std::string(kRouteDirectPrefix) + route_token;
                                if (!send_host_message(message->from, direct_payload))
                                {
                                    NSpMessage_Release(session.game, message);
                                    return fail("NSpMessage_Send(server->client route direct) failed with " + std::to_string(err));
                                }

                                const std::string broadcast_payload = std::string(kRouteBroadcastPrefix) + route_token;
                                if (!send_host_message(kNSpAllPlayers, broadcast_payload))
                                {
                                    NSpMessage_Release(session.game, message);
                                    return fail("NSpMessage_Send(server->all route broadcast) failed with " + std::to_string(err));
                                }
                            }
                        }
                    }
                    break;
                case kLatencyRequestWhat:
                    if (options.latency_benchmark && message->from > kNSpHostID)
                    {
                        NMUInt32 latency_sequence = 0;
                        NMUInt32 latency_payload_bytes = 0;
                        if (!ParseLatencyWireMessage(message, &latency_sequence, &latency_payload_bytes))
                        {
                            NSpMessage_Release(session.game, message);
                            return fail("Server received malformed latency request payload");
                        }

                        if (latency_payload_bytes != static_cast<NMUInt32>(options.latency_payload_bytes))
                        {
                            NSpMessage_Release(session.game, message);
                            return fail("Server latency payload size mismatch expected="
                                + std::to_string(options.latency_payload_bytes)
                                + " got="
                                + std::to_string(latency_payload_bytes));
                        }
                        if (options.latency_verify_payload && !ValidateLatencyPayloadPattern(message, latency_sequence))
                        {
                            NSpMessage_Release(session.game, message);
                            return fail("Server latency payload pattern mismatch sequence="
                                + std::to_string(latency_sequence)
                                + " payload_bytes="
                                + std::to_string(latency_payload_bytes));
                        }

                        std::vector<std::uint8_t> echo_buffer(message->messageLen, 0);
                        std::memcpy(echo_buffer.data(), message, message->messageLen);
                        auto* echo_header = reinterpret_cast<NSpMessageHeader*>(echo_buffer.data());
                        echo_header->what = kLatencyEchoWhat;
                        echo_header->to = message->from;

                        err = NSpMessage_Send(session.game, echo_header, kNSpSendFlag_Registered);
                        if (err != kNMNoError)
                        {
                            NSpMessage_Release(session.game, message);
                            return fail("NSpMessage_Send(server latency echo) failed with " + std::to_string(err));
                        }
                        ++benchmark_echo_samples;
                        (void) latency_sequence;
                    }
                    break;
                case kLatencyDoneWhat:
                    if (options.latency_benchmark && message->from > kNSpHostID)
                    {
                        NMUInt32 latency_sequence = 0;
                        if (!ParseLatencyWireMessage(message, &latency_sequence, nullptr))
                        {
                            NSpMessage_Release(session.game, message);
                            return fail("Server received malformed latency completion payload");
                        }
                        benchmark_done_players.insert(message->from);
                    }
                    break;
                case kClientAckWhat:
                    if (message->messageLen >= sizeof(TestWireMessage))
                    {
                        const auto* wire = reinterpret_cast<const TestWireMessage*>(message);
                        const std::string text(wire->text, BoundedLength(wire->text, sizeof(wire->text)));
                        if (wire->nonce == kClientNonce && text == kCrossRuntimeAckText)
                        {
                            acked_players.insert(message->from);
                        }
                        else if (wire->nonce == kClientNonce)
                        {
                            const std::string route_token = ExtractRouteToken(text, kRouteAckPrefix);
                            if (!route_token.empty())
                            {
                                route_acked_players.insert(message->from);
                            }
                        }
                    }
                    break;
                default:
                    break;
            }

            NSpMessage_Release(session.game, message);
            made_progress = true;
        }

        const int joined_count = static_cast<int>(joined_players.size());
        const int pinged_count = static_cast<int>(pinged_players.size());
        const int acked_count = static_cast<int>(acked_players.size());
        const int route_requested_count = static_cast<int>(route_requested_players.size());
        const int route_acked_count = static_cast<int>(route_acked_players.size());
        const int effective_joined = options.require_join_events ? joined_count : pinged_count;
        const bool route_requirements_met = !options.require_route_acks
            || (route_requested_count >= options.required_clients && route_acked_count >= options.required_clients);

        const bool handshake_ready = effective_joined >= options.required_clients
            && pinged_count >= options.required_clients
            && acked_count >= options.required_clients
            && route_requirements_met;

        if (handshake_ready && !handshake_announced)
        {
            std::cout << "Cross-runtime server completed handshake for " << options.required_clients
                      << " client(s) joined=" << joined_count
                      << " joined_ids=" << DescribePlayerSet(joined_players)
                      << " pinged=" << pinged_count
                      << " pinged_ids=" << DescribePlayerSet(pinged_players)
                      << " acked=" << acked_count
                      << " acked_ids=" << DescribePlayerSet(acked_players)
                      << " route_requested=" << route_requested_count
                      << " route_requested_ids=" << DescribePlayerSet(route_requested_players)
                      << " route_acked=" << route_acked_count
                      << " route_acked_ids=" << DescribePlayerSet(route_acked_players)
                      << " require_join_events=" << (options.require_join_events ? "1" : "0")
                      << " require_route_acks=" << (options.require_route_acks ? "1" : "0")
                      << "\n";
            std::cout.flush();
            EmitHarnessEvent("complete", "handshake");
            handshake_announced = true;
            if (!options.latency_benchmark)
            {
                ExitSuccessfullyIfRequested(options);
                return true;
            }
        }

        if (options.latency_benchmark
            && handshake_announced
            && static_cast<int>(benchmark_done_players.size()) >= options.required_clients)
        {
            std::cout << "Cross-runtime server latency benchmark completed clients="
                      << benchmark_done_players.size()
                      << " expected_clients=" << options.required_clients
                      << " echoed_messages=" << benchmark_echo_samples
                      << " payload_bytes=" << options.latency_payload_bytes
                      << "\n";
            std::cout.flush();
            EmitHarnessEvent("complete", "latency");
            ExitSuccessfullyIfRequested(options);
            return true;
        }

        if (!made_progress)
        {
            // OBERIN_ALLOW_TEST_POLL_SLEEP: bounded poll interval inside deadline-controlled pump loop.
            std::this_thread::sleep_for(kOpenPlayPumpInterval);
        }
    }

    if (options.latency_benchmark)
    {
        return fail("Timed out waiting for latency benchmark completion expected_clients="
            + std::to_string(options.required_clients)
            + " done_clients=" + std::to_string(benchmark_done_players.size())
            + " echoed_messages=" + std::to_string(benchmark_echo_samples)
            + " payload_bytes=" + std::to_string(options.latency_payload_bytes));
    }

    return fail("Timed out waiting for client join + ping + ack handshake count="
        + std::to_string(options.required_clients)
        + " joined=" + std::to_string(joined_players.size())
        + " joined_ids=" + DescribePlayerSet(joined_players)
        + " pinged=" + std::to_string(pinged_players.size())
        + " pinged_ids=" + DescribePlayerSet(pinged_players)
        + " acked=" + std::to_string(acked_players.size())
        + " acked_ids=" + DescribePlayerSet(acked_players)
        + " route_requested=" + std::to_string(route_requested_players.size())
        + " route_requested_ids=" + DescribePlayerSet(route_requested_players)
        + " route_acked=" + std::to_string(route_acked_players.size())
        + " route_acked_ids=" + DescribePlayerSet(route_acked_players)
        + " require_join_events=" + std::to_string(options.require_join_events ? 1 : 0)
        + " require_route_acks=" + std::to_string(options.require_route_acks ? 1 : 0));
}

bool RunClient(const Options& options)
{
    // The latency benchmark piggybacks on the normal join/ping/ack handshake to
    // ensure timing data reflects end-to-end OpenPlay session readiness behavior.
    const NMErr init_status = EnsureNSpInitialized();
    if (init_status != kNMNoError)
    {
        std::cerr << "NSpInitialize failed with " << init_status << "\n";
        return false;
    }

    NSpSetConnectTimeout(10);

    SessionResources session;
    SessionCleanupGuard session_cleanup(session);
    auto fail = [&](const std::string& reason) -> bool {
        std::cerr << reason << "\n";
        return false;
    };

    char port_buffer[16];
    std::snprintf(port_buffer, sizeof(port_buffer), "%u", static_cast<unsigned>(options.port));
    session.client_address = NSpCreateIPAddressReference(options.host.c_str(), port_buffer);
    if (session.client_address == nullptr)
    {
        return fail("NSpCreateIPAddressReference returned null for host '" + options.host + "'");
    }

    const auto client_name = MakePascal32("client");
    const auto password = MakePascal32("password");

    NMErr err = NSpGame_Join(
        &session.game,
        session.client_address,
        client_name.data(),
        password.data(),
        0,
        nullptr,
        0,
        0);
    if (err != kNMNoError)
    {
        return fail("NSpGame_Join failed with " + std::to_string(err));
    }

    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(options.timeout_ms);

    bool join_approved = false;
    bool sent_ping = false;
    bool got_pong = false;
    bool sent_ack = false;
    bool sent_route_request = false;
    bool got_route_direct = false;
    bool got_route_broadcast = false;
    bool sent_route_ack = false;
    bool latency_started = false;
    bool latency_done_sent = false;
    int latency_sent_count = 0;
    int latency_received_count = 0;
    std::vector<std::chrono::steady_clock::time_point> latency_sent_at;
    std::vector<unsigned char> latency_received;
    std::vector<int64_t> latency_rtt_us;
    std::vector<int64_t> latency_send_us;
    std::vector<std::vector<std::uint8_t>> latency_messages;
    std::vector<std::uint8_t> latency_done_message;
    auto latency_begin = std::chrono::steady_clock::time_point{};
    auto latency_end = std::chrono::steady_clock::time_point{};

    if (options.latency_benchmark)
    {
        latency_sent_at.resize(static_cast<std::size_t>(options.latency_message_count));
        latency_received.assign(static_cast<std::size_t>(options.latency_message_count), static_cast<unsigned char>(0));
        latency_rtt_us.reserve(static_cast<std::size_t>(options.latency_message_count));
        latency_send_us.reserve(static_cast<std::size_t>(options.latency_message_count));
        latency_messages.reserve(static_cast<std::size_t>(options.latency_message_count));
        for (int sequence = 0; sequence < options.latency_message_count; ++sequence)
        {
            latency_messages.push_back(BuildLatencyWireMessage(
                kLatencyRequestWhat,
                kNSpHostID,
                static_cast<NMUInt32>(sequence),
                static_cast<std::size_t>(options.latency_payload_bytes)));
        }
        latency_done_message = BuildLatencyWireMessage(
            kLatencyDoneWhat,
            kNSpHostID,
            static_cast<NMUInt32>(options.latency_message_count),
            0);
    }

    const std::string route_direct_text = std::string(kRouteDirectPrefix) + options.route_token;
    const std::string route_request_text = std::string(kRouteRequestPrefix) + options.route_token;
    const std::string route_ack_text = std::string(kRouteAckPrefix) + options.route_token;

    while (std::chrono::steady_clock::now() < deadline)
    {
        bool made_progress = false;
        while (NSpMessageHeader* message = NSpMessage_Get(session.game))
        {
            switch (message->what)
            {
                case kNSpJoinApproved:
                    join_approved = true;
                    break;
                case kNSpJoinDenied:
                    NSpMessage_Release(session.game, message);
                    return fail("Client received kNSpJoinDenied");
                case kNSpError:
                    if (message->messageLen >= sizeof(NSpErrorMessage))
                    {
                        const auto* error_message = reinterpret_cast<const NSpErrorMessage*>(message);
                        std::cerr << "Client received kNSpError with code " << error_message->error << "\n";
                    }
                    else
                    {
                        std::cerr << "Client received malformed kNSpError" << "\n";
                    }
                    break;
                case kHostToClientWhat:
                    if (message->messageLen >= sizeof(TestWireMessage))
                    {
                        const auto* wire = reinterpret_cast<const TestWireMessage*>(message);
                        const std::string text(wire->text, BoundedLength(wire->text, sizeof(wire->text)));
                        if (wire->nonce == kHostNonce && text == kCrossRuntimePongText)
                        {
                            got_pong = true;
                        }
                        else if (wire->nonce == kHostNonce && options.require_route_assertions)
                        {
                            if (text == route_direct_text)
                            {
                                got_route_direct = true;
                            }
                            if (BroadcastContainsToken(text, options.route_token))
                            {
                                got_route_broadcast = true;
                            }
                        }
                    }
                    break;
                case kLatencyEchoWhat:
                    if (options.latency_benchmark)
                    {
                        NMUInt32 latency_sequence = 0;
                        NMUInt32 latency_payload_bytes = 0;
                        if (!ParseLatencyWireMessage(message, &latency_sequence, &latency_payload_bytes))
                        {
                            NSpMessage_Release(session.game, message);
                            return fail("Client received malformed latency echo payload");
                        }

                        if (latency_payload_bytes != static_cast<NMUInt32>(options.latency_payload_bytes))
                        {
                            NSpMessage_Release(session.game, message);
                            return fail("Client received latency echo payload size mismatch expected="
                                + std::to_string(options.latency_payload_bytes)
                                + " got="
                                + std::to_string(latency_payload_bytes));
                        }
                        if (latency_sequence >= static_cast<NMUInt32>(options.latency_message_count))
                        {
                            NSpMessage_Release(session.game, message);
                            return fail("Client received out-of-range latency sequence " + std::to_string(latency_sequence));
                        }

                        const std::size_t index = static_cast<std::size_t>(latency_sequence);
                        const auto now = std::chrono::steady_clock::now();
                        if (!latency_received[index])
                        {
                            latency_received[index] = static_cast<unsigned char>(1);
                            ++latency_received_count;
                            const auto rtt_us = std::chrono::duration_cast<std::chrono::microseconds>(now - latency_sent_at[index]).count();
                            latency_rtt_us.push_back(rtt_us);
                            if (latency_received_count == options.latency_message_count)
                            {
                                latency_end = now;
                            }
                        }
                        if (options.latency_verify_payload && !ValidateLatencyPayloadPattern(message, latency_sequence))
                        {
                            NSpMessage_Release(session.game, message);
                            return fail("Client received latency echo payload pattern mismatch sequence="
                                + std::to_string(latency_sequence)
                                + " payload_bytes="
                                + std::to_string(latency_payload_bytes));
                        }
                    }
                    break;
                default:
                    break;
            }

            NSpMessage_Release(session.game, message);
            made_progress = true;
        }

        if (join_approved && !sent_ping)
        {
            TestWireMessage request{};
            PrepareWireMessage(request, kClientToHostWhat, kNSpHostID, kClientNonce, kCrossRuntimePingText);
            err = NSpMessage_Send(session.game, &request.header, kNSpSendFlag_Registered);
            if (err != kNMNoError)
            {
                return fail("NSpMessage_Send(client->host) failed with " + std::to_string(err));
            }
            sent_ping = true;
            made_progress = true;
        }

        if (sent_ping && got_pong)
        {
            if (!sent_ack)
            {
                TestWireMessage ack{};
                PrepareWireMessage(ack, kClientAckWhat, kNSpHostID, kClientNonce, kCrossRuntimeAckText);
                err = NSpMessage_Send(session.game, &ack.header, kNSpSendFlag_Registered);
                if (err != kNMNoError)
                {
                    return fail("NSpMessage_Send(client->host ack) failed with " + std::to_string(err));
                }
                sent_ack = true;
                made_progress = true;
            }

            if (options.require_route_assertions && !sent_route_request)
            {
                TestWireMessage route_request{};
                PrepareWireMessage(route_request, kClientToHostWhat, kNSpHostID, kClientNonce, route_request_text.c_str());
                err = NSpMessage_Send(session.game, &route_request.header, kNSpSendFlag_Registered);
                if (err != kNMNoError)
                {
                    return fail("NSpMessage_Send(client->host route request) failed with " + std::to_string(err));
                }
                sent_route_request = true;
            }
        }

        if (options.require_route_assertions
            && sent_route_request
            && got_route_direct
            && got_route_broadcast
            && !sent_route_ack)
        {
            TestWireMessage route_ack{};
            PrepareWireMessage(route_ack, kClientAckWhat, kNSpHostID, kClientNonce, route_ack_text.c_str());
            err = NSpMessage_Send(session.game, &route_ack.header, kNSpSendFlag_Registered);
            if (err != kNMNoError)
            {
                return fail("NSpMessage_Send(client->host route ack) failed with " + std::to_string(err));
            }
            sent_route_ack = true;
        }

        const bool handshake_ready = join_approved && sent_ping && got_pong && sent_ack;
        const bool route_ready = !options.require_route_assertions
            || (sent_route_request && got_route_direct && got_route_broadcast && sent_route_ack);
        if (handshake_ready && route_ready && !options.latency_benchmark)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(120));
            std::cout << "Cross-runtime client completed handshake route_assertions="
                      << (options.require_route_assertions ? "1" : "0")
                      << " route_token=" << options.route_token
                      << "\n";
            EmitHarnessEvent("complete", "handshake");
            ExitSuccessfullyIfRequested(options);
            return true;
        }

        if (handshake_ready && route_ready && options.latency_benchmark)
        {
            while (latency_sent_count < options.latency_message_count
                && (latency_sent_count - latency_received_count) < options.latency_inflight)
            {
                const auto& latency_message = latency_messages[static_cast<std::size_t>(latency_sent_count)];
                const auto send_begin = std::chrono::steady_clock::now();
                err = NSpMessage_Send(
                    session.game,
                    reinterpret_cast<NSpMessageHeader*>(const_cast<std::uint8_t*>(latency_message.data())),
                    kNSpSendFlag_Registered);
                if (err != kNMNoError)
                {
                    return fail("NSpMessage_Send(client latency request) failed with " + std::to_string(err));
                }
                const auto now = std::chrono::steady_clock::now();
                latency_send_us.push_back(
                    std::chrono::duration_cast<std::chrono::microseconds>(now - send_begin).count());
                if (!latency_started)
                {
                    latency_started = true;
                    latency_begin = now;
                }
                latency_sent_at[static_cast<std::size_t>(latency_sent_count)] = now;
                made_progress = true;
                ++latency_sent_count;
            }

            if (!latency_done_sent && latency_received_count >= options.latency_message_count)
            {
                err = NSpMessage_Send(
                    session.game,
                    reinterpret_cast<NSpMessageHeader*>(latency_done_message.data()),
                    kNSpSendFlag_Registered);
                if (err != kNMNoError)
                {
                    return fail("NSpMessage_Send(client latency done) failed with " + std::to_string(err));
                }
                latency_done_sent = true;
                made_progress = true;
            }

            if (latency_done_sent)
            {
                const int64_t total_us = latency_started
                    ? std::chrono::duration_cast<std::chrono::microseconds>(latency_end - latency_begin).count()
                    : 0;
                const LatencySummary summary = SummarizeLatencySamples(
                    latency_rtt_us,
                    latency_send_us,
                    options.latency_payload_bytes,
                    options.latency_inflight,
                    total_us);
                std::cout << "OPENPLAY_LATENCY_RESULT "
                          << SerializeLatencySummaryJson("native", "tcp", summary)
                          << "\n";
                std::cout.flush();
                EmitHarnessEvent("complete", "latency");
                ExitSuccessfullyIfRequested(options);
                return true;
            }
        }

        if (!made_progress)
        {
            // OBERIN_ALLOW_TEST_POLL_SLEEP: bounded poll interval inside deadline-controlled pump loop.
            std::this_thread::sleep_for(kOpenPlayPumpInterval);
        }
    }

    if (options.latency_benchmark)
    {
        return fail("Timed out waiting for latency benchmark completion sent="
            + std::to_string(latency_sent_count)
            + " received="
            + std::to_string(latency_received_count)
            + " expected="
            + std::to_string(options.latency_message_count)
            + " inflight="
            + std::to_string(options.latency_inflight));
    }

    return fail("Timed out waiting for join approval + pong handshake"
        + std::string(" route_assertions=") + std::to_string(options.require_route_assertions ? 1 : 0)
        + " route_token=" + options.route_token
        + " route_direct=" + std::to_string(got_route_direct ? 1 : 0)
        + " route_broadcast=" + std::to_string(got_route_broadcast ? 1 : 0)
        + " route_ack=" + std::to_string(sent_route_ack ? 1 : 0));
}

} // namespace

int main(int argc, char** argv)
{
    try
    {
        Options options;
        if (!ParseArgs(argc, argv, options))
        {
            PrintUsage(argv[0]);
            return 2;
        }

        const bool ok = (options.mode == Mode::Server) ? RunServer(options) : RunClient(options);
        return ok ? 0 : 1;
    }
    catch (const std::exception& e)
    {
        std::cerr << "Unhandled exception: " << e.what() << "\n";
        return 1;
    }
    catch (...)
    {
        std::cerr << "Unhandled non-standard exception\n";
        return 1;
    }
}
