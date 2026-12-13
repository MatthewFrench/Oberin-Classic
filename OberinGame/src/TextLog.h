#pragma once

#include "RuntimePaths.h"
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <time.h>

typedef struct TextLogBuffer
{
    char lines[1000];
    uint32_t lastFlush;
} TextLogBuffer;

// Keep pending lines on failure so a later flush can retry. Never create an
// empty log when a player quits with disk logging disabled.
static inline bool tl_Flush(TextLogBuffer* log, uint32_t now, time_t timestamp)
{
    if (!log->lines[0])
        return true;

    struct tm date;
#ifdef _WIN32
    if (localtime_s(&date, &timestamp) != 0)
#else
    if (!localtime_r(&timestamp, &date))
#endif
        return false;

    char path[64];
    if (!strftime(path, sizeof(path), "Oberin Logs/Log %Y-%m-%d", &date))
        return false;

    FILE* stream = rp_FOpen(path, "a", __func__);
    if (!stream)
        return false;

    const int result = fputs(log->lines, stream);
    if (fclose(stream) != 0 || result == EOF)
        return false;

    log->lines[0] = '\0';
    log->lastFlush = now;
    return true;
}

static inline bool tl_Append(TextLogBuffer* log, const char* message, uint32_t now, time_t timestamp)
{
    const size_t length = strlen(message);
    if (length == 0)
        return true;
    if (length > sizeof(log->lines) - 2)
        return false;

    size_t used = strlen(log->lines);
    // Each line needs space for both its newline and the terminating NUL.
    if (used + length + 2 > sizeof(log->lines))
    {
        if (!tl_Flush(log, now, timestamp))
            return false;
        used = 0;
    }
    memcpy(log->lines + used, message, length);
    log->lines[used + length] = '\n';
    log->lines[used + length + 1] = '\0';

    return (uint32_t)(now - log->lastFlush) < 90u * 60u || tl_Flush(log, now, timestamp);
}
