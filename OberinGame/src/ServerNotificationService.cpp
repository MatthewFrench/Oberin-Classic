// Runtime-owned ntfy notification worker for the Oberin server.
// This layer is intentionally opt-in and bounded: legacy gameplay/auth code
// only performs cheap enqueue operations, while a single background thread
// handles log persistence and remote delivery with short timeouts.

#include "ServerNotificationService.h"

#include "OberinLogging.h"
#include "RuntimePaths.h"
#include "ServerRuntimeConfig.h"

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <condition_variable>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <deque>
#include <limits>
#include <map>
#include <mutex>
#include <sstream>
#include <stdexcept>
#include <thread>

#ifdef end
#pragma push_macro("end")
#undef end
#define OBERIN_RESTORE_SERVER_NOTIFICATION_end 1
#endif

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wtautological-constant-out-of-range-compare"
#endif
#include <nlohmann/json.hpp>
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

#ifdef OBERIN_RESTORE_SERVER_NOTIFICATION_end
#pragma pop_macro("end")
#undef OBERIN_RESTORE_SERVER_NOTIFICATION_end
#endif

#ifdef OBERIN_HAVE_LIBCURL
#include <curl/curl.h>
#endif

namespace OberinServerNotificationInternal
{

namespace
{

using json = nlohmann::json;
using ordered_json = nlohmann::ordered_json;

constexpr std::size_t kDefaultQueueCapacity = 128;
constexpr std::size_t kMaxQueueCapacity = 1024;
constexpr std::size_t kMaxActorNameLength = 128;
constexpr std::size_t kMaxBodyLength = 512;
constexpr std::size_t kMaxDiscordContentLength = 2000;
constexpr const char* kDefaultJsonlFilePath = "Oberin Logs/Oberin Notification Events.jsonl";
constexpr const char* kDefaultGameMasterAuditTextLogFilePath = "GM Logs/Oberin GM Command Audit Log";
constexpr const char* kDefaultPlayerLoginAuditTextLogFilePath = "Oberin Logs/Oberin Player Login Audit Log";
constexpr const char* kDefaultCharacterCreationAuditTextLogFilePath = "CC Logs/Oberin Character Creation Audit Log";
using NotificationTargetMap = std::map<std::string, NotificationDeliveryConfig>;
using NotificationRouteMap = std::map<std::string, std::string>;

struct NotificationEvent
{
    std::string occurredAtIsoUtc;
    std::string eventType;
    std::string actorName;
    std::string sourceIp;
    std::string sourceKind;
    std::string sourcePeerIp;
    std::string sourceOrigin;
    std::string sourceUserAgent;
    std::string sourceCloudFrontRequestId;
    std::string sourceServerId;
    std::string sourceViewerIpHeader;
    std::string sourceForwardedFor;
    std::string sourcePath;
    std::string sourceDetailsCompatibility;
    std::string title;
    std::string body;
    std::string ntfyTag;
    NotificationDeliveryConfig delivery;
};

std::mutex gNotificationMutex;
std::condition_variable gNotificationCondition;
std::deque<NotificationEvent> gNotificationQueue;
std::thread* gNotificationWorker = nullptr;
NotificationConfig gNotificationConfig;
std::atomic<bool> gNotificationRunning(false);
std::atomic<unsigned long> gDroppedNotificationCount(0);
#ifdef OBERIN_HAVE_LIBCURL
bool gCurlInitialized = false;
#endif

using NotificationDeliveryMember = NotificationDeliveryConfig NotificationConfig::*;

struct NotificationRouteBinding
{
    const char* routeKey;
    NotificationDeliveryMember deliveryMember;
};

constexpr NotificationRouteBinding kNotificationRouteBindings[] = {
    {"playerLogin", &NotificationConfig::playerLoginDelivery},
    {"playerLogout", &NotificationConfig::playerLogoutDelivery},
    {"helpRequest", &NotificationConfig::helpRequestDelivery},
    {"gmCommandAudit", &NotificationConfig::gmCommandAuditDelivery},
    {"characterCreated", &NotificationConfig::characterCreatedDelivery},
    {"serverStarted", &NotificationConfig::serverStartedDelivery},
    {"serverStopped", &NotificationConfig::serverStoppedDelivery},
    {"characterCreatorEnabled", &NotificationConfig::characterCreatorEnabledDelivery},
    {"characterCreatorDisabled", &NotificationConfig::characterCreatorDisabledDelivery},
};

std::string TrimAsciiWhitespace(const std::string& text)
{
    const std::string whitespace = " \t\r\n";
    const std::size_t start = text.find_first_not_of(whitespace);
    if (start == std::string::npos)
    {
        return std::string();
    }

    const std::size_t end = text.find_last_not_of(whitespace);
    return text.substr(start, end - start + 1);
}

std::string CanonicalSourceMetadataKey(const std::string& rawKey)
{
    if (rawKey == "sourceKind")
    {
        return "kind";
    }
    if (rawKey == "cfRequestId")
    {
        return "cloudFrontRequestId";
    }
    if (rawKey == "xForwardedFor")
    {
        return "forwardedFor";
    }


    return rawKey;
}

std::string TruncateUtf8Agnostic(const char* rawValue, std::size_t maxLength);

ordered_json ParseNotificationSourceDetailsJson(const char* rawSourceIp, const char* rawSourceDetails)
{
    ordered_json source = ordered_json::object();

    const std::string sourceIp = TrimAsciiWhitespace(rawSourceIp == nullptr ? "" : rawSourceIp);
    if (!sourceIp.empty())
    {
        source["ip"] = sourceIp;
    }

    const std::string details = rawSourceDetails == nullptr ? "" : rawSourceDetails;
    std::size_t position = 0;
    while (position < details.size())
    {
        while (position < details.size() && std::isspace(static_cast<unsigned char>(details[position])) != 0)
        {
            ++position;
        }
        if (position >= details.size())
        {
            break;
        }

        const std::size_t keyStart = position;
        while (position < details.size()
               && details[position] != '='
               && std::isspace(static_cast<unsigned char>(details[position])) == 0)
        {
            ++position;
        }
        const std::string key = details.substr(keyStart, position - keyStart);
        if (key.empty() || position >= details.size() || details[position] != '=')
        {
            while (position < details.size() && std::isspace(static_cast<unsigned char>(details[position])) == 0)
            {
                ++position;
            }
            continue;
        }

        ++position;
        if (position >= details.size() || details[position] != '"')
        {
            while (position < details.size() && std::isspace(static_cast<unsigned char>(details[position])) == 0)
            {
                ++position;
            }
            continue;
        }

        ++position;
        std::string value;
        bool escaped = false;
        while (position < details.size())
        {
            const char current = details[position++];
            if (escaped)
            {
                value.push_back(current);
                escaped = false;
                continue;
            }
            if (current == '\\')
            {
                escaped = true;
                continue;
            }
            if (current == '"')
            {
                break;
            }
            value.push_back(current);
        }

        const std::string canonicalKey = CanonicalSourceMetadataKey(key);
        if (!canonicalKey.empty())
        {
            source[canonicalKey] = value;
        }
    }

    return source;
}

void AssignNotificationEventSourceMetadata(NotificationEvent& event,
                                           const notifysvc_AuditSourceMetadata* sourceMetadata)
{
    if (sourceMetadata == nullptr)
    {
        return;
    }

    event.sourceKind = TruncateUtf8Agnostic(sourceMetadata->kind, 64);
    event.sourcePeerIp = TruncateUtf8Agnostic(sourceMetadata->peerIp, 64);
    event.sourceOrigin = TruncateUtf8Agnostic(sourceMetadata->origin, 256);
    event.sourceUserAgent = TruncateUtf8Agnostic(sourceMetadata->userAgent, 256);
    event.sourceCloudFrontRequestId = TruncateUtf8Agnostic(sourceMetadata->cloudFrontRequestId, 128);
    event.sourceServerId = TruncateUtf8Agnostic(sourceMetadata->serverId, 64);
    event.sourceViewerIpHeader = TruncateUtf8Agnostic(sourceMetadata->viewerIpHeader, 64);
    event.sourceForwardedFor = TruncateUtf8Agnostic(sourceMetadata->forwardedFor, 256);
    event.sourcePath = TruncateUtf8Agnostic(sourceMetadata->path, 256);
}

std::string BuildNotificationEventSourceDetailsCompatibility(const NotificationEvent& event)
{
    std::string details;
    auto append = [&](const char* key, const std::string& value) {
        const std::string trimmedValue = TrimAsciiWhitespace(value);
        if (trimmedValue.empty())
        {
            return;
        }
        if (!details.empty())
        {
            details.push_back(' ');
        }
        details += key;
        details += "=\"";
        for (const char ch : trimmedValue)
        {
            if (ch == '\\' || ch == '"')
            {
                details.push_back('\\');
            }
            if (static_cast<unsigned char>(ch) < 0x20u)
            {
                details.push_back(' ');
                continue;
            }
            details.push_back(ch);
        }
        details.push_back('"');
    };

    append("sourceKind", event.sourceKind);
    append("peerIp", event.sourcePeerIp);
    append("origin", event.sourceOrigin);
    append("userAgent", event.sourceUserAgent);
    append("cfRequestId", event.sourceCloudFrontRequestId);
    append("serverId", event.sourceServerId);
    append("viewerIpHeader", event.sourceViewerIpHeader);
    append("xForwardedFor", event.sourceForwardedFor);
    append("path", event.sourcePath);
    return details;
}

ordered_json BuildNotificationEventSourceJson(const NotificationEvent& event)
{
    ordered_json source = ordered_json::object();
    if (!event.sourceIp.empty())
    {
        source["ip"] = event.sourceIp;
    }
    if (!event.sourceKind.empty())
    {
        source["kind"] = event.sourceKind;
    }
    if (!event.sourcePeerIp.empty())
    {
        source["peerIp"] = event.sourcePeerIp;
    }
    if (!event.sourceOrigin.empty())
    {
        source["origin"] = event.sourceOrigin;
    }
    if (!event.sourceUserAgent.empty())
    {
        source["userAgent"] = event.sourceUserAgent;
    }
    if (!event.sourceCloudFrontRequestId.empty())
    {
        source["cloudFrontRequestId"] = event.sourceCloudFrontRequestId;
    }
    if (!event.sourceServerId.empty())
    {
        source["serverId"] = event.sourceServerId;
    }
    if (!event.sourceViewerIpHeader.empty())
    {
        source["viewerIpHeader"] = event.sourceViewerIpHeader;
    }
    if (!event.sourceForwardedFor.empty())
    {
        source["forwardedFor"] = event.sourceForwardedFor;
    }
    if (!event.sourcePath.empty())
    {
        source["path"] = event.sourcePath;
    }

    return source;
}

bool StartsWith(const std::string& text, const char* prefix)
{
    return prefix != nullptr &&
           text.size() >= std::strlen(prefix) &&
           text.compare(0, std::strlen(prefix), prefix) == 0;
}

bool NotificationDeliveryHasRemoteSink(const NotificationDeliveryConfig& delivery)
{
    return delivery.ntfyDeliveryEnabled || delivery.discordDeliveryEnabled;
}

bool NotificationDeliveryHasConfiguredRemoteEndpoint(const NotificationDeliveryConfig& delivery)
{
    return !delivery.ntfyTopicUrl.empty() || !delivery.discordWebhookUrl.empty();
}

void ApplyNotificationDeliveryToAllEvents(
    NotificationConfig& config,
    const NotificationDeliveryConfig& delivery)
{
    for (const NotificationRouteBinding& binding : kNotificationRouteBindings)
    {
        config.*(binding.deliveryMember) = delivery;
    }
}

void DisableAllRemoteNotificationDeliveries(NotificationConfig& config)
{
    for (const NotificationRouteBinding& binding : kNotificationRouteBindings)
    {
        NotificationDeliveryConfig& delivery = config.*(binding.deliveryMember);
        delivery.ntfyDeliveryEnabled = false;
        delivery.discordDeliveryEnabled = false;
    }
}

NotificationDeliveryConfig* FindNotificationDeliveryByRouteKey(
    NotificationConfig& config,
    const std::string& routeKey)
{
    for (const NotificationRouteBinding& binding : kNotificationRouteBindings)
    {
        if (routeKey == binding.routeKey)
        {
            return &(config.*(binding.deliveryMember));
        }
    }

    return nullptr;
}

const NotificationDeliveryConfig* FindNotificationDeliveryByRouteKey(
    const NotificationConfig& config,
    const std::string& routeKey)
{
    for (const NotificationRouteBinding& binding : kNotificationRouteBindings)
    {
        if (routeKey == binding.routeKey)
        {
            return &(config.*(binding.deliveryMember));
        }
    }

    return nullptr;
}

bool NotificationConfigHasAnyRemoteDelivery(const NotificationConfig& config)
{
    for (const NotificationRouteBinding& binding : kNotificationRouteBindings)
    {
        if (NotificationDeliveryHasRemoteSink(config.*(binding.deliveryMember)))
        {
            return true;
        }
    }

    return false;
}

bool NotificationConfigHasAnyConfiguredRemoteEndpoint(const NotificationConfig& config)
{
    for (const NotificationRouteBinding& binding : kNotificationRouteBindings)
    {
        if (NotificationDeliveryHasConfiguredRemoteEndpoint(config.*(binding.deliveryMember)))
        {
            return true;
        }
    }

    return false;
}

bool NotificationConfigHasAnySinkEnabled(const NotificationConfig& config)
{
    return NotificationConfigHasAnyRemoteDelivery(config) ||
           config.localLogEnabled ||
           !config.gmAuditTextLogPath.empty() ||
           !config.playerLoginAuditTextLogPath.empty() ||
           !config.characterCreationAuditTextLogPath.empty();
}

bool NotificationConfigHasAnyNtfyDelivery(const NotificationConfig& config)
{
    for (const NotificationRouteBinding& binding : kNotificationRouteBindings)
    {
        if ((config.*(binding.deliveryMember)).ntfyDeliveryEnabled)
        {
            return true;
        }
    }

    return false;
}

bool NotificationConfigHasAnyDiscordDelivery(const NotificationConfig& config)
{
    for (const NotificationRouteBinding& binding : kNotificationRouteBindings)
    {
        if ((config.*(binding.deliveryMember)).discordDeliveryEnabled)
        {
            return true;
        }
    }

    return false;
}

std::string TruncateUtf8Agnostic(const char* rawValue, std::size_t maxLength)
{
    if (rawValue == nullptr || maxLength == 0)
    {
        return std::string();
    }

    std::string text(rawValue);
    if (text.size() <= maxLength)
    {
        return text;
    }

    return text.substr(0, maxLength);
}

std::string DumpJsonPayload(const ordered_json& payload)
{
    return payload.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
}

std::string BuildDiscordMessageContent(const NotificationEvent& event)
{
    std::string content = "**";
    content += event.title;
    content += "**\n";
    content += event.body;

    if (content.size() <= kMaxDiscordContentLength)
    {
        return content;
    }

    return content.substr(0, kMaxDiscordContentLength);
}

std::string BuildIsoUtcTimestamp()
{
    const std::time_t now = std::time(nullptr);
    std::tm utcTime = {};
#if defined(_WIN32)
    gmtime_s(&utcTime, &now);
#else
    gmtime_r(&now, &utcTime);
#endif

    char buffer[32];
    std::strftime(buffer, sizeof(buffer), "%Y-%m-%dT%H:%M:%SZ", &utcTime);
    return buffer;
}

int ClampOnlinePlayerCountForNotification(int onlinePlayerCount)
{
    if (onlinePlayerCount < 0)
    {
        return 0;
    }

    return onlinePlayerCount;
}

NotificationEvent BuildNotificationEvent(
    const char* eventType,
    const char* actorName,
    const char* sourceIp,
    const notifysvc_AuditSourceMetadata* sourceMetadata,
    const char* title,
    const char* body,
    const char* ntfyTag,
    const NotificationDeliveryConfig& delivery)
{
    NotificationEvent event;
    event.occurredAtIsoUtc = BuildIsoUtcTimestamp();
    event.eventType = TruncateUtf8Agnostic(eventType, 64);
    event.actorName = TruncateUtf8Agnostic(actorName, kMaxActorNameLength);
    event.sourceIp = TruncateUtf8Agnostic(sourceIp, 128);
    AssignNotificationEventSourceMetadata(event, sourceMetadata);
    event.sourceDetailsCompatibility = BuildNotificationEventSourceDetailsCompatibility(event);
    event.title = TruncateUtf8Agnostic(title, kMaxActorNameLength);
    event.body = TruncateUtf8Agnostic(body, kMaxBodyLength);
    event.ntfyTag = TruncateUtf8Agnostic(ntfyTag, 32);
    event.delivery = delivery;
    return event;
}

bool AppendNotificationJsonLine(const NotificationEvent& event)
{
    if (!gNotificationConfig.localLogEnabled || gNotificationConfig.jsonlPath.empty())
    {
        return true;
    }

    FILE* stream = rp_FOpen(gNotificationConfig.jsonlPath.c_str(), "a", __func__);
    if (stream == nullptr)
    {
        LOG_WARN("ServerNotificationService: failed to open JSONL log '%s'",
                 gNotificationConfig.jsonlPath.c_str());
        return false;
    }

    const std::string jsonLine = DumpJsonPayload(ordered_json{
        {"occurredAt", event.occurredAtIsoUtc},
        {"eventType", event.eventType},
        {"actorName", event.actorName},
        {"sourceIp", event.sourceIp},
        {"source", BuildNotificationEventSourceJson(event)},
        {"sourceDetails", event.sourceDetailsCompatibility},
        {"title", event.title},
        {"body", event.body},
    });
    const int writeResult = fprintf(stream, "%s\n", jsonLine.c_str());
    fclose(stream);

    if (writeResult < 0)
    {
        LOG_WARN("ServerNotificationService: failed writing JSONL log '%s'",
                 gNotificationConfig.jsonlPath.c_str());
        return false;
    }

    return true;
}

bool AppendGameMasterAuditTextLogLine(const NotificationEvent& event)
{
    if (event.eventType != "gm_command_audit" || gNotificationConfig.gmAuditTextLogPath.empty())
    {
        return true;
    }

    FILE* stream = rp_FOpen(gNotificationConfig.gmAuditTextLogPath.c_str(), "a", __func__);
    if (stream == nullptr)
    {
        LOG_WARN("ServerNotificationService: failed to open GM audit log '%s'",
                 gNotificationConfig.gmAuditTextLogPath.c_str());
        return false;
    }

    const std::string logLine = BuildGameMasterAuditTextLogLine(
        event.occurredAtIsoUtc.c_str(),
        event.actorName.c_str(),
        event.sourceIp.c_str(),
        event.body.c_str(),
        event.sourceDetailsCompatibility.c_str());
    const int writeResult = fprintf(stream, "%s\n", logLine.c_str());
    fclose(stream);

    if (writeResult < 0)
    {
        LOG_WARN("ServerNotificationService: failed writing GM audit log '%s'",
                 gNotificationConfig.gmAuditTextLogPath.c_str());
        return false;
    }

    return true;
}

bool AppendPlayerLoginAuditTextLogLine(const NotificationEvent& event)
{
    if ((event.eventType != "player_login" && event.eventType != "player_save_failed") ||
        gNotificationConfig.playerLoginAuditTextLogPath.empty())
    {
        return true;
    }

    FILE* stream = rp_FOpen(gNotificationConfig.playerLoginAuditTextLogPath.c_str(), "a", __func__);
    if (stream == nullptr)
    {
        LOG_WARN("ServerNotificationService: failed to open player login audit log '%s'",
                 gNotificationConfig.playerLoginAuditTextLogPath.c_str());
        return false;
    }

    const std::string logLine = BuildActorAuditTextLogLine(
        event.occurredAtIsoUtc.c_str(),
        "character",
        event.actorName.c_str(),
        event.sourceIp.c_str(),
        event.body.c_str(),
        event.sourceDetailsCompatibility.c_str());
    const int writeResult = fprintf(stream, "%s\n", logLine.c_str());
    fclose(stream);

    if (writeResult < 0)
    {
        LOG_WARN("ServerNotificationService: failed writing player login audit log '%s'",
                 gNotificationConfig.playerLoginAuditTextLogPath.c_str());
        return false;
    }

    return true;
}

bool AppendCharacterCreationAuditTextLogLine(const NotificationEvent& event)
{
    if (event.eventType != "character_created" || gNotificationConfig.characterCreationAuditTextLogPath.empty())
    {
        return true;
    }

    FILE* stream = rp_FOpen(gNotificationConfig.characterCreationAuditTextLogPath.c_str(), "a", __func__);
    if (stream == nullptr)
    {
        LOG_WARN("ServerNotificationService: failed to open character creation audit log '%s'",
                 gNotificationConfig.characterCreationAuditTextLogPath.c_str());
        return false;
    }

    const std::string logLine = BuildActorAuditTextLogLine(
        event.occurredAtIsoUtc.c_str(),
        "character",
        event.actorName.c_str(),
        event.sourceIp.c_str(),
        event.body.c_str(),
        event.sourceDetailsCompatibility.c_str());
    const int writeResult = fprintf(stream, "%s\n", logLine.c_str());
    fclose(stream);

    if (writeResult < 0)
    {
        LOG_WARN("ServerNotificationService: failed writing character creation audit log '%s'",
                 gNotificationConfig.characterCreationAuditTextLogPath.c_str());
        return false;
    }

    return true;
}

#ifdef OBERIN_HAVE_LIBCURL
struct HttpResponseMetadata
{
    long statusCode = 0;
    long retryAfterMs = -1;
    std::string responseBody;
};

struct CurlHandle
{
    CURL* handle = nullptr;

