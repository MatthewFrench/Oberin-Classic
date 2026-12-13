#include <catch2/catch_test_macros.hpp>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <system_error>
#include <string>

#ifdef end
#pragma push_macro("end")
#undef end
#define OBERIN_RESTORE_TEST_SERVER_NOTIFICATION_end 1
#endif

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wtautological-constant-out-of-range-compare"
#endif
#include <nlohmann/json.hpp>
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

#ifdef OBERIN_RESTORE_TEST_SERVER_NOTIFICATION_end
#pragma pop_macro("end")
#undef OBERIN_RESTORE_TEST_SERVER_NOTIFICATION_end
#endif

#include "ServerRuntimeConfig.h"
#include "ServerNotificationService.h"

namespace fs = std::filesystem;

namespace
{

class ScopedTempDir
{
public:
    explicit ScopedTempDir(const std::string& stem)
    {
        path_ = fs::temp_directory_path() /
                fs::path("oberin_server_notification_" + stem + "_" + std::to_string(std::rand()));
        fs::remove_all(path_);
        fs::create_directories(path_);
    }

    ~ScopedTempDir()
    {
        std::error_code ignored;
        fs::remove_all(path_, ignored);
    }

    const fs::path& path() const
    {
        return path_;
    }

private:
    fs::path path_;
};

class ScopedWorkingDirectory
{
public:
    explicit ScopedWorkingDirectory(const fs::path& nextPath)
        : originalPath_(fs::current_path())
    {
        fs::current_path(nextPath);
    }

    ~ScopedWorkingDirectory()
    {
        std::error_code ignored;
        fs::current_path(originalPath_, ignored);
    }

private:
    fs::path originalPath_;
};

nlohmann::json ParseJsonText(const std::string& text)
{
    return nlohmann::json::parse(text);
}

std::string ReadTextFile(const fs::path& path)
{
    std::ifstream stream(path);
    std::string text(
        (std::istreambuf_iterator<char>(stream)),
        std::istreambuf_iterator<char>());
    return text;
}

void WriteServerRuntimeConfigFile(
    const fs::path& rootPath,
    const nlohmann::json& notificationEvents,
    const nlohmann::json& notificationSecretValues,
    const nlohmann::json& notificationAuditPaths = nlohmann::json::object())
{
    const fs::path configDir = rootPath / "Oberin Config";
    fs::create_directories(configDir);
    std::ofstream(configDir / "Server Runtime Config.json") << nlohmann::json{
        {"schemaVersion", 1},
        {"server", {
            {"id", "test-server"},
            {"featureFlags", nlohmann::json::object()},
            {"runtimeConfig", nlohmann::json::object()},
            {"presentation", {
                {"loginMessageLines", nlohmann::json::array()},
            }},
            {"notifications", {
                {"events", notificationEvents},
                {"secretValues", notificationSecretValues},
                {"auditPaths", notificationAuditPaths},
            }},
        }},
    }.dump(2);
}

OberinServerNotificationInternal::NotificationConfig ReadNotificationConfigWithoutRuntimeFile()
{
    ScopedTempDir tempDir("notification_config_empty");
    ScopedWorkingDirectory scopedWorkingDirectory(tempDir.path());
    serverruntimeconfig_ResetForTests();
    return OberinServerNotificationInternal::ReadNotificationConfigFromRuntimeConfig();
}

OberinServerNotificationInternal::NotificationConfig ReadNotificationConfigWithRuntimeFile(
    const nlohmann::json& notificationEvents,
    const nlohmann::json& notificationSecretValues = nlohmann::json::object(),
    const nlohmann::json& notificationAuditPaths = nlohmann::json::object())
{
    ScopedTempDir tempDir("notification_config_file");
    WriteServerRuntimeConfigFile(
        tempDir.path(),
        notificationEvents,
        notificationSecretValues,
        notificationAuditPaths);
    ScopedWorkingDirectory scopedWorkingDirectory(tempDir.path());
    serverruntimeconfig_ResetForTests();
    return OberinServerNotificationInternal::ReadNotificationConfigFromRuntimeConfig();
}

} // namespace

