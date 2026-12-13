#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <cerrno>
#include <cstdlib>
#include <string>
#include <thread>

#ifdef end
#pragma push_macro("end")
#undef end
#define OBERIN_RESTORE_TEST_CHARACTER_CREATION_end 1
#endif

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wtautological-constant-out-of-range-compare"
#endif
#include <nlohmann/json.hpp>
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

#ifdef OBERIN_RESTORE_TEST_CHARACTER_CREATION_end
#pragma pop_macro("end")
#undef OBERIN_RESTORE_TEST_CHARACTER_CREATION_end
#endif

#if defined(_WIN32)
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <signal.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

extern "C" {
#include "CharacterCreationHttpService.h"
#include "OberinVersion.h"
}
#include "ServerSocketWake.h"
#include "CharacterCreationCore.h"

namespace OberinCharacterCreationHttpServiceInternal
{
bool SendAll(SocketHandle socketHandle, const std::string& payload);
int ResolveCharacterCreationPortFromText(const char* rawValue);
std::string ResolveCharacterCreationBindAddressFromText(const char* rawValue);
std::string ResolveAuditSourceIpFromHeaderValues(const char* socketPeerIp,
                                                 const char* viewerIpHeader,
                                                 const char* forwardedFor);
}

namespace
{

#if !defined(_WIN32)
volatile sig_atomic_t gObservedSigpipe = 0;

void ObserveSigpipe(int)
{
    gObservedSigpipe = 1;
}

class ScopedSigpipeObserver
{
public:
    ScopedSigpipeObserver()
    {
        struct sigaction action = {};
        action.sa_handler = ObserveSigpipe;
        sigemptyset(&action.sa_mask);
        gObservedSigpipe = 0;
        installed_ = sigaction(SIGPIPE, &action, &previous_) == 0;
    }

    ~ScopedSigpipeObserver()
    {
        if (installed_)
        {
            sigaction(SIGPIPE, &previous_, nullptr);
        }
    }

    bool Installed() const { return installed_; }

private:
    struct sigaction previous_ = {};
    bool installed_ = false;
};
#endif

class ScopedEnvironmentOverride
{
public:
    ScopedEnvironmentOverride(const char* key, const std::string& value)
    : key_(key)
    {
        const char* existing = std::getenv(key_);
        if (existing != nullptr)
        {
            hadOriginalValue_ = true;
            originalValue_ = existing;
        }

#if defined(_WIN32)
        _putenv_s(key_, value.c_str());
#else
        setenv(key_, value.c_str(), 1);
#endif
    }

    ~ScopedEnvironmentOverride()
    {
        if (hadOriginalValue_)
        {
#if defined(_WIN32)
            _putenv_s(key_, originalValue_.c_str());
#else
            setenv(key_, originalValue_.c_str(), 1);
#endif
            return;
        }

#if defined(_WIN32)
        _putenv_s(key_, "");
#else
        unsetenv(key_);
#endif
    }

private:
    const char* key_;
    bool hadOriginalValue_ = false;
    std::string originalValue_;
};

class ScopedCharacterCreationService
{
public:
    ScopedCharacterCreationService()
    {
        ccsvc_Start();
    }

