#ifndef CREATURE_SNAPSHOT_RUNTIME_H
#define CREATURE_SNAPSHOT_RUNTIME_H

#include "MissingFunctionality.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct CreatureSnapshotRuntimeConfig
{
    // Optional explicit roots for harness-driven runs.
    const char *runtimeDataRoot;
    const char *baselineRoot;
    const char *artifactRoot;
    const char *profilePath;

    // Override flags: -1 = default/env behavior, 0 = false, 1 = true
    int updateBaselines;
    int requirePictureAssets;
} CreatureSnapshotRuntimeConfig;

int crsnap_RunCreatureRuntimeSnapshotModeWithConfig(const CreatureSnapshotRuntimeConfig *config);

#ifdef __cplusplus
}
#endif

#endif
