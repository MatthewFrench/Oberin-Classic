#ifndef _CREATURETRIGGER
#define _CREATURETRIGGER

#include "MissingFunctionality.h"

//********************************************************************************/
//* INCLUDES
//********************************************************************************/
#include "Keys.h"
#include "Remap.h"
#include "Globals.h"

//********************************************************************************/
//* TRIGGER TYPES
//********************************************************************************/
#define kNoCreatureTriggerType 0
#define kCreatureTriggerHealth 1
#define kCreatureTriggerTimedHealth 2

#ifdef __cplusplus
extern "C" {
#endif

//********************************************************************************/
//* PHASES
//********************************************************************************/

//********************************************************************************/
//* LIMITATIONS
//********************************************************************************/

//********************************************************************************/
//* STRUCTURES
//********************************************************************************/
typedef struct creatureTriggerType
{
    int type;
    int attackId;
    int minimumHealth;
    int maximumHealth;
    int chance;
    unsigned int cooldown;
    TBoolean continuous;
} creatureTriggerType;

typedef struct creatureTriggerProps
{
    int health;
    TBoolean executed;
    TBoolean finished;
    unsigned long executionTime;
    unsigned long finishTime;
    unsigned long cooldown;
} creatureTriggerProps;

//********************************************************************************/
//* EXPOSE PROPERTIES TO OTHER FILES
//********************************************************************************/

//********************************************************************************/
//* FUNCTION DECLARATIONS
//********************************************************************************/
// Initialise functions
void crt_InitialiseCreatureInfoTriggers(int i);
void crt_InitialiseCreatureTriggers(int ci);

// Start functions
TBoolean crt_HandleTriggers(int ci, unsigned long currentTime);
TBoolean crt_StartTriggeredAttack(int ci, int cid, int j, unsigned long currentTime);

// Active functions
void crt_HandleActiveTrigger(int ci, unsigned long currentTime);
void crt_FinishTrigger(int ci, int cid, int j, unsigned long currentTime);

// Add functions
void crt_AddCreatureInfoTrigger(int i, char *line);
void crt_AddCreatureInfoHealthTrigger(int ci, int attackId, int start, int index, char *line);
void crt_AddCreatureInfoTimedHealthTrigger(int ci, int attackId, int start, int index, char *line);

#ifdef __cplusplus
}
#endif

#endif
