#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#if defined(_WIN32)
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <cerrno>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

#include "OpenPlay.h"
#include "openplay_test_port_selector.h"

namespace
{
constexpr NSpGameID kOpenPlayNSpGameID = static_cast<NSpGameID>(0x6F435649); // 'oCVI'
constexpr NMSInt32 kClientToHostWhat = static_cast<NMSInt32>(0x4F503101); // 'OP1' + 0x01
constexpr NMSInt32 kHostToClientWhat = static_cast<NMSInt32>(0x4F503102); // 'OP1' + 0x02
constexpr std::chrono::milliseconds kNSpTimeout(10000);
constexpr std::chrono::milliseconds kNSpPumpInterval(2);
constexpr std::chrono::milliseconds kNSpTeardownDrainTimeout(1000);
constexpr std::chrono::milliseconds kNSpRetryPortSettleTimeout(1000);
constexpr std::chrono::milliseconds kNSpRetryRuntimeSettleTimeout(200);
constexpr std::chrono::milliseconds kNSpRetryBackoffMax(64);
constexpr std::chrono::milliseconds kNSpMessageAttemptTimeout(2000);
constexpr std::chrono::milliseconds kNSpWaitProgressInterval(2000);
constexpr int kNSpMessageDeliveryAttempts = 3;
constexpr int kNSpChurnCycles = 2;
constexpr int kNSpRetryBackoffExponentCap = 5;
constexpr int kNSpRetryBackoffJitterMs = 4;
constexpr int kNSpRetryableTimeoutAttemptLimit = 3;

struct TestWireMessage
{
    NSpMessageHeader header;
    NMUInt32 nonce;
    char text[48];
};

struct MessageEventCounts
{
    int join_approved = 0;
    int join_denied = 0;
    int player_joined = 0;
    int player_left = 0;
    int game_terminated = 0;
    int error = 0;
    int client_to_host = 0;
    int host_to_client = 0;
    NMErr last_error_code = kNMNoError;
    NSpPlayerID last_from = 0;
    NSpPlayerID last_to = 0;
    NMUInt32 last_nonce = 0;
    std::string last_text;
    std::vector<NMSInt32> seen_whats;
    std::vector<NMUInt32> seen_nonces;
};

enum class RunFailureKind
{
    success,
    retryable_open,
    retryable_runtime_timeout,
    retryable_port_contention,
    non_retryable
};

struct RunResult
{
    bool success;
    bool retryable;
    std::string detail;
    RunFailureKind kind = RunFailureKind::non_retryable;
};

struct SessionResources
{
    NSpProtocolListReference protocol_list = nullptr;
    NSpAddressReference client_address = nullptr;
    NSpGameReference host_game = nullptr;
    NSpGameReference client_game = nullptr;
};

struct MultiSessionResources
{
    NSpProtocolListReference protocol_list = nullptr;
    NSpGameReference host_game = nullptr;
    std::vector<NSpAddressReference> client_addresses;
    std::vector<NSpGameReference> client_games;
};

enum class PortBindProbeResult
{
    bindable,
    in_use,
    unavailable
};

struct PortBindProbeOutcome
{
    PortBindProbeResult state = PortBindProbeResult::unavailable;
    int os_error = 0;
};

struct HostPortProbeResult
{
    PortBindProbeOutcome tcp{};
    PortBindProbeOutcome udp{};
};

#if defined(_WIN32)
using SocketHandle = SOCKET;
constexpr SocketHandle kInvalidSocketHandle = INVALID_SOCKET;
using SocketLength = int;
#else
using SocketHandle = int;
constexpr SocketHandle kInvalidSocketHandle = -1;
using SocketLength = socklen_t;
#endif

void CloseSocketHandle(SocketHandle socket_handle)
{
#if defined(_WIN32)
    if (socket_handle != kInvalidSocketHandle)
    {
        (void) closesocket(socket_handle);
    }
#else
    if (socket_handle >= 0)
    {
        (void) close(socket_handle);
    }
#endif
}

const char* PortBindProbeResultName(PortBindProbeResult state)
{
    switch (state)
    {
    case PortBindProbeResult::bindable:
        return "bindable";
    case PortBindProbeResult::in_use:
        return "in_use";
    default:
        return "unavailable";
    }
}

bool EnsurePortProbeRuntimeReady()
{
#if defined(_WIN32)
    static std::once_flag winsock_once;
    static bool winsock_ready = false;
    std::call_once(winsock_once, []() {
        WSADATA data{};
        winsock_ready = WSAStartup(MAKEWORD(2, 2), &data) == 0;
    });
    return winsock_ready;
#else
    return true;
#endif
}

int GetSocketLastError()
{
#if defined(_WIN32)
    return WSAGetLastError();
#else
    return errno;
#endif
}

bool IsAddressInUseSocketError(int socket_error)
{
#if defined(_WIN32)
    return socket_error == WSAEADDRINUSE || socket_error == WSAEACCES;
#else
    return socket_error == EADDRINUSE || socket_error == EACCES;
#endif
}

PortBindProbeOutcome ProbeBindablePort(std::uint16_t port,
                                       int socket_type,
                                       int protocol,
                                       bool require_listen)
{
    PortBindProbeOutcome outcome{};
    if (!EnsurePortProbeRuntimeReady())
    {
        outcome.state = PortBindProbeResult::unavailable;
        return outcome;
    }

    SocketHandle socket_handle = ::socket(AF_INET, socket_type, protocol);
    if (socket_handle == kInvalidSocketHandle)
    {
        outcome.os_error = GetSocketLastError();
        outcome.state = PortBindProbeResult::unavailable;
        return outcome;
    }

    int reuse_addr = 1;
#if defined(_WIN32)
    (void) setsockopt(
        socket_handle,
        SOL_SOCKET,
        SO_REUSEADDR,
        reinterpret_cast<const char*>(&reuse_addr),
        static_cast<int>(sizeof(reuse_addr)));
#else
    (void) setsockopt(
        socket_handle,
        SOL_SOCKET,
        SO_REUSEADDR,
        &reuse_addr,
        static_cast<SocketLength>(sizeof(reuse_addr)));
#endif

    sockaddr_in bind_address{};
    bind_address.sin_family = AF_INET;
    bind_address.sin_addr.s_addr = htonl(INADDR_ANY);
    bind_address.sin_port = htons(port);

    const int bind_result = ::bind(
        socket_handle,
        reinterpret_cast<const sockaddr*>(&bind_address),
        static_cast<SocketLength>(sizeof(bind_address)));

    if (bind_result == 0)
    {
        if (require_listen && ::listen(socket_handle, 1) != 0)
        {
            outcome.os_error = GetSocketLastError();
            outcome.state = IsAddressInUseSocketError(outcome.os_error)
                ? PortBindProbeResult::in_use
                : PortBindProbeResult::unavailable;
            CloseSocketHandle(socket_handle);
            return outcome;
        }

        CloseSocketHandle(socket_handle);
        outcome.state = PortBindProbeResult::bindable;
        return outcome;
    }

    outcome.os_error = GetSocketLastError();
    CloseSocketHandle(socket_handle);
    outcome.state = IsAddressInUseSocketError(outcome.os_error)
        ? PortBindProbeResult::in_use
        : PortBindProbeResult::unavailable;
    return outcome;
}

HostPortProbeResult ProbeHostPortBindable(std::uint16_t port)
{
    HostPortProbeResult probe{};
    probe.tcp = ProbeBindablePort(port, SOCK_STREAM, IPPROTO_TCP, true);
    probe.udp = ProbeBindablePort(port, SOCK_DGRAM, IPPROTO_UDP, false);
    return probe;
}

PortBindProbeResult AggregateHostPortProbeResult(const HostPortProbeResult& probe)
{
    if (probe.tcp.state == PortBindProbeResult::bindable && probe.udp.state == PortBindProbeResult::bindable)
    {
        return PortBindProbeResult::bindable;
    }

    if (probe.tcp.state == PortBindProbeResult::in_use || probe.udp.state == PortBindProbeResult::in_use)
    {
        return PortBindProbeResult::in_use;
    }

    return PortBindProbeResult::unavailable;
}

std::string DescribePortBindProbeOutcome(const char* transport, const PortBindProbeOutcome& outcome)
{
    std::string out(transport);
    out += "=";
    out += PortBindProbeResultName(outcome.state);
    if (outcome.os_error != 0)
    {
        out += "(os=" + std::to_string(outcome.os_error) + ")";
    }
    return out;
}

std::string DescribeHostPortProbe(std::uint16_t port, const HostPortProbeResult& probe)
{
    std::string out("port=" + std::to_string(port));
    out += " aggregate=" + std::string(PortBindProbeResultName(AggregateHostPortProbeResult(probe)));
    out += " " + DescribePortBindProbeOutcome("tcp", probe.tcp);
    out += " " + DescribePortBindProbeOutcome("udp", probe.udp);
    return out;
}

std::chrono::milliseconds ComputeRetryBackoff(std::uint16_t port, int attempt_index, int poll_iteration)
{
    const int exponent = std::min(poll_iteration, kNSpRetryBackoffExponentCap);
    std::chrono::milliseconds backoff = kNSpPumpInterval * (1 << exponent);
    if (backoff > kNSpRetryBackoffMax)
    {
        backoff = kNSpRetryBackoffMax;
    }

    std::uint64_t seed = openplay::tests::MixSeed(static_cast<std::uint64_t>(port), static_cast<std::uint64_t>(attempt_index + 1));
    seed = openplay::tests::MixSeed(seed, static_cast<std::uint64_t>(poll_iteration + 1));
    const auto jitter = std::chrono::milliseconds(static_cast<int>(seed % static_cast<std::uint64_t>(kNSpRetryBackoffJitterMs + 1)));
    return backoff + jitter;
}

HostPortProbeResult WaitForRetryablePortSettle(std::uint16_t port,
                                               int attempt_index,
                                               std::chrono::milliseconds timeout = kNSpRetryPortSettleTimeout)
{
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    HostPortProbeResult last_probe{};
    int poll_iteration = 0;
    while (true)
    {
        last_probe = ProbeHostPortBindable(port);
        const PortBindProbeResult probe_state = AggregateHostPortProbeResult(last_probe);
        if (probe_state == PortBindProbeResult::bindable)
        {
            return last_probe;
        }

        if (probe_state != PortBindProbeResult::in_use || std::chrono::steady_clock::now() >= deadline)
        {
            return last_probe;
        }

        // OBERIN_ALLOW_TEST_POLL_SLEEP: bounded exponential backoff between retryable polls to let endpoint/socket teardown settle.
        std::this_thread::sleep_for(ComputeRetryBackoff(port, attempt_index, poll_iteration));
        ++poll_iteration;
    }
}

void WaitForRetryableRuntimeSettle(std::uint16_t port,
                                   int attempt_index,
                                   std::chrono::milliseconds timeout = kNSpRetryRuntimeSettleTimeout)
{
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    int poll_iteration = 0;
    while (std::chrono::steady_clock::now() < deadline)
    {
        // OBERIN_ALLOW_TEST_POLL_SLEEP: bounded exponential backoff between
        // retryable open attempts so transport teardown can fully unwind.
        std::this_thread::sleep_for(ComputeRetryBackoff(port, attempt_index, poll_iteration));
        ++poll_iteration;
    }
}

std::string CompactAttemptDetail(const std::string& detail)
{
    constexpr std::size_t kMaxAttemptDetailLen = 240;
    if (detail.size() <= kMaxAttemptDetailLen)
    {
        return detail;
    }

    return detail.substr(0, kMaxAttemptDetailLen) + "...";
}

std::string FormatDuration(std::chrono::steady_clock::duration duration)
{
    const double seconds = std::chrono::duration_cast<std::chrono::duration<double>>(duration).count();
    char buffer[64];
    std::snprintf(buffer, sizeof(buffer), "%.2fs", seconds);
    return std::string(buffer);
}

void EmitTestProgress(const std::string& message)
{
    std::fprintf(stderr, "[openplay-test] %s\n", message.c_str());
    std::fflush(stderr);
}

RunFailureKind ClassifyRunFailureKind(const std::string& reason, bool retryable)
{
    if (!retryable)
    {
        return RunFailureKind::non_retryable;
    }

    if (reason.rfind("Port preflight reports in-use endpoint:", 0) == 0)
    {
        return RunFailureKind::retryable_port_contention;
    }

    if (reason.rfind("Timed out", 0) == 0)
    {
        return RunFailureKind::retryable_runtime_timeout;
    }

    return RunFailureKind::retryable_open;
}

RunResult MakeRunFailureResult(const std::string& reason, bool retryable)
{
    return {false, retryable, reason, ClassifyRunFailureKind(reason, retryable)};
}

bool ExhaustedRetryableTimeoutBudget(int retryable_timeout_attempts, RunResult& result, const char* scenario_name)
{
    if (result.kind != RunFailureKind::retryable_runtime_timeout)
    {
        return false;
    }

    if (retryable_timeout_attempts < kNSpRetryableTimeoutAttemptLimit)
    {
        return false;
    }

    result.detail += " " + std::string(scenario_name)
        + " aborted after "
        + std::to_string(retryable_timeout_attempts)
        + " retryable timeout-like attempts";
    return true;
}

void AppendAttemptTrace(std::string& trace,
                        int attempt_index,
                        std::uint16_t port,
                        const HostPortProbeResult& preflight,
                        const RunResult& result,
                        const HostPortProbeResult* settle_probe = nullptr)
{
    if (!trace.empty())
    {
        trace += " | ";
    }

    trace += "attempt=" + std::to_string(attempt_index + 1);
    trace += " " + DescribeHostPortProbe(port, preflight);
    trace += " retryable=" + std::string(result.retryable ? "true" : "false");
    trace += " detail=" + CompactAttemptDetail(result.detail);
    if (settle_probe != nullptr)
    {
        trace += " settle{" + DescribeHostPortProbe(port, *settle_probe) + "}";
    }
}

template <typename SendFn, typename WaitFn>
bool SendAndWaitForDelivery(SendFn&& send_fn,
                            WaitFn&& wait_fn,
                            NMErr& out_send_err,
                            const char* debug_label = nullptr,
                            int max_attempts = kNSpMessageDeliveryAttempts)
{
    out_send_err = kNMNoError;
    for (int attempt = 0; attempt < max_attempts; ++attempt)
    {
        if (debug_label != nullptr)
        {
            EmitTestProgress(
                std::string("send attempt ")
                + std::to_string(attempt + 1)
                + "/"
                + std::to_string(max_attempts)
                + " phase="
                + debug_label);
        }
        out_send_err = send_fn();
        if (out_send_err != kNMNoError)
        {
            if (debug_label != nullptr)
            {
                EmitTestProgress(
                    std::string("send failed phase=")
                    + debug_label
                    + " err="
                    + std::to_string(out_send_err));
            }
            return false;
        }

        if (wait_fn(kNSpMessageAttemptTimeout))
        {
            if (debug_label != nullptr)
            {
                EmitTestProgress(std::string("send delivered phase=") + debug_label);
            }
            return true;
        }
    }

    if (debug_label != nullptr)
    {
        EmitTestProgress(std::string("send timed out phase=") + debug_label);
    }
    return false;
}

bool IsRetryableNSpOpenError(NMErr err)
{
    return err == kNSpAddressInUseErr
        || err == kNSpHostFailedErr
        || err == kNMOpenFailedErr
        || err == kNSpTimeoutErr
        || err == kNMTimeoutErr
        || err == kNSpConnectFailedErr
        || err == kNSpJoinFailedErr
        || err == kNMAcceptFailedErr;
}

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

std::string Pascal32ToString(const unsigned char pstr[kNSpStr32Len])
{
    const std::size_t len = std::min<std::size_t>(pstr[0], kNSpStr32Len - 1);
    return std::string(reinterpret_cast<const char*>(pstr + 1), len);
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

NMErr EnsureNSpInitialized()
{
    static std::once_flag once;
    static NMErr init_result = kNMNoError;

    std::call_once(once, []() {
        init_result = NSpInitialize(0, 0, 0, kOpenPlayNSpGameID, 5000);
        if (init_result == kNSpAlreadyInitializedErr)
        {
            init_result = kNMNoError;
        }
    });

    return init_result;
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

void DisposeGame(NSpGameReference* game)
{
    if (game != nullptr && *game != nullptr)
    {
        (void) NSpGame_Dispose(*game, kNSpGameFlag_ForceTerminateGame);
        *game = nullptr;
    }
}

void DisposeAddress(NSpAddressReference* address)
{
    if (address != nullptr && *address != nullptr)
    {
        NSpReleaseAddressReference(*address);
        *address = nullptr;
    }
}

bool DrainGameMessagesNoCapture(NSpGameReference game)
{
    if (game == nullptr)
    {
        return false;
    }

    bool drained_any = false;
    while (NSpMessageHeader* message = NSpMessage_Get(game))
    {
        NSpMessage_Release(game, message);
        drained_any = true;
    }
    return drained_any;
}

template <typename DrainFn>
void WaitForDrainQuiescence(DrainFn&& drain_fn,
                            std::chrono::milliseconds timeout = kNSpTeardownDrainTimeout)
{
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    int quiet_polls = 0;
    while (std::chrono::steady_clock::now() < deadline)
    {
        const bool made_progress = drain_fn();
        if (!made_progress)
        {
            ++quiet_polls;
            if (quiet_polls >= 3)
            {
                return;
            }
            // OBERIN_ALLOW_TEST_POLL_SLEEP: bounded poll interval while waiting for teardown quiescence.
            std::this_thread::sleep_for(kNSpPumpInterval);
        }
        else
        {
            quiet_polls = 0;
        }
    }

    (void) drain_fn();
}

void CleanupSession(SessionResources& session)
{
    // Dispose host first so remote disconnect/terminate callbacks can still land
    // on a live client object before the client game is torn down.
    DisposeGame(&session.host_game);
    if (session.client_game != nullptr)
    {
        WaitForDrainQuiescence([&]() {
            return DrainGameMessagesNoCapture(session.client_game);
        });
    }
    DisposeGame(&session.client_game);
    DisposeAddress(&session.client_address);
    DisposeProtocolList(&session.protocol_list);
}

void CleanupMultiSession(MultiSessionResources& session)
{
    // Dispose host first so disconnect/terminate callbacks can still land
    // on connected clients before client teardown.
    EmitTestProgress("multiclient cleanup begin phase=dispose_host");
    DisposeGame(&session.host_game);

    bool had_live_clients = false;
    for (const auto game : session.client_games)
    {
        if (game != nullptr)
        {
            had_live_clients = true;
            break;
        }
    }
    if (had_live_clients)
    {
        EmitTestProgress("multiclient cleanup begin phase=drain_clients");
        WaitForDrainQuiescence([&]() {
            bool drained_any = false;
            for (const auto game : session.client_games)
            {
                drained_any = DrainGameMessagesNoCapture(game) || drained_any;
            }
            return drained_any;
        });
    }

    for (std::size_t index = 0; index < session.client_games.size(); ++index)
    {
        EmitTestProgress("multiclient cleanup begin phase=dispose_client index=" + std::to_string(index));
        DisposeGame(&session.client_games[index]);
    }
    EmitTestProgress("multiclient cleanup begin phase=dispose_addresses");
    for (auto& address : session.client_addresses)
    {
        DisposeAddress(&address);
    }
    session.client_games.clear();
    session.client_addresses.clear();
    DisposeProtocolList(&session.protocol_list);
    EmitTestProgress("multiclient cleanup complete");
}

std::string Summarize(const char* label, const MessageEventCounts& events)
{
    std::string out(label);
    out += "{join_approved=" + std::to_string(events.join_approved);
    out += ", join_denied=" + std::to_string(events.join_denied);
    out += ", player_joined=" + std::to_string(events.player_joined);
    out += ", player_left=" + std::to_string(events.player_left);
    out += ", game_terminated=" + std::to_string(events.game_terminated);
    out += ", error=" + std::to_string(events.error);
    out += ", client_to_host=" + std::to_string(events.client_to_host);
    out += ", host_to_client=" + std::to_string(events.host_to_client);
    out += ", last_error=" + std::to_string(events.last_error_code);
    out += ", last_from=" + std::to_string(events.last_from);
    out += ", last_to=" + std::to_string(events.last_to);
    out += ", last_nonce=" + std::to_string(events.last_nonce);
    out += ", nonces_seen=" + std::to_string(events.seen_nonces.size());
    out += "}";
    return out;
}

std::string Summarize(const std::string& label, const MessageEventCounts& events)
{
    return Summarize(label.c_str(), events);
}

std::string SummarizeBoth(const MessageEventCounts& host_events, const MessageEventCounts& client_events)
{
    return Summarize("host", host_events) + " " + Summarize("client", client_events);
}

std::string SummarizeMulti(const MessageEventCounts& host_events, const std::vector<MessageEventCounts>& client_events)
{
    std::string summary = Summarize("host", host_events);
    for (std::size_t i = 0; i < client_events.size(); ++i)
    {
        summary += " " + Summarize("client" + std::to_string(i + 1), client_events[i]);
    }
    return summary;
}

bool ContainsNonce(const MessageEventCounts& events, NMUInt32 nonce)
{
    return std::find(events.seen_nonces.begin(), events.seen_nonces.end(), nonce) != events.seen_nonces.end();
}

bool ContainsAllNonces(const MessageEventCounts& events, const std::vector<NMUInt32>& expected_nonces)
{
    for (const NMUInt32 nonce : expected_nonces)
    {
        if (!ContainsNonce(events, nonce))
        {
            return false;
        }
    }
    return true;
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

void CaptureMessage(MessageEventCounts& events, NSpMessageHeader* message)
{
    if (message == nullptr)
    {
        return;
    }

    events.seen_whats.push_back(message->what);
    events.last_from = message->from;
    events.last_to = message->to;

    switch (message->what)
    {
        case kNSpJoinApproved:
            ++events.join_approved;
            break;
        case kNSpJoinDenied:
            ++events.join_denied;
            break;
        case kNSpPlayerJoined:
            ++events.player_joined;
            break;
        case kNSpPlayerLeft:
            ++events.player_left;
            break;
        case kNSpGameTerminated:
            ++events.game_terminated;
            break;
        case kNSpError:
            ++events.error;
            if (message->messageLen >= sizeof(NSpErrorMessage))
            {
                events.last_error_code = reinterpret_cast<NSpErrorMessage*>(message)->error;
            }
            break;
        case kClientToHostWhat:
        case kHostToClientWhat:
            if (message->messageLen >= sizeof(TestWireMessage))
            {
                const auto* wire = reinterpret_cast<const TestWireMessage*>(message);
                events.last_nonce = wire->nonce;
                events.last_text.assign(wire->text, BoundedLength(wire->text, sizeof(wire->text)));
                events.seen_nonces.push_back(wire->nonce);
            }
            if (message->what == kClientToHostWhat)
            {
                ++events.client_to_host;
            }
            else
            {
                ++events.host_to_client;
            }
            break;
        default:
            break;
    }
}

bool DrainGameMessages(NSpGameReference game, MessageEventCounts& events)
{
    if (game == nullptr)
    {
        return false;
    }

    bool drained_any = false;
    while (NSpMessageHeader* message = NSpMessage_Get(game))
    {
        CaptureMessage(events, message);
        NSpMessage_Release(game, message);
        drained_any = true;
    }
    return drained_any;
}

template <typename Predicate>
bool PumpUntil(Predicate&& predicate,
               SessionResources& session,
               MessageEventCounts& host_events,
               MessageEventCounts& client_events,
               std::chrono::milliseconds timeout = kNSpTimeout,
               const char* debug_label = nullptr)
{
    const auto wait_start = std::chrono::steady_clock::now();
    const auto deadline = wait_start + timeout;
    auto next_progress_log = wait_start + kNSpWaitProgressInterval;

    if (debug_label != nullptr)
    {
        EmitTestProgress(
            std::string("wait begin phase=")
            + debug_label
            + " timeout="
            + FormatDuration(timeout));
    }

    while (std::chrono::steady_clock::now() < deadline)
    {
        bool made_progress = false;
        made_progress = DrainGameMessages(session.host_game, host_events) || made_progress;
        made_progress = DrainGameMessages(session.client_game, client_events) || made_progress;

        if (predicate())
        {
            return true;
        }

        if (!made_progress)
        {
            // OBERIN_ALLOW_TEST_POLL_SLEEP: bounded poll interval inside deadline-controlled message pump.
            std::this_thread::sleep_for(kNSpPumpInterval);
        }

        if (debug_label != nullptr && std::chrono::steady_clock::now() >= next_progress_log)
        {
            EmitTestProgress(
                std::string("wait progress phase=")
                + debug_label
                + " elapsed="
                + FormatDuration(std::chrono::steady_clock::now() - wait_start)
                + " "
                + SummarizeBoth(host_events, client_events));
            next_progress_log += kNSpWaitProgressInterval;
        }
    }

    (void) DrainGameMessages(session.host_game, host_events);
    (void) DrainGameMessages(session.client_game, client_events);
    const bool completed = predicate();
    if (debug_label != nullptr)
    {
        EmitTestProgress(
            std::string("wait ")
            + (completed ? "complete" : "failed")
            + " phase="
            + debug_label
            + " elapsed="
            + FormatDuration(std::chrono::steady_clock::now() - wait_start)
            + " "
            + SummarizeBoth(host_events, client_events));
    }
    return completed;
}

template <typename Predicate>
bool PumpUntilMulti(Predicate&& predicate,
                    MultiSessionResources& session,
                    MessageEventCounts& host_events,
                    std::vector<MessageEventCounts>& client_events,
                    std::chrono::milliseconds timeout = kNSpTimeout,
                    const char* debug_label = nullptr)
{
    const auto wait_start = std::chrono::steady_clock::now();
    const auto deadline = wait_start + timeout;
    auto next_progress_log = wait_start + kNSpWaitProgressInterval;

    if (debug_label != nullptr)
    {
        EmitTestProgress(
            std::string("wait begin phase=")
            + debug_label
            + " timeout="
            + FormatDuration(timeout));
    }

    while (std::chrono::steady_clock::now() < deadline)
    {
        bool made_progress = false;
        made_progress = DrainGameMessages(session.host_game, host_events) || made_progress;
        const std::size_t count = std::min(session.client_games.size(), client_events.size());
        for (std::size_t i = 0; i < count; ++i)
        {
            made_progress = DrainGameMessages(session.client_games[i], client_events[i]) || made_progress;
        }

        if (predicate())
        {
            return true;
        }

        if (!made_progress)
        {
            // OBERIN_ALLOW_TEST_POLL_SLEEP: bounded poll interval inside deadline-controlled multi-client pump.
            std::this_thread::sleep_for(kNSpPumpInterval);
        }

        if (debug_label != nullptr && std::chrono::steady_clock::now() >= next_progress_log)
        {
            EmitTestProgress(
                std::string("wait progress phase=")
                + debug_label
                + " elapsed="
                + FormatDuration(std::chrono::steady_clock::now() - wait_start)
                + " "
                + SummarizeMulti(host_events, client_events));
            next_progress_log += kNSpWaitProgressInterval;
        }
    }

    (void) DrainGameMessages(session.host_game, host_events);
    const std::size_t count = std::min(session.client_games.size(), client_events.size());
    for (std::size_t i = 0; i < count; ++i)
    {
        (void) DrainGameMessages(session.client_games[i], client_events[i]);
    }
    const bool completed = predicate();
    if (debug_label != nullptr)
    {
        EmitTestProgress(
            std::string("wait ")
            + (completed ? "complete" : "failed")
            + " phase="
            + debug_label
            + " elapsed="
            + FormatDuration(std::chrono::steady_clock::now() - wait_start)
            + " "
            + SummarizeMulti(host_events, client_events));
    }
    return completed;
}

bool HostPlayerCountAtMost(NSpGameReference host_game, NMUInt32 max_players)
{
    if (host_game == nullptr)
    {
        return false;
    }

    NSpGameInfo info{};
    const NMErr info_err = NSpGame_GetInfo(host_game, &info);
    return info_err == kNMNoError && info.currentPlayers <= max_players;
}

NMErr JoinClientInSlot(MultiSessionResources& session,
                       std::size_t client_index,
                       const char* port_buffer,
                       const std::array<unsigned char, kNSpStr32Len>& password,
                       const std::string& client_name)
{
    if (client_index >= session.client_games.size() || client_index >= session.client_addresses.size())
    {
        return kNMParameterErr;
    }

    DisposeGame(&session.client_games[client_index]);
    DisposeAddress(&session.client_addresses[client_index]);

    session.client_addresses[client_index] = NSpCreateIPAddressReference("127.0.0.1", port_buffer);
    if (session.client_addresses[client_index] == nullptr)
    {
        return kNMOpenFailedErr;
    }

    const auto client_name_pascal = MakePascal32(client_name.c_str());
    return NSpGame_Join(
        &session.client_games[client_index],
        session.client_addresses[client_index],
        client_name_pascal.data(),
        password.data(),
        0,
        nullptr,
        0,
        0);
}

NMErr SendClientToHostMessage(NSpGameReference client_game, NMUInt32 nonce, const char* text)
{
    if (client_game == nullptr)
    {
        return kNSpInvalidGameRefErr;
    }

    TestWireMessage message{};
    PrepareWireMessage(message, kClientToHostWhat, kNSpHostID, nonce, text);
    return NSpMessage_Send(client_game, &message.header, kNSpSendFlag_Registered);
}

bool WaitForHostToReceiveNonce(MultiSessionResources& session,
                               MessageEventCounts& host_events,
                               std::vector<MessageEventCounts>& client_events,
                               NMUInt32 nonce,
                               std::chrono::milliseconds timeout = kNSpTimeout)
{
    return PumpUntilMulti(
        [&]() {
            return ContainsNonce(host_events, nonce);
        },
        session,
        host_events,
        client_events,
        timeout);
}

RunResult RunNSpRoundTripAttempt(std::uint16_t port, const std::string& client_host = "127.0.0.1")
{
    const auto attempt_start = std::chrono::steady_clock::now();
    EmitTestProgress(
        "roundtrip attempt start port="
        + std::to_string(port)
        + " host="
        + client_host);

    const NMErr init_status = EnsureNSpInitialized();
    if (init_status != kNMNoError)
    {
        return {false, false, "NSpInitialize failed with " + std::to_string(init_status)};
    }

    NSpSetConnectTimeout(10);

    SessionResources session;
    MessageEventCounts host_events;
    MessageEventCounts client_events;

    auto fail = [&](const std::string& reason, bool retryable) -> RunResult {
        CleanupSession(session);
        const std::string detail = reason + " " + SummarizeBoth(host_events, client_events);
        EmitTestProgress(
            "roundtrip attempt fail port="
            + std::to_string(port)
            + " elapsed="
            + FormatDuration(std::chrono::steady_clock::now() - attempt_start)
            + " detail="
            + detail);
        return MakeRunFailureResult(detail, retryable);
    };

    NMErr err = NSpProtocolList_New(nullptr, &session.protocol_list);
    if (err != kNMNoError)
    {
        return fail("NSpProtocolList_New failed with " + std::to_string(err), false);
    }

    NSpProtocolReference ip_protocol = NSpProtocol_CreateIP(port, 0, 0);
    if (ip_protocol == nullptr)
    {
        return fail("NSpProtocol_CreateIP returned null", true);
    }

    err = NSpProtocolList_Append(session.protocol_list, ip_protocol);
    if (err != kNMNoError)
    {
        NSpProtocol_Dispose(ip_protocol);
        return fail("NSpProtocolList_Append failed with " + std::to_string(err), false);
    }

    const auto game_name = MakePascal32("openplay-integration");
    const auto password = MakePascal32("password");
    const auto host_name = MakePascal32("host");
    const auto client_name = MakePascal32("client");

    err = NSpGame_Host(
        &session.host_game,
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
        const bool retryable = IsRetryableNSpOpenError(err);
        return fail("NSpGame_Host failed with " + std::to_string(err), retryable);
    }

    char port_buffer[16];
    std::snprintf(port_buffer, sizeof(port_buffer), "%u", static_cast<unsigned>(port));
    session.client_address = NSpCreateIPAddressReference(client_host.c_str(), port_buffer);
    if (session.client_address == nullptr)
    {
        return fail("NSpCreateIPAddressReference returned null for host '" + client_host + "'", false);
    }

    err = NSpGame_Join(
        &session.client_game,
        session.client_address,
        client_name.data(),
        password.data(),
        0,
        nullptr,
        0,
        0);
    if (err != kNMNoError)
    {
        return fail("NSpGame_Join failed with " + std::to_string(err), IsRetryableNSpOpenError(err));
    }

    const bool join_complete = PumpUntil(
        [&]() {
            return client_events.join_approved > 0
                && host_events.player_joined > 0;
        },
        session,
        host_events,
        client_events,
        kNSpTimeout,
        "roundtrip.join_complete");

    if (!join_complete)
    {
        return fail("Timed out waiting for join approval/player-joined", true);
    }

    const NSpPlayerID host_id = NSpPlayer_GetMyID(session.host_game);
    const NSpPlayerID client_id = NSpPlayer_GetMyID(session.client_game);
    if (host_id <= 0 || client_id <= 0 || host_id == client_id)
    {
        return fail("Unexpected player IDs host=" + std::to_string(host_id) + " client=" + std::to_string(client_id), false);
    }

    NSpGameInfo host_info{};
    err = NSpGame_GetInfo(session.host_game, &host_info);
    if (err != kNMNoError)
    {
        return fail("NSpGame_GetInfo(host) failed with " + std::to_string(err), false);
    }
    if (host_info.currentPlayers < 2)
    {
        return fail("NSpGame_GetInfo(host) reported fewer than 2 players", false);
    }

    NSpPlayerInfoPtr client_info_on_host = nullptr;
    err = NSpPlayer_GetInfo(session.host_game, client_id, &client_info_on_host);
    if (err != kNMNoError || client_info_on_host == nullptr)
    {
        return fail("NSpPlayer_GetInfo(host, client) failed with " + std::to_string(err), false);
    }
    const std::string client_name_on_host = Pascal32ToString(client_info_on_host->name);
    NSpPlayer_ReleaseInfo(session.host_game, client_info_on_host);
    if (client_name_on_host != "client")
    {
        return fail("NSpPlayer_GetInfo(host, client) returned unexpected name '" + client_name_on_host + "'", false);
    }

    NSpPlayerInfoPtr host_info_on_client = nullptr;
    err = NSpPlayer_GetInfo(session.client_game, host_id, &host_info_on_client);
    if (err != kNMNoError || host_info_on_client == nullptr)
    {
        return fail("NSpPlayer_GetInfo(client, host) failed with " + std::to_string(err), false);
    }
    const std::string host_name_on_client = Pascal32ToString(host_info_on_client->name);
    NSpPlayer_ReleaseInfo(session.client_game, host_info_on_client);
    if (host_name_on_client != "host")
    {
        return fail("NSpPlayer_GetInfo(client, host) returned unexpected name '" + host_name_on_client + "'", false);
    }

    char* client_ip = nullptr;
    err = NSpPlayer_GetIPAddress(session.host_game, client_id, &client_ip);
    if (err != kNMNoError || client_ip == nullptr || client_ip[0] == '\0')
    {
        return fail("NSpPlayer_GetIPAddress(host, client) failed with " + std::to_string(err), false);
    }
    void* client_ip_to_free = client_ip;
    err = NSpPlayer_FreeAddress(session.host_game, &client_ip_to_free);
    if (err != kNMNoError && err != kNMBadStateErr)
    {
        return fail("NSpPlayer_FreeAddress(host) failed with " + std::to_string(err), false);
    }

    constexpr NMUInt32 kClientToHostNonce = 0xAABBCCDDu;
    NMErr send_err = kNMNoError;
    const bool got_client_to_host = SendAndWaitForDelivery(
        [&]() {
            return SendClientToHostMessage(session.client_game, kClientToHostNonce, "client_to_host");
        },
        [&](std::chrono::milliseconds attempt_timeout) {
            return PumpUntil(
                [&]() {
                    return ContainsNonce(host_events, kClientToHostNonce);
                },
                session,
                host_events,
                client_events,
                attempt_timeout,
                "roundtrip.client_to_host");
        },
        send_err,
        "roundtrip.client_to_host");

    if (send_err != kNMNoError)
    {
        return fail("NSpMessage_Send(client->host) failed with " + std::to_string(send_err), false);
    }
    if (!got_client_to_host)
    {
        return fail("Timed out waiting for host to receive client custom message", true);
    }
    if (!ContainsNonce(host_events, kClientToHostNonce) || host_events.last_text != "client_to_host")
    {
        return fail("Host received unexpected client custom message payload", false);
    }

    constexpr NMUInt32 kHostToClientNonce = 0xCCBBAA11u;
    const bool got_host_to_client = SendAndWaitForDelivery(
        [&]() {
            TestWireMessage host_to_client{};
            PrepareWireMessage(host_to_client, kHostToClientWhat, kNSpAllPlayers, kHostToClientNonce, "host_to_client");
            return NSpMessage_Send(session.host_game, &host_to_client.header, kNSpSendFlag_Registered);
        },
        [&](std::chrono::milliseconds attempt_timeout) {
            return PumpUntil(
                [&]() {
                    return ContainsNonce(client_events, kHostToClientNonce);
                },
                session,
                host_events,
                client_events,
                attempt_timeout,
                "roundtrip.host_to_client");
        },
        send_err,
        "roundtrip.host_to_client");
    if (send_err != kNMNoError)
    {
        return fail("NSpMessage_Send(host->all players) failed with " + std::to_string(send_err), false);
    }
    if (!got_host_to_client)
    {
        return fail("Timed out waiting for client to receive host custom message", true);
    }
    if (!ContainsNonce(client_events, kHostToClientNonce) || client_events.last_text != "host_to_client")
    {
        return fail("Client received unexpected host custom message payload", false);
    }

    const NMErr invalid_remove = NSpPlayer_Remove(session.host_game, static_cast<NSpPlayerID>(999999));
    if (invalid_remove != kNSpInvalidPlayerIDErr)
    {
        return fail("NSpPlayer_Remove(host, invalid id) returned " + std::to_string(invalid_remove), false);
    }

    err = NSpPlayer_Remove(session.host_game, client_id);
    if (err != kNMNoError)
    {
        return fail("NSpPlayer_Remove(host, client) failed with " + std::to_string(err), false);
    }

    const bool remove_observed = PumpUntil(
        [&]() {
            return client_events.player_left > 0 || client_events.game_terminated > 0;
        },
        session,
        host_events,
        client_events,
        kNSpTimeout,
        "roundtrip.remove_observed");
    if (!remove_observed)
    {
        return fail("Timed out waiting for remove-player effect on client", true);
    }

    CleanupSession(session);
    EmitTestProgress(
        "roundtrip attempt success port="
        + std::to_string(port)
        + " elapsed="
        + FormatDuration(std::chrono::steady_clock::now() - attempt_start));
    return {true, false, "ok"};
}

RunResult RunNSpJoinDeniedAttempt(std::uint16_t port,
                                  const std::string& client_host,
                                  const std::string& client_password)
{
    const auto attempt_start = std::chrono::steady_clock::now();
    EmitTestProgress(
        "join-denied attempt start port="
        + std::to_string(port)
        + " host="
        + client_host);

    const NMErr init_status = EnsureNSpInitialized();
    if (init_status != kNMNoError)
    {
        return {false, false, "NSpInitialize failed with " + std::to_string(init_status)};
    }

    NSpSetConnectTimeout(10);

    SessionResources session;
    MessageEventCounts host_events;
    MessageEventCounts client_events;

    auto fail = [&](const std::string& reason, bool retryable) -> RunResult {
        CleanupSession(session);
        const std::string detail = reason + " " + SummarizeBoth(host_events, client_events);
        EmitTestProgress(
            "join-denied attempt fail port="
            + std::to_string(port)
            + " elapsed="
            + FormatDuration(std::chrono::steady_clock::now() - attempt_start)
            + " detail="
            + detail);
        return MakeRunFailureResult(detail, retryable);
    };

    NMErr err = NSpProtocolList_New(nullptr, &session.protocol_list);
    if (err != kNMNoError)
    {
        return fail("NSpProtocolList_New failed with " + std::to_string(err), false);
    }

    NSpProtocolReference ip_protocol = NSpProtocol_CreateIP(port, 0, 0);
    if (ip_protocol == nullptr)
    {
        return fail("NSpProtocol_CreateIP returned null", true);
    }

    err = NSpProtocolList_Append(session.protocol_list, ip_protocol);
    if (err != kNMNoError)
    {
        NSpProtocol_Dispose(ip_protocol);
        return fail("NSpProtocolList_Append failed with " + std::to_string(err), false);
    }

    const auto game_name = MakePascal32("openplay-join-denied");
    const auto password = MakePascal32("password");
    const auto host_name = MakePascal32("host");
    const auto client_name = MakePascal32("denied_client");
    const auto bad_password = MakePascal32(client_password.c_str());

    err = NSpGame_Host(
        &session.host_game,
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
        const bool retryable = (err == kNSpAddressInUseErr || err == kNSpHostFailedErr || err == kNMOpenFailedErr);
        return fail("NSpGame_Host failed with " + std::to_string(err), retryable);
    }

    char port_buffer[16];
    std::snprintf(port_buffer, sizeof(port_buffer), "%u", static_cast<unsigned>(port));
    session.client_address = NSpCreateIPAddressReference(client_host.c_str(), port_buffer);
    if (session.client_address == nullptr)
    {
        return fail("NSpCreateIPAddressReference returned null for host '" + client_host + "'", false);
    }

    err = NSpGame_Join(
        &session.client_game,
        session.client_address,
        client_name.data(),
        bad_password.data(),
        0,
        nullptr,
        0,
        0);
    if (err != kNMNoError)
    {
        return fail("NSpGame_Join (bad password) failed with " + std::to_string(err), false);
    }

    const bool denied = PumpUntil(
        [&]() {
            return client_events.join_denied > 0;
        },
        session,
        host_events,
        client_events,
        kNSpTimeout,
        "join_denied.wait_for_denied");

    if (!denied)
    {
        return fail("Timed out waiting for kNSpJoinDenied", false);
    }

    if (client_events.join_approved > 0)
    {
        return fail("Received kNSpJoinApproved despite bad password", false);
    }

    if (client_events.error > 0)
    {
        return fail("Received kNSpError during expected denial path", false);
    }

    CleanupSession(session);
    EmitTestProgress(
        "join-denied attempt success port="
        + std::to_string(port)
        + " elapsed="
        + FormatDuration(std::chrono::steady_clock::now() - attempt_start));
    return {true, false, "ok"};
}

RunResult RunNSpMultiClientScenarioAttempt(std::uint16_t port, std::size_t client_count)
{
    const auto attempt_start = std::chrono::steady_clock::now();
    EmitTestProgress(
        "multiclient attempt start port="
        + std::to_string(port)
        + " clients="
        + std::to_string(client_count));

    if (client_count < 2)
    {
        return {false, false, "RunNSpMultiClientScenarioAttempt requires at least 2 clients"};
    }

    const NMErr init_status = EnsureNSpInitialized();
    if (init_status != kNMNoError)
    {
        return {false, false, "NSpInitialize failed with " + std::to_string(init_status)};
    }

    NSpSetConnectTimeout(10);

    MultiSessionResources session;
    MessageEventCounts host_events;
    std::vector<MessageEventCounts> client_events(client_count);

    auto fail = [&](const std::string& reason, bool retryable) -> RunResult {
        CleanupMultiSession(session);
        const std::string detail = reason + " " + SummarizeMulti(host_events, client_events);
        EmitTestProgress(
            "multiclient attempt fail port="
            + std::to_string(port)
            + " elapsed="
            + FormatDuration(std::chrono::steady_clock::now() - attempt_start)
            + " detail="
            + detail);
        return MakeRunFailureResult(detail, retryable);
    };

    NMErr err = NSpProtocolList_New(nullptr, &session.protocol_list);
    if (err != kNMNoError)
    {
        return fail("NSpProtocolList_New failed with " + std::to_string(err), false);
    }

    NSpProtocolReference ip_protocol = NSpProtocol_CreateIP(port, 0, 0);
    if (ip_protocol == nullptr)
    {
        return fail("NSpProtocol_CreateIP returned null", true);
    }

    err = NSpProtocolList_Append(session.protocol_list, ip_protocol);
    if (err != kNMNoError)
    {
        NSpProtocol_Dispose(ip_protocol);
        return fail("NSpProtocolList_Append failed with " + std::to_string(err), false);
    }

    const auto game_name = MakePascal32("openplay-multi-client");
    const auto password = MakePascal32("password");
    const auto host_name = MakePascal32("host");

    err = NSpGame_Host(
        &session.host_game,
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
        const bool retryable = IsRetryableNSpOpenError(err);
        return fail("NSpGame_Host failed with " + std::to_string(err), retryable);
    }

    session.client_addresses.resize(client_count, nullptr);
    session.client_games.resize(client_count, nullptr);

    char port_buffer[16];
    std::snprintf(port_buffer, sizeof(port_buffer), "%u", static_cast<unsigned>(port));

    for (std::size_t i = 0; i < client_count; ++i)
    {
        session.client_addresses[i] = NSpCreateIPAddressReference("127.0.0.1", port_buffer);
        if (session.client_addresses[i] == nullptr)
        {
            return fail("NSpCreateIPAddressReference returned null for client index " + std::to_string(i), false);
        }

        const std::string client_name_str = "client" + std::to_string(i + 1);
        const auto client_name = MakePascal32(client_name_str.c_str());
        err = NSpGame_Join(
            &session.client_games[i],
            session.client_addresses[i],
            client_name.data(),
            password.data(),
            0,
            nullptr,
            0,
            0);
        if (err != kNMNoError)
        {
            return fail("NSpGame_Join failed for client index "
                        + std::to_string(i) + " with " + std::to_string(err), IsRetryableNSpOpenError(err));
        }
    }

    const bool join_complete = PumpUntilMulti(
        [&]() {
            if (host_events.player_joined < static_cast<int>(client_count))
            {
                return false;
            }
            for (const auto& events : client_events)
            {
                if (events.join_approved <= 0)
                {
                    return false;
                }
            }
            return true;
        },
        session,
        host_events,
        client_events,
        kNSpTimeout,
        "multiclient.join_complete");
    if (!join_complete)
    {
        return fail("Timed out waiting for all clients to join", true);
    }

    const NSpPlayerID host_id = NSpPlayer_GetMyID(session.host_game);
    if (host_id <= 0)
    {
        return fail("Unexpected host player ID " + std::to_string(host_id), false);
    }

    std::vector<NSpPlayerID> client_ids(client_count, 0);
    for (std::size_t i = 0; i < client_count; ++i)
    {
        client_ids[i] = NSpPlayer_GetMyID(session.client_games[i]);
        if (client_ids[i] <= 0 || client_ids[i] == host_id)
        {
            return fail("Unexpected player ID for client index "
                        + std::to_string(i) + ": " + std::to_string(client_ids[i]), false);
        }
        for (std::size_t j = 0; j < i; ++j)
        {
            if (client_ids[i] == client_ids[j])
            {
                return fail("Duplicate client player ID " + std::to_string(client_ids[i]), false);
            }
        }
    }

    NSpGameInfo host_info{};
    err = NSpGame_GetInfo(session.host_game, &host_info);
    if (err != kNMNoError)
    {
        return fail("NSpGame_GetInfo(host) failed with " + std::to_string(err), false);
    }
    if (host_info.currentPlayers < static_cast<NMUInt32>(client_count + 1))
    {
        return fail("NSpGame_GetInfo(host) reported fewer players than expected", false);
    }

    std::vector<NMUInt32> expected_client_to_host_nonces;
    expected_client_to_host_nonces.reserve(client_count);
    for (std::size_t i = 0; i < client_count; ++i)
    {
        const NMUInt32 nonce = static_cast<NMUInt32>(0xAABB0000u + i);
        expected_client_to_host_nonces.push_back(nonce);
        const std::string text = "client" + std::to_string(i + 1) + "_to_host";
        NMErr send_err = kNMNoError;
        const bool client_to_host_received = SendAndWaitForDelivery(
            [&]() {
                return SendClientToHostMessage(session.client_games[i], nonce, text.c_str());
            },
            [&](std::chrono::milliseconds attempt_timeout) {
                return WaitForHostToReceiveNonce(session, host_events, client_events, nonce, attempt_timeout);
            },
            send_err,
            "multiclient.client_to_host");
        if (send_err != kNMNoError)
        {
            return fail("NSpMessage_Send(client->host) failed for client index "
                        + std::to_string(i) + " with " + std::to_string(send_err), false);
        }
        if (!client_to_host_received)
        {
            return fail("Timed out waiting for host to receive client message from client index "
                            + std::to_string(i),
                        true);
        }
    }
    if (!ContainsAllNonces(host_events, expected_client_to_host_nonces))
    {
        return fail("Host did not record all initial client message nonces", false);
    }

    const NMUInt32 broadcast_nonce_one = 0xCCDD0011u;
    NMErr send_err = kNMNoError;
    const bool all_clients_got_broadcast_one = SendAndWaitForDelivery(
        [&]() {
            TestWireMessage host_broadcast_one{};
            PrepareWireMessage(host_broadcast_one, kHostToClientWhat, kNSpAllPlayers, broadcast_nonce_one, "host_broadcast_one");
            return NSpMessage_Send(session.host_game, &host_broadcast_one.header, kNSpSendFlag_Registered);
        },
        [&](std::chrono::milliseconds attempt_timeout) {
            return PumpUntilMulti(
                [&]() {
                    for (const auto& events : client_events)
                    {
                        if (!ContainsNonce(events, broadcast_nonce_one))
                        {
                            return false;
                        }
                    }
                    return true;
                },
                session,
                host_events,
                client_events,
                attempt_timeout,
                "multiclient.broadcast_one");
        },
        send_err,
        "multiclient.broadcast_one");
    if (send_err != kNMNoError)
    {
        return fail("NSpMessage_Send(host broadcast #1) failed with " + std::to_string(send_err), false);
    }
    if (!all_clients_got_broadcast_one)
    {
        return fail("Timed out waiting for all clients to receive host broadcast #1", true);
    }

    const std::size_t churn_client_index = client_count / 2;
    (void) NSpGame_Dispose(session.client_games[churn_client_index], kNSpGameFlag_ForceTerminateGame);
    session.client_games[churn_client_index] = nullptr;
    client_ids[churn_client_index] = 0;

    const bool host_observed_hard_kill = PumpUntilMulti(
        [&]() {
            return HostPlayerCountAtMost(session.host_game, static_cast<NMUInt32>(client_count));
        },
        session,
        host_events,
        client_events,
        kNSpTimeout,
        "multiclient.observe_hard_kill");
    if (!host_observed_hard_kill)
    {
        return fail("Timed out waiting for host to observe hard client kill", true);
    }

    std::size_t stable_client_index = client_count;
    for (std::size_t i = 0; i < client_count; ++i)
    {
        if (i != churn_client_index && session.client_games[i] != nullptr)
        {
            stable_client_index = i;
            break;
        }
    }
    if (stable_client_index >= client_count)
    {
        return fail("No stable client available after hard kill", false);
    }

    const NMUInt32 survivor_nonce = 0xAABB1000u + static_cast<NMUInt32>(stable_client_index);
    const bool survivor_to_host_received = SendAndWaitForDelivery(
        [&]() {
            return SendClientToHostMessage(session.client_games[stable_client_index], survivor_nonce, "survivor_to_host");
        },
        [&](std::chrono::milliseconds attempt_timeout) {
            return WaitForHostToReceiveNonce(session, host_events, client_events, survivor_nonce, attempt_timeout);
        },
        send_err,
        "multiclient.survivor_to_host");
    if (send_err != kNMNoError)
    {
        return fail("NSpMessage_Send(stable client->host) failed with " + std::to_string(send_err), false);
    }

    if (!survivor_to_host_received)
    {
        return fail("Timed out waiting for host to receive stable client message", true);
    }

    const int host_joined_before_reconnect = host_events.player_joined;
    const int reconnect_join_approved_before = client_events[churn_client_index].join_approved;
    err = JoinClientInSlot(session, churn_client_index, port_buffer, password, "client_rejoin");
    if (err != kNMNoError)
    {
        return fail("NSpGame_Join failed for reconnect client with " + std::to_string(err), IsRetryableNSpOpenError(err));
    }
    const bool reconnect_complete = PumpUntilMulti(
        [&]() {
            if (host_events.player_joined <= host_joined_before_reconnect)
            {
                return false;
            }
            if (client_events[churn_client_index].join_approved <= reconnect_join_approved_before)
            {
                return false;
            }
            NSpGameInfo info{};
            const NMErr info_err = NSpGame_GetInfo(session.host_game, &info);
            return info_err == kNMNoError
                && info.currentPlayers >= static_cast<NMUInt32>(client_count + 1);
        },
        session,
        host_events,
        client_events,
        kNSpTimeout,
        "multiclient.reconnect_complete");
    if (!reconnect_complete)
    {
        return fail("Timed out waiting for reconnect-after-drop to complete", true);
    }

    client_ids[churn_client_index] = NSpPlayer_GetMyID(session.client_games[churn_client_index]);
    if (client_ids[churn_client_index] <= 0 || client_ids[churn_client_index] == client_ids[stable_client_index])
    {
        return fail("Reconnect client received invalid/duplicate player ID", false);
    }

    const NMUInt32 reconnect_nonce = 0xAABB2000u;
    const bool reconnect_message_received = SendAndWaitForDelivery(
        [&]() {
            return SendClientToHostMessage(session.client_games[churn_client_index], reconnect_nonce, "reconnect_to_host");
        },
        [&](std::chrono::milliseconds attempt_timeout) {
            return WaitForHostToReceiveNonce(session, host_events, client_events, reconnect_nonce, attempt_timeout);
        },
        send_err,
        "multiclient.reconnect_to_host");
    if (send_err != kNMNoError)
    {
        return fail("NSpMessage_Send(reconnect client->host) failed with " + std::to_string(send_err), false);
    }

    if (!reconnect_message_received)
    {
        return fail("Timed out waiting for reconnect client message", true);
    }

    // Two churn cycles preserve repeatability coverage while avoiding redundant
    // third-pass runtime cost in CI.
    for (int cycle = 0; cycle < kNSpChurnCycles; ++cycle)
    {
        const int cycle_join_approved_before = client_events[churn_client_index].join_approved;
        const int cycle_player_joined_before = host_events.player_joined;

        (void) NSpGame_Dispose(session.client_games[churn_client_index], kNSpGameFlag_ForceTerminateGame);
        session.client_games[churn_client_index] = nullptr;
        client_ids[churn_client_index] = 0;

        const bool cycle_drop_observed = PumpUntilMulti(
            [&]() {
                return HostPlayerCountAtMost(session.host_game, static_cast<NMUInt32>(client_count));
            },
            session,
            host_events,
            client_events,
            kNSpTimeout,
            "multiclient.churn_drop");
        if (!cycle_drop_observed)
        {
            return fail("Timed out waiting for host to observe churn disconnect cycle " + std::to_string(cycle + 1), true);
        }

        const std::string churn_name = "churn_client_" + std::to_string(cycle + 1);
        err = JoinClientInSlot(session, churn_client_index, port_buffer, password, churn_name);
        if (err != kNMNoError)
        {
            return fail("NSpGame_Join failed during churn cycle "
                        + std::to_string(cycle + 1) + " with " + std::to_string(err), IsRetryableNSpOpenError(err));
        }

        const bool cycle_rejoin_observed = PumpUntilMulti(
            [&]() {
                if (host_events.player_joined <= cycle_player_joined_before)
                {
                    return false;
                }
                if (client_events[churn_client_index].join_approved <= cycle_join_approved_before)
                {
                    return false;
                }
                NSpGameInfo info{};
                const NMErr info_err = NSpGame_GetInfo(session.host_game, &info);
                return info_err == kNMNoError
                    && info.currentPlayers >= static_cast<NMUInt32>(client_count + 1);
            },
            session,
            host_events,
            client_events,
            kNSpTimeout,
            "multiclient.churn_rejoin");
        if (!cycle_rejoin_observed)
        {
            return fail("Timed out waiting for churn reconnect cycle " + std::to_string(cycle + 1), true);
        }

        client_ids[churn_client_index] = NSpPlayer_GetMyID(session.client_games[churn_client_index]);
        if (client_ids[churn_client_index] <= 0 || client_ids[churn_client_index] == client_ids[stable_client_index])
        {
            return fail("Churn client received invalid/duplicate player ID in cycle " + std::to_string(cycle + 1), false);
        }

        const NMUInt32 churn_nonce = 0xAABB3000u + static_cast<NMUInt32>(cycle);
        const bool churn_message_received = SendAndWaitForDelivery(
            [&]() {
                return SendClientToHostMessage(session.client_games[churn_client_index], churn_nonce, "churn_to_host");
            },
            [&](std::chrono::milliseconds attempt_timeout) {
                return WaitForHostToReceiveNonce(session, host_events, client_events, churn_nonce, attempt_timeout);
            },
            send_err,
            "multiclient.churn_to_host");
        if (send_err != kNMNoError)
        {
            return fail("NSpMessage_Send(churn client->host) failed in cycle "
                        + std::to_string(cycle + 1) + " with " + std::to_string(send_err), false);
        }

        if (!churn_message_received)
        {
            return fail("Timed out waiting for churn client message in cycle " + std::to_string(cycle + 1), true);
        }
    }

    const NMUInt32 host_unicast_nonce = 0xCCDD0033u;
    const int stable_before_unicast = client_events[stable_client_index].host_to_client;
    const bool stable_got_unicast = SendAndWaitForDelivery(
        [&]() {
            TestWireMessage host_unicast{};
            PrepareWireMessage(
                host_unicast,
                kHostToClientWhat,
                client_ids[stable_client_index],
                host_unicast_nonce,
                "host_unicast");
            return NSpMessage_Send(session.host_game, &host_unicast.header, kNSpSendFlag_Registered);
        },
        [&](std::chrono::milliseconds attempt_timeout) {
            return PumpUntilMulti(
                [&]() {
                    return client_events[stable_client_index].host_to_client > stable_before_unicast
                        && ContainsNonce(client_events[stable_client_index], host_unicast_nonce);
                },
                session,
                host_events,
                client_events,
                attempt_timeout,
                "multiclient.host_unicast");
        },
        send_err,
        "multiclient.host_unicast");
    if (send_err != kNMNoError)
    {
        return fail("NSpMessage_Send(host->stable client unicast) failed with " + std::to_string(send_err), false);
    }
    if (!stable_got_unicast)
    {
        return fail("Timed out waiting for stable client host unicast after churn", true);
    }

    std::vector<int> host_to_client_before(client_count, 0);
    for (std::size_t i = 0; i < client_count; ++i)
    {
        host_to_client_before[i] = client_events[i].host_to_client;
    }

    const NMUInt32 broadcast_nonce_two = 0xCCDD0022u;
    const bool connected_clients_got_broadcast_two = SendAndWaitForDelivery(
        [&]() {
            TestWireMessage host_broadcast_two{};
            PrepareWireMessage(host_broadcast_two, kHostToClientWhat, kNSpAllPlayers, broadcast_nonce_two, "host_broadcast_two");
            return NSpMessage_Send(session.host_game, &host_broadcast_two.header, kNSpSendFlag_Registered);
        },
        [&](std::chrono::milliseconds attempt_timeout) {
            return PumpUntilMulti(
                [&]() {
                    for (std::size_t i = 0; i < client_count; ++i)
                    {
                        if (session.client_games[i] == nullptr)
                        {
                            continue;
                        }
                        if (client_events[i].host_to_client <= host_to_client_before[i])
                        {
                            return false;
                        }
                        if (!ContainsNonce(client_events[i], broadcast_nonce_two))
                        {
                            return false;
                        }
                    }
                    return true;
                },
                session,
                host_events,
                client_events,
                attempt_timeout,
                "multiclient.broadcast_two");
        },
        send_err,
        "multiclient.broadcast_two");
    if (send_err != kNMNoError)
    {
        return fail("NSpMessage_Send(host broadcast #2) failed with " + std::to_string(send_err), false);
    }
    if (!connected_clients_got_broadcast_two)
    {
        return fail("Timed out waiting for connected clients to receive host broadcast #2 after churn", true);
    }

    CleanupMultiSession(session);
    EmitTestProgress(
        "multiclient attempt success port="
        + std::to_string(port)
        + " elapsed="
        + FormatDuration(std::chrono::steady_clock::now() - attempt_start));
    return {true, false, "ok"};
}

RunResult RunNSpNoHeartbeatDisconnectAttempt(std::uint16_t port)
{
    const auto attempt_start = std::chrono::steady_clock::now();
    EmitTestProgress("timeout attempt start port=" + std::to_string(port));

    const NMErr init_status = EnsureNSpInitialized();
    if (init_status != kNMNoError)
    {
        return {false, false, "NSpInitialize failed with " + std::to_string(init_status)};
    }

    NSpSetConnectTimeout(1);

    NSpAddressReference address = nullptr;
    NSpGameReference game = nullptr;
    auto fail = [&](const std::string& reason, bool retryable) -> RunResult {
        if (game != nullptr)
        {
            DisposeGame(&game);
        }
        DisposeAddress(&address);
        EmitTestProgress(
            "timeout attempt fail port="
            + std::to_string(port)
            + " elapsed="
            + FormatDuration(std::chrono::steady_clock::now() - attempt_start)
            + " detail="
            + reason);
        return MakeRunFailureResult(reason, retryable);
    };

    char port_buffer[16];
    std::snprintf(port_buffer, sizeof(port_buffer), "%u", static_cast<unsigned>(port));
    address = NSpCreateIPAddressReference("127.0.0.1", port_buffer);
    if (address == nullptr)
    {
        return fail("NSpCreateIPAddressReference returned null", false);
    }

    const auto client_name = MakePascal32("timeout_client");
    const auto password = MakePascal32("password");
    const NMErr err = NSpGame_Join(
        &game,
        address,
        client_name.data(),
        password.data(),
        0,
        nullptr,
        0,
        0);

    if (err == kNMNoError)
    {
        return fail("NSpGame_Join unexpectedly succeeded on unresponsive endpoint", true);
    }

    if (err != kNSpTimeoutErr
        && err != kNMTimeoutErr
        && err != kNSpConnectFailedErr
        && err != kNSpJoinFailedErr
        && err != kNSpHostFailedErr
        && err != kNMOpenFailedErr
        && err != kNMAcceptFailedErr)
    {
        return fail("NSpGame_Join returned unexpected error " + std::to_string(err), false);
    }

    DisposeAddress(&address);
    EmitTestProgress(
        "timeout attempt success port="
        + std::to_string(port)
        + " elapsed="
        + FormatDuration(std::chrono::steady_clock::now() - attempt_start));
    return {true, false, "ok"};
}

} // namespace

TEST_CASE("OpenPlay NetSprocket host/join/message flow covers Oberin-used APIs", "[integration][openplay][netsprocket][roundtrip]")
{
    const std::uint64_t port_seed = openplay::tests::BuildPortSeed("openplay_netsprocket_roundtrip");
    const int max_port_attempts = openplay::tests::PortAttemptLimit();
    RunResult last_result{false, false, "No attempts were made"};
    bool success = false;
    std::uint16_t attempted_port = 0;
    std::string attempt_trace;
    int retryable_timeout_attempts = 0;

    for (int attempt = 0; attempt < max_port_attempts; ++attempt)
    {
        const std::uint16_t port = openplay::tests::PortForAttempt(port_seed, attempt);
        attempted_port = port;
        EmitTestProgress(
            "roundtrip scenario attempt="
            + std::to_string(attempt + 1)
            + "/"
            + std::to_string(max_port_attempts)
            + " port="
            + std::to_string(port));
        const HostPortProbeResult preflight = ProbeHostPortBindable(port);
        const PortBindProbeResult preflight_state = AggregateHostPortProbeResult(preflight);
        if (preflight_state == PortBindProbeResult::in_use)
        {
            last_result = MakeRunFailureResult(
                "Port preflight reports in-use endpoint: " + DescribeHostPortProbe(port, preflight),
                true);
            const HostPortProbeResult settle_probe = WaitForRetryablePortSettle(port, attempt);
            AppendAttemptTrace(attempt_trace, attempt, port, preflight, last_result, &settle_probe);
            continue;
        }

        last_result = RunNSpRoundTripAttempt(port);
        if (!last_result.success)
        {
            last_result.detail += " preflight={" + DescribeHostPortProbe(port, preflight) + "}";
        }
        if (last_result.success)
        {
            success = true;
            break;
        }
        if (!last_result.retryable)
        {
            AppendAttemptTrace(attempt_trace, attempt, port, preflight, last_result, nullptr);
            break;
        }
        if (last_result.kind == RunFailureKind::retryable_runtime_timeout)
        {
            ++retryable_timeout_attempts;
            if (ExhaustedRetryableTimeoutBudget(retryable_timeout_attempts, last_result, "roundtrip"))
            {
                AppendAttemptTrace(attempt_trace, attempt, port, preflight, last_result, nullptr);
                break;
            }
        }

        const HostPortProbeResult settle_probe = WaitForRetryablePortSettle(port, attempt);
        AppendAttemptTrace(attempt_trace, attempt, port, preflight, last_result, &settle_probe);
    }

    if (!success && !attempt_trace.empty())
    {
        last_result.detail += " attempts=[" + attempt_trace + "]";
    }

    CAPTURE(attempted_port);
    CAPTURE(max_port_attempts);
    CAPTURE(last_result.detail);
    REQUIRE(success);
}

TEST_CASE("OpenPlay NetSprocket join denial is explicit for incorrect credentials (native)", "[integration][openplay][netsprocket][join-denied]")
{
    const auto now_ms = static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch())
            .count());
    const std::uint16_t base_port = static_cast<std::uint16_t>(45200 + (now_ms % 700));

    RunResult last_result{false, false, "No attempts were made"};
    bool success = false;
    std::uint16_t attempted_port = 0;
    int retryable_timeout_attempts = 0;

    for (int offset = 0; offset < 32; ++offset)
    {
        const std::uint16_t port = static_cast<std::uint16_t>(base_port + offset);
        attempted_port = port;
        last_result = RunNSpJoinDeniedAttempt(port, "127.0.0.1", "wrong-password");
        if (last_result.success)
        {
            success = true;
            break;
        }
        if (!last_result.retryable)
        {
            break;
        }
        if (last_result.kind == RunFailureKind::retryable_runtime_timeout)
        {
            ++retryable_timeout_attempts;
            if (ExhaustedRetryableTimeoutBudget(retryable_timeout_attempts, last_result, "join-denied-native"))
            {
                break;
            }
        }
    }

    CAPTURE(attempted_port);
    CAPTURE(last_result.detail);
    REQUIRE(success);
}

TEST_CASE("OpenPlay NetSprocket host handles multiple clients and disconnect scenarios", "[integration][openplay][netsprocket][multiclient]")
{
    constexpr std::size_t kClientCount = 3;
#if defined(_WIN32)
    constexpr bool kUsePortPreflight = false;
#else
    constexpr bool kUsePortPreflight = true;
#endif
    const std::uint64_t port_seed = openplay::tests::BuildPortSeed("openplay_netsprocket_multiclient");
    const int max_port_attempts = openplay::tests::PortAttemptLimit();
    RunResult last_result{false, false, "No attempts were made"};
    bool success = false;
    std::uint16_t attempted_port = 0;
    std::string attempt_trace;
    int retryable_timeout_attempts = 0;

    for (int attempt = 0; attempt < max_port_attempts; ++attempt)
    {
        const std::uint16_t port = openplay::tests::PortForAttempt(port_seed, attempt);
        attempted_port = port;
        HostPortProbeResult preflight{};
        if (kUsePortPreflight)
        {
            preflight = ProbeHostPortBindable(port);
            const PortBindProbeResult preflight_state = AggregateHostPortProbeResult(preflight);
            if (preflight_state == PortBindProbeResult::in_use)
            {
                last_result = MakeRunFailureResult(
                    "Port preflight reports in-use endpoint: " + DescribeHostPortProbe(port, preflight),
                    true);
                const HostPortProbeResult settle_probe = WaitForRetryablePortSettle(port, attempt);
                AppendAttemptTrace(attempt_trace, attempt, port, preflight, last_result, &settle_probe);
                WaitForRetryableRuntimeSettle(port, attempt);
                continue;
            }
        }

        last_result = RunNSpMultiClientScenarioAttempt(port, kClientCount);
        if (!last_result.success && kUsePortPreflight)
        {
            last_result.detail += " preflight={" + DescribeHostPortProbe(port, preflight) + "}";
        }
        if (last_result.success)
        {
            success = true;
            break;
        }
        if (!last_result.retryable)
        {
            if (kUsePortPreflight)
            {
                AppendAttemptTrace(attempt_trace, attempt, port, preflight, last_result, nullptr);
            }
            break;
        }
        if (last_result.kind == RunFailureKind::retryable_runtime_timeout)
        {
            ++retryable_timeout_attempts;
            if (ExhaustedRetryableTimeoutBudget(retryable_timeout_attempts, last_result, "multiclient"))
            {
                if (kUsePortPreflight)
                {
                    AppendAttemptTrace(attempt_trace, attempt, port, preflight, last_result, nullptr);
                }
                break;
            }
        }

        if (kUsePortPreflight)
        {
            const HostPortProbeResult settle_probe = WaitForRetryablePortSettle(port, attempt);
            AppendAttemptTrace(attempt_trace, attempt, port, preflight, last_result, &settle_probe);
        }
        WaitForRetryableRuntimeSettle(port, attempt);
    }

    if (!success && !attempt_trace.empty())
    {
        last_result.detail += " attempts=[" + attempt_trace + "]";
    }

    CAPTURE(attempted_port);
    CAPTURE(max_port_attempts);
    CAPTURE(last_result.detail);
    REQUIRE(success);
}

TEST_CASE("OpenPlay NetSprocket join attempts time out when host is unresponsive (no heartbeat)", "[integration][openplay][netsprocket][timeout]")
{
    const std::uint64_t port_seed = openplay::tests::BuildPortSeed("openplay_netsprocket_timeout");
    const int max_port_attempts = openplay::tests::PortAttemptLimit();
    RunResult last_result{false, false, "No attempts were made"};
    bool success = false;
    std::uint16_t attempted_port = 0;
    std::string attempt_trace;
    int retryable_timeout_attempts = 0;

    for (int attempt = 0; attempt < max_port_attempts; ++attempt)
    {
        const std::uint16_t port = openplay::tests::PortForAttempt(port_seed, attempt);
        attempted_port = port;
        const HostPortProbeResult preflight = ProbeHostPortBindable(port);
        const PortBindProbeResult preflight_state = AggregateHostPortProbeResult(preflight);
        if (preflight_state == PortBindProbeResult::in_use)
        {
            last_result = MakeRunFailureResult(
                "Port preflight reports in-use endpoint: " + DescribeHostPortProbe(port, preflight),
                true);
            const HostPortProbeResult settle_probe = WaitForRetryablePortSettle(port, attempt);
            AppendAttemptTrace(attempt_trace, attempt, port, preflight, last_result, &settle_probe);
            continue;
        }

        last_result = RunNSpNoHeartbeatDisconnectAttempt(port);
        if (!last_result.success)
        {
            last_result.detail += " preflight={" + DescribeHostPortProbe(port, preflight) + "}";
        }
        if (last_result.success)
        {
            success = true;
            break;
        }
        if (!last_result.retryable)
        {
            AppendAttemptTrace(attempt_trace, attempt, port, preflight, last_result, nullptr);
            break;
        }
        if (last_result.kind == RunFailureKind::retryable_runtime_timeout)
        {
            ++retryable_timeout_attempts;
            if (ExhaustedRetryableTimeoutBudget(retryable_timeout_attempts, last_result, "no-heartbeat-timeout"))
            {
                AppendAttemptTrace(attempt_trace, attempt, port, preflight, last_result, nullptr);
                break;
            }
        }

        const HostPortProbeResult settle_probe = WaitForRetryablePortSettle(port, attempt);
        AppendAttemptTrace(attempt_trace, attempt, port, preflight, last_result, &settle_probe);
    }

    if (!success && !attempt_trace.empty())
    {
        last_result.detail += " attempts=[" + attempt_trace + "]";
    }

    CAPTURE(attempted_port);
    CAPTURE(max_port_attempts);
    CAPTURE(last_result.detail);
    REQUIRE(success);
}
