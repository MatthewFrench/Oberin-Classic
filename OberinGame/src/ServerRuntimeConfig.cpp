// File-backed runtime configuration for the native server.
//
// Why this exists:
// - per-server operational configuration should be loaded from one owned file
//   contract rather than scattered getenv calls
// - startup services need a stable place to query typed config without caring
//   how deploy/local tooling produced that file
//
// Current file contract:
// - default relative runtime path under the current seed/package runtime root:
//   "Oberin Config/Server Runtime Config.json"
// - optional local/dev absolute or cwd-relative override via
//   OBERIN_SERVER_RUNTIME_CONFIG_PATH; when that file is missing, startup
//   falls back to the packaged default path instead of failing
// - top-level object
// - optional schemaVersion integer
// - optional "server" object with:
//   - "presentation.loginMessageLines": string[]
//   - "notifications.events": object
//   - "notifications.secretValues": object

#include "ServerRuntimeConfig.h"

#include "OberinLogging.h"

#ifdef end
#pragma push_macro("end")
#undef end
#define OBERIN_RESTORE_SERVER_RUNTIME_CONFIG_end 1
#endif

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wtautological-constant-out-of-range-compare"
#endif
#include <nlohmann/json.hpp>
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

#ifdef OBERIN_RESTORE_SERVER_RUNTIME_CONFIG_end
#pragma pop_macro("end")
#undef OBERIN_RESTORE_SERVER_RUNTIME_CONFIG_end
#endif

#include <cstdio>
#include <cstdlib>
#include <algorithm>
#include <mutex>
#include <stdexcept>

