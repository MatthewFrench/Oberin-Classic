#ifndef OBERIN_ACCOUNT_PERSISTENCE_C_BRIDGE_H
#define OBERIN_ACCOUNT_PERSISTENCE_C_BRIDGE_H

#include "MissingFunctionality.h"
#include "Remap.h"
#include "Globals.h"

typedef struct playerType playerType;
typedef struct creatureType creatureType;

#ifdef __cplusplus
extern "C" {
#endif

TBoolean apb_TryLogonJsonAccount(const char* userName,
                                 const char* password,
                                 playerType* player,
                                 creatureType* creature,
                                 TBoolean passwordRequired,
                                 TBoolean* handled,
                                 char errorMessage[kStringLength]);

TBoolean apb_TrySaveJsonAccount(const playerType* player,
                                const creatureType* creature,
                                TBoolean* handled,
                                char errorMessage[kStringLength]);

TBoolean apb_TryUpgradeLegacyAccountToJson(const char* userName,
                                          const char* password,
                                          const playerType* player,
                                          const creatureType* creature,
                                          char errorMessage[kStringLength]);

TBoolean apb_AuditAccountMigration(int* totalAccounts,
                                   int* jsonAccounts,
                                   int* legacyAccounts,
                                   int* blockedAccounts,
                                   char errorMessage[kStringLength]);

TBoolean apb_UpgradeAllLegacyAccounts(int* convertedAccounts,
                                      int* alreadyJsonAccounts,
                                      int* blockedAccounts,
                                      int* failedAccounts,
                                      char errorMessage[kStringLength]);

#ifdef __cplusplus
}
#endif

#endif
