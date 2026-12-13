#include "SplashServerSelector.h"
#include "SelectedServerConnectionInfo.h"

#include <stdio.h>
#include <string.h>

static void splashServerSelector_CopyBoundedString(
    char *destination,
    size_t destinationSize,
    const char *source)
{
    if (destination == NULL || destinationSize == 0)
    {
        return;
    }

    snprintf(destination, destinationSize, "%s", source ? source : "");
}

static void splashServerSelector_SetRect(
    TRect *rect,
    int left,
    int top,
    int right,
    int bottom)
{
    if (rect == NULL)
    {
        return;
    }

    rect->left = left;
    rect->top = top;
    rect->right = right;
    rect->bottom = bottom;
}

static TBoolean splashServerSelector_HasValidOptionIndex(
    const SplashServerSelectorControl *control,
    int optionIndex)
{
    return control != NULL
        && optionIndex >= 0
        && optionIndex < control->optionCount;
}

static int splashServerSelector_FindFirstNonCustomServerOptionIndex(
    const SplashServerSelectorControl *control)
{
    int optionIndex;

    if (control == NULL)
    {
        return -1;
    }

    for (optionIndex = 0; optionIndex < control->optionCount; optionIndex++)
    {
        if (!control->options[optionIndex].isOther)
        {
            return optionIndex;
        }
    }

    return -1;
}

static int splashServerSelector_FindCustomServerOptionIndex(
    const SplashServerSelectorControl *control)
{
    int optionIndex;

    if (control == NULL)
    {
        return -1;
    }

    for (optionIndex = 0; optionIndex < control->optionCount; optionIndex++)
    {
        if (control->options[optionIndex].isOther)
        {
            return optionIndex;
        }
    }

    return -1;
}

static void splashServerSelector_ApplySelectedServerValueToConnectionValue(
    SplashServerSelectorControl *control)
{
    if (control == NULL || control->resolvedConnectionValue == NULL || control->resolvedConnectionValueSize == 0)
    {
        return;
    }

    if (splashServerSelector_IsUsingCustomHost(control))
    {
        splashServerSelector_CopyBoundedString(control->resolvedConnectionValue,
                                              control->resolvedConnectionValueSize,
                                              control->customServerHost);
        control->currentSelectedServerId[0] = '\0';
        return;
    }

    if (splashServerSelector_HasValidOptionIndex(control, control->selectedOptionIndex))
    {
        splashServerSelector_CopyBoundedString(control->resolvedConnectionValue,
                                              control->resolvedConnectionValueSize,
                                              control->options[control->selectedOptionIndex].host);
        splashServerSelector_CopyBoundedString(control->currentSelectedServerId,
                                              sizeof(control->currentSelectedServerId),
                                              control->options[control->selectedOptionIndex].serverId);
        control->selectedServerTcpPort = control->options[control->selectedOptionIndex].tcpPort;
        return;
    }

    control->resolvedConnectionValue[0] = '\0';
    control->currentSelectedServerId[0] = '\0';
    control->selectedServerTcpPort = 44777;
}

#if !defined(OBERIN_SPLASH_SERVER_SELECTOR_NO_DRAW)

static void splashServerSelector_CopyTextFitted(
    TBitmap destinationBitmap,
    const char *sourceText,
    int maxWidth,
    char *destination,
    size_t destinationSize)
{
    char workingText[kStringLength];
    char ellipsis[kStringLength];
    size_t workingLength;

    if (destination == NULL || destinationSize == 0)
    {
        return;
    }

    destination[0] = '\0';
    if (sourceText == NULL || sourceText[0] == '\0' || maxWidth <= 0)
    {
        return;
    }

    splashServerSelector_CopyBoundedString(workingText, sizeof(workingText), sourceText);
    if (tb_StringWidth(destinationBitmap, workingText) <= maxWidth)
    {
        splashServerSelector_CopyBoundedString(destination, destinationSize, workingText);
        return;
    }

    splashServerSelector_CopyBoundedString(ellipsis, sizeof(ellipsis), "...");
    if (tb_StringWidth(destinationBitmap, ellipsis) > maxWidth)
    {
        return;
    }

    workingLength = strlen(workingText);
    while (workingLength > 0)
    {
        workingText[--workingLength] = '\0';
        snprintf(destination, destinationSize, "%s%s", workingText, ellipsis);
        if (tb_StringWidth(destinationBitmap, destination) <= maxWidth)
        {
            return;
        }
    }

    splashServerSelector_CopyBoundedString(destination, destinationSize, ellipsis);
}

