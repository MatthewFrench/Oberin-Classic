#include "Async Sound.h"
#include "MusicVolume.h"

#ifdef __cplusplus
extern "C" {
#endif

#pragma mark Constants

#define kMaximumSoundChannels 8
#define kMaximumCachedMusicTrackId 32
#define kMaximumCachedSoundResourceId 10000

#pragma mark Globals

extern short MusicVolume;
extern short SoundVolume;
extern short SpeechVolume;
extern FSSpec AppFSSpec;
extern int gMusicVolume;

int gSoundVolume;
// short                            MusicVolume;
// short                            SoundVolume;
// short                            SpeechVolume;

SndListHandle theMusicSnd;
SndChannelPtr gMusicChannel;
SndListHandle theSound[kMaximumSoundChannels];
SndChannelPtr gSoundChannelArray[kMaximumSoundChannels];
Boolean gSoundChannelPlaying[kMaximumSoundChannels];
short gSoundPriority[kMaximumSoundChannels];
static short gPreparedMusicTrackId = 0;
static SndListHandle gPreparedMusicTrackHandle = NULL;
static Boolean gPreparedMusicTrackHandleOwnedByCache = false;
static Boolean gPreparedMusicPlaybackPrimed = false;
static short gPreparedMusicPlaybackTrackId = 0;
static SndListHandle gCachedMusicTrackHandles[kMaximumCachedMusicTrackId + 1] = {NULL};
static SndListHandle gPreparedSoundEffectHandles[kMaximumCachedSoundResourceId] = {NULL};

int soundList[kMaxSoundFX][kMaxSoundTypes];

void SoundIsFinishedCallBack(SndChannelPtr theSoundChannel, SndCommand *infoRecord);
static OSErr OpenMusicTrack(short id, short* outRefNum);
static void DisposePreparedMusicTrack(void);
static void DisposeCachedMusicTracks(void);
static void DisposePreparedSoundEffectCache(void);
static SndListHandle GetPreparedSoundEffectResource(short id);
static Boolean SoundHandleBenefitsFromNormalization(SndListHandle sndHandle);

//----------------------------------------------------------------------------------
static OSErr OpenMusicTrack(short id, short* outRefNum)
//----------------------------------------------------------------------------------
{
    if (!outRefNum || id < 1)
        return paramErr;

    const char* templates[] = {
        "Oberin Sounds:music %d",
        "Oberin Sounds:music %d.aif",
        "Oberin Sounds:music %d.aifc",
        "Oberin Sounds:music %d.aiff",
        "Oberin Sounds:music %d.mp3",
        "Oberin Sounds:music_%02d.aif",
        "Oberin Sounds:music_%02d.aifc",
        "Oberin Sounds:music_%02d.aiff",
        "Oberin Sounds:music_%02d.mp3",
    };

    char path[256];
    OSErr err = fnfErr;
    FSSpec musicSpec;
    *outRefNum = -1;

    for (size_t i = 0; i < sizeof(templates) / sizeof(templates[0]); ++i)
    {
        snprintf(path, sizeof(path), templates[i], id);

        err = FSMakeFSSpec(AppFSSpec.vRefNum, 0, path, &musicSpec);
        if (err != noErr)
            continue;

        err = FSpOpenDF(&musicSpec, fsRdPerm, outRefNum);
        if (err == noErr)
            return noErr;
    }

    return err;
}

//----------------------------------------------------------------------------------
static void DisposePreparedMusicTrack(void)
//----------------------------------------------------------------------------------
{
    if (gPreparedMusicTrackHandle != NULL && !gPreparedMusicTrackHandleOwnedByCache)
    {
        DisposeHandle((Handle)gPreparedMusicTrackHandle);
    }

    gPreparedMusicTrackHandle = NULL;
    gPreparedMusicTrackId = 0;
    gPreparedMusicTrackHandleOwnedByCache = false;
}

//----------------------------------------------------------------------------------
static void DisposeCachedMusicTracks(void)
//----------------------------------------------------------------------------------
{
    short trackId;

    for (trackId = 0; trackId <= kMaximumCachedMusicTrackId; ++trackId)
    {
        if (gCachedMusicTrackHandles[trackId] != NULL)
        {
            DisposeHandle((Handle)gCachedMusicTrackHandles[trackId]);
            gCachedMusicTrackHandles[trackId] = NULL;
        }
    }
}

//----------------------------------------------------------------------------------
static void DisposePreparedSoundEffectCache(void)
//----------------------------------------------------------------------------------
{
    int soundId;

    for (soundId = 0; soundId < kMaximumCachedSoundResourceId; ++soundId)
    {
        if (gPreparedSoundEffectHandles[soundId] != NULL)
        {
            DisposeHandle((Handle)gPreparedSoundEffectHandles[soundId]);
            gPreparedSoundEffectHandles[soundId] = NULL;
        }
    }
}

//----------------------------------------------------------------------------------
static Boolean SoundHandleBenefitsFromNormalization(SndListHandle sndHandle)
//----------------------------------------------------------------------------------
{
    Pomme::Sound::SampledSoundInfo info = {};

    if (!sndHandle || !*sndHandle)
        return false;

    Pomme::Sound::GetSoundInfoFromSndResource((Handle)sndHandle, info);

    return info.isCompressed || (info.codecBitDepth > 8 && info.bigEndian != kIsBigEndianNative);
}

//----------------------------------------------------------------------------------
static SndListHandle GetPreparedSoundEffectResource(short id)
//----------------------------------------------------------------------------------
{
    SndListHandle originalHandle;
    Handle clonedHandle;
    Size handleSize;
    long offsetToHeader = 0;
    OSErr err;

    if (id < 0 || id >= kMaximumCachedSoundResourceId)
        return (SndListHandle)GetResource('snd ', id);

    if (gPreparedSoundEffectHandles[id] != NULL && *gPreparedSoundEffectHandles[id] != NULL)
        return gPreparedSoundEffectHandles[id];

    originalHandle = (SndListHandle)GetResource('snd ', id);
    if (originalHandle == NULL || *originalHandle == NULL)
        return NULL;

    if (!SoundHandleBenefitsFromNormalization(originalHandle))
        return originalHandle;

    handleSize = GetHandleSize((Handle)originalHandle);
    clonedHandle = NULL;
    err = PtrToHand(*originalHandle, &clonedHandle, handleSize);
    if (err != noErr || clonedHandle == NULL)
        return originalHandle;

    try
    {
        Pomme_DecompressSoundResource((SndListHandle*)&clonedHandle, &offsetToHeader);
    }
    catch (const std::exception& e)
    {
        printf("GetPreparedSoundEffectResource: normalize failed for sound %d: %s\n", id, e.what());
        DisposeHandle(clonedHandle);
        return originalHandle;
    }

    gPreparedSoundEffectHandles[id] = (SndListHandle)clonedHandle;
    return gPreparedSoundEffectHandles[id];
}

//----------------------------------------------------------------------------------
OSErr PrimeAsyncMusicTrackPlayback(short id)
//----------------------------------------------------------------------------------
{
    OSErr err;
    SndCommand soundCommand = {};

    if (id < 1)
        return paramErr;

    if (gPreparedMusicTrackId != id || !gPreparedMusicTrackHandle || !*gPreparedMusicTrackHandle)
        return paramErr;

    if (gPreparedMusicPlaybackPrimed && gMusicChannel && gPreparedMusicPlaybackTrackId == id)
        return noErr;

    if (gMusicChannel)
    {
        StopAsyncLoop();
    }

    err = SndNewChannel(&gMusicChannel, sampledSynth, 0, NULL);
    if (err != noErr || gMusicChannel == NULL)
    {
        gMusicChannel = NULL;
        gPreparedMusicPlaybackPrimed = false;
        gPreparedMusicPlaybackTrackId = 0;
        return err != noErr ? err : badChannel;
    }

    // Keep the prewarm inaudible while forcing decode/setup ahead of reveal.
    soundCommand.cmd = volumeCmd;
    soundCommand.param2 = 0;
    SndDoImmediate(gMusicChannel, &soundCommand);

    err = SndPlay(gMusicChannel, gPreparedMusicTrackHandle, true);
    if (err != noErr)
    {
        StopAsyncLoop();
        gPreparedMusicPlaybackPrimed = false;
        gPreparedMusicPlaybackTrackId = 0;
        return err;
    }

    soundCommand.cmd = pommeSetLoopCmd;
    soundCommand.param1 = 1;
    SndDoImmediate(gMusicChannel, &soundCommand);

    soundCommand.cmd = pommePausePlaybackCmd;
    soundCommand.param1 = 0;
    soundCommand.param2 = 0;
    SndDoImmediate(gMusicChannel, &soundCommand);

    gPreparedMusicPlaybackPrimed = true;
    gPreparedMusicPlaybackTrackId = id;
    return noErr;
}

//----------------------------------------------------------------------------------
OSErr PrepareAsyncMusicTrack(short id)
//----------------------------------------------------------------------------------
{
    OSErr err;
    short musicRefNum = -1;

    if (id < 1)
        return paramErr;

    if (gPreparedMusicTrackId == id && gPreparedMusicTrackHandle && *gPreparedMusicTrackHandle)
        return noErr;

    DisposePreparedMusicTrack();

    if (id <= kMaximumCachedMusicTrackId
        && gCachedMusicTrackHandles[id] != NULL
        && *gCachedMusicTrackHandles[id] != NULL)
    {
        gPreparedMusicTrackHandle = gCachedMusicTrackHandles[id];
        gPreparedMusicTrackId = id;
        gPreparedMusicTrackHandleOwnedByCache = true;
        return noErr;
    }

    err = OpenMusicTrack(id, &musicRefNum);
    if (err != noErr)
    {
        return err;
    }

    gPreparedMusicTrackHandle = Pomme_SndLoadFileAsResource(musicRefNum);
    FSClose(musicRefNum);

    if (!gPreparedMusicTrackHandle || !*gPreparedMusicTrackHandle)
    {
        DisposePreparedMusicTrack();
        return badFileFormat;
    }

    if (id <= kMaximumCachedMusicTrackId)
    {
        gCachedMusicTrackHandles[id] = gPreparedMusicTrackHandle;
        gPreparedMusicTrackHandleOwnedByCache = true;
    }

    gPreparedMusicTrackId = id;
    return noErr;
}

//----------------------------------------------------------------------------------
void StopAsyncLoop(void)
//----------------------------------------------------------------------------------

{
    if (gMusicChannel != NULL)
    {
        SndStopFilePlay(gMusicChannel, true);
        SndDisposeChannel(gMusicChannel, true);
        gMusicChannel = NULL;
    }
    gPreparedMusicPlaybackPrimed = false;
    gPreparedMusicPlaybackTrackId = 0;
}

//----------------------------------------------------------------------------------
Boolean IsMusicPlaying(void)
//----------------------------------------------------------------------------------

{
    if (gMusicChannel == NULL)
        return false;

    SCStatus status;
    OSErr err = SndChannelStatus(gMusicChannel, sizeof(status), &status);
    if (err != noErr)
        return false;

    return status.scChannelBusy && !status.scChannelPaused;
}

//----------------------------------------------------------------------------------
void SetMusicAmp(void)
//----------------------------------------------------------------------------------

{
    if (gMusicChannel == NULL)
        return;

    int volume = mv_GetMusicAmplitude(gMusicVolume);
    if (volume < 0)
        volume = 0;
    if (volume > 255)
        volume = 255;

    SndCommand soundCommand = {};
    soundCommand.cmd = volumeCmd;
    soundCommand.param2 = (volume * 65536) + volume;
    SndDoImmediate(gMusicChannel, &soundCommand);
}

//----------------------------------------------------------------------------------
OSErr PlayAsyncLoop(short id)
//----------------------------------------------------------------------------------

{
    OSErr err;
    SndCommand soundCommand = {};
    const Boolean usePrimedPlayback =
        gPreparedMusicPlaybackPrimed
        && gMusicChannel != NULL
        && gPreparedMusicPlaybackTrackId == id;

    if (gMusicVolume == 0)
    {
        StopAsyncLoop();
        return noErr;
    }

    if (id < 1)
        return paramErr;

    err = PrepareAsyncMusicTrack(id);
    if (err != noErr)
    {
        printf("PlayAsyncLoop: Unable to prepare music track %d (error %d)\n", id, err);
        return err;
    }

    if (!usePrimedPlayback)
    {
        StopAsyncLoop();

        err = SndNewChannel(&gMusicChannel, sampledSynth, 0, NULL);
        if (err != noErr || gMusicChannel == NULL)
        {
            printf("PlayAsyncLoop: SndNewChannel failed with error %d\n", err);
            gMusicChannel = NULL;
            return err != noErr ? err : badChannel;
        }

        // Use preloaded sound resource directly so the expensive decode/load does not
        // happen in the same frame as the splash-to-client reveal choreography.
        err = SndPlay(gMusicChannel, gPreparedMusicTrackHandle, true);
        if (err != noErr)
        {
            printf("PlayAsyncLoop: SndPlay failed for track %d with error %d\n", id, err);
            StopAsyncLoop();
            return err;
        }

        // Let tracks finish naturally so Shell.c can rotate through the music
        // catalog evenly instead of looping one song forever.
        soundCommand.cmd = pommeSetLoopCmd;
        soundCommand.param1 = 0;
        SndDoImmediate(gMusicChannel, &soundCommand);
    }
    else
    {
        soundCommand.cmd = pommeResumePlaybackCmd;
        soundCommand.param1 = 0;
        soundCommand.param2 = 0;
        err = SndDoImmediate(gMusicChannel, &soundCommand);
        if (err != noErr)
        {
            printf("PlayAsyncLoop: Resume failed for track %d with error %d\n", id, err);
            StopAsyncLoop();
            return err;
        }
    }

    gPreparedMusicPlaybackPrimed = false;
    gPreparedMusicPlaybackTrackId = 0;
    SetMusicAmp();
    return noErr;
}

//----------------------------------------------------------------------------------
void InitializeAsyncSoundPlayer(void)
//----------------------------------------------------------------------------------

{
    short i;
    short j;
    OSErr err;
    SndChannelPtr newChannel;

    for (i = 0; i < kMaximumSoundChannels; i++)
    {
        gSoundChannelPlaying[i] = false;
        gSoundPriority[i] = 0;
        theSound[i] = NULL;
        newChannel = NULL;
        // CRITICAL FIX: Use sampledSynth (5) instead of 0 for synthesizer type
        // POMME's SndNewChannel only supports sampledSynth, passing 0 caused error -4 (unimpErr)
        // This resulted in NULL sound channels, causing crashes in PlayAsyncSound->SndDoImmediate
        // when GetChannelImpl tried to dereference chan->channelImpl on NULL channels
        err = SndNewChannel(&newChannel, 5 /* sampledSynth */, 0, NewSndCallBackUPP(SoundIsFinishedCallBack));
        gSoundChannelArray[i] = newChannel;
        
        if (err != noErr) {
            printf("InitializeAsyncSoundPlayer: SndNewChannel[%d] failed with error %d\n", i, err);
        }
    }

    for (i = 0; i < kMaxSoundFX; i++)
        for (j = 0; j < kMaxSoundTypes; j++)
            soundList[i][j] = 0;

    soundList[kWolfHowl][0] = 128;
    soundList[kWolfHowl][1] = 133;

    soundList[kWolfAttack][0] = 129;
    soundList[kWolfAttack][1] = 130;
    soundList[kWolfAttack][2] = 131;

    soundList[kSeagull][0] = 132;

    soundList[kDragonGrowl][0] = 138;
    soundList[kDragonGrowl][1] = 139;
    soundList[kDragonGrowl][2] = 140;

    soundList[kDragonAttack][0] = 145;
    soundList[kDragonAttack][1] = 146;
    soundList[kDragonAttack][2] = 147;

    soundList[kSlugAttack][0] = 148;
    soundList[kSlugAttack][1] = 149;
    soundList[kSlugAttack][2] = 150;

    soundList[kSheepSound][0] = 134;
    soundList[kSheepSound][1] = 135;

    soundList[kSheepAttack][0] = 134;

    soundList[kHarpieAttack][0] = 136;
    soundList[kHarpieAttack][1] = 137;

    soundList[kWoodChop][0] = 142;
    soundList[kWoodChop][1] = 143;
    soundList[kWoodChop][2] = 144;

    soundList[kArrowSnd][0] = 166;
    soundList[kArrowSnd][1] = 167;
    soundList[kArrowSnd][2] = 168;

    soundList[kMetalMetalSnd][0] = 169;
    soundList[kMetalMetalSnd][1] = 170;
    soundList[kMetalMetalSnd][2] = 171;
    soundList[kMetalMetalSnd][3] = 172;

    soundList[kMetalNonMetalSnd][0] = 173;
    soundList[kMetalNonMetalSnd][1] = 174;
    soundList[kMetalNonMetalSnd][2] = 175;
    soundList[kMetalNonMetalSnd][3] = 176;

    soundList[kMetalMetalCritSnd][0] = 251;
    soundList[kMetalMetalCritSnd][1] = 252;
    soundList[kMetalMetalCritSnd][2] = 253;
    soundList[kMetalMetalCritSnd][3] = 254;

    soundList[kMetalNonMetalCritSnd][0] = 241;
    soundList[kMetalNonMetalCritSnd][1] = 242;
    soundList[kMetalNonMetalCritSnd][2] = 243;
    soundList[kMetalNonMetalCritSnd][3] = 244;

    soundList[kMissedSnd][0] = 120;
    soundList[kMissedSnd][1] = 121;
    soundList[kMissedSnd][2] = 122;
    soundList[kMissedSnd][3] = 123;

    soundList[kGooeyAttack][0] = 125;
    soundList[kGooeyAttack][1] = 126;
    soundList[kGooeyAttack][2] = 127;

    soundList[kBlinkHoundAttack][0] = 237;
    soundList[kBlinkHoundAttack][1] = 238;
    soundList[kBlinkHoundAttack][2] = 239;

    soundList[kNonMetalSnd][0] = 177;
    soundList[kNonMetalSnd][1] = 178;
    soundList[kNonMetalSnd][2] = 179;
    soundList[kNonMetalSnd][3] = 180;

    soundList[kBoltSnd][0] = 181;

    soundList[kExplosionSnd][0] = 182;

    soundList[kGaspSnd][0] = 183;

    soundList[kMineSnd][0] = 184;
    soundList[kMineSnd][1] = 185;
    soundList[kMineSnd][2] = 186;

    soundList[kWoodworkingSnd][0] = 187;

    soundList[kBlacksmithySnd][0] = 188;
    soundList[kBlacksmithySnd][1] = 189;
    soundList[kBlacksmithySnd][2] = 190;

    soundList[kRatSqueak][0] = 191;
    soundList[kRatSqueak][1] = 192;
    soundList[kRatSqueak][2] = 193;

    soundList[kRatAttack][0] = 194;
    soundList[kRatAttack][1] = 195;
    soundList[kRatAttack][2] = 196;

    soundList[kLizardSnd][0] = 197;
    soundList[kLizardSnd][1] = 198;
    soundList[kLizardSnd][2] = 199;

    soundList[kSpiderAttackSnd][0] = 202;
    soundList[kSpiderAttackSnd][1] = 203;
    soundList[kSpiderAttackSnd][2] = 204;

    soundList[kSnailAttackSnd][0] = 205;
    soundList[kSnailAttackSnd][1] = 206;
    soundList[kSnailAttackSnd][2] = 207;

    soundList[kTrollSnd][0] = 208;
    soundList[kTrollSnd][1] = 209;
    soundList[kTrollSnd][2] = 210;

    soundList[kGiantSnd][0] = 211;
    soundList[kGiantSnd][1] = 212;
    soundList[kGiantSnd][2] = 213;

    soundList[kZombieSnd][0] = 214;
    soundList[kZombieSnd][1] = 215;

    soundList[kBluntAttackSnd][0] = 216;
    soundList[kBluntAttackSnd][1] = 217;
    soundList[kBluntAttackSnd][2] = 218;

    soundList[kAntAttackSnd][0] = 219;
    soundList[kAntAttackSnd][1] = 220;
    soundList[kAntAttackSnd][2] = 221;

    soundList[kSerpentAttackSnd][0] = 222;
    soundList[kSerpentAttackSnd][1] = 223;
    soundList[kSerpentAttackSnd][2] = 224;

    soundList[kZombieAttackSnd][0] = 178;
    soundList[kZombieAttackSnd][1] = 179;
    soundList[kZombieAttackSnd][2] = 180;

    soundList[kThunderSnd][0] = 181;

    soundList[kBatAttackSnd][0] = 228;
    soundList[kBatAttackSnd][1] = 229;
    soundList[kBatAttackSnd][2] = 227;

    soundList[kQueenAntAttackSnd][0] = 231;
    soundList[kQueenAntAttackSnd][1] = 232;

    soundList[kSnakeAttackSnd][0] = 234;
    soundList[kSnakeAttackSnd][1] = 235;

    soundList[kSnakeSnd][0] = 233;

    soundList[kScreamSnd][0] = 226;

    soundList[kBeepSnd][0] = 999;

    soundList[kFanfareSnd][0] = 250;

    soundList[kDracoAttackSnd][0] = 302;
    soundList[kDracoAttackSnd][1] = 303;
    soundList[kDracoAttackSnd][2] = 304;

    soundList[kDracoGrowlSnd][0] = 305;

    soundList[kTuskerAttackSnd][0] = 306;
    soundList[kTuskerAttackSnd][1] = 307;
    soundList[kTuskerAttackSnd][2] = 308;

    soundList[kFemaleGaspSnd][0] = 309;

    soundList[kSkillLevelSnd][0] = 236;

    soundList[kFireballSnd][0] = 310;

    soundList[kNonMetalCritSnd][0] = 311;
    soundList[kNonMetalCritSnd][1] = 312;
    soundList[kNonMetalCritSnd][2] = 313;
    soundList[kNonMetalCritSnd][3] = 314;

    soundList[kFluteSnd][0] = 317;
    soundList[kFluteSnd][1] = 318;
    soundList[kFluteSnd][2] = 319;
    soundList[kFluteSnd][3] = 320;

    soundList[kLichLaughSnd][0] = 321;
    soundList[kLichLaughSnd][1] = 322;
    soundList[kLichLaughSnd][2] = 323;

    soundList[kLockPickSnd][0] = 324;

    soundList[kLevelUpSnd][0] = 315;

    soundList[kMirithHornSnd][0] = 325;

    soundList[kLionAttackSnd][0] = 326;
    soundList[kLionAttackSnd][1] = 327;
    soundList[kLionAttackSnd][2] = 328;

    soundList[kDragonFlightSnd][0] = 316;

    soundList[kGolemAttackSnd][0] = 329;
    soundList[kGolemAttackSnd][1] = 330;
    soundList[kGolemAttackSnd][2] = 331;

    soundList[kDiceRollSnd][0] = 332;

    soundList[kPixieAttackSnd][0] = 333;
    soundList[kPixieAttackSnd][1] = 334;
    soundList[kPixieAttackSnd][2] = 335;

    soundList[kWaterDripSnd][0] = 336;
    soundList[kWaterDripSnd][1] = 337;
    soundList[kWaterDripSnd][2] = 338;

    soundList[kBearAttackSnd][0] = 339;
    soundList[kBearAttackSnd][1] = 340;
    soundList[kBearAttackSnd][2] = 341;

    soundList[kArrowCritSnd][0] = 342;
    soundList[kArrowCritSnd][1] = 343;
    soundList[kArrowCritSnd][2] = 344;

    soundList[kSharkAttackSnd][0] = 345;
    soundList[kSharkAttackSnd][1] = 346;
    soundList[kSharkAttackSnd][2] = 347;

    soundList[kSharkSnd][0] = 348;

    soundList[kCatAttackSnd][0] = 349;

    soundList[kCatMeowSnd][0] = 350;
    soundList[kCatMeowSnd][1] = 351;

    soundList[kWraithAttackSnd][0] = 352;

    soundList[kDisoBlastSnd][0] = 353;
}

//----------------------------------------------------------------------------------
OSErr PlayAsyncSound(int id)
//----------------------------------------------------------------------------------

{

    short i;
    short channelToUse = -1;
    OSErr err = noErr;
    short priority = 0;
    // SndCommand               sCommand;
    int volume;

#ifdef _SERVERONLY
    return noErr;
#endif

    if (gSoundVolume == 0)
        return noErr;

    for (i = 0; i < kMaximumSoundChannels; i++)
        if (gSoundChannelPlaying[i] == false)
            channelToUse = i;

    if (channelToUse != -1)
    {
        volume = mv_GetAudioAmplitude(gSoundVolume);

        if (theSound[channelToUse] != NULL)
            HUnlock((Handle)theSound[channelToUse]);

        extern short theSoundRes;
        SndListHandle tempSound = NULL;
        if (theSoundRes == -1) {
            tempSound = NULL;
        } else {
            try {
                tempSound = GetPreparedSoundEffectResource((short)id);
            } catch (const std::exception& e) {
                printf("PlayAsyncSound: GetResource threw exception: %s\n", e.what());
                tempSound = NULL;
            }
        }
        
        theSound[channelToUse] = tempSound;
        
        // If resource not found, GetResource returns NULL
        if (theSound[channelToUse] == NULL) {
            printf("Sound resource %d not found\n", id);
        }

        if (theSound[channelToUse] != NULL)
        {
            SndChannelPtr newChannel = NULL;
            HLock((Handle)theSound[channelToUse]);
            newChannel = gSoundChannelArray[channelToUse];

            if (err == noErr)
            {
                err = SndPlay(newChannel, theSound[channelToUse], true);

                if (err == noErr)
                {
                    SndCommand soundCommand;

                    soundCommand.cmd = volumeCmd;
                    soundCommand.param2 = (volume * 65536) + volume;
                    SndDoImmediate(newChannel, &soundCommand);

                    gSoundChannelPlaying[channelToUse] = true;
                    gSoundPriority[channelToUse] = priority;
                    soundCommand.cmd = callBackCmd;
                    soundCommand.param2 = channelToUse;
                    err = SndDoCommand(newChannel, &soundCommand, false);
                }
            }
        }
    }

    return err;
}

//----------------------------------------------------------------------------------
void SoundIsFinishedCallBack(SndChannelPtr theSoundChannel, SndCommand *infoRecord)
//----------------------------------------------------------------------------------

{
    short channelIndex = (short)infoRecord->param2;
    if (channelIndex >= 0 && channelIndex < kMaximumSoundChannels)
        gSoundChannelPlaying[channelIndex] = false;
}

//----------------------------------------------------------------------------------
short HowManySoundsArePlaying(void)
//----------------------------------------------------------------------------------
// Counts how many sound channels are currently playing
// Uses SndChannelStatus to poll actual playback state instead of relying on
// unimplemented callback system. Updates gSoundChannelPlaying[] flags accordingly.
{
    short numSoundsPlaying = 0;
    short i;

    for (i = 0; i < kMaximumSoundChannels; i++)
    {
        // Poll actual channel status from POMME/SDL
        if (gSoundChannelArray[i] != NULL)
        {
            SCStatus status;
            OSErr err = SndChannelStatus(gSoundChannelArray[i], sizeof(status), &status);
            if (err == noErr)
            {
                // Update playing flag based on actual busy state
                gSoundChannelPlaying[i] = status.scChannelBusy;
                if (status.scChannelBusy)
                {
                    numSoundsPlaying += 1;
                }
            }
            else
            {
                // Error getting status - assume not playing
                gSoundChannelPlaying[i] = false;
            }
        }
        else
        {
            gSoundChannelPlaying[i] = false;
        }
    }

    return numSoundsPlaying;
}

//----------------------------------------------------------------------------------
void CleanUpSounds(Boolean stopImmediately)
//----------------------------------------------------------------------------------

{
    short i;

    StopAsyncLoop();
    DisposePreparedMusicTrack();
    DisposeCachedMusicTracks();
    DisposePreparedSoundEffectCache();

    for (i = 0; i < kMaximumSoundChannels; i++)
    {
        if (gSoundChannelArray[i] != NULL)
        {
            SndDisposeChannel(gSoundChannelArray[i], stopImmediately);
            gSoundChannelArray[i] = NULL;
        }
    }
}

#ifdef __cplusplus
}
#endif
