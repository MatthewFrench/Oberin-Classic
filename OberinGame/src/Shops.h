#ifndef _SHOP
#define _SHOP

#include "Keys.h"
#include "Remap.h"

//- constants ---------------------------------------------
#define kMaxShops 1000
#define kMaxStables 1000

#define kSellOnly 1
#define kBuyOnly 2
#define kBuyAndSell 3

#define kBank 9999
//----------------------------------------------------------

#ifdef __cplusplus
extern "C" {
#endif

typedef struct commerceType
{
    UInt16 itemID;
    UInt16 cost;
    TBoolean forSale;
    TBoolean willBuy;
    UInt8 transactions;
    UInt8 availibility;
} commerceType;

//----------------------------------------------------------
extern TRect shopRect[kMaxShops];
extern char traderName[kMaxShops][48];
extern TRect stableRect[kMaxStables];

extern commerceType shopInventory[kMaxInventorySize];
extern commerceType sellList[kMaxInventorySize];
extern commerceType shop[kMaxShops][kMaxInventorySize];
//----------------------------------------------------------

void sh_ClearShopContents(void);
void sh_InitializeShops(void);
int sh_GetShopID(int i); // server
int sh_GetTrader(int i); // server
TBoolean sh_AnythingInShopList(void);
TBoolean sh_AnythingInSellList(void);
void sh_RotateShopInventory(void); // server
void sh_RefreshShopInventoryNow(void); // server
void sh_ClearSellList(void); // client
TBoolean sh_InSellList(int item); // client
int sh_SellPriceOf(int item); // client
int sh_ServerSellPriceOf(int i, int item); // client
void sh_AddItemToShop(int theShop, int itemID, int transactions, int availibility, float times); // server
TBoolean sh_StandingInInn(int i); // server
TBoolean sh_StandingNextToTrader(int i); // server
void sh_AdjustShopPrices(void); // server

#ifdef __cplusplus
}
#endif

#endif
