#ifndef _SHELL_H
#define _SHELL_H

#include <stdio.h>

#include "MissingFunctionality.h"

#include "Common.h"
#include "Toolbox.h"
#include "Graphics.h"
#include "Creatures.h"
#include "Splash.h"
// #include "MacTextEditor.h"

#define kOKButton 1
#define kCancelButton 2

#ifdef __cplusplus
extern "C" {
#endif

void DoDrawNumber(long n, int h, int v, int justify);
void DoDrawString(char s[tb_StringLength], int h, int v, int justify);
void DrawScores(void);
void SetSizeAndPositionOfWindow(void);
void OpenWindow(void);
void Initialize(void);
void SetUpMenus(void);
void MainLoop();
void sh_RequestGracefulQuit(void);
void DoMouseDown(EventRecord *theEvent);
void DoMenus(int32_t menuResult);
void DoUpdate(WindowPtr wp);
void DrawEverything(void);
void DoKey(EventRecord *theEvent, TBoolean repeatKey);
void DoActivate(EventRecord *theEvent);

OSErr sh_MyHandleOApp(AEDescList *aevt, AEDescList *reply, long refCon);
OSErr sh_MyHandleODoc(AEDescList *aevt, AEDescList *reply, long refCon);
OSErr sh_MyHandlePDoc(AEDescList *aevt, AEDescList *reply, long refCon);
OSErr sh_MyHandleQuit(AEDescList *aevt, AEDescList *reply, long refCon);
TBoolean GenericFilter(DialogPtr theDialog, EventRecord *theEvent, SInt16 *itemHit);
TBoolean ScoresDialogFilter(DialogPtr theDialog, EventRecord *theEvent, SInt16 *itemHit);
TBoolean CardBackDialogFilter(DialogPtr theDialog, EventRecord *theEvent, SInt16 *itemHit);
TBoolean PatternDialogFilter(DialogPtr theDialog, EventRecord *theEvent, SInt16 *itemHit);
TBoolean HilightDialogFilter(DialogPtr theDialog, EventRecord *theEvent, SInt16 *itemHit);

void System7Dialog(void);
void tb_DrawSplashPictureToDialog(void);
void DoSuspendResume(Boolean InForeground);
void startMusic(void);
void SetWindowMenuChecks(void);
void sh_CheatCheck(void);
void sh_EndSession(void);
void sh_ResetSessionWindowState(void);
void sh_SetNextEndSessionDialog(const char *title, const char *message);
void sh_ClearNextEndSessionDialog(void);
void sh_ShowMainWindowDialog(const char *title, const char *message, const char *buttonText);
void sh_ShowMainWindowDialogAndQuit(const char *title, const char *message, const char *buttonText);
void sh_DismissMainWindowDialog(void);
TBoolean sh_IsMainWindowDialogActive(void);
TBoolean sh_GetMainWindowDialogImGuiDataForWindow(int targetWindow,
                                                   const char **title,
                                                   const char **message,
                                                   const char **buttonText);
void sh_DrawMainWindowDialogForWindow(int targetWindow);
void sh_DrawDisconnectOverlay(void);
void sh_DrawDisconnectOverlayForWindow(int targetWindow);
void InitMLTE(void);
void DoIdle();
Boolean IsAppWindow(WindowPtr window, TXNObject *object);
void MyQTModelessCallbackCallback(EventRecord *theEvent, DialogPtr theDialog, SInt16 *itemHit);
TBoolean EventFilter(EventRecord *theEvent, WindowPtr theFrontWindow);
void DoDialogEvent(EventRecord *theEvent);
void GetKeyEvents(void);
void sh_CloseResFiles(void);

#ifdef __cplusplus
}
#endif

int main(int argc, char **argv);

#endif // _SHELL_H