TEST_CASE("Notification config stays disabled when no ntfy or JSONL target is configured", "[oberin][server][notifications]")
{
    const OberinServerNotificationInternal::NotificationConfig config =
        ReadNotificationConfigWithoutRuntimeFile();

    CHECK_FALSE(config.playerLoginDelivery.ntfyDeliveryEnabled);
    CHECK_FALSE(config.playerLoginDelivery.discordDeliveryEnabled);
    CHECK_FALSE(config.helpRequestDelivery.ntfyDeliveryEnabled);
    CHECK_FALSE(config.helpRequestDelivery.discordDeliveryEnabled);
    CHECK_FALSE(config.localLogEnabled);
    CHECK(config.playerLoginDelivery.ntfyTopicUrl.empty());
    CHECK(config.playerLoginDelivery.discordWebhookUrl.empty());
    CHECK(config.jsonlPath.empty());
    CHECK(config.gmAuditTextLogPath == OberinServerNotificationInternal::DefaultGameMasterAuditTextLogPath());
    CHECK(config.playerLoginAuditTextLogPath == OberinServerNotificationInternal::DefaultPlayerLoginAuditTextLogPath());
    CHECK(config.characterCreationAuditTextLogPath == OberinServerNotificationInternal::DefaultCharacterCreationAuditTextLogPath());
    CHECK(config.maxQueuedEvents == 128u);
}

TEST_CASE("Notification config enables default JSONL auditing when an ntfy topic is configured", "[oberin][server][notifications]")
{
    const OberinServerNotificationInternal::NotificationConfig config =
        ReadNotificationConfigWithRuntimeFile(
            ParseJsonText(R"JSON({
              "targets": {
                "default": {
                  "ntfy": {}
                }
              },
              "queueCapacity": 42
            })JSON"),
            ParseJsonText(R"JSON({
              "default": {
                "ntfy": {
                  "topicUrl": "https://ntfy.example.test/oberin"
                }
              }
            })JSON"));

    CHECK(config.playerLoginDelivery.ntfyDeliveryEnabled);
    CHECK(config.helpRequestDelivery.ntfyDeliveryEnabled);
    CHECK_FALSE(config.playerLoginDelivery.discordDeliveryEnabled);
    CHECK(config.localLogEnabled);
    CHECK(config.playerLoginDelivery.ntfyTopicUrl == "https://ntfy.example.test/oberin");
    CHECK(config.characterCreatedDelivery.ntfyTopicUrl == "https://ntfy.example.test/oberin");
    CHECK(config.jsonlPath == OberinServerNotificationInternal::DefaultNotificationJsonlPath());
    CHECK(config.maxQueuedEvents == 42u);
}

TEST_CASE("Notification config disables invalid ntfy webhook URLs while keeping JSONL enabled", "[oberin][server][notifications]")
{
    const OberinServerNotificationInternal::NotificationConfig config =
        ReadNotificationConfigWithRuntimeFile(
            ParseJsonText(R"JSON({
              "targets": {
                "default": {
                  "ntfy": {}
                }
              }
            })JSON"),
            ParseJsonText(R"JSON({
              "default": {
                "ntfy": {
                  "topicUrl": "ntfy.sh/oberin"
                }
              }
            })JSON"));

    CHECK_FALSE(config.playerLoginDelivery.ntfyDeliveryEnabled);
    CHECK(config.localLogEnabled);
    CHECK(config.jsonlPath == OberinServerNotificationInternal::DefaultNotificationJsonlPath());
}