    ~ScopedCharacterCreationService()
    {
        ccsvc_Stop();
    }
};

SocketHandle CreateTcpClientSocket()
{
#if defined(_WIN32)
    // Port discovery runs before ccsvc_Start(), so the test must own its
    // Winsock lifetime instead of relying on the service to initialize it.
    struct WinsockRuntime
    {
        WinsockRuntime()
        {
            WSADATA data = {};
            result = WSAStartup(MAKEWORD(2, 2), &data);
        }

        ~WinsockRuntime()
        {
            if (result == 0)
                WSACleanup();
        }

        int result;
    };
    static const WinsockRuntime winsock;
    INFO("WSAStartup result: " << winsock.result);
    REQUIRE(winsock.result == 0);
#endif

    const SocketHandle socketHandle = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
#if defined(_WIN32)
    const int socketError = socketHandle == kInvalidSocketHandle ? WSAGetLastError() : 0;
#else
    const int socketError = socketHandle == kInvalidSocketHandle ? errno : 0;
#endif
    INFO("socket() error: " << socketError);
    REQUIRE(socketHandle != kInvalidSocketHandle);
    return socketHandle;
}

int ReserveFreeTcpPort()
{
    SocketHandle socketHandle = CreateTcpClientSocket();

    struct sockaddr_in address = {};
    address.sin_family = AF_INET;
    address.sin_port = htons(0);
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

    const int bindResult = bind(socketHandle, reinterpret_cast<struct sockaddr*>(&address), sizeof(address));
#if defined(_WIN32)
    const int bindError = bindResult != 0 ? WSAGetLastError() : 0;
#else
    const int bindError = bindResult != 0 ? errno : 0;
#endif
    INFO("bind(127.0.0.1:0) error: " << bindError);
    if (bindResult != 0)
        ServerCloseSocket(socketHandle);
    REQUIRE(bindResult == 0);

#if defined(_WIN32)
    int addressLength = sizeof(address);
#else
    socklen_t addressLength = sizeof(address);
#endif
    REQUIRE(getsockname(socketHandle, reinterpret_cast<struct sockaddr*>(&address), &addressLength) == 0);

    const int port = static_cast<int>(ntohs(address.sin_port));
    ServerCloseSocket(socketHandle);
    return port;
}

SocketHandle ConnectToCharacterCreationService(int port)
{
    SocketHandle socketHandle = CreateTcpClientSocket();

    struct sockaddr_in address = {};
    address.sin_family = AF_INET;
    address.sin_port = htons(static_cast<unsigned short>(port));
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

    REQUIRE(connect(socketHandle, reinterpret_cast<struct sockaddr*>(&address), sizeof(address)) == 0);
    return socketHandle;
}

bool SendRequest(SocketHandle socketHandle, const std::string& payload)
{
#if defined(_WIN32)
    return send(socketHandle, payload.data(), static_cast<int>(payload.size()), 0) > 0;
#else
    return send(socketHandle, payload.data(), payload.size(), 0) > 0;
#endif
}

std::string ReadSocketResponse(SocketHandle socketHandle)
{
    std::string response;
    char buffer[1024];

    while (true)
    {
#if defined(_WIN32)
        const int received = recv(socketHandle, buffer, static_cast<int>(sizeof(buffer)), 0);
#else
        const ssize_t received = recv(socketHandle, buffer, sizeof(buffer), 0);
#endif
        if (received <= 0)
        {
            break;
        }

        response.append(buffer, static_cast<size_t>(received));
    }

    return response;
}

nlohmann::json ParseResponseJsonBody(const std::string& response)
{
    const std::size_t bodySeparator = response.find("\r\n\r\n");
    REQUIRE(bodySeparator != std::string::npos);
    return nlohmann::json::parse(response.substr(bodySeparator + 4));
}

} // namespace

namespace
{
int gCharacterCreatorUpState = 1;
int gOnlinePlayerCount = 0;

class ScopedCharacterCreatorState
{
public:
    explicit ScopedCharacterCreatorState(int enabled)
    : previousState_(gCharacterCreatorUpState)
    {
        gCharacterCreatorUpState = enabled;
    }

    ~ScopedCharacterCreatorState()
    {
        gCharacterCreatorUpState = previousState_;
    }

private:
    int previousState_;
};
}

extern "C" int fi_IsCharacterCreatorUp(void)
{
    return gCharacterCreatorUpState;
}

extern "C" int pl_GetOnlinePlayerCount(void)
{
    return gOnlinePlayerCount;
}

#if !defined(_WIN32)
TEST_CASE("Character creation replies tolerate a disconnected client without SIGPIPE", "[oberin][character_creation][http_service]")
{
    const ScopedSigpipeObserver signalObserver;
    REQUIRE(signalObserver.Installed());

    int sockets[2] = {-1, -1};
    REQUIRE(socketpair(AF_UNIX, SOCK_STREAM, 0, sockets) == 0);
    ServerCloseSocket(sockets[1]);

    const bool sent = OberinCharacterCreationHttpServiceInternal::SendAll(
        sockets[0], "HTTP/1.1 200 OK\r\nContent-Length: 0\r\n\r\n");
    ServerCloseSocket(sockets[0]);

    CHECK_FALSE(sent);
    CHECK(gObservedSigpipe == 0);
}
#endif

