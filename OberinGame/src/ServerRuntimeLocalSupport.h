#ifndef OBERIN_SERVER_RUNTIME_LOCAL_SUPPORT_H
#define OBERIN_SERVER_RUNTIME_LOCAL_SUPPORT_H

#include "Toolbox.h"

// Minimal local/manual-only runtime support.
//
// Production inventory no longer comes from compiled generated files; it comes
// from the returned server-directory payload. This helper exists only for:
// 1. loopback/local profile handling
// 2. explicit manual host overrides
// 3. explicit backend host detection for literal manual overrides

#ifdef __cplusplus
extern "C" {
#endif

TBoolean serverRuntimeLocalIsLoopbackHost(const char *hostname);
TBoolean serverRuntimeLocalIsExplicitBackendHost(const char *hostname);

#ifdef __cplusplus
}
#endif

#endif