TEST_CASE("Notification config enables default JSONL auditing when a Discord webhook is configured", "[oberin][server][notifications]")
{
    const OberinServerNotificationInternal::NotificationConfig config =
        ReadNotificationConfigWithRuntimeFile(
            ParseJsonText(R"JSON({
              "targets": {
                "default": {
                  "discord": {
                    "username": "Oberin Server"
                  }
                }
              }
            })JSON"),
            ParseJsonText(R"JSON({
              "default": {
                "discord": {
                  "webhookUrl": "https://discord.com/api/webhooks/123/example"
                }
              }
            })JSON"));

    CHECK_FALSE(config.playerLoginDelivery.ntfyDeliveryEnabled);
    CHECK(config.playerLoginDelivery.discordDeliveryEnabled);
    CHECK(config.serverStoppedDelivery.discordDeliveryEnabled);
    CHECK(config.localLogEnabled);
    CHECK(config.playerLoginDelivery.discordWebhookUrl == "https://discord.com/api/webhooks/123/example");
    CHECK(config.playerLoginDelivery.discordUsername == "Oberin Server");
    CHECK(config.jsonlPath == OberinServerNotificationInternal::DefaultNotificationJsonlPath());
}

TEST_CASE("Notification config disables invalid Discord webhook URLs while keeping JSONL enabled", "[oberin][server][notifications]")
{
    const OberinServerNotificationInternal::NotificationConfig config =
        ReadNotificationConfigWithRuntimeFile(
            ParseJsonText(R"JSON({
              "targets": {
                "default": {
                  "discord": {}
                }
              }
            })JSON"),
            ParseJsonText(R"JSON({
              "default": {
                "discord": {
                  "webhookUrl": "discord.com/api/webhooks/123/example"
                }
              }
            })JSON"));

    CHECK_FALSE(config.playerLoginDelivery.discordDeliveryEnabled);
    CHECK(config.localLogEnabled);
    CHECK(config.jsonlPath == OberinServerNotificationInternal::DefaultNotificationJsonlPath());
}

TEST_CASE("Notification config parses lifecycle suppression flag", "[oberin][server][notifications]")
{
    const OberinServerNotificationInternal::NotificationConfig config =
        ReadNotificationConfigWithRuntimeFile(ParseJsonText(R"JSON({
          "suppressLifecycleEvents": true
        })JSON"));

    CHECK(config.suppressLifecycleEvents);
}

TEST_CASE("Structured notification config routes event types to distinct targets", "[oberin][server][notifications]")
{
    const OberinServerNotificationInternal::NotificationConfig config =
        ReadNotificationConfigWithRuntimeFile(
        ParseJsonText(R"JSON({
          "targets": {
            "default": {
              "ntfy": {
                "topicUrl": "https://ntfy.example.test/default"
              }
            },
            "helpRequests": {
              "discord": {
                "webhookUrl": "https://discord.com/api/webhooks/456/help",
                "username": "Oberin Help"
              }
            },
            "gmAudit": {
              "discord": {
                "webhookUrl": "https://discord.com/api/webhooks/999/gm-audit",
                "username": "Oberin GM Audit"
              }
            },
            "characterCreation": {
              "ntfy": {
                "topicUrl": "https://ntfy.example.test/characters"
              },
              "discord": {
                "webhookUrl": "https://discord.com/api/webhooks/789/characters",
                "username": "Character Creator"
              }
            }
          },
          "routes": {
            "helpRequest": "helpRequests",
            "gmCommandAudit": "gmAudit",
            "characterCreated": "characterCreation",
            "characterCreatorEnabled": "characterCreation",
            "characterCreatorDisabled": "characterCreation"
          },
          "queueCapacity": 256
        })JSON"));

    CHECK(config.playerLoginDelivery.ntfyDeliveryEnabled);
    CHECK(config.playerLoginDelivery.ntfyTopicUrl == "https://ntfy.example.test/default");
    CHECK_FALSE(config.playerLoginDelivery.discordDeliveryEnabled);

    CHECK_FALSE(config.helpRequestDelivery.ntfyDeliveryEnabled);
    CHECK(config.helpRequestDelivery.discordDeliveryEnabled);
    CHECK(config.helpRequestDelivery.discordWebhookUrl == "https://discord.com/api/webhooks/456/help");
    CHECK(config.helpRequestDelivery.discordUsername == "Oberin Help");
    CHECK_FALSE(config.gmCommandAuditDelivery.ntfyDeliveryEnabled);
    CHECK(config.gmCommandAuditDelivery.discordDeliveryEnabled);
    CHECK(config.gmCommandAuditDelivery.discordWebhookUrl == "https://discord.com/api/webhooks/999/gm-audit");
    CHECK(config.gmCommandAuditDelivery.discordUsername == "Oberin GM Audit");

    CHECK(config.characterCreatedDelivery.ntfyDeliveryEnabled);
    CHECK(config.characterCreatedDelivery.ntfyTopicUrl == "https://ntfy.example.test/characters");
    CHECK(config.characterCreatedDelivery.discordDeliveryEnabled);
    CHECK(config.characterCreatedDelivery.discordWebhookUrl == "https://discord.com/api/webhooks/789/characters");
    CHECK(config.characterCreatorEnabledDelivery.discordUsername == "Character Creator");
    CHECK(config.jsonlPath == OberinServerNotificationInternal::DefaultNotificationJsonlPath());
    CHECK(config.maxQueuedEvents == 256u);
}

