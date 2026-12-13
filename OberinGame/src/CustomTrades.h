#ifndef _CUSTOMTRADE
#define _CUSTOMTRADE

//********************************************************************************/
//* INCLUDES
//********************************************************************************/
#include "Keys.h"
#include "Remap.h"

//********************************************************************************/
//* TRADE TYPES
//********************************************************************************/
#define kCustomTradeNone 0
#define kCustomTradeForeteller 1
#define kCustomTradeExchangeOldRings 2

//********************************************************************************/
//* LIMITATIONS
//********************************************************************************/
#define kMaxCustomTrades 1000

#ifdef __cplusplus
extern "C" {
#endif

//********************************************************************************/
//* STRUCTURES
//********************************************************************************/
typedef struct customTradeType
{
    int type;
    char name[32];
} customTradeType;

typedef struct customTradeForetellerType
{
    UInt32 cost;
    char messages[33][kStringLength];
} customTradeForetellerType;

//********************************************************************************/
//* EXPOSE PROPERTIES TO OTHER FILES
//********************************************************************************/
extern customTradeType customTrades[kMaxCustomTrades];
extern customTradeForetellerType customTradeForetellers[kMaxCustomTrades];

extern customTradeType localCustomTrade;
extern customTradeForetellerType localCustomTradeForeteller;

//********************************************************************************/
//* FUNCTION DECLARATIONS
//********************************************************************************/
void ct_ClearClientContents(void);                                                // Client
void ct_VerifyTrades(void);                                                       // Server
TBoolean ct_AddForeTeller(int id, UInt32 cost, char messages[33][kStringLength]); // server
#ifdef _SERVER
void ct_ClearCustomTrades(void);          // Server
void ct_InitializeCustomTrades(void);     // Server
TBoolean ct_StandingNextToTrader(int i);  // Server
int ct_GetCustomTradeIndex(int playerId); // Server
#endif

#ifdef __cplusplus
}
#endif

#endif