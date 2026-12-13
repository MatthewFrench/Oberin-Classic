#ifndef OBERIN_NATIVE_CHARACTER_CREATOR_H
#define OBERIN_NATIVE_CHARACTER_CREATOR_H
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
int ncc_IsActiveForWindow(int targetWindow);
void ncc_SetHeadingFont(void* font);
void ncc_DrawForWindow(int targetWindow, int topInset);
int ncc_TakeCreatedLogin(char* name, size_t nameCapacity, char* password, size_t passwordCapacity);
void ncc_Cancel(void);
void ncc_ClearLoginNotice(void);
#ifdef __cplusplus
}
#endif
#endif
