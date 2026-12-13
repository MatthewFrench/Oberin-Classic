#ifndef OBERIN_FX_RUNTIME_CONTEXT_H
#define OBERIN_FX_RUNTIME_CONTEXT_H

#include "Globals.h"
#include "MissingFunctionality.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*FXRuntimeErrorLogProc)(const char *message);

typedef struct FXRuntimeContext
{
    int *gameTime;
    TRect *destRect;
    TRect *destCreatureRect;
    TBoolean *nightVision;
    TBoolean *darkness;
    TBoolean *inDungeon;
    FXRuntimeErrorLogProc writeErrorLog;
} FXRuntimeContext;

void fxrt_SetRuntimeContext(const FXRuntimeContext *context);
void fxrt_ClearRuntimeContext(void);
int fxrt_GetGameTimeValue(void);
TRect *fxrt_GetDestRectArray(void);
TRect *fxrt_GetDestCreatureRectArray(void);
TBoolean fxrt_GetNightVisionFlag(void);
TBoolean fxrt_GetDarknessFlag(void);
TBoolean fxrt_GetInDungeonFlag(void);
void fxrt_WriteErrorLog(const char *message);

#ifdef __cplusplus
}
#endif

#endif
