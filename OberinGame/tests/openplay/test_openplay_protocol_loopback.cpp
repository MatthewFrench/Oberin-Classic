#include <catch2/catch_test_macros.hpp>

#include <array>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

#if defined(_WIN32)
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

#include "OpenPlay.h"
#include "openplay_test_port_selector.h"

namespace
{
class ScopedLoopbackMode
{
    bool hadValue_;
    std::string previous_;
public:
    explicit ScopedLoopbackMode(const char* value)
    {
        const char* previous = std::getenv("OBERIN_OPENPLAY_LOOPBACK_ONLY");
        hadValue_ = previous != nullptr;
        previous_ = previous ? previous : "";
        Set(value);
    }
    ~ScopedLoopbackMode() { Set(hadValue_ ? previous_.c_str() : nullptr); }
private:
    static void Set(const char* value)
    {
#ifdef _WIN32
        _putenv_s("OBERIN_OPENPLAY_LOOPBACK_ONLY", value ? value : "");
#else
        if (value) setenv("OBERIN_OPENPLAY_LOOPBACK_ONLY", value, 1);
        else unsetenv("OBERIN_OPENPLAY_LOOPBACK_ONLY");
#endif
    }
};

constexpr NMType kOpenPlayLoopbackGameID = static_cast<NMType>(0x4F505453); // 'OPTS'
constexpr int kOpenPlayLoopbackMode = 3; // NetSprocket "Uber mode" used by NSpProtocol_CreateIP.
constexpr std::chrono::milliseconds kOpenPlayLoopbackTimeout(6000);
constexpr NMUInt32 kOpenPlayLoopbackEndpointTimeoutMs = 1000;
constexpr std::chrono::milliseconds kOpenPlayPumpInterval(2);
constexpr std::chrono::milliseconds kOpenPlayCloseDrainTimeout(2000);
constexpr NMUInt32 kMaxLoopbackStaleCallbacks = 1;
constexpr NMUInt32 kMaxReentrantStaleCallbacks = 2;

std::uint16_t ChooseAvailableLoopbackPort()
{
#if defined(_WIN32)
    // This helper also runs before OpenPlay is loaded in an isolated test.
    struct SocketRuntime
    {
        WSADATA data{};
        int status = WSAStartup(MAKEWORD(2, 2), &data);
        ~SocketRuntime() { if (status == 0) WSACleanup(); }
    } runtime;
    REQUIRE(runtime.status == 0);
    using TestSocket = SOCKET;
    constexpr TestSocket invalid = INVALID_SOCKET;
#else
    using TestSocket = int;
    constexpr TestSocket invalid = -1;
#endif
    struct SocketPair
    {
        TestSocket tcp;
        TestSocket udp;
        ~SocketPair()
        {
            for (const auto socket : {tcp, udp})
            {
                if (socket != invalid)
                {
#if defined(_WIN32)
                    closesocket(socket);
#else
                    close(socket);
#endif
                }
            }
        }
    };

    // Ask the OS for an available TCP port, then prove that UDP can bind the
    // same port while TCP is still bound. Windows exclusions differ by protocol.
    // These are fixture probes only; no failed OpenPlay operation is retried.
    for (int probe = 0; probe < 64; ++probe)
    {
        SocketPair sockets{socket(AF_INET, SOCK_STREAM, IPPROTO_TCP),
                           socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP)};
        REQUIRE(sockets.tcp != invalid);
        REQUIRE(sockets.udp != invalid);
#if defined(_WIN32)
        const int exclusive = 1;
        for (const auto socket : {sockets.tcp, sockets.udp})
            REQUIRE(setsockopt(socket, SOL_SOCKET, SO_EXCLUSIVEADDRUSE,
                              reinterpret_cast<const char*>(&exclusive), sizeof(exclusive)) == 0);
        int length = sizeof(sockaddr_in);
#else
        socklen_t length = sizeof(sockaddr_in);
#endif
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        REQUIRE(bind(sockets.tcp, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) == 0);
        REQUIRE(getsockname(sockets.tcp, reinterpret_cast<sockaddr*>(&address), &length) == 0);
        const auto port = ntohs(address.sin_port);
        REQUIRE(port != 0);
        const int udp_result = bind(sockets.udp, reinterpret_cast<const sockaddr*>(&address), sizeof(address));
        if (udp_result == 0)
            return port;
#if defined(_WIN32)
        const int error = WSAGetLastError();
        const bool unavailable = error == WSAEADDRINUSE || error == WSAEACCES;
#else
        const int error = errno;
        const bool unavailable = error == EADDRINUSE || error == EACCES;
#endif
        CAPTURE(port, error);
        REQUIRE(unavailable);
    }
    FAIL("No OS-selected loopback port was available for both TCP and UDP");
    return 0;
}

struct EndpointEvents
{
    std::atomic<PEndpointRef> endpoint{nullptr};
    std::atomic<NMErr> last_error{kNMNoError};
    std::atomic<NMCallbackCode> last_code{kNMConnectRequest};
    std::atomic<void*> last_cookie{nullptr};
    std::atomic<int> connect_requests{0};
    std::atomic<int> accept_attempts{0};
    std::atomic<int> accept_complete{0};
    std::atomic<int> handoff_complete{0};
    std::atomic<int> datagram_ready{0};
    std::atomic<int> stream_ready{0};
    std::atomic<int> endpoint_died{0};
    std::atomic<int> close_complete{0};
    std::atomic<int> callbacks_active{0};
    std::atomic<int> close_callbacks_returned{0};
};

// A close notification can arrive inside the endpoint-died callback. Observing
// its counter alone does not mean that the outer callback has finished closing
// the endpoint or publishing close_result.
class CallbackActivity
{
    EndpointEvents* events_;
    NMCallbackCode code_;
public:
    CallbackActivity(EndpointEvents* events, NMCallbackCode code) : events_(events), code_(code)
    {
        if (events_)
            events_->callbacks_active.fetch_add(1, std::memory_order_acq_rel);
    }
    ~CallbackActivity()
    {
        if (!events_)
            return;
        if (code_ == kNMCloseComplete)
            events_->close_callbacks_returned.fetch_add(1, std::memory_order_release);
        events_->callbacks_active.fetch_sub(1, std::memory_order_release);
    }
};