    CurlHandle()
    : handle(curl_easy_init())
    {
    }

    ~CurlHandle()
    {
        if (handle != nullptr)
        {
            curl_easy_cleanup(handle);
        }
    }

    CurlHandle(const CurlHandle&) = delete;
    CurlHandle& operator=(const CurlHandle&) = delete;
};

struct CurlHeaders
{
    curl_slist* head = nullptr;

    CurlHeaders() = default;

    ~CurlHeaders()
    {
        if (head != nullptr)
        {
            curl_slist_free_all(head);
        }
    }

    void Append(const char* header)
    {
        head = curl_slist_append(head, header);
    }

    CurlHeaders(const CurlHeaders&) = delete;
    CurlHeaders& operator=(const CurlHeaders&) = delete;
};

long ParseRetryDelayMilliseconds(const std::string& rawDelayText)
{
    const std::string trimmed = TrimAsciiWhitespace(rawDelayText);
    if (trimmed.empty())
    {
        return -1;
    }

    errno = 0;
    char* endPtr = nullptr;
    const double parsedValue = std::strtod(trimmed.c_str(), &endPtr);
    if (endPtr == trimmed.c_str() || (endPtr != nullptr && *endPtr != '\0') || errno == ERANGE || parsedValue <= 0.0)
    {
        return -1;
    }

    const double milliseconds = parsedValue * 1000.0;
    if (milliseconds > static_cast<double>(std::numeric_limits<long>::max()))
    {
        return -1;
    }

    return static_cast<long>(milliseconds);
}

long ExtractRetryDelayMillisecondsFromJsonBody(const std::string& responseBody)
{
    const std::size_t keyIndex = responseBody.find("\"retry_after\"");
    if (keyIndex == std::string::npos)
    {
        return -1;
    }

    const std::size_t colonIndex = responseBody.find(':', keyIndex);
    if (colonIndex == std::string::npos)
    {
        return -1;
    }

    std::size_t valueStart = colonIndex + 1;
    while (valueStart < responseBody.size() &&
           (responseBody[valueStart] == ' ' || responseBody[valueStart] == '\t'))
    {
        valueStart += 1;
    }

    std::size_t valueEnd = valueStart;
    while (valueEnd < responseBody.size())
    {
        const char current = responseBody[valueEnd];
        if ((current >= '0' && current <= '9') || current == '.')
        {
            valueEnd += 1;
            continue;
        }
        break;
    }

    if (valueEnd == valueStart)
    {
        return -1;
    }

    return ParseRetryDelayMilliseconds(responseBody.substr(valueStart, valueEnd - valueStart));
}

size_t DiscardCurlResponse(char* ptr, size_t size, size_t nmemb, void* userdata)
{
    (void)ptr;
    (void)userdata;
    return size * nmemb;
}

size_t CaptureCurlResponse(char* ptr, size_t size, size_t nmemb, void* userdata)
{
    if (userdata != nullptr)
    {
        std::string* responseBody = static_cast<std::string*>(userdata);
        responseBody->append(ptr, size * nmemb);
    }
    return size * nmemb;
}

size_t CaptureRetryHeaders(char* buffer, size_t size, size_t nitems, void* userdata)
{
    if (userdata == nullptr)
    {
        return size * nitems;
    }

    HttpResponseMetadata* metadata = static_cast<HttpResponseMetadata*>(userdata);
    std::string header(buffer, size * nitems);
    const std::size_t separatorIndex = header.find(':');
    if (separatorIndex == std::string::npos)
    {
        return size * nitems;
    }

    std::string headerName = TrimAsciiWhitespace(header.substr(0, separatorIndex));
    std::transform(
        headerName.begin(),
        headerName.end(),
        headerName.begin(),
        [](unsigned char ch)
        {
            return static_cast<char>(std::tolower(ch));
        });

    if (headerName != "retry-after" && headerName != "x-ratelimit-reset-after")
    {
        return size * nitems;
    }

    const long parsedDelayMs = ParseRetryDelayMilliseconds(header.substr(separatorIndex + 1));
    if (parsedDelayMs > 0)
    {
        metadata->retryAfterMs = parsedDelayMs;
    }

    return size * nitems;
}

void ConfigureDiscardedResponseSink(CURL* curl)
{
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, DiscardCurlResponse);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, nullptr);
    curl_easy_setopt(curl, CURLOPT_HEADERFUNCTION, nullptr);
    curl_easy_setopt(curl, CURLOPT_HEADERDATA, nullptr);
}