TEST_CASE("File-backed notification queue capacity is read from runtime config", "[oberin][server][notifications]")
{
    const OberinServerNotificationInternal::NotificationConfig config =
        ReadNotificationConfigWithRuntimeFile(
        ParseJsonText(R"JSON({
          "queueCapacity": 256
        })JSON"));

    CHECK(config.maxQueuedEvents == 256u);
}

TEST_CASE("Secret notification values overlay merges into structured target routes", "[oberin][server][notifications]")
{
    const OberinServerNotificationInternal::NotificationConfig config =
        ReadNotificationConfigWithRuntimeFile(
        ParseJsonText(R"JSON({
          "targets": {
            "default": {
              "ntfy": {}
            },
            "helpRequests": {
              "discord": {
                "username": "Oberin Help"
              }
            }
          },
          "routes": {
            "helpRequest": "helpRequests"
          }
        })JSON"),
        ParseJsonText(R"JSON({
          "default": {
            "ntfy": {
              "topicUrl": "https://ntfy.example.test/default",
              "authToken": "secret-token"
            }
          },
          "helpRequests": {
            "discord": {
              "webhookUrl": "https://discord.com/api/webhooks/654/help"
            }
          }
        })JSON"));

    CHECK(config.playerLoginDelivery.ntfyDeliveryEnabled);
    CHECK(config.playerLoginDelivery.ntfyTopicUrl == "https://ntfy.example.test/default");
    CHECK(config.playerLoginDelivery.ntfyAuthToken == "secret-token");
    CHECK(config.helpRequestDelivery.discordDeliveryEnabled);
    CHECK(config.helpRequestDelivery.discordWebhookUrl == "https://discord.com/api/webhooks/654/help");
    CHECK(config.helpRequestDelivery.discordUsername == "Oberin Help");
}

TEST_CASE("Notification queue capacity parsing clamps invalid and oversized values", "[oberin][server][notifications]")
{
    CHECK(OberinServerNotificationInternal::ParseNotificationQueueCapacity(nullptr) == 128u);
    CHECK(OberinServerNotificationInternal::ParseNotificationQueueCapacity("") == 128u);
    CHECK(OberinServerNotificationInternal::ParseNotificationQueueCapacity("abc") == 128u);
    CHECK(OberinServerNotificationInternal::ParseNotificationQueueCapacity("0") == 128u);
    CHECK(OberinServerNotificationInternal::ParseNotificationQueueCapacity("9") == 9u);
    CHECK(OberinServerNotificationInternal::ParseNotificationQueueCapacity("5000") == 1024u);
}

