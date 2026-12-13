#ifndef OBERIN_SELECTED_SERVER_STATE_H
#define OBERIN_SELECTED_SERVER_STATE_H

#include <stddef.h>
#include <stdint.h>

#ifndef TBoolean
typedef int TBoolean;
#endif

#ifndef kStringLength
#define kStringLength 128
#endif

#ifdef __cplusplus
extern "C" {
#endif

typedef struct SelectedServerState
{
    // Keep runtime bridge/storage layout stable even in translation units where
    // legacy headers remap TBoolean to a smaller platform type.
    int32_t isCustom;
    char selectedServerId[kStringLength];
    char customConnectionText[kStringLength];
} SelectedServerState;

// Semantic runtime setters notify this callback after real user/runtime-driven
// state changes. Bootstrap/persistence adapters intentionally do not, so prefs
// loads can seed the authoritative state without immediately rewriting storage.
typedef void (*SelectedServerStateDidChangeCallback)(const SelectedServerState *state);

void ss_SetSelectedServerState(TBoolean isCustom,
                               const char *selectedServerId,
                               const char *customConnectionText);
void ss_GetSelectedServerState(SelectedServerState *outState);
TBoolean ss_SelectedServerStateEquals(const SelectedServerState *left, const SelectedServerState *right);
void ss_SetSelectedServerStateDidChangeCallback(SelectedServerStateDidChangeCallback callback);

// Persistence/bootstrap adapters intentionally stay flat and dumb. The runtime
// model owns the semantic invariants, while prefs/localStorage remain load/save
// boundaries that can bridge old flat payloads into the runtime-owned shape.
void ss_ApplyPersistedSelectedServerState(TBoolean isCustom,
                                         const char *selectedServerId,
                                         const char *customConnectionText);
void ss_CopyPersistedSelectedServerState(int32_t *outIsCustom,
                                         char *outSelectedServerId,
                                         size_t selectedServerIdSize,
                                         char *outCustomConnectionText,
                                         size_t customConnectionTextSize);


#ifdef __cplusplus
}
#endif

#endif