void ConfigureCapturedResponseSink(CURL* curl, HttpResponseMetadata* responseMetadata)
{
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, CaptureCurlResponse);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &(responseMetadata->responseBody));
    curl_easy_setopt(curl, CURLOPT_HEADERFUNCTION, CaptureRetryHeaders);
    curl_easy_setopt(curl, CURLOPT_HEADERDATA, responseMetadata);
}

void ConfigureCommonCurlOptions(CURL* curl)
{
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT_MS, 2000L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS, 5000L);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "OberinServer/notifications");
}

std::string BuildWebhookUrlWithWait(const std::string& url)
{
    if (url.find('?') == std::string::npos)
    {
        return url + "?wait=true";
    }

    return url + "&wait=true";
}

bool PublishNotificationToNtfy(const NotificationEvent& event)
{
    if (!event.delivery.ntfyDeliveryEnabled || event.delivery.ntfyTopicUrl.empty())
    {
        return true;
    }

    CurlHandle curl;
    if (curl.handle == nullptr)
    {
        LOG_WARN("ServerNotificationService: curl_easy_init failed");
        return false;
    }

    CurlHeaders headers;
    std::string titleHeader = std::string("Title: ") + event.title;
    std::string tagsHeader = std::string("Tags: oberin,") + event.ntfyTag;
    headers.Append("Content-Type: text/plain; charset=utf-8");
    headers.Append(titleHeader.c_str());
    headers.Append(tagsHeader.c_str());
    if (!event.delivery.ntfyAuthToken.empty())
    {
        const std::string authHeader = std::string("Authorization: Bearer ") + event.delivery.ntfyAuthToken;
        headers.Append(authHeader.c_str());
    }

    curl_easy_setopt(curl.handle, CURLOPT_URL, event.delivery.ntfyTopicUrl.c_str());
    curl_easy_setopt(curl.handle, CURLOPT_HTTPHEADER, headers.head);
    curl_easy_setopt(curl.handle, CURLOPT_POSTFIELDS, event.body.c_str());
    curl_easy_setopt(curl.handle, CURLOPT_POSTFIELDSIZE_LARGE, static_cast<curl_off_t>(event.body.size()));
    ConfigureCommonCurlOptions(curl.handle);
    ConfigureDiscardedResponseSink(curl.handle);

    const CURLcode result = curl_easy_perform(curl.handle);
    long statusCode = 0;
    curl_easy_getinfo(curl.handle, CURLINFO_RESPONSE_CODE, &statusCode);

    if (result != CURLE_OK)
    {
        LOG_WARN("ServerNotificationService: ntfy publish failed: %s", curl_easy_strerror(result));
        return false;
    }

    if (statusCode < 200 || statusCode >= 300)
    {
        LOG_WARN("ServerNotificationService: ntfy publish returned HTTP %ld", statusCode);
        return false;
    }

    return true;
}

