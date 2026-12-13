#ifndef OBERIN_PASSWORD_INPUT_H
#define OBERIN_PASSWORD_INPUT_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct OberinPasswordInputResult
{
    int changed;
    int truncated;
    int invalidUtf8;
} OberinPasswordInputResult;

// Append complete UTF-8 codepoints within the shared password byte limit.
// ASCII controls are filtered as in the historical clipboard path. Invalid
// UTF-8 rejects the entire incoming text without changing the password.
OberinPasswordInputResult opi_AppendUtf8(char* password, size_t capacity, const char* text);
int opi_BackspaceUtf8(char* password, size_t capacity);
size_t opi_CountCodepoints(const char* password, size_t capacity);

#ifdef __cplusplus
}
#endif

#endif
