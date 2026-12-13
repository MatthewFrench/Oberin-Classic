#pragma once

#include <stdint.h>

// TickCount is a wrapping 32-bit clock at 60 Hz. Compare elapsed time,
// since subtracting a lifetime from a young server's clock wraps the cutoff.
static inline bool cr_SpeechExpired(uint32_t now, uint32_t spoken)
{
    return spoken != 0 && (uint32_t)(now - spoken) > 8u * 60u;
}

static inline bool cr_RecentTrainingSuccess(uint32_t now, uint32_t gained)
{
    return (uint32_t)(now - gained) < 10u * 60u * 60u;
}
