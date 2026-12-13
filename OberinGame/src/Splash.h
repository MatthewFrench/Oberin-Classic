#ifndef _SPLASH
#define _SPLASH

#include "Keys.h"
#include "Remap.h"

#ifdef __cplusplus
extern "C" {
#endif

extern TWindow tbWindow; // main window
extern TBitmap osBMP; // offscreen bitmap

extern int horizontalOffset;
extern int verticalOffset;

extern Str31 playerName;
extern char myPassword[kStringLength];

extern unsigned long nextSwitch; // beta

//--------------------------------------------------------------
void sp_DrawSplash(void);
void sp_DrawSplashIfNeeded(void);
TBoolean sp_IsSplashVisualDirty(void);
void sp_SplashKeyDownEvent(char key);
void sp_SplashMouseDownEvent(int theWindow, TPoint pt);
void sp_SplashNullEvent(void);
void sp_InitSplash(void);
void sp_DrawSplashText(TBoolean onScreen);
void sp_AutoLogoff(void); // beta
void sp_AutoLogon(void); // beta
void sp_SetNativeAutoLoginConfig(const char *name, const char *password, const char *server, TBoolean autoconnect);
void sp_PasteText(const char *text);
TBoolean sp_HandleNativePasswordTextInput(const char *text);
void sp_OnLogout(void);
UInt16 sp_GetSelectedServerTcpPort(void);

#ifdef __cplusplus
}
#endif

#endif