struct ListenerContext
{
    EndpointEvents* listener_events;
    EndpointEvents* accepted_events;
};

struct ReentrantCloseContext
{
    EndpointEvents events;
    std::atomic<int> close_called_from_callback{0};
    std::atomic<NMErr> close_result{kNMNoError};
};

struct ReentrantListenerContext
{
    EndpointEvents* listener_events;
    ReentrantCloseContext* accepted_context;
};

struct LoopbackResult
{
    bool success;
    bool retryable;
    std::string detail;
};

bool IsRetryableOpenFailure(NMErr err)
{
    return err == kNMOpenFailedErr
        || err == kNMAcceptFailedErr
        || err == kNMTimeoutErr
        || err == kNSpTimeoutErr
        || err == kNSpConnectFailedErr
        || err == kNSpHostFailedErr;
}

std::string FormatEventState(const char* label, const EndpointEvents& events)
{
    std::string state(label);
    state += "{connect=" + std::to_string(events.connect_requests.load(std::memory_order_relaxed));
    state += ", accept_attempts=" + std::to_string(events.accept_attempts.load(std::memory_order_relaxed));
    state += ", accept_complete=" + std::to_string(events.accept_complete.load(std::memory_order_relaxed));
    state += ", handoff_complete=" + std::to_string(events.handoff_complete.load(std::memory_order_relaxed));
    state += ", datagram_ready=" + std::to_string(events.datagram_ready.load(std::memory_order_relaxed));
    state += ", stream_ready=" + std::to_string(events.stream_ready.load(std::memory_order_relaxed));
    state += ", endpoint_died=" + std::to_string(events.endpoint_died.load(std::memory_order_relaxed));
    state += ", close_complete=" + std::to_string(events.close_complete.load(std::memory_order_relaxed));
    state += ", callbacks_active=" + std::to_string(events.callbacks_active.load(std::memory_order_acquire));
    state += ", close_callbacks_returned=" + std::to_string(events.close_callbacks_returned.load(std::memory_order_acquire));
    state += ", last_code=" + std::to_string(events.last_code.load(std::memory_order_relaxed));
    state += ", last_error=" + std::to_string(events.last_error.load(std::memory_order_relaxed));
    state += "}";
    return state;
}

std::string BuildLoopbackStateSummary(const EndpointEvents& listener_events,
                                      const EndpointEvents& accepted_events,
                                      const EndpointEvents& client_events)
{
    return FormatEventState("listener", listener_events)
        + " "
        + FormatEventState("accepted", accepted_events)
        + " "
        + FormatEventState("client", client_events);
}

void ResetEvents(EndpointEvents& events)
{
    REQUIRE(events.callbacks_active.load(std::memory_order_acquire) == 0);
    events.endpoint.store(nullptr, std::memory_order_relaxed);
    events.last_error.store(kNMNoError, std::memory_order_relaxed);
    events.last_code.store(kNMConnectRequest, std::memory_order_relaxed);
    events.last_cookie.store(nullptr, std::memory_order_relaxed);
    events.connect_requests.store(0, std::memory_order_relaxed);
    events.accept_attempts.store(0, std::memory_order_relaxed);
    events.accept_complete.store(0, std::memory_order_relaxed);
    events.handoff_complete.store(0, std::memory_order_relaxed);
    events.datagram_ready.store(0, std::memory_order_relaxed);
    events.stream_ready.store(0, std::memory_order_relaxed);
    events.endpoint_died.store(0, std::memory_order_relaxed);
    events.close_complete.store(0, std::memory_order_relaxed);
    events.close_callbacks_returned.store(0, std::memory_order_relaxed);
}

void RecordEvent(EndpointEvents* events, PEndpointRef endpoint, NMCallbackCode code, NMErr error, void* cookie)
{
    if (events == nullptr)
    {
        return;
    }

    events->endpoint.store(endpoint, std::memory_order_relaxed);
    events->last_error.store(error, std::memory_order_relaxed);
    events->last_code.store(code, std::memory_order_relaxed);
    events->last_cookie.store(cookie, std::memory_order_relaxed);

    switch (code)
    {
        case kNMConnectRequest:
            events->connect_requests.fetch_add(1, std::memory_order_relaxed);
            break;
        case kNMAcceptComplete:
            events->accept_complete.fetch_add(1, std::memory_order_relaxed);
            break;
        case kNMHandoffComplete:
            events->handoff_complete.fetch_add(1, std::memory_order_relaxed);
            break;
        case kNMDatagramData:
            events->datagram_ready.fetch_add(1, std::memory_order_relaxed);
            break;
        case kNMStreamData:
            events->stream_ready.fetch_add(1, std::memory_order_relaxed);
            break;
        case kNMEndpointDied:
            events->endpoint_died.fetch_add(1, std::memory_order_relaxed);
            break;
        case kNMCloseComplete:
            events->close_complete.fetch_add(1, std::memory_order_relaxed);
            break;
        default:
            break;
    }
}

void EndpointCallback(PEndpointRef inEndpoint, void* inContext, NMCallbackCode inCode, NMErr inError, void* inCookie)
{
    EndpointEvents* events = static_cast<EndpointEvents*>(inContext);
    const CallbackActivity activity(events, inCode);
    RecordEvent(events, inEndpoint, inCode, inError, inCookie);
}

void ListenerCallback(PEndpointRef inEndpoint, void* inContext, NMCallbackCode inCode, NMErr inError, void* inCookie)
{
    ListenerContext* context = static_cast<ListenerContext*>(inContext);
    if (context == nullptr)
    {
        return;
    }

    const CallbackActivity activity(context->listener_events, inCode);
    RecordEvent(context->listener_events, inEndpoint, inCode, inError, inCookie);

    if (inCode == kNMConnectRequest)
    {
        NMErr accept_status = ProtocolAcceptConnection(
            inEndpoint,
            inCookie,
            EndpointCallback,
            static_cast<void*>(context->accepted_events));
        if (accept_status == kNMNoError)
        {
            context->listener_events->accept_attempts.fetch_add(1, std::memory_order_relaxed);
        }
        else
        {
            context->listener_events->last_error.store(accept_status, std::memory_order_relaxed);
        }
    }
}