bool PublishNotificationToDiscord(const NotificationEvent& event)
{
    if (!event.delivery.discordDeliveryEnabled || event.delivery.discordWebhookUrl.empty())
    {
        return true;
    }

    const std::string webhookUrl = BuildWebhookUrlWithWait(event.delivery.discordWebhookUrl);
    const std::string payload = BuildDiscordWebhookJsonBody(
        event.title.c_str(),
        event.body.c_str(),
        event.delivery.discordUsername.c_str(),
        event.delivery.discordAvatarUrl.c_str());

    for (int attempt = 0; attempt < 2; attempt++)
    {
        CurlHandle curl;
        if (curl.handle == nullptr)
        {
            LOG_WARN("ServerNotificationService: curl_easy_init failed for Discord");
            return false;
        }

        HttpResponseMetadata responseMetadata;
        CurlHeaders headers;
        headers.Append("Content-Type: application/json");

        curl_easy_setopt(curl.handle, CURLOPT_URL, webhookUrl.c_str());
        curl_easy_setopt(curl.handle, CURLOPT_HTTPHEADER, headers.head);
        curl_easy_setopt(curl.handle, CURLOPT_POSTFIELDS, payload.c_str());
        curl_easy_setopt(curl.handle, CURLOPT_POSTFIELDSIZE_LARGE, static_cast<curl_off_t>(payload.size()));
        ConfigureCapturedResponseSink(curl.handle, &responseMetadata);
        ConfigureCommonCurlOptions(curl.handle);

        const CURLcode result = curl_easy_perform(curl.handle);
        curl_easy_getinfo(curl.handle, CURLINFO_RESPONSE_CODE, &responseMetadata.statusCode);

        if (result != CURLE_OK)
        {
            LOG_WARN("ServerNotificationService: Discord webhook failed: %s", curl_easy_strerror(result));
            return false;
        }

        if (responseMetadata.statusCode >= 200 && responseMetadata.statusCode < 300)
        {
            return true;
        }

        if (responseMetadata.statusCode == 429 && attempt == 0)
        {
            if (responseMetadata.retryAfterMs <= 0)
            {
                responseMetadata.retryAfterMs = ExtractRetryDelayMillisecondsFromJsonBody(responseMetadata.responseBody);
            }

            if (responseMetadata.retryAfterMs > 0 && responseMetadata.retryAfterMs <= 5000)
            {
                LOG_WARN("ServerNotificationService: Discord rate limited; retrying after %ld ms",
                         responseMetadata.retryAfterMs);
                std::this_thread::sleep_for(std::chrono::milliseconds(responseMetadata.retryAfterMs));
                continue;
            }
        }

        LOG_WARN("ServerNotificationService: Discord webhook returned HTTP %ld", responseMetadata.statusCode);
        return false;
    }

    return false;
}
#else
bool PublishNotificationToNtfy(const NotificationEvent& event)
{
    (void)event;
    return !event.delivery.ntfyDeliveryEnabled;
}

bool PublishNotificationToDiscord(const NotificationEvent& event)
{
    (void)event;
    return !event.delivery.discordDeliveryEnabled;
}
#endif

void PublishNotificationEvent(const NotificationEvent& event)
{
    (void)AppendNotificationJsonLine(event);
    (void)AppendGameMasterAuditTextLogLine(event);
    (void)AppendPlayerLoginAuditTextLogLine(event);
    (void)AppendCharacterCreationAuditTextLogLine(event);
    (void)PublishNotificationToNtfy(event);
    (void)PublishNotificationToDiscord(event);
}

