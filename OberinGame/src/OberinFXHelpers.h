#ifndef OBERIN_FX_HELPERS_H
#define OBERIN_FX_HELPERS_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Shared helpers for FX packet decoding and 16-bit RGB channel math.
 * Keep these routines tiny and side-effect free so they can be covered
 * by isolated Oberin tests without bootstrapping full client state.
 */
static inline uint16_t oberin_DecodeFxIdFromBytes(uint16_t highByte, uint16_t lowByte)
{
    return (uint16_t)(((highByte & 0x00FFu) << 8) | (lowByte & 0x00FFu));
}

static inline unsigned int oberin_ClampToMacRgb16(unsigned int channel)
{
    if (channel > 65535u)
    {
        return 65535u;
    }
    return channel;
}

#ifdef __cplusplus
}
#endif

#endif
