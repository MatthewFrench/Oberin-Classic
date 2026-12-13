#include "CreatureRuntimeHarnessSupport.h"

#include <string.h>

#include "Creatures.h"
#include "CustomTrades.h"
#include "FXRuntimeContext.h"
#include "Globals.h"
#include "Graphics.h"
#include "Inventory.h"
#include "Items.h"
#include "MissingFunctionality.h"
#include "md5.h"
#include "Players.h"
#include "Resource.h"
#include "Shops.h"
#include "Skills.h"

#ifdef __cplusplus
extern "C" {
#endif

// Minimal support globals required to link Graphics/Toolbox in the isolated
// creature harness without pulling full Common/Shell/Network startup.
TRect CalendarWindowRect;
TRect chatDownRect;
TRect chatPageDownRect;
TRect chatPageUpRect;
TRect chatThumbRect;
TRect chatUpRect;
TRect clickBaseRect[kMaxScreenElements];
TRect clickCreatureRect[kMaxScreenElements];
TRect clickObjectRect[kMaxScreenElements];
TRect clickTerrainRect[kMaxScreenElements];
TRect displayAreaButton[11];
TRect inventoryDropRect[kMaxInventorySize];
TRect inventoryGiveRect[kMaxInventorySize];
TRect inventoryUseRect[kMaxInventorySize];
TRect inventoryWindowRect;
TRect mapWindowRect;
TRect pickUpRect[kMaxInventorySize];
TRect packContentsWindowRect;
TRect shopContentsWindowRect;
TRect tradeWindowRect;
TRect sellListWindowRect;
TRect IDWindowRect;
TRect idWindowRect;
TRect makeWindowRect;
TRect skillDirectionRect[kMaxSkills];
TRect skillRect[kMaxSkills];
TRect skillsWindowRect;
TRect statsWindowRect;
TRect chatWindowRect;
TRect characterWindowRect;
TRect chessWindowRect;
TRect bankWindowRect;
TRect partyWindowRect;
TRect questWindowRect;
TRect petsWindowRect;
TRect aboutWindowRect;
TRect calednarWindowRect;
TRect tileInfoWindowRect;
UInt16 clientMap[kMapWidth][kMapHeight];
int currentDragDest = 0;
int currentDragDestGapLine = 0;
int clickTerrainID[kMaxScreenElements];
int currentInfoDisplay = 0;
int insertionPoint = 0;
unsigned long currentlyTracking = 0;
unsigned long nextRender = 0;
TBoolean colorOwnName = false;
Boolean gHost = false;
TBoolean hudOn = false;
TBoolean displayFeedback = true;
int displayAreaButtonCurrent[11];
int displayAreaButtonState[11];
TBoolean gotFirstRefresh = true;
int horizontalOffset = 0;
inventoryType bankInventory[kMaxInventorySize];
inventoryType localInventory[kMaxInventorySize];
inventoryType makeList[kMaxInventorySize];
itemDurabilitySetting itemDurabilitySettings[kMaxItems];
UInt8 localArmorRating = 0;
UInt16 localChess[96];
UInt8 localClass = 1;
char localContainerName[kStringLength] = "";
UInt16 localHunger = 0;
UInt8 localHitPoints = 10;
UInt8 localIntelligence = 10;
UInt16 localLeftFinger = 0;
UInt16 localLeftHand = 0;
UInt16 localLegs = 0;
UInt16 localTorso = 0;
UInt16 localFeet = 0;
UInt16 localArms = 0;
UInt16 localRightFinger = 0;
UInt16 localRightHand = 0;
UInt16 localHead = 0;
UInt16 localNeck = 0;
UInt16 localHands = 0;
UInt16 localWaist = 0;
playerLocalSkillsType localSkills[kMaxSkills];
TBoolean inventorySlotArmed[kMaxInventorySize];
UInt16 localWeight = 0;
UInt8 localStrength = 10;
UInt8 localDexterity = 10;
UInt8 localMagicPoints = 0;
UInt8 localStamina = 0;
UInt8 localLevel = 1;
inventoryType pickUpInventory[kMaxInventorySize];
UInt16 map[kMapWidth][kMapHeight];
TBoolean makeCategory[kMaxInventorySize];
UInt8 monstersTracked = 0;
UInt16 playerCol = 0;
UInt16 playerRow = 0;
UInt16 previousPlayerCol = 0;
UInt16 previousPlayerRow = 0;
int verticalOffset = 0;
int startChatLine = 0;
int targetMode = 0;
TWindow tbWindow = 0;
int tbAboutWindow = 0;
int tbBankWindow = 0;
int tbCalendarWindow = 0;
int tbCharacterWindow = 0;
int tbChatWindow = 0;
int tbChessWindow = 0;
int tbIDWindow = 0;
int tbInventoryWindow = 0;
int tbMakeWindow = 0;
int tbMapWindow = 0;
int tbPackContentsWindow = 0;
int tbPartyWindow = 0;
int tbPetsWindow = 0;
int tbQuestWindow = 0;
int tbSellListWindow = 0;
int tbShopContentsWindow = 0;
int tbSkillsWindow = 0;
int tbStatsWindow = 0;
int tbTileInfoWindow = 0;
int tbTradeWindow = 0;
int tbLogOnWindow = 0;
WindowPtr Window = NULL;
WindowPtr logonWindow = NULL;
WindowPtr mapWindow = NULL;
WindowPtr inventoryWindow = NULL;
WindowPtr CalendarWindow = NULL;
WindowPtr packContentsWindow = NULL;
WindowPtr shopContentsWindow = NULL;
WindowPtr tradeWindow = NULL;
WindowPtr sellListWindow = NULL;
WindowPtr idWindow = NULL;
WindowPtr makeWindow = NULL;
WindowPtr skillsWindow = NULL;
WindowPtr statsWindow = NULL;
WindowPtr chatWindow = NULL;
WindowPtr characterWindow = NULL;
WindowPtr chessWindow = NULL;
WindowPtr bankWindow = NULL;
WindowPtr partyWindow = NULL;
WindowPtr questWindow = NULL;
WindowPtr petsWindow = NULL;
WindowPtr aboutWindow = NULL;
int trackingCol = 0;
UInt8 localTracking[kMaxTracked][3];
int trackingRow = 0;
TBoolean logText = false;
TBoolean animateStep = false;
TBoolean namesOn = false;
TBoolean onLine = false;
TBoolean windowActive[kMaxWindows];
TBoolean windowVisible[kMaxWindows];
UInt16 mapToScreenCol[kMaxScreenElements];
UInt16 mapToScreenRow[kMaxScreenElements];
UInt16 human[kMaxScreenElements][20];
UInt16 tracksState[kMaxScreenElements];
UInt16 bloodStainState[kMaxScreenElements];
UInt16 state[kMaxScreenElements];
UInt16 containerState[kMaxScreenElements];
TBoolean poisoned[kMaxScreenElements];
TBoolean festering[kMaxScreenElements];
TBoolean cursed[kMaxScreenElements];
TBoolean isPet[kMaxScreenElements];
TBoolean gmChar[kMaxScreenElements];
TBoolean playerOnline[kMaxScreenElements];
TBoolean stealthChar[kMaxScreenElements];
TBoolean afk[kMaxScreenElements];
TBoolean morphed[kMaxScreenElements];
TBoolean regenerating[kMaxScreenElements];
TPoint mainWindowPosition = { 0, 0 };
TPoint windowPosition[kMaxWindows];
TBoolean playerDead = false;
TBoolean usingX = false;
creatureControls creatureInfo[kMaxCreatureTypes];
creatureType creature[kMaxCreatures];
int soundList[kMaxSoundFX][kMaxSoundTypes];
itemType itemList[kMaxItems];
commerceType shopInventory[kMaxInventorySize];
OSErr Error = noErr;
int questGold = 0;
int questExperience = 0;
int questItem = 0;
int questCount = 0;
int currentNumberOfContainers = 0;
int currentNumberOfTracks = 0;
int playerAction = 0;
int serverFXTime = 0;
int rotateShopTime = 0;
int monsterTime = 0;
int refreshTime = 0;
int decayTime = 0;
int resourceTime = 0;
int inventoryCheckSumFailures = 0;
int dataReSendError = 0;
int gameTime = 0;
long numberOfLogons = 0;
long numberOfLogoffs = 0;
long gracefulLogoffs = 0;
long failedLogons = 0;
long serverFull = 0;
long currentCreatures = 0;
long lastJoin = 0;
int maxDataSize = 0;
int localSpat = 0;
int maxSkillLevel[7][kMaxSkills];
TBoolean questChar[kMaxScreenElements];
int currentQuest = 0;
UInt8 currentCalDay = 0;
UInt8 currentCycle = 0;
UInt8 currentHour = 0;
UInt8 currentMinute = 0;
UInt16 currentYear = 0;
UInt8 cycleDays[kMooncycles];
char playerNames[kMaxPlayers][kStringLength];
UInt32 playerIDs[kMaxPlayers];
char questDescription[1024];
char buildString[128];
char playerText[kStringLength];
char chatString[kMaxChatSlots][kStringLength];
UInt16 chatCreatureID[kMaxChatSlots];
customTradeType localCustomTrade;
customTradeForetellerType localCustomTradeForeteller;
UInt8 localEffectsDestination[kMaxLocalFX];
WindowPtr tileInfoWindow = NULL;
TBoolean enteringText = false;
Boolean Done = false;
Boolean applicationSuspended = false;
ModalFilterUPP myGenericFilter = NULL;
TBoolean backgroundnotification = false;

void fi_WriteToErrorLog(const char errorMessage[kStringLength])
{
    (void)errorMessage;
}

void fi_WriteToTextLog(const char *errorMessage)
{
    (void)errorMessage;
}

void fi_WriteToDebuggerLog(const char errorMessage[kStringLength])
{
    (void)errorMessage;
}

TBoolean sh_GetMainWindowDialogImGuiDataForWindow(
    int targetWindow,
    const char **title,
    const char **message,
    const char **buttonText)
{
    (void)targetWindow;
    if (title != NULL)
    {
        *title = NULL;
    }
    if (message != NULL)
    {
        *message = NULL;
    }
    if (buttonText != NULL)
    {
        *buttonText = NULL;
    }
    return false;
}

void sh_DismissMainWindowDialog(void)
{
}

void sh_DrawMainWindowDialogForWindow(int targetWindow)
{
    (void)targetWindow;
}

// The creature runtime harness never renders local FX, but Graphics init paths
// reference this symbol.
void gr_InitializeLocalFXState(void)
{
}

TBoolean fxrt_GetNightVisionFlag(void)
{
    return false;
}

TBoolean fxrt_GetDarknessFlag(void)
{
    return false;
}

TBoolean fxrt_GetInDungeonFlag(void)
{
    return false;
}

void RenderTileInfoWindow(void)
{
}

void DrawTileBorder(int tileIndex, TBitmap targetBitmap, TRect tileRect)
{
    (void)tileIndex;
    (void)targetBitmap;
    (void)tileRect;
}

int GetCurrentTileIndex(void)
{
    return -1;
}

TBoolean IsTileHighlightEnabled(void)
{
    return false;
}

UInt32 in_GetGoldTotal(int gold1, int gold2)
{
    (void)gold1;
    (void)gold2;
    return 0;
}

void in_GetItemName(int id, char itemName[kStringLength], int count)
{
    (void)id;
    (void)count;
    if (itemName != NULL)
    {
        itemName[0] = '\0';
    }
}

TBoolean in_ItemIsUsable(int i)
{
    (void)i;
    return false;
}

TBoolean in_ItemEquiped(int i)
{
    (void)i;
    return false;
}

void in_ClearPickUpPack(void)
{
}

void in_ClearBank(void)
{
}

void nw_SendRequestName(UInt16 p)
{
    (void)p;
}

void InitializeAsyncSoundPlayer(void)
{
}

OSErr PlayAsyncSound(int id)
{
    (void)id;
    return noErr;
}

void CleanUpSounds(Boolean stopImmediately)
{
    (void)stopImmediately;
}

TBoolean it_IsWeapon(int id)
{
    (void)id;
    return false;
}

TBoolean it_IsArmor(int id, TBoolean errorIfBadID)
{
    (void)id;
    (void)errorIfBadID;
    return false;
}

TBoolean it_IsClothing(int id)
{
    (void)id;
    return false;
}

TBoolean in_CanGroup(int item)
{
    (void)item;
    return false;
}

TBoolean sh_InSellList(int item)
{
    (void)item;
    return false;
}

int sh_SellPriceOf(int item)
{
    (void)item;
    return 0;
}

void sh_ClearShopContents(void)
{
}

void sh_ClearSellList(void)
{
}

void tx_GetCreatureName(int c, char creatureName[kStringLength])
{
    (void)c;
    if (creatureName != NULL)
    {
        creatureName[0] = '\0';
    }
}

void tx_GetSkillName(int skill, char skillName[kStringLength])
{
    (void)skill;
    if (skillName != NULL)
    {
        skillName[0] = '\0';
    }
}

TBoolean it_HaveIngredients(int item)
{
    (void)item;
    return false;
}

TBoolean it_CanMake(int item, int skill, int skillLevel)
{
    (void)item;
    (void)skill;
    (void)skillLevel;
    return false;
}

void tb_DrawStringWrapped(TBitmap theBitmap, int h, int v, int width, char *theString)
{
    (void)theBitmap;
    (void)h;
    (void)v;
    (void)width;
    (void)theString;
}

TBoolean sk_IsUseableSkill(int skill)
{
    (void)skill;
    return false;
}

void cm_WritePrefs(void)
{
}

void ct_ClearClientContents(void)
{
}

void CheckKeys(TBoolean mouseEvent, int keyCode)
{
    (void)mouseEvent;
    (void)keyCode;
}

void ClearPlayerAction(void)
{
}

void gr_RenderLocalFXForDestination(TBitmap targetBitmap, int destinationIndex)
{
    (void)targetBitmap;
    (void)destinationIndex;
}

void MD5Init(MD5_CTX *mdContext)
{
    if (mdContext != NULL)
    {
        memset(mdContext, 0, sizeof(*mdContext));
    }
}

void MD5Update(MD5_CTX *mdContext, unsigned char *inBuf, unsigned int inLen)
{
    (void)mdContext;
    (void)inBuf;
    (void)inLen;
}

void MD5Final(MD5_CTX *mdContext)
{
    if (mdContext != NULL)
    {
        memset(mdContext->digest, 0, sizeof(mdContext->digest));
    }
}

static void crh_ApplyRenderDefaults(
    int type,
    UInt8 bmp,
    UInt16 color,
    TBoolean directional,
    int graphicsIndex)
{
    if (type < 0 || type >= kMaxCreatureTypes)
    {
        return;
    }

    creatureInfo[type].bmp = bmp;
    creatureInfo[type].terrain = kAnyTerrain;
    creatureInfo[type].directionalGraphics = directional;
    creatureInfo[type].graphicsIndex = graphicsIndex;
    creatureInfo[type].color = color;
}

static void crh_SeedWearableItem(
    int itemID,
    UInt16 wearableType,
    UInt8 wearableColor,
    int parent)
{
    if (itemID < 0 || itemID >= kMaxItems)
    {
        return;
    }

    itemList[itemID].itemType = wearableType;
    itemList[itemID].itemColor = wearableColor;
    itemList[itemID].parent = parent;
}

void crh_InitializeCreatureRuntimeHarnessState(void)
{
    int i;

    memset(creatureInfo, 0, sizeof(creatureInfo));
    memset(human, 0, sizeof(human));
    memset(itemList, 0, sizeof(itemList));
    memset(itemDurabilitySettings, 0, sizeof(itemDurabilitySettings));
    memset(state, 0, sizeof(state));
    memset(containerState, 0, sizeof(containerState));
    memset(localEffectsDestination, 255, sizeof(localEffectsDestination));

    for (i = 0; i < kMaxItems; ++i)
    {
        itemDurabilitySettings[i].durabilityDivider = -1;
        itemDurabilitySettings[i].durabilityDividerGM = -1;
        itemDurabilitySettings[i].maxDurability = -1;
        itemDurabilitySettings[i].maxDurabilityGM = -1;
    }

    for (i = 0; i < kMaxCreatureTypes; ++i)
    {
        creatureInfo[i].mobile = true;
        creatureInfo[i].bleeds = true;
        creatureInfo[i].attackRange = 1;
        creatureInfo[i].corpseID = 1;
        creatureInfo[i].magicResist = 1.0f;
        creatureInfo[i].tamingLevel = 101;
        creatureInfo[i].color = kNoCreatureColor;
        creatureInfo[i].terrain = kAnyTerrain;
    }

    // Minimal wearable metadata for deterministic human snapshot composition.
    crh_SeedWearableItem(kGrayShirt, kShirtType, kGray, kGrayShirt);
    crh_SeedWearableItem(kGrayPants, kPantsType, kGray, kGrayPants);
    crh_SeedWearableItem(kLightBlueBoots, kBootsType, kGray, kLightBlueBoots);

#define CR_RENDER_DEFAULT(type, name, bmp, color, directional, graphicsIndex, randomSound, attackSound) \
    crh_ApplyRenderDefaults(type, bmp, color, directional, graphicsIndex)
#include "CreatureRenderDefaultsTable.inc"
#undef CR_RENDER_DEFAULT
}

#ifdef __cplusplus
}
#endif
