// Oberin server-owned native account HTTP service.
// Public product traffic stays intentionally narrow: one general server status
// endpoint plus the explicit Character Creator status/options/create routes. Keeping
// those seams separate lets the splash/login UI reason about server reachability
// and player count without conflating that with Character Creator availability.
// Deployment/runtime health checks still use a dedicated /private/* path so
// feature status does not become the container/ECS liveness contract.

#include "CharacterCreationHttpService.h"

#include "CharacterCreationCore.h"
#include "OberinVersion.h"
#include "ServerNotificationService.h"
#include "ServerSocketWake.h"

#include <atomic>
#include <cctype>
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <memory>
#include <limits>
#include <sstream>
#include <string>
#include <thread>
#include <chrono>
#include <unordered_map>
#include <vector>

#ifdef end
#pragma push_macro("end")
#undef end
#define OBERIN_RESTORE_CHARACTER_CREATION_end 1
#endif

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wtautological-constant-out-of-range-compare"
#endif
#include <nlohmann/json.hpp>
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

#ifdef OBERIN_RESTORE_CHARACTER_CREATION_end
#pragma pop_macro("end")
#undef OBERIN_RESTORE_CHARACTER_CREATION_end
#endif

#if defined(_WIN32)
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
#endif

constexpr int kDefaultCharacterCreationPort = 44779;
constexpr size_t kMaxRequestBytes = 64 * 1024;
constexpr int kListenBacklog = 16;
constexpr int kClientReadTimeoutMilliseconds = 2000;
constexpr int kClientTotalReadTimeoutMilliseconds = 5000;
constexpr std::size_t kDefaultMaxCharacterCreationWorkers = 64;