TEST_CASE("Character creation service port parsing falls back to the default port for invalid text", "[oberin][character_creation][http_service]")
{
    CHECK(OberinCharacterCreationHttpServiceInternal::ResolveCharacterCreationPortFromText(nullptr) == 44779);
    CHECK(OberinCharacterCreationHttpServiceInternal::ResolveCharacterCreationPortFromText("") == 44779);
    CHECK(OberinCharacterCreationHttpServiceInternal::ResolveCharacterCreationPortFromText("abc") == 44779);
    CHECK(OberinCharacterCreationHttpServiceInternal::ResolveCharacterCreationPortFromText("70000") == 44779);
    CHECK(OberinCharacterCreationHttpServiceInternal::ResolveCharacterCreationPortFromText("44780") == 44780);
    CHECK(OberinCharacterCreationHttpServiceInternal::ResolveCharacterCreationPortFromText("0") == 0);
}

TEST_CASE("Character creation options expose the authoritative core choices over HTTP", "[oberin][character_creation][http_service]")
{
    const int reservedPort = ReserveFreeTcpPort();
    const ScopedEnvironmentOverride portOverride("OBERIN_CHARACTER_CREATION_PORT", std::to_string(reservedPort));
    const ScopedEnvironmentOverride addressOverride("OBERIN_CHARACTER_CREATION_BIND_ADDRESS", "127.0.0.1");
    const ScopedCharacterCreatorState enabled(1);
    const ScopedCharacterCreationService service;

    for (const char* path : {"/character-creator/options", "/character-creator/options?request=1"})
    {
        INFO(path);
        SocketHandle client = ConnectToCharacterCreationService(reservedPort);
        const std::string request = std::string("GET ") + path
            + " HTTP/1.1\r\nHost: 127.0.0.1\r\nOrigin: http://127.0.0.1:5173\r\n\r\n";
        REQUIRE(SendRequest(client, request));
        const std::string response = ReadSocketResponse(client);
        ServerCloseSocket(client);
        CHECK(response.find("HTTP/1.1 200 OK") == 0);
        CHECK(response.find("Allow: GET\r\n") != std::string::npos);
        CHECK(response.find("Access-Control-Allow-Origin: http://127.0.0.1:5173\r\n") == std::string::npos);
        CHECK(ParseResponseJsonBody(response) == nlohmann::json::parse(
            OberinCharacterCreation::BuildCharacterCreationOptionsJson()));
    }
}

TEST_CASE("Character creation options respect the disabled creation gate", "[oberin][character_creation][http_service]")
{
    const int reservedPort = ReserveFreeTcpPort();
    const ScopedEnvironmentOverride portOverride("OBERIN_CHARACTER_CREATION_PORT", std::to_string(reservedPort));
    const ScopedEnvironmentOverride addressOverride("OBERIN_CHARACTER_CREATION_BIND_ADDRESS", "127.0.0.1");
    const ScopedCharacterCreatorState disabled(0);
    const ScopedCharacterCreationService service;

    SocketHandle client = ConnectToCharacterCreationService(reservedPort);
    REQUIRE(SendRequest(client, "GET /character-creator/options HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n"));
    const std::string response = ReadSocketResponse(client);
    ServerCloseSocket(client);
    CHECK(response.find("HTTP/1.1 200 OK") == 0);
    const nlohmann::json body = ParseResponseJsonBody(response);
    CHECK(body == nlohmann::json({{"status", "Error"}, {"error", "Character Creator is offline."}}));
}

