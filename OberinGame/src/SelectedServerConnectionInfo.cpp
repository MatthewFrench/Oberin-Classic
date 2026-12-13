/*
 * Central OpenPlay-facing connection resolution for the runtime-owned selected
 * server state.
 *
 * This module translates one authoritative selected-server payload into the
 * exact address/port information consumed by OpenPlay and the splash UI. Keep
 * native TCP defaults and server-directory lookups here so callers do not
 * rebuild connection settings independently.
 */

#include "SelectedServerConnectionInfo.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "SelectedServerState.h"
#include "ServerDirectoryBootstrapService.h"


#ifdef __cplusplus
#define OBCONN_EXTERN_C extern "C"
#else
#define OBCONN_EXTERN_C
#endif

namespace
{

static void obconn_CopyBoundedString(char *destination, size_t destinationSize, const char *source)
{
    if (destination == NULL || destinationSize == 0)
    {
        return;
    }

    snprintf(destination, destinationSize, "%s", source != NULL ? source : "");
}


static TBoolean obconn_StartsWithIgnoreCase(const char *text, const char *prefix)
{
    size_t index = 0;

    if (text == NULL || prefix == NULL)
    {
        return false;
    }

    while (prefix[index] != '\0')
    {
        if (text[index] == '\0'
            || tolower((unsigned char)text[index]) != tolower((unsigned char)prefix[index]))
        {
            return false;
        }
        index++;
    }

    return true;
}


static UInt16 obconn_ReadPositiveUInt16EnvironmentValue(const char *key, UInt16 defaultValue)
{
    char *endPointer = NULL;
    const char *rawValue = getenv(key);
    unsigned long parsedValue;

    if (rawValue == NULL || rawValue[0] == '\0')
    {
        return defaultValue;
    }

    parsedValue = strtoul(rawValue, &endPointer, 10);
    if (endPointer == rawValue || *endPointer != '\0' || parsedValue > 65535UL)
    {
        return defaultValue;
    }

    return (UInt16)parsedValue;
}


static TBoolean obconn_ParsePositiveUInt16Text(const char *rawText, UInt16 *outValue)
{
    char *endPointer = NULL;
    unsigned long parsedValue;

    if (rawText == NULL || rawText[0] == '\0' || outValue == NULL)
    {
        return false;
    }

    parsedValue = strtoul(rawText, &endPointer, 10);
    if (endPointer == rawText || *endPointer != '\0' || parsedValue > 65535UL)
    {
        return false;
    }

    *outValue = (UInt16)parsedValue;
    return true;
}

static TBoolean obconn_ParseExplicitPortFromAddress(const char *rawAddress, UInt16 *outPort)
{
    char trimmedAddress[256];
    char *addressCursor = trimmedAddress;
    char *pathStart = NULL;

    if (rawAddress == NULL || rawAddress[0] == '\0' || outPort == NULL)
    {
        return false;
    }

    obconn_CopyBoundedString(trimmedAddress, sizeof(trimmedAddress), rawAddress);

    if (obconn_StartsWithIgnoreCase(addressCursor, "http://"))
    {
        addressCursor += 7;
    }
    else if (obconn_StartsWithIgnoreCase(addressCursor, "https://"))
    {
        addressCursor += 8;
    }

    pathStart = strpbrk(addressCursor, "/?#");
    if (pathStart != NULL)
    {
        *pathStart = '\0';
    }

    if (addressCursor[0] == '[')
    {
        char *closingBracket = strchr(addressCursor, ']');
        if (closingBracket != NULL && closingBracket[1] == ':' && closingBracket[2] != '\0')
        {
            return obconn_ParsePositiveUInt16Text(closingBracket + 2, outPort);
        }
        return false;
    }

    {
        char *firstColon = strchr(addressCursor, ':');
        char *lastColon = strrchr(addressCursor, ':');
        if (firstColon != NULL && firstColon == lastColon && firstColon[1] != '\0')
        {
            return obconn_ParsePositiveUInt16Text(firstColon + 1, outPort);
        }
    }

    return false;
}


static void obconn_FillNativeHostConnectionInfo(const char *host,
                                                SelectedServerConnectionInfo *outConnectionInfo)
{
    UInt16 explicitPort = 0;

    if (outConnectionInfo == NULL)
    {
        return;
    }

    obconn_CopyBoundedString(outConnectionInfo->openPlayAddress,
                             sizeof(outConnectionInfo->openPlayAddress),
                             host);
    obconn_CopyBoundedString(outConnectionInfo->resolvedTcpHost,
                             sizeof(outConnectionInfo->resolvedTcpHost),
                             host);
    if (obconn_ParseExplicitPortFromAddress(host, &explicitPort))
    {
        outConnectionInfo->openPlayPort = explicitPort;
        outConnectionInfo->resolvedTcpPort = explicitPort;
        return;
    }

    outConnectionInfo->openPlayPort = OBERIN_DEFAULT_SERVER_TCP_PORT;
    outConnectionInfo->resolvedTcpPort = OBERIN_DEFAULT_SERVER_TCP_PORT;
}

} // namespace

