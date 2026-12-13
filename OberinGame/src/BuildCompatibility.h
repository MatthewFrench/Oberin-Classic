#ifndef OBERIN_BUILD_COMPATIBILITY_H
#define OBERIN_BUILD_COMPATIBILITY_H

#include <stddef.h>

#include "OberinVersion.h"

#ifdef __cplusplus
extern "C" {
#endif

const char* bc_GetNetworkCompatibilityToken(void);
void bc_CopyNetworkCompatibilityToken(char* destinationToken, size_t destinationTokenSize);
const char* bc_GetBuildProvenance(void);
void bc_CopyBuildProvenance(char* destinationText, size_t destinationTextSize);
int bc_IsNetworkCompatibilityMatch(const char* peerToken);
void bc_FormatNetworkCompatibilityMismatch(
    char* destinationMessage,
    size_t destinationMessageSize,
    const char* localRole,
    const char* remoteRole,
    const char* remoteToken,
    unsigned int playerID);

#ifdef __cplusplus
}
#endif

#endif
