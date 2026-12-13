#ifndef _PLAYERHOTKEYS
#define _PLAYERHOTKEYS

#include "MissingFunctionality.h"

//********************************************************************************/
//* INCLUDES
//********************************************************************************/
#include "Keys.h"
#include "Remap.h"
#include "Globals.h"

#ifdef __cplusplus
extern "C" {
#endif

//********************************************************************************/
//* DEFINES
//********************************************************************************/
#define kPLH_None 0
#define kPLH_Message 1

//********************************************************************************/
//* STRUCTURES
//********************************************************************************/
struct PlayerHotkeyItem
{
    char text[kStringLength];
    uint16_t actionId;
    uint16_t keyCode;
    UInt16 modifierKey;
    
    // force C++ to generate a public copy-assignment:
    PlayerHotkeyItem& operator=(const PlayerHotkeyItem&) = default;
        PlayerHotkeyItem(const PlayerHotkeyItem&)            = default;
        PlayerHotkeyItem()                                   = default;
        ~PlayerHotkeyItem()                                  = default;
};

typedef struct
{
    PlayerHotkeyItem *array;
    size_t used;
    size_t size;
} PlayerHotkeyArray;

//********************************************************************************/
//* EXPOSE PROPERTIES TO OTHER FILES
//********************************************************************************/
#ifndef _SERVER
    // These properties are only for the client, thus, they serve no purpose on being on the server.
    extern PlayerHotkeyArray localHotkeys;
    extern char localHotkeyUsername[kStringLength];
#endif

//********************************************************************************/
//* FUNCTION DECLARATIONS
//********************************************************************************/
void plh_Initialize(PlayerHotkeyArray *array);
void plh_InsertHotkey(PlayerHotkeyArray *array, PlayerHotkeyItem item);
void plh_AddOrChangeHotkey(PlayerHotkeyArray *array, PlayerHotkeyItem item);
void plh_Free(PlayerHotkeyArray *array);
void plh_List(PlayerHotkeyArray *array);

#ifndef _SERVER
    TBoolean plh_HandleHotkeyPressed(int keyCode, TBoolean useHotkeys, TBoolean enteringText);
    void plh_DrinkPotion(int id);
    int plh_TryBindHotkey(char playerText[kStringLength]);
    void plh_ListLocal();
#endif

#ifdef __cplusplus
}
#endif

#endif