void ReentrantCloseEndpointCallback(PEndpointRef inEndpoint, void* inContext, NMCallbackCode inCode, NMErr inError, void* inCookie)
{
    ReentrantCloseContext* context = static_cast<ReentrantCloseContext*>(inContext);
    if (context == nullptr)
    {
        return;
    }

    const CallbackActivity activity(&context->events, inCode);
    RecordEvent(&context->events, inEndpoint, inCode, inError, inCookie);

    if (inCode == kNMEndpointDied)
    {
        int expected = 0;
        if (context->close_called_from_callback.compare_exchange_strong(expected, 1, std::memory_order_relaxed))
        {
            const NMErr close_err = ProtocolCloseEndpoint(inEndpoint, true);
            context->close_result.store(close_err, std::memory_order_relaxed);
        }
    }
}

void ReentrantListenerCallback(PEndpointRef inEndpoint, void* inContext, NMCallbackCode inCode, NMErr inError, void* inCookie)
{
    ReentrantListenerContext* context = static_cast<ReentrantListenerContext*>(inContext);
    if (context == nullptr)
    {
        return;
    }

    const CallbackActivity activity(context->listener_events, inCode);
    RecordEvent(context->listener_events, inEndpoint, inCode, inError, inCookie);

    if (inCode == kNMConnectRequest)
    {
        NMErr accept_status = ProtocolAcceptConnection(
            inEndpoint,
            inCookie,
            ReentrantCloseEndpointCallback,
            static_cast<void*>(context->accepted_context));
        if (accept_status == kNMNoError)
        {
            context->listener_events->accept_attempts.fetch_add(1, std::memory_order_relaxed);
        }
        else
        {
            context->listener_events->last_error.store(accept_status, std::memory_order_relaxed);
        }
    }
}

void CloseEndpointIfOpen(PEndpointRef endpoint, bool orderly = false)
{
    if (endpoint != nullptr)
    {
        (void) ProtocolCloseEndpoint(endpoint, orderly);
    }
}

void SetEndpointTimeoutIfOpen(PEndpointRef endpoint, NMUInt32 timeout_ms)
{
    if (endpoint != nullptr)
    {
        (void) ProtocolSetTimeout(endpoint, timeout_ms);
    }
}

bool WaitForEndpointToBecomeInactive(PEndpointRef endpoint,
                                     std::chrono::milliseconds timeout = kOpenPlayCloseDrainTimeout)
{
    if (endpoint == nullptr)
    {
        return true;
    }

    const auto deadline = std::chrono::steady_clock::now() + timeout;
    while (std::chrono::steady_clock::now() < deadline)
    {
        if (!ProtocolIsAlive(endpoint))
        {
            return true;
        }
        (void) ProtocolIdle(endpoint);
        // OBERIN_ALLOW_TEST_POLL_SLEEP: bounded poll interval while waiting for endpoint shutdown progress.
        std::this_thread::sleep_for(kOpenPlayPumpInterval);
    }

    return !ProtocolIsAlive(endpoint);
}

bool WaitForEndpointSetToBecomeInactive(PEndpointRef listener_endpoint,
                                        PEndpointRef client_endpoint,
                                        PEndpointRef accepted_endpoint)
{
    return WaitForEndpointToBecomeInactive(client_endpoint)
        && WaitForEndpointToBecomeInactive(accepted_endpoint)
        && WaitForEndpointToBecomeInactive(listener_endpoint);
}

bool WaitForCloseCallbacksToReturn(const EndpointEvents& listener,
                                   const EndpointEvents& client,
                                   const EndpointEvents& accepted)
{
    const auto finished = [&]() {
        for (const EndpointEvents* events : {&listener, &client, &accepted})
        {
            if (events->close_callbacks_returned.load(std::memory_order_acquire) == 0 ||
                events->callbacks_active.load(std::memory_order_acquire) != 0)
                return false;
        }
        return true;
    };
    const auto deadline = std::chrono::steady_clock::now() + kOpenPlayCloseDrainTimeout;
    while (!finished() && std::chrono::steady_clock::now() < deadline)
    {
        // OBERIN_ALLOW_TEST_POLL_SLEEP: bounded wait for all three close callbacks and nested work.
        std::this_thread::sleep_for(kOpenPlayPumpInterval);
    }
    return finished();
}

bool HasUnexpectedCallbackError(const EndpointEvents& events)
{
    return events.last_error.load(std::memory_order_relaxed) != kNMNoError;
}

bool SetConfigField(std::string& config, const std::string& key, const std::string& value)
{
    const std::string token = key + "=";
    const std::size_t start = config.find(token);
    if (start == std::string::npos)
    {
        if (!config.empty() && config.back() != '\t')
        {
            config.push_back('\t');
        }
        config += token;
        config += value;
        return false;
    }

    const std::size_t value_start = start + token.size();
    const std::size_t end = config.find('\t', value_start);
    config.replace(value_start, (end == std::string::npos) ? std::string::npos : end - value_start, value);
    return true;
}

bool GetConfigFieldValue(const std::string& config, const std::string& key, std::string* out_value)
{
    if (out_value == nullptr)
    {
        return false;
    }

    const std::string token = key + "=";
    const std::size_t start = config.find(token);
    if (start == std::string::npos)
    {
        return false;
    }

    const std::size_t value_start = start + token.size();
    const std::size_t end = config.find('\t', value_start);
    *out_value = config.substr(value_start, (end == std::string::npos) ? std::string::npos : end - value_start);
    return true;
}

bool ConfigValueIsTrue(const std::string& value)
{
    return value == "true" || value == "TRUE" || value == "1";
}

