// Dedicated local-only runtime control channel for supervisor/lifecycle actions.
// Keep this separate from feature-owned listeners so process control does not
// leak into product traffic surfaces.

#ifndef OBERIN_SERVER_CONTROL_SERVICE_H
#define OBERIN_SERVER_CONTROL_SERVICE_H

#ifdef __cplusplus
extern "C" {
#endif

void svctl_Start(void);
void svctl_Stop(void);
void svctl_Pump(void);
void svctl_RequestImmediateShutdown(void);

#ifdef __cplusplus
}
#endif

#endif // OBERIN_SERVER_CONTROL_SERVICE_H
