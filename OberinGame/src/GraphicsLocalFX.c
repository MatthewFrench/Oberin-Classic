#include "Graphics.h"
#include "FX.h"
#include "FXRuntimeContext.h"
#include "Toolbox.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

extern int fxFrames[kMaxFX];

int localEffectsID[kMaxLocalFX];
UInt8 localEffectsType[kMaxLocalFX];
UInt8 localEffectsLocation[kMaxLocalFX];
UInt8 localEffectsDestination[kMaxLocalFX];
TBoolean localEffectsServiced[kMaxLocalFX];
int localEffectsIndex[kMaxLocalFX];
int localEffectsFrame[kMaxLocalFX];

// Keep local FX slot initialization in a small standalone routine so runtime
// harnesses can initialize FX state without pulling full play-area bootstrap.
void gr_InitializeLocalFXState(void)
{
    for (int i = 0; i < kMaxLocalFX; i++)
    {
        localEffectsID[i] = -1;
        localEffectsType[i] = 0;
        localEffectsLocation[i] = 255;
        localEffectsDestination[i] = 255;
        localEffectsServiced[i] = false;
        localEffectsIndex[i] = -1;
        localEffectsFrame[i] = 0;
    }
}

// ----------------------------------------------------------------- //
void gr_AddLocalFX(UInt8 position, UInt16 id, UInt8 type, UInt8 dest) // client
// ----------------------------------------------------------------- //

{
    int i;
    TRect r;
    TRect *const destRects = fxrt_GetDestRectArray();

    if ((dest < 0) || (dest >= kMaxScreenElements)) // beta debug
    {
        return;
    }

    if (type == 0)
        return;

    for (i = 0; i < kMaxLocalFX; i++)
        if ((id == localEffectsID[i]) && (type == localEffectsType[i]))
        {
            localEffectsLocation[i] = position;
            localEffectsDestination[i] = dest;
            localEffectsServiced[i] = true;
            return;
        }

    for (i = 0; i < kMaxLocalFX; i++)
        if (id == localEffectsID[i])
        {
            if (localEffectsType[i] == kSparkle)
                fx_DisposeSparkles(localEffectsIndex[i]);
            if (localEffectsType[i] == kSparkle2)
                fx_DisposeSparkles(localEffectsIndex[i]);
            if (localEffectsType[i] == kSparkle3)
                fx_DisposeSparkles(localEffectsIndex[i]);
            if (localEffectsType[i] == kSparkle4)
                fx_DisposeSparkles(localEffectsIndex[i]);
            if (localEffectsType[i] == kHealFountain)
                fx_DisposeParticleHose(localEffectsIndex[i]);
            if (localEffectsType[i] == kSteamFX)
                fx_DisposeFire(localEffectsIndex[i]);

            if (localEffectsType[i] == kWaterFountain)
                fx_DisposeParticleHose(localEffectsIndex[i]);

            if (localEffectsType[i] == kTempleFire)
            {
                fx_DisposeFire(localEffectsIndex[i]);
            }

            if (localEffectsType[i] == kSmallFire)
            {
                fx_DisposeFire(localEffectsIndex[i]);
            }

            if (localEffectsType[i] == kFireField)
            {
                fx_DisposeFire(localEffectsIndex[i]);
            }

            if (localEffectsType[i] == kLightExplosion)
                fx_DisposeFlash(localEffectsIndex[i]);

            if (localEffectsType[i] == kLightEllipse || localEffectsType[i] == kLightRing)
                fx_DisposeFlash(localEffectsIndex[i]);

            localEffectsID[i] = -1;
            localEffectsType[i] = 0;
            localEffectsLocation[i] = 255;
            localEffectsDestination[i] = 255;
            localEffectsServiced[i] = false;
            localEffectsIndex[i] = -1;
            localEffectsFrame[i] = 0;
        }

    for (i = 0; i < kMaxLocalFX; i++)
        if (localEffectsID[i] == -1)
        {
            localEffectsID[i] = id;
            localEffectsType[i] = type;
            localEffectsLocation[i] = position;
            localEffectsServiced[i] = true;
            localEffectsDestination[i] = dest;
            localEffectsFrame[i] = 0;

            if (type == kLightEllipse || type == kLightRing)
                localEffectsIndex[i] = fx_CreateFlash(destRects[dest].left + 32, destRects[dest].top, 150, 75, kfxRed, kfxLightEllipseRing);

            if (type == kLightExplosion)
                localEffectsIndex[i] = fx_CreateFlash(destRects[dest].left + 32, destRects[dest].top, 100, 100, kfxRed, kfxLightSource);

            if (type == kSparkle)
                localEffectsIndex[i] = fx_CreateSparkles(destRects[dest].left + 32, destRects[dest].top, 36, kfxRed, 60, 2, kfxFall);
            if (type == kSparkle2)
                localEffectsIndex[i] = fx_CreateSparkles(destRects[dest].left + 32, destRects[dest].top, 20, kfxGreen, 40, 3, kfxJitter);
            if (type == kSparkle3)
                localEffectsIndex[i] = fx_CreateSparkles(destRects[dest].left + 32, destRects[dest].top, 30, kfxRed, 60, 1, kfxJitter);
            if (type == kSparkle4)
                localEffectsIndex[i] = fx_CreateSparkles(destRects[dest].left + 32, destRects[dest].top, 36, kfxBlue, 60, 3, kfxRise);
            if (type == kHealFountain)
                localEffectsIndex[i] = fx_CreateParticleHose(destRects[dest].left + 29, destRects[dest].top + 0, 200, 1000, 300, 90, 45, kfxRandom);
            if (type == kSteamFX)
                localEffectsIndex[i] = fx_CreateFire(destRects[dest], kfxFireCone, kfxRandom, kfxBlendAll, true, kfxRoundBottom, true);

            if (type == kWaterFountain)
                localEffectsIndex[i] = fx_CreateParticleHose(destRects[dest].left + 29, destRects[dest].top + 24, 100, 1200, 100, 90, 20, kfxBlue);

            if (type == kSmallFire)
            {
                localEffectsIndex[i] = fx_CreateFire(destRects[dest], kfxFireWall, kfxRedFire, kfxBlendVert, false, kfxRoundBottom, true);
            }

            if (type == kTempleFire)
            {
                r = destRects[dest];
                r.right = r.right - 30;
                r.bottom = r.bottom - 30;
                localEffectsIndex[i] = fx_CreateFire(r, kfxFireWall, kfxBlueFire, kfxBlendVert, false, kfxRoundBottom, true);
            }

            if (type == kFireField)
            {
                localEffectsIndex[i] = fx_CreateFire(destRects[dest], kfxFireWall, kfxRedFire, kfxBlendVert, false, kfxRoundBottom, false);
            }

            return;
        }
}