static void splashServerSelector_DrawOptionText(
    TBitmap destinationBitmap,
    const SplashServerSelectorOption *option,
    int leftX,
    int rightX,
    int baselineY)
{
    char fittedLabel[kStringLength];
    char regionText[kStringLength];
    int maxLabelWidth = rightX - leftX;

    if (option == NULL || leftX >= rightX)
    {
        return;
    }

    splashServerSelector_CopyBoundedString(regionText, sizeof(regionText), option->regionLabel);
    if (regionText[0] != '\0')
    {
        const int regionWidth = tb_StringWidth(destinationBitmap, regionText);
        const int regionTextX = rightX - regionWidth;
        if (regionTextX > leftX)
        {
            maxLabelWidth = regionTextX - leftX - 12;
        }
        else
        {
            maxLabelWidth = 0;
        }
    }

    splashServerSelector_CopyTextFitted(destinationBitmap,
                                        option->label,
                                        maxLabelWidth,
                                        fittedLabel,
                                        sizeof(fittedLabel));
    tb_SetForeColor(destinationBitmap, 65535, 65535, 65535);
    if (fittedLabel[0] != '\0')
    {
        tb_DrawString(destinationBitmap, leftX, baselineY, fittedLabel);
    }

    if (regionText[0] != '\0')
    {
        const int regionTextX = rightX - tb_StringWidth(destinationBitmap, regionText);
        tb_SetForeColor(destinationBitmap, 42000, 42000, 42000);
        tb_DrawString(destinationBitmap, regionTextX, baselineY, regionText);
    }
}

#endif

static void splashServerSelector_CopyPendingDisplayOption(
    const SplashServerSelectorControl *control,
    SplashServerSelectorOption *displayOption)
{
    if (displayOption == NULL)
    {
        return;
    }

    memset(displayOption, 0, sizeof(*displayOption));
    if (control == NULL)
    {
        return;
    }

    splashServerSelector_CopyBoundedString(displayOption->label,
                                           sizeof(displayOption->label),
                                           control->currentSelectedServerId);
}

static TBoolean splashServerSelector_IsShowingPendingSelectedServerId(
    const SplashServerSelectorControl *control)
{
    if (control == NULL || control->currentSelectedServerId[0] == '\0')
    {
        return false;
    }

    return !splashServerSelector_HasValidOptionIndex(control, control->selectedOptionIndex)
        || control->options[control->selectedOptionIndex].isOther
        || strcmp(control->options[control->selectedOptionIndex].serverId,
                  control->currentSelectedServerId) != 0;
}

void splashServerSelector_Init(
    SplashServerSelectorControl *control,
    char *resolvedConnectionValue,
    size_t resolvedConnectionValueSize,
    int controlOffsetX,
    int controlOffsetY)
{
    if (control == NULL)
    {
        return;
    }

    memset(control, 0, sizeof(*control));
    control->resolvedConnectionValue = resolvedConnectionValue;
    control->resolvedConnectionValueSize = resolvedConnectionValueSize;
    control->controlOffsetX = controlOffsetX;
    control->controlOffsetY = controlOffsetY;
    control->hoveredOptionIndex = -1;
    control->selectedServerTcpPort = 44777;

    if (control->resolvedConnectionValue != NULL && control->resolvedConnectionValueSize > 0)
    {
        control->resolvedConnectionValue[0] = '\0';
    }
}

void splashServerSelector_ResetVisualState(SplashServerSelectorControl *control)
{
    if (control == NULL)
    {
        return;
    }

    control->selectedOptionIndex = 0;
    control->hoveredOptionIndex = -1;
    control->dropdownOpen = false;
    control->optionsInitialized = false;
    control->customServerHost[0] = '\0';
    control->currentSelectedServerId[0] = '\0';
    control->selectedServerTcpPort = 44777;
    if (control->resolvedConnectionValue != NULL && control->resolvedConnectionValueSize > 0)
    {
        control->resolvedConnectionValue[0] = '\0';
    }
}

void splashServerSelector_ClearOptions(SplashServerSelectorControl *control)
{
    if (control == NULL)
    {
        return;
    }

    memset(control->options, 0, sizeof(control->options));
    control->optionCount = 0;
    control->selectedOptionIndex = 0;
    control->hoveredOptionIndex = -1;
}