TEST_CASE("Character creation options reject preflight and other non-read methods", "[oberin][character_creation][http_service]")
{
    const int reservedPort = ReserveFreeTcpPort();
    const ScopedEnvironmentOverride portOverride("OBERIN_CHARACTER_CREATION_PORT", std::to_string(reservedPort));
    const ScopedEnvironmentOverride addressOverride("OBERIN_CHARACTER_CREATION_BIND_ADDRESS", "127.0.0.1");
    const ScopedCharacterCreatorState disabled(0);
    const ScopedCharacterCreationService service;

    SocketHandle preflight = ConnectToCharacterCreationService(reservedPort);
    REQUIRE(SendRequest(preflight,
        "OPTIONS /character-creator/options HTTP/1.1\r\nHost: 127.0.0.1\r\nOrigin: http://localhost:5173\r\n\r\n"));
    const std::string preflightResponse = ReadSocketResponse(preflight);
    ServerCloseSocket(preflight);
    CHECK(preflightResponse.find("HTTP/1.1 405 Method Not Allowed") == 0);
    CHECK(preflightResponse.find("Allow: GET\r\n") != std::string::npos);
    CHECK(preflightResponse.find("Access-Control-Allow-Origin: http://localhost:5173\r\n") == std::string::npos);
    CHECK(ParseResponseJsonBody(preflightResponse) == nlohmann::json({{"status", "Error"}, {"error", "Method not allowed."}}));

    for (const char* method : {"PUT", "POST", "DELETE"})
    {
        INFO(method);
        SocketHandle client = ConnectToCharacterCreationService(reservedPort);
        REQUIRE(SendRequest(client, std::string(method)
            + " /character-creator/options HTTP/1.1\r\nHost: 127.0.0.1\r\nContent-Length: 0\r\n\r\n"));
        const std::string response = ReadSocketResponse(client);
        ServerCloseSocket(client);
        CHECK(response.find("HTTP/1.1 405 Method Not Allowed") == 0);
        CHECK(ParseResponseJsonBody(response) == nlohmann::json({{"status", "Error"}, {"error", "Method not allowed."}}));
    }
}

TEST_CASE("Character creation HTTP defaults to loopback and accepts an explicit IPv4 address", "[oberin][character_creation][http_service]")
{
    using OberinCharacterCreationHttpServiceInternal::ResolveCharacterCreationBindAddressFromText;
    CHECK(ResolveCharacterCreationBindAddressFromText(nullptr) == "127.0.0.1");
    CHECK(ResolveCharacterCreationBindAddressFromText("") == "127.0.0.1");
    CHECK(ResolveCharacterCreationBindAddressFromText("0.0.0.0") == "0.0.0.0");
    CHECK(ResolveCharacterCreationBindAddressFromText("127.0.0.1") == "127.0.0.1");
    CHECK(ResolveCharacterCreationBindAddressFromText("192.0.2.10") == "192.0.2.10");
    for (const char* invalid : {"localhost", "::1", "127.1", "127.0.0.1:44779", " 127.0.0.1", "999.1.1.1", "127.0.0.1\n"})
    {
        INFO(invalid);
        CHECK(ResolveCharacterCreationBindAddressFromText(invalid).empty());
    }
}

TEST_CASE("Character creation HTTP service accepts an explicit loopback bind", "[oberin][character_creation][http_service]")
{
    const int reservedPort = ReserveFreeTcpPort();
    const ScopedEnvironmentOverride portOverride("OBERIN_CHARACTER_CREATION_PORT", std::to_string(reservedPort));
    const ScopedEnvironmentOverride addressOverride("OBERIN_CHARACTER_CREATION_BIND_ADDRESS", "127.0.0.1");
    const ScopedCharacterCreationService service;

    SocketHandle clientSocket = ConnectToCharacterCreationService(reservedPort);
    REQUIRE(SendRequest(clientSocket, "GET /status HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n"));
    CHECK(ParseResponseJsonBody(ReadSocketResponse(clientSocket)).at("status") == "OK");
    ServerCloseSocket(clientSocket);
}

TEST_CASE("An invalid explicit HTTP bind address leaves the requested port closed", "[oberin][character_creation][http_service]")
{
    const int reservedPort = ReserveFreeTcpPort();
    const ScopedEnvironmentOverride portOverride("OBERIN_CHARACTER_CREATION_PORT", std::to_string(reservedPort));
    const ScopedEnvironmentOverride addressOverride("OBERIN_CHARACTER_CREATION_BIND_ADDRESS", "not-an-address");
    const ScopedCharacterCreationService service;

    SocketHandle probeSocket = CreateTcpClientSocket();
    struct sockaddr_in address = {};
    address.sin_family = AF_INET;
    address.sin_port = htons(static_cast<unsigned short>(reservedPort));
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    const int connectionResult = connect(probeSocket, reinterpret_cast<struct sockaddr*>(&address), sizeof(address));
    ServerCloseSocket(probeSocket);
    CHECK(connectionResult != 0);
}

