#ifndef _CREATURESPECIALATTACK
#define _CREATURESPECIALATTACK
//********************************************************************************
// INCLUDES
//********************************************************************************
#include "Keys.h"
#include "Remap.h"
#include "Globals.h"

//********************************************************************************
// SPECIAL CREATURE ATTACK TYPES
//********************************************************************************
#define kNoCreatureSpecialAttack 0
#define kCPALightningField 1
#define kCPAPull 2

#ifdef __cplusplus
extern "C" {
#endif

//********************************************************************************
// FUNCTION DECLARATIONS
//********************************************************************************
// Lightning field
void cpa_StartLightningField(int ci, int cid, int j, unsigned long currentTime);
void cpa_ExecuteLightningField(int ci, int cid, int j, unsigned long currentTime);

// Pull
void cpa_StartPull(int ci, int cid, int j, unsigned long currentTime);
void cpa_ExecutePull(int ci, int cid, int j, unsigned long currentTime);

#ifdef __cplusplus
}
#endif

#endif