void NotificationWorkerMain()
{
    while (true)
    {
        NotificationEvent event;
        unsigned long droppedSinceLastSend = 0;

        {
            std::unique_lock<std::mutex> lock(gNotificationMutex);
            gNotificationCondition.wait(lock, []()
            {
                return !gNotificationRunning.load() || !gNotificationQueue.empty();
            });

            if (!gNotificationRunning.load() && gNotificationQueue.empty())
            {
                break;
            }

            event = std::move(gNotificationQueue.front());
            gNotificationQueue.pop_front();
            droppedSinceLastSend = gDroppedNotificationCount.exchange(0);
        }

        if (droppedSinceLastSend > 0)
        {
            LOG_WARN("ServerNotificationService: dropped %lu queued events due to backpressure",
                     droppedSinceLastSend);
        }

        try
        {
            PublishNotificationEvent(event);
        }
        catch (const std::exception& exception)
        {
            LOG_ERROR("ServerNotificationService: unexpected exception while publishing event '%s': %s",
                      event.eventType.c_str(),
                      exception.what());
        }
        catch (...)
        {
            LOG_ERROR("ServerNotificationService: unknown exception while publishing event '%s'",
                      event.eventType.c_str());
        }
    }
}

void EnqueueNotificationEvent(NotificationEvent event)
{
    if (!gNotificationRunning.load())
    {
        return;
    }

    {
        std::lock_guard<std::mutex> guard(gNotificationMutex);
        if (!gNotificationRunning.load())
        {
            return;
        }

        while (gNotificationQueue.size() >= gNotificationConfig.maxQueuedEvents)
        {
            gNotificationQueue.pop_front();
            gDroppedNotificationCount.fetch_add(1);
        }

        gNotificationQueue.push_back(std::move(event));
    }

    gNotificationCondition.notify_one();
}

} // namespace

std::size_t ParseNotificationQueueCapacity(const char* rawValue)
{
    if (rawValue == nullptr || rawValue[0] == '\0')
    {
        return kDefaultQueueCapacity;
    }

    errno = 0;
    char* endPtr = nullptr;
    const unsigned long parsedValue = std::strtoul(rawValue, &endPtr, 10);
    if (endPtr == rawValue || (endPtr != nullptr && *endPtr != '\0') || errno == ERANGE)
    {
        return kDefaultQueueCapacity;
    }

    if (parsedValue == 0)
    {
        return kDefaultQueueCapacity;
    }

    return std::min<std::size_t>(parsedValue, kMaxQueueCapacity);
}

const char* DefaultNotificationJsonlPath()
{
    return kDefaultJsonlFilePath;
}

const char* DefaultGameMasterAuditTextLogPath()
{
    return kDefaultGameMasterAuditTextLogFilePath;
}

const char* DefaultPlayerLoginAuditTextLogPath()
{
    return kDefaultPlayerLoginAuditTextLogFilePath;
}

const char* DefaultCharacterCreationAuditTextLogPath()
{
    return kDefaultCharacterCreationAuditTextLogFilePath;
}

bool IsSupportedRemoteWebhookUrl(const char* rawUrl)
{
    const std::string url = TrimAsciiWhitespace(rawUrl == nullptr ? "" : rawUrl);
    if (url.empty())
    {
        return false;
    }

    return StartsWith(url, "https://") || StartsWith(url, "http://");
}

void FinalizeNotificationDeliveryValidation(
    NotificationDeliveryConfig& delivery,
    const std::string& sourceLabel);

void FinalizeNotificationDeliveryValidation(
    NotificationDeliveryConfig& delivery,
    const std::string& sourceLabel)
{
    if (!delivery.ntfyTopicUrl.empty() && !IsSupportedRemoteWebhookUrl(delivery.ntfyTopicUrl.c_str()))
    {
        LOG_WARN("ServerNotificationService: %s ntfy topic URL must start with http:// or https://; route disabled",
                 sourceLabel.c_str());
        delivery.ntfyDeliveryEnabled = false;
    }
    else
    {
        delivery.ntfyDeliveryEnabled = !delivery.ntfyTopicUrl.empty();
    }

    if (!delivery.discordWebhookUrl.empty() && !IsSupportedRemoteWebhookUrl(delivery.discordWebhookUrl.c_str()))
    {
        LOG_WARN("ServerNotificationService: %s Discord webhook URL must start with http:// or https://; route disabled",
                 sourceLabel.c_str());
        delivery.discordDeliveryEnabled = false;
    }
    else
    {
        delivery.discordDeliveryEnabled = !delivery.discordWebhookUrl.empty();
    }
}

NotificationDeliveryConfig ParseNotificationTargetConfig(
    const json& targetValue,
    const std::string& targetId)
{
    if (!targetValue.is_object())
    {
        throw std::runtime_error("notification target must be an object");
    }

    NotificationDeliveryConfig delivery;

    const json::const_iterator ntfyIt = targetValue.find("ntfy");
    if (ntfyIt != targetValue.end() && !ntfyIt->is_null())
    {
        if (!ntfyIt->is_object())
        {
            throw std::runtime_error("notification target ntfy config must be an object");
        }

        const json::const_iterator topicUrlIt = ntfyIt->find("topicUrl");
        if (topicUrlIt != ntfyIt->end() && !topicUrlIt->is_null())
        {
            if (!topicUrlIt->is_string())
            {
                throw std::runtime_error("notification target ntfy.topicUrl must be a string");
            }
            delivery.ntfyTopicUrl = TrimAsciiWhitespace(topicUrlIt->get<std::string>());
        }

        const json::const_iterator authTokenIt = ntfyIt->find("authToken");
        if (authTokenIt != ntfyIt->end() && !authTokenIt->is_null())
        {
            if (!authTokenIt->is_string())
            {
                throw std::runtime_error("notification target ntfy.authToken must be a string");
            }
            delivery.ntfyAuthToken = TrimAsciiWhitespace(authTokenIt->get<std::string>());
        }
    }

    const json::const_iterator discordIt = targetValue.find("discord");
    if (discordIt != targetValue.end() && !discordIt->is_null())
    {
        if (!discordIt->is_object())
        {
            throw std::runtime_error("notification target discord config must be an object");
        }

        const json::const_iterator webhookUrlIt = discordIt->find("webhookUrl");
        if (webhookUrlIt != discordIt->end() && !webhookUrlIt->is_null())
        {
            if (!webhookUrlIt->is_string())
            {
                throw std::runtime_error("notification target discord.webhookUrl must be a string");
            }
            delivery.discordWebhookUrl = TrimAsciiWhitespace(webhookUrlIt->get<std::string>());
        }

        const json::const_iterator usernameIt = discordIt->find("username");
        if (usernameIt != discordIt->end() && !usernameIt->is_null())
        {
            if (!usernameIt->is_string())
            {
                throw std::runtime_error("notification target discord.username must be a string");
            }
            delivery.discordUsername = TrimAsciiWhitespace(usernameIt->get<std::string>());
        }

        const json::const_iterator avatarUrlIt = discordIt->find("avatarUrl");
        if (avatarUrlIt != discordIt->end() && !avatarUrlIt->is_null())
        {
            if (!avatarUrlIt->is_string())
            {
                throw std::runtime_error("notification target discord.avatarUrl must be a string");
            }
            delivery.discordAvatarUrl = TrimAsciiWhitespace(avatarUrlIt->get<std::string>());
        }
    }

    FinalizeNotificationDeliveryValidation(
        delivery,
        std::string("notification target '") + targetId + "'");
    return delivery;
}

void MergeNotificationDeliveryConfig(
    NotificationDeliveryConfig& destination,
    const NotificationDeliveryConfig& overlay,
    const std::string& sourceLabel)
{
    if (!overlay.ntfyTopicUrl.empty())
    {
        destination.ntfyTopicUrl = overlay.ntfyTopicUrl;
    }
    if (!overlay.ntfyAuthToken.empty())
    {
        destination.ntfyAuthToken = overlay.ntfyAuthToken;
    }
    if (!overlay.discordWebhookUrl.empty())
    {
        destination.discordWebhookUrl = overlay.discordWebhookUrl;
    }
    if (!overlay.discordUsername.empty())
    {
        destination.discordUsername = overlay.discordUsername;
    }
    if (!overlay.discordAvatarUrl.empty())
    {
        destination.discordAvatarUrl = overlay.discordAvatarUrl;
    }

    FinalizeNotificationDeliveryValidation(destination, sourceLabel);
}

