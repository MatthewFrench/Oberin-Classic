#ifndef OBERIN_CHARACTER_CREATION_AVAILABILITY_H
#define OBERIN_CHARACTER_CREATION_AVAILABILITY_H

#ifdef __cplusplus
extern "C" {
#endif

// Runtime owner for Character Creator availability.
// The persisted CC Status file is only used to seed state at startup and to
// save changes made by live GM commands.
void ccavail_LoadPersistedState(void);
int ccavail_IsEnabled(void);
int ccavail_SetEnabled(int enabled);

#ifdef __cplusplus
}
#endif

#endif