void splashServerSelector_AddOption(
    SplashServerSelectorControl *control,
    const char *label,
    const char *regionLabel,
    const char *serverId,
    const char *host,
    UInt16 tcpPort,
    TBoolean isOther)
{
    if (control == NULL || control->optionCount >= kSplashServerSelectorOptionCapacity)
    {
        return;
    }

    splashServerSelector_CopyBoundedString(control->options[control->optionCount].label,
                                           sizeof(control->options[control->optionCount].label),
                                           label);
    splashServerSelector_CopyBoundedString(control->options[control->optionCount].regionLabel,
                                           sizeof(control->options[control->optionCount].regionLabel),
                                           regionLabel);
    splashServerSelector_CopyBoundedString(control->options[control->optionCount].serverId,
                                           sizeof(control->options[control->optionCount].serverId),
                                           serverId);
    splashServerSelector_CopyBoundedString(control->options[control->optionCount].host,
                                           sizeof(control->options[control->optionCount].host),
                                           host);
    control->options[control->optionCount].tcpPort = tcpPort;
    control->options[control->optionCount].isOther = isOther;
    control->optionCount++;
}

void splashServerSelector_SetLoginOptions(
    SplashServerSelectorControl *control,
    const sdbsvcSplashServerOption *published,
    int count)
{
    if (control == NULL)
    {
        return;
    }

    // Local uses the existing non-custom, empty-ID preference. It never
    // participates in directory lookup, even if a directory has a local ID.
    splashServerSelector_ClearOptions(control);
    splashServerSelector_AddOption(control, "Local Server", "", "", OBERIN_LOCAL_SERVER_HOST,
                                   OBERIN_DEFAULT_SERVER_TCP_PORT, false);
    for (int i = 0; published && i < count && i < kSplashPublishedServerCapacity; ++i)
    {
        const sdbsvcSplashServerOption *option = &published[i];
        splashServerSelector_AddOption(control, option->label, option->regionLabel, option->serverId,
                                       option->host, option->tcpPort, false);
    }
    splashServerSelector_AddOption(control, "Other", "", "", "", OBERIN_DEFAULT_SERVER_TCP_PORT, true);
}

void splashServerSelector_SetOptionsInitialized(
    SplashServerSelectorControl *control,
    TBoolean optionsInitialized)
{
    if (control == NULL)
    {
        return;
    }

    control->optionsInitialized = optionsInitialized ? 1 : 0;
}

TBoolean splashServerSelector_AreOptionsInitialized(
    const SplashServerSelectorControl *control)
{
    return control != NULL && control->optionsInitialized;
}

TBoolean splashServerSelector_IsUsingCustomHost(
    const SplashServerSelectorControl *control)
{
    return splashServerSelector_HasValidOptionIndex(control, control->selectedOptionIndex)
        && control->options[control->selectedOptionIndex].isOther;
}

TBoolean splashServerSelector_HasPendingSelectedServerResolution(
    const SplashServerSelectorControl *control)
{
    return control != NULL
        && control->currentSelectedServerId[0] != '\0'
        && control->resolvedConnectionValue != NULL
        && control->resolvedConnectionValue[0] == '\0';
}

int splashServerSelector_GetOptionCount(
    const SplashServerSelectorControl *control)
{
    return control != NULL ? control->optionCount : 0;
}

int splashServerSelector_GetSelectedOptionIndex(
    const SplashServerSelectorControl *control)
{
    return control != NULL ? control->selectedOptionIndex : -1;
}

int splashServerSelector_GetHoveredOptionIndex(
    const SplashServerSelectorControl *control)
{
    return control != NULL ? control->hoveredOptionIndex : -1;
}

TBoolean splashServerSelector_IsDropdownOpen(
    const SplashServerSelectorControl *control)
{
    return control != NULL && control->dropdownOpen;
}

const SplashServerSelectorOption *splashServerSelector_GetOptionAt(
    const SplashServerSelectorControl *control,
    int optionIndex)
{
    if (!splashServerSelector_HasValidOptionIndex(control, optionIndex))
    {
        return NULL;
    }

    return &control->options[optionIndex];
}

UInt16 splashServerSelector_GetSelectedServerTcpPort(
    const SplashServerSelectorControl *control)
{
    return control != NULL ? control->selectedServerTcpPort : 44777;
}

const char *splashServerSelector_GetCurrentSelectedServerId(
    const SplashServerSelectorControl *control)
{
    return control != NULL ? control->currentSelectedServerId : "";
}

const char *splashServerSelector_GetCustomServerHost(
    const SplashServerSelectorControl *control)
{
    return control != NULL ? control->customServerHost : "";
}

