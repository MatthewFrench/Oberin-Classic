#include "Globals.h"
#include "MissingFunctionality.h"
#ifdef __cplusplus
extern "C" {
#endif

// Minimal support globals required by legacy FX/toolbox code when running the
// isolated runtime harness without full client startup.
OSErr Error = noErr;
// tb_Idle is also retained by GCC's runtime harness link. The isolated harness
// has no application event loop, matching the creature harness's initial state.
TBoolean usingX = false;
// COFF links resolve references in the retained legacy objects even when
// /OPT:REF will discard the application-only callers. Match the creature
// harness's inactive UI/audio state without pulling in Shell or live sound.
Boolean Done = false;
Boolean applicationSuspended = false;
ModalFilterUPP myGenericFilter = NULL;
TBoolean backgroundnotification = false;
TBoolean playerDead = false;

void fi_WriteToErrorLog(const char errorMessage[kStringLength])
{
    (void)errorMessage;
}

void fi_WriteToDebuggerLog(const char errorMessage[kStringLength])
{
    (void)errorMessage;
}

void InitializeAsyncSoundPlayer(void)
{
}

OSErr PlayAsyncSound(int id)
{
    (void)id;
    return noErr;
}

void CleanUpSounds(Boolean stopImmediately)
{
    (void)stopImmediately;
}

void gr_CloseFloatingWindow(int theWindow)
{
    (void)theWindow;
}

void gr_SaveWindowPrefs(void)
{
}

TBoolean sh_GetMainWindowDialogImGuiDataForWindow(
    int targetWindow,
    const char **title,
    const char **message,
    const char **buttonText)
{
    (void)targetWindow;
    if (title)
    {
        *title = NULL;
    }
    if (message)
    {
        *message = NULL;
    }
    if (buttonText)
    {
        *buttonText = NULL;
    }
    return false;
}

void sh_DismissMainWindowDialog(void)
{
}

#ifdef __cplusplus
}
#endif