TEST_CASE("Character creation audit source prefers trusted viewer IP and otherwise uses the forwarded chain", "[oberin][character_creation][http_service]")
{
    CHECK(
        OberinCharacterCreationHttpServiceInternal::ResolveAuditSourceIpFromHeaderValues(
            "10.0.1.5",
            "198.51.100.24",
            "198.51.100.24, 203.0.113.8") == "198.51.100.24");
    CHECK(
        OberinCharacterCreationHttpServiceInternal::ResolveAuditSourceIpFromHeaderValues(
            "10.0.1.5",
            "",
            "198.51.100.24, 203.0.113.8") == "198.51.100.24");
    CHECK(
        OberinCharacterCreationHttpServiceInternal::ResolveAuditSourceIpFromHeaderValues(
            "10.0.1.5",
            "",
            "198.51.100.24") == "198.51.100.24");
    CHECK(
        OberinCharacterCreationHttpServiceInternal::ResolveAuditSourceIpFromHeaderValues(
            "10.0.1.5",
            "",
            "") == "10.0.1.5");
    CHECK(
        OberinCharacterCreationHttpServiceInternal::ResolveAuditSourceIpFromHeaderValues(
            "10.0.1.5",
            "2001:db8::25",
            "2001:db8::25, 203.0.113.8") == "2001:db8::25");
    CHECK(
        OberinCharacterCreationHttpServiceInternal::ResolveAuditSourceIpFromHeaderValues(
            "10.0.1.5",
            "",
            "2001:db8::25, 203.0.113.8") == "2001:db8::25");
}

TEST_CASE("Character creation service read timeout prevents a stalled client from blocking later requests", "[oberin][character_creation][http_service]")
{
    const int reservedPort = ReserveFreeTcpPort();
    const ScopedEnvironmentOverride characterCreationPortOverride(
        "OBERIN_CHARACTER_CREATION_PORT",
        std::to_string(reservedPort));
    const ScopedCharacterCreationService service;

    REQUIRE(ccsvc_GetPort() == reservedPort);

    SocketHandle stalledClientSocket = ConnectToCharacterCreationService(reservedPort);
    const std::string partialRequest = "GET /character-creator/status HTTP/1.1\r\nHost: 127.0.0.1\r\n";
    REQUIRE(SendRequest(stalledClientSocket, partialRequest));

    std::this_thread::sleep_for(std::chrono::milliseconds(2500));

    SocketHandle healthcheckSocket = ConnectToCharacterCreationService(reservedPort);
    const std::string fullRequest = "GET /character-creator/status HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n";
    REQUIRE(SendRequest(healthcheckSocket, fullRequest));

    const std::string response = ReadSocketResponse(healthcheckSocket);
    CHECK(response.find("HTTP/1.1 200 OK") != std::string::npos);
    const nlohmann::json responseBody = ParseResponseJsonBody(response);
    CHECK(responseBody.at("status").get<std::string>() == "OK");

    ServerCloseSocket(healthcheckSocket);
    ServerCloseSocket(stalledClientSocket);
}

TEST_CASE("Character creation service exposes a public server status endpoint with player count", "[oberin][character_creation][http_service]")
{
    const int reservedPort = ReserveFreeTcpPort();
    const ScopedEnvironmentOverride characterCreationPortOverride(
        "OBERIN_CHARACTER_CREATION_PORT",
        std::to_string(reservedPort));
    const ScopedCharacterCreationService service;

    REQUIRE(ccsvc_GetPort() == reservedPort);

    gCharacterCreatorUpState = 0;
    gOnlinePlayerCount = 7;

    SocketHandle statusSocket = ConnectToCharacterCreationService(reservedPort);
    const std::string statusRequest =
        "GET /status HTTP/1.1\r\n"
        "Host: 127.0.0.1\r\n"
        "\r\n";
    REQUIRE(SendRequest(statusSocket, statusRequest));

    const std::string statusResponse = ReadSocketResponse(statusSocket);
    CHECK(statusResponse.find("HTTP/1.1 200 OK") != std::string::npos);
    const nlohmann::json statusBody = ParseResponseJsonBody(statusResponse);
    CHECK(statusBody.at("status").get<std::string>() == "OK");
    CHECK(statusBody.at("service").get<std::string>() == "OberinServer");
    CHECK(statusBody.at("serverVersion").get<std::string>() == kBuildVersion);
    CHECK(statusBody.at("playersOnline").get<int>() == 7);
    CHECK_FALSE(statusBody.at("characterCreatorOnline").get<bool>());
    ServerCloseSocket(statusSocket);

    gCharacterCreatorUpState = 1;
    gOnlinePlayerCount = 0;
}

