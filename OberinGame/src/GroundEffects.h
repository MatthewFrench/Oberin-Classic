#ifndef _GROUNDEFFECT
#define _GROUNDEFFECT
// #ifdef _SERVER
//********************************************************************************/
//* INCLUDES
//********************************************************************************/
#include "PommeTypes.h"
#include "Keys.h"
#include "Remap.h"
#include "Globals.h"

//********************************************************************************/
//* GROUND EFFECT TYPES
//********************************************************************************/
#define kNoGroundEffect 0
#define kGroundEffectLightningField 1

//********************************************************************************/
//* LIMITATIONS
//********************************************************************************/
//anub changed from 10 to 2 because it was creating outrageous amount of nested arrays
#define kMaxGroundEffectsPerTile 2

#ifdef __cplusplus
extern "C" {
#endif

//********************************************************************************/
//* STRUCTURES
//********************************************************************************/
typedef struct groundEffectType
{
    int type;
    unsigned long timer;
    unsigned long finish;
} groundEffectType;

typedef struct groundEffectContainerType
{
    TBoolean hasActiveEffects;
    groundEffectType groundEffects[kMaxGroundEffectsPerTile];
} groundEffectContainerType;

//********************************************************************************/
//* EXPOSE PROPERTIES TO OTHER FILES
//********************************************************************************/
extern groundEffectContainerType** groundEffectContainer;

//********************************************************************************/
//* FUNCTION DECLARATIONS
//********************************************************************************/
void ge_Initialise();
TBoolean ge_HandlePossibleGroundEffect(int creatureIndex, unsigned long currentTime);
TBoolean ge_HandleLightningFieldGroundEffect(int ci, int row, int col, int gei, unsigned long currentTime);
void ge_RemoveGroundEffect(int row, int col, int gei);
void ge_AddGroundEffect(int row, int col, int type, unsigned long length);

#ifdef __cplusplus
}
#endif

// #endif
#endif