void ParseNotificationTargetsObject(
    const json& targetsValue,
    const std::string& sourceLabel,
    NotificationTargetMap& targets)
{
    if (!targetsValue.is_object())
    {
        throw std::runtime_error(sourceLabel + " must be an object");
    }

    for (json::const_iterator iterator = targetsValue.begin(); iterator != targetsValue.end(); ++iterator)
    {
        if (iterator.key().rfind("_comment", 0) == 0)
        {
            continue;
        }

        targets[iterator.key()] = ParseNotificationTargetConfig(
            *iterator,
            sourceLabel + "." + iterator.key());
    }
}

void ParseNotificationRoutesObject(
    const json& routesValue,
    const std::string& sourceLabel,
    NotificationRouteMap& routes)
{
    if (!routesValue.is_object())
    {
        throw std::runtime_error(sourceLabel + " must be an object");
    }

    for (json::const_iterator iterator = routesValue.begin(); iterator != routesValue.end(); ++iterator)
    {
        if (iterator.key().rfind("_comment", 0) == 0)
        {
            continue;
        }
        if (!iterator->is_string())
        {
            throw std::runtime_error(sourceLabel + "." + iterator.key() + " must be a string");
        }

        routes[iterator.key()] = TrimAsciiWhitespace(iterator->get<std::string>());
    }
}

void ApplyNotificationTargetsAndRoutes(
    NotificationConfig& config,
    const NotificationTargetMap& targets,
    const NotificationRouteMap& routes)
{
    const NotificationTargetMap::const_iterator defaultTargetIt = targets.find("default");
    if (defaultTargetIt != targets.end())
    {
        ApplyNotificationDeliveryToAllEvents(config, defaultTargetIt->second);
    }

    for (const std::pair<const std::string, std::string>& route : routes)
    {
        NotificationDeliveryConfig* delivery = FindNotificationDeliveryByRouteKey(config, route.first);
        if (delivery == nullptr)
        {
            LOG_WARN("ServerNotificationService: notification config route '%s' is unsupported; ignoring",
                     route.first.c_str());
            continue;
        }

        const NotificationTargetMap::const_iterator targetIt = targets.find(route.second);
        if (targetIt == targets.end())
        {
            LOG_WARN("ServerNotificationService: notification config route '%s' references unknown target '%s'; keeping default delivery",
                     route.first.c_str(),
                     route.second.c_str());
            continue;
        }

        *delivery = targetIt->second;
    }

}

void ApplyStructuredNotificationConfig(
    NotificationConfig& config,
    const json& structuredConfig,
    const std::string& secretValuesJsonText,
    bool& jsonlPathProvidedByStructuredConfig)
{
    if (!structuredConfig.is_object())
    {
        throw std::runtime_error("notification config must be a JSON object");
    }

    const json::const_iterator queueCapacityIt = structuredConfig.find("queueCapacity");
    if (queueCapacityIt != structuredConfig.end() && !queueCapacityIt->is_null())
    {
        if (!queueCapacityIt->is_number_integer())
        {
            throw std::runtime_error("notification config queueCapacity must be an integer");
        }

        const int configuredQueueCapacity = queueCapacityIt->get<int>();
        if (configuredQueueCapacity < 1 || configuredQueueCapacity > static_cast<int>(kMaxQueueCapacity))
        {
            throw std::runtime_error("notification config queueCapacity must be between 1 and 1024");
        }

        config.maxQueuedEvents = static_cast<std::size_t>(configuredQueueCapacity);
    }

    const json::const_iterator suppressLifecycleIt = structuredConfig.find("suppressLifecycleEvents");
    if (suppressLifecycleIt != structuredConfig.end() && !suppressLifecycleIt->is_null())
    {
        if (!suppressLifecycleIt->is_boolean())
        {
            throw std::runtime_error("notification config suppressLifecycleEvents must be boolean");
        }
        config.suppressLifecycleEvents = suppressLifecycleIt->get<bool>();
    }

    const json::const_iterator jsonlPathIt = structuredConfig.find("jsonlPath");
    if (jsonlPathIt != structuredConfig.end() && !jsonlPathIt->is_null())
    {
        if (!jsonlPathIt->is_string())
        {
            throw std::runtime_error("notification config jsonlPath must be a string");
        }
        config.jsonlPath = TrimAsciiWhitespace(jsonlPathIt->get<std::string>());
        jsonlPathProvidedByStructuredConfig = true;
    }

    NotificationTargetMap structuredTargets;
    const json::const_iterator targetsIt = structuredConfig.find("targets");
    if (targetsIt != structuredConfig.end() && !targetsIt->is_null())
    {
        ParseNotificationTargetsObject(*targetsIt, "notification config targets", structuredTargets);
    }

    if (!secretValuesJsonText.empty())
    {
        NotificationTargetMap secretValueTargets;
        ParseNotificationTargetsObject(
            json::parse(secretValuesJsonText),
            "notification secret target values",
            secretValueTargets);

        for (const std::pair<const std::string, NotificationDeliveryConfig>& secretTarget : secretValueTargets)
        {
            NotificationDeliveryConfig& targetDelivery = structuredTargets[secretTarget.first];
            MergeNotificationDeliveryConfig(
                targetDelivery,
                secretTarget.second,
                std::string("notification target '") + secretTarget.first + "'");
        }
    }

    NotificationRouteMap structuredRoutes;
    const json::const_iterator routesIt = structuredConfig.find("routes");
    if (routesIt != structuredConfig.end() && !routesIt->is_null())
    {
        ParseNotificationRoutesObject(*routesIt, "notification config routes", structuredRoutes);
    }

    ApplyNotificationTargetsAndRoutes(config, structuredTargets, structuredRoutes);
}

NotificationConfig ReadNotificationConfigFromStructuredInputs(
    const std::string& structuredConfigText,
    const std::string& structuredSecretValuesText,
    const std::string& gameMasterAuditTextLogPath,
    const std::string& playerLoginAuditTextLogPath,
    const std::string& characterCreationAuditTextLogPath)
{
    NotificationConfig config;

    bool jsonlPathProvidedByStructuredConfig = false;
    if (!structuredConfigText.empty() || !structuredSecretValuesText.empty())
    {
        try
        {
            ApplyStructuredNotificationConfig(
                config,
                structuredConfigText.empty() ? json::object() : json::parse(structuredConfigText),
                structuredSecretValuesText,
                jsonlPathProvidedByStructuredConfig);
        }
        catch (const std::exception& exception)
        {
            LOG_WARN("ServerNotificationService: failed to parse runtime notification config file inputs: %s",
                     exception.what());
        }
    }

    if (!jsonlPathProvidedByStructuredConfig &&
        NotificationConfigHasAnyConfiguredRemoteEndpoint(config))
    {
        config.jsonlPath = kDefaultJsonlFilePath;
    }

    config.gmAuditTextLogPath = gameMasterAuditTextLogPath.empty()
        ? kDefaultGameMasterAuditTextLogFilePath
        : TrimAsciiWhitespace(gameMasterAuditTextLogPath);
    config.playerLoginAuditTextLogPath = playerLoginAuditTextLogPath.empty()
        ? kDefaultPlayerLoginAuditTextLogFilePath
        : TrimAsciiWhitespace(playerLoginAuditTextLogPath);
    config.characterCreationAuditTextLogPath = characterCreationAuditTextLogPath.empty()
        ? kDefaultCharacterCreationAuditTextLogFilePath
        : TrimAsciiWhitespace(characterCreationAuditTextLogPath);

    config.localLogEnabled = !config.jsonlPath.empty();
    return config;
}

NotificationConfig ReadNotificationConfigFromRuntimeConfig()
{
    return ReadNotificationConfigFromStructuredInputs(
        OberinServerRuntimeConfig::ReadNotificationEventConfigJsonText(),
        OberinServerRuntimeConfig::ReadNotificationSecretValuesJsonText(),
        OberinServerRuntimeConfig::ReadGameMasterAuditTextLogPathText(),
        OberinServerRuntimeConfig::ReadPlayerLoginAuditTextLogPathText(),
        OberinServerRuntimeConfig::ReadCharacterCreationAuditTextLogPathText());
}