namespace OberinCharacterCreationHttpServiceInternal
{
bool SendAll(SocketHandle socketHandle, const std::string& payload)
{
#if defined(SO_NOSIGPIPE)
    const int enableNoSigPipe = 1;
    if (setsockopt(socketHandle, SOL_SOCKET, SO_NOSIGPIPE,
                   reinterpret_cast<const char*>(&enableNoSigPipe),
                   sizeof(enableNoSigPipe)) != 0)
    {
        return false;
    }
#endif

    int sendFlags = 0;
#if defined(MSG_NOSIGNAL)
    sendFlags |= MSG_NOSIGNAL;
#endif

    // A client may close while its request is being processed. Report a failed
    // reply without allowing SIGPIPE to terminate the server.
    size_t totalSent = 0;
    while (totalSent < payload.size())
    {
#if defined(_WIN32)
        const int sent = send(socketHandle, payload.data() + totalSent,
                              static_cast<int>(payload.size() - totalSent), sendFlags);
#else
        const ssize_t sent = send(socketHandle, payload.data() + totalSent,
                                  payload.size() - totalSent, sendFlags);
#endif
        if (sent <= 0)
        {
            return false;
        }
        totalSent += static_cast<size_t>(sent);
    }
    return true;
}

std::string TrimAuditWhitespace(const std::string& value)
{
    size_t start = 0;
    size_t valueEnd = value.size();

    while (start < valueEnd && std::isspace(static_cast<unsigned char>(value[start])) != 0)
    {
        ++start;
    }
    while (valueEnd > start && std::isspace(static_cast<unsigned char>(value[valueEnd - 1])) != 0)
    {
        --valueEnd;
    }

    return value.substr(start, valueEnd - start);
}

std::string NormalizeAuditIpCandidate(const std::string& rawValue)
{
    std::string candidate = TrimAuditWhitespace(rawValue);
    if (candidate.size() >= 2 && candidate.front() == '[' && candidate.back() == ']')
    {
        candidate = candidate.substr(1, candidate.size() - 2);
    }

    const size_t zoneIndex = candidate.find('%');
    if (zoneIndex != std::string::npos)
    {
        candidate = candidate.substr(0, zoneIndex);
    }

    return TrimAuditWhitespace(candidate);
}

bool IsValidAuditIpv4Address(const std::string& value)
{
    const std::string normalizedValue = NormalizeAuditIpCandidate(value);
    if (normalizedValue.empty())
    {
        return false;
    }

    struct in_addr address = {};
    if (inet_pton(AF_INET, normalizedValue.c_str(), &address) == 1)
    {
        return true;
    }

    struct in6_addr address6 = {};
    return inet_pton(AF_INET6, normalizedValue.c_str(), &address6) == 1;
}

std::string ResolveAuditSourceIpFromHeaderValues(const char* socketPeerIp,
                                                 const char* viewerIpHeader,
                                                 const char* forwardedFor)
{
    const std::string trustedViewerIp = TrimAuditWhitespace(viewerIpHeader == nullptr ? "" : viewerIpHeader);
    if (IsValidAuditIpv4Address(trustedViewerIp))
    {
        return NormalizeAuditIpCandidate(trustedViewerIp);
    }

    const std::string forwardedForValue = forwardedFor == nullptr ? "" : forwardedFor;
    std::vector<std::string> forwardedForEntries;
    size_t tokenStart = 0;
    while (tokenStart <= forwardedForValue.size())
    {
        const size_t comma = forwardedForValue.find(',', tokenStart);
        const size_t tokenEnd = comma == std::string::npos ? forwardedForValue.size() : comma;
        const std::string token = TrimAuditWhitespace(forwardedForValue.substr(tokenStart, tokenEnd - tokenStart));
        if (!token.empty())
        {
            forwardedForEntries.push_back(token);
        }
        if (comma == std::string::npos)
        {
            break;
        }
        tokenStart = comma + 1;
    }

    if (forwardedForEntries.size() >= 2)
    {
        const std::string candidate = forwardedForEntries[forwardedForEntries.size() - 2];
        if (IsValidAuditIpv4Address(candidate))
        {
            return NormalizeAuditIpCandidate(candidate);
        }
    }
    if (forwardedForEntries.size() == 1 && IsValidAuditIpv4Address(forwardedForEntries[0]))
    {
        return NormalizeAuditIpCandidate(forwardedForEntries[0]);
    }

    const std::string socketPeer = TrimAuditWhitespace(socketPeerIp == nullptr ? "" : socketPeerIp);
    if (IsValidAuditIpv4Address(socketPeer))
    {
        return NormalizeAuditIpCandidate(socketPeer);
    }

    return socketPeer;
}

int ResolveCharacterCreationPortFromText(const char* rawValue)
{
    if (rawValue == nullptr || rawValue[0] == '\0')
    {
        return kDefaultCharacterCreationPort;
    }

    errno = 0;
    char* parseEnd = nullptr;
    const long parsedValue = strtol(rawValue, &parseEnd, 10);
    if (errno == ERANGE ||
        parseEnd == rawValue ||
        parseEnd == nullptr ||
        *parseEnd != '\0' ||
        parsedValue < 0 ||
        parsedValue > 65535)
    {
        fprintf(stderr,
                "[CharacterCreationService] Invalid OBERIN_CHARACTER_CREATION_PORT=%s, using default %d.\n",
                rawValue,
                kDefaultCharacterCreationPort);
        return kDefaultCharacterCreationPort;
    }

    return static_cast<int>(parsedValue);
}

std::string ResolveCharacterCreationBindAddressFromText(const char* rawValue)
{
    // Fresh worlds accept signups. Keep the HTTP service local until an
    // operator explicitly configures a network interface.
    if (rawValue == nullptr || rawValue[0] == '\0')
    {
        return "127.0.0.1";
    }

    struct in_addr address = {};
    if (inet_pton(AF_INET, rawValue, &address) != 1)
    {
        return {};
    }
    return rawValue;
}
} // namespace OberinCharacterCreationHttpServiceInternal