const char *splashServerSelector_GetResolvedConnectionValue(
    const SplashServerSelectorControl *control)
{
    return (control != NULL && control->resolvedConnectionValue != NULL)
        ? control->resolvedConnectionValue
        : "";
}

void splashServerSelector_SetDropdownOpen(
    SplashServerSelectorControl *control,
    TBoolean dropdownOpen)
{
    if (control == NULL)
    {
        return;
    }

    control->dropdownOpen = dropdownOpen ? 1 : 0;
}

void splashServerSelector_SetHoveredOptionIndex(
    SplashServerSelectorControl *control,
    int hoveredOptionIndex)
{
    if (control == NULL)
    {
        return;
    }

    control->hoveredOptionIndex = hoveredOptionIndex;
}

void splashServerSelector_SetResolvedConnectionValue(
    SplashServerSelectorControl *control,
    const char *resolvedConnectionValue)
{
    if (control == NULL || control->resolvedConnectionValue == NULL || control->resolvedConnectionValueSize == 0)
    {
        return;
    }

    splashServerSelector_CopyBoundedString(control->resolvedConnectionValue,
                                           control->resolvedConnectionValueSize,
                                           resolvedConnectionValue);
}

void splashServerSelector_SetCustomServerHost(
    SplashServerSelectorControl *control,
    const char *customServerHost)
{
    if (control == NULL)
    {
        return;
    }

    splashServerSelector_CopyBoundedString(control->customServerHost,
                                           sizeof(control->customServerHost),
                                           customServerHost);
}

void splashServerSelector_SetCurrentSelectedServerId(
    SplashServerSelectorControl *control,
    const char *selectedServerId)
{
    if (control == NULL)
    {
        return;
    }

    splashServerSelector_CopyBoundedString(control->currentSelectedServerId,
                                           sizeof(control->currentSelectedServerId),
                                           selectedServerId);
}

void splashServerSelector_ClearResolvedSelection(
    SplashServerSelectorControl *control)
{
    if (control == NULL)
    {
        return;
    }

    control->selectedServerTcpPort = 44777;
    control->customServerHost[0] = '\0';
    control->currentSelectedServerId[0] = '\0';
    if (control->resolvedConnectionValue != NULL && control->resolvedConnectionValueSize > 0)
    {
        control->resolvedConnectionValue[0] = '\0';
    }
}

void splashServerSelector_GetDropdownRect(
    const SplashServerSelectorControl *control,
    TRect *dropdownRect)
{
    if (control == NULL || dropdownRect == NULL)
    {
        return;
    }

    if (control->optionCount > 0
        && splashServerSelector_HasValidOptionIndex(control, control->selectedOptionIndex)
        && control->options[control->selectedOptionIndex].isOther)
    {
        splashServerSelector_SetRect(dropdownRect,
                                     48 + control->controlOffsetX,
                                     292 + control->controlOffsetY,
                                     140 + control->controlOffsetX,
                                     322 + control->controlOffsetY);
        return;
    }

    splashServerSelector_SetRect(dropdownRect,
                                 48 + control->controlOffsetX,
                                 292 + control->controlOffsetY,
                                 461,
                                 322 + control->controlOffsetY);
}

void splashServerSelector_GetHostRect(
    const SplashServerSelectorControl *control,
    TRect *hostRect)
{
    if (control == NULL || hostRect == NULL)
    {
        return;
    }

    splashServerSelector_SetRect(hostRect,
                                 150 + control->controlOffsetX,
                                 292 + control->controlOffsetY,
                                 461,
                                 322 + control->controlOffsetY);
}

void splashServerSelector_GetDropdownMenuRect(
    const SplashServerSelectorControl *control,
    TRect *menuRect)
{
    TRect dropdownRect;
    int menuWidth;
    int menuHeight;

    if (control == NULL || menuRect == NULL)
    {
        return;
    }

    splashServerSelector_GetDropdownRect(control, &dropdownRect);
    menuWidth = splashServerSelector_IsUsingCustomHost(control) ? 190 : (dropdownRect.right - dropdownRect.left);
    menuHeight = control->optionCount * 24;
    // Keep Other reachable above the Create a Character overlay on long lists.
    const int menuTop = dropdownRect.bottom + 4 + menuHeight <= 408
        ? dropdownRect.bottom + 4 : dropdownRect.top - 4 - menuHeight;
    splashServerSelector_SetRect(menuRect, dropdownRect.left, menuTop,
                                 dropdownRect.left + menuWidth, menuTop + menuHeight);
}

