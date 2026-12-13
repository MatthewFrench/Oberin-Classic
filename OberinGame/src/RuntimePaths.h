#ifndef OBERIN_RUNTIME_PATHS_H
#define OBERIN_RUNTIME_PATHS_H

#include <stddef.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct RuntimePathResolutionInfo
{
    int redirected;
    int legacyFallback;
} RuntimePathResolutionInfo;

// Resolve a requested path for fopen-style operations.
// Returns 1 on success and writes the chosen filesystem path into resolvedPath.
// Returns 0 when resolution fails (for example, invalid arguments).
int rp_ResolvePathForOpen(const char* requestedPath,
                          const char* mode,
                          char* resolvedPath,
                          size_t resolvedPathSize,
                          RuntimePathResolutionInfo* info);

// Prepares the server writable root by creating missing directories and copying
// missing seed files from the packaged runtime payload. This is a no-op when
// the current process is not acting as the server or when no packaged seed root
// is available for the current platform/runtime mode. Returns 0 on copy or
// directory errors; existing live files are never replaced by seed copies.
int rp_RunServerStartupMigration(void);

// Returns 1 when the current process appears to be running from a macOS
// .app bundle path (or when forced via override env var), otherwise 0.
int rp_IsRunningFromAppBundle(void);

// Resolve and create the current role's writable preference directory. Explicit
// runtime-root overrides take precedence over the normal per-user SDL location.
// Returns 0 for relative roots or resolution/creation failures; never falls back.
int rp_GetPreferencesDirectory(char* directory, size_t directorySize);

FILE* rp_FOpen(const char* requestedPath, const char* mode, const char* callsite);
int rp_Remove(const char* requestedPath, const char* callsite);
int rp_Rename(const char* requestedOldPath, const char* requestedNewPath, const char* callsite);

#ifdef __cplusplus
}
#endif

#endif