namespace
{

extern "C" int fi_IsCharacterCreatorUp(void);
extern "C" int pl_GetOnlinePlayerCount(void);

using ordered_json = nlohmann::ordered_json;
using OberinCharacterCreationHttpServiceInternal::SendAll;

std::string FormatClientAddress(const struct sockaddr_in& clientAddress)
{
    char buffer[INET_ADDRSTRLEN] = {};
    const char* converted = inet_ntop(AF_INET, &clientAddress.sin_addr, buffer, sizeof(buffer));
    return converted == nullptr ? std::string() : std::string(converted);
}

struct HttpRequest
{
    std::string method;
    std::string path;
    std::string body;
    std::string origin;
    std::string userAgent;
    std::string forwardedFor;
    std::string viewerIpHeader;
    std::string cloudFrontRequestId;
    std::string serverId;
};

struct HttpHeaderMetadata
{
    size_t contentLength = 0;
    bool hasUnsupportedTransferEncoding = false;
};

std::mutex gCharacterCreationServiceMutex;
std::thread* gCharacterCreationServiceThread = nullptr;
std::atomic<bool> gCharacterCreationServiceRunning(false);
SocketHandle gCharacterCreationListenerSocket = kInvalidSocketHandle;
ServerSocketWakePair gCharacterCreationWakePair;
int gCharacterCreationPort = kDefaultCharacterCreationPort;
std::string gCharacterCreationBindAddress = "127.0.0.1";
std::mutex gCharacterCreationWorkerMutex;

struct CharacterCreationWorkerEntry
{
    std::thread thread;
    std::shared_ptr<std::atomic<bool>> completed;
};

std::vector<CharacterCreationWorkerEntry> gCharacterCreationWorkers;

std::size_t ResolveCharacterCreationWorkerLimit()
{
    static const std::size_t value = []() -> std::size_t {
        const char* rawValue = getenv("OBERIN_CHARACTER_CREATION_MAX_WORKERS");
        if (rawValue == nullptr || rawValue[0] == '\0')
        {
            return kDefaultMaxCharacterCreationWorkers;
        }

        errno = 0;
        char* parseEnd = nullptr;
        const unsigned long parsedValue = strtoul(rawValue, &parseEnd, 10);
        if (errno == ERANGE ||
            parseEnd == rawValue ||
            parseEnd == nullptr ||
            *parseEnd != '\0' ||
            parsedValue < 1UL ||
            parsedValue > 4096UL)
        {
            return kDefaultMaxCharacterCreationWorkers;
        }

        return static_cast<std::size_t>(parsedValue);
    }();
    return value;
}

#if defined(_WIN32)
bool EnsureWinsockInitialized()
{
    static bool initialized = false;
    static bool attempted = false;

    if (attempted)
    {
        return initialized;
    }

    attempted = true;
    WSADATA wsaData;
    initialized = WSAStartup(MAKEWORD(2, 2), &wsaData) == 0;
    if (!initialized)
    {
        fprintf(stderr, "[CharacterCreationService] WSAStartup failed.\n");
    }
    return initialized;
}
#endif

std::string Trim(const std::string& value)
{
    size_t start = 0;
    size_t valueEnd = value.size();

    while (start < valueEnd && std::isspace(static_cast<unsigned char>(value[start])) != 0)
    {
        ++start;
    }
    while (valueEnd > start && std::isspace(static_cast<unsigned char>(value[valueEnd - 1])) != 0)
    {
        --valueEnd;
    }

    return value.substr(start, valueEnd - start);
}

std::string ToLower(const std::string& value)
{
    std::string lowered = value;
    for (char& c : lowered)
    {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return lowered;
}

std::string SanitizeAuditDetailValue(const std::string& value)
{
    std::string sanitized;
    sanitized.reserve(value.size());

    for (const char c : value)
    {
        if (c == '\\' || c == '"')
        {
            sanitized.push_back('\\');
            sanitized.push_back(c);
            continue;
        }

        if (static_cast<unsigned char>(c) < 0x20u)
        {
            sanitized.push_back(' ');
            continue;
        }

        sanitized.push_back(c);
    }

    return Trim(sanitized);
}

void CopyAuditMetadataField(char* destination, size_t destinationSize, const std::string& rawValue)
{
    if (destination == nullptr || destinationSize == 0)
    {
        return;
    }

    const std::string sanitizedValue = SanitizeAuditDetailValue(rawValue);
    std::snprintf(destination, destinationSize, "%s", sanitizedValue.c_str());
}

struct ResolvedAuditSource
{
    std::string ip;
    std::string kind;
};

ResolvedAuditSource ResolveRequestAuditSource(const HttpRequest& request, const std::string& socketPeerIp)
{
    const std::string trustedViewerIp =
        OberinCharacterCreationHttpServiceInternal::TrimAuditWhitespace(request.viewerIpHeader);
    if (OberinCharacterCreationHttpServiceInternal::IsValidAuditIpv4Address(trustedViewerIp))
    {
        return {trustedViewerIp, "cloudfront-viewer-ip"};
    }

    const std::string forwardedFor =
        OberinCharacterCreationHttpServiceInternal::TrimAuditWhitespace(request.forwardedFor);
    const std::string resolvedForwardedForIp =
        OberinCharacterCreationHttpServiceInternal::ResolveAuditSourceIpFromHeaderValues(
            socketPeerIp.c_str(),
            "",
            forwardedFor.c_str());
    if (!forwardedFor.empty() && !resolvedForwardedForIp.empty() && resolvedForwardedForIp != Trim(socketPeerIp))
    {
        return {resolvedForwardedForIp, "x-forwarded-for"};
    }

    return {
        OberinCharacterCreationHttpServiceInternal::ResolveAuditSourceIpFromHeaderValues(
            socketPeerIp.c_str(),
            request.viewerIpHeader.c_str(),
            request.forwardedFor.c_str()),
        "socket-peer",
    };
}

notifysvc_AuditSourceMetadata BuildAuditSourceMetadata(const HttpRequest& request,
                                                       const std::string& socketPeerIp,
                                                       const ResolvedAuditSource& resolvedSource)
{
    notifysvc_AuditSourceMetadata metadata = {};
    CopyAuditMetadataField(metadata.kind, sizeof(metadata.kind), resolvedSource.kind);
    CopyAuditMetadataField(metadata.peerIp, sizeof(metadata.peerIp), socketPeerIp);
    CopyAuditMetadataField(metadata.origin, sizeof(metadata.origin), request.origin);
    CopyAuditMetadataField(metadata.userAgent, sizeof(metadata.userAgent), request.userAgent);
    CopyAuditMetadataField(metadata.cloudFrontRequestId, sizeof(metadata.cloudFrontRequestId), request.cloudFrontRequestId);
    CopyAuditMetadataField(metadata.serverId, sizeof(metadata.serverId), request.serverId);
    CopyAuditMetadataField(metadata.viewerIpHeader, sizeof(metadata.viewerIpHeader), request.viewerIpHeader);
    CopyAuditMetadataField(metadata.forwardedFor, sizeof(metadata.forwardedFor), request.forwardedFor);
    CopyAuditMetadataField(metadata.path, sizeof(metadata.path), request.path);
    return metadata;
}


int ResolveCharacterCreationPort()
{
    const char* rawValue = getenv("OBERIN_CHARACTER_CREATION_PORT");
    return OberinCharacterCreationHttpServiceInternal::ResolveCharacterCreationPortFromText(rawValue);
}

std::string DumpJsonBody(const ordered_json& payload)
{
    return payload.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
}

std::string BuildJsonStatusBody(const std::string& status, const std::string& errorMessage)
{
    ordered_json payload = {
        {"status", status},
    };

    if (errorMessage.empty())
    {
        return DumpJsonBody(payload);
    }

    payload["error"] = errorMessage;
    return DumpJsonBody(payload);
}

std::string BuildJsonHealthBody(bool characterCreatorEnabled)
{
    return DumpJsonBody(ordered_json{
        {"status", "OK"},
        {"service", "OberinServer"},
        {"characterCreatorOnline", characterCreatorEnabled},
    });
}

std::string BuildJsonServerStatusBody(bool characterCreatorEnabled, int playersOnline)
{
    return DumpJsonBody(ordered_json{
        {"status", "OK"},
        {"service", "OberinServer"},
        {"serverVersion", kBuildVersion},
        {"playersOnline", playersOnline < 0 ? 0 : playersOnline},
        {"characterCreatorOnline", characterCreatorEnabled},
    });
}

std::string BuildHttpResponse(
    int statusCode,
    const char* reasonPhrase,
    const std::string& body,
    const char* allowedMethods)
{
    std::ostringstream response;
    response << "HTTP/1.1 " << statusCode << ' ' << reasonPhrase << "\r\n";
    response << "Content-Type: application/json\r\n";
    response << "Content-Length: " << body.size() << "\r\n";
    response << "Connection: close\r\n";
    response << "Allow: " << allowedMethods << "\r\n";
    response << "\r\n";
    response << body;
    return response.str();
}

void WakeCharacterCreationServiceListener()
{
    ServerSignalWakeSocket(&gCharacterCreationWakePair);
}

bool ReceiveHttpRequest(SocketHandle socketHandle, std::string& requestData)
{
    char buffer[4096];
    size_t headerEnd = std::string::npos;
    size_t contentLength = 0;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(kClientTotalReadTimeoutMilliseconds);

    requestData.clear();

    while (requestData.size() < kMaxRequestBytes)
    {
        if (std::chrono::steady_clock::now() >= deadline)
        {
            return false;
        }

#if defined(_WIN32)
        const int received = recv(socketHandle, buffer, static_cast<int>(sizeof(buffer)), 0);
#else
        const ssize_t received = recv(socketHandle, buffer, sizeof(buffer), 0);
#endif
        if (received <= 0)
        {
            return false;
        }

        requestData.append(buffer, static_cast<size_t>(received));
        headerEnd = requestData.find("\r\n\r\n");
        if (headerEnd == std::string::npos)
        {
            continue;
        }

        const std::string headers = requestData.substr(0, headerEnd + 4);
        std::istringstream headerStream(headers);
        std::string headerLine;
        while (std::getline(headerStream, headerLine))
        {
            if (!headerLine.empty() && headerLine.back() == '\r')
            {
                headerLine.pop_back();
            }

            const size_t separator = headerLine.find(':');
            if (separator == std::string::npos)
            {
                continue;
            }

            const std::string headerName = ToLower(Trim(headerLine.substr(0, separator)));
            if (headerName != "content-length")
            {
                continue;
            }

            const std::string contentLengthValue = Trim(headerLine.substr(separator + 1));
            errno = 0;
            char* contentLengthEnd = nullptr;
            const unsigned long parsedContentLength = strtoul(contentLengthValue.c_str(), &contentLengthEnd, 10);
            if (contentLengthEnd == contentLengthValue.c_str()
                || contentLengthEnd == nullptr
                || *contentLengthEnd != '\0'
                || errno == ERANGE)
            {
                return false;
            }
            contentLength = static_cast<size_t>(parsedContentLength);
            break;
        }

        const size_t maximumRequestSize = (std::numeric_limits<size_t>::max)();
        if (headerEnd > (maximumRequestSize - 4u)
            || contentLength > (maximumRequestSize - (headerEnd + 4u)))
        {
            return false;
        }

        if (requestData.size() >= headerEnd + 4 + contentLength)
        {
            return true;
        }
    }

    return false;
}

bool ConfigureClientReadTimeout(SocketHandle socketHandle)
{
#if defined(_WIN32)
    const DWORD timeoutMilliseconds = static_cast<DWORD>(kClientReadTimeoutMilliseconds);
    return setsockopt(
               socketHandle,
               SOL_SOCKET,
               SO_RCVTIMEO,
               reinterpret_cast<const char*>(&timeoutMilliseconds),
               sizeof(timeoutMilliseconds)) == 0;
#else
    struct timeval timeout = {};
    timeout.tv_sec = kClientReadTimeoutMilliseconds / 1000;
    timeout.tv_usec = (kClientReadTimeoutMilliseconds % 1000) * 1000;
    return setsockopt(
               socketHandle,
               SOL_SOCKET,
               SO_RCVTIMEO,
               &timeout,
               sizeof(timeout)) == 0;
#endif
}

bool ParseHttpRequest(const std::string& requestData, HttpRequest& request, std::string& errorMessage)
{
    const size_t headerEnd = requestData.find("\r\n\r\n");
    if (headerEnd == std::string::npos)
    {
        errorMessage = "Malformed HTTP request.";
        return false;
    }

    const size_t requestLineEnd = requestData.find("\r\n");
    if (requestLineEnd == std::string::npos)
    {
        errorMessage = "Missing HTTP request line.";
        return false;
    }

    const std::string requestLine = requestData.substr(0, requestLineEnd);
    std::istringstream requestLineStream(requestLine);
    if (!(requestLineStream >> request.method >> request.path))
    {
        errorMessage = "Unable to parse HTTP request line.";
        return false;
    }

    {
        // Route matching in this service is path-only. Strip query/fragment
        // suffixes here so status/create handlers accept canonical paths even
        // when callers append query parameters.
        const size_t queryStart = request.path.find_first_of("?#");
        if (queryStart != std::string::npos)
        {
            request.path.resize(queryStart);
        }
    }

    HttpHeaderMetadata metadata;
    const std::string headerBlock = requestData.substr(requestLineEnd + 2, headerEnd - (requestLineEnd + 2));
    std::istringstream headerStream(headerBlock);
    std::string headerLine;
    while (std::getline(headerStream, headerLine))
    {
        if (!headerLine.empty() && headerLine.back() == '\r')
        {
            headerLine.pop_back();
        }

        const size_t separator = headerLine.find(':');
        if (separator == std::string::npos)
        {
            continue;
        }

        const std::string headerName = ToLower(Trim(headerLine.substr(0, separator)));
        const std::string headerValue = Trim(headerLine.substr(separator + 1));
        if (headerName == "origin")
        {
            request.origin = headerValue;
        }
        else if (headerName == "user-agent")
        {
            request.userAgent = headerValue;
        }
        else if (headerName == "x-forwarded-for")
        {
            request.forwardedFor = headerValue;
        }
        else if (headerName == "x-oberin-viewer-ip")
        {
            request.viewerIpHeader = headerValue;
        }
        else if (headerName == "x-amz-cf-id")
        {
            request.cloudFrontRequestId = headerValue;
        }
        else if (headerName == "x-oberin-server-id")
        {
            request.serverId = headerValue;
        }
        else if (headerName == "content-length")
        {
            errno = 0;
            char* contentLengthEnd = nullptr;
            const unsigned long parsedContentLength = strtoul(headerValue.c_str(), &contentLengthEnd, 10);
            if (contentLengthEnd == headerValue.c_str()
                || contentLengthEnd == nullptr
                || *contentLengthEnd != '\0'
                || errno == ERANGE)
            {
                errorMessage = "Invalid Content-Length header.";
                return false;
            }
            metadata.contentLength = static_cast<size_t>(parsedContentLength);
        }
        else if (headerName == "transfer-encoding")
        {
            const std::string loweredValue = ToLower(headerValue);
            if (!loweredValue.empty() && loweredValue != "identity")
            {
                metadata.hasUnsupportedTransferEncoding = true;
            }
        }
    }

    if (metadata.hasUnsupportedTransferEncoding)
    {
        errorMessage = "Transfer-Encoding is not supported for this endpoint.";
        return false;
    }

    request.body = requestData.substr(headerEnd + 4);
    if (request.body.size() < metadata.contentLength)
    {
        errorMessage = "Incomplete HTTP request body.";
        return false;
    }
    if (request.body.size() > metadata.contentLength)
    {
        request.body.resize(metadata.contentLength);
    }
    return true;
}

std::string HandleHttpRequest(const HttpRequest& request)
{
    const std::string method = ToLower(request.method);
    const bool characterCreatorEnabled = fi_IsCharacterCreatorUp();
    const int playersOnline = pl_GetOnlinePlayerCount();

    if (request.path == "/private/health")
    {

        if (method == "get")
        {
            return BuildHttpResponse(200, "OK", BuildJsonHealthBody(characterCreatorEnabled), "GET");
        }
        return BuildHttpResponse(405, "Method Not Allowed", BuildJsonStatusBody("Error", "Method not allowed."), "GET");
    }

    if (request.path == "/status")
    {

        if (method == "get")
        {
            return BuildHttpResponse(200, "OK", BuildJsonServerStatusBody(characterCreatorEnabled, playersOnline), "GET");
        }
        return BuildHttpResponse(405, "Method Not Allowed", BuildJsonStatusBody("Error", "Method not allowed."), "GET");
    }

    if (request.path == "/character-creator/status" || request.path == "/character-creator/options")
    {

        if (method == "get")
        {
            if (!characterCreatorEnabled)
            {
                return BuildHttpResponse(200, "OK", BuildJsonStatusBody("Error", "Character Creator is offline."), "GET");
            }
            const std::string body = request.path == "/character-creator/options"
                ? OberinCharacterCreation::BuildCharacterCreationOptionsJson()
                : BuildJsonStatusBody("OK", "");
            return BuildHttpResponse(200, "OK", body, "GET");
        }
        return BuildHttpResponse(405, "Method Not Allowed", BuildJsonStatusBody("Error", "Method not allowed."), "GET");
    }

    if (request.path == "/create")
    {

        if (method != "put")
        {
            return BuildHttpResponse(405, "Method Not Allowed", BuildJsonStatusBody("Error", "Method not allowed."), "PUT");
        }

        if (!characterCreatorEnabled)
        {
            return BuildHttpResponse(200, "OK", BuildJsonStatusBody("Error", "Character Creator is offline."), "PUT");
        }

        const OberinCharacterCreation::CreateCharacterResult createResult =
            OberinCharacterCreation::CreateCharacterFromJson(request.body);
        if (createResult.success)
        {
            return BuildHttpResponse(200, "OK", BuildJsonStatusBody("OK", ""), "PUT");
        }

        return BuildHttpResponse(200, "OK", BuildJsonStatusBody("Error", createResult.errorMessage), "PUT");
    }

    return BuildHttpResponse(404, "Not Found", BuildJsonStatusBody("Error", "Not found."), "GET, PUT");
}

void HandleClientConnection(SocketHandle clientSocket, const std::string& socketPeerIp)
{
    std::string requestData;
    HttpRequest request;
    std::string errorMessage;

    if (!ConfigureClientReadTimeout(clientSocket))
    {
        fprintf(stderr, "[CharacterCreationService] Unable to configure client read timeout.\n");
    }

    if (!ReceiveHttpRequest(clientSocket, requestData))
    {
        const std::string response = BuildHttpResponse(400, "Bad Request", BuildJsonStatusBody("Error", "Unable to read HTTP request."), "GET, PUT");
        (void) SendAll(clientSocket, response);
        return;
    }

    if (!ParseHttpRequest(requestData, request, errorMessage))
    {
        const std::string response = BuildHttpResponse(400, "Bad Request", BuildJsonStatusBody("Error", errorMessage), "GET, PUT");
        (void) SendAll(clientSocket, response);
        return;
    }

    std::string response;
    if (request.path == "/create")
    {
        const std::string method = ToLower(request.method);
        const bool characterCreatorEnabled = fi_IsCharacterCreatorUp();
        if (method == "put" && characterCreatorEnabled)
        {
            const OberinCharacterCreation::CreateCharacterResult createResult =
                OberinCharacterCreation::CreateCharacterFromJson(request.body);
            if (createResult.success)
            {
                const ResolvedAuditSource resolvedSource = ResolveRequestAuditSource(request, socketPeerIp);
                const notifysvc_AuditSourceMetadata sourceMetadata =
                    BuildAuditSourceMetadata(request, socketPeerIp, resolvedSource);
                notifysvc_EmitCharacterCreatedDetailed(
                    createResult.characterName.c_str(),
                    createResult.characterClass.c_str(),
                    resolvedSource.ip.c_str(),
                    &sourceMetadata);
                response = BuildHttpResponse(200, "OK", BuildJsonStatusBody("OK", ""), "PUT");
            }
            else
            {
                response = BuildHttpResponse(200, "OK", BuildJsonStatusBody("Error", createResult.errorMessage), "PUT");
            }
        }
        else
        {
            response = HandleHttpRequest(request);
        }
    }
    else
    {
        response = HandleHttpRequest(request);
    }
    (void) SendAll(clientSocket, response);
}

void ReapCompletedCharacterCreationWorkers(bool drainAll)
{
    std::lock_guard<std::mutex> guard(gCharacterCreationWorkerMutex);

    for (auto iterator = gCharacterCreationWorkers.begin(); iterator != gCharacterCreationWorkers.end();)
    {
        const bool shouldJoin = drainAll
            || (iterator->completed && iterator->completed->load());
        if (!shouldJoin)
        {
            ++iterator;
            continue;
        }

        if (iterator->thread.joinable())
        {
            iterator->thread.join();
        }
        iterator = gCharacterCreationWorkers.erase(iterator);
    }
}

void CharacterCreationServiceThreadMain()
{
    fprintf(stderr,
            "[CharacterCreationService] Listening on %s:%d for /private/health, /status, /character-creator/status and /create.\n",
            gCharacterCreationBindAddress.c_str(), gCharacterCreationPort);

    while (gCharacterCreationServiceRunning.load())
    {
        ReapCompletedCharacterCreationWorkers(false);

        fd_set readSet;
        FD_ZERO(&readSet);
        FD_SET(gCharacterCreationListenerSocket, &readSet);
        FD_SET(gCharacterCreationWakePair.readSocket, &readSet);
        const SocketHandle maxSocket = gCharacterCreationListenerSocket > gCharacterCreationWakePair.readSocket
            ? gCharacterCreationListenerSocket
            : gCharacterCreationWakePair.readSocket;

        const int selectResult = select(
            static_cast<int>(maxSocket + 1),
            &readSet,
            nullptr,
            nullptr,
            nullptr);
        if (selectResult <= 0)
        {
            if (!gCharacterCreationServiceRunning.load())
            {
                break;
            }
            continue;
        }

        if (FD_ISSET(gCharacterCreationWakePair.readSocket, &readSet))
        {
            ServerDrainWakeSocket(&gCharacterCreationWakePair);
            if (!gCharacterCreationServiceRunning.load())
            {
                break;
            }
        }

        if (!FD_ISSET(gCharacterCreationListenerSocket, &readSet))
        {
            continue;
        }

        struct sockaddr_in clientAddress = {};
#if defined(_WIN32)
        int clientAddressLength = sizeof(clientAddress);
#else
        socklen_t clientAddressLength = sizeof(clientAddress);
#endif

        const SocketHandle clientSocket = accept(
            gCharacterCreationListenerSocket,
            reinterpret_cast<struct sockaddr*>(&clientAddress),
            &clientAddressLength);

        if (clientSocket == kInvalidSocketHandle)
        {
            if (!gCharacterCreationServiceRunning.load())
            {
                break;
            }
            continue;
        }

        if (!gCharacterCreationServiceRunning.load())
        {
            ServerCloseSocket(clientSocket);
            break;
        }

        {
            ReapCompletedCharacterCreationWorkers(false);

            std::lock_guard<std::mutex> guard(gCharacterCreationWorkerMutex);
            if (gCharacterCreationWorkers.size() >= ResolveCharacterCreationWorkerLimit())
            {
                ServerCloseSocket(clientSocket);
                continue;
            }

            std::shared_ptr<std::atomic<bool>> completed = std::make_shared<std::atomic<bool>>(false);
            const std::string sourceIp = FormatClientAddress(clientAddress);
            gCharacterCreationWorkers.push_back({
                std::thread([clientSocket, completed, sourceIp]() {
                    HandleClientConnection(clientSocket, sourceIp);
                    ServerCloseSocket(clientSocket);
                    completed->store(true);
                }),
                completed,
            });
        }
    }

    ReapCompletedCharacterCreationWorkers(true);
    ServerCloseSocket(gCharacterCreationListenerSocket);
    gCharacterCreationListenerSocket = kInvalidSocketHandle;
    ServerCloseWakeReadSocket(&gCharacterCreationWakePair);
}

bool StartCharacterCreationServiceLocked()
{
#if defined(_WIN32)
    if (!EnsureWinsockInitialized())
    {
        return false;
    }
#endif

    gCharacterCreationPort = ResolveCharacterCreationPort();
    if (gCharacterCreationPort <= 0)
    {
        fprintf(stderr, "[CharacterCreationService] Disabled because port is %d.\n", gCharacterCreationPort);
        return false;
    }

    gCharacterCreationBindAddress =
        OberinCharacterCreationHttpServiceInternal::ResolveCharacterCreationBindAddressFromText(
            getenv("OBERIN_CHARACTER_CREATION_BIND_ADDRESS"));
    if (gCharacterCreationBindAddress.empty())
    {
        fprintf(stderr,
                "[CharacterCreationService] Invalid OBERIN_CHARACTER_CREATION_BIND_ADDRESS; expected a numeric IPv4 address. HTTP service disabled.\n");
        return false;
    }

    gCharacterCreationListenerSocket = socket(AF_INET, SOCK_STREAM, 0);
    if (gCharacterCreationListenerSocket == kInvalidSocketHandle)
    {
        fprintf(stderr, "[CharacterCreationService] Unable to create listener socket.\n");
        return false;
    }

    int reuseAddress = 1;
    (void) setsockopt(
        gCharacterCreationListenerSocket,
        SOL_SOCKET,
        SO_REUSEADDR,
        reinterpret_cast<const char*>(&reuseAddress),
        sizeof(reuseAddress));

    struct sockaddr_in listenAddress = {};
    listenAddress.sin_family = AF_INET;
    listenAddress.sin_port = htons(static_cast<unsigned short>(gCharacterCreationPort));
    // The validated numeric address avoids DNS-dependent binding. Local setup
    // and same-host TLS proxies can select 127.0.0.1 without exposing this HTTP
    // listener on the network. This does not change the gameplay listener.
    (void) inet_pton(AF_INET, gCharacterCreationBindAddress.c_str(), &listenAddress.sin_addr);

    if (bind(
            gCharacterCreationListenerSocket,
            reinterpret_cast<struct sockaddr*>(&listenAddress),
            sizeof(listenAddress)) != 0)
    {
        fprintf(stderr,
                "[CharacterCreationService] Unable to bind to %s:%d.\n",
                gCharacterCreationBindAddress.c_str(), gCharacterCreationPort);
        ServerCloseSocket(gCharacterCreationListenerSocket);
        gCharacterCreationListenerSocket = kInvalidSocketHandle;
        return false;
    }

    if (listen(gCharacterCreationListenerSocket, kListenBacklog) != 0)
    {
        fprintf(stderr,
                "[CharacterCreationService] Unable to listen on port %d.\n",
                gCharacterCreationPort);
        ServerCloseSocket(gCharacterCreationListenerSocket);
        gCharacterCreationListenerSocket = kInvalidSocketHandle;
        return false;
    }

    if (!ServerCreateWakeSocketPair(&gCharacterCreationWakePair))
    {
        fprintf(stderr, "[CharacterCreationService] Unable to create wake socket pair.\n");
        ServerCloseSocket(gCharacterCreationListenerSocket);
        gCharacterCreationListenerSocket = kInvalidSocketHandle;
        return false;
    }

    gCharacterCreationServiceRunning.store(true);
    if (gCharacterCreationServiceThread != nullptr)
    {
        delete gCharacterCreationServiceThread;
        gCharacterCreationServiceThread = nullptr;
    }

    gCharacterCreationServiceThread = new std::thread(CharacterCreationServiceThreadMain);
    return true;
}

} // namespace

extern "C" void ccsvc_Start(void)
{
    std::lock_guard<std::mutex> guard(gCharacterCreationServiceMutex);
    if (gCharacterCreationServiceRunning.load())
    {
        return;
    }

    if (!StartCharacterCreationServiceLocked())
    {
        fprintf(stderr, "[CharacterCreationService] Startup skipped or failed.\n");
    }
}

extern "C" void ccsvc_Stop(void)
{
    std::lock_guard<std::mutex> guard(gCharacterCreationServiceMutex);
    if (!gCharacterCreationServiceRunning.load())
    {
        return;
    }

    gCharacterCreationServiceRunning.store(false);
    WakeCharacterCreationServiceListener();

    if (gCharacterCreationServiceThread != nullptr && gCharacterCreationServiceThread->joinable())
    {
        gCharacterCreationServiceThread->join();
    }

    delete gCharacterCreationServiceThread;
    gCharacterCreationServiceThread = nullptr;
    ServerCloseWakeWriteSocket(&gCharacterCreationWakePair);

    fprintf(stderr, "[CharacterCreationService] Stopped.\n");
}

extern "C" int ccsvc_GetPort(void)
{
    return gCharacterCreationPort;
}
