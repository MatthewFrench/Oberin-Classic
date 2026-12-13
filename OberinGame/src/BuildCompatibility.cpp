#include "BuildCompatibility.h"
#include "OberinBuildProvenance.h"

#include <cstdio>
#include <cstring>

namespace
{
const char* NormalizeToken(const char* token)
{
    return token != nullptr ? token : "";
}

const char* NormalizeRole(const char* role)
{
    return role != nullptr ? role : "peer";
}
} // namespace

const char* bc_GetNetworkCompatibilityToken(void)
{
    return kNetworkCompatibilityToken;
}

const char* bc_GetBuildProvenance(void)
{
    return kBuildProvenance;
}

void bc_CopyNetworkCompatibilityToken(char* destinationToken, size_t destinationTokenSize)
{
    if (destinationToken == nullptr || destinationTokenSize == 0)
    {
        return;
    }

    std::snprintf(destinationToken, destinationTokenSize, "%s", bc_GetNetworkCompatibilityToken());
}

void bc_CopyBuildProvenance(char* destinationText, size_t destinationTextSize)
{
    if (destinationText == nullptr || destinationTextSize == 0)
    {
        return;
    }

    std::snprintf(destinationText, destinationTextSize, "%s", bc_GetBuildProvenance());
}

int bc_IsNetworkCompatibilityMatch(const char* peerToken)
{
    return std::strcmp(NormalizeToken(peerToken), bc_GetNetworkCompatibilityToken()) == 0 ? 1 : 0;
}

void bc_FormatNetworkCompatibilityMismatch(
    char* destinationMessage,
    size_t destinationMessageSize,
    const char* localRole,
    const char* remoteRole,
    const char* remoteToken,
    unsigned int playerID)
{
    if (destinationMessage == nullptr || destinationMessageSize == 0)
    {
        return;
    }

    if (playerID > 0)
    {
        std::snprintf(
            destinationMessage,
            destinationMessageSize,
            "Network compatibility mismatch: %s=%s %s=%s player=%u local_build=%s",
            NormalizeRole(localRole),
            bc_GetNetworkCompatibilityToken(),
            NormalizeRole(remoteRole),
            NormalizeToken(remoteToken),
            playerID,
            bc_GetBuildProvenance());
        return;
    }

    std::snprintf(
        destinationMessage,
        destinationMessageSize,
        "Network compatibility mismatch: %s=%s %s=%s local_build=%s",
        NormalizeRole(localRole),
        bc_GetNetworkCompatibilityToken(),
        NormalizeRole(remoteRole),
        NormalizeToken(remoteToken),
        bc_GetBuildProvenance());
}
