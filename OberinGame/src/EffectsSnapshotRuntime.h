#ifndef EFFECTS_SNAPSHOT_RUNTIME_H
#define EFFECTS_SNAPSHOT_RUNTIME_H

#include "MissingFunctionality.h"
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct FxSnapshotRuntimeConfig
{
    // Optional explicit roots for harness-driven runs.
    // If nullptr/empty, runtime falls back to existing env/marker behavior.
    const char *runtimeDataRoot;
    const char *baselineRoot;
    const char *artifactRoot;
    const char *profilePath;

    // Override flags: -1 = use default/env behavior, 0 = false, 1 = true
    int updateBaselines;
    int requirePictureAssets;
    int exportReviewArtifacts;

    // Optional review-mode exposure scale in percent (for example 135 = 1.35x).
    // <= 0 keeps runtime default.
    int reviewExposurePercent;

    // Optional runtime background preset for FX rendering.
    // Empty/null keeps runtime default.
    const char *backgroundPreset;

    // Override whether exported runtime frames keep an opaque background:
    // -1 = use preset default, 0 = transparent background pixels, 1 = opaque.
    int opaqueBackgroundOutput;
} FxSnapshotRuntimeConfig;

typedef struct FxRuntimeCursorSnapshotCase
{
    short cursorID;
    const char *name;
} FxRuntimeCursorSnapshotCase;

size_t fxsnap_GetRuntimeCursorSnapshotCaseCount(void);
Boolean fxsnap_GetRuntimeCursorSnapshotCase(size_t index, FxRuntimeCursorSnapshotCase *outCase);

TBoolean fxsnap_ShouldRunClientRuntimeSnapshotMode(void);
int fxsnap_RunClientRuntimeSnapshotMode(void);
int fxsnap_RunClientRuntimeSnapshotModeWithConfig(const FxSnapshotRuntimeConfig *config);
int fxsnap_RunRuntimeCompatibilityContracts(void);
int fxsnap_RunCursorSnapshotModeWithConfig(const FxSnapshotRuntimeConfig *config);

#ifdef __cplusplus
}
#endif

#endif
