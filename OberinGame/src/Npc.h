#ifndef _NPC
#define _NPC

#include "Keys.h"
#include "Remap.h"
#include "Inventory.h"

#ifdef __cplusplus
extern "C" {
#endif

#define kNPCRegular 1
#define kNPCGuard 2
#define kNPCBrigand 3
#define kNPCMercenary 4
#define kNPCDwarf1 5
#define kNPCPrivateer 6
#define kMaxNPCTypes 7

#define kMaxNPCs 2000 // Dave 03-26-2012  750
#define kNPCNameLength 32
#define kNPCQuestionLength 48
#define kMaxNPCQuestions 10000
#define kMaxNPCTrades 1000 // Dave 03-26-2012 500

typedef struct npcType
{
    UInt16 startRow;
    UInt16 startCol;
    UInt16 torso;
    UInt16 legs;
    UInt8 range;
    char name[kNPCNameLength];
    char talk[kStringLength];
    unsigned long talkTime;
    UInt8 type;
    UInt8 NPCHairColor;
    UInt8 NPCHairStyle;
    UInt8 NPCSex;
    TBoolean spawned;
    TBoolean forceMove;
    UInt8 magicResist; // Dave add 11-30-2010
} npcType;

typedef struct npcQuestionType
{
    int id;
    char question[kNPCQuestionLength];
    char answer[kStringLength];
} npcQuestionType;

typedef struct npcTradeType
{
    int id;
    int giveItem;
    int giveCount;
    int takeItem;
    int takeCount;
    int experience;
    int takeItem2;
    int takeCount2;
    int takeItem3;
    int takeCount3;
    char response[kStringLength];
} npcTradeType;

//-----------------------------------------------
extern npcType npc[kMaxNPCs];
extern npcQuestionType npcQuestion[kMaxNPCQuestions];
extern npcTradeType npcTrade[kMaxNPCTrades];
//--------------------------------------------------------------

int np_SpawnNPC(int id, UInt16 row, UInt16 col, UInt8 range, UInt16 torso, UInt16 legs, UInt8 theType, UInt16 theSex, UInt16 hairstyle, UInt16 haircolor, UInt16 spawnId, UInt16 skinTone, TBoolean spawned);
void np_InitNPCs(void);
void np_Converse(int i);
void np_GetReponse(int id, int i, int theCreature);
void np_GetNPCName(int id, char name[kStringLength]);
void np_AddQuestion(int id, char question[kStringLength], char answer[kStringLength]);
void np_ClearAllNPCs(void);
void np_AddTrade(int id, int giveCount, int giveItem, int takeCount, int takeItem, int experience, int takeCount2, int takeItem2, int takeCount3, int takeItem3, char response[kStringLength]);
int np_QuestComplete(int thePlayer, int theNPC, int theItem, int theCount);
TBoolean np_IsRegularNPC(int i);
void np_DumpNPCInfo(int, int);
void np_CheckNPCs(void);
void np_DressupNpc(int, int);
void np_NpcSetSkintone(int, int);

#ifdef __cplusplus
}
#endif

//--------------------------------------------------------------

#endif