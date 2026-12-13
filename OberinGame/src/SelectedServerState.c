#include "SelectedServerState.h"

#include <stdio.h>
#include <string.h>


#ifdef __cplusplus
#define SS_EXTERN_C extern "C"
#else
#define SS_EXTERN_C
#endif

static SelectedServerState gSelectedServerState = { 0, "", "" };
static SelectedServerStateDidChangeCallback gSelectedServerStateDidChangeCallback = NULL;

static void ss_CopyBoundedString(char *destination, size_t destinationSize, const char *source)
{
    if (destination == NULL || destinationSize == 0)
    {
        return;
    }

    snprintf(destination, destinationSize, "%s", source ? source : "");
}

static void ss_NotifySelectedServerStateDidChange(void)
{
    if (gSelectedServerStateDidChangeCallback == NULL)
    {
        return;
    }

    gSelectedServerStateDidChangeCallback(&gSelectedServerState);
}

static void ss_CommitSelectedServerState(const SelectedServerState *nextState, TBoolean notifyChangeCallback)
{
    if (nextState == NULL)
    {
        return;
    }

    if (ss_SelectedServerStateEquals(&gSelectedServerState, nextState))
    {
        return;
    }

    gSelectedServerState = *nextState;
    if (notifyChangeCallback)
    {
        ss_NotifySelectedServerStateDidChange();
    }
}

static void ss_AssignSelectedServerState(TBoolean isCustom,
                                         const char *selectedServerId,
                                         const char *customConnectionText,
                                         TBoolean notifyChangeCallback)
{
    SelectedServerState nextState = { 0, "", "" };
    const char *safeSelectedServerId = selectedServerId ? selectedServerId : "";
    const char *safeCustomConnectionText = customConnectionText ? customConnectionText : "";

    if (safeSelectedServerId[0] != '\0')
    {
        ss_CopyBoundedString(nextState.selectedServerId, sizeof(nextState.selectedServerId), safeSelectedServerId);
        ss_CommitSelectedServerState(&nextState, notifyChangeCallback);
        return;
    }

    if (isCustom)
    {
        nextState.isCustom = 1;
        if (safeCustomConnectionText[0] != '\0')
        {
            ss_CopyBoundedString(nextState.customConnectionText,
                                 sizeof(nextState.customConnectionText),
                                 safeCustomConnectionText);
        }
        ss_CommitSelectedServerState(&nextState, notifyChangeCallback);
        return;
    }

    if (safeCustomConnectionText[0] != '\0')
    {
        nextState.isCustom = 1;
        ss_CopyBoundedString(nextState.customConnectionText,
                             sizeof(nextState.customConnectionText),
                             safeCustomConnectionText);
        ss_CommitSelectedServerState(&nextState, notifyChangeCallback);
        return;
    }

    ss_CommitSelectedServerState(&nextState, notifyChangeCallback);
}

SS_EXTERN_C void ss_SetSelectedServerState(TBoolean isCustom,
                                           const char *selectedServerId,
                                           const char *customConnectionText)
{
    ss_AssignSelectedServerState(isCustom, selectedServerId, customConnectionText, 1);
}

SS_EXTERN_C void ss_GetSelectedServerState(SelectedServerState *outState)
{
    if (outState == NULL)
    {
        return;
    }

    *outState = gSelectedServerState;
}

SS_EXTERN_C TBoolean ss_SelectedServerStateEquals(const SelectedServerState *left, const SelectedServerState *right)
{
    if (left == right)
    {
        return 1;
    }

    if (left == NULL || right == NULL)
    {
        return 0;
    }

    return left->isCustom == right->isCustom
        && strcmp(left->selectedServerId, right->selectedServerId) == 0
        && strcmp(left->customConnectionText, right->customConnectionText) == 0;
}

SS_EXTERN_C void ss_SetSelectedServerStateDidChangeCallback(SelectedServerStateDidChangeCallback callback)
{
    gSelectedServerStateDidChangeCallback = callback;
}

SS_EXTERN_C void ss_ApplyPersistedSelectedServerState(TBoolean isCustom,
                                                      const char *selectedServerId,
                                                      const char *customConnectionText)
{
    ss_AssignSelectedServerState(isCustom, selectedServerId, customConnectionText, 0);
}

SS_EXTERN_C void ss_CopyPersistedSelectedServerState(int32_t *outIsCustom,
                                                     char *outSelectedServerId,
                                                     size_t selectedServerIdSize,
                                                     char *outCustomConnectionText,
                                                     size_t customConnectionTextSize)
{
    if (outIsCustom != NULL)
    {
        *outIsCustom = gSelectedServerState.isCustom ? 1 : 0;
    }

    ss_CopyBoundedString(outSelectedServerId, selectedServerIdSize, gSelectedServerState.selectedServerId);
    ss_CopyBoundedString(outCustomConnectionText, customConnectionTextSize, gSelectedServerState.customConnectionText);
}


#undef SS_EXTERN_C