NMErr CreateIPConfig(std::uint16_t port, const char* host, PConfigRef* out_config,
                     int mode = kOpenPlayLoopbackMode, bool netSprocket = true)
{
    PConfigRef default_config = nullptr;
    NMErr err = ProtocolCreateConfig(
        kIPModuleType,
        kOpenPlayLoopbackGameID,
        "openplay-loopback-test",
        nullptr,
        0,
        nullptr,
        &default_config);
    if (err != kNMNoError)
    {
        return err;
    }

    std::array<char, 1024> config_buffer{};
    err = ProtocolGetConfigString(default_config, config_buffer.data(), static_cast<NMSInt16>(config_buffer.size()));
    (void) ProtocolDisposeConfig(default_config);
    if (err != kNMNoError)
    {
        return err;
    }

    std::string config_string(config_buffer.data());
    SetConfigField(config_string, "IPport", std::to_string(port));
    SetConfigField(config_string, "mode", std::to_string(mode));
    SetConfigField(config_string, "netSprocket", netSprocket ? "true" : "false");
    if (host != nullptr)
    {
        SetConfigField(config_string, "IPaddr", host);
    }

    std::vector<char> mutable_config(config_string.begin(), config_string.end());
    mutable_config.push_back('\0');

    return ProtocolCreateConfig(
        kIPModuleType,
        kOpenPlayLoopbackGameID,
        "openplay-loopback-test",
        nullptr,
        0,
        mutable_config.data(),
        out_config);
}

template <typename Predicate>
bool PumpUntil(Predicate&& predicate, PEndpointRef listener_endpoint, PEndpointRef client_endpoint, EndpointEvents& accepted_events)
{
    const auto deadline = std::chrono::steady_clock::now() + kOpenPlayLoopbackTimeout;

    while (std::chrono::steady_clock::now() < deadline)
    {
        if (predicate())
        {
            return true;
        }

        if (listener_endpoint != nullptr)
        {
            (void) ProtocolIdle(listener_endpoint);
        }
        if (client_endpoint != nullptr)
        {
            (void) ProtocolIdle(client_endpoint);
        }

        PEndpointRef accepted_endpoint = accepted_events.endpoint.load(std::memory_order_relaxed);
        if (accepted_endpoint != nullptr)
        {
            (void) ProtocolIdle(accepted_endpoint);
        }

        // OBERIN_ALLOW_TEST_POLL_SLEEP: bounded poll interval in deadline-controlled protocol pump.
        std::this_thread::sleep_for(kOpenPlayPumpInterval);
    }

    return predicate();
}