// ----------------------------------------------------------------- //
void gr_KillLocalFX(void) // client
// ----------------------------------------------------------------- //

{
    int i;

    for (i = 0; i < kMaxLocalFX; i++)
        if (localEffectsServiced[i] == false)
        {
            if (localEffectsType[i] == kSparkle)
                fx_DisposeSparkles(localEffectsIndex[i]);
            if (localEffectsType[i] == kSparkle2)
                fx_DisposeSparkles(localEffectsIndex[i]);
            if (localEffectsType[i] == kSparkle3)
                fx_DisposeSparkles(localEffectsIndex[i]);
            if (localEffectsType[i] == kSparkle4)
                fx_DisposeSparkles(localEffectsIndex[i]);
            if (localEffectsType[i] == kHealFountain)
                fx_DisposeParticleHose(localEffectsIndex[i]);
            if (localEffectsType[i] == kSteamFX)
                fx_DisposeFire(localEffectsIndex[i]);

            if (localEffectsType[i] == kWaterFountain)
                fx_DisposeParticleHose(localEffectsIndex[i]);

            if (localEffectsType[i] == kSmallFire)
            {
                fx_DisposeFire(localEffectsIndex[i]);
            }

            if (localEffectsType[i] == kTempleFire)
            {
                fx_DisposeFire(localEffectsIndex[i]);
            }

            if (localEffectsType[i] == kFireField)
            {
                fx_DisposeFire(localEffectsIndex[i]);
            }

            localEffectsID[i] = -1;
            localEffectsType[i] = 0;
            localEffectsLocation[i] = 255;
            localEffectsDestination[i] = 255;
            localEffectsServiced[i] = false;
            localEffectsIndex[i] = -1;
            localEffectsFrame[i] = 0;
        }
}