TEST_CASE("Webhook URL validation accepts http and https only", "[oberin][server][notifications]")
{
    CHECK(OberinServerNotificationInternal::IsSupportedRemoteWebhookUrl("https://ntfy.sh/topic"));
    CHECK(OberinServerNotificationInternal::IsSupportedRemoteWebhookUrl("http://127.0.0.1:8080/hook"));
    CHECK_FALSE(OberinServerNotificationInternal::IsSupportedRemoteWebhookUrl("ntfy.sh/topic"));
    CHECK_FALSE(OberinServerNotificationInternal::IsSupportedRemoteWebhookUrl("ftp://example.test/hook"));
    CHECK_FALSE(OberinServerNotificationInternal::IsSupportedRemoteWebhookUrl(""));
    CHECK_FALSE(OberinServerNotificationInternal::IsSupportedRemoteWebhookUrl(nullptr));
}

TEST_CASE("Notification JSONL escaping preserves structured fields", "[oberin][server][notifications]")
{
    const std::string jsonLine = OberinServerNotificationInternal::BuildNotificationJsonLine(
        "2026-03-18T22:00:00Z",
        "help_request",
        "Alice \"The Helper\"",
        "203.0.113.55",
        "Oberin help request",
        "Player requested help:\nAlice",
        "sourceKind=\"cloudfront-viewer-ip\" peerIp=\"10.0.0.5\"");

    const nlohmann::json payload = ParseJsonText(jsonLine);
    CHECK(payload.at("occurredAt").get<std::string>() == "2026-03-18T22:00:00Z");
    CHECK(payload.at("eventType").get<std::string>() == "help_request");
    CHECK(payload.at("actorName").get<std::string>() == "Alice \"The Helper\"");
    CHECK(payload.at("sourceIp").get<std::string>() == "203.0.113.55");
    CHECK(payload.at("sourceDetails").get<std::string>() == "sourceKind=\"cloudfront-viewer-ip\" peerIp=\"10.0.0.5\"");
    CHECK(payload.at("source").at("ip").get<std::string>() == "203.0.113.55");
    CHECK(payload.at("source").at("kind").get<std::string>() == "cloudfront-viewer-ip");
    CHECK(payload.at("source").at("peerIp").get<std::string>() == "10.0.0.5");
    CHECK(payload.at("body").get<std::string>() == "Player requested help:\nAlice");
}

TEST_CASE("Notification JSON builders replace invalid UTF-8 with valid JSON output", "[oberin][server][notifications]")
{
    std::string actorName("Alice");
    actorName.push_back(static_cast<char>(0xFF));

    const std::string jsonLine = OberinServerNotificationInternal::BuildNotificationJsonLine(
        "2026-03-18T22:00:00Z",
        "help_request",
        actorName.c_str(),
        "203.0.113.55",
        "Oberin help request",
        "Player requested help");

    const nlohmann::json payload = ParseJsonText(jsonLine);
    CHECK(payload.at("actorName").get<std::string>().find("Alice") != std::string::npos);
}

TEST_CASE("GM audit text log line includes timestamp and actor details", "[oberin][server][notifications]")
{
    const std::string logLine = OberinServerNotificationInternal::BuildGameMasterAuditTextLogLine(
        "2026-03-26T18:45:00Z",
        "Alice GM",
        "203.0.113.55",
        "GM command /summon: Alice GM [Bob]",
        "sourceKind=\"x-forwarded-for\" peerIp=\"10.0.0.5\"");

    CHECK(logLine.find("[2026-03-26T18:45:00Z]") != std::string::npos);
    CHECK(logLine.find("gm=Alice GM") != std::string::npos);
    CHECK(logLine.find("sourceIp=203.0.113.55") != std::string::npos);
    CHECK(logLine.find("GM command /summon: Alice GM [Bob]") != std::string::npos);
    CHECK(logLine.find("sourceDetails=sourceKind=\"x-forwarded-for\" peerIp=\"10.0.0.5\"") != std::string::npos);
}