std::string BuildNotificationJsonLine(const char* occurredAtIsoUtc,
                                      const char* eventType,
                                      const char* actorName,
                                      const char* sourceIp,
                                      const char* title,
                                      const char* body,
                                      const char* sourceDetails)
{
    ordered_json payload = {
        {"occurredAt", occurredAtIsoUtc == nullptr ? "" : occurredAtIsoUtc},
        {"eventType", eventType == nullptr ? "" : eventType},
        {"actorName", actorName == nullptr ? "" : actorName},
        {"sourceIp", sourceIp == nullptr ? "" : sourceIp},
        {"sourceDetails", sourceDetails == nullptr ? "" : sourceDetails},
        {"title", title == nullptr ? "" : title},
        {"body", body == nullptr ? "" : body},
    };

    payload["source"] = ParseNotificationSourceDetailsJson(sourceIp, sourceDetails);
    return DumpJsonPayload(payload);
}

std::string BuildGameMasterAuditTextLogLine(const char* occurredAtIsoUtc,
                                            const char* actorName,
                                            const char* sourceIp,
                                            const char* body,
                                            const char* sourceDetails)
{
    return BuildActorAuditTextLogLine(
        occurredAtIsoUtc,
        "gm",
        actorName,
        sourceIp,
        body,
        sourceDetails);
}

std::string BuildActorAuditTextLogLine(const char* occurredAtIsoUtc,
                                       const char* actorLabel,
                                       const char* actorName,
                                       const char* sourceIp,
                                       const char* body,
                                       const char* sourceDetails)
{
    std::ostringstream line;
    line << "[" << (occurredAtIsoUtc == nullptr ? "" : occurredAtIsoUtc) << "] ";
    line << (actorLabel == nullptr ? "actor" : actorLabel) << "=" << (actorName == nullptr ? "" : actorName);
    if (sourceIp != nullptr && sourceIp[0] != '\0')
    {
        line << " sourceIp=" << sourceIp;
    }
    if (body != nullptr && body[0] != '\0')
    {
        line << " " << body;
    }
    if (sourceDetails != nullptr && sourceDetails[0] != '\0')
    {
        line << " sourceDetails=" << sourceDetails;
    }
    return line.str();
}

std::string BuildDiscordWebhookJsonBody(const char* title,
                                        const char* body,
                                        const char* username,
                                        const char* avatarUrl)
{
    NotificationEvent event;
    event.title = title == nullptr ? "" : title;
    event.body = body == nullptr ? "" : body;

    ordered_json payload = {
        {"content", BuildDiscordMessageContent(event)},
        {"allowed_mentions", ordered_json{
            {"parse", ordered_json::array()},
        }},
    };

    if (username != nullptr && username[0] != '\0')
    {
        payload["username"] = username;
    }

    if (avatarUrl != nullptr && avatarUrl[0] != '\0')
    {
        payload["avatar_url"] = avatarUrl;
    }

    return DumpJsonPayload(payload);
}

} // namespace OberinServerNotificationInternal

extern "C" void notifysvc_Start(void)
{
    using namespace OberinServerNotificationInternal;

    std::lock_guard<std::mutex> guard(gNotificationMutex);
    if (gNotificationWorker != nullptr || gNotificationRunning.load())
    {
        return;
    }

    gNotificationConfig = ReadNotificationConfigFromRuntimeConfig();
    if (!NotificationConfigHasAnySinkEnabled(gNotificationConfig))
    {
        return;
    }

#ifdef OBERIN_HAVE_LIBCURL
    if (NotificationConfigHasAnyRemoteDelivery(gNotificationConfig))
    {
        if (curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK)
        {
            LOG_WARN("ServerNotificationService: curl_global_init failed, disabling remote webhook delivery");
            DisableAllRemoteNotificationDeliveries(gNotificationConfig);
        }
        else
        {
            gCurlInitialized = true;
        }
    }
#else
    if (NotificationConfigHasAnyRemoteDelivery(gNotificationConfig))
    {
        fprintf(stderr,
                "[WARN] ServerNotificationService: built without libcurl; remote ntfy/Discord delivery is disabled and only local JSONL audit logging will run.\n");
        LOG_WARN("ServerNotificationService: built without libcurl, remote webhook delivery disabled");
        DisableAllRemoteNotificationDeliveries(gNotificationConfig);
    }
#endif

    if (!NotificationConfigHasAnySinkEnabled(gNotificationConfig))
    {
#ifdef OBERIN_HAVE_LIBCURL
        if (gCurlInitialized)
        {
            curl_global_cleanup();
            gCurlInitialized = false;
        }
#endif
        return;
    }

    gDroppedNotificationCount.store(0);
    gNotificationRunning.store(true);
    gNotificationWorker = new std::thread(NotificationWorkerMain);
    LOG_INFO("ServerNotificationService started (ntfy=%s, discord=%s, local_log=%s, gm_audit_log=%s, player_login_audit=%s, character_creation_audit=%s, queue=%zu)",
             NotificationConfigHasAnyNtfyDelivery(gNotificationConfig) ? "on" : "off",
             NotificationConfigHasAnyDiscordDelivery(gNotificationConfig) ? "on" : "off",
             gNotificationConfig.localLogEnabled ? "on" : "off",
             gNotificationConfig.gmAuditTextLogPath.empty() ? "off" : "on",
             gNotificationConfig.playerLoginAuditTextLogPath.empty() ? "off" : "on",
             gNotificationConfig.characterCreationAuditTextLogPath.empty() ? "off" : "on",
             gNotificationConfig.maxQueuedEvents);
}

extern "C" void notifysvc_Stop(void)
{
    using namespace OberinServerNotificationInternal;

    std::thread* workerToJoin = nullptr;
    {
        std::lock_guard<std::mutex> guard(gNotificationMutex);
        if (gNotificationWorker == nullptr && !gNotificationRunning.load())
        {
            return;
        }

        gNotificationRunning.store(false);
        workerToJoin = gNotificationWorker;
        gNotificationWorker = nullptr;
    }

    gNotificationCondition.notify_all();
    if (workerToJoin != nullptr)
    {
        workerToJoin->join();
        delete workerToJoin;
    }

    {
        std::lock_guard<std::mutex> guard(gNotificationMutex);
        gNotificationQueue.clear();
    }

#ifdef OBERIN_HAVE_LIBCURL
    if (gCurlInitialized)
    {
        curl_global_cleanup();
        gCurlInitialized = false;
    }
#endif

    LOG_INFO("ServerNotificationService stopped");
}

extern "C" void notifysvc_EmitPlayerLogin(const char* playerName, const char* sourceIp, int onlinePlayerCount)
{
    notifysvc_EmitPlayerLoginDetailed(playerName, sourceIp, nullptr, onlinePlayerCount);
}

extern "C" void notifysvc_EmitPlayerLoginDetailed(const char* playerName,
                                                  const char* sourceIp,
                                                  const notifysvc_AuditSourceMetadata* sourceMetadata,
                                                  int onlinePlayerCount)
{
    using namespace OberinServerNotificationInternal;

    const std::string actorName = TruncateUtf8Agnostic(playerName, kMaxActorNameLength);
    if (actorName.empty())
    {
        return;
    }

    std::ostringstream body;
    body << "Player logged in: " << actorName;
    body << " (online: " << ClampOnlinePlayerCountForNotification(onlinePlayerCount) << ")";
    EnqueueNotificationEvent(BuildNotificationEvent(
        "player_login",
        actorName.c_str(),
        sourceIp,
        sourceMetadata,
        "Oberin player login",
        body.str().c_str(),
        "login",
        gNotificationConfig.playerLoginDelivery));
}

extern "C" void notifysvc_EmitPlayerSaveFailure(const char* playerName,
                                                const char* sourceIp,
                                                const char* failureReason)
{
    notifysvc_EmitPlayerSaveFailureDetailed(playerName, sourceIp, nullptr, failureReason);
}