// ----------------------------------------------------------------- //
void gr_RenderLocalFXForDestination(TBitmap targetBitmap, int destinationIndex) // client/runtime tests
// ----------------------------------------------------------------- //
{
    int j;
    int cx;
    int cy;
    int sx;
    int sy;
    TRect *const destRects = fxrt_GetDestRectArray();
    TRect *const destCreatureRects = fxrt_GetDestCreatureRectArray();

    if (destinationIndex < 0 || destinationIndex >= kMaxScreenElements)
    {
        return;
    }

    for (j = 0; j < kMaxLocalFX; j++)
        if (localEffectsDestination[j] == destinationIndex)
        {
            if (fxFrames[localEffectsType[j]] != 0)
            {
                if (localEffectsFrame[j] < fxFrames[localEffectsType[j]] - 1)
                    localEffectsFrame[j]++;
                else if (localEffectsType[j] != kBrackenRootX)
                {
                    localEffectsDestination[j] = 255; // clearing routine will do the rest
                }
            }

            if ((localEffectsDestination[j] != 255) && (localEffectsLocation[j] != 255))
            {
                cx = destCreatureRects[destinationIndex].left + (destCreatureRects[destinationIndex].right - destCreatureRects[destinationIndex].left) / 2;
                cy = destCreatureRects[destinationIndex].top + (destCreatureRects[destinationIndex].bottom - 14 - destCreatureRects[destinationIndex].top) / 2;

                sx = destCreatureRects[localEffectsLocation[j]].left + (destCreatureRects[localEffectsLocation[j]].right - destCreatureRects[localEffectsLocation[j]].left) / 2;
                sy = destCreatureRects[localEffectsLocation[j]].top + (destCreatureRects[localEffectsLocation[j]].bottom - 14 - destCreatureRects[localEffectsLocation[j]].top) / 2;

                if (localEffectsType[j] == kLightEllipse || localEffectsType[j] == kLightRing)
                    fx_DrawFlash(targetBitmap, localEffectsIndex[j], sx, destCreatureRects[localEffectsLocation[j]].bottom - 30);

                if (localEffectsType[j] == kFireField)
                    fx_DrawFire(targetBitmap, localEffectsIndex[j], destRects[localEffectsDestination[j]].left, destRects[localEffectsDestination[j]].top);

                if (localEffectsType[j] == kSmallFire)
                    fx_DrawFire(targetBitmap, localEffectsIndex[j], destRects[localEffectsDestination[j]].left, destRects[localEffectsDestination[j]].top);

                if (localEffectsType[j] == kTempleFire)
                    fx_DrawFire(targetBitmap, localEffectsIndex[j], destRects[localEffectsDestination[j]].left + 16, destRects[localEffectsDestination[j]].top - 2);

                if (localEffectsType[j] == kLightExplosion)
                    fx_DrawFlash(targetBitmap, localEffectsIndex[j], cx, cy);

                if (localEffectsType[j] == kSparkle)
                    fx_DrawSparkles(targetBitmap, localEffectsIndex[j], cx, cy + 10);
                if (localEffectsType[j] == kSparkle2)
                    fx_DrawSparkles(targetBitmap, localEffectsIndex[j], cx, cy + 10);
                if (localEffectsType[j] == kSparkle3)
                    fx_DrawSparkles(targetBitmap, localEffectsIndex[j], cx, cy);
                if (localEffectsType[j] == kSparkle4)
                    fx_DrawSparkles(targetBitmap, localEffectsIndex[j], cx, cy);
                if (localEffectsType[j] == kHealFountain)
                    fx_DrawParticleHose(targetBitmap, localEffectsIndex[j], destRects[localEffectsDestination[j]].left + 29, destRects[localEffectsDestination[j]].top + 0);

                if (localEffectsType[j] == kSteamFX)
                    fx_DrawFire(targetBitmap, localEffectsIndex[j], destRects[localEffectsDestination[j]].left, destRects[localEffectsDestination[j]].top - 30);

                if (localEffectsType[j] == kWaterFountain)
                    fx_DrawParticleHose(targetBitmap, localEffectsIndex[j], destRects[localEffectsDestination[j]].left + 29, destRects[localEffectsDestination[j]].top + 24);

                if (localEffectsType[j] == kLightningBoltX)
                {
                    tb_RenderLightning(targetBitmap, destCreatureRects[localEffectsLocation[j]].left, destCreatureRects[localEffectsLocation[j]].top, destCreatureRects[localEffectsLocation[j]].right, destCreatureRects[localEffectsLocation[j]].bottom, 65535, 40000, 40000, 4, true);
                    tb_RenderLightning(targetBitmap, destCreatureRects[localEffectsLocation[j]].right, destCreatureRects[localEffectsLocation[j]].top, destCreatureRects[localEffectsLocation[j]].left, destCreatureRects[localEffectsLocation[j]].bottom, 65535, 40000, 40000, 4, true);
                }

                if (localEffectsType[j] == kFireballX)
                    fx_DrawFireball(targetBitmap, fxFrames[kFireballX], localEffectsFrame[j], destRects[localEffectsDestination[j]].left, destRects[localEffectsDestination[j]].top);

                if (localEffectsType[j] == kFireballX2)
                    fx_DrawFireball(targetBitmap, fxFrames[kFireballX2], localEffectsFrame[j], cx, cy + 14);

                if (localEffectsType[j] == kFireblastX)
                    fx_Fireblast(targetBitmap, fxFrames[kFireblastX], localEffectsFrame[j], cx, cy);

                if (localEffectsType[j] == kCreatureSummonX)
                    fx_CreatureSummon(targetBitmap, fxFrames[kCreatureSummonX], localEffectsFrame[j], cx, cy);

                if (localEffectsType[j] == kSpatSwordX)
                    fx_SpatSword(targetBitmap, fxFrames[kSpatSwordX], localEffectsFrame[j], cx, cy);

                if (localEffectsType[j] == kSpatSwordX)
                    fx_SpatAxe(targetBitmap, fxFrames[kSpatSwordX], localEffectsFrame[j], cx, cy);

                if (localEffectsType[j] == kFBFieldX)
                    fx_FBField(targetBitmap, fxFrames[kFBFieldX], localEffectsFrame[j], cx, cy);

                if (localEffectsType[j] == kBrackenRootX)
                    fx_BrackenRoot(targetBitmap, fxFrames[kBrackenRootX], localEffectsFrame[j], cx, cy);

                if (localEffectsType[j] == kMMX)
                    fx_MagicMissile(targetBitmap, fxFrames[kMMX], localEffectsFrame[j], destRects[localEffectsDestination[j]].left, destRects[localEffectsDestination[j]].top);

                if (localEffectsType[j] == kMMX2)
                    fx_MagicMissile(targetBitmap, fxFrames[kMMX2], localEffectsFrame[j], cx, cy);

                if (localEffectsType[j] == kDMMX)
                    fx_DarkMagicMissile(targetBitmap, fxFrames[kMMX], localEffectsFrame[j], destRects[localEffectsDestination[j]].left, destRects[localEffectsDestination[j]].top);

                if (localEffectsType[j] == kDMMX2)
                    fx_DarkMagicMissile(targetBitmap, fxFrames[kMMX2], localEffectsFrame[j], cx, cy);

                if (localEffectsType[j] == kFireblast3X)
                    fx_Fireblast3(targetBitmap, fxFrames[kFireblast3X], localEffectsFrame[j], cx, cy);

                if (localEffectsType[j] == kFireblast4X)
                    fx_Fireblast4(targetBitmap, fxFrames[kFireblast4X], localEffectsFrame[j], cx, cy);

                if (localEffectsType[j] == kFireblast5X)
                    fx_Fireblast5(targetBitmap, fxFrames[kFireblast5X], localEffectsFrame[j], cx, cy);

                if (localEffectsType[j] == kMassHealX)
                    fx_MassHeal(targetBitmap, fxFrames[kMassHealX], localEffectsFrame[j], cx, cy + 15);

                if (localEffectsType[j] == kDomeX || localEffectsType[j] == kDome2X)
                    fx_Dome(targetBitmap, localEffectsType[j], fxFrames[localEffectsType[j]], localEffectsFrame[j], cx, cy);

                if (localEffectsType[j] == kExplosionX)
                    fx_Explosion(targetBitmap, fxFrames[kExplosionX], localEffectsFrame[j], cx, cy);

                if (localEffectsType[j] == kBuffStrX || localEffectsType[j] == kBuffAgiX || localEffectsType[j] == kBuffMindX || localEffectsType[j] == kBuffMRX || localEffectsType[j] == kBuffRDX || localEffectsType[j] == kParaFX)
                    fx_Buff(targetBitmap, localEffectsType[j], fxFrames[localEffectsType[j]], localEffectsFrame[j], cx, cy);

                if (localEffectsType[j] == kResX)
                    fx_Res(targetBitmap, fxFrames[kResX], localEffectsFrame[j], cx, cy);

                // Keep random draws ordered: function argument evaluation order varies by compiler.
                if (localEffectsType[j] == kLightningBoltReverse)
                {
                    const int horizontalOffset = tb_Rnd(0, 50) - 25;
                    const int verticalOffset = tb_Rnd(0, 50) - 25;
                    tb_RenderLightning(targetBitmap, cx, cy, destRects[localEffectsLocation[j]].left + 29 + horizontalOffset, destRects[localEffectsLocation[j]].top + 12 + verticalOffset, 65535, 40000, 40000, 4, true);
                }

                if (localEffectsType[j] == kLightningBolt)
                {
                    const int horizontalOffset = tb_Rnd(0, 50) - 25;
                    const int verticalOffset = tb_Rnd(0, 50) - 25;
                    tb_RenderLightning(targetBitmap, cx + horizontalOffset, cy + verticalOffset, destRects[localEffectsLocation[j]].left + 29, destRects[localEffectsLocation[j]].top + 12, 65535, 40000, 40000, 4, true);
                }

                if (localEffectsType[j] == kLightningFling)
                {
                    const int horizontalOffset = tb_Rnd(0, 50) - 25;
                    const int verticalOffset = tb_Rnd(0, 50) - 25;
                    tb_RenderLightning(targetBitmap, cx + horizontalOffset, cy + verticalOffset,
                                       destRects[localEffectsLocation[j]].left + 29,
                                       destRects[localEffectsLocation[j]].top + 12,
                                       65535,
                                       40000,
                                       40000,
                                       4,
                                       true);
                }

                if (localEffectsType[j] == kLightningFlingReverse)
                {
                    const int horizontalOffset = tb_Rnd(0, 50) - 25;
                    const int verticalOffset = tb_Rnd(0, 50) - 25;
                    tb_RenderLightning(targetBitmap, cx, cy,
                                       destRects[localEffectsLocation[j]].left + 29 + horizontalOffset,
                                       destRects[localEffectsLocation[j]].top + 12 + verticalOffset,
                                       65535,
                                       40000,
                                       40000,
                                       4,
                                       true);
                }

                if (localEffectsType[j] == kGreenLightning)
                {
                    const int horizontalOffset = tb_Rnd(0, 50) - 25;
                    const int verticalOffset = tb_Rnd(0, 50) - 25;
                    tb_RenderLightning(targetBitmap, cx + horizontalOffset, cy + verticalOffset,
                                       destRects[localEffectsLocation[j]].left + 29,
                                       destRects[localEffectsLocation[j]].top + 12,
                                       40000,
                                       65535,
                                       40000,
                                       4,
                                       true);
                }

                if (localEffectsType[j] == kGreenLightningReverse)
                {
                    const int horizontalOffset = tb_Rnd(0, 50) - 25;
                    const int verticalOffset = tb_Rnd(0, 50) - 25;
                    tb_RenderLightning(targetBitmap, cx, cy,
                                       destRects[localEffectsLocation[j]].left + 29 + horizontalOffset,
                                       destRects[localEffectsLocation[j]].top + 12 + verticalOffset,
                                       40000,
                                       65535,
                                       40000,
                                       4,
                                       true);
                }

                if (localEffectsType[j] == kLightningField)
                {
                    int cntRow, cntCol;

                    for (cntRow = -2; cntRow < 3; cntRow++)
                    {
                        for (cntCol = -2; cntCol < 3; cntCol++)
                        {
                            int tx = cx;
                            int ty = cy;

                            if ((cntRow == 2 || cntRow == -2) && (cntCol == 2 || cntCol == -2))
                            {
                                continue;
                            }

                            if (cntRow == 0 && cntCol == 0)
                            {
                                continue;
                            }

                            tx = tx + cntRow * (-32) + cntCol * (32);
                            ty = ty + cntRow * (-32) + cntCol * (-32) + 32;

                            {
                                const int horizontalOffset = tb_Rnd(0, 30) - 15;
                                const int verticalOffset = tb_Rnd(0, 30) - 15;
                                const int thickness = tb_Rnd(2, 4);
                                tb_RenderLightning(targetBitmap, cx, cy, tx + horizontalOffset, ty + verticalOffset, 65535, 40000, 40000, thickness, true);
                            }
                            {
                                const int horizontalOffset = tb_Rnd(0, 30) - 15;
                                const int verticalOffset = tb_Rnd(0, 30) - 15;
                                const int thickness = tb_Rnd(2, 4);
                                tb_RenderLightning(targetBitmap, cx, cy, tx + horizontalOffset, ty + verticalOffset, 65535, 40000, 65535, thickness, true);
                            }
                            {
                                const int horizontalOffset = tb_Rnd(0, 30) - 15;
                                const int verticalOffset = tb_Rnd(0, 30) - 15;
                                const int thickness = tb_Rnd(2, 4);
                                tb_RenderLightning(targetBitmap, cx, cy, tx + horizontalOffset, ty + verticalOffset, 65535, 40000, 40000, thickness, true);
                            }
                        }
                    }
                }
            }
        }
}

#ifdef __cplusplus
}
#endif
