#ifndef _GRAPHICS
#define _GRAPHICS

#include "MissingFunctionality.h"
#include "Keys.h"
#include "Remap.h"
#include "Globals.h"
#include "CreatureRenderPlanner.h"
// #include "MacTextEditor.h"

#define kElevated true
#define kNotElevated false
#define kMainBMP 1
#define kHavenBMP 2
#define kTownBMP 3
#define kIceBMP 4
#define kDungeonBMP 5
#define kCaveBMP 6
#define kGrid5552BMP 7

#define kMapNull 0
#define kMapStructure 1
#define kMapRoad 1
#define kFlagStructure 9

#define kMaxLightSources 100

#ifdef __cplusplus
extern "C" {
#endif

typedef struct HealthColour
{
    int red;
    int green;
    int blue;
} HealthColour;

typedef struct HealthbarSettings
{
    int healthTippingPoint; // 5

    // Default
    HealthColour defaultHealthColour; // 0, 65535, 0
    HealthColour defaultDangerousHealthColour; // 65535, 0, 0
    HealthColour defaultFesteringHealthColour; // 65535, 0, 0
    HealthColour defaultPoisonedHealthColour; // 65535, 0, 65535
    HealthColour defaultRegeneratingHealthColour; // 65535, 39578, 0
    HealthColour defaultFesteringAndPoisonedHealthColour; // 32125, 0, 12850
    HealthColour defaultStaminaColour; // 65278, 64507, 14392
    HealthColour defaultMagicPointsColour; // 8481, 13621, 64307

    // Snow
    HealthColour snowHealthColour; // 0, 65535, 0
    HealthColour snowDangerousHealthColour; // 65535, 0, 0
    HealthColour snowFesteringHealthColour; // 65535, 0, 0
    HealthColour snowPoisonedHealthColour; // 65535, 0, 65535
    HealthColour snowRegeneratingHealthColour; // 65535, 39578, 0
    HealthColour snowFesteringAndPoisonedHealthColour; // 32125, 0, 12850
    HealthColour snowStaminaColour; // 65278, 64507, 14392
    HealthColour snowMagicPointsColour; // 8481, 13621, 64307

    // Sand
    HealthColour sandHealthColour; // 0, 65535, 0
    HealthColour sandDangerousHealthColour; // 65535, 0, 0
    HealthColour sandFesteringHealthColour; // 65535, 0, 0
    HealthColour sandPoisonedHealthColour; // 65535, 0, 65535
    HealthColour sandRegeneratingHealthColour; // 65535, 39578, 0
    HealthColour sandFesteringAndPoisonedHealthColour; // 32125, 0, 12850
    HealthColour sandStaminaColour; // 65278, 64507, 14392
    HealthColour sandMagicPointsColour; // 8481, 13621, 64307
} HealthbarSettings;

typedef enum GrSpeechFontPreference
{
    kGrSpeechFontClassicScript = 0,
    kGrSpeechFontReadableSansJP = 1,
    kGrSpeechFontGeneva = 2
} GrSpeechFontPreference;

typedef enum GrSpeechFontWeightPreference
{
    kGrSpeechFontWeightNormal = 0,
    kGrSpeechFontWeightBold = 1
} GrSpeechFontWeightPreference;

typedef enum GrSpeechFontSizePreference
{
    kGrSpeechFontSizeNormal = 0,
    kGrSpeechFontSizeBigger = 1
} GrSpeechFontSizePreference;

typedef struct GrCreatureRenderInput
{
    UInt16 creatureType;
    int screenIndex;
    UInt8 creatureDirection;
    UInt8 creatureFacing;
    int xOffset;
    int yOffset;
    TRect destRect;
    TRect clampRect;
    const char *displayName;
    int drawName;
    int humanNameRules;
    int isPet;
    int questChar;
    int gmChar;
    int stealthChar;
    int creatureAttacking;
    int colorOwnName;
    UInt8 creatureHealth;
    int festering;
    int poisoned;
    int regenerating;
    int drawHealthBars;
    int localTarget;
    int standingOnContainer;
    UInt8 localClass;
    UInt8 localMagicPoints;
    UInt8 localIntelligence;
    UInt8 localStamina;
    UInt8 localDexterity;
    CreatureRenderTerrainType terrain;
    int animationFrame2;
} GrCreatureRenderInput;

typedef struct GrCreatureRenderOutput
{
    TBoolean drewBody;
    TBoolean drewName;
    TBoolean drewHealth;
    TRect bodyRect;
    TRect healthBarRect;
    TRect secondaryBarRect;
    TRect afkTagRect;
    TRect nameBackdropRect;
} GrCreatureRenderOutput;

extern TWindow tbWindow; // main window

extern TBoolean standingInBank;
extern TBoolean standingOnActionSpot;
extern HealthbarSettings healthbarColourSettings;

extern int idCreatureID;
extern int idTitle;
extern int idGender;
extern char idPlayerName[kStringLength];
extern char idGuildName[kStringLength];
extern char idPetName[kStringLength];
extern char idNPCName[kStringLength];
extern int idClass;
extern int idClassLevel;
extern int idRightHand;
extern int idLeftHand;
extern int idLegs;
extern int idTorso;
extern int idFeet;
extern int idArms;
extern int idRightFinger;
extern int idLeftFinger;
extern int idHead;
extern int idNeck;
extern int idHands;
extern int idWaist;
extern int idKarma;
extern char idCustomTitle[kStringLength];

extern int localEffectsID[kMaxLocalFX];
extern UInt8 localEffectsType[kMaxLocalFX];
extern UInt8 localEffectsLocation[kMaxLocalFX];
extern UInt8 localEffectsDestination[kMaxLocalFX];
extern TBoolean localEffectsServiced[kMaxLocalFX];
extern int localEffectsIndex[kMaxLocalFX];
extern int localEffectsFrame[kMaxLocalFX];
extern int currentCategory;
extern int currentSkillDisplay;
extern TRect destRect[kMaxScreenElements]; // screen rectangles of play area
extern TRect destCreatureRect[kMaxScreenElements]; // screen rectangles of creatures in play area
extern TRect destScreenRect[kMaxScreenElements]; // screen rectangles of play area

extern long playerDeaths;
extern long creatureDeaths;
extern long cycles;
extern TBoolean nightVision;
extern TBoolean darkness;
extern TBoolean inDungeon;

//--------------------------------------------------------------
void gr_MakeRect(TRect *r, int left, int top, int width, int height);
void gr_InitializeRectangles(void);
void gr_InitializeLocalFXState(void);
void gr_RenderPlayArea(int xOff, int yOff, TBoolean drawOnScreen);
void gr_RenderInventory(TBoolean drawOnScreen);
void gr_CreateBitmaps(void);
void gr_Animate(void);
void gr_AddText(char newLine[kStringLength], TBoolean systemMessage, TBoolean log);
void gr_RenderPlayerDisplay(TBoolean drawOnScreen);
int gr_DistanceFromPlayer(TPoint pt); // client
void gr_RenderCharacterDisplay(TBoolean drawOnScreen);
void gr_BuildHuman(int i, TBoolean onRaft, TBoolean maskOnly);
void gr_MarkArmedInventoryItems(void); // client
void gr_CreateElement(int id, int left, int top, int right, int bottom, int grid, int theBase, TBoolean isElevated, int domain, int color);
void gr_RenderMapView(TBoolean drawOnScreen);
// void gr_DrawButtons                          (TBoolean drawOnScreen);
void gr_RenderPackContents(TBoolean drawOnScreen);
void gr_RenderBankContents(TBoolean drawOnScreen);
void gr_GetCreatureRect(int i, TRect *r);
TBoolean gr_RenderCreatureSnapshot(
    TBitmap targetBitmap,
    const GrCreatureRenderInput *input,
    GrCreatureRenderOutput *outOutput);
void gr_RenderMakeList(TBoolean drawOnScreen, int skill, int category);
void gr_AddLocalFX(UInt8 position, UInt16 id, UInt8 type, UInt8 dest); // client
void gr_KillLocalFX(void); // client
void gr_RenderLocalFXForDestination(TBitmap targetBitmap, int destinationIndex); // client/runtime tests
void gr_RenderMakeCategory(TBoolean drawOnScreen, int skill);
void gr_SwapBitmaps(void);
TBoolean gr_SnowAt(int row, int col);
TBoolean gr_IsSnowTileFromId(int id);
TBoolean gr_IsSandTileFromId(int id);
TBoolean gr_IsSnowTileFromPosition(int row, int col);
TBoolean gr_IsSandTileFromPosition(int row, int col);
void gr_RenderIDDisplay(TBoolean drawOnScreen);
void gr_DrawServerMain(void); // server only
void gr_DrawServerNameAt(int i); // server only
void gr_RecordServerRecentPlayer(int i); // server only
void gr_RemoveServerRecentPlayer(int i); // server only
void gr_LoadServerRecentPlayers(void); // server only
TBoolean gr_SaveServerRecentPlayersIfDirty(void); // server only
TBoolean gr_ServerRecentPlayersNeedPersistence(void); // server only
void gr_ShowServerStats(void); // server only
TBoolean gr_HandleServerFilesClick(TPoint point); // server only
void gr_DrawButtonPicture(int bmp, int id, int x, int y, int button, int state, TBoolean drawOnScreen);
int gr_ActiveButtonOf(int i);
void gr_RenderActionDisplay(TBoolean drawOnScreen);
TBoolean gr_ClickedOnCreatureRegion(TPoint pt, int i);
void gr_RenderChatDisplay(TBoolean drawOnScreen, int buttonDown);
void gr_AddToChatLog(char newLine[kStringLength], int messageType);
void gr_RenderPlayArea2(TBoolean drawOnScreen);
TBoolean gr_CheckMouseOnUpButton(TPoint pt);
TBoolean gr_CheckMouseOnDownButton(TPoint pt);
TBoolean gr_DragThumb(TPoint pt);
TBoolean gr_CheckMouseOnPageUpButton(TPoint pt);
TBoolean gr_CheckMouseOnPageDownButton(TPoint pt);
void gr_UpdateChatInteractions(void);
void gr_ShowDebugLocation(int d); // server only
void gr_RenderMapWindow(TBoolean drawOnScreen);
void gr_RenderPlayArea3(void);
void gr_RenderMapWindow(TBoolean drawOnScreen);
void gr_GetMapWindowRGB(int x, int y, int *red, int *green, int *blue);
TBoolean gr_GetMapWindowBoundaries(int x, int y);
void gr_RenderMapWindow3(void);
void gr_HideAllWindows(void);
void gr_OpenFloatingWindow(int theWindow);
void gr_CloseFloatingWindow(int theWindow);
void gr_CompressWindowStack(void);
void gr_RemoveFromWindowStack(int theWindow);
void gr_AddToWindowStack(int theWindow);
int gr_TopOfWindowStack(void);
void gr_RenderBankWindow(void);
void gr_OpenFloatingWindowID(int theWindow);
WindowPtr gr_GetFloatingWindowPtrForWindowIndex(int theWindow);
void gr_SaveWindowPrefs(void);
TBoolean gr_PointerOverFloatingWindow(void);
void gr_TempHideAllWindows(void);
void gr_RenderTextLine(void);

void gr_RenderInventoryWindow(void);
void gr_RenderPackContentsWindow(void);
void gr_RenderShopContentsWindow(void);
void gr_RenderTradeWindow(void);
void gr_RenderCustomTradeForetellerWindow(void);
void gr_RenderCustomTradeExchangeOldRings();
void gr_RenderSellListWindow(void);
void gr_RenderIDDisplayWindow(void);
void gr_RenderMakeListWindow(int skill, int category);
void gr_RenderSkillsWindow(void);
int gr_CountDisplayedSkills(void);
int gr_GetSkillsWindowContentHeight(int visibleSkillCount);
int gr_GetSkillsWindowMaximumContentHeight(void);
void gr_ResizeSkillsWindowToDisplayedSkills(void);
void gr_RenderStatsWindow(void);
void gr_RenderChatDisplayWindow(int buttonDown);
void gr_RenderCharacterDisplayWindow(void);
void gr_RenderChessWindow(void);
void gr_RenderCalendarWindow(void);
void gr_RenderPartyWindow(void);
void gr_RenderQuestWindow(void);
void gr_RenderPetsWindow(void);
void gr_RenderAboutWindow(void);
#ifdef DEBUG
void gr_RenderTileInfoWindow(void);
#endif
void gr_Resume(void);
void gr_DrawAllWindows(void);
void gr_HiliteWindow(int theWindow);
void gr_HiliteToolboxWindow(int theWindow);
void gr_RenderWindow(int theWindow);
void gr_CloseFloatingWindowID(int theWindow);
void gr_CreateDistanceSpell(int cc, int ct, int theSpell, int successChance);
void gr_SetHealthbarColours(int i);
void gr_SetStaminaBarColours(int i);
void gr_SetMagicPointsBarColours(int i);
void gr_SetSpeechFontPreference(GrSpeechFontPreference preference);
GrSpeechFontPreference gr_GetSpeechFontPreference(void);
short gr_GetResolvedSpeechFontID(void);
void gr_SetSpeechFontWeightPreference(GrSpeechFontWeightPreference preference);
GrSpeechFontWeightPreference gr_GetSpeechFontWeightPreference(void);
void gr_SetSpeechFontSizePreference(GrSpeechFontSizePreference preference);
GrSpeechFontSizePreference gr_GetSpeechFontSizePreference(void);
void gr_SetSpeechTextStyle(TBitmap dstBitmap);
void gr_SetDecorativeSpeechTextStyle(TBitmap dstBitmap);
void gr_DrawReadableOverlayText(TBitmap dstBitmap, int h, int v, const char text[kStringLength], UInt16 textRed, UInt16 textGreen, UInt16 textBlue);
void gr_DrawReadableOverlayTextNoBackdrop(TBitmap dstBitmap, int h, int v, const char text[kStringLength], UInt16 textRed, UInt16 textGreen, UInt16 textBlue);
void gr_SetReadableTextTuning(UInt16 restoreMinPercent,
                              UInt16 restoreRangePercent,
                              UInt16 restoreClosenessFloorPercent,
                              UInt16 brightenMinPercent,
                              UInt16 brightenRangePercent,
                              UInt16 minEnhanceClosenessPercent,
                              UInt16 coreBoostStartPercent,
                              UInt16 coreRestoreBoostRangePercent,
                              UInt16 coreBrightenBoostRangePercent,
                              UInt16 adaptiveCenterPercent);
void gr_GetReadableTextTuning(UInt16* outRestoreMinPercent,
                              UInt16* outRestoreRangePercent,
                              UInt16* outRestoreClosenessFloorPercent,
                              UInt16* outBrightenMinPercent,
                              UInt16* outBrightenRangePercent,
                              UInt16* outMinEnhanceClosenessPercent,
                              UInt16* outCoreBoostStartPercent,
                              UInt16* outCoreRestoreBoostRangePercent,
                              UInt16* outCoreBrightenBoostRangePercent,
                              UInt16* outAdaptiveCenterPercent);
void gr_SetReadableTextBoldEnabled(TBoolean boldEnabled);
TBoolean gr_GetReadableTextBoldEnabled(void);

//--------------------------------------------------------------

#ifdef __cplusplus
}
#endif

#endif