namespace OberinServerRuntimeConfig
{

namespace
{

using ordered_json = nlohmann::ordered_json;

constexpr const char* kServerRuntimeConfigPath = "Oberin Config/Server Runtime Config.json";
constexpr const char* kServerRuntimeConfigOverridePathEnvironmentKey = "OBERIN_SERVER_RUNTIME_CONFIG_PATH";
constexpr int kServerRuntimeConfigSchemaVersion = 1;

struct RuntimeConfigState
{
    bool attemptedLoad = false;
    bool loaded = false;
    ordered_json document = ordered_json::object();
    std::string serverIdText;
    std::string serverFeatureFlagsJsonText;
    std::string serverRuntimeConfigJsonText;
    std::string notificationEventsJsonText;
    std::string notificationSecretValuesJsonText;
    std::string notificationJsonlPathText;
    std::string gameMasterAuditTextLogPathText;
    std::string playerLoginAuditTextLogPathText;
    std::string characterCreationAuditTextLogPathText;
    std::string loginMessageText;
};

std::mutex gRuntimeConfigMutex;
RuntimeConfigState gRuntimeConfigState;

std::string ReadEnvironmentString(const char* key)
{
    const char* rawValue = std::getenv(key);
    return rawValue == nullptr ? std::string() : std::string(rawValue);
}

std::string ReadRuntimeConfigFileTextFromPath(const char* configPath)
{
    std::string text;
    if (configPath == nullptr || configPath[0] == '\0')
    {
        return text;
    }

    FILE* stream = std::fopen(configPath, "r");
    if (stream == nullptr)
    {
        return text;
    }

    char buffer[4096];
    while (true)
    {
        const std::size_t bytesRead = fread(buffer, 1, sizeof(buffer), stream);
        if (bytesRead > 0)
        {
            text.append(buffer, bytesRead);
        }
        if (bytesRead < sizeof(buffer))
        {
            break;
        }
    }

    fclose(stream);
    return text;
}

std::string NormalizeConfigPathForComparison(const std::string& inputPath)
{
    std::string normalized = inputPath;
    std::replace(normalized.begin(), normalized.end(), '\\', '/');
    std::transform(
        normalized.begin(),
        normalized.end(),
        normalized.begin(),
        [](unsigned char character) {
            return static_cast<char>(std::tolower(character));
        });
    return normalized;
}

bool IsPathInsideMacBundleResources(const std::string& inputPath)
{
    const std::string normalizedPath = NormalizeConfigPathForComparison(inputPath);
    return normalizedPath.find(".app/contents/resources/") != std::string::npos
        || (normalizedPath.size() >= std::strlen(".app/contents/resources")
            && normalizedPath.rfind(".app/contents/resources") == normalizedPath.size() - std::strlen(".app/contents/resources"));
}

std::string ResolveRuntimeConfigPath()
{
    const std::string configuredOverridePath = ReadEnvironmentString(kServerRuntimeConfigOverridePathEnvironmentKey);
    if (!configuredOverridePath.empty())
    {
        if (IsPathInsideMacBundleResources(configuredOverridePath))
        {
            LOG_WARN(
                "ServerRuntimeConfig: refusing override path inside signed app bundle resources: %s",
                configuredOverridePath.c_str());
            return kServerRuntimeConfigPath;
        }

        const std::string overrideText = ReadRuntimeConfigFileTextFromPath(configuredOverridePath.c_str());
        if (!overrideText.empty())
        {
            return configuredOverridePath;
        }
    }

    return kServerRuntimeConfigPath;
}

const ordered_json* FindObjectMember(const ordered_json& value, const char* key)
{
    if (!value.is_object() || key == nullptr)
    {
        return nullptr;
    }

    const ordered_json::const_iterator it = value.find(key);
    if (it == value.end() || !it->is_object())
    {
        return nullptr;
    }
    return &(*it);
}

const ordered_json* FindArrayMember(const ordered_json& value, const char* key)
{
    if (!value.is_object() || key == nullptr)
    {
        return nullptr;
    }

    const ordered_json::const_iterator it = value.find(key);
    if (it == value.end() || !it->is_array())
    {
        return nullptr;
    }
    return &(*it);
}

const ordered_json* FindStringMember(const ordered_json& value, const char* key)
{
    if (!value.is_object() || key == nullptr)
    {
        return nullptr;
    }

    const ordered_json::const_iterator it = value.find(key);
    if (it == value.end() || !it->is_string())
    {
        return nullptr;
    }
    return &(*it);
}

std::string JoinLoginMessageLines(const ordered_json& linesValue)
{
    if (!linesValue.is_array())
    {
        throw std::runtime_error("server.presentation.loginMessageLines must be an array");
    }

    std::string joined;
    bool first = true;
    for (const ordered_json& lineValue : linesValue)
    {
        if (!lineValue.is_string())
        {
            throw std::runtime_error("server.presentation.loginMessageLines entries must be strings");
        }

        if (!first)
        {
            joined.push_back('\n');
        }
        joined.append(lineValue.get<std::string>());
        first = false;
    }

    return joined;
}

void LoadRuntimeConfigLocked()
{
    if (gRuntimeConfigState.attemptedLoad)
    {
        return;
    }
    gRuntimeConfigState.attemptedLoad = true;

    const std::string configPath = ResolveRuntimeConfigPath();
    const std::string configText = ReadRuntimeConfigFileTextFromPath(configPath.c_str());
    if (configText.empty())
    {
        return;
    }

    try
    {
        ordered_json parsed = ordered_json::parse(configText);
        if (!parsed.is_object())
        {
            throw std::runtime_error("runtime config document must be a JSON object");
        }

        const ordered_json::const_iterator schemaVersionIt = parsed.find("schemaVersion");
        if (schemaVersionIt != parsed.end() && !schemaVersionIt->is_null())
        {
            if (!schemaVersionIt->is_number_integer())
            {
                throw std::runtime_error("schemaVersion must be an integer");
            }
            if (schemaVersionIt->get<int>() != kServerRuntimeConfigSchemaVersion)
            {
                throw std::runtime_error("unsupported schemaVersion");
            }
        }

        const ordered_json* serverObject = FindObjectMember(parsed, "server");
        if (serverObject != nullptr)
        {
            const ordered_json* serverIdValue = FindStringMember(*serverObject, "id");
            if (serverIdValue != nullptr)
            {
                gRuntimeConfigState.serverIdText = serverIdValue->get<std::string>();
            }

            const ordered_json* featureFlagsObject = FindObjectMember(*serverObject, "featureFlags");
            if (featureFlagsObject != nullptr)
            {
                gRuntimeConfigState.serverFeatureFlagsJsonText = featureFlagsObject->dump();
            }

            const ordered_json* runtimeConfigObject = FindObjectMember(*serverObject, "runtimeConfig");
            if (runtimeConfigObject != nullptr)
            {
                gRuntimeConfigState.serverRuntimeConfigJsonText = runtimeConfigObject->dump();
            }

            const ordered_json* presentationObject = FindObjectMember(*serverObject, "presentation");
            if (presentationObject != nullptr)
            {
                const ordered_json* loginMessageLines = FindArrayMember(*presentationObject, "loginMessageLines");
                if (loginMessageLines != nullptr)
                {
                    gRuntimeConfigState.loginMessageText = JoinLoginMessageLines(*loginMessageLines);
                }
            }

            const ordered_json* notificationsObject = FindObjectMember(*serverObject, "notifications");
            if (notificationsObject != nullptr)
            {
                const ordered_json* jsonlPathValue = FindStringMember(*notificationsObject, "jsonlPath");
                if (jsonlPathValue != nullptr)
                {
                    gRuntimeConfigState.notificationJsonlPathText = jsonlPathValue->get<std::string>();
                }

                const ordered_json* eventsObject = FindObjectMember(*notificationsObject, "events");
                if (eventsObject != nullptr)
                {
                    gRuntimeConfigState.notificationEventsJsonText = eventsObject->dump();
                }

                const ordered_json* secretValuesObject = FindObjectMember(*notificationsObject, "secretValues");
                if (secretValuesObject != nullptr)
                {
                    gRuntimeConfigState.notificationSecretValuesJsonText = secretValuesObject->dump();
                }

                const ordered_json* auditPathsObject = FindObjectMember(*notificationsObject, "auditPaths");
                if (auditPathsObject != nullptr)
                {
                    const ordered_json* gameMasterAuditPathValue = FindStringMember(*auditPathsObject, "gameMasterTextLogPath");
                    if (gameMasterAuditPathValue != nullptr)
                    {
                        gRuntimeConfigState.gameMasterAuditTextLogPathText = gameMasterAuditPathValue->get<std::string>();
                    }

                    const ordered_json* playerLoginAuditPathValue = FindStringMember(*auditPathsObject, "playerLoginTextLogPath");
                    if (playerLoginAuditPathValue != nullptr)
                    {
                        gRuntimeConfigState.playerLoginAuditTextLogPathText = playerLoginAuditPathValue->get<std::string>();
                    }

                    const ordered_json* characterCreationAuditPathValue = FindStringMember(*auditPathsObject, "characterCreationTextLogPath");
                    if (characterCreationAuditPathValue != nullptr)
                    {
                        gRuntimeConfigState.characterCreationAuditTextLogPathText = characterCreationAuditPathValue->get<std::string>();
                    }
                }
            }
        }

        gRuntimeConfigState.document = std::move(parsed);
        gRuntimeConfigState.loaded = true;
        LOG_INFO("ServerRuntimeConfig loaded from %s", configPath.c_str());
    }
    catch (const std::exception& exception)
    {
        LOG_WARN("ServerRuntimeConfig: failed to load %s: %s", configPath.c_str(), exception.what());
        gRuntimeConfigState = RuntimeConfigState{};
        gRuntimeConfigState.attemptedLoad = true;
    }
}

} // namespace

void Start()
{
    std::lock_guard<std::mutex> guard(gRuntimeConfigMutex);
    LoadRuntimeConfigLocked();
}

void Stop()
{
    std::lock_guard<std::mutex> guard(gRuntimeConfigMutex);
    gRuntimeConfigState = RuntimeConfigState{};
}

void ResetForTests()
{
    Stop();
}

std::string ReadServerIdText()
{
    std::lock_guard<std::mutex> guard(gRuntimeConfigMutex);
    LoadRuntimeConfigLocked();
    return gRuntimeConfigState.serverIdText;
}

std::string ReadServerFeatureFlagsJsonText()
{
    std::lock_guard<std::mutex> guard(gRuntimeConfigMutex);
    LoadRuntimeConfigLocked();
    return gRuntimeConfigState.serverFeatureFlagsJsonText;
}

std::string ReadServerRuntimeConfigJsonText()
{
    std::lock_guard<std::mutex> guard(gRuntimeConfigMutex);
    LoadRuntimeConfigLocked();
    return gRuntimeConfigState.serverRuntimeConfigJsonText;
}

std::string ReadNotificationEventConfigJsonText()
{
    std::lock_guard<std::mutex> guard(gRuntimeConfigMutex);
    LoadRuntimeConfigLocked();
    return gRuntimeConfigState.notificationEventsJsonText;
}

std::string ReadNotificationSecretValuesJsonText()
{
    std::lock_guard<std::mutex> guard(gRuntimeConfigMutex);
    LoadRuntimeConfigLocked();
    return gRuntimeConfigState.notificationSecretValuesJsonText;
}

std::string ReadNotificationJsonlPathText()
{
    std::lock_guard<std::mutex> guard(gRuntimeConfigMutex);
    LoadRuntimeConfigLocked();
    return gRuntimeConfigState.notificationJsonlPathText;
}

std::string ReadGameMasterAuditTextLogPathText()
{
    std::lock_guard<std::mutex> guard(gRuntimeConfigMutex);
    LoadRuntimeConfigLocked();
    return gRuntimeConfigState.gameMasterAuditTextLogPathText;
}

std::string ReadPlayerLoginAuditTextLogPathText()
{
    std::lock_guard<std::mutex> guard(gRuntimeConfigMutex);
    LoadRuntimeConfigLocked();
    return gRuntimeConfigState.playerLoginAuditTextLogPathText;
}

std::string ReadCharacterCreationAuditTextLogPathText()
{
    std::lock_guard<std::mutex> guard(gRuntimeConfigMutex);
    LoadRuntimeConfigLocked();
    return gRuntimeConfigState.characterCreationAuditTextLogPathText;
}

const char* GetConfiguredLoginMessageText()
{
    std::lock_guard<std::mutex> guard(gRuntimeConfigMutex);
    LoadRuntimeConfigLocked();
    return gRuntimeConfigState.loginMessageText.empty()
        ? nullptr
        : gRuntimeConfigState.loginMessageText.c_str();
}

} // namespace OberinServerRuntimeConfig

extern "C" void serverruntimeconfig_Start(void)
{
    OberinServerRuntimeConfig::Start();
}

extern "C" void serverruntimeconfig_Stop(void)
{
    OberinServerRuntimeConfig::Stop();
}

extern "C" void serverruntimeconfig_ResetForTests(void)
{
    OberinServerRuntimeConfig::ResetForTests();
}

extern "C" const char* serverruntimeconfig_GetConfiguredLoginMessageText(void)
{
    return OberinServerRuntimeConfig::GetConfiguredLoginMessageText();
}
