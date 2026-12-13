// Splash server selector control.
//
// This module owns the dropdown-plus-custom-host control state used by the
// classic splash screen. The host splash code provides option population and
// runtime selection resolution, while the control owns the UI-facing state:
// option list, open/hover selection, custom-host text, pending selected-server
// id, resolved connection target, and control-local drawing/layout behavior.

#ifndef OBERIN_SPLASH_SERVER_SELECTOR_H
#define OBERIN_SPLASH_SERVER_SELECTOR_H

#include "SelectedServerState.h"
#include "ServerDirectoryBootstrapService.h"
#include "Toolbox.h"

#ifdef __cplusplus
extern "C" {
#endif

enum
{
    kSplashPublishedServerCapacity = 7,
    kSplashServerSelectorOptionCapacity = kSplashPublishedServerCapacity + 2,
    kSplashServerSelectorHintBottom = 347
};

typedef struct SplashServerSelectorOption
{
    char label[kStringLength];
    char regionLabel[kStringLength];
    char serverId[kStringLength];
    char host[kStringLength];
    UInt16 tcpPort;
    TBoolean isOther;
} SplashServerSelectorOption;

typedef struct SplashServerSelectorControl
{
    SplashServerSelectorOption options[kSplashServerSelectorOptionCapacity];
    int optionCount;
    int selectedOptionIndex;
    int hoveredOptionIndex;
    TBoolean dropdownOpen;
    TBoolean optionsInitialized;
    char customServerHost[kStringLength];
    char currentSelectedServerId[kStringLength];
    UInt16 selectedServerTcpPort;
    char *resolvedConnectionValue;
    size_t resolvedConnectionValueSize;
    int controlOffsetX;
    int controlOffsetY;
} SplashServerSelectorControl;

typedef TBoolean (*SplashServerSelectorResolveNamedSelectionFn)(
    const char *selectedServerId,
    char *destination,
    size_t destinationSize,
    UInt16 *resolvedTcpPort,
    void *context);

void splashServerSelector_Init(
    SplashServerSelectorControl *control,
    char *resolvedConnectionValue,
    size_t resolvedConnectionValueSize,
    int controlOffsetX,
    int controlOffsetY);

void splashServerSelector_ResetVisualState(SplashServerSelectorControl *control);
void splashServerSelector_SetLoginOptions(
    SplashServerSelectorControl *control,
    const sdbsvcSplashServerOption *published,
    int count);
void splashServerSelector_ClearOptions(SplashServerSelectorControl *control);
void splashServerSelector_AddOption(
    SplashServerSelectorControl *control,
    const char *label,
    const char *regionLabel,
    const char *serverId,
    const char *host,
    UInt16 tcpPort,
    TBoolean isOther);
void splashServerSelector_SetOptionsInitialized(
    SplashServerSelectorControl *control,
    TBoolean optionsInitialized);
TBoolean splashServerSelector_AreOptionsInitialized(
    const SplashServerSelectorControl *control);

TBoolean splashServerSelector_IsUsingCustomHost(
    const SplashServerSelectorControl *control);
TBoolean splashServerSelector_HasPendingSelectedServerResolution(
    const SplashServerSelectorControl *control);

int splashServerSelector_GetOptionCount(
    const SplashServerSelectorControl *control);
int splashServerSelector_GetSelectedOptionIndex(
    const SplashServerSelectorControl *control);
int splashServerSelector_GetHoveredOptionIndex(
    const SplashServerSelectorControl *control);
TBoolean splashServerSelector_IsDropdownOpen(
    const SplashServerSelectorControl *control);
const SplashServerSelectorOption *splashServerSelector_GetOptionAt(
    const SplashServerSelectorControl *control,
    int optionIndex);
UInt16 splashServerSelector_GetSelectedServerTcpPort(
    const SplashServerSelectorControl *control);
const char *splashServerSelector_GetCurrentSelectedServerId(
    const SplashServerSelectorControl *control);
const char *splashServerSelector_GetCustomServerHost(
    const SplashServerSelectorControl *control);
const char *splashServerSelector_GetResolvedConnectionValue(
    const SplashServerSelectorControl *control);

void splashServerSelector_SetDropdownOpen(
    SplashServerSelectorControl *control,
    TBoolean dropdownOpen);
void splashServerSelector_SetHoveredOptionIndex(
    SplashServerSelectorControl *control,
    int hoveredOptionIndex);
void splashServerSelector_SetResolvedConnectionValue(
    SplashServerSelectorControl *control,
    const char *resolvedConnectionValue);
void splashServerSelector_SetCustomServerHost(
    SplashServerSelectorControl *control,
    const char *customServerHost);
void splashServerSelector_SetCurrentSelectedServerId(
    SplashServerSelectorControl *control,
    const char *selectedServerId);
void splashServerSelector_ClearResolvedSelection(
    SplashServerSelectorControl *control);

void splashServerSelector_GetDropdownRect(
    const SplashServerSelectorControl *control,
    TRect *dropdownRect);
void splashServerSelector_GetHostRect(
    const SplashServerSelectorControl *control,
    TRect *hostRect);
void splashServerSelector_GetDropdownMenuRect(
    const SplashServerSelectorControl *control,
    TRect *menuRect);
void splashServerSelector_GetDropdownItemRect(
    const SplashServerSelectorControl *control,
    int optionIndex,
    TRect *itemRect);

void splashServerSelector_SelectOptionIndex(
    SplashServerSelectorControl *control,
    int optionIndex);
void splashServerSelector_ApplySelectedOptionToConnectionValue(
    SplashServerSelectorControl *control);
void splashServerSelector_SyncSelectionFromCurrentValue(
    SplashServerSelectorControl *control);
void splashServerSelector_RefreshDisplayStateFromRuntime(
    SplashServerSelectorControl *control,
    const SelectedServerState *selectedServerState,
    SplashServerSelectorResolveNamedSelectionFn resolveNamedSelection,
    void *resolveContext);
void splashServerSelector_CopySemanticSelection(
    const SplashServerSelectorControl *control,
    SelectedServerState *outState);

TBoolean splashServerSelector_BackspaceCustomHost(
    SplashServerSelectorControl *control);
TBoolean splashServerSelector_AppendCustomHostCharacter(
    SplashServerSelectorControl *control,
    char nextCharacter);
TBoolean splashServerSelector_SelectCustomHostAndSeedText(
    SplashServerSelectorControl *control,
    char nextCharacter);

void splashServerSelector_Draw(
    const SplashServerSelectorControl *control,
    TBitmap sourceBitmap,
    TBitmap destinationBitmap,
    TBoolean onScreen,
    TBoolean dropdownFocused,
    TBoolean hostFocused);
void splashServerSelector_CopyDisplayedSelectionForTelemetry(
    const SplashServerSelectorControl *control,
    char *labelDestination,
    size_t labelDestinationSize,
    char *selectedServerIdDestination,
    size_t selectedServerIdDestinationSize);

#ifdef __cplusplus
}
#endif

#endif