LoopbackResult RunLoopbackAttempt(std::uint16_t port)
{
    static EndpointEvents listener_events;
    static EndpointEvents accepted_events;
    static EndpointEvents client_events;
    static ListenerContext listener_context{};

    ProtocolResetStaleCallbackCount();
    ResetEvents(listener_events);
    ResetEvents(accepted_events);
    ResetEvents(client_events);
    listener_context.listener_events = &listener_events;
    listener_context.accepted_events = &accepted_events;

    PConfigRef listener_config = nullptr;
    NMErr err = CreateIPConfig(port, nullptr, &listener_config);
    if (err != kNMNoError)
    {
        return {false, false, "ProtocolCreateConfig(listener) failed with " + std::to_string(err)};
    }

    PEndpointRef listener_endpoint = nullptr;
    err = ProtocolOpenEndpoint(
        listener_config,
        ListenerCallback,
        static_cast<void*>(&listener_context),
        &listener_endpoint,
        static_cast<NMOpenFlags>(kOpenNone));
    (void) ProtocolDisposeConfig(listener_config);
    if (err != kNMNoError)
    {
        const bool retryable = IsRetryableOpenFailure(err);
        return {
            false,
            retryable,
            "ProtocolOpenEndpoint(listener) failed with "
                + std::to_string(err)
                + " "
                + BuildLoopbackStateSummary(listener_events, accepted_events, client_events)};
    }

    PConfigRef client_config = nullptr;
    err = CreateIPConfig(port, "127.0.0.1", &client_config);
    if (err != kNMNoError)
    {
        CloseEndpointIfOpen(listener_endpoint);
        return {
            false,
            false,
            "ProtocolCreateConfig(client) failed with "
                + std::to_string(err)
                + " "
                + BuildLoopbackStateSummary(listener_events, accepted_events, client_events)};
    }

    PEndpointRef client_endpoint = nullptr;
    std::atomic<bool> client_open_complete{false};
    NMErr client_open_err = kNMOpenFailedErr;
    std::thread client_open_thread([&]() {
        client_open_err = ProtocolOpenEndpoint(
            client_config,
            EndpointCallback,
            static_cast<void*>(&client_events),
            &client_endpoint,
            kOpenActive);
        client_open_complete.store(true, std::memory_order_relaxed);
    });

    bool client_open_finished = PumpUntil(
        [&]() { return client_open_complete.load(std::memory_order_relaxed); },
        listener_endpoint,
        nullptr,
        accepted_events);
    if (client_open_thread.joinable())
    {
        client_open_thread.join();
    }
    // PumpUntil enforces a soft deadline; if ProtocolOpenEndpoint finishes slightly later,
    // use the definitive completion flag after join() to avoid false timeout failures.
    client_open_finished = client_open_complete.load(std::memory_order_relaxed);

    err = client_open_err;
    (void) ProtocolDisposeConfig(client_config);
    if (!client_open_finished)
    {
        CloseEndpointIfOpen(listener_endpoint);
        return {
            false,
            true,
            "ProtocolOpenEndpoint(client) timed out "
                + BuildLoopbackStateSummary(listener_events, accepted_events, client_events)};
    }
    if (err != kNMNoError)
    {
        CloseEndpointIfOpen(listener_endpoint);
        const bool retryable = IsRetryableOpenFailure(err);
        return {
            false,
            retryable,
            "ProtocolOpenEndpoint(client) failed with "
                + std::to_string(err)
                + " "
                + BuildLoopbackStateSummary(listener_events, accepted_events, client_events)};
    }

    const bool opened = PumpUntil(
        [&]() {
            return listener_events.connect_requests.load(std::memory_order_relaxed) > 0
                && listener_events.accept_attempts.load(std::memory_order_relaxed) > 0
                && accepted_events.accept_complete.load(std::memory_order_relaxed) > 0;
        },
        listener_endpoint,
        client_endpoint,
        accepted_events);

    if (!opened)
    {
        CloseEndpointIfOpen(client_endpoint);
        PEndpointRef accepted_endpoint = accepted_events.endpoint.load(std::memory_order_relaxed);
        CloseEndpointIfOpen(accepted_endpoint);
        CloseEndpointIfOpen(listener_endpoint);
        return {
            false,
            true,
            "Timed out waiting for connect/accept callbacks "
                + BuildLoopbackStateSummary(listener_events, accepted_events, client_events)};
    }

    const char payload[] = "openplay-loopback-regression-payload";
    const NMSInt32 send_result = ProtocolSend(client_endpoint, (void*) payload, static_cast<NMUInt32>(sizeof(payload)), 0);
    if (send_result < 0 || static_cast<NMUInt32>(send_result) != sizeof(payload))
    {
        CloseEndpointIfOpen(client_endpoint);
        PEndpointRef accepted_endpoint = accepted_events.endpoint.load(std::memory_order_relaxed);
        CloseEndpointIfOpen(accepted_endpoint);
        CloseEndpointIfOpen(listener_endpoint);
        return {
            false,
            false,
            "ProtocolSend failed with "
                + std::to_string(send_result)
                + " "
                + BuildLoopbackStateSummary(listener_events, accepted_events, client_events)};
    }

    PEndpointRef accepted_endpoint = accepted_events.endpoint.load(std::memory_order_relaxed);
    if (accepted_endpoint == nullptr)
    {
        CloseEndpointIfOpen(client_endpoint);
        CloseEndpointIfOpen(listener_endpoint);
        return {
            false,
            true,
            "Accepted endpoint was not created "
                + BuildLoopbackStateSummary(listener_events, accepted_events, client_events)};
    }

    // Accepted native connections must expose their actual socket peer for auditing.
    void* peer_address = nullptr;
    const NMErr peer_error = ProtocolGetEndpointAddress(accepted_endpoint, kNMIPAddressType, &peer_address);
    const std::string peer_text = peer_address != nullptr
        ? static_cast<const char*>(peer_address)
        : "<missing>";
    const bool peer_matches = peer_error == kNMNoError
        && peer_address != nullptr
        && peer_text == "127.0.0.1";
    if (peer_address != nullptr)
    {
        CHECK(ProtocolFreeEndpointAddress(accepted_endpoint, &peer_address) == kNMNoError);
    }

    void* audit_details = nullptr;
    const NMErr details_error = ProtocolGetEndpointAddress(accepted_endpoint, kNMAuditSourceDetailsType, &audit_details);
    const bool details_match = details_error == kNMNoError
        && audit_details != nullptr
        && std::string(static_cast<const char*>(audit_details)).empty();
    if (audit_details != nullptr)
    {
        CHECK(ProtocolFreeEndpointAddress(accepted_endpoint, &audit_details) == kNMNoError);
    }

    if (!peer_matches || !details_match)
    {
        CloseEndpointIfOpen(client_endpoint);
        CloseEndpointIfOpen(accepted_endpoint);
        CloseEndpointIfOpen(listener_endpoint);
        return {false, false, "Native endpoint expected peer 127.0.0.1 and empty audit details; got peer " + peer_text};
    }

    SetEndpointTimeoutIfOpen(listener_endpoint, kOpenPlayLoopbackEndpointTimeoutMs);
    SetEndpointTimeoutIfOpen(client_endpoint, kOpenPlayLoopbackEndpointTimeoutMs);
    SetEndpointTimeoutIfOpen(accepted_endpoint, kOpenPlayLoopbackEndpointTimeoutMs);

    std::array<char, 256> recv_buffer{};
    NMFlags recv_flags = 0;
    NMUInt32 recv_size = static_cast<NMUInt32>(recv_buffer.size());
    NMErr recv_err = kNMNoDataErr;
    for (int attempt = 0; attempt < 200; ++attempt)
    {
        recv_size = static_cast<NMUInt32>(recv_buffer.size());
        recv_flags = 0;
        recv_err = ProtocolReceive(accepted_endpoint, recv_buffer.data(), &recv_size, &recv_flags);
        if (recv_err == kNMNoError)
        {
            break;
        }
        if (recv_err != kNMNoDataErr)
        {
            break;
        }
        (void) ProtocolIdle(accepted_endpoint);
        // OBERIN_ALLOW_TEST_POLL_SLEEP: bounded receive retry cadence while endpoint stays active.
        std::this_thread::sleep_for(kOpenPlayPumpInterval);
    }

    CloseEndpointIfOpen(client_endpoint);
    CloseEndpointIfOpen(accepted_endpoint);
    CloseEndpointIfOpen(listener_endpoint);

    if (!WaitForEndpointSetToBecomeInactive(listener_endpoint, client_endpoint, accepted_endpoint) ||
        !WaitForCloseCallbacksToReturn(listener_events, client_events, accepted_events))
    {
        return {
            false,
            false,
            "Timed out waiting for loopback endpoint teardown "
                + BuildLoopbackStateSummary(listener_events, accepted_events, client_events)};
    }

    if (HasUnexpectedCallbackError(listener_events)
        || HasUnexpectedCallbackError(accepted_events)
        || HasUnexpectedCallbackError(client_events))
    {
        return {
            false,
            false,
            "Unexpected callback error during loopback flow "
                + BuildLoopbackStateSummary(listener_events, accepted_events, client_events)};
    }

    const NMUInt32 stale_callbacks = ProtocolGetStaleCallbackCount();
    if (stale_callbacks > kMaxLoopbackStaleCallbacks)
    {
        return {
            false,
            false,
            "Observed excessive stale OpenPlay callbacks during loopback flow: "
                + std::to_string(stale_callbacks)
                + " (budget="
                + std::to_string(kMaxLoopbackStaleCallbacks)
                + ") "
                + BuildLoopbackStateSummary(listener_events, accepted_events, client_events)};
    }

    if (recv_err != kNMNoError)
    {
        return {
            false,
            false,
            "ProtocolReceive failed with "
                + std::to_string(recv_err)
                + " "
                + BuildLoopbackStateSummary(listener_events, accepted_events, client_events)};
    }

    if (recv_size != sizeof(payload))
    {
        return {
            false,
            false,
            "Received stream payload length mismatch "
                + BuildLoopbackStateSummary(listener_events, accepted_events, client_events)};
    }

    if (std::memcmp(recv_buffer.data(), payload, sizeof(payload)) != 0)
    {
        return {
            false,
            false,
            "Received stream payload mismatch "
                + BuildLoopbackStateSummary(listener_events, accepted_events, client_events)};
    }

    return {true, false, "ok"};
}

