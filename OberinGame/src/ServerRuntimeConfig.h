// Server-owned runtime configuration manager.
//
// This centralizes file-based server configuration loading so feature services
// do not each invent their own runtime config lookup/parsing rules. The
// current primary consumers are notification routing and the startup login
// message, but the schema intentionally leaves room for future server-owned
// runtime config to move here as well.

#ifndef OBERIN_SERVER_RUNTIME_CONFIG_H
#define OBERIN_SERVER_RUNTIME_CONFIG_H

#ifdef __cplusplus
#include <string>

namespace OberinServerRuntimeConfig
{

// Loads the runtime config snapshot on first use. Missing config is not an
// error; callers simply observe empty values.
void Start();
void Stop();
void ResetForTests();

std::string ReadServerIdText();
std::string ReadServerFeatureFlagsJsonText();
std::string ReadServerRuntimeConfigJsonText();
std::string ReadNotificationEventConfigJsonText();
std::string ReadNotificationSecretValuesJsonText();
std::string ReadNotificationJsonlPathText();
std::string ReadGameMasterAuditTextLogPathText();
std::string ReadPlayerLoginAuditTextLogPathText();
std::string ReadCharacterCreationAuditTextLogPathText();
const char* GetConfiguredLoginMessageText();

} // namespace OberinServerRuntimeConfig

extern "C" {
#endif

void serverruntimeconfig_Start(void);
void serverruntimeconfig_Stop(void);
void serverruntimeconfig_ResetForTests(void);
const char* serverruntimeconfig_GetConfiguredLoginMessageText(void);

#ifdef __cplusplus
}
#endif

#endif // OBERIN_SERVER_RUNTIME_CONFIG_H
