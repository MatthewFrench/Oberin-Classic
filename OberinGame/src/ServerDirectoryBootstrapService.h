// Native bootstrap directory consumer for stable `server:<id>` references.
// Fetches an optional server directory, caches last-known-good data, and
// resolves stable server IDs into native TCP host/port pairs.

#ifndef OBERIN_SERVER_DIRECTORY_BOOTSTRAP_SERVICE_H
#define OBERIN_SERVER_DIRECTORY_BOOTSTRAP_SERVICE_H

#include <stddef.h>

#include "Toolbox.h"

#ifdef __cplusplus
namespace OberinServerDirectoryBootstrapInternal
{
void ResetStateForTests();
}

extern "C" {
#endif

typedef struct sdbsvcSplashServerOption
{
    char label[kStringLength];
    char regionLabel[kStringLength];
    char serverId[kStringLength];
    char host[kStringLength];
    UInt16 tcpPort;
} sdbsvcSplashServerOption;

void sdbsvc_RefreshIfStaleForSplash(void);
int sdbsvc_GetVersion(void);
int sdbsvc_CopySplashServerOptions(sdbsvcSplashServerOption* destination, int capacity);
TBoolean sdbsvc_ResolveNativeServerId(const char* serverId,
                                      char* destination,
                                      size_t destinationSize,
                                      UInt16* resolvedTcpPort);

#ifdef __cplusplus
}
#endif

#endif
