// Optional server-side notification fanout for operator-facing events.
// Gameplay/auth paths only enqueue structured events here; outbound delivery
// happens on a background worker so unreachable ntfy endpoints never block
// the main server runtime.

#ifndef OBERIN_SERVER_NOTIFICATION_SERVICE_H
#define OBERIN_SERVER_NOTIFICATION_SERVICE_H

typedef struct notifysvc_AuditSourceMetadata
{
    char kind[64];
    char peerIp[64];
    char origin[256];
    char userAgent[256];
    char cloudFrontRequestId[128];
    char serverId[64];
    char viewerIpHeader[64];
    char forwardedFor[256];
    char path[256];
} notifysvc_AuditSourceMetadata;

#ifdef __cplusplus
#include <cstddef>
#include <string>

namespace OberinServerNotificationInternal
{

struct NotificationDeliveryConfig
{
    bool ntfyDeliveryEnabled = false;
    bool discordDeliveryEnabled = false;
    std::string ntfyTopicUrl;
    std::string ntfyAuthToken;
    std::string discordWebhookUrl;
    std::string discordUsername;
    std::string discordAvatarUrl;
};

struct NotificationConfig
{
    bool suppressLifecycleEvents = false;
    bool localLogEnabled = false;
    std::size_t maxQueuedEvents = 128;
    std::string jsonlPath;
    std::string gmAuditTextLogPath;
    std::string playerLoginAuditTextLogPath;
    std::string characterCreationAuditTextLogPath;
    NotificationDeliveryConfig playerLoginDelivery;
    NotificationDeliveryConfig playerLogoutDelivery;
    NotificationDeliveryConfig helpRequestDelivery;
    NotificationDeliveryConfig gmCommandAuditDelivery;
    NotificationDeliveryConfig characterCreatedDelivery;
    NotificationDeliveryConfig serverStartedDelivery;
    NotificationDeliveryConfig serverStoppedDelivery;
    NotificationDeliveryConfig characterCreatorEnabledDelivery;
    NotificationDeliveryConfig characterCreatorDisabledDelivery;
};

NotificationConfig ReadNotificationConfigFromRuntimeConfig();
std::size_t ParseNotificationQueueCapacity(const char* rawValue);
const char* DefaultNotificationJsonlPath();
const char* DefaultGameMasterAuditTextLogPath();
const char* DefaultPlayerLoginAuditTextLogPath();
const char* DefaultCharacterCreationAuditTextLogPath();
bool IsSupportedRemoteWebhookUrl(const char* rawUrl);
std::string BuildNotificationJsonLine(const char* occurredAtIsoUtc,
                                      const char* eventType,
                                      const char* actorName,
                                      const char* sourceIp,
                                      const char* title,
                                      const char* body,
                                      const char* sourceDetails = nullptr);
std::string BuildGameMasterAuditTextLogLine(const char* occurredAtIsoUtc,
                                            const char* actorName,
                                            const char* sourceIp,
                                            const char* body,
                                            const char* sourceDetails = nullptr);
std::string BuildActorAuditTextLogLine(const char* occurredAtIsoUtc,
                                       const char* actorLabel,
                                       const char* actorName,
                                       const char* sourceIp,
                                       const char* body,
                                       const char* sourceDetails = nullptr);
std::string BuildDiscordWebhookJsonBody(const char* title,
                                        const char* body,
                                        const char* username,
                                        const char* avatarUrl);

} // namespace OberinServerNotificationInternal

extern "C" {
#endif

void notifysvc_Start(void);
void notifysvc_Stop(void);
void notifysvc_EmitPlayerLogin(const char* playerName, const char* sourceIp, int onlinePlayerCount);
void notifysvc_EmitPlayerLoginDetailed(const char* playerName, const char* sourceIp, const notifysvc_AuditSourceMetadata* sourceMetadata, int onlinePlayerCount);
void notifysvc_EmitPlayerSaveFailure(const char* playerName, const char* sourceIp, const char* failureReason);
void notifysvc_EmitPlayerSaveFailureDetailed(const char* playerName,
                                             const char* sourceIp,
                                             const notifysvc_AuditSourceMetadata* sourceMetadata,
                                             const char* failureReason);
void notifysvc_EmitPlayerLogout(const char* playerName, const char* sourceIp, int onlinePlayerCount);
void notifysvc_EmitPlayerLogoutDetailed(const char* playerName, const char* sourceIp, const notifysvc_AuditSourceMetadata* sourceMetadata, int onlinePlayerCount);
void notifysvc_EmitHelpRequest(const char* playerName, const char* sourceIp);
void notifysvc_EmitHelpRequestDetailed(const char* playerName, const char* sourceIp, const notifysvc_AuditSourceMetadata* sourceMetadata);
void notifysvc_EmitGameMasterCommandAudit(const char* gameMasterName,
                                          const char* commandName,
                                          const char* detailText,
                                          const char* sourceIp);
void notifysvc_EmitGameMasterCommandAuditDetailed(const char* gameMasterName,
                                                  const char* commandName,
                                                  const char* detailText,
                                                  const char* sourceIp,
                                                  const notifysvc_AuditSourceMetadata* sourceMetadata);
void notifysvc_EmitCharacterCreated(const char* characterName, const char* characterClass, const char* sourceIp);
void notifysvc_EmitCharacterCreatedDetailed(const char* characterName, const char* characterClass, const char* sourceIp, const notifysvc_AuditSourceMetadata* sourceMetadata);
void notifysvc_EmitServerStarted(void);
void notifysvc_EmitServerStopped(void);
void notifysvc_EmitCharacterCreatorEnabled(const char* actorName, const char* sourceIp);
void notifysvc_EmitCharacterCreatorEnabledDetailed(const char* actorName, const char* sourceIp, const notifysvc_AuditSourceMetadata* sourceMetadata);
void notifysvc_EmitCharacterCreatorDisabled(const char* actorName, const char* sourceIp);
void notifysvc_EmitCharacterCreatorDisabledDetailed(const char* actorName, const char* sourceIp, const notifysvc_AuditSourceMetadata* sourceMetadata);

#ifdef __cplusplus
}
#endif

#endif // OBERIN_SERVER_NOTIFICATION_SERVICE_H