extern "C" void notifysvc_EmitPlayerSaveFailureDetailed(const char* playerName,
                                                        const char* sourceIp,
                                                        const notifysvc_AuditSourceMetadata* sourceMetadata,
                                                        const char* failureReason)
{
    using namespace OberinServerNotificationInternal;

    const std::string actorName = TruncateUtf8Agnostic(playerName, kMaxActorNameLength);
    const std::string reason = TruncateUtf8Agnostic(failureReason, kMaxBodyLength);
    if (actorName.empty())
    {
        return;
    }

    std::ostringstream body;
    body << "PLAYER ACCOUNT SAVE FAILED\n";
    body << "Player: " << actorName << "\n";
    body << "Impact: account progress may not persist until this save issue is fixed.\n";
    if (!reason.empty())
    {
        body << "Reason: " << reason;
    }
    else
    {
        body << "Reason: no failure detail was provided.";
    }

    EnqueueNotificationEvent(BuildNotificationEvent(
        "player_save_failed",
        actorName.c_str(),
        sourceIp,
        sourceMetadata,
        "Oberin player save failed",
        body.str().c_str(),
        "warning",
        gNotificationConfig.playerLoginDelivery));
}

extern "C" void notifysvc_EmitPlayerLogout(const char* playerName, const char* sourceIp, int onlinePlayerCount)
{
    notifysvc_EmitPlayerLogoutDetailed(playerName, sourceIp, nullptr, onlinePlayerCount);
}

extern "C" void notifysvc_EmitPlayerLogoutDetailed(const char* playerName,
                                                   const char* sourceIp,
                                                   const notifysvc_AuditSourceMetadata* sourceMetadata,
                                                   int onlinePlayerCount)
{
    using namespace OberinServerNotificationInternal;

    const std::string actorName = TruncateUtf8Agnostic(playerName, kMaxActorNameLength);
    if (actorName.empty())
    {
        return;
    }

    std::ostringstream body;
    body << "Player logged out: " << actorName;
    body << " (online: " << ClampOnlinePlayerCountForNotification(onlinePlayerCount) << ")";
    EnqueueNotificationEvent(BuildNotificationEvent(
        "player_logout",
        actorName.c_str(),
        sourceIp,
        sourceMetadata,
        "Oberin player logout",
        body.str().c_str(),
        "logout",
        gNotificationConfig.playerLogoutDelivery));
}

extern "C" void notifysvc_EmitHelpRequest(const char* playerName, const char* sourceIp)
{
    notifysvc_EmitHelpRequestDetailed(playerName, sourceIp, nullptr);
}

extern "C" void notifysvc_EmitHelpRequestDetailed(const char* playerName,
                                                  const char* sourceIp,
                                                  const notifysvc_AuditSourceMetadata* sourceMetadata)
{
    using namespace OberinServerNotificationInternal;

    const std::string actorName = TruncateUtf8Agnostic(playerName, kMaxActorNameLength);
    if (actorName.empty())
    {
        return;
    }

    const std::string body = std::string("Player requested help: ") + actorName;
    EnqueueNotificationEvent(BuildNotificationEvent(
        "help_request",
        actorName.c_str(),
        sourceIp,
        sourceMetadata,
        "Oberin help request",
        body.c_str(),
        "help",
        gNotificationConfig.helpRequestDelivery));
}

extern "C" void notifysvc_EmitGameMasterCommandAudit(const char* gameMasterName,
                                                     const char* commandName,
                                                     const char* detailText,
                                                     const char* sourceIp)
{
    notifysvc_EmitGameMasterCommandAuditDetailed(gameMasterName, commandName, detailText, sourceIp, nullptr);
}

extern "C" void notifysvc_EmitGameMasterCommandAuditDetailed(const char* gameMasterName,
                                                             const char* commandName,
                                                             const char* detailText,
                                                             const char* sourceIp,
                                                             const notifysvc_AuditSourceMetadata* sourceMetadata)
{
    using namespace OberinServerNotificationInternal;

    const std::string actorName = TruncateUtf8Agnostic(gameMasterName, kMaxActorNameLength);
    const std::string command = TruncateUtf8Agnostic(commandName, 128);
    const std::string detail = TruncateUtf8Agnostic(detailText, kMaxBodyLength / 2);
    if (actorName.empty() || command.empty())
    {
        return;
    }

    std::ostringstream body;
    body << "GM command " << command << ": " << actorName;
    if (!detail.empty())
    {
        body << " [" << detail << "]";
    }
    EnqueueNotificationEvent(BuildNotificationEvent(
        "gm_command_audit",
        actorName.c_str(),
        sourceIp,
        sourceMetadata,
        "Oberin GM command audit",
        body.str().c_str(),
        "help",
        gNotificationConfig.gmCommandAuditDelivery));
}

extern "C" void notifysvc_EmitCharacterCreated(const char* characterName, const char* characterClass, const char* sourceIp)
{
    notifysvc_EmitCharacterCreatedDetailed(characterName, characterClass, sourceIp, nullptr);
}

extern "C" void notifysvc_EmitCharacterCreatedDetailed(const char* characterName,
                                                       const char* characterClass,
                                                       const char* sourceIp,
                                                       const notifysvc_AuditSourceMetadata* sourceMetadata)
{
    using namespace OberinServerNotificationInternal;

    const std::string actorName = TruncateUtf8Agnostic(characterName, kMaxActorNameLength);
    if (actorName.empty())
    {
        return;
    }

    const std::string className = TruncateUtf8Agnostic(characterClass, 64);
    std::string body = std::string("Character created: ") + actorName;
    if (!className.empty())
    {
        body += " (";
        body += className;
        body += ")";
    }

    EnqueueNotificationEvent(BuildNotificationEvent(
        "character_created",
        actorName.c_str(),
        sourceIp,
        sourceMetadata,
        "Oberin character created",
        body.c_str(),
        "character",
        gNotificationConfig.characterCreatedDelivery));
}

extern "C" void notifysvc_EmitServerStarted(void)
{
    using namespace OberinServerNotificationInternal;

    if (gNotificationConfig.suppressLifecycleEvents)
    {
        return;
    }

    EnqueueNotificationEvent(BuildNotificationEvent(
        "server_started",
        "",
        "",
        nullptr,
        "Oberin server started",
        "Server started.",
        "server",
        gNotificationConfig.serverStartedDelivery));
}

extern "C" void notifysvc_EmitServerStopped(void)
{
    using namespace OberinServerNotificationInternal;

    if (gNotificationConfig.suppressLifecycleEvents)
    {
        return;
    }

    EnqueueNotificationEvent(BuildNotificationEvent(
        "server_stopped",
        "",
        "",
        nullptr,
        "Oberin server stopped",
        "Server stopped.",
        "server",
        gNotificationConfig.serverStoppedDelivery));
}

extern "C" void notifysvc_EmitCharacterCreatorEnabled(const char* actorName, const char* sourceIp)
{
    notifysvc_EmitCharacterCreatorEnabledDetailed(actorName, sourceIp, nullptr);
}

extern "C" void notifysvc_EmitCharacterCreatorEnabledDetailed(const char* actorName,
                                                              const char* sourceIp,
                                                              const notifysvc_AuditSourceMetadata* sourceMetadata)
{
    using namespace OberinServerNotificationInternal;

    const std::string actor = TruncateUtf8Agnostic(actorName, kMaxActorNameLength);
    std::string body = "Character Creator enabled.";
    if (!actor.empty())
    {
        body = std::string("Character Creator enabled by: ") + actor;
    }

    EnqueueNotificationEvent(BuildNotificationEvent(
        "character_creator_enabled",
        actor.c_str(),
        sourceIp,
        sourceMetadata,
        "Oberin Character Creator enabled",
        body.c_str(),
        "character",
        gNotificationConfig.characterCreatorEnabledDelivery));
}

extern "C" void notifysvc_EmitCharacterCreatorDisabled(const char* actorName, const char* sourceIp)
{
    notifysvc_EmitCharacterCreatorDisabledDetailed(actorName, sourceIp, nullptr);
}

extern "C" void notifysvc_EmitCharacterCreatorDisabledDetailed(const char* actorName,
                                                               const char* sourceIp,
                                                               const notifysvc_AuditSourceMetadata* sourceMetadata)
{
    using namespace OberinServerNotificationInternal;

    const std::string actor = TruncateUtf8Agnostic(actorName, kMaxActorNameLength);
    std::string body = "Character Creator disabled.";
    if (!actor.empty())
    {
        body = std::string("Character Creator disabled by: ") + actor;
    }

    EnqueueNotificationEvent(BuildNotificationEvent(
        "character_creator_disabled",
        actor.c_str(),
        sourceIp,
        sourceMetadata,
        "Oberin Character Creator disabled",
        body.c_str(),
        "character",
        gNotificationConfig.characterCreatorDisabledDelivery));
}