LoopbackResult RunReentrantCloseFromEndpointDiedAttempt(std::uint16_t port)
{
    static EndpointEvents listener_events;
    static EndpointEvents client_events;
    static ReentrantCloseContext accepted_context;
    static ReentrantListenerContext listener_context{};

    ProtocolResetStaleCallbackCount();
    ResetEvents(listener_events);
    ResetEvents(client_events);
    ResetEvents(accepted_context.events);
    accepted_context.close_called_from_callback.store(0, std::memory_order_relaxed);
    accepted_context.close_result.store(kNMNoError, std::memory_order_relaxed);
    listener_context.listener_events = &listener_events;
    listener_context.accepted_context = &accepted_context;

    PConfigRef listener_config = nullptr;
    NMErr err = CreateIPConfig(port, nullptr, &listener_config);
    if (err != kNMNoError)
    {
        return {false, false, "ProtocolCreateConfig(listener) failed with " + std::to_string(err)};
    }

    PEndpointRef listener_endpoint = nullptr;
    err = ProtocolOpenEndpoint(
        listener_config,
        ReentrantListenerCallback,
        static_cast<void*>(&listener_context),
        &listener_endpoint,
        static_cast<NMOpenFlags>(kOpenNone));
    (void) ProtocolDisposeConfig(listener_config);
    if (err != kNMNoError)
    {
        const bool retryable = IsRetryableOpenFailure(err);
        return {
            false,
            retryable,
            "ProtocolOpenEndpoint(listener) failed with "
                + std::to_string(err)
                + " "
                + BuildLoopbackStateSummary(listener_events, accepted_context.events, client_events)};
    }

    PConfigRef client_config = nullptr;
    err = CreateIPConfig(port, "127.0.0.1", &client_config);
    if (err != kNMNoError)
    {
        CloseEndpointIfOpen(listener_endpoint);
        return {
            false,
            false,
            "ProtocolCreateConfig(client) failed with "
                + std::to_string(err)
                + " "
                + BuildLoopbackStateSummary(listener_events, accepted_context.events, client_events)};
    }

    PEndpointRef client_endpoint = nullptr;
    std::atomic<bool> client_open_complete{false};
    NMErr client_open_err = kNMOpenFailedErr;
    std::thread client_open_thread([&]() {
        client_open_err = ProtocolOpenEndpoint(
            client_config,
            EndpointCallback,
            static_cast<void*>(&client_events),
            &client_endpoint,
            kOpenActive);
        client_open_complete.store(true, std::memory_order_relaxed);
    });

    bool client_open_finished = PumpUntil(
        [&]() { return client_open_complete.load(std::memory_order_relaxed); },
        listener_endpoint,
        nullptr,
        accepted_context.events);
    if (client_open_thread.joinable())
    {
        client_open_thread.join();
    }
    // PumpUntil enforces a soft deadline; if ProtocolOpenEndpoint finishes slightly later,
    // use the definitive completion flag after join() to avoid false timeout failures.
    client_open_finished = client_open_complete.load(std::memory_order_relaxed);

    err = client_open_err;
    (void) ProtocolDisposeConfig(client_config);
    if (!client_open_finished)
    {
        CloseEndpointIfOpen(listener_endpoint);
        return {
            false,
            true,
            "ProtocolOpenEndpoint(client) timed out "
                + BuildLoopbackStateSummary(listener_events, accepted_context.events, client_events)};
    }
    if (err != kNMNoError)
    {
        CloseEndpointIfOpen(listener_endpoint);
        const bool retryable = IsRetryableOpenFailure(err);
        return {
            false,
            retryable,
            "ProtocolOpenEndpoint(client) failed with "
                + std::to_string(err)
                + " "
                + BuildLoopbackStateSummary(listener_events, accepted_context.events, client_events)};
    }

    const bool opened = PumpUntil(
        [&]() {
            return listener_events.connect_requests.load(std::memory_order_relaxed) > 0
                && listener_events.accept_attempts.load(std::memory_order_relaxed) > 0
                && accepted_context.events.accept_complete.load(std::memory_order_relaxed) > 0;
        },
        listener_endpoint,
        client_endpoint,
        accepted_context.events);

    if (!opened)
    {
        CloseEndpointIfOpen(client_endpoint);
        PEndpointRef accepted_endpoint = accepted_context.events.endpoint.load(std::memory_order_relaxed);
        CloseEndpointIfOpen(accepted_endpoint);
        CloseEndpointIfOpen(listener_endpoint);
        return {
            false,
            true,
            "Timed out waiting for connect/accept callbacks "
                + BuildLoopbackStateSummary(listener_events, accepted_context.events, client_events)};
    }

    PEndpointRef accepted_endpoint = accepted_context.events.endpoint.load(std::memory_order_relaxed);
    if (accepted_endpoint == nullptr)
    {
        CloseEndpointIfOpen(client_endpoint);
        CloseEndpointIfOpen(listener_endpoint);
        return {
            false,
            true,
            "Accepted endpoint was not created "
                + BuildLoopbackStateSummary(listener_events, accepted_context.events, client_events)};
    }

    SetEndpointTimeoutIfOpen(listener_endpoint, kOpenPlayLoopbackEndpointTimeoutMs);
    SetEndpointTimeoutIfOpen(client_endpoint, kOpenPlayLoopbackEndpointTimeoutMs);
    SetEndpointTimeoutIfOpen(accepted_endpoint, kOpenPlayLoopbackEndpointTimeoutMs);

    err = ProtocolCloseEndpoint(client_endpoint, true);
    if (err != kNMNoError)
    {
        CloseEndpointIfOpen(accepted_endpoint);
        CloseEndpointIfOpen(listener_endpoint);
        return {
            false,
            false,
            "ProtocolCloseEndpoint(client) failed with "
                + std::to_string(err)
                + " "
                + BuildLoopbackStateSummary(listener_events, accepted_context.events, client_events)};
    }
    client_endpoint = nullptr;

    const bool close_observed = PumpUntil(
        [&]() {
            return accepted_context.events.endpoint_died.load(std::memory_order_relaxed) > 0
                && accepted_context.close_called_from_callback.load(std::memory_order_relaxed) > 0
                && accepted_context.events.close_complete.load(std::memory_order_relaxed) > 0;
        },
        listener_endpoint,
        nullptr,
        accepted_context.events);

    accepted_endpoint = accepted_context.events.endpoint.load(std::memory_order_relaxed);
    if (accepted_context.close_called_from_callback.load(std::memory_order_relaxed) == 0)
    {
        CloseEndpointIfOpen(accepted_endpoint);
    }
    CloseEndpointIfOpen(listener_endpoint);

    if (!WaitForEndpointSetToBecomeInactive(listener_endpoint, nullptr, accepted_endpoint) ||
        !WaitForCloseCallbacksToReturn(listener_events, client_events, accepted_context.events))
    {
        return {
            false,
            false,
            "Timed out waiting for reentrant close endpoint teardown "
                + BuildLoopbackStateSummary(listener_events, accepted_context.events, client_events)};
    }

    if (!close_observed)
    {
        return {
            false,
            true,
            "Timed out waiting for endpoint-died callback close sequence "
                + BuildLoopbackStateSummary(listener_events, accepted_context.events, client_events)};
    }

    if (accepted_context.close_result.load(std::memory_order_relaxed) != kNMNoError)
    {
        return {
            false,
            false,
            "ProtocolCloseEndpoint(from kNMEndpointDied callback) returned "
                + std::to_string(accepted_context.close_result.load(std::memory_order_relaxed))
                + " "
                + BuildLoopbackStateSummary(listener_events, accepted_context.events, client_events)};
    }

    if (HasUnexpectedCallbackError(listener_events)
        || HasUnexpectedCallbackError(accepted_context.events)
        || HasUnexpectedCallbackError(client_events))
    {
        return {
            false,
            false,
            "Unexpected callback error during reentrant close flow "
                + BuildLoopbackStateSummary(listener_events, accepted_context.events, client_events)};
    }

    const NMUInt32 stale_callbacks = ProtocolGetStaleCallbackCount();
    if (stale_callbacks > kMaxReentrantStaleCallbacks)
    {
        return {
            false,
            false,
            "Observed excessive stale OpenPlay callbacks during reentrant close flow: "
                + std::to_string(stale_callbacks)
                + " (budget="
                + std::to_string(kMaxReentrantStaleCallbacks)
                + ") "
                + BuildLoopbackStateSummary(listener_events, accepted_context.events, client_events)};
    }

    return {true, false, "ok"};
}

} // namespace

