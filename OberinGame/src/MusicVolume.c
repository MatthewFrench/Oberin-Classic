#include "MusicVolume.h"

// Keep every Oberin audio playback backend on the same 0-7 volume ladder so
// defaults, menu selections, sound effects, and music all scale identically.

enum
{
    kAudioAmplitudeMaximum = 255,
    kAudioAmplitudeMinimumAudible =
        (kAudioAmplitudeMaximum * 2 + 50) / 100,
};

//----------------------------------------------------------------------------------
int mv_GetAudioAmplitude(int volumeLevel)
//----------------------------------------------------------------------------------
{
    if (volumeLevel <= kAudioVolumeLevelMuted)
        return 0;

    if (volumeLevel >= kAudioVolumeLevelMaximum)
        return kAudioAmplitudeMaximum;

    const int span = kAudioAmplitudeMaximum - kAudioAmplitudeMinimumAudible;
    const int stepCount = kAudioVolumeLevelMaximum - kAudioVolumeLevelMinimumAudible;
    const int scaledOffset = (volumeLevel - kAudioVolumeLevelMinimumAudible) * span;

    return kAudioAmplitudeMinimumAudible + ((scaledOffset + (stepCount / 2)) / stepCount);
}

//----------------------------------------------------------------------------------
int mv_GetMusicAmplitude(int musicVolumeLevel)
//----------------------------------------------------------------------------------
{
    return mv_GetAudioAmplitude(musicVolumeLevel);
}