void splashServerSelector_GetDropdownItemRect(
    const SplashServerSelectorControl *control,
    int optionIndex,
    TRect *itemRect)
{
    TRect menuRect;

    if (itemRect == NULL)
    {
        return;
    }

    splashServerSelector_GetDropdownMenuRect(control, &menuRect);
    splashServerSelector_SetRect(itemRect,
                                 menuRect.left,
                                 menuRect.top + (optionIndex * 24),
                                 menuRect.right,
                                 menuRect.top + ((optionIndex + 1) * 24));
}

void splashServerSelector_SelectOptionIndex(
    SplashServerSelectorControl *control,
    int optionIndex)
{
    if (!splashServerSelector_HasValidOptionIndex(control, optionIndex))
    {
        return;
    }

    control->selectedOptionIndex = optionIndex;
    control->dropdownOpen = false;
    control->hoveredOptionIndex = -1;

    control->selectedServerTcpPort = control->options[optionIndex].tcpPort;
    splashServerSelector_ApplySelectedServerValueToConnectionValue(control);
}

void splashServerSelector_ApplySelectedOptionToConnectionValue(
    SplashServerSelectorControl *control)
{
    splashServerSelector_ApplySelectedServerValueToConnectionValue(control);
}

void splashServerSelector_SyncSelectionFromCurrentValue(
    SplashServerSelectorControl *control)
{
    int optionIndex;
    const char *resolvedConnectionValue;

    if (control == NULL)
    {
        return;
    }

    resolvedConnectionValue = splashServerSelector_GetResolvedConnectionValue(control);

    if (control->currentSelectedServerId[0] != '\0')
    {
        for (optionIndex = 0; optionIndex < control->optionCount; optionIndex++)
        {
            if (!control->options[optionIndex].isOther
                && strcmp(control->options[optionIndex].serverId, control->currentSelectedServerId) == 0)
            {
                control->selectedOptionIndex = optionIndex;
                control->hoveredOptionIndex = -1;
                splashServerSelector_ApplySelectedServerValueToConnectionValue(control);
                return;
            }
        }

        // A missing directory selection may fall back to another published
        // entry, but never to the built-in local world.
        for (optionIndex = 0; optionIndex < control->optionCount; optionIndex++)
        {
            if (!control->options[optionIndex].isOther && control->options[optionIndex].serverId[0])
            {
                splashServerSelector_SelectOptionIndex(control, optionIndex);
                return;
            }
        }
        control->selectedOptionIndex = splashServerSelector_FindFirstNonCustomServerOptionIndex(control);
        control->hoveredOptionIndex = -1;
        return;
    }

    // Keep Other editable while empty or when its text equals a known host.
    if (splashServerSelector_IsUsingCustomHost(control)
        && strcmp(resolvedConnectionValue, control->customServerHost) == 0)
    {
        return;
    }

    for (optionIndex = 0; optionIndex < control->optionCount; optionIndex++)
    {
        if (!control->options[optionIndex].isOther
            && strcmp(control->options[optionIndex].host, resolvedConnectionValue) == 0)
        {
            control->selectedOptionIndex = optionIndex;
            control->hoveredOptionIndex = -1;
            return;
        }
    }

    if (resolvedConnectionValue[0] == '\0' && control->customServerHost[0] == '\0')
    {
        optionIndex = splashServerSelector_FindFirstNonCustomServerOptionIndex(control);
        if (optionIndex >= 0)
        {
            control->selectedOptionIndex = optionIndex;
            control->hoveredOptionIndex = -1;
            splashServerSelector_ApplySelectedServerValueToConnectionValue(control);
            return;
        }
    }

    if (resolvedConnectionValue[0] != '\0')
    {
        splashServerSelector_CopyBoundedString(control->customServerHost,
                                               sizeof(control->customServerHost),
                                               resolvedConnectionValue);
    }

    optionIndex = splashServerSelector_FindCustomServerOptionIndex(control);
    if (optionIndex >= 0)
    {
        control->selectedOptionIndex = optionIndex;
        control->hoveredOptionIndex = -1;
        return;
    }

    control->selectedOptionIndex = 0;
    control->hoveredOptionIndex = -1;
    splashServerSelector_ApplySelectedServerValueToConnectionValue(control);
}

