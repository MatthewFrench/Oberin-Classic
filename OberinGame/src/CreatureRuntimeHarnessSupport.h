#ifndef CREATURE_RUNTIME_HARNESS_SUPPORT_H
#define CREATURE_RUNTIME_HARNESS_SUPPORT_H

#ifdef __cplusplus
extern "C" {
#endif

// Initialize harness-only global state required by Graphics.c so snapshot
// rendering can run without full client bootstrap.
void crh_InitializeCreatureRuntimeHarnessState(void);

#ifdef __cplusplus
}
#endif

#endif
