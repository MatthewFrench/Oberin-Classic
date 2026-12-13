// Lightweight Oberin-owned HTTP surface for native client status and
// Character Creator flows. Public product traffic stays on explicit `/status`,
// `/character-creator/status`, `/character-creator/options`, and `/create` routes,
// while internal deployment
// checks use a dedicated /private/* path so feature status does not get
// overloaded as the deployment liveness contract.

#ifndef OBERIN_CHARACTER_CREATION_HTTP_SERVICE_H
#define OBERIN_CHARACTER_CREATION_HTTP_SERVICE_H

#ifdef __cplusplus
extern "C" {
#endif

void ccsvc_Start(void);
void ccsvc_Stop(void);
int ccsvc_GetPort(void);

#ifdef __cplusplus
}
#endif

#endif // OBERIN_CHARACTER_CREATION_HTTP_SERVICE_H