TEST_CASE("Actor audit text log line uses readable actor labels", "[oberin][server][notifications]")
{
    const std::string playerLogLine = OberinServerNotificationInternal::BuildActorAuditTextLogLine(
        "2026-03-27T01:35:28Z",
        "player",
        "Ike",
        "127.0.0.1",
        "Player logged in: Ike (online: 1)",
        "");
    const std::string characterLogLine = OberinServerNotificationInternal::BuildActorAuditTextLogLine(
        "2026-03-27T01:35:28Z",
        "character",
        "Ike",
        "127.0.0.1",
        "Character created: Ike (Wizard)",
        "");

    CHECK(playerLogLine.find("player=Ike") != std::string::npos);
    CHECK(playerLogLine.find("gm=") == std::string::npos);
    CHECK(characterLogLine.find("character=Ike") != std::string::npos);
    CHECK(characterLogLine.find("gm=") == std::string::npos);
}

TEST_CASE("Notification service writes GM and character audit files with stable actor labels", "[oberin][server][notifications]")
{
    ScopedTempDir tempDir("notification_audit_actor_labels");
    const fs::path gmAuditPath = tempDir.path() / "gm_audit.log";
    const fs::path characterAuditPath = tempDir.path() / "character_creation.log";

    WriteServerRuntimeConfigFile(
        tempDir.path(),
        ParseJsonText(R"JSON({})JSON"),
        ParseJsonText(R"JSON({})JSON"),
        nlohmann::json{
            {"gameMasterTextLogPath", gmAuditPath.string()},
            {"characterCreationTextLogPath", characterAuditPath.string()},
        });

    ScopedWorkingDirectory scopedWorkingDirectory(tempDir.path());
    serverruntimeconfig_ResetForTests();
    notifysvc_Stop();
    notifysvc_Start();
    notifysvc_EmitGameMasterCommandAudit("Alice GM", "/summon", "Bob", "203.0.113.55");
    notifysvc_EmitCharacterCreated("Bob", "Wizard", "198.51.100.10");
    notifysvc_Stop();
    serverruntimeconfig_ResetForTests();

    const std::string gmAuditText = ReadTextFile(gmAuditPath);
    const std::string characterAuditText = ReadTextFile(characterAuditPath);

    CHECK(gmAuditText.find("gm=Alice GM") != std::string::npos);
    CHECK(gmAuditText.find("player=Alice GM") == std::string::npos);
    CHECK(gmAuditText.find("GM command /summon: Alice GM [Bob]") != std::string::npos);

    CHECK(characterAuditText.find("character=Bob") != std::string::npos);
    CHECK(characterAuditText.find("gm=Bob") == std::string::npos);
    CHECK(characterAuditText.find("Character created: Bob (Wizard)") != std::string::npos);
}

TEST_CASE("Discord webhook payload suppresses mentions and escapes user content", "[oberin][server][notifications]")
{
    const std::string jsonBody = OberinServerNotificationInternal::BuildDiscordWebhookJsonBody(
        "Oberin help request",
        "Player requested help: @everyone\nAlice \"The Helper\"",
        "Oberin Server",
        "https://example.test/avatar.png");

    const nlohmann::json payload = ParseJsonText(jsonBody);
    CHECK(payload.at("allowed_mentions").at("parse").is_array());
    CHECK(payload.at("allowed_mentions").at("parse").empty());
    CHECK(payload.at("username").get<std::string>() == "Oberin Server");
    CHECK(payload.at("avatar_url").get<std::string>() == "https://example.test/avatar.png");
    CHECK(payload.at("content").get<std::string>() == "**Oberin help request**\nPlayer requested help: @everyone\nAlice \"The Helper\"");
}
