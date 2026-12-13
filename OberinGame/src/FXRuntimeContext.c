#include "FXRuntimeContext.h"

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

// Centralized runtime context for FX rendering dependencies.
// The client uses legacy globals by default, while the isolated harness
// can inject explicit state and avoid unrelated startup globals.
static FXRuntimeContext gRuntimeContext = {0};
static TBoolean gRuntimeContextInitialized = false;

static int gFallbackGameTime = 0;
static TRect gFallbackDestRect[kMaxScreenElements];
static TRect gFallbackDestCreatureRect[kMaxScreenElements];
static TBoolean gFallbackNightVision = false;
static TBoolean gFallbackDarkness = false;
static TBoolean gFallbackInDungeon = false;

#if defined(OBERIN_FX_RUNTIME_CONTEXT_NO_LEGACY_GLOBALS)
static void fxrt_DefaultErrorLog(const char *message)
{
    (void)message;
}
#else
extern int gameTime;
extern TRect destRect[kMaxScreenElements];
extern TRect destCreatureRect[kMaxScreenElements];
extern TBoolean nightVision;
extern TBoolean darkness;
extern TBoolean inDungeon;
extern void fi_WriteToErrorLog(const char errorMessage[kStringLength]);

static void fxrt_DefaultErrorLog(const char *message)
{
    fi_WriteToErrorLog((message != NULL) ? message : "");
}
#endif

static void fxrt_InitializeDefaultContext(void)
{
    if (gRuntimeContextInitialized)
    {
        return;
    }

#if defined(OBERIN_FX_RUNTIME_CONTEXT_NO_LEGACY_GLOBALS)
    gRuntimeContext.gameTime = &gFallbackGameTime;
    gRuntimeContext.destRect = gFallbackDestRect;
    gRuntimeContext.destCreatureRect = gFallbackDestCreatureRect;
    gRuntimeContext.nightVision = &gFallbackNightVision;
    gRuntimeContext.darkness = &gFallbackDarkness;
    gRuntimeContext.inDungeon = &gFallbackInDungeon;
    gRuntimeContext.writeErrorLog = fxrt_DefaultErrorLog;
#else
    gRuntimeContext.gameTime = &gameTime;
    gRuntimeContext.destRect = destRect;
    gRuntimeContext.destCreatureRect = destCreatureRect;
    gRuntimeContext.nightVision = &nightVision;
    gRuntimeContext.darkness = &darkness;
    gRuntimeContext.inDungeon = &inDungeon;
    gRuntimeContext.writeErrorLog = fxrt_DefaultErrorLog;
#endif

    gRuntimeContextInitialized = true;
}

static const FXRuntimeContext *fxrt_GetEffectiveContext(void)
{
    fxrt_InitializeDefaultContext();
    return &gRuntimeContext;
}

void fxrt_SetRuntimeContext(const FXRuntimeContext *context)
{
    fxrt_InitializeDefaultContext();
    if (context == NULL)
    {
        return;
    }

    gRuntimeContext.gameTime = (context->gameTime != NULL) ? context->gameTime : gRuntimeContext.gameTime;
    gRuntimeContext.destRect = (context->destRect != NULL) ? context->destRect : gRuntimeContext.destRect;
    gRuntimeContext.destCreatureRect = (context->destCreatureRect != NULL) ? context->destCreatureRect : gRuntimeContext.destCreatureRect;
    gRuntimeContext.nightVision = (context->nightVision != NULL) ? context->nightVision : gRuntimeContext.nightVision;
    gRuntimeContext.darkness = (context->darkness != NULL) ? context->darkness : gRuntimeContext.darkness;
    gRuntimeContext.inDungeon = (context->inDungeon != NULL) ? context->inDungeon : gRuntimeContext.inDungeon;
    gRuntimeContext.writeErrorLog = (context->writeErrorLog != NULL) ? context->writeErrorLog : gRuntimeContext.writeErrorLog;
}

void fxrt_ClearRuntimeContext(void)
{
    fxrt_InitializeDefaultContext();
#if defined(OBERIN_FX_RUNTIME_CONTEXT_NO_LEGACY_GLOBALS)
    gRuntimeContext.gameTime = &gFallbackGameTime;
    gRuntimeContext.destRect = gFallbackDestRect;
    gRuntimeContext.destCreatureRect = gFallbackDestCreatureRect;
    gRuntimeContext.nightVision = &gFallbackNightVision;
    gRuntimeContext.darkness = &gFallbackDarkness;
    gRuntimeContext.inDungeon = &gFallbackInDungeon;
    gRuntimeContext.writeErrorLog = fxrt_DefaultErrorLog;
#else
    gRuntimeContext.gameTime = &gameTime;
    gRuntimeContext.destRect = destRect;
    gRuntimeContext.destCreatureRect = destCreatureRect;
    gRuntimeContext.nightVision = &nightVision;
    gRuntimeContext.darkness = &darkness;
    gRuntimeContext.inDungeon = &inDungeon;
    gRuntimeContext.writeErrorLog = fxrt_DefaultErrorLog;
#endif
}

int fxrt_GetGameTimeValue(void)
{
    const FXRuntimeContext *context = fxrt_GetEffectiveContext();
    return (context->gameTime != NULL) ? *context->gameTime : 0;
}

TRect *fxrt_GetDestRectArray(void)
{
    const FXRuntimeContext *context = fxrt_GetEffectiveContext();
    return (context->destRect != NULL) ? context->destRect : gFallbackDestRect;
}

TRect *fxrt_GetDestCreatureRectArray(void)
{
    const FXRuntimeContext *context = fxrt_GetEffectiveContext();
    return (context->destCreatureRect != NULL) ? context->destCreatureRect : gFallbackDestCreatureRect;
}

TBoolean fxrt_GetNightVisionFlag(void)
{
    const FXRuntimeContext *context = fxrt_GetEffectiveContext();
    return (context->nightVision != NULL) ? *context->nightVision : false;
}

TBoolean fxrt_GetDarknessFlag(void)
{
    const FXRuntimeContext *context = fxrt_GetEffectiveContext();
    return (context->darkness != NULL) ? *context->darkness : false;
}

TBoolean fxrt_GetInDungeonFlag(void)
{
    const FXRuntimeContext *context = fxrt_GetEffectiveContext();
    return (context->inDungeon != NULL) ? *context->inDungeon : false;
}

void fxrt_WriteErrorLog(const char *message)
{
    const FXRuntimeContext *context = fxrt_GetEffectiveContext();
    if (context->writeErrorLog != NULL)
    {
        context->writeErrorLog(message);
    }
}

#ifdef __cplusplus
}
#endif