TEST_CASE("Character creation service accepts query strings on public status endpoints", "[oberin][character_creation][http_service]")
{
    const int reservedPort = ReserveFreeTcpPort();
    const ScopedEnvironmentOverride characterCreationPortOverride(
        "OBERIN_CHARACTER_CREATION_PORT",
        std::to_string(reservedPort));
    const ScopedCharacterCreationService service;

    REQUIRE(ccsvc_GetPort() == reservedPort);

    SocketHandle statusSocket = ConnectToCharacterCreationService(reservedPort);
    const std::string statusRequest =
        "GET /status?oberin_request_ts=1 HTTP/1.1\r\n"
        "Host: 127.0.0.1\r\n"
        "Origin: http://127.0.0.1:5173\r\n"
        "\r\n";
    REQUIRE(SendRequest(statusSocket, statusRequest));

    const std::string statusResponse = ReadSocketResponse(statusSocket);
    CHECK(statusResponse.find("HTTP/1.1 200 OK") != std::string::npos);
    const nlohmann::json statusBody = ParseResponseJsonBody(statusResponse);
    CHECK(statusBody.at("status").get<std::string>() == "OK");
    CHECK(statusResponse.find("Access-Control-Allow-Origin: http://127.0.0.1:5173") == std::string::npos);
    ServerCloseSocket(statusSocket);

    SocketHandle healthSocket = ConnectToCharacterCreationService(reservedPort);
    const std::string healthRequest =
        "GET /character-creator/status?oberin_request_ts=1 HTTP/1.1\r\n"
        "Host: 127.0.0.1\r\n"
        "Origin: http://127.0.0.1:5173\r\n"
        "\r\n";
    REQUIRE(SendRequest(healthSocket, healthRequest));

    const std::string healthResponse = ReadSocketResponse(healthSocket);
    CHECK(healthResponse.find("HTTP/1.1 200 OK") != std::string::npos);
    const nlohmann::json healthBody = ParseResponseJsonBody(healthResponse);
    CHECK(healthBody.at("status").get<std::string>() == "OK");
    ServerCloseSocket(healthSocket);
}

TEST_CASE("Native character creation service omits cross-origin browser access headers", "[oberin][character_creation][http_service]")
{
    const int reservedPort = ReserveFreeTcpPort();
    const ScopedEnvironmentOverride characterCreationPortOverride(
        "OBERIN_CHARACTER_CREATION_PORT",
        std::to_string(reservedPort));
    const ScopedCharacterCreationService service;

    REQUIRE(ccsvc_GetPort() == reservedPort);

    SocketHandle trustedOriginSocket = ConnectToCharacterCreationService(reservedPort);
    const std::string trustedOriginRequest =
        "GET /character-creator/status HTTP/1.1\r\n"
        "Host: 127.0.0.1\r\n"
        "Origin: http://127.0.0.1:18081\r\n"
        "\r\n";
    REQUIRE(SendRequest(trustedOriginSocket, trustedOriginRequest));

    const std::string trustedOriginResponse = ReadSocketResponse(trustedOriginSocket);
    CHECK(trustedOriginResponse.find("Access-Control-Allow-Origin:") == std::string::npos);
    CHECK(trustedOriginResponse.find("Access-Control-Allow-Private-Network:") == std::string::npos);
    ServerCloseSocket(trustedOriginSocket);

    SocketHandle nonLoopbackOriginSocket = ConnectToCharacterCreationService(reservedPort);
    const std::string nonLoopbackOriginRequest =
        "GET /character-creator/status HTTP/1.1\r\n"
        "Host: 127.0.0.1\r\n"
        "Origin: https://oberin.example.com\r\n"
        "\r\n";
    REQUIRE(SendRequest(nonLoopbackOriginSocket, nonLoopbackOriginRequest));

    const std::string nonLoopbackOriginResponse = ReadSocketResponse(nonLoopbackOriginSocket);
    CHECK(nonLoopbackOriginResponse.find("Access-Control-Allow-Origin:") == std::string::npos);
    CHECK(nonLoopbackOriginResponse.find("Access-Control-Allow-Private-Network: true") == std::string::npos);
    ServerCloseSocket(nonLoopbackOriginSocket);

    SocketHandle disallowedOriginSocket = ConnectToCharacterCreationService(reservedPort);
    const std::string disallowedOriginRequest =
        "GET /character-creator/status HTTP/1.1\r\n"
        "Host: 127.0.0.1\r\n"
        "Origin: https://untrusted.example.com\r\n"
        "\r\n";
    REQUIRE(SendRequest(disallowedOriginSocket, disallowedOriginRequest));

    const std::string disallowedOriginResponse = ReadSocketResponse(disallowedOriginSocket);
    CHECK(disallowedOriginResponse.find("Access-Control-Allow-Origin: https://untrusted.example.com") == std::string::npos);
    ServerCloseSocket(disallowedOriginSocket);

    SocketHandle preflightSocket = ConnectToCharacterCreationService(reservedPort);
    REQUIRE(SendRequest(preflightSocket,
        "OPTIONS /create HTTP/1.1\r\n"
        "Host: 127.0.0.1\r\n"
        "Origin: http://127.0.0.1:18081\r\n\r\n"));
    const std::string preflightResponse = ReadSocketResponse(preflightSocket);
    CHECK(preflightResponse.find("HTTP/1.1 405 Method Not Allowed") != std::string::npos);
    CHECK(preflightResponse.find("Access-Control-Allow-") == std::string::npos);
    ServerCloseSocket(preflightSocket);
}

