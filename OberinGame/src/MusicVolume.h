#pragma once

#ifndef _MUSIC_VOLUME_
#define _MUSIC_VOLUME_

#ifdef __cplusplus
extern "C" {
#endif

enum
{
    kAudioVolumeLevelMuted = 0,
    kAudioVolumeLevelMinimumAudible = 1,
    kAudioVolumeLevelDefault = 3,
    kAudioVolumeLevelMaximum = 7,
};

int mv_GetAudioAmplitude(int volumeLevel);
int mv_GetMusicAmplitude(int musicVolumeLevel);

#ifdef __cplusplus
}
#endif

#endif