void splashServerSelector_RefreshDisplayStateFromRuntime(
    SplashServerSelectorControl *control,
    const SelectedServerState *selectedServerState,
    SplashServerSelectorResolveNamedSelectionFn resolveNamedSelection,
    void *resolveContext)
{
    if (control == NULL || selectedServerState == NULL)
    {
        return;
    }

    splashServerSelector_ClearResolvedSelection(control);
    control->selectedOptionIndex = 0;

    if (selectedServerState->isCustom)
    {
        control->selectedOptionIndex = splashServerSelector_FindCustomServerOptionIndex(control);
        splashServerSelector_CopyBoundedString(control->customServerHost,
                                               sizeof(control->customServerHost),
                                               selectedServerState->customConnectionText);
        splashServerSelector_SetResolvedConnectionValue(control, selectedServerState->customConnectionText);
        return;
    }

    if (selectedServerState->selectedServerId[0] != '\0')
    {
        splashServerSelector_CopyBoundedString(control->currentSelectedServerId,
                                               sizeof(control->currentSelectedServerId),
                                               selectedServerState->selectedServerId);
        if (resolveNamedSelection != NULL)
        {
            resolveNamedSelection(selectedServerState->selectedServerId,
                                  control->resolvedConnectionValue,
                                  control->resolvedConnectionValueSize,
                                  &control->selectedServerTcpPort,
                                  resolveContext);
        }
    }
}

void splashServerSelector_CopySemanticSelection(
    const SplashServerSelectorControl *control,
    SelectedServerState *outState)
{
    if (control == NULL || outState == NULL)
    {
        return;
    }

    memset(outState, 0, sizeof(*outState));

    if (splashServerSelector_IsUsingCustomHost(control))
    {
        outState->isCustom = 1;
        if (control->customServerHost[0] != '\0')
        {
            splashServerSelector_CopyBoundedString(outState->customConnectionText,
                                                   sizeof(outState->customConnectionText),
                                                   control->customServerHost);
        }
        return;
    }

    if (splashServerSelector_HasValidOptionIndex(control, control->selectedOptionIndex))
    {
        const char *serverId = control->options[control->selectedOptionIndex].serverId;
        if (serverId != NULL && serverId[0] != '\0')
        {
            splashServerSelector_CopyBoundedString(outState->selectedServerId,
                                                   sizeof(outState->selectedServerId),
                                                   serverId);
        }
    }
}

TBoolean splashServerSelector_BackspaceCustomHost(
    SplashServerSelectorControl *control)
{
    size_t hostLength;

    if (control == NULL || control->customServerHost[0] == '\0')
    {
        return false;
    }

    hostLength = strlen(control->customServerHost);
    control->customServerHost[hostLength - 1] = '\0';
    splashServerSelector_ApplySelectedServerValueToConnectionValue(control);
    return true;
}

TBoolean splashServerSelector_AppendCustomHostCharacter(
    SplashServerSelectorControl *control,
    char nextCharacter)
{
    size_t hostLength;

    if (control == NULL)
    {
        return false;
    }

    hostLength = strlen(control->customServerHost);
    if (hostLength >= (kStringLength - 1))
    {
        return false;
    }

    control->customServerHost[hostLength] = nextCharacter;
    control->customServerHost[hostLength + 1] = '\0';
    splashServerSelector_ApplySelectedServerValueToConnectionValue(control);
    return true;
}

TBoolean splashServerSelector_SelectCustomHostAndSeedText(
    SplashServerSelectorControl *control,
    char nextCharacter)
{
    const int customOptionIndex = splashServerSelector_FindCustomServerOptionIndex(control);

    if (control == NULL || customOptionIndex < 0)
    {
        return false;
    }

    control->selectedOptionIndex = customOptionIndex;
    control->customServerHost[0] = '\0';
    return splashServerSelector_AppendCustomHostCharacter(control, nextCharacter);
}