TEST_CASE("OpenPlay NetSprocket wire types remain fixed-width and packed", "[unit][openplay][abi]")
{
    REQUIRE(sizeof(NMUInt32) == 4);
    REQUIRE(sizeof(NMSInt32) == 4);
    REQUIRE(sizeof(NSpPlayerID) == 4);
    REQUIRE(sizeof(NSpMessageHeader) == 28);
    REQUIRE(sizeof(NSpJoinRequestMessage) == 104);
    REQUIRE(sizeof(NSpJoinResponseMessage) == 1312);
}

TEST_CASE("OpenPlay IP config round-trips native connection settings", "[integration][openplay][network][config]")
{
    for (const std::uint16_t port : {std::uint16_t{45678}, std::uint16_t{65535}})
    {
        CAPTURE(port);
        PConfigRef config = nullptr;
        REQUIRE(CreateIPConfig(port, "127.0.0.1", &config) == kNMNoError);
        REQUIRE(config != nullptr);

        std::array<char, 1024> buffer{};
        const NMErr read_error = ProtocolGetConfigString(config, buffer.data(), static_cast<NMSInt16>(buffer.size()));
        REQUIRE(ProtocolDisposeConfig(config) == kNMNoError);
        REQUIRE(read_error == kNMNoError);

        const std::string config_string(buffer.data());
        std::string value;
        REQUIRE(GetConfigFieldValue(config_string, "IPport", &value));
        CHECK(value == std::to_string(port));
        REQUIRE(GetConfigFieldValue(config_string, "IPaddr", &value));
        CHECK(value == "127.0.0.1");
        REQUIRE(GetConfigFieldValue(config_string, "mode", &value));
        CHECK(value == std::to_string(kOpenPlayLoopbackMode));
        REQUIRE(GetConfigFieldValue(config_string, "netSprocket", &value));
        CHECK(ConfigValueIsTrue(value));
    }
}

TEST_CASE("OpenPlay Protocol loopback accepts and transfers stream payload without UI", "[integration][openplay][network]")
{
    const char* loopbackMode = nullptr;
    SECTION("Normal hosting interfaces") {}
    SECTION("Explicit loopback-only sockets") { loopbackMode = "1"; }
    ScopedLoopbackMode mode(loopbackMode);

    const std::uint64_t port_seed = openplay::tests::BuildPortSeed("openplay_protocol_loopback");
    const int max_port_attempts = openplay::tests::PortAttemptLimit();
    LoopbackResult last_result{false, false, "No loopback attempts were made"};
    bool success = false;

    std::uint16_t attempted_port = 0;
    for (int attempt = 0; attempt < max_port_attempts; ++attempt)
    {
        const std::uint16_t port = openplay::tests::PortForAttempt(port_seed, attempt);
        attempted_port = port;
        last_result = RunLoopbackAttempt(port);
        if (last_result.success)
        {
            success = true;
            break;
        }
        if (!last_result.retryable)
        {
            break;
        }
    }

    CAPTURE(attempted_port);
    CAPTURE(max_port_attempts);
    CAPTURE(last_result.detail);
    REQUIRE(success);
}

