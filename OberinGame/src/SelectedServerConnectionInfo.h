// Central selected-server connection resolution for native clients.
// Shared by splash display, native joins, and server TCP listener setup.

#ifndef OBERIN_SELECTED_SERVER_CONNECTION_INFO_H
#define OBERIN_SELECTED_SERVER_CONNECTION_INFO_H

#include "Toolbox.h"

#ifdef __cplusplus
extern "C" {
#endif

#define OBERIN_DEFAULT_SERVER_TCP_PORT 44777
#define OBERIN_LOCAL_SERVER_HOST "127.0.0.1"

typedef struct SelectedServerConnectionInfo
{
    char selectedServerId[kStringLength];
    char openPlayAddress[256];
    UInt16 openPlayPort;
    char resolvedTcpHost[kStringLength];
    UInt16 resolvedTcpPort;
} SelectedServerConnectionInfo;

typedef struct OberinServerTransportConfig
{
    UInt16 tcpPort;
} OberinServerTransportConfig;

void obconn_ClearSelectedServerConnectionInfo(SelectedServerConnectionInfo *connectionInfo);
TBoolean obconn_ResolveSelectedServerConnectionInfoForId(const char *selectedServerId,
                                                         SelectedServerConnectionInfo *outConnectionInfo);
TBoolean obconn_ResolveCurrentSelectedServerConnectionInfo(SelectedServerConnectionInfo *outConnectionInfo);

void obconn_ReadServerTransportConfig(OberinServerTransportConfig *outConfig);

#ifdef __cplusplus
}
#endif

#endif