void splashServerSelector_Draw(
    const SplashServerSelectorControl *control,
    TBitmap sourceBitmap,
    TBitmap destinationBitmap,
    TBoolean onScreen,
    TBoolean dropdownFocused,
    TBoolean hostFocused)
{
#if defined(OBERIN_SPLASH_SERVER_SELECTOR_NO_DRAW)
    (void)control;
    (void)sourceBitmap;
    (void)destinationBitmap;
    (void)onScreen;
    (void)dropdownFocused;
    (void)hostFocused;
#else
    TRect dropdownRect;
    TRect hostRect;
    TRect menuRect;
    int optionIndex;

    if (control == NULL)
    {
        return;
    }

    // The original login art says to leave the server field blank. Keep the
    // asset intact and cover that line with help for the current selection.
    TRect hintRect;
    splashServerSelector_SetRect(&hintRect, 48, 327, 461, kSplashServerSelectorHintBottom);
    tb_SetForeColor(sourceBitmap, 62000, 56700, 44300);
    tb_PaintRect(sourceBitmap, &hintRect);
    tb_SetForeColor(sourceBitmap, 48200, 37800, 21500);
    tb_FrameRect(sourceBitmap, &hintRect);
    if (!control->dropdownOpen || control->optionCount > 3)
    {
        char hint[kStringLength];
        const char *text = splashServerSelector_IsUsingCustomHost(control)
            ? "Enter the server address from your host."
            : control->currentSelectedServerId[0] ? "Connect to the selected world."
            : "Start Oberin Server on this computer.";
        splashServerSelector_CopyBoundedString(hint, sizeof(hint), text);
        tb_SetFont(sourceBitmap, kFontIDGeneva);
        tb_SetFontSize(sourceBitmap, 13);
        tb_SetFontStyle(sourceBitmap, tb_Plain);
        tb_SetForeColor(sourceBitmap, 23800, 10400, 5800);
        const int x = (hintRect.left + hintRect.right - tb_StringWidth(sourceBitmap, hint)) / 2;
        tb_DrawString(sourceBitmap, x, hintRect.top + 15, hint);
    }

    splashServerSelector_GetDropdownRect(control, &dropdownRect);
    tb_SetForeColor(sourceBitmap, 47000, 36000, 18000);
    tb_FrameRect(sourceBitmap, &dropdownRect);
    if (dropdownFocused)
    {
        TRect innerRect = dropdownRect;
        innerRect.left += 1;
        innerRect.top += 1;
        innerRect.right -= 1;
        innerRect.bottom -= 1;
        tb_SetForeColor(sourceBitmap, 62000, 52000, 22000);
        tb_FrameRect(sourceBitmap, &innerRect);
    }

    tb_SetFont(sourceBitmap, kFontIDGeneva);
    tb_SetFontSize(sourceBitmap, 16);
    tb_SetFontStyle(sourceBitmap, tb_Bold);

    if (splashServerSelector_IsShowingPendingSelectedServerId(control))
    {
        SplashServerSelectorOption pendingSelectionOption;
        splashServerSelector_CopyPendingDisplayOption(control, &pendingSelectionOption);
        splashServerSelector_DrawOptionText(sourceBitmap,
                                            &pendingSelectionOption,
                                            dropdownRect.left + 10,
                                            dropdownRect.right - 28,
                                            dropdownRect.top + 22);
    }
    else if (splashServerSelector_HasValidOptionIndex(control, control->selectedOptionIndex))
    {
        // Keep "Other" readable in the narrow selector next to the host field.
        // Leave four pixels before the arrow even with the wider community font.
        const SplashServerSelectorOption *selected = &control->options[control->selectedOptionIndex];
        splashServerSelector_DrawOptionText(sourceBitmap,
                                            selected,
                                            dropdownRect.left + (selected->isOther ? 6 : 10),
                                            dropdownRect.right - (selected->isOther ? 22 : 28),
                                            dropdownRect.top + 22);
    }
    else
    {
        tb_SetForeColor(sourceBitmap, 65535, 65535, 65535);
        tb_DrawString(sourceBitmap, dropdownRect.left + 10, dropdownRect.top + 22, "Server");
    }

    tb_SetForeColor(sourceBitmap, 65535, 65535, 65535);
    tb_DrawString(sourceBitmap,
                  dropdownRect.right - 18,
                  dropdownRect.top + 22,
                  control->dropdownOpen ? "^" : "v");

    if (splashServerSelector_IsUsingCustomHost(control))
    {
        char hostText[kStringLength + 1];
        int hostFontSize = 16;
        int hostTextWidth;
        int hostTextMaxWidth;

        splashServerSelector_GetHostRect(control, &hostRect);
        tb_SetForeColor(sourceBitmap, 47000, 36000, 18000);
        tb_FrameRect(sourceBitmap, &hostRect);
        if (hostFocused)
        {
            TRect innerRect = hostRect;
            innerRect.left += 1;
            innerRect.top += 1;
            innerRect.right -= 1;
            innerRect.bottom -= 1;
            tb_SetForeColor(sourceBitmap, 62000, 52000, 22000);
            tb_FrameRect(sourceBitmap, &innerRect);
        }

        splashServerSelector_CopyBoundedString(hostText, sizeof(hostText), control->customServerHost);
        if (hostFocused)
        {
            strcat(hostText, "_");
        }
        hostTextMaxWidth = (hostRect.right - hostRect.left) - 20;
        while (hostFontSize > 11)
        {
            tb_SetFontSize(sourceBitmap, hostFontSize);
            hostTextWidth = tb_StringWidth(sourceBitmap, hostText);
            if (hostTextWidth <= hostTextMaxWidth)
            {
                break;
            }
            hostFontSize--;
        }
        tb_SetFontSize(sourceBitmap, hostFontSize);
        char *visibleHost = hostText;
        while (*visibleHost && tb_StringWidth(sourceBitmap, visibleHost) > hostTextMaxWidth)
        {
            ++visibleHost;
        }
        tb_SetForeColor(sourceBitmap, 65535, 65535, 65535);
        tb_DrawString(sourceBitmap, hostRect.left + 10, hostRect.top + 22, visibleHost);
        tb_SetFontSize(sourceBitmap, 16);
    }

    if (control->dropdownOpen)
    {
        splashServerSelector_GetDropdownMenuRect(control, &menuRect);
        tb_SetForeColor(sourceBitmap, 3000, 4500, 6500);
        tb_PaintRect(sourceBitmap, &menuRect);
        tb_SetForeColor(sourceBitmap, 47000, 36000, 18000);
        tb_FrameRect(sourceBitmap, &menuRect);

        for (optionIndex = 0; optionIndex < control->optionCount; optionIndex++)
        {
            TRect itemRect;
            splashServerSelector_GetDropdownItemRect(control, optionIndex, &itemRect);

            if (optionIndex == control->hoveredOptionIndex || optionIndex == control->selectedOptionIndex)
            {
                tb_SetForeColor(sourceBitmap,
                                optionIndex == control->hoveredOptionIndex ? 18000 : 11000,
                                optionIndex == control->hoveredOptionIndex ? 12000 : 8000,
                                optionIndex == control->hoveredOptionIndex ? 4000 : 2500);
                tb_PaintRect(sourceBitmap, &itemRect);
            }

            splashServerSelector_DrawOptionText(sourceBitmap,
                                                &control->options[optionIndex],
                                                itemRect.left + 10,
                                                itemRect.right - 10,
                                                itemRect.top + 19);
        }
    }

    if (onScreen)
    {
        TRect dirtyRect;
        dirtyRect.left = 48;
        dirtyRect.top = 292;
        dirtyRect.right = 461;
        dirtyRect.bottom = kSplashServerSelectorHintBottom;

        if (control->dropdownOpen)
        {
            TRect openRect;
            splashServerSelector_GetDropdownMenuRect(control, &openRect);
            if (openRect.top < dirtyRect.top)
            {
                dirtyRect.top = openRect.top;
            }
            if (openRect.bottom > dirtyRect.bottom)
            {
                dirtyRect.bottom = openRect.bottom;
            }
        }

        tb_CopyBitmap(sourceBitmap, destinationBitmap, &dirtyRect, &dirtyRect, false);
    }
#endif
}