TEST_CASE("OpenPlay Protocol close from endpoint-died callback does not deadlock", "[integration][openplay][network][deadlock]")
{
    const std::uint64_t port_seed = openplay::tests::BuildPortSeed("openplay_protocol_deadlock");
    const int max_port_attempts = openplay::tests::PortAttemptLimit();
    LoopbackResult last_result{false, false, "No loopback attempts were made"};
    bool success = false;

    std::uint16_t attempted_port = 0;
    for (int attempt = 0; attempt < max_port_attempts; ++attempt)
    {
        const std::uint16_t port = openplay::tests::PortForAttempt(port_seed, attempt);
        attempted_port = port;
        last_result = RunReentrantCloseFromEndpointDiedAttempt(port);
        if (last_result.success)
        {
            success = true;
            break;
        }
        if (!last_result.retryable)
        {
            break;
        }
    }

    CAPTURE(attempted_port);
    CAPTURE(max_port_attempts);
    CAPTURE(last_result.detail);
    REQUIRE(success);
}

TEST_CASE("OpenPlay defers receive EOF callbacks until the notifier is released",
          "[integration][openplay][network][teardown]")
{
    const ScopedLoopbackMode loopback("1");
    static EndpointEvents listener_events;
    static EndpointEvents accepted_events;
    static ListenerContext listener_context{&listener_events, &accepted_events};
    ResetEvents(listener_events);
    ResetEvents(accepted_events);
    const auto port = ChooseAvailableLoopbackPort();
    CAPTURE(port);

    PConfigRef config = nullptr;
    REQUIRE(CreateIPConfig(port, nullptr, &config, kNMStreamMode, false) == kNMNoError);
    PEndpointRef listener = nullptr;
    const NMErr opened = ProtocolOpenEndpoint(config, ListenerCallback, &listener_context,
                                              &listener, kOpenNone);
    (void) ProtocolDisposeConfig(config);
    REQUIRE(opened == kNMNoError);

    struct SessionCleanup
    {
        PEndpointRef listener;
        EndpointEvents& accepted;
#if defined(_WIN32)
        SOCKET peer = INVALID_SOCKET;
        void ClosePeer() { if (peer != INVALID_SOCKET) { closesocket(peer); peer = INVALID_SOCKET; } }
#else
        int peer = -1;
        void ClosePeer() { if (peer >= 0) { close(peer); peer = -1; } }
#endif
        ~SessionCleanup()
        {
            ClosePeer();
            CloseEndpointIfOpen(accepted.endpoint.load(std::memory_order_acquire));
            CloseEndpointIfOpen(listener);
        }
    } session{listener, accepted_events};

    session.peer = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
#if defined(_WIN32)
    REQUIRE(session.peer != INVALID_SOCKET);
#else
    REQUIRE(session.peer >= 0);
#endif
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    REQUIRE(connect(session.peer, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) == 0);
    REQUIRE(PumpUntil([&]() { return accepted_events.accept_complete.load() == 1; },
                      listener, nullptr, accepted_events));
    const auto accepted = accepted_events.endpoint.load();
    REQUIRE(accepted != nullptr);

    // Receiving EOF sets the module's deferred-disconnect flag. The documented
    // notifier exclusion must cover this callback path just as it covers reads.
    REQUIRE(ProtocolEnterNotifier(accepted, kNMNormalMode) == kNMNoError);
    session.ClosePeer();
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(1500);
    while (std::chrono::steady_clock::now() < deadline && accepted_events.endpoint_died.load() == 0)
    {
        char byte;
        NMUInt32 length = 1;
        NMFlags flags = 0;
        (void) ProtocolReceive(accepted, &byte, &length, &flags);
        (void) ProtocolIdle(accepted);
        // OBERIN_ALLOW_TEST_POLL_SLEEP: bounded observation of notifier exclusion across a worker cycle.
        std::this_thread::sleep_for(kOpenPlayPumpInterval);
    }
    const int while_locked = accepted_events.endpoint_died.load();
    const NMErr released = ProtocolLeaveNotifier(accepted, kNMNormalMode);
    REQUIRE(released == kNMNoError);
    CHECK(while_locked == 0);
    REQUIRE(PumpUntil([&]() { return accepted_events.endpoint_died.load() == 1; },
                      listener, nullptr, accepted_events));
}

#if defined(_WIN32)
TEST_CASE("OpenPlay accepts Windows socket handles above the POSIX select limit",
          "[integration][openplay][network][windows-handles]")
{
    const ScopedLoopbackMode loopback("1");
    // Initialize the normal OpenPlay module before reserving handles, so lazy
    // DLL loading cannot release low file handles during the measured setup.
    PConfigRef config = nullptr;
    REQUIRE(CreateIPConfig(0, nullptr, &config) == kNMNoError);
    REQUIRE(ProtocolDisposeConfig(config) == kNMNoError);

    struct SocketReservations
    {
        std::vector<SOCKET> sockets;
        ~SocketReservations()
        {
            for (const SOCKET socket : sockets)
                closesocket(socket);
        }
    } held;

    // The module is compiled with FD_SETSIZE=1024. Windows socket values are
    // process handles and can readily exceed it in a GUI application. Keep
    // unbound sockets alive while exercising the existing full TCP/UDP test.
    constexpr std::uintptr_t high_handle = 2048;
    constexpr std::size_t max_reservations = 4096;
    std::size_t consecutive_high = 0;
    while (held.sockets.size() < max_reservations && consecutive_high < 16)
    {
        const SOCKET socket = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        INFO("Winsock error " << WSAGetLastError());
        REQUIRE(socket != INVALID_SOCKET);
        held.sockets.push_back(socket);
        consecutive_high = static_cast<std::uintptr_t>(socket) >= high_handle
            ? consecutive_high + 1 : 0;
    }
    CAPTURE(held.sockets.size(), consecutive_high);
    REQUIRE(consecutive_high == 16);

    const auto port = ChooseAvailableLoopbackPort();
    CAPTURE(port);
    const auto result = RunLoopbackAttempt(port);
    INFO(result.detail);
    REQUIRE(result.success);
}
#endif