TEST_CASE("Character creation service private health endpoint stays healthy even when character creator is offline", "[oberin][character_creation][http_service]")
{
    const int reservedPort = ReserveFreeTcpPort();
    const ScopedEnvironmentOverride characterCreationPortOverride(
        "OBERIN_CHARACTER_CREATION_PORT",
        std::to_string(reservedPort));
    const ScopedCharacterCreationService service;

    REQUIRE(ccsvc_GetPort() == reservedPort);

    gCharacterCreatorUpState = 0;
    SocketHandle healthSocket = ConnectToCharacterCreationService(reservedPort);
    const std::string healthRequest =
        "GET /private/health HTTP/1.1\r\n"
        "Host: 127.0.0.1\r\n"
        "\r\n";
    REQUIRE(SendRequest(healthSocket, healthRequest));

    const std::string healthResponse = ReadSocketResponse(healthSocket);
    CHECK(healthResponse.find("HTTP/1.1 200 OK") != std::string::npos);
    const nlohmann::json healthBody = ParseResponseJsonBody(healthResponse);
    CHECK(healthBody.at("status").get<std::string>() == "OK");
    CHECK(healthBody.at("service").get<std::string>() == "OberinServer");
    CHECK_FALSE(healthBody.at("characterCreatorOnline").get<bool>());
    ServerCloseSocket(healthSocket);

    gCharacterCreatorUpState = 1;
}

TEST_CASE("Character creation service rejects malformed Content-Length requests", "[oberin][character_creation][http_service]")
{
    const int reservedPort = ReserveFreeTcpPort();
    const ScopedEnvironmentOverride characterCreationPortOverride(
        "OBERIN_CHARACTER_CREATION_PORT",
        std::to_string(reservedPort));
    const ScopedCharacterCreationService service;

    REQUIRE(ccsvc_GetPort() == reservedPort);

    SocketHandle malformedContentLengthSocket = ConnectToCharacterCreationService(reservedPort);
    const std::string malformedContentLengthRequest =
        "POST /create HTTP/1.1\r\n"
        "Host: 127.0.0.1\r\n"
        "Content-Length: -1\r\n"
        "\r\n";
    REQUIRE(SendRequest(malformedContentLengthSocket, malformedContentLengthRequest));

    const std::string response = ReadSocketResponse(malformedContentLengthSocket);
    CHECK(response.find("400 Bad Request") != std::string::npos);
    CHECK(response.find("Unable to read HTTP request.") != std::string::npos);
    ServerCloseSocket(malformedContentLengthSocket);
}