void splashServerSelector_CopyDisplayedSelectionForTelemetry(
    const SplashServerSelectorControl *control,
    char *labelDestination,
    size_t labelDestinationSize,
    char *selectedServerIdDestination,
    size_t selectedServerIdDestinationSize)
{
    if (labelDestination != NULL && labelDestinationSize > 0)
    {
        labelDestination[0] = '\0';
    }
    if (selectedServerIdDestination != NULL && selectedServerIdDestinationSize > 0)
    {
        selectedServerIdDestination[0] = '\0';
    }
    if (control == NULL)
    {
        return;
    }

    if (splashServerSelector_HasValidOptionIndex(control, control->selectedOptionIndex))
    {
        splashServerSelector_CopyBoundedString(selectedServerIdDestination,
                                               selectedServerIdDestinationSize,
                                               control->options[control->selectedOptionIndex].serverId);
        if (control->options[control->selectedOptionIndex].isOther)
        {
            splashServerSelector_CopyBoundedString(labelDestination,
                                                   labelDestinationSize,
                                                   control->resolvedConnectionValue[0] != '\0'
                                                       ? control->resolvedConnectionValue
                                                       : "Custom Server");
        }
        else
        {
            splashServerSelector_CopyBoundedString(labelDestination,
                                                   labelDestinationSize,
                                                   control->options[control->selectedOptionIndex].label);
        }
    }

    if (splashServerSelector_IsShowingPendingSelectedServerId(control))
    {
        splashServerSelector_CopyBoundedString(selectedServerIdDestination,
                                               selectedServerIdDestinationSize,
                                               control->currentSelectedServerId);
        splashServerSelector_CopyBoundedString(labelDestination,
                                               labelDestinationSize,
                                               control->currentSelectedServerId);
    }
}