OBCONN_EXTERN_C void obconn_ClearSelectedServerConnectionInfo(SelectedServerConnectionInfo *connectionInfo)
{
    if (connectionInfo == NULL)
    {
        return;
    }

    memset(connectionInfo, 0, sizeof(*connectionInfo));
}

OBCONN_EXTERN_C void obconn_ReadServerTransportConfig(OberinServerTransportConfig *outConfig)
{
    if (outConfig == NULL)
    {
        return;
    }

    memset(outConfig, 0, sizeof(*outConfig));
    outConfig->tcpPort = obconn_ReadPositiveUInt16EnvironmentValue("OBERIN_SERVER_TCP_PORT", OBERIN_DEFAULT_SERVER_TCP_PORT);

}

OBCONN_EXTERN_C TBoolean obconn_ResolveSelectedServerConnectionInfoForId(const char *selectedServerId,
                                                                         SelectedServerConnectionInfo *outConnectionInfo)
{
    if (selectedServerId == NULL || selectedServerId[0] == '\0' || outConnectionInfo == NULL)
    {
        return false;
    }

    obconn_ClearSelectedServerConnectionInfo(outConnectionInfo);
    obconn_CopyBoundedString(outConnectionInfo->selectedServerId,
                             sizeof(outConnectionInfo->selectedServerId),
                             selectedServerId);

    {
        if (!sdbsvc_ResolveNativeServerId(selectedServerId,
                                          outConnectionInfo->resolvedTcpHost,
                                          sizeof(outConnectionInfo->resolvedTcpHost),
                                          &outConnectionInfo->resolvedTcpPort))
        {
            return false;
        }

        outConnectionInfo->openPlayPort = outConnectionInfo->resolvedTcpPort;
        obconn_CopyBoundedString(outConnectionInfo->openPlayAddress,
                                 sizeof(outConnectionInfo->openPlayAddress),
                                 outConnectionInfo->resolvedTcpHost);
        return outConnectionInfo->openPlayAddress[0] != '\0';
    }
}

OBCONN_EXTERN_C TBoolean obconn_ResolveCurrentSelectedServerConnectionInfo(SelectedServerConnectionInfo *outConnectionInfo)
{
    SelectedServerState selectedServerState = { 0, "", "" };

    if (outConnectionInfo == NULL)
    {
        return false;
    }

    obconn_ClearSelectedServerConnectionInfo(outConnectionInfo);
    ss_GetSelectedServerState(&selectedServerState);

    if (selectedServerState.selectedServerId[0] != '\0')
    {
        return obconn_ResolveSelectedServerConnectionInfoForId(selectedServerState.selectedServerId, outConnectionInfo);
    }

    // An untouched preference and an explicit Local Server selection both
    // have no directory ID or custom address. Other can be an empty draft.
    const char *host = selectedServerState.isCustom || selectedServerState.customConnectionText[0]
        ? selectedServerState.customConnectionText : OBERIN_LOCAL_SERVER_HOST;
    obconn_FillNativeHostConnectionInfo(host, outConnectionInfo);
    return outConnectionInfo->openPlayAddress[0] != '\0';
}

#undef OBCONN_EXTERN_C
