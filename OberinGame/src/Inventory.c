#include "Inventory.h"
#include "Toolbox.h"
#include "Common.h"
#include "Creatures.h"
#include "Players.h"
#include "Graphics.h"
#include "Items.h"
#include "Shops.h"
#include "FX.h"
#include "Skills.h"
#include "FileIO.h"
#include "Quest.h"
#include "Async Sound.h"
#include "Resource.h"

#ifdef __cplusplus
extern "C" {
#endif

#ifdef _SERVER

TRect bankRect[kMaxBanks];
TRect templeRect[kMaxTemples];
TRect portalRect[kMaxPortals];
int portalItem[kMaxPortals];
int portalRow[kMaxPortals];
int portalCol[kMaxPortals];

int containerMap[kMapWidth][kMapHeight];
UInt16 tracksMap[kMapWidth][kMapHeight];
inventoryType container[kMaxContainers][kMaxInventorySize];
unsigned long containerDecayTime[kMaxContainers];
unsigned long tracksDecayTime[kMaxTracks];
char tracksNote[kMaxTracks][100];
TBoolean containerEmpty[kMaxContainers];
int containerSpawnType[kMaxContainers];
int containerRow[kMaxContainers];
int containerCol[kMaxContainers];
UInt8 containerID[kMaxContainers];
int tracksRow[kMaxTracks];
int tracksCol[kMaxTracks];
UInt8 tracksID[kMaxTracks];
UInt8 containerLock[kMaxContainers];
UInt8 containerTrap[kMaxContainers];
char containerTrapName[kMaxContainers][20];
UInt8 containerMagicLock[kMaxContainers];
UInt8 containerMagicTrap[kMaxContainers];
char containerMagicTrapName[kMaxContainers][20];
UInt8 containerHidden[kMaxContainers];
char containerName[kMaxContainers][48]; //[15];
char containerGift[kMaxContainers][48]; //[15];
char tracksGift[kMaxContainers][48];
TBoolean containerGM[kMaxContainers];

unsigned long treasureSpawnTime;

extern creatureType creature[kMaxCreatures];
extern UInt16 creatureMap[kMapWidth][kMapHeight];
extern playerType player[kMaxPlayers];
extern TBoolean containerIsCorpse[kMaxContainerTypes];
extern TBoolean containerIsTreasure[kMaxContainerTypes];
extern TBoolean gmCanSpawn[kMaxContainerTypes];
extern TBoolean gmProp[kMaxContainerTypes];

// Treasure and spawn
int currentNumberOfContainers;
int currentNumberOfTracks;
int dungeonTreasureToSpawn;
int fireDungeonTreasureToSpawn;
int sewerTreasureToSpawn;
int lizardTreasureToSpawn;
int iceTreasureToSpawn;
#endif

inventoryType makeList[kMaxInventorySize];
inventoryType localInventory[kMaxInventorySize];
inventoryType pickUpInventory[kMaxInventorySize];
inventoryType bankInventory[kMaxInventorySize];
UInt16 containerState[kMaxScreenElements];
UInt16 tracksState[kMaxScreenElements];
UInt16 bloodStainState[kMaxScreenElements];
UInt16 human[kMaxScreenElements][20];
TBoolean inventorySlotArmed[kMaxInventorySize];
extern TBoolean canWalkOn[kMaxIcons];
extern UInt16 map[kMapWidth][kMapHeight];
extern UInt16 localRightHand;
extern UInt16 localLeftHand;
extern UInt16 localLegs;
extern UInt16 localTorso;
extern UInt16 localFeet;
extern UInt16 localArms;
extern UInt16 localRightFinger;
extern UInt16 localLeftFinger;
extern UInt16 localHead;
extern UInt16 localNeck;
extern UInt16 localHands;
extern UInt16 localWaist;
extern UInt16 localMount;
extern TBoolean canSwimIn[kMaxIcons]; // specifies whether object is water
extern TBoolean doorway[kMaxIcons];
extern TBoolean sign[kMaxIcons];
extern char localContainerName[kStringLength]; //[15];

extern int currentInfoDisplay;
extern itemType itemList[kMaxItems];
extern UInt16 localWeight;
extern int playerAction;               // used for dropping multiple items
extern char playerText[kStringLength]; //[kCommandStringMaxLength];
extern int useSlot;
extern int currentQuestSlot;
extern questType quest[kMaxQuests];

extern UInt8 localClass;
extern int maxSkillLevel[7][kMaxSkills];
extern TBoolean questChar[kMaxScreenElements];

// ----------------------------------------------------------------- //
// void in_GetItemName(int id, char itemName[48], int count)
void in_GetItemName(int id, char itemName[kStringLength], int count)
// ----------------------------------------------------------------- //

{
    // count=0 - return just singular of name                                           ex:  Katana (+10)
    // count=1 - return count + singular of name                                    ex:  1 Katana
    // count>1 - return count + plural of name                                      ex:  2 Katanas
    // count=-1 - return just singular of name                                      ex:  Katana
    // count=-2 - return just singular of name/lower case                   ex:  katana
    // count=kMaxInventoryItemCount+1 - return just singular of name    + GM                            ex:  GM Katana

    char conditionStr[kStringLength]; //[32];
    int i;

    if (id == 0)
    {
        strcpy(itemName, "zzzzzzzzzz");
        return;
    }

    strcpy(itemName, "");

    if (id < 2000) // not key, lock, or quest
    {
        if (!in_CanGroup(id))
        {
            if (count == kMaxInventoryItemCount + 1)
            {
                count = -1;
            }
            else
            {
                if (itemDurabilitySettings[id].maxDurability != -1)
                {
                    if (count > itemDurabilitySettings[id].maxDurability)
                    {
                        strcpy(itemName, "GM ");
                    }
                }
                else if (count > 127)
                {
                    count -= 128;
                    strcpy(itemName, "GM ");
                }
            }
        }
        else if (count > 1)
        {
            tb_IntegerToString(count, itemName);
            strcat(itemName, " ");
        }
    }

    if ((count > 1) && (in_CanGroup(id)))
    {
        const size_t matchedNameLen = strlen(itemName);

        if ((id >= 4000) && (id < 5000))
            strcat(itemName, "Scroll");
        if ((strlen(itemName) == matchedNameLen) && (id == kKindling))            strcat(itemName, "Bundles of Kindling");
        if ((strlen(itemName) == matchedNameLen) && (id == kFishSteak))            strcat(itemName, "Fish Steaks");
        if ((strlen(itemName) == matchedNameLen) && (id == kCookedSteak))            strcat(itemName, "Steaks");
        if ((strlen(itemName) == matchedNameLen) && (id == kRawSteak))            strcat(itemName, "Raw Steaks");
        if ((strlen(itemName) == matchedNameLen) && (id == kLoafOfBread))            strcat(itemName, "Loaves of Bread");
        if ((strlen(itemName) == matchedNameLen) && (id == kCandy))            strcat(itemName, "Pieces of Candy");

        if ((strlen(itemName) == matchedNameLen) && (id == kRedEgg))            strcat(itemName, "Red Eggs");
        if ((strlen(itemName) == matchedNameLen) && (id == kPurpleEgg))            strcat(itemName, "Purple Eggs");
        if ((strlen(itemName) == matchedNameLen) && (id == kGreenEgg))            strcat(itemName, "Green Eggs");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlueEgg))            strcat(itemName, "Blue Eggs");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlackEgg))            strcat(itemName, "Black Eggs");
        if ((strlen(itemName) == matchedNameLen) && (id == kIndigoEgg))            strcat(itemName, "Indigo Eggs");

        if ((strlen(itemName) == matchedNameLen) && (id == kBlueFlag))            strcat(itemName, "Blue Flags");
        if ((strlen(itemName) == matchedNameLen) && (id == kRedFlag))            strcat(itemName, "Red Flags");
        if ((strlen(itemName) == matchedNameLen) && (id == kGreenFlag))            strcat(itemName, "Green Flags");
        if ((strlen(itemName) == matchedNameLen) && (id == kYellowFlag))            strcat(itemName, "Yellow Flags");

        if ((strlen(itemName) == matchedNameLen) && (id == kApple))            strcat(itemName, "Apples");
        if ((strlen(itemName) == matchedNameLen) && (id == kBanana))            strcat(itemName, "Bananas");

        if ((strlen(itemName) == matchedNameLen) && (id == kOrbOfSeeing))            strcat(itemName, "Orbs of Seeing");
        if ((strlen(itemName) == matchedNameLen) && (id == kRedRose))            strcat(itemName, "Red Roses");
        if ((strlen(itemName) == matchedNameLen) && (id == kYellowRose))            strcat(itemName, "Yellow Roses");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlackRose))            strcat(itemName, "Black Roses");
        // Dave
        if ((strlen(itemName) == matchedNameLen) && (id == kBlueRose))            strcat(itemName, "Blue Roses");
        if ((strlen(itemName) == matchedNameLen) && (id == kPurpleRose))            strcat(itemName, "Purple Roses");

        if ((strlen(itemName) == matchedNameLen) && (id == kSpiderFang))            strcat(itemName, "Spider Fangs");
        if ((strlen(itemName) == matchedNameLen) && (id == kScorpionStinger))            strcat(itemName, "Scorpion Stingers");

        if ((strlen(itemName) == matchedNameLen) && (id == kGrayWizardHat))            strcat(itemName, "Gray Wizard Hats");
        if ((strlen(itemName) == matchedNameLen) && (id == kLightBlueWizardHat))            strcat(itemName, "Light Blue Wizard Hats");
        if ((strlen(itemName) == matchedNameLen) && (id == kRedWizardHat))            strcat(itemName, "Red Wizard Hats");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlueWizardHat))            strcat(itemName, "Blue Wizard Hats");
        if ((strlen(itemName) == matchedNameLen) && (id == kBrownWizardHat))            strcat(itemName, "Brown Wizard Hats");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlackWizardHat))            strcat(itemName, "Black Wizard Hats");
        if ((strlen(itemName) == matchedNameLen) && (id == kGreenWizardHat))            strcat(itemName, "Green Wizard Hats");
        if ((strlen(itemName) == matchedNameLen) && (id == kPurpleWizardHat))            strcat(itemName, "Purple Wizard Hats");
        if ((strlen(itemName) == matchedNameLen) && (id == kYellowWizardHat))            strcat(itemName, "Yellow Wizard Hats");

        if ((strlen(itemName) == matchedNameLen) && (id == kGrayJesterHat))            strcat(itemName, "Gray Jester Hats");
        if ((strlen(itemName) == matchedNameLen) && (id == kLightBlueJesterHat))            strcat(itemName, "Light Blue Jester Hats");
        if ((strlen(itemName) == matchedNameLen) && (id == kRedJesterHat))            strcat(itemName, "Red Jester Hats");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlueJesterHat))            strcat(itemName, "Blue Jester Hats");
        if ((strlen(itemName) == matchedNameLen) && (id == kBrownJesterHat))            strcat(itemName, "Brown Jester Hats");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlackJesterHat))            strcat(itemName, "Black Jester Hats");
        if ((strlen(itemName) == matchedNameLen) && (id == kGreenJesterHat))            strcat(itemName, "Green Jester Hats");
        if ((strlen(itemName) == matchedNameLen) && (id == kPurpleJesterHat))            strcat(itemName, "Purple Jester Hats");
        if ((strlen(itemName) == matchedNameLen) && (id == kYellowJesterHat))            strcat(itemName, "Yellow Jester Hats");

        if ((strlen(itemName) == matchedNameLen) && (id == kGoldCrown))            strcat(itemName, "Gold Crowns");

        if ((strlen(itemName) == matchedNameLen) && (id == kEmptyBottle))            strcat(itemName, "Empty Bottles");
        if ((strlen(itemName) == matchedNameLen) && (id == kSextant))            strcat(itemName, "Sextants");
        if ((strlen(itemName) == matchedNameLen) && (id == kShears))            strcat(itemName, "Pairs of Shears");
        if ((strlen(itemName) == matchedNameLen) && (id == kRatTail))            strcat(itemName, "Rat Tails");
        if ((strlen(itemName) == matchedNameLen) && (id == kLog))            strcat(itemName, "Logs");
        if ((strlen(itemName) == matchedNameLen) && (id == kFerriteOre))            strcat(itemName, "Ferrite");
        if ((strlen(itemName) == matchedNameLen) && (id == kEtherite))            strcat(itemName, "Etherite");
        if ((strlen(itemName) == matchedNameLen) && (id == kEtheriteWood))            strcat(itemName, "Extracted Etherite from the Log");
        if ((strlen(itemName) == matchedNameLen) && (id == kEtheriteFerrite))            strcat(itemName, "Extracted Etherite from the Ferrite");
        // Dave
        if ((strlen(itemName) == matchedNameLen) && (id == kBlackEtherite))            strcat(itemName, "Extracted Etherite from the Black Ferrite");
        if ((strlen(itemName) == matchedNameLen) && (id == kIngot))            strcat(itemName, "Ingots");
        if ((strlen(itemName) == matchedNameLen) && (id == kFishingPole))            strcat(itemName, "Fishing Poles");
        if ((strlen(itemName) == matchedNameLen) && (id == kLobsterPole))            strcat(itemName, "Lobster Poles");
        if ((strlen(itemName) == matchedNameLen) && (id == kEelPole))            strcat(itemName, "Eel Poles");
        if ((strlen(itemName) == matchedNameLen) && (id == kTrout))            strcat(itemName, "Trout");
        if ((strlen(itemName) == matchedNameLen) && (id == kRaft))            strcat(itemName, "Rafts");
        if ((strlen(itemName) == matchedNameLen) && (id == kTrap))            strcat(itemName, "Traps");
        if ((strlen(itemName) == matchedNameLen) && (id == kLock))            strcat(itemName, "Locks");
        if ((strlen(itemName) == matchedNameLen) && (id == kBandage))            strcat(itemName, "Bandages");
        if ((strlen(itemName) == matchedNameLen) && (id == kEelPie))            strcat(itemName, "Eel Pies");
        if ((strlen(itemName) == matchedNameLen) && (id == kLobsterPie))            strcat(itemName, "Lobster Pies");
        if ((strlen(itemName) == matchedNameLen) && (id == kDriedTrout))            strcat(itemName, "Dried Trout");
        if ((strlen(itemName) == matchedNameLen) && (id == kApplePie))            strcat(itemName, "Apple Pies");
        if ((strlen(itemName) == matchedNameLen) && (id == kGingerBread))            strcat(itemName, "Ginger Breads");
        if ((strlen(itemName) == matchedNameLen) && (id == kOatMealCake))            strcat(itemName, "Oat Meal Cakes");
        if ((strlen(itemName) == matchedNameLen) && (id == kLobsterSoup))            strcat(itemName, "Lobster Soups");
        if ((strlen(itemName) == matchedNameLen) && (id == kMugOfAle))            strcat(itemName, "Mugs Of Ale");
        if ((strlen(itemName) == matchedNameLen) && (id == kBoiledLobster))            strcat(itemName, "Boiled Lobsters");
        if ((strlen(itemName) == matchedNameLen) && (id == kBagOfFlour))            strcat(itemName, "Bags of Flour");
        if ((strlen(itemName) == matchedNameLen) && (id == kBananaPie))            strcat(itemName, "Banana Pies");
        if ((strlen(itemName) == matchedNameLen) && (id == kRoastedGaperStalk))            strcat(itemName, "Roasted Gaper Stalks");
        if ((strlen(itemName) == matchedNameLen) && (id == kRubbish))            strcat(itemName, "Useless Objects");
        if ((strlen(itemName) == matchedNameLen) && (id == kRubbishh))            strcat(itemName, "Useless Objects");
        if ((strlen(itemName) == matchedNameLen) && (id == kRubbishhh))            strcat(itemName, "Useless Objects");
        if ((strlen(itemName) == matchedNameLen) && (id == kLeatherBelt))            strcat(itemName, "Leather Belts");
        if ((strlen(itemName) == matchedNameLen) && (id == kAncientTome))            strcat(itemName, "Ancient Tomes");
        if ((strlen(itemName) == matchedNameLen) && (id == kIceCrystal))            strcat(itemName, "Ice Crystals");

        if ((strlen(itemName) == matchedNameLen) && (id == kGoldMirror))            strcat(itemName, "Gold Mirrors");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlueTicket))            strcat(itemName, "Blue Tickets");
        if ((strlen(itemName) == matchedNameLen) && (id == kBookOfTheDead))            strcat(itemName, "Books of the Dead");
        if ((strlen(itemName) == matchedNameLen) && (id == kMagicRune))            strcat(itemName, "Magic Runes");
        if ((strlen(itemName) == matchedNameLen) && (id == kSilverDragonClaw))            strcat(itemName, "Silver Dragon Claws");
        if ((strlen(itemName) == matchedNameLen) && (id == kRubyHeart))            strcat(itemName, "Ruby Hearts");
        if ((strlen(itemName) == matchedNameLen) && (id == kBookOfTheStars))            strcat(itemName, "Books of the Stars");
        if ((strlen(itemName) == matchedNameLen) && (id == kKingsSeal))            strcat(itemName, "King's Seals");
        if ((strlen(itemName) == matchedNameLen) && (id == kCrystalFlask))            strcat(itemName, "Crystal Flasks");
        if ((strlen(itemName) == matchedNameLen) && (id == kSilverLeaf))            strcat(itemName, "Silver Leaves");
        if ((strlen(itemName) == matchedNameLen) && (id == kTomeOfTheDamned))            strcat(itemName, "Tomes of the Damned");
        if ((strlen(itemName) == matchedNameLen) && (id == kTomeOfLife))            strcat(itemName, "Tomes of Life");
        if ((strlen(itemName) == matchedNameLen) && (id == kGoldenFleece))            strcat(itemName, "Golden Fleeces");
        if ((strlen(itemName) == matchedNameLen) && (id == kGuildHallDeed))            strcat(itemName, "Guild Hall Deeds");
        if ((strlen(itemName) == matchedNameLen) && (id == kHouseDeed))            strcat(itemName, "House Deeds");

        if ((strlen(itemName) == matchedNameLen) && (id == kCrystalSkull))            strcat(itemName, "Shattered Crystal Skulls");
        if ((strlen(itemName) == matchedNameLen) && (id == kCrystalSkullPure))            strcat(itemName, "Crystal Skull");
        if ((strlen(itemName) == matchedNameLen) && (id == kKingsPortrait))            strcat(itemName, "King's Portraits");
        if ((strlen(itemName) == matchedNameLen) && (id == kPrayerRug))            strcat(itemName, "Prayer Rugs");

        if ((strlen(itemName) == matchedNameLen) && (id == kGrayShirt))            strcat(itemName, "Gray Shirts");
        if ((strlen(itemName) == matchedNameLen) && (id == kLightBlueShirt))            strcat(itemName, "Light Blue Shirts");
        if ((strlen(itemName) == matchedNameLen) && (id == kRedShirt))            strcat(itemName, "Red Shirts");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlueShirt))            strcat(itemName, "Blue Shirts");
        if ((strlen(itemName) == matchedNameLen) && (id == kBrownShirt))            strcat(itemName, "Brown Shirts");
        if ((strlen(itemName) == matchedNameLen) && (id == KBlackShirt))            strcat(itemName, "Black Shirts");
        if ((strlen(itemName) == matchedNameLen) && (id == kGreenShirt))            strcat(itemName, "Green Shirts");
        if ((strlen(itemName) == matchedNameLen) && (id == kPurpleShirt))            strcat(itemName, "Purple Shirts");
        if ((strlen(itemName) == matchedNameLen) && (id == kYellowShirt))            strcat(itemName, "Yellow Shirts");

        if ((strlen(itemName) == matchedNameLen) && (id == kLightBlueBoots))            strcat(itemName, "Pairs of Light Blue Boots");
        if ((strlen(itemName) == matchedNameLen) && (id == kRedBoots))            strcat(itemName, "Pairs of Red Boots");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlueBoots))            strcat(itemName, "Pairs of Blue Boots");
        if ((strlen(itemName) == matchedNameLen) && (id == kBrownBoots))            strcat(itemName, "Pairs of Brown Boots");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlackBoots))            strcat(itemName, "Pairs of Black Boots");
        if ((strlen(itemName) == matchedNameLen) && (id == kGreenBoots))            strcat(itemName, "Pairs of Green Boots");
        if ((strlen(itemName) == matchedNameLen) && (id == kPurpleBoots))            strcat(itemName, "Pairs of Purple Boots");
        if ((strlen(itemName) == matchedNameLen) && (id == kYellowBoots))            strcat(itemName, "Pairs of Yellow Boots");
        if ((strlen(itemName) == matchedNameLen) && (id == kGrayBoots))            strcat(itemName, "Pairs of Gray Boots");

        if ((strlen(itemName) == matchedNameLen) && (id == kGrayPants))            strcat(itemName, "Pairs of Gray Pants");
        if ((strlen(itemName) == matchedNameLen) && (id == kLightBluePants))            strcat(itemName, "Pairs of Light Blue Pants");
        if ((strlen(itemName) == matchedNameLen) && (id == kRedPants))            strcat(itemName, "Pairs of Red Pants");
        if ((strlen(itemName) == matchedNameLen) && (id == kBluePants))            strcat(itemName, "Pairs of Blue Pants");
        if ((strlen(itemName) == matchedNameLen) && (id == kBrownPants))            strcat(itemName, "Pairs of Brown Pants");
        if ((strlen(itemName) == matchedNameLen) && (id == KBlackPants))            strcat(itemName, "Pairs of Black Pants");
        if ((strlen(itemName) == matchedNameLen) && (id == kGreenPants))            strcat(itemName, "Pairs of Green Pants");
        if ((strlen(itemName) == matchedNameLen) && (id == kPurplePants))            strcat(itemName, "Pairs of Purple Pants");
        if ((strlen(itemName) == matchedNameLen) && (id == kYellowPants))            strcat(itemName, "Pairs of Yellow Pants");

        if ((strlen(itemName) == matchedNameLen) && (id == kRoyalRobe))            strcat(itemName, "Royal Robes");
        if ((strlen(itemName) == matchedNameLen) && (id == kGMRobe))            strcat(itemName, "GM Robes");
        if ((strlen(itemName) == matchedNameLen) && (id == kGrayRobe))            strcat(itemName, "Gray Robes");
        if ((strlen(itemName) == matchedNameLen) && (id == kLightBlueRobe))            strcat(itemName, "Light Blue Robes");
        if ((strlen(itemName) == matchedNameLen) && (id == kRedRobe))            strcat(itemName, "Red Robes");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlueRobe))            strcat(itemName, "Blue Robes");
        if ((strlen(itemName) == matchedNameLen) && (id == kBrownRobe))            strcat(itemName, "Brown Robes");
        if ((strlen(itemName) == matchedNameLen) && (id == KBlackRobe))            strcat(itemName, "Black Robes");
        if ((strlen(itemName) == matchedNameLen) && (id == kGreenRobe))            strcat(itemName, "Green Robes");
        if ((strlen(itemName) == matchedNameLen) && (id == kPurpleRobe))            strcat(itemName, "Purple Robes");
        if ((strlen(itemName) == matchedNameLen) && (id == kYellowRobe))            strcat(itemName, "Yellow Robes");
        if ((strlen(itemName) == matchedNameLen) && (id == kOrangeRobe))            strcat(itemName, "Orange Robes");
        if ((strlen(itemName) == matchedNameLen) && (id == kWhiteRobe))            strcat(itemName, "White Robes");
        if ((strlen(itemName) == matchedNameLen) && (id == kSandyBrownRobe))            strcat(itemName, "Sandy Brown Robes");
        if ((strlen(itemName) == matchedNameLen) && (id == kSlateRobe))            strcat(itemName, "Slate Robes");
        if ((strlen(itemName) == matchedNameLen) && (id == kLotusRobe))            strcat(itemName, "Lotus Robes");
        if ((strlen(itemName) == matchedNameLen) && (id == kCopperRobe))            strcat(itemName, "Copper Robes");
        if ((strlen(itemName) == matchedNameLen) && (id == kDarkJadeRobe))            strcat(itemName, "Dark Jade Robes");
        if ((strlen(itemName) == matchedNameLen) && (id == kAquaRobe))            strcat(itemName, "Aqua Robes");
        if ((strlen(itemName) == matchedNameLen) && (id == kJamRobe))            strcat(itemName, "Jam Robes");
        if ((strlen(itemName) == matchedNameLen) && (id == kPeachRobe))            strcat(itemName, "Peach Robes");
        if ((strlen(itemName) == matchedNameLen) && (id == kHibiscusRobe))            strcat(itemName, "Hibiscus Robes");
        if ((strlen(itemName) == matchedNameLen) && (id == kPlumRobe))            strcat(itemName, "Plum Robes");
        if ((strlen(itemName) == matchedNameLen) && (id == kPearlRobe))            strcat(itemName, "Pearl Robes");
        if ((strlen(itemName) == matchedNameLen) && (id == kVioletRobe))            strcat(itemName, "Violet Robes");
        if ((strlen(itemName) == matchedNameLen) && (id == kIndigoRobe))            strcat(itemName, "Indigo Robes");
        if ((strlen(itemName) == matchedNameLen) && (id == kAmethystRobe))            strcat(itemName, "Amethyst Robes");
        if ((strlen(itemName) == matchedNameLen) && (id == kUniversityRobe))            strcat(itemName, "University Robes");
        if ((strlen(itemName) == matchedNameLen) && (id == kCobaltRobe))            strcat(itemName, "Cobalt Robes");
        if ((strlen(itemName) == matchedNameLen) && (id == kMaraliMossRobe))            strcat(itemName, "Marali Moss Robes");
        if ((strlen(itemName) == matchedNameLen) && (id == kOliveRobe))            strcat(itemName, "Olive Robes");
        if ((strlen(itemName) == matchedNameLen) && (id == kWelifPineRobe))            strcat(itemName, "Welif Pine Robes");
        if ((strlen(itemName) == matchedNameLen) && (id == kMharineRobe))            strcat(itemName, "Mharine Robes");
        if ((strlen(itemName) == matchedNameLen) && (id == kLavenderRobe))            strcat(itemName, "Lavender Robes");
        if ((strlen(itemName) == matchedNameLen) && (id == kGrayRobeProtection))            strcat(itemName, "Gray Robes of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kLightBlueRobeProtection))            strcat(itemName, "Light Blue Robes of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kRedRobeProtection))            strcat(itemName, "Red Robes of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlueRobeProtection))            strcat(itemName, "Blue Robes of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kBrownRobeProtection))            strcat(itemName, "Brown Robes of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlackRobeProtection))            strcat(itemName, "Black Robes of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kGreenRobeProtection))            strcat(itemName, "Green Robes of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kPurpleRobeProtection))            strcat(itemName, "Purple Robes of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kYellowRobeProtection))            strcat(itemName, "Yellow Robes of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kSandyBrownRobeProtection))            strcat(itemName, "Sandy Brown Robes of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kSlateRobeProtection))            strcat(itemName, "Slate Robes of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kLotusRobeProtection))            strcat(itemName, "Lotus Robes of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kCopperRobeProtection))            strcat(itemName, "Copper Robes of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kDarkJadeRobeProtection))            strcat(itemName, "Dark Jade Robes of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kAquaRobeProtection))            strcat(itemName, "Aqua Robes of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kJamRobeProtection))            strcat(itemName, "Jam Robes of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kPeachRobeProtection))            strcat(itemName, "Peach Robes of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kHibiscusRobeProtection))            strcat(itemName, "Hibiscus Robes of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kPlumRobeProtection))            strcat(itemName, "Plum Robes of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kPearlRobeProtection))            strcat(itemName, "Pearl Robes of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kVioletRobeProtection))            strcat(itemName, "Violet Robes of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kIndigoRobeProtection))            strcat(itemName, "Indigo Robes of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kAmethystRobeProtection))            strcat(itemName, "Amethyst Robes of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kUniversityRobeProtection))            strcat(itemName, "University Robes of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kCobaltRobeProtection))            strcat(itemName, "Cobalt Robes of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kMaraliMossRobeProtection))            strcat(itemName, "Marali Moss Robes of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kOliveRobeProtection))            strcat(itemName, "Olive Robes of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kWelifPineRobeProtection))            strcat(itemName, "Welif Pine Robes of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kMharineRobeProtection))            strcat(itemName, "Mharine Robes of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kLavenderRobeProtection))            strcat(itemName, "Lavender Robes of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kOrangeRobeProtection))            strcat(itemName, "Orange Robes of Protection");

        if ((strlen(itemName) == matchedNameLen) && (id == kGrayRobeResistance))            strcat(itemName, "Gray Robes of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kLightBlueRobeResistance))            strcat(itemName, "Light Blue Robes of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kRedRobeResistance))            strcat(itemName, "Red Robes of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlueRobeResistance))            strcat(itemName, "Blue Robes of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kBrownRobeResistance))            strcat(itemName, "Brown Robes of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == KBlackRobeResistance))            strcat(itemName, "Black Robes of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kGreenRobeResistance))            strcat(itemName, "Green Robes of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kPurpleRobeResistance))            strcat(itemName, "Purple Robes of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kYellowRobeResistance))            strcat(itemName, "Yellow Robes of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kSandyBrownRobeResistance))            strcat(itemName, "Sandy Brown Robes of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kSlateRobeResistance))            strcat(itemName, "Slate Robes of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kLotusRobeResistance))            strcat(itemName, "Lotus Robes of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kCopperRobeResistance))            strcat(itemName, "Copper Robes of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kDarkJadeRobeResistance))            strcat(itemName, "Dark Jade Robes of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kAquaRobeResistance))            strcat(itemName, "Aqua Robes of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kJamRobeResistance))            strcat(itemName, "Jam Robes of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kPeachRobeResistance))            strcat(itemName, "Peach Robes of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kHibiscusRobeResistance))            strcat(itemName, "Hibiscus Robes of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kPlumRobeResistance))            strcat(itemName, "Plum Robes of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kPearlRobeResistance))            strcat(itemName, "Pearl Robes of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kVioletRobeResistance))            strcat(itemName, "Violet Robes of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kIndigoRobeResistance))            strcat(itemName, "Indigo Robes of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kAmethystRobeResistance))            strcat(itemName, "Amethyst Robes of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kUniversityRobeResistance))            strcat(itemName, "University Robes of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kCobaltRobeResistance))            strcat(itemName, "Cobalt Robes of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kMaraliMossRobeResistance))            strcat(itemName, "Marali Moss Robes of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kOliveRobeResistance))            strcat(itemName, "Olive Robes of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kWelifPineRobeResistance))            strcat(itemName, "Welif Pine Robes of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kMharineRobeResistance))            strcat(itemName, "Mharine Robes of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kLavenderRobeResistance))            strcat(itemName, "Lavender Robes of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kOrangeRobeResistance))            strcat(itemName, "Orange Robes of Resistance");

        if ((strlen(itemName) == matchedNameLen) && (id == kLobster))            strcat(itemName, "Lobsters");
        if ((strlen(itemName) == matchedNameLen) && (id == kSkull))            strcat(itemName, "Skulls");

        // else if (id==kMiningShovel)              strcat(itemName,"Mining Shovels");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlacksmithHammer))            strcat(itemName, "Blacksmith Hammers");
        if ((strlen(itemName) == matchedNameLen) && (id == kCarvingKnife))            strcat(itemName, "Carving Knives");
        if ((strlen(itemName) == matchedNameLen) && (id == kMiningAxe))            strcat(itemName, "Mining Axes");
        if ((strlen(itemName) == matchedNameLen) && (id == kCoalAxe))            strcat(itemName, "Coal Axes");

        if ((strlen(itemName) == matchedNameLen) && (id == kHandAxe))            strcat(itemName, "Hand Axes");
        if ((strlen(itemName) == matchedNameLen) && (id == kHandAxeDurability))            strcat(itemName, "Hand Axes of Durability");
        if ((strlen(itemName) == matchedNameLen) && (id == kHandAxePower))            strcat(itemName, "Hand Axes of Power");
        if ((strlen(itemName) == matchedNameLen) && (id == kHandAxeSpeed))            strcat(itemName, "Hand Axes of Speed");
        if ((strlen(itemName) == matchedNameLen) && (id == kHandAxeSilver))            strcat(itemName, "Silver Hand Axes");
        if ((strlen(itemName) == matchedNameLen) && (id == kHandAxePoison))            strcat(itemName, "Poison Hand Axes");

        if ((strlen(itemName) == matchedNameLen) && (id == kCentaurMiningAxe))            strcat(itemName, "Centaur Mining Axes");
        if ((strlen(itemName) == matchedNameLen) && (id == kDwarvenHandAxe))            strcat(itemName, "Dwarven Hand Axes");
        if ((strlen(itemName) == matchedNameLen) && (id == kDwarvenMiningAxe))            strcat(itemName, "Dwarven Mining Axes");
        if ((strlen(itemName) == matchedNameLen) && (id == kAmberAxe))            strcat(itemName, "Amber Axes");
        if ((strlen(itemName) == matchedNameLen) && (id == kWoodworkingTools))            strcat(itemName, "Sets of Woodworking Tools");
        if ((strlen(itemName) == matchedNameLen) && (id == kTinkeringTools))            strcat(itemName, "Sets of Tinkering Tools");
        if ((strlen(itemName) == matchedNameLen) && (id == kPackOfNails))            strcat(itemName, "Packs of Nails");
        if ((strlen(itemName) == matchedNameLen) && (id == kBoard))            strcat(itemName, "Boards");
        if ((strlen(itemName) == matchedNameLen) && (id == kArrow))            strcat(itemName, "Arrows");
        if ((strlen(itemName) == matchedNameLen) && (id == kBolt))            strcat(itemName, "Bolts");

        // else if (id==kBlankScroll)               strcat(itemName,"Blank Scrolls");

        if ((strlen(itemName) == matchedNameLen) && (id == kLesserHealPotion))            strcat(itemName, "Lesser Heal Potions");
        if ((strlen(itemName) == matchedNameLen) && (id == kGreaterHealPotion))            strcat(itemName, "Greater Heal Potions");
        if ((strlen(itemName) == matchedNameLen) && (id == kFullHealPotion))            strcat(itemName, "Full Heal Potions");
        if ((strlen(itemName) == matchedNameLen) && (id == kGreaterManaPotion))            strcat(itemName, "Greater Mana Potions");

        if ((strlen(itemName) == matchedNameLen) && (id == kLesserManaPotion))            strcat(itemName, "Lesser Mana Potions");

        if ((strlen(itemName) == matchedNameLen) && (id == kLesserDetoxifyPotion))            strcat(itemName, "Lesser Detoxify Potions");
        if ((strlen(itemName) == matchedNameLen) && (id == kGreaterDetoxifyPotion))            strcat(itemName, "Greater Detoxify Potions");
        if ((strlen(itemName) == matchedNameLen) && (id == kFullDetoxifyPotion))            strcat(itemName, "Full Detoxify Potions");

        if ((strlen(itemName) == matchedNameLen) && (id == kStrengthPotion))            strcat(itemName, "Strength Potions");
        if ((strlen(itemName) == matchedNameLen) && (id == kAgilityPotion))            strcat(itemName, "Agility Potions");
        if ((strlen(itemName) == matchedNameLen) && (id == kElevateMindPotion))            strcat(itemName, "Elevate Mind Potions");
        if ((strlen(itemName) == matchedNameLen) && (id == kNightVisionPotion))            strcat(itemName, "Night Vision Potions");
        if ((strlen(itemName) == matchedNameLen) && (id == kOpportunityPotion))            strcat(itemName, "Opportunity Potions");
        if ((strlen(itemName) == matchedNameLen) && (id == kInvisibilityPotion))            strcat(itemName, "Invisibility Potions");
        if ((strlen(itemName) == matchedNameLen) && (id == kNourishPotion))            strcat(itemName, "Nourish Potions");

        if ((strlen(itemName) == matchedNameLen) && (id == kPoison))            strcat(itemName, "Bottles of Poison");

        if ((strlen(itemName) == matchedNameLen) && (id == kDiamond))            strcat(itemName, "Diamonds");

        if ((strlen(itemName) == matchedNameLen) && (id == kGreenCrystal))            strcat(itemName, "Green Crystals");
        if ((strlen(itemName) == matchedNameLen) && (id == kRedCrystal))            strcat(itemName, "Red Crystals");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlueCrystal))            strcat(itemName, "Blue Crystals");
        if ((strlen(itemName) == matchedNameLen) && (id == kPurpleCrystal))            strcat(itemName, "Purple Crystals");
        if ((strlen(itemName) == matchedNameLen) && (id == kOrangeCrystal))            strcat(itemName, "Orange Crystals");
        if ((strlen(itemName) == matchedNameLen) && (id == kYellowCrystal))            strcat(itemName, "Yellow Crystals");
        if ((strlen(itemName) == matchedNameLen) && (id == kFireCrystal))            strcat(itemName, "Fire Crystals");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlackCrystal))            strcat(itemName, "Black Crystals");

        if ((strlen(itemName) == matchedNameLen) && (id == kPureGreenCrystal))            strcat(itemName, "Pure Green Crystals");
        if ((strlen(itemName) == matchedNameLen) && (id == kPureRedCrystal))            strcat(itemName, "Pure Red Crystals");
        if ((strlen(itemName) == matchedNameLen) && (id == kPureBlueCrystal))            strcat(itemName, "Pure Blue Crystals");
        if ((strlen(itemName) == matchedNameLen) && (id == kPurePurpleCrystal))            strcat(itemName, "Pure Purple Crystals");
        if ((strlen(itemName) == matchedNameLen) && (id == kPureOrangeCrystal))            strcat(itemName, "Pure Orange Crystals");
        if ((strlen(itemName) == matchedNameLen) && (id == kPureYellowCrystal))            strcat(itemName, "Pure Yellow Crystals");
        if ((strlen(itemName) == matchedNameLen) && (id == kPureFireCrystal))            strcat(itemName, "Pure Fire Crystals");
        if ((strlen(itemName) == matchedNameLen) && (id == kPureBlackCrystal))            strcat(itemName, "Pure Black Crystals");
        if ((strlen(itemName) == matchedNameLen) && (id == kPureIceCrystal))            strcat(itemName, "Pure Ice Crystals");

        if ((strlen(itemName) == matchedNameLen) && (id == kInfusedGreen))            strcat(itemName, "Infused Green Crystals");
        if ((strlen(itemName) == matchedNameLen) && (id == kInfusedRed))            strcat(itemName, "Infused Red Crystals");
        if ((strlen(itemName) == matchedNameLen) && (id == kInfusedBlue))            strcat(itemName, "Infused Blue Crystals");
        if ((strlen(itemName) == matchedNameLen) && (id == kInfusedYellow))            strcat(itemName, "Infused Yellow Crystals");
        if ((strlen(itemName) == matchedNameLen) && (id == kInfusedOrange))            strcat(itemName, "Infused Orange Crystals");
        if ((strlen(itemName) == matchedNameLen) && (id == kInfusedPurple))            strcat(itemName, "Infused Purple Crystals");
        if ((strlen(itemName) == matchedNameLen) && (id == kInfusedBlack))            strcat(itemName, "Infused Black Crystals");
        if ((strlen(itemName) == matchedNameLen) && (id == kInfusedPGreen))            strcat(itemName, "Infused Pure Green Crystals");
        if ((strlen(itemName) == matchedNameLen) && (id == kInfusedPRed))            strcat(itemName, "Infused Pure Red Crystals");
        if ((strlen(itemName) == matchedNameLen) && (id == kInfusedPBlue))            strcat(itemName, "Infused Pure Blue Crystals");
        if ((strlen(itemName) == matchedNameLen) && (id == kInfusedPYellow))            strcat(itemName, "Infused Pure Yellow Crystals");
        if ((strlen(itemName) == matchedNameLen) && (id == kInfusedPOrange))            strcat(itemName, "Infused Pure Orange Crystals");
        if ((strlen(itemName) == matchedNameLen) && (id == kInfusedPPurple))            strcat(itemName, "Infused Pure Purple Crystals");
        if ((strlen(itemName) == matchedNameLen) && (id == kInfusedPBlack))            strcat(itemName, "Infused Pure Black Crystals");
        if ((strlen(itemName) == matchedNameLen) && (id == kInfusedFire))            strcat(itemName, "Infused Fire Crystals");
        if ((strlen(itemName) == matchedNameLen) && (id == kInfusedIce))            strcat(itemName, "Infused Ice Crystals");
        if ((strlen(itemName) == matchedNameLen) && (id == kInfusedCS))            strcat(itemName, "Infused Crystal Skulls");

        if ((strlen(itemName) == matchedNameLen) && (id == kBrigandHead))            strcat(itemName, "Brigand Heads");
        if ((strlen(itemName) == matchedNameLen) && (id == kSorcererHead))            strcat(itemName, "Sorcerer Heads");
        if ((strlen(itemName) == matchedNameLen) && (id == kPirateHead))            strcat(itemName, "Pirate Heads");

        if ((strlen(itemName) == matchedNameLen) && (id == kRuby))            strcat(itemName, "Rubies");
        if ((strlen(itemName) == matchedNameLen) && (id == kQueensRuby))            strcat(itemName, "Queen's Rubies");

        if ((strlen(itemName) == matchedNameLen) && (id == kCrystalRing))            strcat(itemName, "Crystal Rings");
        if ((strlen(itemName) == matchedNameLen) && (id == kPlatinumRing))            strcat(itemName, "Platinum Rings");
        if ((strlen(itemName) == matchedNameLen) && (id == kGoldRing))            strcat(itemName, "Gold Rings");
        if ((strlen(itemName) == matchedNameLen) && (id == kSilverRing))            strcat(itemName, "Silver Rings");

        if ((strlen(itemName) == matchedNameLen) && (id == kDragonStoneRing))            strcat(itemName, "Dragon Stone Rings");
        if ((strlen(itemName) == matchedNameLen) && (id == kElementalRing))            strcat(itemName, "Elemental Rings");
        if ((strlen(itemName) == matchedNameLen) && (id == kPoisonRing))            strcat(itemName, "Rings of Immunity");
        if ((strlen(itemName) == matchedNameLen) && (id == kNeptunesRing))            strcat(itemName, "Neptune's Rings");
        if ((strlen(itemName) == matchedNameLen) && (id == kHadesRing))            strcat(itemName, "Hades Rings");
        if ((strlen(itemName) == matchedNameLen) && (id == kManaRing))            strcat(itemName, "Mana Rings");
        if ((strlen(itemName) == matchedNameLen) && (id == kDruidRing))            strcat(itemName, "Druid Rings");
        if ((strlen(itemName) == matchedNameLen) && (id == kChaosRing))            strcat(itemName, "Chaos Rings");
        if ((strlen(itemName) == matchedNameLen) && (id == kRingOfLife))            strcat(itemName, "Rings of Life");

        if ((strlen(itemName) == matchedNameLen) && (id == kSilverNecklace))            strcat(itemName, "Silver Necklaces");

        if ((strlen(itemName) == matchedNameLen) && (id == kShaft))            strcat(itemName, "Shafts");
        if ((strlen(itemName) == matchedNameLen) && (id == kFeather))            strcat(itemName, "Feathers");
        if ((strlen(itemName) == matchedNameLen) && (id == kRollOfCloth))            strcat(itemName, "Rolls of Cloth");
        if ((strlen(itemName) == matchedNameLen) && (id == kTurtleShell))            strcat(itemName, "Turtle Shells");
        if ((strlen(itemName) == matchedNameLen) && (id == kBundleOfWool))            strcat(itemName, "Bundles of Wool");

        if ((strlen(itemName) == matchedNameLen) && (id == kBrackenSeed))            strcat(itemName, "Bracken Seeds"); //
        if ((strlen(itemName) == matchedNameLen) && (id == kGinseng))            strcat(itemName, "Ginsengs"); //
        if ((strlen(itemName) == matchedNameLen) && (id == kLotusFlower))            strcat(itemName, "Lotus Flowers"); //
        if ((strlen(itemName) == matchedNameLen) && (id == kMandrakeRoot))            strcat(itemName, "Mandrake Roots"); //
        if ((strlen(itemName) == matchedNameLen) && (id == kAmber))            strcat(itemName, "Ambers");
        if ((strlen(itemName) == matchedNameLen) && (id == kAmberFossil))            strcat(itemName, "Amber Fossils");
        if ((strlen(itemName) == matchedNameLen) && (id == kLionTooth))            strcat(itemName, "Lion Teeth");
        if ((strlen(itemName) == matchedNameLen) && (id == kLionBalm))            strcat(itemName, "Lion Balms");
        if ((strlen(itemName) == matchedNameLen) && (id == kGarlic))            strcat(itemName, "Garlics"); //
        if ((strlen(itemName) == matchedNameLen) && (id == kVolcanicAsh))            strcat(itemName, "Volcanic Ashes"); //
        if ((strlen(itemName) == matchedNameLen) && (id == kPoisonGland))            strcat(itemName, "Poison Glands"); //
        if ((strlen(itemName) == matchedNameLen) && (id == kCoal))            strcat(itemName, "Pieces of Coal"); //
        if ((strlen(itemName) == matchedNameLen) && (id == kElectricEel))            strcat(itemName, "Electric Eels"); //
        if ((strlen(itemName) == matchedNameLen) && (id == kDragonTooth))            strcat(itemName, "Dragon Teeth"); //
        if ((strlen(itemName) == matchedNameLen) && (id == kDragonScale))            strcat(itemName, "Dragon Scales");
        if ((strlen(itemName) == matchedNameLen) && (id == kGaperStalk))            strcat(itemName, "Gaper Stalks");
        if ((strlen(itemName) == matchedNameLen) && (id == kSackOfSpice))            strcat(itemName, "Sacks of Spice");

        if ((strlen(itemName) == matchedNameLen) && (id == kLightningBoltSpell))            strcat(itemName, "Lightning Bolt");
        if ((strlen(itemName) == matchedNameLen) && (id == kPacifySpell))            strcat(itemName, "Pacify");
        if ((strlen(itemName) == matchedNameLen) && (id == kResurrectSpell))            strcat(itemName, "Resurrect");
        if ((strlen(itemName) == matchedNameLen) && (id == kSmiteSpell))            strcat(itemName, "Smite");

        if ((strlen(itemName) == matchedNameLen) && (id == kLesserHealSpell))            strcat(itemName, "Lesser Heal");
        if ((strlen(itemName) == matchedNameLen) && (id == kGreaterHealSpell))            strcat(itemName, "Greater Heal");
        if ((strlen(itemName) == matchedNameLen) && (id == kRemoveCurseSpell))            strcat(itemName, "Remove Curse");
        if ((strlen(itemName) == matchedNameLen) && (id == kFullHealSpell))            strcat(itemName, "Full Heal");

        if ((strlen(itemName) == matchedNameLen) && (id == kFireFieldSpell))            strcat(itemName, "Fire Field");
        if ((strlen(itemName) == matchedNameLen) && (id == kReflectiveArmorSpell))            strcat(itemName, "Reflective Armor");
        if ((strlen(itemName) == matchedNameLen) && (id == kClumsySpell))            strcat(itemName, "Clumsy");
        if ((strlen(itemName) == matchedNameLen) && (id == kCreateFoodSpell))            strcat(itemName, "Create Food");
        if ((strlen(itemName) == matchedNameLen) && (id == kTurnUndeadSpell))            strcat(itemName, "Turn Undead");
        if ((strlen(itemName) == matchedNameLen) && (id == kSimpleMindSpell))            strcat(itemName, "Simple Mind");
        if ((strlen(itemName) == matchedNameLen) && (id == kNightVisionSpell))            strcat(itemName, "Night Vision");
        if ((strlen(itemName) == matchedNameLen) && (id == kWeakenSpell))            strcat(itemName, "Weaken");
        if ((strlen(itemName) == matchedNameLen) && (id == kAgilitySpell))            strcat(itemName, "Agility");
        if ((strlen(itemName) == matchedNameLen) && (id == kElevateMindSpell))            strcat(itemName, "Elevate Mind");
        if ((strlen(itemName) == matchedNameLen) && (id == kFireballSpell))            strcat(itemName, "Fireball");
        if ((strlen(itemName) == matchedNameLen) && (id == kFireblastSpell))            strcat(itemName, "FX Test 1");
        if ((strlen(itemName) == matchedNameLen) && (id == kMagicMissileSpell))            strcat(itemName, "Magic Arrow");
        if ((strlen(itemName) == matchedNameLen) && (id == kFireblast3Spell))            strcat(itemName, "FX Test 3");
        if ((strlen(itemName) == matchedNameLen) && (id == kFireblast4Spell))            strcat(itemName, "Blaze");
        if ((strlen(itemName) == matchedNameLen) && (id == kFireblast5Spell))            strcat(itemName, "FX Test 5");
        if ((strlen(itemName) == matchedNameLen) && (id == kChaosFieldSpell))            strcat(itemName, "Chaos Field");
        if ((strlen(itemName) == matchedNameLen) && (id == kChaosSpell))            strcat(itemName, "Chaos");
        if ((strlen(itemName) == matchedNameLen) && (id == kLesserDetoxifySpell))            strcat(itemName, "Lesser Detoxify");
        if ((strlen(itemName) == matchedNameLen) && (id == kGreaterDetoxifySpell))            strcat(itemName, "Greater Detoxify");
        if ((strlen(itemName) == matchedNameLen) && (id == kFullDetoxifySpell))            strcat(itemName, "Full Detoxify");
        if ((strlen(itemName) == matchedNameLen) && (id == kMagicTrapSpell))            strcat(itemName, "Magic Trap");
        if ((strlen(itemName) == matchedNameLen) && (id == kMagicDisarmSpell))            strcat(itemName, "Magic Disarm");
        if ((strlen(itemName) == matchedNameLen) && (id == kStrengthSpell))            strcat(itemName, "Strength");
        if ((strlen(itemName) == matchedNameLen) && (id == kSummonPetSpell))            strcat(itemName, "Summon Pet");
        if ((strlen(itemName) == matchedNameLen) && (id == kHealPetSpell))            strcat(itemName, "Heal Pet");
        if ((strlen(itemName) == matchedNameLen) && (id == kPoisonSpell))            strcat(itemName, "Poison");
        if ((strlen(itemName) == matchedNameLen) && (id == kTeleportSpell))            strcat(itemName, "Teleport");
        if ((strlen(itemName) == matchedNameLen) && (id == kDrainManaSpell))            strcat(itemName, "Drain Mana");
        if ((strlen(itemName) == matchedNameLen) && (id == kMagicReflectionSpell))            strcat(itemName, "Magic Reflection");
        if ((strlen(itemName) == matchedNameLen) && (id == kDisorientationSpell))            strcat(itemName, "Disorient");
        if ((strlen(itemName) == matchedNameLen) && (id == kParalyzeSpell))            strcat(itemName, "Paralyze");
        if ((strlen(itemName) == matchedNameLen) && (id == kSummonCreatureSpell))            strcat(itemName, "Summon Creature");
        // Dave
        if ((strlen(itemName) == matchedNameLen) && (id == kGreaterSummonCreatureSpell))            strcat(itemName, "Greater Summon Creature");
        if ((strlen(itemName) == matchedNameLen) && (id == kExplosionSpell))            strcat(itemName, "Explosion");
        if ((strlen(itemName) == matchedNameLen) && (id == kInvisibilitySpell))            strcat(itemName, "Invisibility");
        if ((strlen(itemName) == matchedNameLen) && (id == kRevealSpell))            strcat(itemName, "Reveal");
        if ((strlen(itemName) == matchedNameLen) && (id == kParalyzeFieldSpell))            strcat(itemName, "Paralyze Field");
        if ((strlen(itemName) == matchedNameLen) && (id == kPoisonFieldSpell))            strcat(itemName, "Poison Field");
        if ((strlen(itemName) == matchedNameLen) && (id == kMassHealSpell))            strcat(itemName, "Mass Heal");
        if ((strlen(itemName) == matchedNameLen) && (id == kShapeshiftLesserSpell))            strcat(itemName, "Lesser Shapeshift");
        if ((strlen(itemName) == matchedNameLen) && (id == kShapeshiftSpell))            strcat(itemName, "Shapeshift");
        if ((strlen(itemName) == matchedNameLen) && (id == kShapeshiftGreaterSpell))            strcat(itemName, "Greater Shapeshift");
        if ((strlen(itemName) == matchedNameLen) && (id == kShapeshiftAllSpell))            strcat(itemName, "Shapeshift: All");
        if ((strlen(itemName) == matchedNameLen) && (id == kShapeshiftDragonSpell))            strcat(itemName, "Shapeshift: Dragon");
        if ((strlen(itemName) == matchedNameLen) && (id == kDisorientFieldSpell))            strcat(itemName, "Disorient Field");
        // else if (id==kManaStealSpell)                strcat(itemName,"Mana Steal");
        if ((strlen(itemName) == matchedNameLen) && (id == kProvocationSpell))            strcat(itemName, "Provocation");
        if ((strlen(itemName) == matchedNameLen) && (id == kCalmSpell))            strcat(itemName, "Calm");
        if ((strlen(itemName) == matchedNameLen) && (id == kOpportunitySpell))            strcat(itemName, "Opportunity");
        if ((strlen(itemName) == matchedNameLen) && (id == kSummonSpiritAnimal))            strcat(itemName, "Summon Spirit Animal");

        if ((strlen(itemName) == matchedNameLen) && (id == kAttackBackstab))            strcat(itemName, "Backstab");
        if ((strlen(itemName) == matchedNameLen) && (id == kAttackBoomingBlow))            strcat(itemName, "Booming Blow");
        if ((strlen(itemName) == matchedNameLen) && (id == kAttackDecimate))            strcat(itemName, "Decimate");
        if ((strlen(itemName) == matchedNameLen) && (id == kAttackInstantStrike))            strcat(itemName, "Instant Strike");
        if ((strlen(itemName) == matchedNameLen) && (id == kAttackVial))            strcat(itemName, "Explosive Dust");
        if ((strlen(itemName) == matchedNameLen) && (id == kAttackSting))            strcat(itemName, "Sting");
        if ((strlen(itemName) == matchedNameLen) && (id == kAttackDoubleStrike))            strcat(itemName, "Double Strike");
        if ((strlen(itemName) == matchedNameLen) && (id == kAttackDoubleShot))            strcat(itemName, "Double Shot");
        if ((strlen(itemName) == matchedNameLen) && (id == kAttackPoleStrike))            strcat(itemName, "Discombobulating Blow");
        if ((strlen(itemName) == matchedNameLen) && (id == kAttackGrapplingShot))            strcat(itemName, "Grappling Shot");
        if ((strlen(itemName) == matchedNameLen) && (id == kAttackEscapeMove))            strcat(itemName, "Escape Move");
        if ((strlen(itemName) == matchedNameLen) && (id == kAttackLesserDefense))            strcat(itemName, "Lesser Defensive Stance");
        if ((strlen(itemName) == matchedNameLen) && (id == kAttackGreaterDefense))            strcat(itemName, "Greater Defensive Stance");
        if ((strlen(itemName) == matchedNameLen) && (id == kAttackRage))            strcat(itemName, "Rage");
        if ((strlen(itemName) == matchedNameLen) && (id == kAttackKnockback))            strcat(itemName, "Knockback");
        if ((strlen(itemName) == matchedNameLen) && (id == kAttackAimedShot))            strcat(itemName, "Aimed Shot");
        if ((strlen(itemName) == matchedNameLen) && (id == kAttackTaunt))            strcat(itemName, "Challenging Strike");
        if ((strlen(itemName) == matchedNameLen) && (id == kAttackRangerSwiftness))            strcat(itemName, "Ranger's Swiftness");
        if ((strlen(itemName) == matchedNameLen) && (id == kAttackQuickDraw))            strcat(itemName, "Battle Ready");

        if ((strlen(itemName) == matchedNameLen) && (id == kLightBlueDye))            strcat(itemName, "Bottles of Light Blue Dye");
        if ((strlen(itemName) == matchedNameLen) && (id == kRedDye))            strcat(itemName, "Bottles of Red Dye");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlueDye))            strcat(itemName, "Bottles of Blue Dye");
        if ((strlen(itemName) == matchedNameLen) && (id == kBrownDye))            strcat(itemName, "Bottles of Brown Dye");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlackDye))            strcat(itemName, "Bottles of Black Dye");
        if ((strlen(itemName) == matchedNameLen) && (id == kGreenDye))            strcat(itemName, "Bottles of Green Dye");
        if ((strlen(itemName) == matchedNameLen) && (id == kPurpleDye))            strcat(itemName, "Bottles of Purple Dye");
        if ((strlen(itemName) == matchedNameLen) && (id == kYellowDye))            strcat(itemName, "Bottles of Yellow Dye");
        // Dave
        if ((strlen(itemName) == matchedNameLen) && (id == kGrayDye))            strcat(itemName, "Bottles of Gray Dye");
        if ((strlen(itemName) == matchedNameLen) && (id == kOrangeDye))            strcat(itemName, "Bottles of Orange Dye");
        if ((strlen(itemName) == matchedNameLen) && (id == kGoldenBox))            strcat(itemName, "Golden Boxes");
        if ((strlen(itemName) == matchedNameLen) && (id == kBody))            strcat(itemName, "Bodies");

        if ((strlen(itemName) == matchedNameLen) && (id == kLeatherHide))            strcat(itemName, "Leather Hides");
        if ((strlen(itemName) == matchedNameLen) && (id == kFurSkin))            strcat(itemName, "Furs");
        if ((strlen(itemName) == matchedNameLen) && (id == kCurio1))            strcat(itemName, "Mirith's Moon Curio Thirds");
        if ((strlen(itemName) == matchedNameLen) && (id == kCurio2))            strcat(itemName, "Andris's Moon Curio Thirds");
        if ((strlen(itemName) == matchedNameLen) && (id == kCurio3))            strcat(itemName, "Marali's Moon Curio Thirds");
        if ((strlen(itemName) == matchedNameLen) && (id == kCurioBig))            strcat(itemName, "Moon Curios");
        if ((strlen(itemName) == matchedNameLen) && (id == kCurioSmall))            strcat(itemName, "Moon Curio Fragments");
        if ((strlen(itemName) == matchedNameLen) && (id == kSmallBag))            strcat(itemName, "Small Bags");
        if ((strlen(itemName) == matchedNameLen) && (id == kLockbox))            strcat(itemName, "Lockboxes");
        if ((strlen(itemName) == matchedNameLen) && (id == kPapers))            strcat(itemName, "Papers");
        if ((strlen(itemName) == matchedNameLen) && (id == kMagicStone))            strcat(itemName, "Magic Stones");
        if ((strlen(itemName) == matchedNameLen) && (id == kSmallKey))            strcat(itemName, "Small Keys");
        if ((strlen(itemName) == matchedNameLen) && (id == kMessage))            strcat(itemName, "Messages");
        if ((strlen(itemName) == matchedNameLen) && (id == kCrate))            strcat(itemName, "Crates");
        if ((strlen(itemName) == matchedNameLen) && (id == kVialOfBlood))            strcat(itemName, "Vials of Blood");
        if ((strlen(itemName) == matchedNameLen) && (id == kDocuments))            strcat(itemName, "Documents");
        if ((strlen(itemName) == matchedNameLen) && (id == kLetter))            strcat(itemName, "Letters");
        if ((strlen(itemName) == matchedNameLen) && (id == kRustyKey))            strcat(itemName, "Rusty Keys");
        if ((strlen(itemName) == matchedNameLen) && (id == kIronKey))            strcat(itemName, "Iron Keys");
        if ((strlen(itemName) == matchedNameLen) && (id == kBronzeKey))            strcat(itemName, "Bronze Keys");
        if ((strlen(itemName) == matchedNameLen) && (id == kGoldenBolt))            strcat(itemName, "Golden Bolts");
        if ((strlen(itemName) == matchedNameLen) && (id == kSilverBolt))            strcat(itemName, "Silver Bolts");
        if ((strlen(itemName) == matchedNameLen) && (id == kDragonEggGreen))            strcat(itemName, "Green Dragon Eggs");
        if ((strlen(itemName) == matchedNameLen) && (id == kDragonEggGold))            strcat(itemName, "Golden Dragon Eggs");
        if ((strlen(itemName) == matchedNameLen) && (id == kDragonEggBlack))            strcat(itemName, "Black Dragon Eggs");
        if ((strlen(itemName) == matchedNameLen) && (id == kDragonEggRed))            strcat(itemName, "Red Dragon Eggs");
        if ((strlen(itemName) == matchedNameLen) && (id == kDragonEggBlue))            strcat(itemName, "Ice Dragon Eggs");
        if ((strlen(itemName) == matchedNameLen) && (id == kDragonEggPurple))            strcat(itemName, "Abyss Dragon Eggs");
        if ((strlen(itemName) == matchedNameLen) && (id == kKeyBow))            strcat(itemName, "Key Bows");
        if ((strlen(itemName) == matchedNameLen) && (id == kKeyCollar))            strcat(itemName, "Key Collars");
        if ((strlen(itemName) == matchedNameLen) && (id == kKeyShank))            strcat(itemName, "Key Shanks");
        if ((strlen(itemName) == matchedNameLen) && (id == kKeyShoulder))            strcat(itemName, "Key Shoulders");
        if ((strlen(itemName) == matchedNameLen) && (id == kKeyStem))            strcat(itemName, "Key Stems");
        if ((strlen(itemName) == matchedNameLen) && (id == kKeyBit))            strcat(itemName, "Key Bits");
        if ((strlen(itemName) == matchedNameLen) && (id == kSnakeSkin))            strcat(itemName, "Snake Skins");
        if ((strlen(itemName) == matchedNameLen) && (id == kSunstoneRing))            strcat(itemName, "Sunstone Rings");
        if ((strlen(itemName) == matchedNameLen) && (id == kFlaskOfPerfume))            strcat(itemName, "Flasks of Perfume");
        if ((strlen(itemName) == matchedNameLen) && (id == kLittleStatue))            strcat(itemName, "Little Statues");
        if ((strlen(itemName) == matchedNameLen) && (id == kLockOfHair))            strcat(itemName, "Locks of Hair");
        if ((strlen(itemName) == matchedNameLen) && (id == kJar))            strcat(itemName, "Jars");
        if ((strlen(itemName) == matchedNameLen) && (id == kParchment))            strcat(itemName, "Parchments");
        if ((strlen(itemName) == matchedNameLen) && (id == kBoneKnife))            strcat(itemName, "Bone Knives");
        if ((strlen(itemName) == matchedNameLen) && (id == kPearlNecklace))            strcat(itemName, "Pearl Necklaces");
        if ((strlen(itemName) == matchedNameLen) && (id == kStatueOfElara))            strcat(itemName, "Statues of Elara");
        if ((strlen(itemName) == matchedNameLen) && (id == kMysticSigil))            strcat(itemName, "Mystic Sigils");
        if ((strlen(itemName) == matchedNameLen) && (id == kArcaneGrimoire))            strcat(itemName, "Arcane Grimoires");
        if ((strlen(itemName) == matchedNameLen) && (id == kSilverChalice))            strcat(itemName, "Silver Chalices");
        if ((strlen(itemName) == matchedNameLen) && (id == kInfernalTome))            strcat(itemName, "Infernal Tomes");
        if ((strlen(itemName) == matchedNameLen) && (id == kEmeraldPrism))            strcat(itemName, "Emerald Prisms");
        if ((strlen(itemName) == matchedNameLen) && (id == kSapphirePrism))            strcat(itemName, "Sapphire Prisms");
        if ((strlen(itemName) == matchedNameLen) && (id == kAmethystPrism))            strcat(itemName, "Amethyst Prisms");
        if ((strlen(itemName) == matchedNameLen) && (id == kRubyPrism))            strcat(itemName, "Ruby Prisms");
        if ((strlen(itemName) == matchedNameLen) && (id == kTopazPrism))            strcat(itemName, "Topaz Prisms");
        if ((strlen(itemName) == matchedNameLen) && (id == kDiamondPrism))            strcat(itemName, "Diamond Prisms");
        if ((strlen(itemName) == matchedNameLen) && (id == kGoldCandelabrum))            strcat(itemName, "Gold Candelabra");
        if ((strlen(itemName) == matchedNameLen) && (id == kBookofMoons))            strcat(itemName, "Books of Moons");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlinkHoundFur))            strcat(itemName, "Blink Hound Furs");
        if ((strlen(itemName) == matchedNameLen) && (id == kZionidicCrystal))            strcat(itemName, "Zionidic Crystals");
        if ((strlen(itemName) == matchedNameLen) && (id == kVermaStone))            strcat(itemName, "Verma Stones");
        if ((strlen(itemName) == matchedNameLen) && (id == kSpiralCharm))            strcat(itemName, "Spiral Charms");
        if ((strlen(itemName) == matchedNameLen) && (id == kGoldThread))            strcat(itemName, "Gold Threads");
        if ((strlen(itemName) == matchedNameLen) && (id == kVialOfCentaurBlood))            strcat(itemName, "Vials of Centaur Blood");
        if ((strlen(itemName) == matchedNameLen) && (id == kRoyalSceptre))            strcat(itemName, "Royal Sceptres");
        if ((strlen(itemName) == matchedNameLen) && (id == kMirithToken))            strcat(itemName, "Mirith Tokens");
        if ((strlen(itemName) == matchedNameLen) && (id == kMaraliToken))            strcat(itemName, "Marali Tokens");
        if ((strlen(itemName) == matchedNameLen) && (id == kAndrisToken))            strcat(itemName, "Andris Tokens");
        if ((strlen(itemName) == matchedNameLen) && (id == kMayorSeal))            strcat(itemName, "Mayor's Seals");
        if ((strlen(itemName) == matchedNameLen) && (id == kSenateSeal))            strcat(itemName, "Senate's Seals");
        if ((strlen(itemName) == matchedNameLen) && (id == kCommanderSeal))            strcat(itemName, "Commander's Seals");
        if ((strlen(itemName) == matchedNameLen) && (id == kStoreToken))            strcat(itemName, "Store Tokens");
        if ((strlen(itemName) == matchedNameLen) && (id == kIvoryTusk))            strcat(itemName, "Ivory Tusks");
        if ((strlen(itemName) == matchedNameLen) && (id == kShevPortrait))            strcat(itemName, "Portraits of Shevarash");
        if ((strlen(itemName) == matchedNameLen) && (id == kSickHorse))            strcat(itemName, "Charms of Speed");
        if ((strlen(itemName) == matchedNameLen) && (id == kHorse))            strcat(itemName, "Talismans of Speed");
        if ((strlen(itemName) == matchedNameLen) && (id == kFastHorse))            strcat(itemName, "Fast Horses");
        if ((strlen(itemName) == matchedNameLen) && (id == kVeryFastHorse))            strcat(itemName, "Very Fast Horses");
        if ((strlen(itemName) == matchedNameLen) && (id == kMagicMount1))            strcat(itemName, "Magic Mounts 1");
        if ((strlen(itemName) == matchedNameLen) && (id == kMagicMount2))            strcat(itemName, "Magic Mounts 2");
        if ((strlen(itemName) == matchedNameLen) && (id == kMagicMount3))            strcat(itemName, "Magic Mounts 3");
        if ((strlen(itemName) == matchedNameLen) && (id == kMagicMount4))            strcat(itemName, "Magic Mounts 4");
        if ((strlen(itemName) == matchedNameLen) && (id == kGMHorse))            strcat(itemName, "GM Horses");
        if ((strlen(itemName) == matchedNameLen) && (id == kGaperEye))            strcat(itemName, "Gaper Eyes");
        if ((strlen(itemName) == matchedNameLen) && (id == kElementalDust))            strcat(itemName, "Elemental Dusts");
        if ((strlen(itemName) == matchedNameLen) && (id == kAcidicGland))            strcat(itemName, "Acidic Glands");
        if ((strlen(itemName) == matchedNameLen) && (id == kBrackenRoots))            strcat(itemName, "Bracken Roots");
        if ((strlen(itemName) == matchedNameLen) && (id == kBoneMageStaff))            strcat(itemName, "Bone Mage Staves");
        if ((strlen(itemName) == matchedNameLen) && (id == kHarpieBeak))            strcat(itemName, "Harpie Beaks");
        if ((strlen(itemName) == matchedNameLen) && (id == kLizardScale))            strcat(itemName, "Lizard Scales");
        if ((strlen(itemName) == matchedNameLen) && (id == kBatWing))            strcat(itemName, "Bat Wings");
        if ((strlen(itemName) == matchedNameLen) && (id == kSpiderLeg))            strcat(itemName, "Spider Legs");
        if ((strlen(itemName) == matchedNameLen) && (id == kSnailSlime))            strcat(itemName, "Slime");
        if ((strlen(itemName) == matchedNameLen) && (id == kZombieBrain))            strcat(itemName, "Zombie Brains");
        if ((strlen(itemName) == matchedNameLen) && (id == kRustGland))            strcat(itemName, "Rust Glands");
        if ((strlen(itemName) == matchedNameLen) && (id == kGiantHeart))            strcat(itemName, "Giant Hearts");
        if ((strlen(itemName) == matchedNameLen) && (id == kSnakeEgg))            strcat(itemName, "Snake Eggs");
        if ((strlen(itemName) == matchedNameLen) && (id == kAntMandibles))            strcat(itemName, "Ant Mandibles");
        if ((strlen(itemName) == matchedNameLen) && (id == kCubeGoo))            strcat(itemName, "Goos");
        if ((strlen(itemName) == matchedNameLen) && (id == kTuskerTail))            strcat(itemName, "Tusker Tails");
        if ((strlen(itemName) == matchedNameLen) && (id == kAncientRune))            strcat(itemName, "Ancient Runes");
        if ((strlen(itemName) == matchedNameLen) && (id == kNeviaFlower))            strcat(itemName, "Nevia Flowers");
        if ((strlen(itemName) == matchedNameLen) && (id == kSmallMoonFragment))            strcat(itemName, "Small Moon Fragments");
        if ((strlen(itemName) == matchedNameLen) && (id == kMerefolkHair))            strcat(itemName, "Merfolk Hair");
        if ((strlen(itemName) == matchedNameLen) && (id == kRustyNecklace))            strcat(itemName, "Tarnished Necklaces");
        if ((strlen(itemName) == matchedNameLen) && (id == kPureCrystalRing))            strcat(itemName, "Pure Crystal Rings");
        if ((strlen(itemName) == matchedNameLen) && (id == kEnchantedCloth))            strcat(itemName, "Enchanted Cloth");
        if ((strlen(itemName) == matchedNameLen) && (id == kDiamondDust))            strcat(itemName, "Diamond Dust");
        if ((strlen(itemName) == matchedNameLen) && (id == kDiscretionRing))            strcat(itemName, "Discretion Rings");
        if ((strlen(itemName) == matchedNameLen) && (id == kCharmOfUndeath))            strcat(itemName, "Charms of Undead Cleansing");
        if ((strlen(itemName) == matchedNameLen) && (id == kVialOfAcid))            strcat(itemName, "Explosive Dusts");
        if ((strlen(itemName) == matchedNameLen) && (id == kBrokenRingOfStrength))            strcat(itemName, "Broken Stength Rings");
        if ((strlen(itemName) == matchedNameLen) && (id == kBrokenRingOfBruteStrength))            strcat(itemName, "Broken Brute Strength Rings");
        if ((strlen(itemName) == matchedNameLen) && (id == kRingOfStrength))            strcat(itemName, "Rings of Strength");
        if ((strlen(itemName) == matchedNameLen) && (id == kLesserMeditationRing))            strcat(itemName, "Lesser Meditation Rings");
        if ((strlen(itemName) == matchedNameLen) && (id == kMediumMeditationRing))            strcat(itemName, "Medium Meditation Rings");
        if ((strlen(itemName) == matchedNameLen) && (id == kGreaterMeditationRing))            strcat(itemName, "Greater Meditation Rings");
        if ((strlen(itemName) == matchedNameLen) && (id == kRingOfStealth))            strcat(itemName, "Rings of Stealth");
        if ((strlen(itemName) == matchedNameLen) && (id == kCharmOfSwiftness))            strcat(itemName, "Charms of Swiftness");
        if ((strlen(itemName) == matchedNameLen) && (id == kCharmOfLoyalty))            strcat(itemName, "Charms of Loyalty");
        if ((strlen(itemName) == matchedNameLen) && (id == kCharmOfPurity))            strcat(itemName, "Charms of Purity");
        if ((strlen(itemName) == matchedNameLen) && (id == kRingOfBruteStrength))            strcat(itemName, "Rings of Brute Strength");
        if ((strlen(itemName) == matchedNameLen) && (id == kBrokenLesserManaRing))            strcat(itemName, "Broken Lesser Mana Rings");
        if ((strlen(itemName) == matchedNameLen) && (id == kRingOfShadows))            strcat(itemName, "Rings of Shadow");
        if ((strlen(itemName) == matchedNameLen) && (id == kEssenceOfPower))            strcat(itemName, "Essences of Power");
        if ((strlen(itemName) == matchedNameLen) && (id == kEssenceOfDurability))            strcat(itemName, "Essences of Durability");
        if ((strlen(itemName) == matchedNameLen) && (id == kEssenceOfSpeed))            strcat(itemName, "Essences of Speed");
        if ((strlen(itemName) == matchedNameLen) && (id == kBloodAmulet))            strcat(itemName, "Blood Amulets");
        if ((strlen(itemName) == matchedNameLen) && (id == kBloodStainedMoonstone))            strcat(itemName, "Blood Stained Moonstones");
        if ((strlen(itemName) == matchedNameLen) && (id == kBloodTome))            strcat(itemName, "Blood Tomes");
        if ((strlen(itemName) == matchedNameLen) && (id == kCrystalNecklace))            strcat(itemName, "Crystal Necklaces");
        if ((strlen(itemName) == matchedNameLen) && (id == kMoonstoneRing))            strcat(itemName, "Moonstone Rings");
        if ((strlen(itemName) == matchedNameLen) && (id == kJournal))            strcat(itemName, "Journals");
        if ((strlen(itemName) == matchedNameLen) && (id == kTornNote))            strcat(itemName, "Torn Notes");
        if ((strlen(itemName) == matchedNameLen) && (id == kCrystalChalice))            strcat(itemName, "Crystal Chalices");
        if ((strlen(itemName) == matchedNameLen) && (id == kBloodyJournal))            strcat(itemName, "Bloody Journals");
        if ((strlen(itemName) == matchedNameLen) && (id == kBloodyNote))            strcat(itemName, "Bloody Notes");
        if ((strlen(itemName) == matchedNameLen) && (id == kSkeletonKey))            strcat(itemName, "Skeleton Keys");
        if ((strlen(itemName) == matchedNameLen) && (id == kNorthStone))            strcat(itemName, "North Stones");
        if ((strlen(itemName) == matchedNameLen) && (id == kSouthStone))            strcat(itemName, "South Stones");
        if ((strlen(itemName) == matchedNameLen) && (id == kEastStone))            strcat(itemName, "East Stones");
        if ((strlen(itemName) == matchedNameLen) && (id == kWestStone))            strcat(itemName, "West Stones");
        if ((strlen(itemName) == matchedNameLen) && (id == kThread))            strcat(itemName, "Threads");
        if ((strlen(itemName) == matchedNameLen) && (id == kBead))            strcat(itemName, "Beads");
        if ((strlen(itemName) == matchedNameLen) && (id == kBrokenNecklace))            strcat(itemName, "Broken Necklaces");
        if ((strlen(itemName) == matchedNameLen) && (id == kRuinedBook))            strcat(itemName, "Ruined Books");
        if ((strlen(itemName) == matchedNameLen) && (id == kBloodStainedCloth))            strcat(itemName, "Blood-Stained Cloths");
        if ((strlen(itemName) == matchedNameLen) && (id == kMuddyBoots))            strcat(itemName, "Muddy Boots");
        if ((strlen(itemName) == matchedNameLen) && (id == kOrnateStaff))            strcat(itemName, "Ornate Staves");
        if ((strlen(itemName) == matchedNameLen) && (id == kMoldyBook))            strcat(itemName, "Moldy Books");
        if ((strlen(itemName) == matchedNameLen) && (id == kLogbook))            strcat(itemName, "Logbooks");
        if ((strlen(itemName) == matchedNameLen) && (id == kRegister))            strcat(itemName, "Registers");
        if ((strlen(itemName) == matchedNameLen) && (id == kShreddedTome))            strcat(itemName, "Shredded Tomes");
        if ((strlen(itemName) == matchedNameLen) && (id == kTornPage))            strcat(itemName, "Torn Pages");
        if ((strlen(itemName) == matchedNameLen) && (id == kGlowingBottle))            strcat(itemName, "Glowing Bottles");
        if ((strlen(itemName) == matchedNameLen) && (id == kCrystalDragonStatue))            strcat(itemName, "Crystal Dragon Statues");
        if ((strlen(itemName) == matchedNameLen) && (id == kSilverFigurine))            strcat(itemName, "Silver Figurines");
        if ((strlen(itemName) == matchedNameLen) && (id == kStarDiamond))            strcat(itemName, "Star Diamonds");
        if ((strlen(itemName) == matchedNameLen) && (id == kShadowedOrb))            strcat(itemName, "Shadowed Orbs");
        if ((strlen(itemName) == matchedNameLen) && (id == kSilverTippedQuill))            strcat(itemName, "Silver Tipped Quills");
        if ((strlen(itemName) == matchedNameLen) && (id == kCrystalGoddessCharm))            strcat(itemName, "Crystal Goddess Charms");
        if ((strlen(itemName) == matchedNameLen) && (id == kJeweledHairPin))            strcat(itemName, "Jeweled Hair Pins");
        if ((strlen(itemName) == matchedNameLen) && (id == kMercenaryToken))            strcat(itemName, "Mercenary Tokens");
        if ((strlen(itemName) == matchedNameLen) && (id == kCrystalToken))            strcat(itemName, "Crystal Tokens");
        if ((strlen(itemName) == matchedNameLen) && (id == kDecorativeVase))            strcat(itemName, "Decorative Vases");
        if ((strlen(itemName) == matchedNameLen) && (id == kWinningTicket))            strcat(itemName, "Winning Tickets");
        if ((strlen(itemName) == matchedNameLen) && (id == kBettingSlip))            strcat(itemName, "Betting Slips");
        if ((strlen(itemName) == matchedNameLen) && (id == kLeaderPin))            strcat(itemName, "Leader Pins");
        if ((strlen(itemName) == matchedNameLen) && (id == kOldSword))            strcat(itemName, "Old Swords");
        if ((strlen(itemName) == matchedNameLen) && (id == kWhiteWine))            strcat(itemName, "White Wine");
        if ((strlen(itemName) == matchedNameLen) && (id == kRedWine))            strcat(itemName, "Red Wine");
        if ((strlen(itemName) == matchedNameLen) && (id == kCopperMug))            strcat(itemName, "Copper Mugs");
        if ((strlen(itemName) == matchedNameLen) && (id == kCopperLantern))            strcat(itemName, "Copper Lanterns");
        if ((strlen(itemName) == matchedNameLen) && (id == kMirithPaleAle))            strcat(itemName, "Mirith Pale Ales");
        if ((strlen(itemName) == matchedNameLen) && (id == kMaraliWhiskey))            strcat(itemName, "Marali Whiskeys");
        if ((strlen(itemName) == matchedNameLen) && (id == kAndrisChampagne))            strcat(itemName, "Andris Champagnes");
        if ((strlen(itemName) == matchedNameLen) && (id == kBuckeyeBeer))            strcat(itemName, "Buckeye Beers");
        if ((strlen(itemName) == matchedNameLen) && (id == kLerilinCremeale))            strcat(itemName, "Lerilin Creme Ales");
        if ((strlen(itemName) == matchedNameLen) && (id == kRedNatesRotgutRum))            strcat(itemName, "Red Nate's Rotgut Rums");
        if ((strlen(itemName) == matchedNameLen) && (id == kGoldenScale))            strcat(itemName, "Golden Scales");
        if ((strlen(itemName) == matchedNameLen) && (id == kWoodenTrinket))            strcat(itemName, "Wooden Trinkets");
        if ((strlen(itemName) == matchedNameLen) && (id == kPetrifiedGaperEye))            strcat(itemName, "Petrified Gaper Eyes");
        if ((strlen(itemName) == matchedNameLen) && (id == kSilkPouch))            strcat(itemName, "Silk Pouches");
        if ((strlen(itemName) == matchedNameLen) && (id == kOrnateWalkingStick))            strcat(itemName, "Ornate Walking Sticks");
        if ((strlen(itemName) == matchedNameLen) && (id == kGoddessCharm))            strcat(itemName, "Goddess Charms");
        if ((strlen(itemName) == matchedNameLen) && (id == kCrystalSpiderWeb))            strcat(itemName, "Crystal Spider Webs");
        if ((strlen(itemName) == matchedNameLen) && (id == kWoodenFlute))            strcat(itemName, "Wooden Flutes");
        if ((strlen(itemName) == matchedNameLen) && (id == kLute))            strcat(itemName, "Lutes");
        if ((strlen(itemName) == matchedNameLen) && (id == kSilverFlute))            strcat(itemName, "Silver Flutes");
        if ((strlen(itemName) == matchedNameLen) && (id == kGoldLadle))            strcat(itemName, "Gold Ladles");
        if ((strlen(itemName) == matchedNameLen) && (id == kPipe))            strcat(itemName, "Pipes");
        if ((strlen(itemName) == matchedNameLen) && (id == kDarkRuby))            strcat(itemName, "Dark Rubies");
        if ((strlen(itemName) == matchedNameLen) && (id == kMortarandPestle))            strcat(itemName, "Pestles and Mortars");
        if ((strlen(itemName) == matchedNameLen) && (id == kBookofFairyTales))            strcat(itemName, "Books of Fairy Tales");
        if ((strlen(itemName) == matchedNameLen) && (id == kJeweledDagger))            strcat(itemName, "Jeweled Daggers");
        if ((strlen(itemName) == matchedNameLen) && (id == kGarlicBread))            strcat(itemName, "Garlic Breads");
        if ((strlen(itemName) == matchedNameLen) && (id == kSheepsMilk))            strcat(itemName, "Sheeps Milk");
        if ((strlen(itemName) == matchedNameLen) && (id == kSteakFlambe))            strcat(itemName, "Steaks Flamb�");
        if ((strlen(itemName) == matchedNameLen) && (id == kSushi))            strcat(itemName, "Chirashizushis");
        if ((strlen(itemName) == matchedNameLen) && (id == kRedOmelette))            strcat(itemName, "Harpie Egg Omelettes");
        if ((strlen(itemName) == matchedNameLen) && (id == kPurpleOmelette))            strcat(itemName, "Sea Serpent Omelettes");
        if ((strlen(itemName) == matchedNameLen) && (id == kWaterBottle))            strcat(itemName, "Jugs of Water");
        if ((strlen(itemName) == matchedNameLen) && (id == kRumCake))            strcat(itemName, "Rum Cakes");
        if ((strlen(itemName) == matchedNameLen) && (id == kCharStatue))            strcat(itemName, "Statues of Charnath");
        if ((strlen(itemName) == matchedNameLen) && (id == kBluePlateHelmet))            strcat(itemName, "Blue Closed Plate Helmet");
        if ((strlen(itemName) == matchedNameLen) && (id == kBluePlateBreast))            strcat(itemName, "Blue Plate Breast");
        if ((strlen(itemName) == matchedNameLen) && (id == kBluePlateArms))            strcat(itemName, "Blue Plate Arms");
        if ((strlen(itemName) == matchedNameLen) && (id == kBluePlateLegs))            strcat(itemName, "Blue Plate Legs");
        if ((strlen(itemName) == matchedNameLen) && (id == kBluePlateGauntlets))            strcat(itemName, "Blue Plate Gauntlets");
        if ((strlen(itemName) == matchedNameLen) && (id == kMushroom))            strcat(itemName, "Mushrooms");
        if ((strlen(itemName) == matchedNameLen) && (id == kCandiedApple))            strcat(itemName, "Candied Apples");
        if ((strlen(itemName) == matchedNameLen) && (id == kMushroomFlatbread))            strcat(itemName, "Mushroom Flatbread");
        if ((strlen(itemName) == matchedNameLen) && (id == kMead))            strcat(itemName, "Mugs of Mead");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlueMoonGin))            strcat(itemName, "Blue Moon Gins");
        if ((strlen(itemName) == matchedNameLen) && (id == kHayateSake))            strcat(itemName, "Hayate's Sakes");
        if ((strlen(itemName) == matchedNameLen) && (id == kPumpkinPie))            strcat(itemName, "Pumpkin Pies");
        if ((strlen(itemName) == matchedNameLen) && (id == kPortGastMoonshine))            strcat(itemName, "Port Gast's Moonshines");
        if ((strlen(itemName) == matchedNameLen) && (id == kFoehanVodka))            strcat(itemName, "Foehan Vodkas");
        if ((strlen(itemName) == matchedNameLen) && (id == kWizardToken))            strcat(itemName, "Wizard Tokens");
        if ((strlen(itemName) == matchedNameLen) && (id == kDruidToken))            strcat(itemName, "Druid Tokens");
        if ((strlen(itemName) == matchedNameLen) && (id == kClericToken))            strcat(itemName, "Cleric Tokens");
        if ((strlen(itemName) == matchedNameLen) && (id == kFighterToken))            strcat(itemName, "Fighter Tokens");
        if ((strlen(itemName) == matchedNameLen) && (id == kRangerToken))            strcat(itemName, "Ranger Tokens");
        if ((strlen(itemName) == matchedNameLen) && (id == kRogueToken))            strcat(itemName, "Rogue Tokens");
        if ((strlen(itemName) == matchedNameLen) && (id == kBigJackKatana))            strcat(itemName, "Big Jack's Katana");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlackFerrite))            strcat(itemName, "Black Ferrite");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlackIngot))            strcat(itemName, "Black Ingots");
        if ((strlen(itemName) == matchedNameLen) && (id == kZombieBrainStew))            strcat(itemName, "Zombie Brain Stews");
        if ((strlen(itemName) == matchedNameLen) && (id == kMandrakeCookie))            strcat(itemName, "Mandrake Cookies");
        if ((strlen(itemName) == matchedNameLen) && (id == kJinkDoll))            strcat(itemName, "Jinker Dolls");
        if ((strlen(itemName) == matchedNameLen) && (id == kVoodooDoll))            strcat(itemName, "Voodoo Dolls");
        if ((strlen(itemName) == matchedNameLen) && (id == kNPCPrivateerHead))            strcat(itemName, "Privateer Heads");
        if ((strlen(itemName) == matchedNameLen) && (id == kTuna))            strcat(itemName, "Tuna");
        if ((strlen(itemName) == matchedNameLen) && (id == kSeaBass))            strcat(itemName, "Sea Bass");
        if ((strlen(itemName) == matchedNameLen) && (id == kCopperSpoon))            strcat(itemName, "Copper Spoons");
        if ((strlen(itemName) == matchedNameLen) && (id == kSilverButton))            strcat(itemName, "Silver Buttons");
        if ((strlen(itemName) == matchedNameLen) && (id == kTinPlate))            strcat(itemName, "Tin Plates");
        if ((strlen(itemName) == matchedNameLen) && (id == kSakeSeaBass))            strcat(itemName, "Sake Sea Bass");
        if ((strlen(itemName) == matchedNameLen) && (id == kCrystalBrooch))            strcat(itemName, "Crystal Brooches");
        if ((strlen(itemName) == matchedNameLen) && (id == kTornCloth))            strcat(itemName, "Torn Cloths");
        if ((strlen(itemName) == matchedNameLen) && (id == kBookOfBlood))            strcat(itemName, "Books of Blood");
        if ((strlen(itemName) == matchedNameLen) && (id == kRustySextant))            strcat(itemName, "Rusty Sextants");
        if ((strlen(itemName) == matchedNameLen) && (id == kAmuletOfStars))            strcat(itemName, "Amulets of Stars");
        if ((strlen(itemName) == matchedNameLen) && (id == kAmuletOfSky))            strcat(itemName, "Amulets of Sky");
        if ((strlen(itemName) == matchedNameLen) && (id == kAmuletOfTheMoon))            strcat(itemName, "Amulets of the Moon");
        if ((strlen(itemName) == matchedNameLen) && (id == kCeruleanDiamond))            strcat(itemName, "Cerulean Diamonds");
        if ((strlen(itemName) == matchedNameLen) && (id == kJeweledRing))            strcat(itemName, "Jeweled Rings");
        if ((strlen(itemName) == matchedNameLen) && (id == kBrokenRing))            strcat(itemName, "Broken Rings");
        if ((strlen(itemName) == matchedNameLen) && (id == kDriftWoodFigurine))            strcat(itemName, "Drift Wood Figurines");
        if ((strlen(itemName) == matchedNameLen) && (id == kSilverShell))            strcat(itemName, "Silver Sea Shells");
        if ((strlen(itemName) == matchedNameLen) && (id == kTinySeaShell))            strcat(itemName, "Tiny Sea Shells");
        if ((strlen(itemName) == matchedNameLen) && (id == kReed))            strcat(itemName, "Reeds");
        if ((strlen(itemName) == matchedNameLen) && (id == kKelp))            strcat(itemName, "Kelp");
        if ((strlen(itemName) == matchedNameLen) && (id == kCharmOfTheSea))            strcat(itemName, "Charms of the Sea");
        if ((strlen(itemName) == matchedNameLen) && (id == kOrnateShellHorn))            strcat(itemName, "Ornate Shell Horns");
        if ((strlen(itemName) == matchedNameLen) && (id == kBraidedKelpCharm))            strcat(itemName, "Braided Kelp Charms");
        if ((strlen(itemName) == matchedNameLen) && (id == kBookOfSky))            strcat(itemName, "Books of Sky");
        if ((strlen(itemName) == matchedNameLen) && (id == kStuffedGiantHeart))            strcat(itemName, "Stuffed Giant Hearts");
        if ((strlen(itemName) == matchedNameLen) && (id == kEggNog))            strcat(itemName, "Egg Nogs");
        if ((strlen(itemName) == matchedNameLen) && (id == kAndrisBananaCake))            strcat(itemName, "Andris Banana Cakes");
        if ((strlen(itemName) == matchedNameLen) && (id == kMorgansGingerbread))            strcat(itemName, "Morgans' Gingerbread");
        if ((strlen(itemName) == matchedNameLen) && (id == kWizardReward))            strcat(itemName, "Books of The Wizard");
        if ((strlen(itemName) == matchedNameLen) && (id == kClericReward))            strcat(itemName, "Books of The Cleric");
        if ((strlen(itemName) == matchedNameLen) && (id == kDruidReward))            strcat(itemName, "Books of The Druid");
        if ((strlen(itemName) == matchedNameLen) && (id == kFighterReward))            strcat(itemName, "Books of The Fighter");
        if ((strlen(itemName) == matchedNameLen) && (id == kRangerReward))            strcat(itemName, "Books of The Ranger");
        if ((strlen(itemName) == matchedNameLen) && (id == kRogueReward))            strcat(itemName, "Books of The Rogue");
        if ((strlen(itemName) == matchedNameLen) && (id == kPixieDust))            strcat(itemName, "Pixie Dusts");
        if ((strlen(itemName) == matchedNameLen) && (id == kSylphDust))            strcat(itemName, "Sylph Dusts");
        if ((strlen(itemName) == matchedNameLen) && (id == kCopperCoin))            strcat(itemName, "Copper Coins");
        if ((strlen(itemName) == matchedNameLen) && (id == kKingFigurine))            strcat(itemName, "King Figurines");
        if ((strlen(itemName) == matchedNameLen) && (id == kQueenFigurine))            strcat(itemName, "Queen Figurines");
        if ((strlen(itemName) == matchedNameLen) && (id == kBishopFigurine))            strcat(itemName, "Bishop Figurines");
        if ((strlen(itemName) == matchedNameLen) && (id == kKnightFigurine))            strcat(itemName, "Knight Figurines");
        if ((strlen(itemName) == matchedNameLen) && (id == kRookFigurine))            strcat(itemName, "Rook Figurines");
        if ((strlen(itemName) == matchedNameLen) && (id == kPawnFigurine))            strcat(itemName, "Pawn Figurines");
        if ((strlen(itemName) == matchedNameLen) && (id == kSilverCoin))            strcat(itemName, "Silver Coins");
        if ((strlen(itemName) == matchedNameLen) && (id == kRedToken))            strcat(itemName, "Red Tokens");
        if ((strlen(itemName) == matchedNameLen) && (id == kWoodenBead))            strcat(itemName, "Wooden Beads");
        if ((strlen(itemName) == matchedNameLen) && (id == kGlassBead))            strcat(itemName, "Glass Beads");
        if ((strlen(itemName) == matchedNameLen) && (id == kStoneBead))            strcat(itemName, "Stone Beads");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlackToken))            strcat(itemName, "Black Tokens");
        if ((strlen(itemName) == matchedNameLen) && (id == kSilverToken))            strcat(itemName, "Silver Tokens");
        if ((strlen(itemName) == matchedNameLen) && (id == kGrainOfRedSand))            strcat(itemName, "Grains of Red Sand");
        if ((strlen(itemName) == matchedNameLen) && (id == kCandle))            strcat(itemName, "Candles");
        if ((strlen(itemName) == matchedNameLen) && (id == kBirthdayCake))            strcat(itemName, "Birthday Cakes");
        if ((strlen(itemName) == matchedNameLen) && (id == kGohoranChocolate))            strcat(itemName, "Gohoran Chocolates");
        if ((strlen(itemName) == matchedNameLen) && (id == kFirstCrown))            strcat(itemName, "Champion's Crowns");
        if ((strlen(itemName) == matchedNameLen) && (id == kSecondCrown))            strcat(itemName, "Second Place Crowns");
        if ((strlen(itemName) == matchedNameLen) && (id == kThirdCrown))            strcat(itemName, "Third Place Crowns");
        if ((strlen(itemName) == matchedNameLen) && (id == kSpiderEgg))            strcat(itemName, "Spider Egg Sacs");
        if ((strlen(itemName) == matchedNameLen) && (id == kBearSkin))            strcat(itemName, "Bear Skins");
        if ((strlen(itemName) == matchedNameLen) && (id == kSharkFin))            strcat(itemName, "Shark Fins");
        if ((strlen(itemName) == matchedNameLen) && (id == kSharkFinSoup))            strcat(itemName, "Shark Fin Soups");
        if ((strlen(itemName) == matchedNameLen) && (id == kTrollHouseCookie))            strcat(itemName, "Troll House Cookies");
        if ((strlen(itemName) == matchedNameLen) && (id == kGoldMedal))            strcat(itemName, "Gold Medals");
        if ((strlen(itemName) == matchedNameLen) && (id == kSilverMedal))            strcat(itemName, "Silver Medals");
        if ((strlen(itemName) == matchedNameLen) && (id == kBronzeMedal))            strcat(itemName, "Bronze Medals");
        if ((strlen(itemName) == matchedNameLen) && (id == kRuneSword))            strcat(itemName, "Rune Swords");
        if ((strlen(itemName) == matchedNameLen) && (id == kNeedle))            strcat(itemName, "Needles");
        if ((strlen(itemName) == matchedNameLen) && (id == kSLToken))            strcat(itemName, "Silver Leaf Tokens");
        if ((strlen(itemName) == matchedNameLen) && (id == kJadeNecklace))            strcat(itemName, "Jade Amulets");
        if ((strlen(itemName) == matchedNameLen) && (id == kJadePin))            strcat(itemName, "Jade Pins");
        if ((strlen(itemName) == matchedNameLen) && (id == kJadeStatue))            strcat(itemName, "Jade Statues");
        if ((strlen(itemName) == matchedNameLen) && (id == kJadeBox))            strcat(itemName, "Jade Boxes");
        if ((strlen(itemName) == matchedNameLen) && (id == kIridescentToken))            strcat(itemName, "Iridescent Tokens");
        if ((strlen(itemName) == matchedNameLen) && (id == kBrigandInsignia))            strcat(itemName, "Brigand Insignias");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlueMetal))            strcat(itemName, "Blue Metals");
        if ((strlen(itemName) == matchedNameLen) && (id == kPortraitLady))            strcat(itemName, "Portraits of a Lady");
        if ((strlen(itemName) == matchedNameLen) && (id == kPortraitTirana))            strcat(itemName, "Portraits of Tirana");
        if ((strlen(itemName) == matchedNameLen) && (id == kRingOfInsight))            strcat(itemName, "Rings of Insight");
        if ((strlen(itemName) == matchedNameLen) && (id == kElixirHeart))            strcat(itemName, "Elixirs of Love"); // Elixirs
        if ((strlen(itemName) == matchedNameLen) && (id == kElixirDuh))            strcat(itemName, "Elixirs of Forgetfulness"); // Elixirs
        if ((strlen(itemName) == matchedNameLen) && (id == kElixirZimm))            strcat(itemName, "Elixirs of Zimm"); // Elixirs
        if ((strlen(itemName) == matchedNameLen) && (id == kElixirKapow))            strcat(itemName, "Elixirs of Spirit"); // Elixirs
        if ((strlen(itemName) == matchedNameLen) && (id == kElixirTingle))            strcat(itemName, "Elixirs"); // Elixirs
        if ((strlen(itemName) == matchedNameLen) && (id == kTomeoftheLost))            strcat(itemName, "Tomes of the Lost"); // Tomes of the Lost
        if ((strlen(itemName) == matchedNameLen) && (id == kMasterIngot))            strcat(itemName, "Master Ingots"); // Master Ingot for advanced armor
        if ((strlen(itemName) == matchedNameLen) && (id == kJadeDust))            strcat(itemName, "Jade Dusts");
        if ((strlen(itemName) == matchedNameLen) && (id == kJadeDustBox))            strcat(itemName, "Jade Dusts");
        if ((strlen(itemName) == matchedNameLen) && (id == kJadeDustPin))            strcat(itemName, "Jade Dusts");
        if ((strlen(itemName) == matchedNameLen) && (id == kJadeDustStatue))            strcat(itemName, "Jade Dusts");
        if ((strlen(itemName) == matchedNameLen) && (id == kJadeDustNecklace))            strcat(itemName, "Jade Dusts");
        if ((strlen(itemName) == matchedNameLen) && (id == kImperfectFerrite))            strcat(itemName, "Imperfect Ferrite");
        if ((strlen(itemName) == matchedNameLen) && (id == kMasterBlacksmithHammer))            strcat(itemName, "Master Blacksmith Hammers");

        if ((strlen(itemName) == matchedNameLen) && (id == kLeatherBall))            strcat(itemName, "Leather Balls");
        if ((strlen(itemName) == matchedNameLen) && (id == kSwivelKnife))            strcat(itemName, "Swivel Knives");
        if ((strlen(itemName) == matchedNameLen) && (id == kSeashellHorn))            strcat(itemName, "Seashell Horns");

        // Names of skin tone potions
        if ((strlen(itemName) == matchedNameLen) && (id == kLightSkintonePotion))            strcat(itemName, "Light Skintone Potions");
        if ((strlen(itemName) == matchedNameLen) && (id == kMediumSkintonePotion))            strcat(itemName, "Medium Skintone Potions");
        if ((strlen(itemName) == matchedNameLen) && (id == kDarkSkintonePotion))            strcat(itemName, "Dark Skintone Potions");
        if ((strlen(itemName) == matchedNameLen) && (id == kMharanSkintonePotion))            strcat(itemName, "Mharan Skintone Potions");
        if ((strlen(itemName) == matchedNameLen) && (id == kUndeadSkintonePotion))            strcat(itemName, "Undead Skintone Potions");

        if ((strlen(itemName) == matchedNameLen) && (id == kJacinth))            strcat(itemName, "Jacinths");
        if ((strlen(itemName) == matchedNameLen) && (id == kOpal))            strcat(itemName, "Opals");
        if ((strlen(itemName) == matchedNameLen) && (id == kEmerald))            strcat(itemName, "Emeralds");
        if ((strlen(itemName) == matchedNameLen) && (id == kSapphire))            strcat(itemName, "Sapphires");
        if ((strlen(itemName) == matchedNameLen) && (id == kTopaz))            strcat(itemName, "Topazes");
        if ((strlen(itemName) == matchedNameLen) && (id == kAquamarine))            strcat(itemName, "Aquamarines");
        if ((strlen(itemName) == matchedNameLen) && (id == kPearl))            strcat(itemName, "Pearls");
        if ((strlen(itemName) == matchedNameLen) && (id == kAmethyst))            strcat(itemName, "Amethysts");

        if ((strlen(itemName) == matchedNameLen) && (id == kIvoryDrinkingHorn))            strcat(itemName, "Ivory Drinking Horns");
        if ((strlen(itemName) == matchedNameLen) && (id == kJadeGameBoard))            strcat(itemName, "Jade Game Boards");
        if ((strlen(itemName) == matchedNameLen) && (id == kBoneDice))            strcat(itemName, "Bone Dice");
        if ((strlen(itemName) == matchedNameLen) && (id == kGoldChalice))            strcat(itemName, "Gold Chalices");
        if ((strlen(itemName) == matchedNameLen) && (id == kCopperChalice))            strcat(itemName, "Copper Chalices");
        if ((strlen(itemName) == matchedNameLen) && (id == kObsidianStatuette))            strcat(itemName, "Obsidian Statuettes");
        if ((strlen(itemName) == matchedNameLen) && (id == kSilverBrooch))            strcat(itemName, "Silver Brooches");
        if ((strlen(itemName) == matchedNameLen) && (id == kGoldBrooch))            strcat(itemName, "Gold Brooches");
        if ((strlen(itemName) == matchedNameLen) && (id == kGoldLocket))            strcat(itemName, "Gold Lockets");
        if ((strlen(itemName) == matchedNameLen) && (id == kGoldComb))            strcat(itemName, "Gold Combes");
        if ((strlen(itemName) == matchedNameLen) && (id == kTapestry))            strcat(itemName, "Tapestries");
        if ((strlen(itemName) == matchedNameLen) && (id == kMasterpiecePainting))            strcat(itemName, "Masterpiece Paintings");
        if ((strlen(itemName) == matchedNameLen) && (id == kBronzeCrown))            strcat(itemName, "Bronze Crowns");
        if ((strlen(itemName) == matchedNameLen) && (id == kSilverCrown))            strcat(itemName, "Silver Crowns");
        if ((strlen(itemName) == matchedNameLen) && (id == kIvoryStatuette))            strcat(itemName, "Ivory Statuettes");
        if ((strlen(itemName) == matchedNameLen) && (id == kBoneStatuette))            strcat(itemName, "Bone Statuettes");
        if ((strlen(itemName) == matchedNameLen) && (id == kSilkHandkerchief))            strcat(itemName, "Silk Handkerchiefs");
        if ((strlen(itemName) == matchedNameLen) && (id == kGoldBracelet))            strcat(itemName, "Gold Bracelets");
        if ((strlen(itemName) == matchedNameLen) && (id == kSilverBell))            strcat(itemName, "Silver Bells");

        if ((strlen(itemName) == matchedNameLen) && (id == kHarp))            strcat(itemName, "Harps");
        if ((strlen(itemName) == matchedNameLen) && (id == kMandolin))            strcat(itemName, "Mandolins");
        if ((strlen(itemName) == matchedNameLen) && (id == kLyre))            strcat(itemName, "Lyres");
        if ((strlen(itemName) == matchedNameLen) && (id == kCittern))            strcat(itemName, "Citterns");

        if ((strlen(itemName) == matchedNameLen) && (id == kQuill))            strcat(itemName, "Quills");
        if ((strlen(itemName) == matchedNameLen) && (id == kBasket))            strcat(itemName, "Baskets");
        if ((strlen(itemName) == matchedNameLen) && (id == kOil))            strcat(itemName, "Oils");
        if ((strlen(itemName) == matchedNameLen) && (id == kRope))            strcat(itemName, "Ropes");
        if ((strlen(itemName) == matchedNameLen) && (id == kSoap))            strcat(itemName, "Soaps");

        if ((strlen(itemName) == matchedNameLen) && (id == kFiber))            strcat(itemName, "Fibers");
        if ((strlen(itemName) == matchedNameLen) && (id == kGreenTeaLeaf))            strcat(itemName, "Green Tea Leaves");
        if ((strlen(itemName) == matchedNameLen) && (id == kChamomileFlower))            strcat(itemName, "Chamomiles");
        if ((strlen(itemName) == matchedNameLen) && (id == kJasmineFlower))            strcat(itemName, "Jasmines");
        if ((strlen(itemName) == matchedNameLen) && (id == kMintLeaf))            strcat(itemName, "Mint Leaves");

        if ((strlen(itemName) == matchedNameLen) && (id == kAndrisianChamomileTea))            strcat(itemName, "Andrisian Chamomile Teas");
        if ((strlen(itemName) == matchedNameLen) && (id == kBrigobaenBlackTea))            strcat(itemName, "Brigobaen Black Teas");
        if ((strlen(itemName) == matchedNameLen) && (id == kGohoranGreenTea))            strcat(itemName, "Gohoran Green Teas");
        if ((strlen(itemName) == matchedNameLen) && (id == kJasmineDragonTea))            strcat(itemName, "Jasmine Dragon Teas");
        if ((strlen(itemName) == matchedNameLen) && (id == kLerilinGinsengTea))            strcat(itemName, "Lerilin Ginseng Teas");
        if ((strlen(itemName) == matchedNameLen) && (id == kLordGreyTea))            strcat(itemName, "Lord Grey Teas");
        if ((strlen(itemName) == matchedNameLen) && (id == kMaraliMintTea))            strcat(itemName, "Marali Mint Teas");
        if ((strlen(itemName) == matchedNameLen) && (id == kPinewoodBlackTea))            strcat(itemName, "Pinewood Black Teas");
        if ((strlen(itemName) == matchedNameLen) && (id == kWinterspiceTea))            strcat(itemName, "Winterspice Teas");
        if ((strlen(itemName) == matchedNameLen) && (id == kHibiscusTea))            strcat(itemName, "Hibiscus Teas");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlackTeaLeaf))            strcat(itemName, "Black Tea Leaves");
        if ((strlen(itemName) == matchedNameLen) && (id == kLemonFruit))            strcat(itemName, "Lemons");
        if ((strlen(itemName) == matchedNameLen) && (id == kOrangeFruit))            strcat(itemName, "Oranges");
        if ((strlen(itemName) == matchedNameLen) && (id == kHibiscusFlower))            strcat(itemName, "Hibiscuses");
        if (strlen(itemName) == matchedNameLen)
        {
            tb_IntegerToString(id, itemName);
            strcat(itemName, " Unidentified Item"); // Dave  strcat(itemName," <Unknown(s)>");
        }
    }
    else
    {
        const size_t matchedNameLen = strlen(itemName);
        if ((id >= 4000) && (id < 5000))
            strcat(itemName, "Scroll");
        if ((strlen(itemName) == matchedNameLen) && (id == kKindling))            strcat(itemName, "Bundle of Kindling");
        if ((strlen(itemName) == matchedNameLen) && (id == kKatana))            strcat(itemName, "Katana");
        if ((strlen(itemName) == matchedNameLen) && (id == kKatanaDurability))            strcat(itemName, "Katana of Durability");
        if ((strlen(itemName) == matchedNameLen) && (id == kKatanaPower))            strcat(itemName, "Katana of Power");
        if ((strlen(itemName) == matchedNameLen) && (id == kKatanaSpeed))            strcat(itemName, "Katana of Speed");
        if ((strlen(itemName) == matchedNameLen) && (id == kKatanaSilver))            strcat(itemName, "Silver Katana");
        if ((strlen(itemName) == matchedNameLen) && (id == kKatanaPoison))            strcat(itemName, "Poison Katana");

        if ((strlen(itemName) == matchedNameLen) && (id == kNeptunesTrident))            strcat(itemName, "Neptune's Trident");
        if ((strlen(itemName) == matchedNameLen) && (id == kFireSword))            strcat(itemName, "Flaming Sword");
        if ((strlen(itemName) == matchedNameLen) && (id == kLongSwordDurability))            strcat(itemName, "Long Sword of Durability");
        if ((strlen(itemName) == matchedNameLen) && (id == kLongSwordPower))            strcat(itemName, "Long Sword of Power");
        if ((strlen(itemName) == matchedNameLen) && (id == kLongSwordSpeed))            strcat(itemName, "Long Sword of Speed");
        if ((strlen(itemName) == matchedNameLen) && (id == kLongSwordSilver))            strcat(itemName, "Silver Long Sword");
        if ((strlen(itemName) == matchedNameLen) && (id == kLongSwordPoison))            strcat(itemName, "Poison Long Sword");

        if ((strlen(itemName) == matchedNameLen) && (id == kBroadSwordDurability))            strcat(itemName, "Broad Sword of Durability");
        if ((strlen(itemName) == matchedNameLen) && (id == kBroadSwordPower))            strcat(itemName, "Broad Sword of Power");
        if ((strlen(itemName) == matchedNameLen) && (id == kBroadSwordSpeed))            strcat(itemName, "Broad Sword of Speed");
        if ((strlen(itemName) == matchedNameLen) && (id == kBroadSwordSilver))            strcat(itemName, "Silver Broad Sword");
        if ((strlen(itemName) == matchedNameLen) && (id == kBroadSwordPoison))            strcat(itemName, "Poison Broad Sword");

        if ((strlen(itemName) == matchedNameLen) && (id == kScimitarDurability))            strcat(itemName, "Scimitar of Durability");
        if ((strlen(itemName) == matchedNameLen) && (id == kScimitarPower))            strcat(itemName, "Scimitar of Power");
        if ((strlen(itemName) == matchedNameLen) && (id == kScimitarSpeed))            strcat(itemName, "Scimitar of Speed");
        if ((strlen(itemName) == matchedNameLen) && (id == kScimitarSilver))            strcat(itemName, "Silver Scimitar");
        if ((strlen(itemName) == matchedNameLen) && (id == kScimitarPoison))            strcat(itemName, "Poison Scimitar");

        if ((strlen(itemName) == matchedNameLen) && (id == kHolyDagger))            strcat(itemName, "Holy Dagger");
        if ((strlen(itemName) == matchedNameLen) && (id == kBloodDagger))            strcat(itemName, "Blood Dagger");

        if ((strlen(itemName) == matchedNameLen) && (id == kKnifeDurability))            strcat(itemName, "Dagger of Durability");
        if ((strlen(itemName) == matchedNameLen) && (id == kKnifePower))            strcat(itemName, "Dagger of Power");
        if ((strlen(itemName) == matchedNameLen) && (id == kKnifeSpeed))            strcat(itemName, "Dagger of Speed");
        if ((strlen(itemName) == matchedNameLen) && (id == kKnifeSilver))            strcat(itemName, "Silver Dagger");
        if ((strlen(itemName) == matchedNameLen) && (id == kKnifePoison))            strcat(itemName, "Poison Dagger");

        if ((strlen(itemName) == matchedNameLen) && (id == kStaveDurability))            strcat(itemName, "Stave of Durability");
        if ((strlen(itemName) == matchedNameLen) && (id == kStavePower))            strcat(itemName, "Stave of Power");
        if ((strlen(itemName) == matchedNameLen) && (id == kStaveSpeed))            strcat(itemName, "Stave of Speed");

        if ((strlen(itemName) == matchedNameLen) && (id == kSickleDurability))            strcat(itemName, "Sickle of Durability");
        if ((strlen(itemName) == matchedNameLen) && (id == kSicklePower))            strcat(itemName, "Sickle of Power");
        if ((strlen(itemName) == matchedNameLen) && (id == kSickleSpeed))            strcat(itemName, "Sickle of Speed");
        if ((strlen(itemName) == matchedNameLen) && (id == kSickleSilver))            strcat(itemName, "Silver Sickle");
        if ((strlen(itemName) == matchedNameLen) && (id == kSicklePoison))            strcat(itemName, "Poison Sickle");

        if ((strlen(itemName) == matchedNameLen) && (id == kClubDurability))            strcat(itemName, "Club of Durability");
        if ((strlen(itemName) == matchedNameLen) && (id == kClubPower))            strcat(itemName, "Club of Power");
        if ((strlen(itemName) == matchedNameLen) && (id == kClubSpeed))            strcat(itemName, "Club of Speed");

        if ((strlen(itemName) == matchedNameLen) && (id == kFlailDurability))            strcat(itemName, "Flail of Durability");
        if ((strlen(itemName) == matchedNameLen) && (id == kFlailPower))            strcat(itemName, "Flail of Power");
        if ((strlen(itemName) == matchedNameLen) && (id == kFlailSpeed))            strcat(itemName, "Flail of Speed");

        if ((strlen(itemName) == matchedNameLen) && (id == kShortBowDurability))            strcat(itemName, "Short Bow of Durability");
        if ((strlen(itemName) == matchedNameLen) && (id == kShortBowPower))            strcat(itemName, "Short Bow of Power");
        if ((strlen(itemName) == matchedNameLen) && (id == kShortBowSpeed))            strcat(itemName, "Short Bow of Speed");

        if ((strlen(itemName) == matchedNameLen) && (id == kBattleAxeDurability))            strcat(itemName, "Battle Axe of Durability");
        if ((strlen(itemName) == matchedNameLen) && (id == kBattleAxePower))            strcat(itemName, "Battle Axe of Power");
        if ((strlen(itemName) == matchedNameLen) && (id == kBattleAxeSpeed))            strcat(itemName, "Battle Axe of Speed");
        if ((strlen(itemName) == matchedNameLen) && (id == kBattleAxeSilver))            strcat(itemName, "Silver Battle Axe");
        if ((strlen(itemName) == matchedNameLen) && (id == kBattleAxePoison))            strcat(itemName, "Poison Battle Axe");

        if ((strlen(itemName) == matchedNameLen) && (id == kHandAxeDurability))            strcat(itemName, "Hand Axe of Durability");
        if ((strlen(itemName) == matchedNameLen) && (id == kHandAxePower))            strcat(itemName, "Hand Axe of Power");
        if ((strlen(itemName) == matchedNameLen) && (id == kHandAxeSpeed))            strcat(itemName, "Hand Axe of Speed");
        if ((strlen(itemName) == matchedNameLen) && (id == kHandAxeSilver))            strcat(itemName, "Silver Hand Axe");
        if ((strlen(itemName) == matchedNameLen) && (id == kHandAxePoison))            strcat(itemName, "Poison Hand Axe");

        if ((strlen(itemName) == matchedNameLen) && (id == kGlaiveDurability))            strcat(itemName, "Glaive of Durability");
        if ((strlen(itemName) == matchedNameLen) && (id == kGlaivePower))            strcat(itemName, "Glaive of Power");
        if ((strlen(itemName) == matchedNameLen) && (id == kGlaiveSpeed))            strcat(itemName, "Glaive of Speed");
        if ((strlen(itemName) == matchedNameLen) && (id == kGlaiveSilver))            strcat(itemName, "Silver Glaive");
        if ((strlen(itemName) == matchedNameLen) && (id == kGlaivePoison))            strcat(itemName, "Poison Glaive");

        if ((strlen(itemName) == matchedNameLen) && (id == kSpearDurability))            strcat(itemName, "Spear of Durability");
        if ((strlen(itemName) == matchedNameLen) && (id == kSpearPower))            strcat(itemName, "Spear of Power");
        if ((strlen(itemName) == matchedNameLen) && (id == kSpearSpeed))            strcat(itemName, "Spear of Speed");
        if ((strlen(itemName) == matchedNameLen) && (id == kSpearSilver))            strcat(itemName, "Silver Spear");
        if ((strlen(itemName) == matchedNameLen) && (id == kSpearPoison))            strcat(itemName, "Poison Spear");

        if ((strlen(itemName) == matchedNameLen) && (id == kLongBowDurability))            strcat(itemName, "Long Bow of Durability");
        if ((strlen(itemName) == matchedNameLen) && (id == kLongBowPower))            strcat(itemName, "Long Bow of Power");
        if ((strlen(itemName) == matchedNameLen) && (id == kLongBowSpeed))            strcat(itemName, "Long Bow of Speed");

        if ((strlen(itemName) == matchedNameLen) && (id == kWarHammerDurability))            strcat(itemName, "War Hammer of Durability");
        if ((strlen(itemName) == matchedNameLen) && (id == kWarHammerPower))            strcat(itemName, "War Hammer of Power");
        if ((strlen(itemName) == matchedNameLen) && (id == kWarHammerSpeed))            strcat(itemName, "War Hammer of Speed");

        if ((strlen(itemName) == matchedNameLen) && (id == kMaceDurability))            strcat(itemName, "Mace of Durability");
        if ((strlen(itemName) == matchedNameLen) && (id == kMacePower))            strcat(itemName, "Mace of Power");
        if ((strlen(itemName) == matchedNameLen) && (id == kMaceSpeed))            strcat(itemName, "Mace of Speed");

        if ((strlen(itemName) == matchedNameLen) && (id == kLongSword))            strcat(itemName, "Long Sword");
        if ((strlen(itemName) == matchedNameLen) && (id == kBroadSword))            strcat(itemName, "Broad Sword");
        if ((strlen(itemName) == matchedNameLen) && (id == kScimitar))            strcat(itemName, "Scimitar");
        if ((strlen(itemName) == matchedNameLen) && (id == kKnife))            strcat(itemName, "Dagger");
        if ((strlen(itemName) == matchedNameLen) && (id == kSextant))            strcat(itemName, "Sextant");
        if ((strlen(itemName) == matchedNameLen) && (id == kShears))            strcat(itemName, "Shears");
        if ((strlen(itemName) == matchedNameLen) && (id == kRatTail))            strcat(itemName, "Rat Tail");
        if ((strlen(itemName) == matchedNameLen) && (id == kStave))            strcat(itemName, "Stave");
        if ((strlen(itemName) == matchedNameLen) && (id == kGMStaff))            strcat(itemName, "Poking Stick");
        if ((strlen(itemName) == matchedNameLen) && (id == kSickle))            strcat(itemName, "Sickle");
        if ((strlen(itemName) == matchedNameLen) && (id == kClub))            strcat(itemName, "Club");
        if ((strlen(itemName) == matchedNameLen) && (id == kFlail))            strcat(itemName, "Flail");
        if ((strlen(itemName) == matchedNameLen) && (id == kShortBow))            strcat(itemName, "Short Bow");
        if ((strlen(itemName) == matchedNameLen) && (id == kLongBow))            strcat(itemName, "Long Bow");
        if ((strlen(itemName) == matchedNameLen) && (id == kBattleAxe))            strcat(itemName, "Battle Axe");
        if ((strlen(itemName) == matchedNameLen) && (id == kFrostAxe))            strcat(itemName, "Frost Axe");
        if ((strlen(itemName) == matchedNameLen) && (id == kHandAxe))            strcat(itemName, "Hand Axe");
        if ((strlen(itemName) == matchedNameLen) && (id == kCentaurMiningAxe))            strcat(itemName, "Centaur Mining Axe");
        if ((strlen(itemName) == matchedNameLen) && (id == kDwarvenHandAxe))            strcat(itemName, "Dwarven Hand Axe");
        if ((strlen(itemName) == matchedNameLen) && (id == kDwarvenMiningAxe))            strcat(itemName, "Dwarven Mining Axe");
        if ((strlen(itemName) == matchedNameLen) && (id == kAmberAxe))            strcat(itemName, "Amber Axe");
        if ((strlen(itemName) == matchedNameLen) && (id == kGlaive))            strcat(itemName, "Glaive");
        if ((strlen(itemName) == matchedNameLen) && (id == kSpear))            strcat(itemName, "Spear");

        if ((strlen(itemName) == matchedNameLen) && (id == kChainLegs))            strcat(itemName, "Chain Mail Legs");
        if ((strlen(itemName) == matchedNameLen) && (id == kChainArms))            strcat(itemName, "Chain Mail Arms");
        if ((strlen(itemName) == matchedNameLen) && (id == kPlateArms))            strcat(itemName, "Plate Arms");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlackPlateArms))            strcat(itemName, "Black Plate Arms");
        if ((strlen(itemName) == matchedNameLen) && (id == kChainGauntlets))            strcat(itemName, "Chain Mail Gloves");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlackPlateGauntlets))            strcat(itemName, "Black Plate Gauntlets");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlackOpenPlateHelmet))            strcat(itemName, "Black Open Plate Helmet");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlackSlottedPlateHelmet))            strcat(itemName, "Black Slotted Plate Helmet");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlackClosedPlateHelmet))            strcat(itemName, "Black Closed Plate Helmet");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlackVikingHelmet))            strcat(itemName, "Black Viking Helmet");

        if ((strlen(itemName) == matchedNameLen) && (id == kBreastPlate))            strcat(itemName, "Plate Breast");
        if ((strlen(itemName) == matchedNameLen) && (id == kLegsPlate))            strcat(itemName, "Plate Legs");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlackBreastPlate))            strcat(itemName, "Black Plate Breast");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlackLegsPlate))            strcat(itemName, "Black Plate Legs");
        if ((strlen(itemName) == matchedNameLen) && (id == kBreastChain))            strcat(itemName, "Chain Breast");

        if ((strlen(itemName) == matchedNameLen) && (id == kMedalShield))            strcat(itemName, "Metal Shield");
        if ((strlen(itemName) == matchedNameLen) && (id == kWoodenShield))            strcat(itemName, "Wooden Shield");

        if ((strlen(itemName) == matchedNameLen) && (id == kSlottedPlateHelmet))            strcat(itemName, "Slotted Plate Helmet");
        if ((strlen(itemName) == matchedNameLen) && (id == kClosedPlateHelmet))            strcat(itemName, "Closed Plate Helmet");
        if ((strlen(itemName) == matchedNameLen) && (id == kVikingHelmet))            strcat(itemName, "Viking Helmet");
        if ((strlen(itemName) == matchedNameLen) && (id == kChainMailHelmet))            strcat(itemName, "Chain Mail Coif");

        if ((strlen(itemName) == matchedNameLen) && (id == kOpenPlateHelmet))            strcat(itemName, "Open Plate Helmet");
        if ((strlen(itemName) == matchedNameLen) && (id == kPlateGauntlets))            strcat(itemName, "Plate Gauntlets");

        if ((strlen(itemName) == matchedNameLen) && (id == kLeatherBelt))            strcat(itemName, "Leather Belt");
        if ((strlen(itemName) == matchedNameLen) && (id == kAncientTome))            strcat(itemName, "Ancient Tome");
        if ((strlen(itemName) == matchedNameLen) && (id == kIceCrystal))            strcat(itemName, "Ice Crystal");

        if ((strlen(itemName) == matchedNameLen) && (id == kGoldMirror))            strcat(itemName, "Gold Mirror");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlueTicket))            strcat(itemName, "Blue Ticket");
        if ((strlen(itemName) == matchedNameLen) && (id == kBookOfTheDead))            strcat(itemName, "Book of the Dead");
        if ((strlen(itemName) == matchedNameLen) && (id == kMagicRune))            strcat(itemName, "Magic Rune");
        if ((strlen(itemName) == matchedNameLen) && (id == kSilverDragonClaw))            strcat(itemName, "Silver Dragon Claw");
        if ((strlen(itemName) == matchedNameLen) && (id == kRubyHeart))            strcat(itemName, "Ruby Heart");
        if ((strlen(itemName) == matchedNameLen) && (id == kBookOfTheStars))            strcat(itemName, "Book of the Stars");
        if ((strlen(itemName) == matchedNameLen) && (id == kKingsSeal))            strcat(itemName, "King's Seal");
        if ((strlen(itemName) == matchedNameLen) && (id == kCrystalFlask))            strcat(itemName, "Crystal Flask");
        if ((strlen(itemName) == matchedNameLen) && (id == kSilverLeaf))            strcat(itemName, "Silver Leaf");
        if ((strlen(itemName) == matchedNameLen) && (id == kTomeOfTheDamned))            strcat(itemName, "Tome of the Damned");
        if ((strlen(itemName) == matchedNameLen) && (id == kTomeOfLife))            strcat(itemName, "Tome of Life");
        if ((strlen(itemName) == matchedNameLen) && (id == kGoldenFleece))            strcat(itemName, "Golden Fleece");
        if ((strlen(itemName) == matchedNameLen) && (id == kGuildHallDeed))            strcat(itemName, "Guild Hall Deed");
        if ((strlen(itemName) == matchedNameLen) && (id == kHouseDeed))            strcat(itemName, "House Deed");

        if ((strlen(itemName) == matchedNameLen) && (id == kCrystalSkull))            strcat(itemName, "Shattered Crystal Skull");
        if ((strlen(itemName) == matchedNameLen) && (id == kCrystalSkullPure))            strcat(itemName, "Crystal Skull");
        if ((strlen(itemName) == matchedNameLen) && (id == kKingsPortrait))            strcat(itemName, "King's Portrait");
        if ((strlen(itemName) == matchedNameLen) && (id == kPrayerRug))            strcat(itemName, "Prayer Rug");

        if ((strlen(itemName) == matchedNameLen) && (id == kRubbish))            strcat(itemName, "Useless Object");
        if ((strlen(itemName) == matchedNameLen) && (id == kRubbishh))            strcat(itemName, "Useless Object");
        if ((strlen(itemName) == matchedNameLen) && (id == kRubbishhh))            strcat(itemName, "Useless Object");
        // else if (id==kLightBlueBreastLeather)                strcat(itemName,"Light Blue Leather Breast");
        // else if (id==kRedBreastLeather)                          strcat(itemName,"Red Leather Breast");
        // else if (id==kBlueBreastLeather)                     strcat(itemName,"Blue Leather Breast");
        if ((strlen(itemName) == matchedNameLen) && (id == kBrownBreastLeather))            strcat(itemName, "Leather Breast");
        if ((strlen(itemName) == matchedNameLen) && (id == kBrownLeatherLegs))            strcat(itemName, "Leather Legs");
        if ((strlen(itemName) == matchedNameLen) && (id == kBrownLeatherArms))            strcat(itemName, "Leather Arms");

        if ((strlen(itemName) == matchedNameLen) && (id == kBlackBreastLeather))            strcat(itemName, "Black Leather Breast");
        if ((strlen(itemName) == matchedNameLen) && (id == kGreenBreastLeather))            strcat(itemName, "Green Leather Breast");
        if ((strlen(itemName) == matchedNameLen) && (id == kPurpleBreastLeather))            strcat(itemName, "Purple Leather Breast");
        if ((strlen(itemName) == matchedNameLen) && (id == kYellowBreastLeather))            strcat(itemName, "Yellow Leather Breast");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlueBreastLeather))            strcat(itemName, "Blue Leather Breast");

        if ((strlen(itemName) == matchedNameLen) && (id == kBlackLeatherLegs))            strcat(itemName, "Black Leather Legs");
        if ((strlen(itemName) == matchedNameLen) && (id == kGreenLeatherLegs))            strcat(itemName, "Green Leather Legs");
        if ((strlen(itemName) == matchedNameLen) && (id == kPurpleLeatherLegs))            strcat(itemName, "Purple Leather Legs");
        if ((strlen(itemName) == matchedNameLen) && (id == kYellowLeatherLegs))            strcat(itemName, "Yellow Leather Legs");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlueLeatherLegs))            strcat(itemName, "Blue Leather Legs");

        if ((strlen(itemName) == matchedNameLen) && (id == kBlackLeatherArms))            strcat(itemName, "Black Leather Arms");
        if ((strlen(itemName) == matchedNameLen) && (id == kGreenLeatherArms))            strcat(itemName, "Green Leather Arms");
        if ((strlen(itemName) == matchedNameLen) && (id == kPurpleLeatherArms))            strcat(itemName, "Purple Leather Arms");
        if ((strlen(itemName) == matchedNameLen) && (id == kYellowLeatherArms))            strcat(itemName, "Yellow Leather Arms");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlueLeatherArms))            strcat(itemName, "Blue Leather Arms");

        if ((strlen(itemName) == matchedNameLen) && (id == kFishSteak))            strcat(itemName, "Fish Steak");
        if ((strlen(itemName) == matchedNameLen) && (id == kCookedSteak))            strcat(itemName, "Steak");
        if ((strlen(itemName) == matchedNameLen) && (id == kRawSteak))            strcat(itemName, "Raw Steak");
        if ((strlen(itemName) == matchedNameLen) && (id == kLoafOfBread))            strcat(itemName, "Loaf of Bread");
        if ((strlen(itemName) == matchedNameLen) && (id == kCandy))            strcat(itemName, "Piece of Candy");
        if ((strlen(itemName) == matchedNameLen) && (id == kApple))            strcat(itemName, "Apple");
        if ((strlen(itemName) == matchedNameLen) && (id == kBanana))            strcat(itemName, "Banana");

        if ((strlen(itemName) == matchedNameLen) && (id == kGoldenBox))            strcat(itemName, "Golden Box");
        if ((strlen(itemName) == matchedNameLen) && (id == kBody))            strcat(itemName, "Body");

        if ((strlen(itemName) == matchedNameLen) && (id == kRedEgg))            strcat(itemName, "Red Egg");
        if ((strlen(itemName) == matchedNameLen) && (id == kPurpleEgg))            strcat(itemName, "Purple Egg");
        if ((strlen(itemName) == matchedNameLen) && (id == kGreenEgg))            strcat(itemName, "Green Egg");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlueEgg))            strcat(itemName, "Blue Egg");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlackEgg))            strcat(itemName, "Black Egg");
        if ((strlen(itemName) == matchedNameLen) && (id == kIndigoEgg))            strcat(itemName, "Indigo Egg");

        if ((strlen(itemName) == matchedNameLen) && (id == kBlueFlag))            strcat(itemName, "Blue Flag");
        if ((strlen(itemName) == matchedNameLen) && (id == kRedFlag))            strcat(itemName, "Red Flag");
        if ((strlen(itemName) == matchedNameLen) && (id == kGreenFlag))            strcat(itemName, "Green Flag");
        if ((strlen(itemName) == matchedNameLen) && (id == kYellowFlag))            strcat(itemName, "Yellow Flag");

        if ((strlen(itemName) == matchedNameLen) && (id == kOrbOfSeeing))            strcat(itemName, "Orb of Seeing");
        if ((strlen(itemName) == matchedNameLen) && (id == kRedRose))            strcat(itemName, "Red Rose");
        if ((strlen(itemName) == matchedNameLen) && (id == kYellowRose))            strcat(itemName, "Yellow Rose");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlackRose))            strcat(itemName, "Black Rose");
        // Dave
        if ((strlen(itemName) == matchedNameLen) && (id == kBlueRose))            strcat(itemName, "Blue Rose");
        if ((strlen(itemName) == matchedNameLen) && (id == kPurpleRose))            strcat(itemName, "Purple Rose");

        if ((strlen(itemName) == matchedNameLen) && (id == kSpiderFang))            strcat(itemName, "Spider Fang");
        if ((strlen(itemName) == matchedNameLen) && (id == kScorpionStinger))            strcat(itemName, "Scorpion Stinger");

        if ((strlen(itemName) == matchedNameLen) && (id == kGrayWizardHat))            strcat(itemName, "Gray Wizard Hat");
        if ((strlen(itemName) == matchedNameLen) && (id == kLightBlueWizardHat))            strcat(itemName, "Light Blue Wizard Hat");
        if ((strlen(itemName) == matchedNameLen) && (id == kRedWizardHat))            strcat(itemName, "Red Wizard Hat");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlueWizardHat))            strcat(itemName, "Blue Wizard Hat");
        if ((strlen(itemName) == matchedNameLen) && (id == kBrownWizardHat))            strcat(itemName, "Brown Wizard Hat");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlackWizardHat))            strcat(itemName, "Black Wizard Hat");
        if ((strlen(itemName) == matchedNameLen) && (id == kGreenWizardHat))            strcat(itemName, "Green Wizard Hat");
        if ((strlen(itemName) == matchedNameLen) && (id == kPurpleWizardHat))            strcat(itemName, "Purple Wizard Hat");
        if ((strlen(itemName) == matchedNameLen) && (id == kYellowWizardHat))            strcat(itemName, "Yellow Wizard Hat");

        if ((strlen(itemName) == matchedNameLen) && (id == kGrayJesterHat))            strcat(itemName, "Gray Jester Hat");
        if ((strlen(itemName) == matchedNameLen) && (id == kLightBlueJesterHat))            strcat(itemName, "Light Blue Jester Hat");
        if ((strlen(itemName) == matchedNameLen) && (id == kRedJesterHat))            strcat(itemName, "Red Jester Hat");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlueJesterHat))            strcat(itemName, "Blue Jester Hat");
        if ((strlen(itemName) == matchedNameLen) && (id == kBrownJesterHat))            strcat(itemName, "Brown Jester Hat");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlackJesterHat))            strcat(itemName, "Black Jester Hat");
        if ((strlen(itemName) == matchedNameLen) && (id == kGreenJesterHat))            strcat(itemName, "Green Jester Hat");
        if ((strlen(itemName) == matchedNameLen) && (id == kPurpleJesterHat))            strcat(itemName, "Purple Jester Hat");
        if ((strlen(itemName) == matchedNameLen) && (id == kYellowJesterHat))            strcat(itemName, "Yellow Jester Hat");

        if ((strlen(itemName) == matchedNameLen) && (id == kGoldCrown))            strcat(itemName, "Gold Crown");

        if ((strlen(itemName) == matchedNameLen) && (id == kEmptyBottle))            strcat(itemName, "Empty Bottle");
        if ((strlen(itemName) == matchedNameLen) && (id == kLog))            strcat(itemName, "Log");
        if ((strlen(itemName) == matchedNameLen) && (id == kFerriteOre))            strcat(itemName, "Ferrite");
        if ((strlen(itemName) == matchedNameLen) && (id == kEtherite))            strcat(itemName, "Etherite");
        if ((strlen(itemName) == matchedNameLen) && (id == kEtheriteWood))            strcat(itemName, "Extract Etherite (Log)");
        if ((strlen(itemName) == matchedNameLen) && (id == kEtheriteFerrite))            strcat(itemName, "Extract Etherite (Ferrite)");
        // Dave
        if ((strlen(itemName) == matchedNameLen) && (id == kBlackEtherite))            strcat(itemName, "Extract Etherite (Black Ferrite)");
        if ((strlen(itemName) == matchedNameLen) && (id == kIngot))            strcat(itemName, "Ingot");
        if ((strlen(itemName) == matchedNameLen) && (id == kFishingPole))            strcat(itemName, "Fishing Pole");
        if ((strlen(itemName) == matchedNameLen) && (id == kLobsterPole))            strcat(itemName, "Lobster Pole");
        if ((strlen(itemName) == matchedNameLen) && (id == kEelPole))            strcat(itemName, "Eel Pole");
        if ((strlen(itemName) == matchedNameLen) && (id == kTrout))            strcat(itemName, "Trout");
        if ((strlen(itemName) == matchedNameLen) && (id == kRaft))            strcat(itemName, "Raft");
        if ((strlen(itemName) == matchedNameLen) && (id == kLock))            strcat(itemName, "Lock");
        if ((strlen(itemName) == matchedNameLen) && (id == kTrap))            strcat(itemName, "Trap");
        if ((strlen(itemName) == matchedNameLen) && (id == kBandage))            strcat(itemName, "Bandage");
        if ((strlen(itemName) == matchedNameLen) && (id == kEelPie))            strcat(itemName, "Eel Pie");
        if ((strlen(itemName) == matchedNameLen) && (id == kLobsterPie))            strcat(itemName, "Lobster Pie");
        if ((strlen(itemName) == matchedNameLen) && (id == kDriedTrout))            strcat(itemName, "Dried Trout");
        if ((strlen(itemName) == matchedNameLen) && (id == kApplePie))            strcat(itemName, "Apple Pie");
        if ((strlen(itemName) == matchedNameLen) && (id == kGingerBread))            strcat(itemName, "Ginger Bread");
        if ((strlen(itemName) == matchedNameLen) && (id == kOatMealCake))            strcat(itemName, "Oat Meal Cake");
        if ((strlen(itemName) == matchedNameLen) && (id == kLobsterSoup))            strcat(itemName, "Lobster Soup");
        if ((strlen(itemName) == matchedNameLen) && (id == kMugOfAle))            strcat(itemName, "Mug Of Ale");
        if ((strlen(itemName) == matchedNameLen) && (id == kBoiledLobster))            strcat(itemName, "Boiled Lobster");
        if ((strlen(itemName) == matchedNameLen) && (id == kBagOfFlour))            strcat(itemName, "Bag of Flour");
        if ((strlen(itemName) == matchedNameLen) && (id == kBananaPie))            strcat(itemName, "Banana Pie");
        if ((strlen(itemName) == matchedNameLen) && (id == kRoastedGaperStalk))            strcat(itemName, "Roasted Gaper Stalk");

        if ((strlen(itemName) == matchedNameLen) && (id == kGrayShirt))            strcat(itemName, "Gray Shirt");
        if ((strlen(itemName) == matchedNameLen) && (id == kLightBlueShirt))            strcat(itemName, "Light Blue Shirt");
        if ((strlen(itemName) == matchedNameLen) && (id == kRedShirt))            strcat(itemName, "Red Shirt");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlueShirt))            strcat(itemName, "Blue Shirt");
        if ((strlen(itemName) == matchedNameLen) && (id == kBrownShirt))            strcat(itemName, "Brown Shirt");
        if ((strlen(itemName) == matchedNameLen) && (id == KBlackShirt))            strcat(itemName, "Black Shirt");
        if ((strlen(itemName) == matchedNameLen) && (id == kGreenShirt))            strcat(itemName, "Green Shirt");
        if ((strlen(itemName) == matchedNameLen) && (id == kPurpleShirt))            strcat(itemName, "Purple Shirt");
        if ((strlen(itemName) == matchedNameLen) && (id == kYellowShirt))            strcat(itemName, "Yellow Shirt");

        if ((strlen(itemName) == matchedNameLen) && (id == kGrayPants))            strcat(itemName, "Pair of Gray Pants");
        if ((strlen(itemName) == matchedNameLen) && (id == kLightBluePants))            strcat(itemName, "Pair of Light Blue Pants");
        if ((strlen(itemName) == matchedNameLen) && (id == kRedPants))            strcat(itemName, "Pair of Red Pants");
        if ((strlen(itemName) == matchedNameLen) && (id == kBluePants))            strcat(itemName, "Pair of Blue Pants");
        if ((strlen(itemName) == matchedNameLen) && (id == kBrownPants))            strcat(itemName, "Pair of Brown Pants");
        if ((strlen(itemName) == matchedNameLen) && (id == KBlackPants))            strcat(itemName, "Pair of Black Pants");
        if ((strlen(itemName) == matchedNameLen) && (id == kGreenPants))            strcat(itemName, "Pair of Green Pants");
        if ((strlen(itemName) == matchedNameLen) && (id == kPurplePants))            strcat(itemName, "Pair of Purple Pants");
        if ((strlen(itemName) == matchedNameLen) && (id == kYellowPants))            strcat(itemName, "Pair of Yellow Pants");

        if ((strlen(itemName) == matchedNameLen) && (id == kLightBlueBoots))            strcat(itemName, "Pair of Light Blue Boots");
        if ((strlen(itemName) == matchedNameLen) && (id == kRedBoots))            strcat(itemName, "Pair of Red Boots");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlueBoots))            strcat(itemName, "Pair of Blue Boots");
        if ((strlen(itemName) == matchedNameLen) && (id == kBrownBoots))            strcat(itemName, "Pair of Brown Boots");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlackBoots))            strcat(itemName, "Pair of Black Boots");
        if ((strlen(itemName) == matchedNameLen) && (id == kGreenBoots))            strcat(itemName, "Pair of Green Boots");
        if ((strlen(itemName) == matchedNameLen) && (id == kPurpleBoots))            strcat(itemName, "Pair of Purple Boots");
        if ((strlen(itemName) == matchedNameLen) && (id == kYellowBoots))            strcat(itemName, "Pair of Yellow Boots");
        if ((strlen(itemName) == matchedNameLen) && (id == kGrayBoots))            strcat(itemName, "Pair of Gray Boots");
        if ((strlen(itemName) == matchedNameLen) && (id == kRoyalRobe))            strcat(itemName, "Royal Robe");
        if ((strlen(itemName) == matchedNameLen) && (id == kGMRobe))            strcat(itemName, "GM Robe");
        if ((strlen(itemName) == matchedNameLen) && (id == kGrayRobe))            strcat(itemName, "Gray Robe");
        if ((strlen(itemName) == matchedNameLen) && (id == kLightBlueRobe))            strcat(itemName, "Light Blue Robe");
        if ((strlen(itemName) == matchedNameLen) && (id == kRedRobe))            strcat(itemName, "Red Robe");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlueRobe))            strcat(itemName, "Blue Robe");
        if ((strlen(itemName) == matchedNameLen) && (id == kBrownRobe))            strcat(itemName, "Brown Robe");
        if ((strlen(itemName) == matchedNameLen) && (id == KBlackRobe))            strcat(itemName, "Black Robe");
        if ((strlen(itemName) == matchedNameLen) && (id == kGreenRobe))            strcat(itemName, "Green Robe");
        if ((strlen(itemName) == matchedNameLen) && (id == kPurpleRobe))            strcat(itemName, "Purple Robe");
        if ((strlen(itemName) == matchedNameLen) && (id == kYellowRobe))            strcat(itemName, "Yellow Robe");
        if ((strlen(itemName) == matchedNameLen) && (id == kOrangeRobe))            strcat(itemName, "Orange Robe");
        if ((strlen(itemName) == matchedNameLen) && (id == kWhiteRobe))            strcat(itemName, "White Robe");
        if ((strlen(itemName) == matchedNameLen) && (id == kSandyBrownRobe))            strcat(itemName, "Sandy Brown Robe");
        if ((strlen(itemName) == matchedNameLen) && (id == kSlateRobe))            strcat(itemName, "Slate Robe");
        if ((strlen(itemName) == matchedNameLen) && (id == kLotusRobe))            strcat(itemName, "Lotus Robe");
        if ((strlen(itemName) == matchedNameLen) && (id == kCopperRobe))            strcat(itemName, "Copper Robe");
        if ((strlen(itemName) == matchedNameLen) && (id == kDarkJadeRobe))            strcat(itemName, "Dark Jade Robe");
        if ((strlen(itemName) == matchedNameLen) && (id == kAquaRobe))            strcat(itemName, "Aqua Robe");
        if ((strlen(itemName) == matchedNameLen) && (id == kJamRobe))            strcat(itemName, "Jam Robe");
        if ((strlen(itemName) == matchedNameLen) && (id == kPeachRobe))            strcat(itemName, "Peach Robe");
        if ((strlen(itemName) == matchedNameLen) && (id == kHibiscusRobe))            strcat(itemName, "Hibiscus Robe");
        if ((strlen(itemName) == matchedNameLen) && (id == kPlumRobe))            strcat(itemName, "Plum Robe");
        if ((strlen(itemName) == matchedNameLen) && (id == kPearlRobe))            strcat(itemName, "Pearl Robe");
        if ((strlen(itemName) == matchedNameLen) && (id == kVioletRobe))            strcat(itemName, "Violet Robe");
        if ((strlen(itemName) == matchedNameLen) && (id == kIndigoRobe))            strcat(itemName, "Indigo Robe");
        if ((strlen(itemName) == matchedNameLen) && (id == kAmethystRobe))            strcat(itemName, "Amethyst Robe");
        if ((strlen(itemName) == matchedNameLen) && (id == kUniversityRobe))            strcat(itemName, "University Robe");
        if ((strlen(itemName) == matchedNameLen) && (id == kCobaltRobe))            strcat(itemName, "Cobalt Robe");
        if ((strlen(itemName) == matchedNameLen) && (id == kMaraliMossRobe))            strcat(itemName, "Marali Moss Robe");
        if ((strlen(itemName) == matchedNameLen) && (id == kOliveRobe))            strcat(itemName, "Olive Robe");
        if ((strlen(itemName) == matchedNameLen) && (id == kWelifPineRobe))            strcat(itemName, "Welif Pine Robe");
        if ((strlen(itemName) == matchedNameLen) && (id == kMharineRobe))            strcat(itemName, "Mharine Robe");
        if ((strlen(itemName) == matchedNameLen) && (id == kLavenderRobe))            strcat(itemName, "Lavender Robe");
        if ((strlen(itemName) == matchedNameLen) && (id == kGrayRobeProtection))            strcat(itemName, "Gray Robe of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kLightBlueRobeProtection))            strcat(itemName, "Light Blue Robe of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kRedRobeProtection))            strcat(itemName, "Red Robe of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlueRobeProtection))            strcat(itemName, "Blue Robe of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kBrownRobeProtection))            strcat(itemName, "Brown Robe of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlackRobeProtection))            strcat(itemName, "Black Robe of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kGreenRobeProtection))            strcat(itemName, "Green Robe of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kPurpleRobeProtection))            strcat(itemName, "Purple Robe of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kYellowRobeProtection))            strcat(itemName, "Yellow Robe of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kSandyBrownRobeProtection))            strcat(itemName, "Sandy Brown Robe of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kSlateRobeProtection))            strcat(itemName, "Slate Robe of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kLotusRobeProtection))            strcat(itemName, "Lotus Robe of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kCopperRobeProtection))            strcat(itemName, "Copper Robe of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kDarkJadeRobeProtection))            strcat(itemName, "Dark Jade Robe of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kAquaRobeProtection))            strcat(itemName, "Aqua Robe of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kJamRobeProtection))            strcat(itemName, "Jam Robe of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kPeachRobeProtection))            strcat(itemName, "Peach Robe of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kHibiscusRobeProtection))            strcat(itemName, "Hibiscus Robe of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kPlumRobeProtection))            strcat(itemName, "Plum Robe of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kPearlRobeProtection))            strcat(itemName, "Pearl Robe of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kVioletRobeProtection))            strcat(itemName, "Violet Robe of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kIndigoRobeProtection))            strcat(itemName, "Indigo Robe of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kAmethystRobeProtection))            strcat(itemName, "Amethyst Robe of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kUniversityRobeProtection))            strcat(itemName, "University Robe of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kCobaltRobeProtection))            strcat(itemName, "Cobalt Robe of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kMaraliMossRobeProtection))            strcat(itemName, "Marali Moss Robe of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kOliveRobeProtection))            strcat(itemName, "Olive Robe of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kWelifPineRobeProtection))            strcat(itemName, "Welif Pine Robe of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kMharineRobeProtection))            strcat(itemName, "Mharine Robe of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kLavenderRobeProtection))            strcat(itemName, "Lavender Robe of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kOrangeRobeProtection))            strcat(itemName, "Orange Robe of Protection");
        if ((strlen(itemName) == matchedNameLen) && (id == kGrayRobeResistance))            strcat(itemName, "Gray Robe of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kLightBlueRobeResistance))            strcat(itemName, "Light Blue Robe of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kRedRobeResistance))            strcat(itemName, "Red Robe of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlueRobeResistance))            strcat(itemName, "Blue Robe of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kBrownRobeResistance))            strcat(itemName, "Brown Robe of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == KBlackRobeResistance))            strcat(itemName, "Black Robe of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kGreenRobeResistance))            strcat(itemName, "Green Robe of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kPurpleRobeResistance))            strcat(itemName, "Purple Robe of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kYellowRobeResistance))            strcat(itemName, "Yellow Robe of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kSandyBrownRobeResistance))            strcat(itemName, "Sandy Brown Robe of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kSlateRobeResistance))            strcat(itemName, "Slate Robe of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kLotusRobeResistance))            strcat(itemName, "Lotus Robe of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kCopperRobeResistance))            strcat(itemName, "Copper Robe of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kDarkJadeRobeResistance))            strcat(itemName, "Dark Jade Robe of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kAquaRobeResistance))            strcat(itemName, "Aqua Robe of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kJamRobeResistance))            strcat(itemName, "Jam Robe of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kPeachRobeResistance))            strcat(itemName, "Peach Robe of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kHibiscusRobeResistance))            strcat(itemName, "Hibiscus Robe of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kPlumRobeResistance))            strcat(itemName, "Plum Robe of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kPearlRobeResistance))            strcat(itemName, "Pearl Robe of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kVioletRobeResistance))            strcat(itemName, "Violet Robe of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kIndigoRobeResistance))            strcat(itemName, "Indigo Robe of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kAmethystRobeResistance))            strcat(itemName, "Amethyst Robe of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kUniversityRobeResistance))            strcat(itemName, "University Robe of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kCobaltRobeResistance))            strcat(itemName, "Cobalt Robe of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kMaraliMossRobeResistance))            strcat(itemName, "Marali Moss Robe of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kOliveRobeResistance))            strcat(itemName, "Olive Robe of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kWelifPineRobeResistance))            strcat(itemName, "Welif Pine Robe of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kMharineRobeResistance))            strcat(itemName, "Mharine Robe of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kLavenderRobeResistance))            strcat(itemName, "Lavender Robe of Resistance");
        if ((strlen(itemName) == matchedNameLen) && (id == kOrangeRobeResistance))            strcat(itemName, "Orange Robe of Resistance");

        if ((strlen(itemName) == matchedNameLen) && (id == kLobster))            strcat(itemName, "Lobster");
        if ((strlen(itemName) == matchedNameLen) && (id == kSkull))            strcat(itemName, "Skull");
        if ((strlen(itemName) == matchedNameLen) && (id == kWarHammer))            strcat(itemName, "War Hammer");
        if ((strlen(itemName) == matchedNameLen) && (id == kMace))            strcat(itemName, "Mace");
        // else if (id==kRoyalScepter)                      strcat(itemName,"Royal Sceptre");  //Dave 11-15-2012
        // else if (id==kMiningShovel)              strcat(itemName,"Mining Shovel");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlacksmithHammer))            strcat(itemName, "Blacksmith Hammer");
        if ((strlen(itemName) == matchedNameLen) && (id == kCarvingKnife))            strcat(itemName, "Carving Knife");
        if ((strlen(itemName) == matchedNameLen) && (id == kMiningAxe))            strcat(itemName, "Mining Axe");
        if ((strlen(itemName) == matchedNameLen) && (id == kCoalAxe))            strcat(itemName, "Coal Axe");
        if ((strlen(itemName) == matchedNameLen) && (id == kWoodworkingTools))            strcat(itemName, "Set of Woodworking Tools");
        if ((strlen(itemName) == matchedNameLen) && (id == kTinkeringTools))            strcat(itemName, "Set of Tinkering Tools");
        if ((strlen(itemName) == matchedNameLen) && (id == kPackOfNails))            strcat(itemName, "Pack of Nails");
        if ((strlen(itemName) == matchedNameLen) && (id == kBoard))            strcat(itemName, "Board");
        if ((strlen(itemName) == matchedNameLen) && (id == kArrow))            strcat(itemName, "Arrow");
        if ((strlen(itemName) == matchedNameLen) && (id == kBolt))            strcat(itemName, "Bolt");

        // else if (id==kBlankScroll)               strcat(itemName,"Blank Scroll");

        if ((strlen(itemName) == matchedNameLen) && (id == kLesserHealPotion))            strcat(itemName, "Lesser Heal Potion");
        if ((strlen(itemName) == matchedNameLen) && (id == kGreaterHealPotion))            strcat(itemName, "Greater Heal Potion");
        if ((strlen(itemName) == matchedNameLen) && (id == kFullHealPotion))            strcat(itemName, "Full Heal Potion");
        if ((strlen(itemName) == matchedNameLen) && (id == kGreaterManaPotion))            strcat(itemName, "Greater Mana Potion");
        if ((strlen(itemName) == matchedNameLen) && (id == kLesserManaPotion))            strcat(itemName, "Lesser Mana Potion");

        if ((strlen(itemName) == matchedNameLen) && (id == kLesserDetoxifyPotion))            strcat(itemName, "Lesser Detoxify Potion");
        if ((strlen(itemName) == matchedNameLen) && (id == kGreaterDetoxifyPotion))            strcat(itemName, "Greater Detoxify Potion");
        if ((strlen(itemName) == matchedNameLen) && (id == kFullDetoxifyPotion))            strcat(itemName, "Full Detoxify Potion");

        if ((strlen(itemName) == matchedNameLen) && (id == kStrengthPotion))            strcat(itemName, "Strength Potion");
        if ((strlen(itemName) == matchedNameLen) && (id == kAgilityPotion))            strcat(itemName, "Agility Potion");
        if ((strlen(itemName) == matchedNameLen) && (id == kElevateMindPotion))            strcat(itemName, "Elevate Mind Potion");
        if ((strlen(itemName) == matchedNameLen) && (id == kOpportunityPotion))            strcat(itemName, "Opportunity Potion");
        if ((strlen(itemName) == matchedNameLen) && (id == kNightVisionPotion))            strcat(itemName, "Night Vision Potion");
        if ((strlen(itemName) == matchedNameLen) && (id == kInvisibilityPotion))            strcat(itemName, "Invisibility Potion");
        if ((strlen(itemName) == matchedNameLen) && (id == kNourishPotion))            strcat(itemName, "Nourish Potion");

        if ((strlen(itemName) == matchedNameLen) && (id == kPoison))            strcat(itemName, "Bottle of Poison");

        if ((strlen(itemName) == matchedNameLen) && (id == kDiamond))            strcat(itemName, "Diamond");

        if ((strlen(itemName) == matchedNameLen) && (id == kGreenCrystal))            strcat(itemName, "Green Crystal");
        if ((strlen(itemName) == matchedNameLen) && (id == kRedCrystal))            strcat(itemName, "Red Crystal");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlueCrystal))            strcat(itemName, "Blue Crystal");
        if ((strlen(itemName) == matchedNameLen) && (id == kPurpleCrystal))            strcat(itemName, "Purple Crystal");
        if ((strlen(itemName) == matchedNameLen) && (id == kOrangeCrystal))            strcat(itemName, "Orange Crystal");
        if ((strlen(itemName) == matchedNameLen) && (id == kYellowCrystal))            strcat(itemName, "Yellow Crystal");
        if ((strlen(itemName) == matchedNameLen) && (id == kFireCrystal))            strcat(itemName, "Fire Crystal");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlackCrystal))            strcat(itemName, "Black Crystal");

        if ((strlen(itemName) == matchedNameLen) && (id == kPureGreenCrystal))            strcat(itemName, "Pure Green Crystal");
        if ((strlen(itemName) == matchedNameLen) && (id == kPureRedCrystal))            strcat(itemName, "Pure Red Crystal");
        if ((strlen(itemName) == matchedNameLen) && (id == kPureBlueCrystal))            strcat(itemName, "Pure Blue Crystal");
        if ((strlen(itemName) == matchedNameLen) && (id == kPurePurpleCrystal))            strcat(itemName, "Pure Purple Crystal");
        if ((strlen(itemName) == matchedNameLen) && (id == kPureOrangeCrystal))            strcat(itemName, "Pure Orange Crystal");
        if ((strlen(itemName) == matchedNameLen) && (id == kPureYellowCrystal))            strcat(itemName, "Pure Yellow Crystal");
        if ((strlen(itemName) == matchedNameLen) && (id == kPureFireCrystal))            strcat(itemName, "Pure Fire Crystal");
        if ((strlen(itemName) == matchedNameLen) && (id == kPureBlackCrystal))            strcat(itemName, "Pure Black Crystal");
        if ((strlen(itemName) == matchedNameLen) && (id == kPureIceCrystal))            strcat(itemName, "Pure Ice Crystal");

        if ((strlen(itemName) == matchedNameLen) && (id == kInfusedGreen))            strcat(itemName, "Infused Green Crystal");
        if ((strlen(itemName) == matchedNameLen) && (id == kInfusedRed))            strcat(itemName, "Infused Red Crystal");
        if ((strlen(itemName) == matchedNameLen) && (id == kInfusedBlue))            strcat(itemName, "Infused Blue Crystal");
        if ((strlen(itemName) == matchedNameLen) && (id == kInfusedYellow))            strcat(itemName, "Infused Yellow Crystal");
        if ((strlen(itemName) == matchedNameLen) && (id == kInfusedOrange))            strcat(itemName, "Infused Orange Crystal");
        if ((strlen(itemName) == matchedNameLen) && (id == kInfusedPurple))            strcat(itemName, "Infused Purple Crystal");
        if ((strlen(itemName) == matchedNameLen) && (id == kInfusedBlack))            strcat(itemName, "Infused Black Crystal");
        if ((strlen(itemName) == matchedNameLen) && (id == kInfusedPGreen))            strcat(itemName, "Infused Pure Green Crystal");
        if ((strlen(itemName) == matchedNameLen) && (id == kInfusedPRed))            strcat(itemName, "Infused Pure Red Crystal");
        if ((strlen(itemName) == matchedNameLen) && (id == kInfusedPBlue))            strcat(itemName, "Infused Pure Blue Crystal");
        if ((strlen(itemName) == matchedNameLen) && (id == kInfusedPYellow))            strcat(itemName, "Infused Pure Yellow Crystal");
        if ((strlen(itemName) == matchedNameLen) && (id == kInfusedPOrange))            strcat(itemName, "Infused Pure Orange Crystal");
        if ((strlen(itemName) == matchedNameLen) && (id == kInfusedPPurple))            strcat(itemName, "Infused Pure Purple Crystal");
        if ((strlen(itemName) == matchedNameLen) && (id == kInfusedPBlack))            strcat(itemName, "Infused Pure Black Crystal");
        if ((strlen(itemName) == matchedNameLen) && (id == kInfusedFire))            strcat(itemName, "Infused Fire Crystal");
        if ((strlen(itemName) == matchedNameLen) && (id == kInfusedIce))            strcat(itemName, "Infused Ice Crystal");
        if ((strlen(itemName) == matchedNameLen) && (id == kInfusedCS))            strcat(itemName, "Infused Crystal Skull");

        if ((strlen(itemName) == matchedNameLen) && (id == kBurningPlateBreast))            strcat(itemName, "Burning Plate Breast");
        if ((strlen(itemName) == matchedNameLen) && (id == kBurningPlateLegs))            strcat(itemName, "Burning Plate Legs");
        if ((strlen(itemName) == matchedNameLen) && (id == kBurningPlateHelmet))            strcat(itemName, "Burning Plate Helmet");
        if ((strlen(itemName) == matchedNameLen) && (id == kBurningPlateArms))            strcat(itemName, "Burning Plate Arms");
        if ((strlen(itemName) == matchedNameLen) && (id == kBurningPlateGauntlets))            strcat(itemName, "Burning Plate Gauntlets");

        if ((strlen(itemName) == matchedNameLen) && (id == kBurningMetalShield))            strcat(itemName, "Burning Metal Shield");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlackMetalShield))            strcat(itemName, "Black Metal Shield");

        if ((strlen(itemName) == matchedNameLen) && (id == kBrigandHead))            strcat(itemName, "Brigand Head");
        if ((strlen(itemName) == matchedNameLen) && (id == kSorcererHead))            strcat(itemName, "Sorcerer Head");
        if ((strlen(itemName) == matchedNameLen) && (id == kPirateHead))            strcat(itemName, "Pirate Head");

        if ((strlen(itemName) == matchedNameLen) && (id == kRuby))            strcat(itemName, "Ruby");
        if ((strlen(itemName) == matchedNameLen) && (id == kQueensRuby))            strcat(itemName, "Queen's Ruby");

        if ((strlen(itemName) == matchedNameLen) && (id == kCrystalRing))            strcat(itemName, "Crystal Ring");
        if ((strlen(itemName) == matchedNameLen) && (id == kPlatinumRing))            strcat(itemName, "Platinum Ring");
        if ((strlen(itemName) == matchedNameLen) && (id == kGoldRing))            strcat(itemName, "Gold Ring");
        if ((strlen(itemName) == matchedNameLen) && (id == kSilverRing))            strcat(itemName, "Silver Ring");

        if ((strlen(itemName) == matchedNameLen) && (id == kDragonStoneRing))            strcat(itemName, "Dragon Stone Ring");
        if ((strlen(itemName) == matchedNameLen) && (id == kElementalRing))            strcat(itemName, "Elemental Ring");
        if ((strlen(itemName) == matchedNameLen) && (id == kPoisonRing))            strcat(itemName, "Ring of Immunity");
        if ((strlen(itemName) == matchedNameLen) && (id == kNeptunesRing))            strcat(itemName, "Neptune's Ring");
        if ((strlen(itemName) == matchedNameLen) && (id == kHadesRing))            strcat(itemName, "Hades Ring");
        if ((strlen(itemName) == matchedNameLen) && (id == kManaRing))            strcat(itemName, "Mana Ring");
        if ((strlen(itemName) == matchedNameLen) && (id == kDruidRing))            strcat(itemName, "Druid Ring");
        if ((strlen(itemName) == matchedNameLen) && (id == kChaosRing))            strcat(itemName, "Chaos Ring");
        if ((strlen(itemName) == matchedNameLen) && (id == kRingOfLife))            strcat(itemName, "Ring of Life");

        if ((strlen(itemName) == matchedNameLen) && (id == kSilverNecklace))            strcat(itemName, "Silver Necklace");

        if ((strlen(itemName) == matchedNameLen) && (id == kShaft))            strcat(itemName, "Shaft");
        if ((strlen(itemName) == matchedNameLen) && (id == kFeather))            strcat(itemName, "Feather");
        if ((strlen(itemName) == matchedNameLen) && (id == kRollOfCloth))            strcat(itemName, "Roll of Cloth");
        if ((strlen(itemName) == matchedNameLen) && (id == kTurtleShell))            strcat(itemName, "Turtle Shell");
        if ((strlen(itemName) == matchedNameLen) && (id == kBundleOfWool))            strcat(itemName, "Bundle of Wool");

        if ((strlen(itemName) == matchedNameLen) && (id == kBrackenSeed))            strcat(itemName, "Bracken Seed");
        if ((strlen(itemName) == matchedNameLen) && (id == kGinseng))            strcat(itemName, "Ginseng");
        if ((strlen(itemName) == matchedNameLen) && (id == kLotusFlower))            strcat(itemName, "Lotus Flower");
        if ((strlen(itemName) == matchedNameLen) && (id == kMandrakeRoot))            strcat(itemName, "Mandrake Root");
        if ((strlen(itemName) == matchedNameLen) && (id == kAmber))            strcat(itemName, "Amber");
        if ((strlen(itemName) == matchedNameLen) && (id == kAmberFossil))            strcat(itemName, "Amber Fossil");
        if ((strlen(itemName) == matchedNameLen) && (id == kLionTooth))            strcat(itemName, "Lion Tooth");
        if ((strlen(itemName) == matchedNameLen) && (id == kLionBalm))            strcat(itemName, "Lion Balm");
        if ((strlen(itemName) == matchedNameLen) && (id == kGarlic))            strcat(itemName, "Garlic");
        if ((strlen(itemName) == matchedNameLen) && (id == kVolcanicAsh))            strcat(itemName, "Volcanic Ash");
        if ((strlen(itemName) == matchedNameLen) && (id == kPoisonGland))            strcat(itemName, "Poison Gland");
        if ((strlen(itemName) == matchedNameLen) && (id == kCoal))            strcat(itemName, "Piece of Coal");
        if ((strlen(itemName) == matchedNameLen) && (id == kElectricEel))            strcat(itemName, "Electric Eel");
        if ((strlen(itemName) == matchedNameLen) && (id == kDragonTooth))            strcat(itemName, "Dragon Tooth");
        if ((strlen(itemName) == matchedNameLen) && (id == kDragonScale))            strcat(itemName, "Dragon Scale");
        if ((strlen(itemName) == matchedNameLen) && (id == kGaperStalk))            strcat(itemName, "Gaper Stalk");
        if ((strlen(itemName) == matchedNameLen) && (id == kSackOfSpice))            strcat(itemName, "Sack of Spice");

        if ((strlen(itemName) == matchedNameLen) && (id == kLightningBoltSpell))            strcat(itemName, "Lightning Bolt");
        if ((strlen(itemName) == matchedNameLen) && (id == kPacifySpell))            strcat(itemName, "Pacify");
        if ((strlen(itemName) == matchedNameLen) && (id == kResurrectSpell))            strcat(itemName, "Resurrect");
        if ((strlen(itemName) == matchedNameLen) && (id == kSmiteSpell))            strcat(itemName, "Smite");

        if ((strlen(itemName) == matchedNameLen) && (id == kLesserHealSpell))            strcat(itemName, "Lesser Heal");
        if ((strlen(itemName) == matchedNameLen) && (id == kGreaterHealSpell))            strcat(itemName, "Greater Heal");
        if ((strlen(itemName) == matchedNameLen) && (id == kRemoveCurseSpell))            strcat(itemName, "Remove Curse");
        if ((strlen(itemName) == matchedNameLen) && (id == kFullHealSpell))            strcat(itemName, "Full Heal");

        if ((strlen(itemName) == matchedNameLen) && (id == kFireFieldSpell))            strcat(itemName, "Fire Field");

        if ((strlen(itemName) == matchedNameLen) && (id == kReflectiveArmorSpell))            strcat(itemName, "Reflective Armor");
        if ((strlen(itemName) == matchedNameLen) && (id == kClumsySpell))            strcat(itemName, "Clumsy");
        if ((strlen(itemName) == matchedNameLen) && (id == kCreateFoodSpell))            strcat(itemName, "Create Food");
        if ((strlen(itemName) == matchedNameLen) && (id == kTurnUndeadSpell))            strcat(itemName, "Turn Undead");
        if ((strlen(itemName) == matchedNameLen) && (id == kSimpleMindSpell))            strcat(itemName, "Simple Mind");
        if ((strlen(itemName) == matchedNameLen) && (id == kNightVisionSpell))            strcat(itemName, "Night Vision");
        if ((strlen(itemName) == matchedNameLen) && (id == kWeakenSpell))            strcat(itemName, "Weaken");
        if ((strlen(itemName) == matchedNameLen) && (id == kAgilitySpell))            strcat(itemName, "Agility");
        if ((strlen(itemName) == matchedNameLen) && (id == kElevateMindSpell))            strcat(itemName, "Elevate Mind");
        if ((strlen(itemName) == matchedNameLen) && (id == kFireballSpell))            strcat(itemName, "Fireball");
        if ((strlen(itemName) == matchedNameLen) && (id == kFireblastSpell))            strcat(itemName, "FX Test 1");
        if ((strlen(itemName) == matchedNameLen) && (id == kMagicMissileSpell))            strcat(itemName, "Magic Arrow");
        if ((strlen(itemName) == matchedNameLen) && (id == kFireblast3Spell))            strcat(itemName, "FX Test 3");
        if ((strlen(itemName) == matchedNameLen) && (id == kFireblast4Spell))            strcat(itemName, "Blaze");
        if ((strlen(itemName) == matchedNameLen) && (id == kFireblast5Spell))            strcat(itemName, "FX Test 5");
        // Dave
        if ((strlen(itemName) == matchedNameLen) && (id == kChaosFieldSpell))            strcat(itemName, "Chaos Field");
        if ((strlen(itemName) == matchedNameLen) && (id == kChaosSpell))            strcat(itemName, "Chaos");
        if ((strlen(itemName) == matchedNameLen) && (id == kLesserDetoxifySpell))            strcat(itemName, "Lesser Detoxify");
        if ((strlen(itemName) == matchedNameLen) && (id == kGreaterDetoxifySpell))            strcat(itemName, "Greater Detoxify");
        if ((strlen(itemName) == matchedNameLen) && (id == kFullDetoxifySpell))            strcat(itemName, "Full Detoxify");
        if ((strlen(itemName) == matchedNameLen) && (id == kMagicTrapSpell))            strcat(itemName, "Magic Trap");
        if ((strlen(itemName) == matchedNameLen) && (id == kMagicDisarmSpell))            strcat(itemName, "Magic Disarm");
        if ((strlen(itemName) == matchedNameLen) && (id == kStrengthSpell))            strcat(itemName, "Strength");
        if ((strlen(itemName) == matchedNameLen) && (id == kSummonPetSpell))            strcat(itemName, "Summon Pet");
        if ((strlen(itemName) == matchedNameLen) && (id == kHealPetSpell))            strcat(itemName, "Heal Pet");
        if ((strlen(itemName) == matchedNameLen) && (id == kPoisonSpell))            strcat(itemName, "Poison");
        if ((strlen(itemName) == matchedNameLen) && (id == kTeleportSpell))            strcat(itemName, "Teleport");
        if ((strlen(itemName) == matchedNameLen) && (id == kDrainManaSpell))            strcat(itemName, "Drain Mana");
        if ((strlen(itemName) == matchedNameLen) && (id == kMagicReflectionSpell))            strcat(itemName, "Magic Reflection");
        if ((strlen(itemName) == matchedNameLen) && (id == kDisorientationSpell))            strcat(itemName, "Disorient");
        if ((strlen(itemName) == matchedNameLen) && (id == kParalyzeSpell))            strcat(itemName, "Paralyze");
        if ((strlen(itemName) == matchedNameLen) && (id == kSummonCreatureSpell))            strcat(itemName, "Summon Creature");
        // Dave
        if ((strlen(itemName) == matchedNameLen) && (id == kGreaterSummonCreatureSpell))            strcat(itemName, "Greater Summon Creature");
        if ((strlen(itemName) == matchedNameLen) && (id == kExplosionSpell))            strcat(itemName, "Explosion");
        if ((strlen(itemName) == matchedNameLen) && (id == kInvisibilitySpell))            strcat(itemName, "Invisibility");
        if ((strlen(itemName) == matchedNameLen) && (id == kRevealSpell))            strcat(itemName, "Reveal");
        if ((strlen(itemName) == matchedNameLen) && (id == kParalyzeFieldSpell))            strcat(itemName, "Paralyze Field");
        if ((strlen(itemName) == matchedNameLen) && (id == kPoisonFieldSpell))            strcat(itemName, "Poison Field");
        if ((strlen(itemName) == matchedNameLen) && (id == kMassHealSpell))            strcat(itemName, "Mass Heal");
        if ((strlen(itemName) == matchedNameLen) && (id == kShapeshiftLesserSpell))            strcat(itemName, "Lesser Shapeshift");
        if ((strlen(itemName) == matchedNameLen) && (id == kShapeshiftSpell))            strcat(itemName, "Shapeshift");
        if ((strlen(itemName) == matchedNameLen) && (id == kShapeshiftGreaterSpell))            strcat(itemName, "Greater Shapeshift");
        if ((strlen(itemName) == matchedNameLen) && (id == kShapeshiftAllSpell))            strcat(itemName, "Shapeshift: All");
        if ((strlen(itemName) == matchedNameLen) && (id == kShapeshiftDragonSpell))            strcat(itemName, "Shapeshift: Dragon");
        if ((strlen(itemName) == matchedNameLen) && (id == kDisorientFieldSpell))            strcat(itemName, "Disorient Field");
        if ((strlen(itemName) == matchedNameLen) && (id == kProvocationSpell))            strcat(itemName, "Provocation");
        if ((strlen(itemName) == matchedNameLen) && (id == kCalmSpell))            strcat(itemName, "Calm");
        if ((strlen(itemName) == matchedNameLen) && (id == kOpportunitySpell))            strcat(itemName, "Opportunity");
        if ((strlen(itemName) == matchedNameLen) && (id == kSummonSpiritAnimal))            strcat(itemName, "Summon Spirit Animal");

        // else if (id==kManaStealSpell)                strcat(itemName,"Mana Steal");

        if ((strlen(itemName) == matchedNameLen) && (id == kAttackBackstab))            strcat(itemName, "Backstab");
        if ((strlen(itemName) == matchedNameLen) && (id == kAttackBoomingBlow))            strcat(itemName, "Booming Blow");
        if ((strlen(itemName) == matchedNameLen) && (id == kAttackDecimate))            strcat(itemName, "Decimate");
        if ((strlen(itemName) == matchedNameLen) && (id == kAttackInstantStrike))            strcat(itemName, "Instant Strike");
        if ((strlen(itemName) == matchedNameLen) && (id == kAttackVial))            strcat(itemName, "Explosive Dust");
        if ((strlen(itemName) == matchedNameLen) && (id == kAttackDoubleStrike))            strcat(itemName, "Double Strike");
        if ((strlen(itemName) == matchedNameLen) && (id == kAttackDoubleShot))            strcat(itemName, "Double Shot");
        if ((strlen(itemName) == matchedNameLen) && (id == kAttackPoleStrike))            strcat(itemName, "Discombobulating Blow");
        if ((strlen(itemName) == matchedNameLen) && (id == kAttackSting))            strcat(itemName, "Sting");
        if ((strlen(itemName) == matchedNameLen) && (id == kAttackGrapplingShot))            strcat(itemName, "Grappling Shot");
        if ((strlen(itemName) == matchedNameLen) && (id == kAttackEscapeMove))            strcat(itemName, "Escape Move");
        if ((strlen(itemName) == matchedNameLen) && (id == kAttackLesserDefense))            strcat(itemName, "Lesser Defensive Stance");
        if ((strlen(itemName) == matchedNameLen) && (id == kAttackGreaterDefense))            strcat(itemName, "Greater Defensive Stance");
        if ((strlen(itemName) == matchedNameLen) && (id == kAttackRage))            strcat(itemName, "Rage");
        if ((strlen(itemName) == matchedNameLen) && (id == kAttackKnockback))            strcat(itemName, "Knockback");
        if ((strlen(itemName) == matchedNameLen) && (id == kAttackAimedShot))            strcat(itemName, "Aimed Shot");
        if ((strlen(itemName) == matchedNameLen) && (id == kAttackTaunt))            strcat(itemName, "Challenging Strike");
        if ((strlen(itemName) == matchedNameLen) && (id == kAttackRangerSwiftness))            strcat(itemName, "Ranger's Swiftness");
        if ((strlen(itemName) == matchedNameLen) && (id == kAttackQuickDraw))            strcat(itemName, "Battle Ready");

        if ((strlen(itemName) == matchedNameLen) && (id == kLightBlueDye))            strcat(itemName, "Bottle of Light Blue Dye");
        if ((strlen(itemName) == matchedNameLen) && (id == kRedDye))            strcat(itemName, "Bottle of Red Dye");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlueDye))            strcat(itemName, "Bottle of Blue Dye");
        if ((strlen(itemName) == matchedNameLen) && (id == kBrownDye))            strcat(itemName, "Bottle of Brown Dye");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlackDye))            strcat(itemName, "Bottle of Black Dye");
        if ((strlen(itemName) == matchedNameLen) && (id == kGreenDye))            strcat(itemName, "Bottle of Green Dye");
        if ((strlen(itemName) == matchedNameLen) && (id == kPurpleDye))            strcat(itemName, "Bottle of Purple Dye");
        if ((strlen(itemName) == matchedNameLen) && (id == kYellowDye))            strcat(itemName, "Bottle of Yellow Dye");
        // Dave
        if ((strlen(itemName) == matchedNameLen) && (id == kGrayDye))            strcat(itemName, "Bottle of Gray Dye");
        if ((strlen(itemName) == matchedNameLen) && (id == kOrangeDye))            strcat(itemName, "Bottle of Orange Dye");
        if ((strlen(itemName) == matchedNameLen) && (id == kLeatherHide))            strcat(itemName, "Leather Hide");
        if ((strlen(itemName) == matchedNameLen) && (id == kFurSkin))            strcat(itemName, "Fur");

        if ((strlen(itemName) == matchedNameLen) && (id == kLesserHealRing))            strcat(itemName, "Ring of Lesser Heal");
        if ((strlen(itemName) == matchedNameLen) && (id == kGreaterHealRing))            strcat(itemName, "Ring of Greater Heal");
        if ((strlen(itemName) == matchedNameLen) && (id == kLightningBoltRing))            strcat(itemName, "Ring of Lightning Bolt");
        if ((strlen(itemName) == matchedNameLen) && (id == kRemoveCurseRing))            strcat(itemName, "Ring of Remove Curse");
        if ((strlen(itemName) == matchedNameLen) && (id == k5ARRing))            strcat(itemName, "Lesser Protection Ring");
        if ((strlen(itemName) == matchedNameLen) && (id == k10ARRing))            strcat(itemName, "Medium Protection Ring");
        if ((strlen(itemName) == matchedNameLen) && (id == k15ARRing))            strcat(itemName, "Greater Protection Ring");
        if ((strlen(itemName) == matchedNameLen) && (id == kCurio1))            strcat(itemName, "Mirith's Moon Curio Third");
        if ((strlen(itemName) == matchedNameLen) && (id == kCurio2))            strcat(itemName, "Andris's Moon Curio Third");
        if ((strlen(itemName) == matchedNameLen) && (id == kCurio3))            strcat(itemName, "Marali's Moon Curio Third");
        if ((strlen(itemName) == matchedNameLen) && (id == kCurioBig))            strcat(itemName, "Moon Curio");
        if ((strlen(itemName) == matchedNameLen) && (id == kCurioSmall))            strcat(itemName, "Moon Curio Fragment");
        if ((strlen(itemName) == matchedNameLen) && (id == kSmallBag))            strcat(itemName, "Small Bag");
        if ((strlen(itemName) == matchedNameLen) && (id == kLockbox))            strcat(itemName, "Lockbox");
        if ((strlen(itemName) == matchedNameLen) && (id == kPapers))            strcat(itemName, "Papers");
        if ((strlen(itemName) == matchedNameLen) && (id == kMagicStone))            strcat(itemName, "Magic Stone");
        if ((strlen(itemName) == matchedNameLen) && (id == kSmallKey))            strcat(itemName, "Small Key");
        if ((strlen(itemName) == matchedNameLen) && (id == kMessage))            strcat(itemName, "Message");
        if ((strlen(itemName) == matchedNameLen) && (id == kCrate))            strcat(itemName, "Crate");
        if ((strlen(itemName) == matchedNameLen) && (id == kVialOfBlood))            strcat(itemName, "Vial of Blood");
        if ((strlen(itemName) == matchedNameLen) && (id == kDocuments))            strcat(itemName, "Documents");
        if ((strlen(itemName) == matchedNameLen) && (id == kLetter))            strcat(itemName, "Letter");
        if ((strlen(itemName) == matchedNameLen) && (id == kRustyKey))            strcat(itemName, "Rusty Key");
        if ((strlen(itemName) == matchedNameLen) && (id == kIronKey))            strcat(itemName, "Iron Key");
        if ((strlen(itemName) == matchedNameLen) && (id == kBronzeKey))            strcat(itemName, "Bronze Key");
        if ((strlen(itemName) == matchedNameLen) && (id == kGoldenBolt))            strcat(itemName, "Golden Bolt");
        if ((strlen(itemName) == matchedNameLen) && (id == kSilverBolt))            strcat(itemName, "Silver Bolt");
        if ((strlen(itemName) == matchedNameLen) && (id == kDragonEggGreen))            strcat(itemName, "Green Dragon Egg");
        if ((strlen(itemName) == matchedNameLen) && (id == kDragonEggGold))            strcat(itemName, "Golden Dragon Egg");
        if ((strlen(itemName) == matchedNameLen) && (id == kDragonEggBlack))            strcat(itemName, "Black Dragon Egg");
        if ((strlen(itemName) == matchedNameLen) && (id == kDragonEggRed))            strcat(itemName, "Red Dragon Egg");
        if ((strlen(itemName) == matchedNameLen) && (id == kDragonEggBlue))            strcat(itemName, "Ice Dragon Egg");
        if ((strlen(itemName) == matchedNameLen) && (id == kDragonEggPurple))            strcat(itemName, "Abyss Dragon Egg");
        if ((strlen(itemName) == matchedNameLen) && (id == kKeyBow))            strcat(itemName, "Key Bow");
        if ((strlen(itemName) == matchedNameLen) && (id == kKeyCollar))            strcat(itemName, "Key Collar");
        if ((strlen(itemName) == matchedNameLen) && (id == kKeyShank))            strcat(itemName, "Key Shank");
        if ((strlen(itemName) == matchedNameLen) && (id == kKeyShoulder))            strcat(itemName, "Key Shoulder");
        if ((strlen(itemName) == matchedNameLen) && (id == kKeyStem))            strcat(itemName, "Key Stem");
        if ((strlen(itemName) == matchedNameLen) && (id == kKeyBit))            strcat(itemName, "Key Bit");
        if ((strlen(itemName) == matchedNameLen) && (id == kSnakeSkin))            strcat(itemName, "Snake Skin");
        if ((strlen(itemName) == matchedNameLen) && (id == kSunstoneRing))            strcat(itemName, "Sunstone Ring");
        if ((strlen(itemName) == matchedNameLen) && (id == kFlaskOfPerfume))            strcat(itemName, "Flask of Perfume");
        if ((strlen(itemName) == matchedNameLen) && (id == kLittleStatue))            strcat(itemName, "Little Statue");
        if ((strlen(itemName) == matchedNameLen) && (id == kLockOfHair))            strcat(itemName, "Lock Of Hair");
        if ((strlen(itemName) == matchedNameLen) && (id == kJar))            strcat(itemName, "Jar");
        if ((strlen(itemName) == matchedNameLen) && (id == kParchment))            strcat(itemName, "Parchment");
        if ((strlen(itemName) == matchedNameLen) && (id == kBoneKnife))            strcat(itemName, "Bone Knife");
        if ((strlen(itemName) == matchedNameLen) && (id == kPearlNecklace))            strcat(itemName, "Pearl Necklace");
        if ((strlen(itemName) == matchedNameLen) && (id == kStatueOfElara))            strcat(itemName, "Statue of Elara");
        if ((strlen(itemName) == matchedNameLen) && (id == kMysticSigil))            strcat(itemName, "Mystic Sigil");
        if ((strlen(itemName) == matchedNameLen) && (id == kArcaneGrimoire))            strcat(itemName, "Arcane Grimoire");
        if ((strlen(itemName) == matchedNameLen) && (id == kSilverChalice))            strcat(itemName, "Silver Chalice");
        if ((strlen(itemName) == matchedNameLen) && (id == kInfernalTome))            strcat(itemName, "Infernal Tome");
        if ((strlen(itemName) == matchedNameLen) && (id == kEmeraldPrism))            strcat(itemName, "Emerald Prism");
        if ((strlen(itemName) == matchedNameLen) && (id == kSapphirePrism))            strcat(itemName, "Sapphire Prism");
        if ((strlen(itemName) == matchedNameLen) && (id == kAmethystPrism))            strcat(itemName, "Amethyst Prism");
        if ((strlen(itemName) == matchedNameLen) && (id == kRubyPrism))            strcat(itemName, "Ruby Prism");
        if ((strlen(itemName) == matchedNameLen) && (id == kTopazPrism))            strcat(itemName, "Topaz Prism");
        if ((strlen(itemName) == matchedNameLen) && (id == kDiamondPrism))            strcat(itemName, "Diamond Prism");
        if ((strlen(itemName) == matchedNameLen) && (id == kGoldCandelabrum))            strcat(itemName, "Gold Candelabrum");
        if ((strlen(itemName) == matchedNameLen) && (id == kBookofMoons))            strcat(itemName, "Book of Moons");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlinkHoundFur))            strcat(itemName, "Blink Hound Fur");
        if ((strlen(itemName) == matchedNameLen) && (id == kZionidicCrystal))            strcat(itemName, "Zionidic Crystal");
        if ((strlen(itemName) == matchedNameLen) && (id == kVermaStone))            strcat(itemName, "Verma Stone");
        if ((strlen(itemName) == matchedNameLen) && (id == kSpiralCharm))            strcat(itemName, "Spiral Charm");
        if ((strlen(itemName) == matchedNameLen) && (id == kGoldThread))            strcat(itemName, "Gold Thread");
        if ((strlen(itemName) == matchedNameLen) && (id == kVialOfCentaurBlood))            strcat(itemName, "Vial of Centaur Blood");
        if ((strlen(itemName) == matchedNameLen) && (id == kRoyalSceptre))            strcat(itemName, "Royal Sceptre");
        if ((strlen(itemName) == matchedNameLen) && (id == kMirithToken))            strcat(itemName, "Mirith Token");
        if ((strlen(itemName) == matchedNameLen) && (id == kMaraliToken))            strcat(itemName, "Marali Token");
        if ((strlen(itemName) == matchedNameLen) && (id == kAndrisToken))            strcat(itemName, "Andris Token");
        if ((strlen(itemName) == matchedNameLen) && (id == kMayorSeal))            strcat(itemName, "Mayor's Seal");
        if ((strlen(itemName) == matchedNameLen) && (id == kSenateSeal))            strcat(itemName, "Senate's Seal");
        if ((strlen(itemName) == matchedNameLen) && (id == kCommanderSeal))            strcat(itemName, "Commander's Seal");
        if ((strlen(itemName) == matchedNameLen) && (id == kStoreToken))            strcat(itemName, "Store Token");
        if ((strlen(itemName) == matchedNameLen) && (id == kIvoryTusk))            strcat(itemName, "Ivory Tusk");
        if ((strlen(itemName) == matchedNameLen) && (id == kShevPortrait))            strcat(itemName, "Portrait of Shevarash");
        if ((strlen(itemName) == matchedNameLen) && (id == kSickHorse))            strcat(itemName, "Charm of Speed");
        if ((strlen(itemName) == matchedNameLen) && (id == kHorse))            strcat(itemName, "Talisman of Speed");
        if ((strlen(itemName) == matchedNameLen) && (id == kFastHorse))            strcat(itemName, "Fast Horse");
        if ((strlen(itemName) == matchedNameLen) && (id == kVeryFastHorse))            strcat(itemName, "Very Fast Horse");
        if ((strlen(itemName) == matchedNameLen) && (id == kMagicMount1))            strcat(itemName, "Magic Mount 1");
        if ((strlen(itemName) == matchedNameLen) && (id == kMagicMount2))            strcat(itemName, "Magic Mount 2");
        if ((strlen(itemName) == matchedNameLen) && (id == kMagicMount3))            strcat(itemName, "Magic Mount 3");
        if ((strlen(itemName) == matchedNameLen) && (id == kMagicMount4))            strcat(itemName, "Magic Mount 4");
        if ((strlen(itemName) == matchedNameLen) && (id == kGMHorse))            strcat(itemName, "GM Horse");
        if ((strlen(itemName) == matchedNameLen) && (id == kGaperEye))            strcat(itemName, "Gaper Eye");
        if ((strlen(itemName) == matchedNameLen) && (id == kElementalDust))            strcat(itemName, "Elemental Dust");
        if ((strlen(itemName) == matchedNameLen) && (id == kAcidicGland))            strcat(itemName, "Acidic Gland");
        if ((strlen(itemName) == matchedNameLen) && (id == kBrackenRoots))            strcat(itemName, "Bracken Root");
        if ((strlen(itemName) == matchedNameLen) && (id == kBoneMageStaff))            strcat(itemName, "Bone Mage Stave");
        if ((strlen(itemName) == matchedNameLen) && (id == kHarpieBeak))            strcat(itemName, "Harpie Beak");
        if ((strlen(itemName) == matchedNameLen) && (id == kLizardScale))            strcat(itemName, "Lizard Scale");
        if ((strlen(itemName) == matchedNameLen) && (id == kBatWing))            strcat(itemName, "Bat Wing");
        if ((strlen(itemName) == matchedNameLen) && (id == kSpiderLeg))            strcat(itemName, "Spider Leg");
        if ((strlen(itemName) == matchedNameLen) && (id == kSnailSlime))            strcat(itemName, "Slime");
        if ((strlen(itemName) == matchedNameLen) && (id == kZombieBrain))            strcat(itemName, "Zombie Brain");
        if ((strlen(itemName) == matchedNameLen) && (id == kRustGland))            strcat(itemName, "Rust Gland");
        if ((strlen(itemName) == matchedNameLen) && (id == kGiantHeart))            strcat(itemName, "Giant Heart");
        if ((strlen(itemName) == matchedNameLen) && (id == kSnakeEgg))            strcat(itemName, "Snake Egg");
        if ((strlen(itemName) == matchedNameLen) && (id == kAntMandibles))            strcat(itemName, "Ant Mandible");
        if ((strlen(itemName) == matchedNameLen) && (id == kCubeGoo))            strcat(itemName, "Goo");
        if ((strlen(itemName) == matchedNameLen) && (id == kTuskerTail))            strcat(itemName, "Tusker Tail");
        if ((strlen(itemName) == matchedNameLen) && (id == kAncientRune))            strcat(itemName, "Ancient Rune");
        if ((strlen(itemName) == matchedNameLen) && (id == kNeviaFlower))            strcat(itemName, "Nevia Flower");
        if ((strlen(itemName) == matchedNameLen) && (id == kSmallMoonFragment))            strcat(itemName, "Small Moon Fragment");
        if ((strlen(itemName) == matchedNameLen) && (id == kMerefolkHair))            strcat(itemName, "Merfolk Hair");
        if ((strlen(itemName) == matchedNameLen) && (id == kRustyNecklace))            strcat(itemName, "Tarnished Necklace");
        if ((strlen(itemName) == matchedNameLen) && (id == kPureCrystalRing))            strcat(itemName, "Pure Crystal Ring");
        if ((strlen(itemName) == matchedNameLen) && (id == kEnchantedCloth))            strcat(itemName, "Enchanted Cloth");
        if ((strlen(itemName) == matchedNameLen) && (id == kDiamondDust))            strcat(itemName, "Diamond Dust");
        if ((strlen(itemName) == matchedNameLen) && (id == kDiscretionRing))            strcat(itemName, "Discretion Ring");
        if ((strlen(itemName) == matchedNameLen) && (id == kCharmOfUndeath))            strcat(itemName, "Charm of Undead Cleansing");
        if ((strlen(itemName) == matchedNameLen) && (id == kVialOfAcid))            strcat(itemName, "Explosive Dust");
        if ((strlen(itemName) == matchedNameLen) && (id == kBrokenRingOfStrength))            strcat(itemName, "Broken Strength Ring");
        if ((strlen(itemName) == matchedNameLen) && (id == kBrokenRingOfBruteStrength))            strcat(itemName, "Broken Brute Strength Ring");
        if ((strlen(itemName) == matchedNameLen) && (id == kRingOfStrength))            strcat(itemName, "Ring of Strength");
        if ((strlen(itemName) == matchedNameLen) && (id == kLesserMeditationRing))            strcat(itemName, "Lesser Meditation Ring");
        if ((strlen(itemName) == matchedNameLen) && (id == kMediumMeditationRing))            strcat(itemName, "Medium Meditation Ring");
        if ((strlen(itemName) == matchedNameLen) && (id == kGreaterMeditationRing))            strcat(itemName, "Greater Meditation Ring");
        if ((strlen(itemName) == matchedNameLen) && (id == kRingOfStealth))            strcat(itemName, "Ring of Stealth");
        if ((strlen(itemName) == matchedNameLen) && (id == kCharmOfSwiftness))            strcat(itemName, "Charm of Swiftness");
        if ((strlen(itemName) == matchedNameLen) && (id == kCharmOfLoyalty))            strcat(itemName, "Charm of Loyalty");
        if ((strlen(itemName) == matchedNameLen) && (id == kCharmOfPurity))            strcat(itemName, "Charm of Purity");
        if ((strlen(itemName) == matchedNameLen) && (id == kRingOfBruteStrength))            strcat(itemName, "Ring of Brute Strength");
        if ((strlen(itemName) == matchedNameLen) && (id == kBrokenLesserManaRing))            strcat(itemName, "Broken Lesser Mana Ring");
        if ((strlen(itemName) == matchedNameLen) && (id == kRingOfShadows))            strcat(itemName, "Ring of Shadow");
        if ((strlen(itemName) == matchedNameLen) && (id == kEssenceOfPower))            strcat(itemName, "Essence of Power");
        if ((strlen(itemName) == matchedNameLen) && (id == kEssenceOfDurability))            strcat(itemName, "Essence of Durability");
        if ((strlen(itemName) == matchedNameLen) && (id == kEssenceOfSpeed))            strcat(itemName, "Essence of Speed");
        if ((strlen(itemName) == matchedNameLen) && (id == kBloodAmulet))            strcat(itemName, "Blood Amulet");
        if ((strlen(itemName) == matchedNameLen) && (id == kBloodStainedMoonstone))            strcat(itemName, "Blood Stained Moonstone");
        if ((strlen(itemName) == matchedNameLen) && (id == kBloodTome))            strcat(itemName, "Blood Tome");
        if ((strlen(itemName) == matchedNameLen) && (id == kCrystalNecklace))            strcat(itemName, "Crystal Necklace");
        if ((strlen(itemName) == matchedNameLen) && (id == kMoonstoneRing))            strcat(itemName, "Moonstone Ring");
        if ((strlen(itemName) == matchedNameLen) && (id == kJournal))            strcat(itemName, "Journal");
        if ((strlen(itemName) == matchedNameLen) && (id == kTornNote))            strcat(itemName, "Torn Note");
        if ((strlen(itemName) == matchedNameLen) && (id == kCrystalChalice))            strcat(itemName, "Crystal Chalice");
        if ((strlen(itemName) == matchedNameLen) && (id == kBloodyJournal))            strcat(itemName, "Bloody Journal");
        if ((strlen(itemName) == matchedNameLen) && (id == kBloodyNote))            strcat(itemName, "Bloody Note");
        if ((strlen(itemName) == matchedNameLen) && (id == kSkeletonKey))            strcat(itemName, "Skeleton Key");
        if ((strlen(itemName) == matchedNameLen) && (id == kNorthStone))            strcat(itemName, "North Stone");
        if ((strlen(itemName) == matchedNameLen) && (id == kSouthStone))            strcat(itemName, "South Stone");
        if ((strlen(itemName) == matchedNameLen) && (id == kEastStone))            strcat(itemName, "East Stone");
        if ((strlen(itemName) == matchedNameLen) && (id == kWestStone))            strcat(itemName, "West Stone");
        if ((strlen(itemName) == matchedNameLen) && (id == kThread))            strcat(itemName, "Thread");
        if ((strlen(itemName) == matchedNameLen) && (id == kBead))            strcat(itemName, "Bead");
        if ((strlen(itemName) == matchedNameLen) && (id == kBrokenNecklace))            strcat(itemName, "Broken Necklace");
        if ((strlen(itemName) == matchedNameLen) && (id == kRuinedBook))            strcat(itemName, "Ruined Book");
        if ((strlen(itemName) == matchedNameLen) && (id == kBloodStainedCloth))            strcat(itemName, "Blood-Stained Cloth");
        if ((strlen(itemName) == matchedNameLen) && (id == kMuddyBoots))            strcat(itemName, "Muddy Boots");
        if ((strlen(itemName) == matchedNameLen) && (id == kOrnateStaff))            strcat(itemName, "Ornate Staff");
        if ((strlen(itemName) == matchedNameLen) && (id == kMoldyBook))            strcat(itemName, "Moldy Book");
        if ((strlen(itemName) == matchedNameLen) && (id == kLogbook))            strcat(itemName, "Logbook");
        if ((strlen(itemName) == matchedNameLen) && (id == kRegister))            strcat(itemName, "Register");
        if ((strlen(itemName) == matchedNameLen) && (id == kShreddedTome))            strcat(itemName, "Shredded Tome");
        if ((strlen(itemName) == matchedNameLen) && (id == kTornPage))            strcat(itemName, "Torn Page");
        if ((strlen(itemName) == matchedNameLen) && (id == kGlowingBottle))            strcat(itemName, "Glowing Bottle");
        if ((strlen(itemName) == matchedNameLen) && (id == kCrystalDragonStatue))            strcat(itemName, "Crystal Dragon Statue");
        if ((strlen(itemName) == matchedNameLen) && (id == kSilverFigurine))            strcat(itemName, "Silver Figurine");
        if ((strlen(itemName) == matchedNameLen) && (id == kStarDiamond))            strcat(itemName, "Star Diamond");
        if ((strlen(itemName) == matchedNameLen) && (id == kShadowedOrb))            strcat(itemName, "Shadowed Orb");
        if ((strlen(itemName) == matchedNameLen) && (id == kSilverTippedQuill))            strcat(itemName, "Silver Tipped Quill");
        if ((strlen(itemName) == matchedNameLen) && (id == kCrystalGoddessCharm))            strcat(itemName, "Crystal Goddess Charm");
        if ((strlen(itemName) == matchedNameLen) && (id == kJeweledHairPin))            strcat(itemName, "Jeweled Hair Pin");
        if ((strlen(itemName) == matchedNameLen) && (id == kMercenaryToken))            strcat(itemName, "Mercenary Token");
        if ((strlen(itemName) == matchedNameLen) && (id == kCrystalToken))            strcat(itemName, "Crystal Token");
        if ((strlen(itemName) == matchedNameLen) && (id == kDecorativeVase))            strcat(itemName, "Decorative Vase");
        if ((strlen(itemName) == matchedNameLen) && (id == kWinningTicket))            strcat(itemName, "Winning Ticket");
        if ((strlen(itemName) == matchedNameLen) && (id == kBettingSlip))            strcat(itemName, "Betting Slip");
        if ((strlen(itemName) == matchedNameLen) && (id == kLeaderPin))            strcat(itemName, "Leader Pin");
        if ((strlen(itemName) == matchedNameLen) && (id == kOldSword))            strcat(itemName, "Old Sword");
        if ((strlen(itemName) == matchedNameLen) && (id == kRedWine))            strcat(itemName, "Red Wine");
        if ((strlen(itemName) == matchedNameLen) && (id == kWhiteWine))            strcat(itemName, "White Wine");
        if ((strlen(itemName) == matchedNameLen) && (id == kCopperMug))            strcat(itemName, "Copper Mug");
        if ((strlen(itemName) == matchedNameLen) && (id == kCopperLantern))            strcat(itemName, "Copper Lantern");
        if ((strlen(itemName) == matchedNameLen) && (id == kMirithPaleAle))            strcat(itemName, "Mirith Pale Ale");
        if ((strlen(itemName) == matchedNameLen) && (id == kMaraliWhiskey))            strcat(itemName, "Marali Whiskey");
        if ((strlen(itemName) == matchedNameLen) && (id == kAndrisChampagne))            strcat(itemName, "Andris Champagne");
        if ((strlen(itemName) == matchedNameLen) && (id == kBuckeyeBeer))            strcat(itemName, "Buckeye Beer");
        if ((strlen(itemName) == matchedNameLen) && (id == kLerilinCremeale))            strcat(itemName, "Lerilin Creme Ale");
        if ((strlen(itemName) == matchedNameLen) && (id == kRedNatesRotgutRum))            strcat(itemName, "Red Nate's Rotgut Rum");
        if ((strlen(itemName) == matchedNameLen) && (id == kGoldenScale))            strcat(itemName, "Golden Scale");
        if ((strlen(itemName) == matchedNameLen) && (id == kWoodenTrinket))            strcat(itemName, "Wooden Trinket");
        if ((strlen(itemName) == matchedNameLen) && (id == kPetrifiedGaperEye))            strcat(itemName, "Petrified Gaper Eye");
        if ((strlen(itemName) == matchedNameLen) && (id == kSilkPouch))            strcat(itemName, "Silk Pouch");
        if ((strlen(itemName) == matchedNameLen) && (id == kOrnateWalkingStick))            strcat(itemName, "Ornate Walking Stick");
        if ((strlen(itemName) == matchedNameLen) && (id == kGoddessCharm))            strcat(itemName, "Goddess Charm");
        if ((strlen(itemName) == matchedNameLen) && (id == kCrystalSpiderWeb))            strcat(itemName, "Crystal Spider Web");
        if ((strlen(itemName) == matchedNameLen) && (id == kWoodenFlute))            strcat(itemName, "Wooden Flute");
        if ((strlen(itemName) == matchedNameLen) && (id == kLute))            strcat(itemName, "Lute");
        if ((strlen(itemName) == matchedNameLen) && (id == kSilverFlute))            strcat(itemName, "Silver Flute");
        if ((strlen(itemName) == matchedNameLen) && (id == kGoldLadle))            strcat(itemName, "Gold Ladle");
        if ((strlen(itemName) == matchedNameLen) && (id == kPipe))            strcat(itemName, "Pipe");
        if ((strlen(itemName) == matchedNameLen) && (id == kDarkRuby))            strcat(itemName, "Dark Ruby");
        if ((strlen(itemName) == matchedNameLen) && (id == kMortarandPestle))            strcat(itemName, "Pestle and Mortar");
        if ((strlen(itemName) == matchedNameLen) && (id == kBookofFairyTales))            strcat(itemName, "Book of Fairy Tales");
        if ((strlen(itemName) == matchedNameLen) && (id == kJeweledDagger))            strcat(itemName, "Jeweled Dagger");
        if ((strlen(itemName) == matchedNameLen) && (id == kGarlicBread))            strcat(itemName, "Garlic Bread");
        if ((strlen(itemName) == matchedNameLen) && (id == kSheepsMilk))            strcat(itemName, "Sheep Milk");
        if ((strlen(itemName) == matchedNameLen) && (id == kSteakFlambe))            strcat(itemName, "Steak Flambe");
        if ((strlen(itemName) == matchedNameLen) && (id == kSushi))            strcat(itemName, "Chirashizushi");
        if ((strlen(itemName) == matchedNameLen) && (id == kRedOmelette))            strcat(itemName, "Harpie Egg Omelette");
        if ((strlen(itemName) == matchedNameLen) && (id == kPurpleOmelette))            strcat(itemName, "Sea Serpent Omelette");
        if ((strlen(itemName) == matchedNameLen) && (id == kWaterBottle))            strcat(itemName, "Jug of Water");
        if ((strlen(itemName) == matchedNameLen) && (id == kRumCake))            strcat(itemName, "Rum Cake");
        if ((strlen(itemName) == matchedNameLen) && (id == kCharStatue))            strcat(itemName, "Statue of Charnath");
        if ((strlen(itemName) == matchedNameLen) && (id == kBluePlateHelmet))            strcat(itemName, "Blue Closed Plate Helmet");
        if ((strlen(itemName) == matchedNameLen) && (id == kBluePlateBreast))            strcat(itemName, "Blue Plate Breast");
        if ((strlen(itemName) == matchedNameLen) && (id == kBluePlateArms))            strcat(itemName, "Blue Plate Arms");
        if ((strlen(itemName) == matchedNameLen) && (id == kBluePlateLegs))            strcat(itemName, "Blue Plate Legs");
        if ((strlen(itemName) == matchedNameLen) && (id == kBluePlateGauntlets))            strcat(itemName, "Blue Plate Gauntlets");
        if ((strlen(itemName) == matchedNameLen) && (id == kMushroom))            strcat(itemName, "Mushroom");
        if ((strlen(itemName) == matchedNameLen) && (id == kCandiedApple))            strcat(itemName, "Candied Apple");
        if ((strlen(itemName) == matchedNameLen) && (id == kMushroomFlatbread))            strcat(itemName, "Mushroom Flatbread");
        if ((strlen(itemName) == matchedNameLen) && (id == kMead))            strcat(itemName, "Mug of Mead");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlueMoonGin))            strcat(itemName, "Blue Moon Gin");
        if ((strlen(itemName) == matchedNameLen) && (id == kHayateSake))            strcat(itemName, "Hayate's Sake");
        if ((strlen(itemName) == matchedNameLen) && (id == kPumpkinPie))            strcat(itemName, "Pumpkin Pie");
        if ((strlen(itemName) == matchedNameLen) && (id == kPortGastMoonshine))            strcat(itemName, "Port Gast's Moonshine");
        if ((strlen(itemName) == matchedNameLen) && (id == kFoehanVodka))            strcat(itemName, "Foehan Vodka");
        if ((strlen(itemName) == matchedNameLen) && (id == kWizardToken))            strcat(itemName, "Wizard Token");
        if ((strlen(itemName) == matchedNameLen) && (id == kDruidToken))            strcat(itemName, "Druid Token");
        if ((strlen(itemName) == matchedNameLen) && (id == kClericToken))            strcat(itemName, "Cleric Token");
        if ((strlen(itemName) == matchedNameLen) && (id == kFighterToken))            strcat(itemName, "Fighter Token");
        if ((strlen(itemName) == matchedNameLen) && (id == kRangerToken))            strcat(itemName, "Ranger Token");
        if ((strlen(itemName) == matchedNameLen) && (id == kRogueToken))            strcat(itemName, "Rogue Token");
        if ((strlen(itemName) == matchedNameLen) && (id == kBigJackKatana))            strcat(itemName, "Big Jack's Katana");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlackFerrite))            strcat(itemName, "Black Ferrite");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlackIngot))            strcat(itemName, "Black Ingot");
        if ((strlen(itemName) == matchedNameLen) && (id == kZombieBrainStew))            strcat(itemName, "Zombie Brain Stew");
        if ((strlen(itemName) == matchedNameLen) && (id == kMandrakeCookie))            strcat(itemName, "Mandrake Cookie");
        if ((strlen(itemName) == matchedNameLen) && (id == kJinkDoll))            strcat(itemName, "Jinker Doll");
        if ((strlen(itemName) == matchedNameLen) && (id == kVoodooDoll))            strcat(itemName, "Voodoo Doll");
        if ((strlen(itemName) == matchedNameLen) && (id == kNPCPrivateerHead))            strcat(itemName, "Privateer Head");
        if ((strlen(itemName) == matchedNameLen) && (id == kTuna))            strcat(itemName, "Tuna");
        if ((strlen(itemName) == matchedNameLen) && (id == kSeaBass))            strcat(itemName, "Sea Bass");
        if ((strlen(itemName) == matchedNameLen) && (id == kCopperSpoon))            strcat(itemName, "Copper Spoon");
        if ((strlen(itemName) == matchedNameLen) && (id == kSilverButton))            strcat(itemName, "Silver Button");
        if ((strlen(itemName) == matchedNameLen) && (id == kTinPlate))            strcat(itemName, "Tin Plate");
        if ((strlen(itemName) == matchedNameLen) && (id == kSakeSeaBass))            strcat(itemName, "Sake Sea Bass");
        if ((strlen(itemName) == matchedNameLen) && (id == kCrystalBrooch))            strcat(itemName, "Crystal Brooch");
        if ((strlen(itemName) == matchedNameLen) && (id == kTornCloth))            strcat(itemName, "Torn Cloth");
        if ((strlen(itemName) == matchedNameLen) && (id == kBookOfBlood))            strcat(itemName, "Book of Blood");
        if ((strlen(itemName) == matchedNameLen) && (id == kRustySextant))            strcat(itemName, "Rusty Sextant");
        if ((strlen(itemName) == matchedNameLen) && (id == kAmuletOfStars))            strcat(itemName, "Amulet of Stars");
        if ((strlen(itemName) == matchedNameLen) && (id == kAmuletOfSky))            strcat(itemName, "Amulet of Sky");
        if ((strlen(itemName) == matchedNameLen) && (id == kAmuletOfTheMoon))            strcat(itemName, "Amulet of the Moon");
        if ((strlen(itemName) == matchedNameLen) && (id == kCeruleanDiamond))            strcat(itemName, "Cerulean Diamond");
        if ((strlen(itemName) == matchedNameLen) && (id == kJeweledRing))            strcat(itemName, "Jeweled Ring");
        if ((strlen(itemName) == matchedNameLen) && (id == kBrokenRing))            strcat(itemName, "Broken Ring");
        if ((strlen(itemName) == matchedNameLen) && (id == kDriftWoodFigurine))            strcat(itemName, "Drift Wood Figurine");
        if ((strlen(itemName) == matchedNameLen) && (id == kSilverShell))            strcat(itemName, "Silver Sea Shell");
        if ((strlen(itemName) == matchedNameLen) && (id == kTinySeaShell))            strcat(itemName, "Tiny Sea Shell");
        if ((strlen(itemName) == matchedNameLen) && (id == kReed))            strcat(itemName, "Reed");
        if ((strlen(itemName) == matchedNameLen) && (id == kKelp))            strcat(itemName, "Kelp");
        if ((strlen(itemName) == matchedNameLen) && (id == kCharmOfTheSea))            strcat(itemName, "Charm of the Sea");
        if ((strlen(itemName) == matchedNameLen) && (id == kOrnateShellHorn))            strcat(itemName, "Ornate Shell Horn");
        if ((strlen(itemName) == matchedNameLen) && (id == kBraidedKelpCharm))            strcat(itemName, "Braided Kelp Charm");
        if ((strlen(itemName) == matchedNameLen) && (id == kBookOfSky))            strcat(itemName, "Book of Sky");
        if ((strlen(itemName) == matchedNameLen) && (id == kStuffedGiantHeart))            strcat(itemName, "Stuffed Giant Heart");
        if ((strlen(itemName) == matchedNameLen) && (id == kEggNog))            strcat(itemName, "Egg Nog");
        if ((strlen(itemName) == matchedNameLen) && (id == kAndrisBananaCake))            strcat(itemName, "Andris Banana Cake");
        if ((strlen(itemName) == matchedNameLen) && (id == kMorgansGingerbread))            strcat(itemName, "Morgans' Gingerbread");
        if ((strlen(itemName) == matchedNameLen) && (id == kWizardReward))            strcat(itemName, "Book of The Wizard");
        if ((strlen(itemName) == matchedNameLen) && (id == kClericReward))            strcat(itemName, "Book of The Cleric");
        if ((strlen(itemName) == matchedNameLen) && (id == kDruidReward))            strcat(itemName, "Book of The Druid");
        if ((strlen(itemName) == matchedNameLen) && (id == kFighterReward))            strcat(itemName, "Book of The Fighter");
        if ((strlen(itemName) == matchedNameLen) && (id == kRangerReward))            strcat(itemName, "Book of The Ranger");
        if ((strlen(itemName) == matchedNameLen) && (id == kRogueReward))            strcat(itemName, "Book of The Rogue");
        if ((strlen(itemName) == matchedNameLen) && (id == kPixieDust))            strcat(itemName, "Pixie Dust");
        if ((strlen(itemName) == matchedNameLen) && (id == kSylphDust))            strcat(itemName, "Sylph Dust");
        if ((strlen(itemName) == matchedNameLen) && (id == kCopperCoin))            strcat(itemName, "Copper Coin");
        if ((strlen(itemName) == matchedNameLen) && (id == kKingFigurine))            strcat(itemName, "King Figurine");
        if ((strlen(itemName) == matchedNameLen) && (id == kQueenFigurine))            strcat(itemName, "Queen Figurine");
        if ((strlen(itemName) == matchedNameLen) && (id == kBishopFigurine))            strcat(itemName, "Bishop Figurine");
        if ((strlen(itemName) == matchedNameLen) && (id == kKnightFigurine))            strcat(itemName, "Knight Figurine");
        if ((strlen(itemName) == matchedNameLen) && (id == kRookFigurine))            strcat(itemName, "Rook Figurine");
        if ((strlen(itemName) == matchedNameLen) && (id == kPawnFigurine))            strcat(itemName, "Pawn Figurine");
        if ((strlen(itemName) == matchedNameLen) && (id == kSilverCoin))            strcat(itemName, "Silver Coin");
        if ((strlen(itemName) == matchedNameLen) && (id == kRedToken))            strcat(itemName, "Red Token");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlackToken))            strcat(itemName, "Black Token");
        if ((strlen(itemName) == matchedNameLen) && (id == kWoodenBead))            strcat(itemName, "Wooden Bead");
        if ((strlen(itemName) == matchedNameLen) && (id == kGlassBead))            strcat(itemName, "Glass Bead");
        if ((strlen(itemName) == matchedNameLen) && (id == kStoneBead))            strcat(itemName, "Stone Bead");
        if ((strlen(itemName) == matchedNameLen) && (id == kSilverToken))            strcat(itemName, "Silver Token");
        if ((strlen(itemName) == matchedNameLen) && (id == kGrainOfRedSand))            strcat(itemName, "Grain of Red Sand");
        if ((strlen(itemName) == matchedNameLen) && (id == kCandle))            strcat(itemName, "Candle");
        if ((strlen(itemName) == matchedNameLen) && (id == kBirthdayCake))            strcat(itemName, "Birthday Cake");
        if ((strlen(itemName) == matchedNameLen) && (id == kGohoranChocolate))            strcat(itemName, "Gohoran Chocolate");
        if ((strlen(itemName) == matchedNameLen) && (id == kFirstCrown))            strcat(itemName, "Champion's Crown");
        if ((strlen(itemName) == matchedNameLen) && (id == kSecondCrown))            strcat(itemName, "Second Place Crown");
        if ((strlen(itemName) == matchedNameLen) && (id == kThirdCrown))            strcat(itemName, "Third Place Crown");
        if ((strlen(itemName) == matchedNameLen) && (id == kSpiderEgg))            strcat(itemName, "Spider Egg Sac");
        if ((strlen(itemName) == matchedNameLen) && (id == kBearSkin))            strcat(itemName, "Bear Skin");
        if ((strlen(itemName) == matchedNameLen) && (id == kSharkFin))            strcat(itemName, "Shark Fin");
        if ((strlen(itemName) == matchedNameLen) && (id == kSharkFinSoup))            strcat(itemName, "Shark Fin Soup");
        if ((strlen(itemName) == matchedNameLen) && (id == kTrollHouseCookie))            strcat(itemName, "Troll House Cookie");
        if ((strlen(itemName) == matchedNameLen) && (id == kGoldMedal))            strcat(itemName, "Gold Medal");
        if ((strlen(itemName) == matchedNameLen) && (id == kSilverMedal))            strcat(itemName, "Silver Medal");
        if ((strlen(itemName) == matchedNameLen) && (id == kBronzeMedal))            strcat(itemName, "Bronze Medal");
        if ((strlen(itemName) == matchedNameLen) && (id == kRuneSword))            strcat(itemName, "Rune Sword");
        if ((strlen(itemName) == matchedNameLen) && (id == kNeedle))            strcat(itemName, "Needle");
        if ((strlen(itemName) == matchedNameLen) && (id == kSLToken))            strcat(itemName, "Silver Leaf Token");
        if ((strlen(itemName) == matchedNameLen) && (id == kJadeNecklace))            strcat(itemName, "Jade Amulet");
        if ((strlen(itemName) == matchedNameLen) && (id == kJadePin))            strcat(itemName, "Jade Pin");
        if ((strlen(itemName) == matchedNameLen) && (id == kJadeStatue))            strcat(itemName, "Jade Statue");
        if ((strlen(itemName) == matchedNameLen) && (id == kJadeBox))            strcat(itemName, "Jade Box");
        if ((strlen(itemName) == matchedNameLen) && (id == kClenseSpell))            strcat(itemName, "Clense");
        if ((strlen(itemName) == matchedNameLen) && (id == kIridescentToken))            strcat(itemName, "Iridescent Token");
        if ((strlen(itemName) == matchedNameLen) && (id == kBrigandInsignia))            strcat(itemName, "Brigand Insignia");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlueMetal))            strcat(itemName, "Blue Metal");
        if ((strlen(itemName) == matchedNameLen) && (id == kPortraitLady))            strcat(itemName, "Portrait of a Lady");
        if ((strlen(itemName) == matchedNameLen) && (id == kPortraitTirana))            strcat(itemName, "Portrait of Tirana");
        if ((strlen(itemName) == matchedNameLen) && (id == kRingOfInsight))            strcat(itemName, "Ring of Insight");
        if ((strlen(itemName) == matchedNameLen) && (id == kElixirHeart))            strcat(itemName, "Elixir of Love"); // Elixir
        if ((strlen(itemName) == matchedNameLen) && (id == kElixirDuh))            strcat(itemName, "Elixir of Forgetfulness"); // Elixir
        if ((strlen(itemName) == matchedNameLen) && (id == kElixirZimm))            strcat(itemName, "Elixir of Zimm"); // Elixir
        if ((strlen(itemName) == matchedNameLen) && (id == kElixirKapow))            strcat(itemName, "Elixir of Spirit"); // Elixir
        if ((strlen(itemName) == matchedNameLen) && (id == kElixirTingle))            strcat(itemName, "Elixir"); // Elixir
        if ((strlen(itemName) == matchedNameLen) && (id == kTomeoftheLost))            strcat(itemName, "Tome of the Lost"); // Tome of the Lost
        if ((strlen(itemName) == matchedNameLen) && (id == kMasterIngot))            strcat(itemName, "Master Ingot"); // Master Ingot for advanced armor
        if ((strlen(itemName) == matchedNameLen) && (id == kJadeDust))            strcat(itemName, "Jade Dust");
        if ((strlen(itemName) == matchedNameLen) && (id == kJadeDustBox))            strcat(itemName, "Jade Dust");
        if ((strlen(itemName) == matchedNameLen) && (id == kJadeDustPin))            strcat(itemName, "Jade Dust");
        if ((strlen(itemName) == matchedNameLen) && (id == kJadeDustStatue))            strcat(itemName, "Jade Dust");
        if ((strlen(itemName) == matchedNameLen) && (id == kJadeDustNecklace))            strcat(itemName, "Jade Dust");
        if ((strlen(itemName) == matchedNameLen) && (id == kImperfectFerrite))            strcat(itemName, "Imperfect Ferrite");
        if ((strlen(itemName) == matchedNameLen) && (id == kMasterBlacksmithHammer))            strcat(itemName, "Master Blacksmith Hammer");

        if ((strlen(itemName) == matchedNameLen) && (id == kLeatherBall))            strcat(itemName, "Leather Ball");
        if ((strlen(itemName) == matchedNameLen) && (id == kSwivelKnife))            strcat(itemName, "Swivel Knife");
        if ((strlen(itemName) == matchedNameLen) && (id == kSeashellHorn))            strcat(itemName, "Seashell Horn");

        // Names of skin tone potions
        if ((strlen(itemName) == matchedNameLen) && (id == kLightSkintonePotion))            strcat(itemName, "Light Skintone Potion");
        if ((strlen(itemName) == matchedNameLen) && (id == kMediumSkintonePotion))            strcat(itemName, "Medium Skintone Potion");
        if ((strlen(itemName) == matchedNameLen) && (id == kDarkSkintonePotion))            strcat(itemName, "Dark Skintone Potion");
        if ((strlen(itemName) == matchedNameLen) && (id == kMharanSkintonePotion))            strcat(itemName, "Mharan Skintone Potion");
        if ((strlen(itemName) == matchedNameLen) && (id == kUndeadSkintonePotion))            strcat(itemName, "Undead Skintone Potion");

        if ((strlen(itemName) == matchedNameLen) && (id == kJacinth))            strcat(itemName, "Jacinth");
        if ((strlen(itemName) == matchedNameLen) && (id == kOpal))            strcat(itemName, "Opal");
        if ((strlen(itemName) == matchedNameLen) && (id == kEmerald))            strcat(itemName, "Emerald");
        if ((strlen(itemName) == matchedNameLen) && (id == kSapphire))            strcat(itemName, "Sapphire");
        if ((strlen(itemName) == matchedNameLen) && (id == kTopaz))            strcat(itemName, "Topaz");
        if ((strlen(itemName) == matchedNameLen) && (id == kAquamarine))            strcat(itemName, "Aquamarine");
        if ((strlen(itemName) == matchedNameLen) && (id == kPearl))            strcat(itemName, "Pearl");
        if ((strlen(itemName) == matchedNameLen) && (id == kAmethyst))            strcat(itemName, "Amethyst");

        if ((strlen(itemName) == matchedNameLen) && (id == kIvoryDrinkingHorn))            strcat(itemName, "Ivory Drinking Horn");
        if ((strlen(itemName) == matchedNameLen) && (id == kJadeGameBoard))            strcat(itemName, "Jade Game Board");
        if ((strlen(itemName) == matchedNameLen) && (id == kBoneDice))            strcat(itemName, "Bone Dice");
        if ((strlen(itemName) == matchedNameLen) && (id == kGoldChalice))            strcat(itemName, "Gold Chalice");
        if ((strlen(itemName) == matchedNameLen) && (id == kCopperChalice))            strcat(itemName, "Copper Chalice");
        if ((strlen(itemName) == matchedNameLen) && (id == kObsidianStatuette))            strcat(itemName, "Obsidian Statuette");
        if ((strlen(itemName) == matchedNameLen) && (id == kSilverBrooch))            strcat(itemName, "Silver Brooch");
        if ((strlen(itemName) == matchedNameLen) && (id == kGoldBrooch))            strcat(itemName, "Gold Brooch");
        if ((strlen(itemName) == matchedNameLen) && (id == kGoldLocket))            strcat(itemName, "Gold Locket");
        if ((strlen(itemName) == matchedNameLen) && (id == kGoldComb))            strcat(itemName, "Gold Comb");
        if ((strlen(itemName) == matchedNameLen) && (id == kTapestry))            strcat(itemName, "Tapestry");
        if ((strlen(itemName) == matchedNameLen) && (id == kMasterpiecePainting))            strcat(itemName, "Masterpiece Painting");
        if ((strlen(itemName) == matchedNameLen) && (id == kBronzeCrown))            strcat(itemName, "Bronze Crown");
        if ((strlen(itemName) == matchedNameLen) && (id == kSilverCrown))            strcat(itemName, "Silver Crown");
        if ((strlen(itemName) == matchedNameLen) && (id == kIvoryStatuette))            strcat(itemName, "Ivory Statuette");
        if ((strlen(itemName) == matchedNameLen) && (id == kBoneStatuette))            strcat(itemName, "Bone Statuette");
        if ((strlen(itemName) == matchedNameLen) && (id == kSilkHandkerchief))            strcat(itemName, "Silk Handkerchief");
        if ((strlen(itemName) == matchedNameLen) && (id == kGoldBracelet))            strcat(itemName, "Gold Bracelet");
        if ((strlen(itemName) == matchedNameLen) && (id == kSilverBell))            strcat(itemName, "Silver Bell");

        if ((strlen(itemName) == matchedNameLen) && (id == kHarp))            strcat(itemName, "Harp");
        if ((strlen(itemName) == matchedNameLen) && (id == kMandolin))            strcat(itemName, "Mandolin");
        if ((strlen(itemName) == matchedNameLen) && (id == kLyre))            strcat(itemName, "Lyre");
        if ((strlen(itemName) == matchedNameLen) && (id == kCittern))            strcat(itemName, "Cittern");

        if ((strlen(itemName) == matchedNameLen) && (id == kQuill))            strcat(itemName, "Quill");
        if ((strlen(itemName) == matchedNameLen) && (id == kBasket))            strcat(itemName, "Basket");
        if ((strlen(itemName) == matchedNameLen) && (id == kOil))            strcat(itemName, "Oil");
        if ((strlen(itemName) == matchedNameLen) && (id == kRope))            strcat(itemName, "Rope");
        if ((strlen(itemName) == matchedNameLen) && (id == kSoap))            strcat(itemName, "Soap");

        if ((strlen(itemName) == matchedNameLen) && (id == kFiber))            strcat(itemName, "Fiber");
        if ((strlen(itemName) == matchedNameLen) && (id == kGreenTeaLeaf))            strcat(itemName, "Green Tea Leaf");
        if ((strlen(itemName) == matchedNameLen) && (id == kChamomileFlower))            strcat(itemName, "Chamomile");
        if ((strlen(itemName) == matchedNameLen) && (id == kJasmineFlower))            strcat(itemName, "Jasmine");
        if ((strlen(itemName) == matchedNameLen) && (id == kMintLeaf))            strcat(itemName, "Mint Leaf");

        if ((strlen(itemName) == matchedNameLen) && (id == kAndrisianChamomileTea))            strcat(itemName, "Andrisian Chamomile Tea");
        if ((strlen(itemName) == matchedNameLen) && (id == kBrigobaenBlackTea))            strcat(itemName, "Brigobaen Black Tea");
        if ((strlen(itemName) == matchedNameLen) && (id == kGohoranGreenTea))            strcat(itemName, "Gohoran Green Tea");
        if ((strlen(itemName) == matchedNameLen) && (id == kJasmineDragonTea))            strcat(itemName, "Jasmine Dragon Tea");
        if ((strlen(itemName) == matchedNameLen) && (id == kLerilinGinsengTea))            strcat(itemName, "Lerilin Ginseng Tea");
        if ((strlen(itemName) == matchedNameLen) && (id == kLordGreyTea))            strcat(itemName, "Lord Grey Tea");
        if ((strlen(itemName) == matchedNameLen) && (id == kMaraliMintTea))            strcat(itemName, "Marali Mint Tea");
        if ((strlen(itemName) == matchedNameLen) && (id == kPinewoodBlackTea))            strcat(itemName, "Pinewood Black Tea");
        if ((strlen(itemName) == matchedNameLen) && (id == kWinterspiceTea))            strcat(itemName, "Winterspice Tea");
        if ((strlen(itemName) == matchedNameLen) && (id == kHibiscusTea))            strcat(itemName, "Hibiscus Tea");
        if ((strlen(itemName) == matchedNameLen) && (id == kBlackTeaLeaf))            strcat(itemName, "Black Tea Leaf");
        if ((strlen(itemName) == matchedNameLen) && (id == kLemonFruit))            strcat(itemName, "Lemon");
        if ((strlen(itemName) == matchedNameLen) && (id == kOrangeFruit))
            strcat(itemName, "Orange");
        if ((strlen(itemName) == matchedNameLen) && (id == kHibiscusFlower))
            strcat(itemName, "Hibiscus");

        if (strlen(itemName) == matchedNameLen)
        {
            tb_IntegerToString(id, itemName);
            strcat(itemName, " Unidentified Item"); // Dave strcat(itemName," <Unknown(s)>");
        }
    }

    if (count == -2)
    {
        for (i = 0; i < strlen(itemName); i++)
            if (((int)itemName[i] >= 65) && ((int)itemName[i] <= 90)) // make item name lower case
                itemName[i] = (char)((int)itemName[i] + 32);
    }

    if (id < 2000)
    {
        if ((!in_CanGroup(id)) && (count >= 0))
        {
            if (itemDurabilitySettings[id].maxDurability == -1)
            {
                tb_IntegerToString((int)((float)count / 12), conditionStr);
            }
            else if (count > itemDurabilitySettings[id].maxDurability)
            {
                tb_IntegerToString((int)(((float)(count - itemDurabilitySettings[id].maxDurability - 1)) / itemDurabilitySettings[id].durabilityDividerGM), conditionStr);
            }
            else
            {
                tb_IntegerToString((int)(((float)(count)) / itemDurabilitySettings[id].durabilityDivider), conditionStr);
            }

            strcat(itemName, " (+");
            strcat(itemName, conditionStr);
            strcat(itemName, ")");
        }
    }
}

#ifdef _SERVER
// ----------------------------------------------------------------- //
TBoolean in_ContainerOwner(int p)
// ----------------------------------------------------------------- //

{
    int c;
    // int         i;
    char s[kStringLength];
    char name[kStringLength];

    c = containerMap[creature[player[p].creatureIndex].row][creature[player[p].creatureIndex].col];

    if (c == 0)
        return (true);

    if (strcmp(containerGift[c], "") == 0)
        return (true);

    if (pl_AuthorizedTo(player[p].creatureIndex, kRegularPlayer) == false)
        return (true);

    strcpy(name, player[p].playerName); // check for player match

    // for (i=0;i<strlen(name);i++)
    // if (name[i]=='*')
    // name[i]=' ';
    if (strcmp(containerGift[c], name) == 0)
        return (true);

    strcpy(name, player[p].guildName); // check for guild match

    // for (i=0;i<strlen(name);i++)
    // if (name[i]=='*')
    // name[i]=' ';
    if (strcmp(containerGift[c], name) == 0)
        return (true);

    strcpy(s, "Only ");

    strcat(s, containerGift[c]);

    strcat(s, " can take this item.");

    nw_SendTextToClient(p, s, 0);

    return (false);
}

#endif

#ifdef _SERVER
// ----------------------------------------------------------------- //
TBoolean in_TracksOwner(int p)
// ----------------------------------------------------------------- //

{
    int c;
    // int         i;
    // char        s[kStringLength];
    char name[kStringLength];

    c = tracksMap[creature[player[p].creatureIndex].row][creature[player[p].creatureIndex].col];

    if (c == 0)
        return (true);

    if (strcmp(tracksGift[c], "") == 0)
        return (true);

    if (pl_AuthorizedTo(player[p].creatureIndex, kRegularPlayer) == false)
        return (true);

    strcpy(name, player[p].playerName); // check for player match

    if (strcmp(tracksGift[c], name) == 0)
        return (true);

    strcpy(name, player[p].guildName); // check for guild match

    if (strcmp(tracksGift[c], name) == 0)
        return (true);

    return (false);
}

#endif

// ----------------------------------------------------------------- //
TBoolean in_AnythingInBankList(void)
// ----------------------------------------------------------------- //

{
    int i;

    for (i = 0; i < kMaxInventorySize; i++)
        if (bankInventory[i].itemID != 0)
            return (true);

    return (false);
}

// ----------------------------------------------------------------- //
TBoolean in_AnythingInPickUpList(void)
// ----------------------------------------------------------------- //

{
    int i;

    for (i = 0; i < kMaxInventorySize; i++)
        if (pickUpInventory[i].itemID != 0)
            return (true);

    return (false);
}

#ifdef _SERVER
// ----------------------------------------------------------------- //
int in_WeightOf(int item, int count) // server
// ----------------------------------------------------------------- //

{

    if (in_CanGroup(item))
        return ((itemList[item].weight * count) / 10);

    return (itemList[item].weight);
}

#endif

#ifdef _SERVER
// ----------------------------------------------------------------- //
TBoolean in_PlayerCanCarryWeight(int i, int weight) // server
// ----------------------------------------------------------------- //

{
    int carrying;
    int j;

    carrying = 0;

    for (j = 1; j < kMaxInventorySize; j++)
        if (creature[player[i].creatureIndex].inventory[j].itemID != 0) {
            if (in_CanGroup(creature[player[i].creatureIndex].inventory[j].itemID))
                carrying = carrying + itemList[creature[player[i].creatureIndex].inventory[j].itemID].weight + (itemList[creature[player[i].creatureIndex].inventory[j].itemID].weight * creature[player[i].creatureIndex].inventory[j].itemCount) / 10;
            else
                carrying = carrying + itemList[creature[player[i].creatureIndex].inventory[j].itemID].weight;
        }

    if ((carrying + weight) > (creature[player[i].creatureIndex].strength * kWeightLimit))
        return (false);

    return (true);
}

#endif

#ifdef _SERVER
// ----------------------------------------------------------------- //
TBoolean in_ItemEquipedServer(int i, int item)
// ----------------------------------------------------------------- //

{

    if (player[i].arm[kRightFinger] != 0)
        if (creature[player[i].creatureIndex].inventory[player[i].arm[kRightFinger]].itemID == item)
            return (true);

    if (player[i].arm[kLeftFinger] != 0)
        if (creature[player[i].creatureIndex].inventory[player[i].arm[kLeftFinger]].itemID == item)
            return (true);

    if (player[i].arm[kTorso] != 0)
        if (creature[player[i].creatureIndex].inventory[player[i].arm[kTorso]].itemID == item)
            return (true);

    if (player[i].arm[kRightHand] != 0)
        if (creature[player[i].creatureIndex].inventory[player[i].arm[kRightHand]].itemID == item)
            return (true);

    if (player[i].arm[kHead] != 0)
        if (creature[player[i].creatureIndex].inventory[player[i].arm[kHead]].itemID == item)
            return (true);

    if (player[i].arm[kLegs] != 0)
        if (creature[player[i].creatureIndex].inventory[player[i].arm[kLegs]].itemID == item)
            return (true);

    if (player[i].arm[kLeftHand] != 0)
        if (creature[player[i].creatureIndex].inventory[player[i].arm[kLeftHand]].itemID == item)
            return (true);

    if (player[i].arm[kFeet] != 0)
        if (creature[player[i].creatureIndex].inventory[player[i].arm[kFeet]].itemID == item)
            return (true);

    if (player[i].arm[kArms] != 0)
        if (creature[player[i].creatureIndex].inventory[player[i].arm[kArms]].itemID == item)
            return (true);

    if (player[i].arm[kNeck] != 0)
        if (creature[player[i].creatureIndex].inventory[player[i].arm[kNeck]].itemID == item)
            return (true);

    if (player[i].arm[kWaist] != 0)
        if (creature[player[i].creatureIndex].inventory[player[i].arm[kWaist]].itemID == item)
            return (true);

    return (false);
}

// ----------------------------------------------------------------- //
void in_SwapEquipServer(int i, int j, int k)
// ----------------------------------------------------------------- //
{
    if (player[i].arm[kRightFinger] == j)
        player[i].arm[kRightFinger] = k;

    if (player[i].arm[kLeftFinger] == j)
        player[i].arm[kLeftFinger] = k;

    if (player[i].arm[kTorso] == j)
        player[i].arm[kTorso] = k;

    if (player[i].arm[kRightHand] == j)
        player[i].arm[kRightHand] = k;

    if (player[i].arm[kHead] == j)
        player[i].arm[kHead] = k;

    if (player[i].arm[kLegs] == j)
        player[i].arm[kLegs] = k;

    if (player[i].arm[kLeftHand] == j)
        player[i].arm[kLeftHand] = k;

    if (player[i].arm[kFeet] == j)
        player[i].arm[kFeet] = k;

    if (player[i].arm[kArms] == j)
        player[i].arm[kArms] = k;

    if (player[i].arm[kNeck] == j)
        player[i].arm[kNeck] = k;

    if (player[i].arm[kWaist] == j)
        player[i].arm[kWaist] = k;
}

// ----------------------------------------------------------------- //
int in_GetEquipSlotServer(int i, int j)
// ----------------------------------------------------------------- //
{

    if (player[i].arm[kRightHand] == j)
        return (kRightHand);

    if (player[i].arm[kHead] == j)
        return (kHead);

    if (player[i].arm[kTorso] == j)
        return (kTorso);

    if (player[i].arm[kLegs] == j)
        return (kLegs);

    if (player[i].arm[kLeftHand] == j)
        return (kLeftHand);

    if (player[i].arm[kFeet] == j)
        return (kFeet);

    if (player[i].arm[kArms] == j)
        return (kArms);

    if (player[i].arm[kRightFinger] == j)
        return (kRightFinger);

    if (player[i].arm[kLeftFinger] == j)
        return (kLeftFinger);

    if (player[i].arm[kNeck] == j)
        return (kNeck);

    if (player[i].arm[kHands] == j)
        return (kHands);

    if (player[i].arm[kWaist] == j)
        return (kWaist);

    return (-1);
}

// ----------------------------------------------------------------- //
void in_EquipServer(int i, int j, int k)
// ----------------------------------------------------------------- //
{
    if (j == -1)
        return;

    player[i].arm[j] = k;
}

#endif

#ifdef _SERVER
// ----------------------------------------------------------------- //
void in_DamageToolInHand(int i) // server
// ----------------------------------------------------------------- //
{
    if (player[i].arm[kRightHand] == 0)
        return;

    if (in_CanGroup(creature[player[i].creatureIndex].inventory[player[i].arm[kRightHand]].itemID))
    {
        if (tb_Rnd(1, 175) == 1)
        {
            nw_SendToClientDropFromInventorySlot(i, kDamageItem, player[i].arm[kRightHand], 1, 0);

            if (creature[player[i].creatureIndex].inventory[player[i].arm[kRightHand]].itemCount > 0)
                creature[player[i].creatureIndex].inventory[player[i].arm[kRightHand]].itemCount--;

            if (itemList[creature[player[i].creatureIndex].inventory[player[i].arm[kRightHand]].itemID].desiredCount > 0)
                in_ItemDestroyed(creature[player[i].creatureIndex].inventory[player[i].arm[kRightHand]].itemID, 1);

            if (creature[player[i].creatureIndex].inventory[player[i].arm[kRightHand]].itemCount == 0)
                creature[player[i].creatureIndex].inventory[player[i].arm[kRightHand]].itemID = 0;

            player[i].arm[kRightHand] = 0;
        }
    }
    else if (creature[player[i].creatureIndex].inventory[player[i].arm[kRightHand]].itemCount > 127) // it's a GM weapon
    {
        if (tb_Rnd(0, (itemList[creature[player[i].creatureIndex].inventory[player[i].arm[kRightHand]].itemID].durability * 2)) == 1)
        {
            nw_SendToClientDropFromInventorySlot(creature[player[i].creatureIndex].playerIndex, kDamageItem, player[i].arm[kRightHand], 1, 0);

            if (creature[player[i].creatureIndex].inventory[player[i].arm[kRightHand]].itemCount > 0)
                creature[player[i].creatureIndex].inventory[player[i].arm[kRightHand]].itemCount--;

            if (creature[player[i].creatureIndex].inventory[player[i].arm[kRightHand]].itemCount <= 127)
            {
                if (itemList[creature[player[i].creatureIndex].inventory[player[i].arm[kRightHand]].itemID].desiredCount > 0)
                    in_ItemDestroyed(creature[player[i].creatureIndex].inventory[player[i].arm[kRightHand]].itemID, 1);

                creature[player[i].creatureIndex].inventory[player[i].arm[kRightHand]].itemID = 0;

                creature[player[i].creatureIndex].inventory[player[i].arm[kRightHand]].itemCount = 0;

                player[i].arm[kRightHand] = 0;
            }

            it_CalculateArmorRating(i);
        }
    }
    else // it's a regular weapon
    {
        if (tb_Rnd(0, itemList[creature[player[i].creatureIndex].inventory[player[i].arm[kRightHand]].itemID].durability) == 1)
        {
            nw_SendToClientDropFromInventorySlot(creature[player[i].creatureIndex].playerIndex, kDamageItem, player[i].arm[kRightHand], 1, 0);

            if (creature[player[i].creatureIndex].inventory[player[i].arm[kRightHand]].itemCount > 0)
                creature[player[i].creatureIndex].inventory[player[i].arm[kRightHand]].itemCount--;

            if (creature[player[i].creatureIndex].inventory[player[i].arm[kRightHand]].itemCount == 0)
            {
                if (itemList[creature[player[i].creatureIndex].inventory[player[i].arm[kRightHand]].itemID].desiredCount > 0)
                    in_ItemDestroyed(creature[player[i].creatureIndex].inventory[player[i].arm[kRightHand]].itemID, 1);

                creature[player[i].creatureIndex].inventory[player[i].arm[kRightHand]].itemID = 0;

                player[i].arm[kRightHand] = 0;
            }

            it_CalculateArmorRating(i);
        }
    }
}

#endif

#ifdef _SERVER
// ----------------------------------------------------------------- //
void in_CreaturePickUp(int c) // server
// ----------------------------------------------------------------- //
{
    int j;
    int moveCount;
    TBoolean emptied = true;
    int theContainer;
    UInt32 gold;
    UInt32 goldAdded;
    int gold1;
    int gold2;
    TBoolean pickUp;

    theContainer = containerMap[creature[c].row][creature[c].col];

    if (theContainer == 0)
        return;

    if (containerGM[theContainer])
        return;

    if (strcmp(containerGift[theContainer], "") != 0)
        return;

    if (containerTrap[theContainer] > 0)
    {
        cr_AddSound(c, kExplosionSnd);
        fx_CreatureServerFX(c, c, kLightExplosion, (2 * 60), 0);

        if (creature[c].hitPoints <= containerTrap[theContainer])
        {
            creature[c].hitPoints = 0;
            cr_setDieTime(c, (TickCount() + 120));
            containerTrap[theContainer] = 0;
            return;
        }

        creature[c].hitPoints = creature[c].hitPoints - containerTrap[theContainer];

        containerTrap[theContainer] = 0;
        return;
    }

    if (containerMagicTrap[theContainer] > 0)
    {
        cr_AddSound(c, kExplosionSnd);
        // creature[c].soundFX                        = kExplosionSnd;
        // creature[c].soundFXTime                = TickCount();
        fx_CreatureServerFX(c, c, kLightExplosion, (2 * 60), 0);

        if (creature[c].hitPoints <= containerMagicTrap[theContainer])
        {
            creature[c].hitPoints = 0;
            cr_setDieTime(c, (TickCount() + 120));
            containerMagicTrap[theContainer] = 0;
            return;
        }

        creature[c].hitPoints = creature[c].hitPoints - containerMagicTrap[theContainer];

        containerMagicTrap[theContainer] = 0;
        return;
    }

    if (creatureInfo[creature[c].id].seekGold)
    {
        gold = in_GetGoldTotal(container[theContainer][0].itemID, container[theContainer][0].itemCount);

        if (gold > 0)
        {
            goldAdded = in_AddGoldtoInventory(c, gold);

            if (goldAdded > 0)
            {
                in_SetGoldTotal(goldAdded, &gold1, &gold2);
                gold = gold - goldAdded;
                in_SetGoldTotal(gold, &gold1, &gold2);
                container[theContainer][0].itemID = gold1;
                container[theContainer][0].itemCount = gold2;
            }
        }
    }

    for (j = 1; j < kMaxInventorySize; j++)
        if (container[theContainer][j].itemID != 0)
        {

            pickUp = false;

            if (creatureInfo[creature[c].id].seekWeapons)
                if (it_IsWeapon(container[theContainer][j].itemID) || it_IsArmor(container[theContainer][j].itemID, false))
                    pickUp = true;

            if (pickUp)
            {
                moveCount = in_AddtoInventory(c, container[theContainer][j].itemID, container[theContainer][j].itemCount);

                if (moveCount > 0)
                {
                    container[theContainer][j].itemCount = container[theContainer][j].itemCount - moveCount;

                    if (container[theContainer][j].itemCount > 0)
                        emptied = false;
                    else
                        container[theContainer][j].itemID = 0;
                }
                else
                    emptied = false;
            }
            else
                emptied = false;
        }

    if (containerID[theContainer] == 30)
        emptied = false;

    if ((emptied) && (!containerIsCorpse[containerID[theContainer]]))
    {
        if (containerID[theContainer] == 55)
            fireDungeonTreasureToSpawn++;

        if (containerID[theContainer] == 27)
            dungeonTreasureToSpawn++;

        if (containerID[theContainer] == 28)
            sewerTreasureToSpawn++;

        if (containerID[theContainer] == 29)
            lizardTreasureToSpawn++;

        if (containerID[theContainer] == 32)
            iceTreasureToSpawn++;

        in_ClearContainer(theContainer);
    }

    // if ((emptied) && (containerID[theContainer]==1))
    // in_ClearContainer(theContainer);
}

#endif

// ----------------------------------------------------------------- //
UInt32 in_InventoryCheckSum_c(void) // client
// ----------------------------------------------------------------- //
{
    int i;
    UInt32 sum = 0;

    sum = sum + localInventory[0].itemID + localInventory[0].itemCount;

    for (i = 1; i < kMaxInventorySize; i++)
    {
        sum = sum + localInventory[i].itemID;

        if (localInventory[i].itemID != 0)
            // if (in_CanGroup(localInventory[i].itemID))
            sum = sum + localInventory[i].itemCount;
    }

    return (sum);
}

#ifdef _SERVER
// ----------------------------------------------------------------- //
UInt32 in_InventoryCheckSum_s(int i) // server
// ----------------------------------------------------------------- //
{
    int j;
    UInt32 sum = 0;

    sum = sum + creature[i].inventory[0].itemID + creature[i].inventory[0].itemCount;

    for (j = 1; j < kMaxInventorySize; j++)
    {
        sum = sum + creature[player[i].creatureIndex].inventory[j].itemID;

        if (creature[player[i].creatureIndex].inventory[j].itemID != 0)
            // if (in_CanGroup(creature[player[i].creatureIndex].inventory[j].itemID))
            sum = sum + creature[player[i].creatureIndex].inventory[j].itemCount;
    }

    return (sum);
}

#endif

// ----------------------------------------------------------------- //
int in_PlayerHas(int item) // client
// ----------------------------------------------------------------- //
{
    int i;

    for (i = 1; i < kMaxInventorySize; i++)
        if (localInventory[i].itemID == item)
            return (i);

    return (0);
}

// ----------------------------------------------------------------- //
int in_QuantityOf_c(int item) // client
// ----------------------------------------------------------------- //
{
    int i;

    for (i = 1; i < kMaxInventorySize; i++)
        if (localInventory[i].itemID == item)
            return (localInventory[i].itemCount);

    return (0);
}

#ifdef _SERVER
// ----------------------------------------------------------------- //
TBoolean in_IsItemInParty(int i, int item) // server
// ----------------------------------------------------------------- //
{
    int j;
    int k;
    int m;
    TBoolean mutual = false;

    for (j = 1; j < kMaxInventorySize; j++)
        if (creature[player[i].creatureIndex].inventory[j].itemID == item)
            return (true);

    for (k = 0; k < 16; k++)
        if (player[i].friendID[k] != 0)
        {
            mutual = false;

            for (m = 0; m < 16; m++)
                if (player[player[i].friendID[k]].friendID[m] == i)
                {
                    mutual = true;
                    break;
                }

            if (mutual)
            {
                for (j = 1; j < kMaxInventorySize; j++)
                    if (creature[player[player[i].friendID[k]].creatureIndex].inventory[j].itemID == item)
                        return (true);
            }
        }

    return (false);
}

#endif

#ifdef _SERVER
// ----------------------------------------------------------------- //
TBoolean in_IsQuestInParty(int i, int theQuest) // server
// ----------------------------------------------------------------- //
{
    int j;
    int k;
    int m;
    TBoolean mutual = false;

    for (j = 1; j < kMaxInventorySize; j++)
        if ((creature[player[i].creatureIndex].inventory[j].itemID >= 4000) && (creature[player[i].creatureIndex].inventory[j].itemID < 5000))
            if (quest[creature[player[i].creatureIndex].inventory[j].itemID - 4000].id == theQuest)
                return (true);

    for (k = 0; k < 16; k++)
        if (player[i].friendID[k] != 0)
        {
            mutual = false;

            for (m = 0; m < 16; m++)
                if (player[player[i].friendID[k]].friendID[m] == i)
                {
                    mutual = true;
                    break;
                }

            if (mutual)
            {
                for (j = 1; j < kMaxInventorySize; j++)
                    if ((creature[player[player[i].friendID[k]].creatureIndex].inventory[j].itemID >= 4000) && (creature[player[player[i].friendID[k]].creatureIndex].inventory[j].itemID < 5000))
                        if (quest[creature[player[player[i].friendID[k]].creatureIndex].inventory[j].itemID - 4000].id == theQuest)
                            return (true);
            }
        }

    return (false);
}

#endif

#ifdef _SERVER
// ----------------------------------------------------------------- //
int in_QuantityOf_s(int i, int item) // server
// ----------------------------------------------------------------- //
{
    int j;

    for (j = 1; j < kMaxInventorySize; j++)
        if (creature[i].inventory[j].itemID == item)
            return (creature[i].inventory[j].itemCount);

    return (0);
}

#endif

#ifdef _SERVER
// ----------------------------------------------------------------- //
int in_GetSlotOf_s(int i, int item) // server
// ----------------------------------------------------------------- //
{
    int j;

    for (j = 1; j < kMaxInventorySize; j++)
        if (creature[i].inventory[j].itemID == item)
            return (j);

    return (0);
}

#endif

#ifdef _SERVER
// ----------------------------------------------------------------- //
// UInt32 in_DropGold(int id, long amount, int row, int col, int decay, TBoolean dead, char name[15]) // server
UInt32 in_DropGold(int id, long amount, int row, int col, int decay, TBoolean dead, char name[kStringLength]) // server
// ----------------------------------------------------------------- //
{
    int inContainer = containerMap[row][col];
    int i;
    UInt32 total;
    int gold1;
    int gold2;
    TBoolean permanentChest = false;

    // if ((row<0) || (row>=kMapWidth) || (col<0) || (col>=kMapHeight))         // beta debug
    // fi_WriteToErrorLog("Out of Range - in_DropGold");

    if ((row < 0) || (row >= kMapWidth) || (col < 0) || (col >= kMapHeight))
    {
        fi_WriteToErrorLog("Out of Range - in_DropGold");
        return (0);
    }

    if (amount <= 0)
        return (0);

    if (id == 30)
        permanentChest = true;

    if (!dead)
        if ((map[row][col] >= 747) && (map[row][col] <= 750)) // can't drop in bank
            return (0);

    if (doorway[map[row][col]]) // can't drop in doorway
        return (0);

    if (inContainer != 0) // clear gm prop
        if (gmProp[containerID[inContainer]])
        {
            in_ClearContainer(inContainer);
            inContainer = 0;
        }

    if (inContainer != 0) // destroyed in fire
        if (containerID[inContainer] == 8)
            return (unsigned int)(amount);

    if (inContainer != 0)
        if (containerID[inContainer] == 30)
            permanentChest = true;

    if (inContainer != 0)
        if (containerIsTreasure[containerID[inContainer]])
        {
            if (containerIsCorpse[id])
            {
                if (containerID[inContainer] == 55)
                    fireDungeonTreasureToSpawn++;

                if (containerID[inContainer] == 27)
                    dungeonTreasureToSpawn++;

                if (containerID[inContainer] == 28)
                    sewerTreasureToSpawn++;

                if (containerID[inContainer] == 29)
                    lizardTreasureToSpawn++;

                if (containerID[inContainer] == 32)
                    iceTreasureToSpawn++;

                in_ClearContainer(inContainer);

                inContainer = 0;
            }
        }

    if (inContainer == 0)
    {
        if (currentNumberOfContainers >= (kMaxContainers - 1)) // no empty containers
            return (0);

        for (i = currentNumberOfContainers; i < kMaxContainers; i++)
            if (containerEmpty[i])
            {
                inContainer = i;
                containerLock[inContainer] = 0;
                containerTrap[inContainer] = 0;
                containerMagicLock[inContainer] = 0;
                containerMagicTrap[inContainer] = 0;

                if (strlen(name) < 48)
                    strcpy(containerName[inContainer], name);

                break;
            }
    }

    if (inContainer == 0)
        for (i = 1; i < currentNumberOfContainers; i++)
            if (containerEmpty[i])
            {
                inContainer = i;
                containerLock[inContainer] = 0;
                containerTrap[inContainer] = 0;
                containerMagicLock[inContainer] = 0;
                containerMagicTrap[inContainer] = 0;

                if (strlen(name) < 48)
                    strcpy(containerName[inContainer], name);

                break;
            }

    if (inContainer == 0) // no empty containers
        return (0);

    // if ((containerID[inContainer]==0) || (containerID[inContainer]==1))
    if ((!containerIsCorpse[containerID[inContainer]]) && (permanentChest == false) && (containerGM[inContainer] == false))
        containerID[inContainer] = id;

    containerMap[row][col] = inContainer;

    if (strlen(name) < 48)
        strcpy(containerName[inContainer], name);
    else
        strcpy(containerName[inContainer], "");

    total = in_GetGoldTotal(container[inContainer][0].itemID, container[inContainer][0].itemCount);

    if ((total + amount) > kMaxGold)
        amount = kMaxGold - total;

    total = (unsigned int)(total + amount);

    in_SetGoldTotal(total, &gold1, &gold2);

    container[inContainer][0].itemID = gold1;

    container[inContainer][0].itemCount = gold2;

    if (decay == kRandomDecay)
        decay = tb_Rnd(10, 30);

    if (decay == 0)
        containerDecayTime[inContainer] = 0;
    else
        containerDecayTime[inContainer] = TickCount() + (decay * 3600);

    if (containerEmpty[inContainer])
        currentNumberOfContainers++;

    containerEmpty[inContainer] = false;

    containerRow[inContainer] = row;

    containerCol[inContainer] = col;

    if ((!((containerIsCorpse[containerID[inContainer]]) || containerIsTreasure[containerID[inContainer]])) && (permanentChest == false) && (containerGM[inContainer] == false))
        containerID[inContainer] = 1;

    // for (i=1;i<kMaxInventorySize;i++)
    // if (container[inContainer][i].itemID!=0)
    // {
    // containerID[inContainer]=1;
    // break;
    // }

    if (permanentChest)
        containerID[inContainer] = 30;

    return (unsigned int)amount;
}

#endif

#ifdef _SERVER
// ----------------------------------------------------------------- //
UInt32 in_BankGold(int i, long amount) // server
// ----------------------------------------------------------------- //
{
    UInt32 total;
    int gold1;
    int gold2;

    total = in_GetGoldTotal(player[i].bank[0].itemID, player[i].bank[0].itemCount);

    if ((total + amount) > kMaxGold)
        amount = kMaxGold - total;

    total = (unsigned int)(total + amount);

    in_SetGoldTotal(total, &gold1, &gold2);

    player[i].bank[0].itemID = gold1;

    player[i].bank[0].itemCount = gold2;

    return (unsigned int)amount;
}

#endif

// ----------------------------------------------------------------- //
UInt32 in_GetGoldTotal(int gold1, int gold2)
// ----------------------------------------------------------------- //
{
    int byte1 = gold2;
    int byte2 = 0;
    int byte3 = 0;
    long total;

    if (gold1 >= 32768)
    {
        byte3 = byte3 + 128;
        gold1 = gold1 - 32768;
    }

    if (gold1 >= 16384)
    {
        byte3 = byte3 + 64;
        gold1 = gold1 - 16384;
    }

    if (gold1 >= 8192)
    {
        byte3 = byte3 + 32;
        gold1 = gold1 - 8192;
    }

    if (gold1 >= 4096)
    {
        byte3 = byte3 + 16;
        gold1 = gold1 - 4096;
    }

    if (gold1 >= 2048)
    {
        byte3 = byte3 + 8;
        gold1 = gold1 - 2048;
    }

    if (gold1 >= 1024)
    {
        byte3 = byte3 + 4;
        gold1 = gold1 - 1024;
    }

    if (gold1 >= 512)
    {
        byte3 = byte3 + 2;
        gold1 = gold1 - 512;
    }

    if (gold1 >= 256)
    {
        byte3 = byte3 + 1;
        gold1 = gold1 - 256;
    }

    if (gold1 >= 128)
    {
        byte2 = byte2 + 128;
        gold1 = gold1 - 128;
    }

    if (gold1 >= 64)
    {
        byte2 = byte2 + 64;
        gold1 = gold1 - 64;
    }

    if (gold1 >= 32)
    {
        byte2 = byte2 + 32;
        gold1 = gold1 - 32;
    }

    if (gold1 >= 16)
    {
        byte2 = byte2 + 16;
        gold1 = gold1 - 16;
    }

    if (gold1 >= 8)
    {
        byte2 = byte2 + 8;
        gold1 = gold1 - 8;
    }

    if (gold1 >= 4)
    {
        byte2 = byte2 + 4;
        gold1 = gold1 - 4;
    }

    if (gold1 >= 2)
    {
        byte2 = byte2 + 2;
        gold1 = gold1 - 2;
    }

    if (gold1 >= 1)
    {
        byte2 = byte2 + 1;
    }

    total = byte1 + (byte2 * 256) + (byte3 * 65536);

    return (UInt32)(total);
}

// ----------------------------------------------------------------- //
void in_SetGoldTotal(UInt32 total, int *gold1, int *gold2)
// ----------------------------------------------------------------- //
{
    int byte1 = 0;
    int byte2 = 0;
    int byte3 = 0;

    if (total > kMaxGold)
        total = kMaxGold;

    if (total > 65535)
    {
        byte3 = (total / 65536);
        total = total - (byte3 * 65536);
    }

    if (total > 255)
    {
        byte2 = (total / 256);
        total = total - (byte2 * 256);
    }

    byte1 = total;

    *gold1 = (byte3 * 256) + byte2;
    *gold2 = byte1;
}
#ifndef _SERVERONLY
// ----------------------------------------------------------------- //
void in_UnEquipItem(int i)
// ----------------------------------------------------------------- //
{
    // if (nw_CanSend())
    // {

    if (localRightHand == i)
    {
        localRightHand = 0;
        nw_SendArm(kRightHand, 0);
    }

    if (localLeftHand == i)
    {
        localLeftHand = 0;
        nw_SendArm(kLeftHand, 0);
    }

    if (localLegs == i)
    {
        localLegs = 0;
        nw_SendArm(kLegs, 0);
    }

    if (localTorso == i)
    {
        localTorso = 0;
        nw_SendArm(kTorso, 0);
    }

    if (localFeet == i)
    {
        localFeet = 0;
        nw_SendArm(kFeet, 0);
    }

    if (localArms == i)
    {
        localArms = 0;
        nw_SendArm(kArms, 0);
    }

    if (localRightFinger == i)
    {
        localRightFinger = 0;
        nw_SendArm(kRightFinger, 0);
    }

    if (localLeftFinger == i)
    {
        localLeftFinger = 0;
        nw_SendArm(kLeftFinger, 0);
    }

    if (localHead == i)
    {
        localHead = 0;
        nw_SendArm(kHead, 0);
    }

    if (localNeck == i)
    {
        localNeck = 0;
        nw_SendArm(kNeck, 0);
    }

    if (localHands == i)
    {
        localHands = 0;
        nw_SendArm(kHands, 0);
    }

    if (localWaist == i)
    {
        localWaist = 0;
        nw_SendArm(kWaist, 0);
    }

    if (localMount == i)
    {
        localMount = 0;
        nw_SendArm(kMount, 0);
    }

    gr_RenderPlayerDisplay(true);

    gr_RenderCharacterDisplayWindow();

    if (itemList[localInventory[i].itemID].spell != 0) // Redraw skills window + close make window
    {
        gr_ResizeSkillsWindowToDisplayedSkills();
        gr_RenderSkillsWindow();

        if (localClass <= 6 && maxSkillLevel[localClass][itemList[itemList[localInventory[i].itemID].spell].makeSkill] == 0)
            gr_CloseFloatingWindowID(kMakeWindow);
    }

    // }
}
#endif
// ----------------------------------------------------------------- //
int in_PlayerHasItemType(int theType) // client
// ----------------------------------------------------------------- //
{
    int i;

    for (i = 1; i < kMaxInventorySize; i++)
        if (localInventory[i].itemID != 0)
            if (itemList[localInventory[i].itemID].itemType == theType)
                return (i);

    return (0);
}

// ----------------------------------------------------------------- //
TBoolean in_ItemTypeSkillEquiped(int theSkill)
// ----------------------------------------------------------------- //
{

    if (theSkill == kEmptyHands)
    {
        if (localRightHand != 0)
            return (false);

        if (localLeftHand != 0)
            return (false);

        return (true);
    }

    if (localHead != 0)
    {
        if (itemList[localInventory[localHead].itemID].useSkill == theSkill)
            return (true);
    }

    if (localNeck != 0)
    {
        if (itemList[localInventory[localNeck].itemID].useSkill == theSkill)
            return (true);
    }

    if (localHands != 0)
    {
        if (itemList[localInventory[localHands].itemID].useSkill == theSkill)
            return (true);
    }

    if (localWaist != 0)
    {
        if (itemList[localInventory[localWaist].itemID].useSkill == theSkill)
            return (true);
    }

    if (localRightHand != 0)
    {
        if (itemList[localInventory[localRightHand].itemID].useSkill == theSkill)
            return (true);
    }

    if (localLeftHand != 0)
    {
        if (itemList[localInventory[localLeftHand].itemID].useSkill == theSkill)
            return (true);
    }

    if (localTorso != 0)
    {
        if (itemList[localInventory[localTorso].itemID].useSkill == theSkill)
            return (true);
    }

    if (localLegs != 0)
    {
        if (itemList[localInventory[localLegs].itemID].useSkill == theSkill)
            return (true);
    }

    if (localFeet != 0)
    {
        if (itemList[localInventory[localFeet].itemID].useSkill == theSkill)
            return (true);
    }

    if (localRightFinger != 0)
    {
        if (itemList[localInventory[localRightFinger].itemID].useSkill == theSkill)
            return (true);
    }

    if (localLeftFinger != 0)
    {
        if (itemList[localInventory[localLeftFinger].itemID].useSkill == theSkill)
            return (true);
    }

    if (localMount != 0)
    {
        if (itemList[localInventory[localMount].itemID].useSkill == theSkill)
            return (true);
    }

    return (false);
}

// ----------------------------------------------------------------- //
TBoolean in_ItemTypeEquiped(int theType)
// ----------------------------------------------------------------- //
{

    if (theType == kEmptyHands)
    {
        if (localRightHand != 0)
            return (false);

        if (localLeftHand != 0)
            return (false);

        return (true);
    }

    if (localHead != 0)
        if (itemList[localInventory[localHead].itemID].itemType == theType)
            return (true);

    if (localNeck != 0)
        if (itemList[localInventory[localNeck].itemID].itemType == theType)
            return (true);

    if (localHands != 0)
        if (itemList[localInventory[localHands].itemID].itemType == theType)
            return (true);

    if (localWaist != 0)
        if (itemList[localInventory[localWaist].itemID].itemType == theType)
            return (true);

    if (localRightHand != 0)
        if (itemList[localInventory[localRightHand].itemID].itemType == theType)
            return (true);

    if (localLeftHand != 0)
        if (itemList[localInventory[localLeftHand].itemID].itemType == theType)
            return (true);

    if (localTorso != 0)
        if (itemList[localInventory[localTorso].itemID].itemType == theType)
            return (true);

    if (localLegs != 0)
        if (itemList[localInventory[localLegs].itemID].itemType == theType)
            return (true);

    if (localFeet != 0)
        if (itemList[localInventory[localFeet].itemID].itemType == theType)
            return (true);

    if (localRightFinger != 0)
        if (itemList[localInventory[localRightFinger].itemID].itemType == theType)
            return (true);

    if (localLeftFinger != 0)
        if (itemList[localInventory[localLeftFinger].itemID].itemType == theType)
            return (true);

    if (localMount != 0)
        if (itemList[localInventory[localMount].itemID].itemType == theType)
            return (true);

    return (false);
}

// ----------------------------------------------------------------- //
TBoolean in_ItemEquiped(int i)
// ----------------------------------------------------------------- //
{

    if (localHead == i)
        return (true);

    if (localNeck == i)
        return (true);

    if (localHands == i)
        return (true);

    if (localWaist == i)
        return (true);

    if (localRightHand == i)
        return (true);

    if (localLeftHand == i)
        return (true);

    if (localLegs == i)
        return (true);

    if (localTorso == i)
        return (true);

    if (localFeet == i)
        return (true);

    if (localRightFinger == i)
        return (true);

    if (localLeftFinger == i)
        return (true);

    if (localArms == i)
        return (true);

    if (localMount == i)
        return (true);

    return (false);
}

// ----------------------------------------------------------------- //
int in_GetEquipSlot(int i)
// ----------------------------------------------------------------- //
{
    if (localHead == i)
        return (kHead);

    if (localNeck == i)
        return (kNeck);

    if (localHands == i)
        return (kHands);

    if (localWaist == i)
        return (kWaist);

    if (localRightHand == i)
        return (kRightHand);

    if (localLeftHand == i)
        return (kLeftHand);

    if (localLegs == i)
        return (kLegs);

    if (localTorso == i)
        return (kTorso);

    if (localFeet == i)
        return (kFeet);

    if (localRightFinger == i)
        return (kRightFinger);

    if (localLeftFinger == i)
        return (kLeftFinger);

    if (localArms == i)
        return (kArms);

    if (localMount == i)
        return (kMount);

    return (-1);
}

// ----------------------------------------------------------------- //
void in_EquipLocal(int i, int j)
// ----------------------------------------------------------------- //
{
    if (i == -1)
        return;

    switch (i)
    {
    case kHead:
        localHead = j;
        break;

    case kNeck:
        localNeck = j;
        break;

    case kHands:
        localHands = j;
        break;

    case kWaist:
        localWaist = j;
        break;

    case kRightHand:
        localRightHand = j;
        break;

    case kLeftHand:
        localLeftHand = j;
        break;

    case kLegs:
        localLegs = j;
        break;

    case kTorso:
        localTorso = j;
        break;

    case kFeet:
        localFeet = j;
        break;

    case kRightFinger:
        localRightFinger = j;
        break;

    case kLeftFinger:
        localLeftFinger = j;
        break;

    case kArms:
        localArms = j;
        break;

    case kMount:
        localMount = j;
        break;
    }
}

// ----------------------------------------------------------------- //
void in_EquipSwap(int i, int j)
// ----------------------------------------------------------------- //
{
    if (localHead == i)
        localHead = j;

    if (localNeck == i)
        localNeck = j;

    if (localHands == i)
        localHands = j;

    if (localWaist == i)
        localWaist = j;

    if (localRightHand == i)
        localRightHand = j;

    if (localLeftHand == i)
        localLeftHand = j;

    if (localLegs == i)
        localLegs = j;

    if (localTorso == i)
        localTorso = j;

    if (localFeet == i)
        localFeet = j;

    if (localRightFinger == i)
        localRightFinger = j;

    if (localLeftFinger == i)
        localLeftFinger = j;

    if (localArms == i)
        localArms = j;

    if (localMount == i)
        localMount = j;
}
#ifndef _SERVERONLY
// ----------------------------------------------------------------- //
void in_UseItem(int i)
// ----------------------------------------------------------------- //

{
    int ringItemId;
    int leftRingItemId = 0;
    int rightRingItemId = 0;

    char temp[kStringLength];
    char navStr[kStringLength];

    // if (nw_CanSend())
    // {

    if (itemList[localInventory[i].itemID].itemType == kQuestType)
    {
        currentQuestSlot = useSlot;
        qu_GetQuestDescription(localInventory[i].itemID);
        return;
    }

    if (itemList[localInventory[i].itemID].useLocation == kRightHand) // armable in right hand
    {
        if (itemList[localInventory[i].itemID].twoHandItem) // disarm left hand for two handed item
            if (localLeftHand != 0)
            {
                localLeftHand = 0;
                // nw_SendArm(kLeftHand,0);
            }

        localRightHand = i;

        nw_SendArm(kRightHand, i);
    }

    if (itemList[localInventory[i].itemID].useLocation == kLeftHand) // armable in left hand
    {
        if (localRightHand != 0)
            if (itemList[localInventory[localRightHand].itemID].twoHandItem) // remove two handed item
            {
                localRightHand = 0;
                // nw_SendArm(kRightHand,0);
            }

        localLeftHand = i;

        nw_SendArm(kLeftHand, i);
    }

    if (itemList[localInventory[i].itemID].useLocation == kLegs) // armable on legs
    {
        if (localTorso != 0)
            if ((itemList[localInventory[localTorso].itemID].itemType == kMagicRobeType) || (itemList[localInventory[localTorso].itemID].itemType == kRobeType) || (itemList[localInventory[localTorso].itemID].itemType == kGMRobeType) || (itemList[localInventory[localTorso].itemID].itemType == kRoyalRobeType)) // remove robe
            {
                localTorso = 0;
                // nw_SendArm(kTorso,0);
            }

        localLegs = i;

        nw_SendArm(kLegs, i);
    }

    if (itemList[localInventory[i].itemID].useLocation == kTorso) // armable on torso
    {
        if ((itemList[localInventory[i].itemID].itemType == kMagicRobeType) || (itemList[localInventory[i].itemID].itemType == kRobeType) || (itemList[localInventory[i].itemID].itemType == kGMRobeType) || (itemList[localInventory[i].itemID].itemType == kRoyalRobeType))
            localLegs = 0;

        localTorso = i;

        nw_SendArm(kTorso, i);
    }

    if (itemList[localInventory[i].itemID].useLocation == kFeet) // armable on feet
    {
        localFeet = i;
        nw_SendArm(kFeet, i);
    }

    // Arm a ring
    if (itemList[localInventory[i].itemID].useLocation == kRightFinger) // armable on right finger
    {
        // Get current ring type
        ringItemId = localInventory[i].itemID;

        // Get current equipped rings
        if (localLeftFinger != 0)
        {
            leftRingItemId = localInventory[localLeftFinger].itemID;
        }

        if (localRightFinger != 0)
        {
            rightRingItemId = localInventory[localRightFinger].itemID;
        }

        // If both fingers have no rings, we can just do whatever
        if (localLeftFinger == 0 && localRightFinger == 0)
        {
            localRightFinger = i;
            nw_SendArm(kRightFinger, i);
        }
        // If the ring item is a ring of strength, we can only have one of those equipped
        else if (ringItemId == kRingOfStrength || ringItemId == kRingOfBruteStrength)
        {
            if (leftRingItemId == kRingOfStrength || leftRingItemId == kRingOfBruteStrength)
            {
                localLeftFinger = i;
                nw_SendArm(kLeftFinger, i);
            }
            else if (rightRingItemId == kRingOfStrength || rightRingItemId == kRingOfBruteStrength)
            {
                localRightFinger = i;
                nw_SendArm(kRightFinger, i);
            }
            else if (localRightFinger == 0)
            {
                localRightFinger = i;
                nw_SendArm(kRightFinger, i);
            }
            else if (localLeftFinger == 0)
            {
                localLeftFinger = i;
                nw_SendArm(kLeftFinger, i);
            }
            else
            {
                localRightFinger = i;
                nw_SendArm(kRightFinger, i);
            }
        }
        // If the ring is a ring of meditation, we can only have one of those equipped
        else if (ringItemId == kLesserMeditationRing || ringItemId == kMediumMeditationRing || ringItemId == kGreaterMeditationRing)
        {
            if (leftRingItemId == kLesserMeditationRing || leftRingItemId == kMediumMeditationRing || leftRingItemId == kGreaterMeditationRing)
            {
                localLeftFinger = i;
                nw_SendArm(kLeftFinger, i);
            }
            else if (rightRingItemId == kLesserMeditationRing || rightRingItemId == kMediumMeditationRing || rightRingItemId == kGreaterMeditationRing)
            {
                localRightFinger = i;
                nw_SendArm(kRightFinger, i);
            }
            else if (localRightFinger == 0)
            {
                localRightFinger = i;
                nw_SendArm(kRightFinger, i);
            }
            else if (localLeftFinger == 0)
            {
                localLeftFinger = i;
                nw_SendArm(kLeftFinger, i);
            }
            else
            {
                localRightFinger = i;
                nw_SendArm(kRightFinger, i);
            }
        }
        // If the ring is a protection ring, we can only have one of those equipped
        else if (ringItemId == k5ARRing || ringItemId == k10ARRing || ringItemId == k15ARRing)
        {
            if (leftRingItemId == k5ARRing || leftRingItemId == k10ARRing || leftRingItemId == k15ARRing)
            {
                localLeftFinger = i;
                nw_SendArm(kLeftFinger, i);
            }
            else if (rightRingItemId == k5ARRing || rightRingItemId == k10ARRing || rightRingItemId == k15ARRing)
            {
                localRightFinger = i;
                nw_SendArm(kRightFinger, i);
            }
            else if (localRightFinger == 0)
            {
                localRightFinger = i;
                nw_SendArm(kRightFinger, i);
            }
            else if (localLeftFinger == 0)
            {
                localLeftFinger = i;
                nw_SendArm(kLeftFinger, i);
            }
            else
            {
                localRightFinger = i;
                nw_SendArm(kRightFinger, i);
            }
        }
        // Stealth ring
        else if (ringItemId == kRingOfStealth || ringItemId == kRingOfShadows || ringItemId == kDiscretionRing)
        {
            if (leftRingItemId == kRingOfStealth || leftRingItemId == kRingOfShadows || leftRingItemId == kDiscretionRing)
            {
                localLeftFinger = i;
                nw_SendArm(kLeftFinger, i);
            }
            else if (rightRingItemId == kRingOfStealth || rightRingItemId == kRingOfShadows || rightRingItemId == kDiscretionRing)
            {
                localRightFinger = i;
                nw_SendArm(kRightFinger, i);
            }
            else if (localRightFinger == 0)
            {
                localRightFinger = i;
                nw_SendArm(kRightFinger, i);
            }
            else if (localLeftFinger == 0)
            {
                localLeftFinger = i;
                nw_SendArm(kLeftFinger, i);
            }
            else
            {
                localRightFinger = i;
                nw_SendArm(kRightFinger, i);
            }
        }
        // NORMAL CONTINUATION
        else if (localRightFinger == 0)
        {
            localRightFinger = i;
            nw_SendArm(kRightFinger, i);
        }
        else if (localLeftFinger == 0)
        {
            localLeftFinger = i;
            nw_SendArm(kLeftFinger, i);
        }
        else
        {
            localRightFinger = i;
            nw_SendArm(kRightFinger, i);
        }
    }

    if (itemList[localInventory[i].itemID].useLocation == kArms) // armable on arms
    {
        localArms = i;
        nw_SendArm(kArms, i);
    }

    if (itemList[localInventory[i].itemID].useLocation == kHead) // armable on head
    {
        localHead = i;
        nw_SendArm(kHead, i);
    }

    if (itemList[localInventory[i].itemID].useLocation == kNeck) // armable on neck
    {
        localNeck = i;
        nw_SendArm(kNeck, i);
    }

    if (itemList[localInventory[i].itemID].useLocation == kHands) // armable on shoulders
    {
        localHands = i;
        nw_SendArm(kHands, i);
    }

    if (itemList[localInventory[i].itemID].useLocation == kWaist) // armable on waist
    {
        localWaist = i;
        nw_SendArm(kWaist, i);
    }

    if (itemList[localInventory[i].itemID].useLocation == kMount) // mount
    {
        localMount = i;
        nw_SendArm(kMount, i);
    }

    if (localInventory[i].itemID == kOrbOfSeeing)
    {
        gr_AddText((char *)"Who do you want to locate?", false, true);
        playerAction = kLocate;
        strcpy(playerText, "");
    }

    if (localInventory[i].itemID == kSextant)
    {
        if ((playerRow > 1842) || (playerCol > 1842))
            gr_AddText((char *)"You are unable to determine your position.", false, true);
        else
        {
            strcpy(navStr, "");
            tb_IntegerToString((playerRow), temp);
            strcat(navStr, temp);
            strcat(navStr, " N by ");
            tb_IntegerToString((playerCol), temp);
            strcat(navStr, temp);
            strcat(navStr, " E");
            gr_AddText(navStr, false, true);
        }
    }

    // Dave^
    else if ((itemList[localInventory[i].itemID].itemType == kDyeType) || (itemList[localInventory[i].itemID].itemType == kCookedMeatType) || (itemList[localInventory[i].itemID].itemType == kCookedVegType)) // --------- eat food
        in_ConsumeInventorySlot(i);
    else if (itemList[localInventory[i].itemID].itemType == kBeverageType) // --------- drink beverage
        in_ConsumeInventorySlot(i);

    // Dave
    else if (itemList[localInventory[i].itemID].itemType == kBeverageType2) // --------- drink beverage
        in_ConsumeInventorySlot(i);

    else if (itemList[localInventory[i].itemID].itemType == kBeverageType3) // --------- drink water
        in_ConsumeInventorySlot(i);
    // Dave
    else if (itemList[localInventory[i].itemID].itemType == kBeverageType4) // --------- buckeye beer
        in_ConsumeInventorySlot(i);

    else if (itemList[localInventory[i].itemID].itemType == kBeverageType5) // --------- tea
        in_ConsumeInventorySlot(i);

    // Dave add 11-25-2012 kElixirType
    else if (itemList[localInventory[i].itemID].itemType == kElixirType1) // --------- Elixir
        in_ConsumeInventorySlot(i);
    else if (itemList[localInventory[i].itemID].itemType == kElixirType2) // ---------Elixir
        in_ConsumeInventorySlot(i);
    else if (itemList[localInventory[i].itemID].itemType == kElixirType3) // --------Elixir
        in_ConsumeInventorySlot(i);
    else if (itemList[localInventory[i].itemID].itemType == kElixirType4) // --------- Elixir
        in_ConsumeInventorySlot(i);
    else if (itemList[localInventory[i].itemID].itemType == kElixirType5) // --------- Elixir
        in_ConsumeInventorySlot(i);

    else if (itemList[localInventory[i].itemID].itemType == kPotionType) // --------- drink potion
    {
        in_ConsumeInventorySlot(i);
    }
    else
    {
        gr_RenderPlayerDisplay(true);
        gr_RenderCharacterDisplayWindow();

        if (itemList[localInventory[i].itemID].spell != 0) // Redraw skills window
        {
            gr_ResizeSkillsWindowToDisplayedSkills();
            gr_RenderSkillsWindow();
        }
    }

    // }
}
#endif
#ifdef _SERVER
// ----------------------------------------------------------------- //
int in_AddtoInventory(int i, int item, int count) // server
// ----------------------------------------------------------------- //
{
    int j;
    int maxCount;
    int realItem; // Etherite
    char text[kStringLength], temp[kStringLength];

    if ((item == 0) || (count == 0) || (i == 0))
        return (0);

    if (itemList[item].itemType == kPotionType)
        maxCount = kMaxPotionInventoryItemCount;
    else
        maxCount = kMaxInventoryItemCount;

    if (creature[i].playerIndex != 0)
        if (player[creature[i].playerIndex].dead)
            return (0);

    if (in_CanGroup(item) == false) // 018
    {
        if (itemDurabilitySettings[item].maxDurability == -1)
        {
            if (count > 255)
            {
                count = 255;
            }
        }
        else if (count > itemDurabilitySettings[item].maxDurability + itemDurabilitySettings[item].maxDurabilityGM + 1)
        {
            count = itemDurabilitySettings[item].maxDurability + itemDurabilitySettings[item].maxDurabilityGM + 1;
        }
    }

    if (item == kEtheriteWood || item == kEtheriteFerrite)
    {
        realItem = kEtherite;
        if (sk_GetSkillLevel(player[i].skill[kEnchanting].level) < 3)
            count = tb_Rnd(8, 12);
        else if (sk_GetSkillLevel(player[i].skill[kEnchanting].level) < 6)
            count = tb_Rnd(12, 17);
        else if (sk_GetSkillLevel(player[i].skill[kEnchanting].level) < 8)
            count = tb_Rnd(17, 22);
        else
            count = tb_Rnd(22, 30);
    }

    // Dave
    else if (item == kBlackEtherite)
    {
        realItem = kEtherite;
        if (sk_GetSkillLevel(player[i].skill[kEnchanting].level) < 3)
            count = tb_Rnd(12, 18);
        else if (sk_GetSkillLevel(player[i].skill[kEnchanting].level) < 6)
            count = tb_Rnd(18, 25);
        else if (sk_GetSkillLevel(player[i].skill[kEnchanting].level) < 8)
            count = tb_Rnd(25, 32);
        else
            count = tb_Rnd(32, 50);
    }
    else if (item == kJadeDustBox || item == kJadeDustPin || item == kJadeDustStatue || item == kJadeDustNecklace)
    {
        realItem = kJadeDust;
    }
    else
    {
        realItem = item;
    }

    if (in_CanGroup(realItem))
        for (j = 1; j < kMaxInventorySize; j++)
            if (creature[i].inventory[j].itemID == realItem)
            {
                int numberAdded = count;

                if (creature[i].inventory[j].itemCount + numberAdded > maxCount)
                    numberAdded = maxCount - creature[i].inventory[j].itemCount;

                creature[i].inventory[j].itemCount = creature[i].inventory[j].itemCount + numberAdded;

                return (numberAdded);
            }

    if (count > maxCount)
    {
        count = maxCount;
        // fi_WriteToErrorLog("Add to Inv Out of Range");   // beta debug
    }

    for (j = 1; j < kMaxInventorySize; j++)
    {
        if (creature[i].inventory[j].itemID == 0)
        {
            creature[i].inventory[j].itemID = realItem;
            creature[i].inventory[j].itemCount = count;

            return (count);
        }
    }

    return (0);
}

#endif

#ifdef _SERVER
// ----------------------------------------------------------------- //
int in_CanAddtoInventory(int i, int item, int count) // server
// ----------------------------------------------------------------- //

{
    int j;
    int maxCount;
    int realItem; // Etherite

    if ((item == 0) || (count == 0) || (i == 0))
        return (0);

    if (itemList[item].itemType == kPotionType)
        maxCount = kMaxPotionInventoryItemCount;
    else
        maxCount = kMaxInventoryItemCount;

    if (creature[i].playerIndex != 0)
        if (player[creature[i].playerIndex].dead)
            return (0);

    if (in_CanGroup(item) == false) // 018
        if (count > 255)
            count = 255;

    if (item == kEtheriteWood || item == kEtheriteFerrite)
    {
        realItem = kEtherite;
        if (sk_GetSkillLevel(player[i].skill[kEnchanting].level) < 3)
            count = tb_Rnd(8, 12);
        else if (sk_GetSkillLevel(player[i].skill[kEnchanting].level) < 6)
            count = tb_Rnd(12, 17);
        else if (sk_GetSkillLevel(player[i].skill[kEnchanting].level) < 8)
            count = tb_Rnd(17, 22);
        else
            count = tb_Rnd(22, 30);
    }

    // Dave
    else if (item == kBlackEtherite)
    {
        realItem = kEtherite;
        if (sk_GetSkillLevel(player[i].skill[kEnchanting].level) < 3)
            count = tb_Rnd(12, 18);
        else if (sk_GetSkillLevel(player[i].skill[kEnchanting].level) < 6)
            count = tb_Rnd(18, 25);
        else if (sk_GetSkillLevel(player[i].skill[kEnchanting].level) < 8)
            count = tb_Rnd(25, 32);
        else
            count = tb_Rnd(32, 50);
    }
    else if (item == kJadeDustBox || item == kJadeDustPin || item == kJadeDustStatue || item == kJadeDustNecklace)
    {
        realItem = kJadeDust;
    }
    else
    {
        realItem = item;
    }

    if (in_CanGroup(realItem))
        for (j = 1; j < kMaxInventorySize; j++)
            if (creature[i].inventory[j].itemID == realItem)
            {
                int numberAdded = count;

                if (creature[i].inventory[j].itemCount + numberAdded > maxCount)
                    numberAdded = maxCount - creature[i].inventory[j].itemCount;

                // creature[i].inventory[j].itemCount=creature[i].inventory[j].itemCount+numberAdded;

                return (j);
            }

    if (count > maxCount)
    {
        count = maxCount;
        // fi_WriteToErrorLog("Add to Inv Out of Range");   // beta debug
    }

    for (j = 1; j < kMaxInventorySize; j++)
        if (creature[i].inventory[j].itemID == 0)
        {
            count = j;
            // creature[i].inventory[j].itemID          =   realItem;
            // creature[i].inventory[j].itemCount   =   count;

            return (count);
        }

    return (0);
}

#endif

#ifdef _SERVER
// ----------------------------------------------------------------- //
void in_RemoveFromInventorySlot(int i, int slot, int count) // server
// ----------------------------------------------------------------- //

{

    if (slot >= kMaxInventorySize)
        return;

    if ((creature[i].inventory[slot].itemID == 0) || (creature[i].inventory[slot].itemCount == 0)) // 018
        return;

    if (in_CanGroup(creature[i].inventory[slot].itemID))
    {
        if (creature[i].inventory[slot].itemCount < count)
            creature[i].inventory[slot].itemCount = 0;
        else
            creature[i].inventory[slot].itemCount = creature[i].inventory[slot].itemCount - count;

        if (creature[i].inventory[slot].itemCount == 0)
            creature[i].inventory[slot].itemID = 0;
    }
    else
    {
        creature[i].inventory[slot].itemID = 0;
        creature[i].inventory[slot].itemCount = 0;
    }
}

#endif

#ifdef _SERVER
// ----------------------------------------------------------------- //
UInt32 in_AddGoldtoInventory(int i, UInt32 gold) // server
// ----------------------------------------------------------------- //

{
    int gold1;
    int gold2;
    UInt32 added = gold;

    if (i == 0)
        return (0);

    if (creature[i].playerIndex != 0)
        if (player[creature[i].playerIndex].dead)
            return (0);

    if (creature[i].id == 0)
    {
        fi_WriteToErrorLog("Uninitialized creature in in_AddGoldtoInventory");
        return (0);
    }

    if ((gold + in_GetGoldTotal(creature[i].inventory[0].itemID, creature[i].inventory[0].itemCount)) > kMaxGold)
        added = kMaxGold - in_GetGoldTotal(creature[i].inventory[0].itemID, creature[i].inventory[0].itemCount);

    gold = added + in_GetGoldTotal(creature[i].inventory[0].itemID, creature[i].inventory[0].itemCount);

    in_SetGoldTotal(gold, &gold1, &gold2);

    creature[i].inventory[0].itemID = gold1;

    creature[i].inventory[0].itemCount = gold2;

    return (added);
}

#endif

#ifdef _SERVER
// ----------------------------------------------------------------- //
void in_PickUp(int i) // server
// ----------------------------------------------------------------- //

{
    int j;
    int moveCount;
    TBoolean emptied = true;
    int theContainer;
    UInt32 gold;
    UInt32 goldAdded;
    int gold1;
    int gold2;
    TBoolean addedItems = false;

    if (player[i].creatureIndex == 0)
    {
        fi_WriteToErrorLog("Zero creature index in in_PickUp");
        return;
    }

    if (creature[player[i].creatureIndex].row < 0)
    {
        fi_WriteToErrorLog("row<0 in in_PickUp");
        return;
    }

    if (creature[player[i].creatureIndex].row >= kMapWidth)
    {
        fi_WriteToErrorLog("row>kMapWidth in in_PickUp");
        return;
    }

    if (creature[player[i].creatureIndex].col < 0)
    {
        fi_WriteToErrorLog("col<0 in in_PickUp");
        return;
    }

    if (creature[player[i].creatureIndex].col >= kMapHeight)
    {
        fi_WriteToErrorLog("col>kMapWidth in in_PickUp");
        return;
    }

    theContainer = containerMap[creature[player[i].creatureIndex].row][creature[player[i].creatureIndex].col];

    if (theContainer == 0)
        return;

    if ((containerTrap[theContainer] > 0) && (strcmp(containerTrapName[theContainer], player[i].playerNameLC) != 0))
    {
        cr_AddSound(player[i].creatureIndex, kExplosionSnd);
        fx_CreatureServerFX(player[i].creatureIndex, player[i].creatureIndex, kLightExplosion, (2 * 60), 0);

        if (creature[player[i].creatureIndex].hitPoints <= (containerTrap[theContainer] * 5))
        {
            creature[player[i].creatureIndex].hitPoints = 0;
            cr_setDieTime(player[i].creatureIndex, (TickCount() + 120));
            containerTrap[theContainer] = 0;
            player[i].sendStatsRefresh = true;
            return;
        }

        creature[player[i].creatureIndex].hitPoints = creature[player[i].creatureIndex].hitPoints - (containerTrap[theContainer] * 5);

        containerTrap[theContainer] = 0;
        player[i].sendStatsRefresh = true;
        return;
    }

    if ((containerMagicTrap[theContainer] > 0) && (strcmp(containerMagicTrapName[theContainer], player[i].playerNameLC) != 0))
    {
        cr_AddSound(player[i].creatureIndex, kExplosionSnd);
        fx_CreatureServerFX(player[i].creatureIndex, player[i].creatureIndex, kLightExplosion, (2 * 60), 0);

        if (creature[player[i].creatureIndex].hitPoints <= (containerMagicTrap[theContainer] * 5))
        {
            creature[player[i].creatureIndex].hitPoints = 0;
            cr_setDieTime(player[i].creatureIndex, (TickCount() + 120));
            containerMagicTrap[theContainer] = 0;
            player[i].sendStatsRefresh = true;
            return;
        }

        creature[player[i].creatureIndex].hitPoints = creature[player[i].creatureIndex].hitPoints - (containerMagicTrap[theContainer] * 5);

        containerMagicTrap[theContainer] = 0;
        player[i].sendStatsRefresh = true;
        return;
    }

    gold = in_GetGoldTotal(container[theContainer][0].itemID, container[theContainer][0].itemCount);

    if (gold > 0)
    {
        goldAdded = in_AddGoldtoInventory(player[i].creatureIndex, gold);

        if (goldAdded > 0)
        {
            in_SetGoldTotal(goldAdded, &gold1, &gold2);
            nw_SendGoldAdd(i, kTakeItem, 0, gold1, gold2); // version 0.1.2
            addedItems = true;
            gold = gold - goldAdded;
            in_SetGoldTotal(gold, &gold1, &gold2);
            container[theContainer][0].itemID = gold1;
            container[theContainer][0].itemCount = gold2;
        }
    }

    for (j = 1; j < kMaxInventorySize; j++)
        if (container[theContainer][j].itemID != 0)
        {
            moveCount = in_AddtoInventory(player[i].creatureIndex, container[theContainer][j].itemID, container[theContainer][j].itemCount);

            if (moveCount > 0)
            {
                nw_SendInventoryAdd(i, container[theContainer][j].itemID, moveCount, kTakeItem, 0); // version 0.1.2
                addedItems = true;
                container[theContainer][j].itemCount = container[theContainer][j].itemCount - moveCount;

                if (container[theContainer][j].itemCount > 0)
                    emptied = false;
                else
                    container[theContainer][j].itemID = 0;
            }
            else
                emptied = false;
        }

    if (containerID[theContainer] == 30)
        emptied = false;

    if ((emptied) && (!containerIsCorpse[containerID[theContainer]]))
    {
        if (containerID[theContainer] == 55)
            fireDungeonTreasureToSpawn++;

        if (containerID[theContainer] == 27)
            dungeonTreasureToSpawn++;

        if (containerID[theContainer] == 28)
            sewerTreasureToSpawn++;

        if (containerID[theContainer] == 29)
            lizardTreasureToSpawn++;

        if (containerID[theContainer] == 32)
            iceTreasureToSpawn++;

        in_ClearContainer(theContainer);
    }
    else if ((emptied) && (containerGM[theContainer]))
    {
        containerDecayTime[theContainer] = TickCount() + (1 * 3600);
    }
}

#endif

#ifdef _SERVER
// ----------------------------------------------------------------- //
TBoolean in_ContainerLocked(int c) // server
// ----------------------------------------------------------------- //

{
    int theContainer;
    // int         j;

    theContainer = containerMap[creature[c].row][creature[c].col];

    if (theContainer == 0)
        return (false);

    if (containerLock[theContainer] > 0)
        return (true);

    if (containerMagicLock[theContainer] > 0)
        return (true);

    return (false);
}

// ----------------------------------------------------------------- //
TBoolean in_ContainerTrapped(int c) // server
// ----------------------------------------------------------------- //

{
    int theContainer;
    // int         j;

    theContainer = containerMap[creature[c].row][creature[c].col];

    if (theContainer == 0)
        return (false);

    if (containerTrap[theContainer] > 0)
        return (true);

    if (containerMagicTrap[theContainer] > 0)
        return (true);

    return (false);
}

#endif

#ifdef _SERVER
// ----------------------------------------------------------------- //
void in_PickUpFromList(int i, int item, int count) // server
// ----------------------------------------------------------------- //

{
    int j;
    int moveCount;
    TBoolean emptied = true;
    int theContainer;
    UInt32 gold;
    UInt32 goldAdded;
    int gold1;
    int gold2;

    if (player[i].creatureIndex == 0)
    {
        fi_WriteToErrorLog("Zero creature index in in_PickUpFromList");
        return;
    }

    if (creature[player[i].creatureIndex].row < 0)
    {
        fi_WriteToErrorLog("row<0 in in_PickUpFromList");
        return;
    }

    if (creature[player[i].creatureIndex].row >= kMapWidth)
    {
        fi_WriteToErrorLog("row>kMapWidth in in_PickUpFromList");
        return;
    }

    if (creature[player[i].creatureIndex].col < 0)
    {
        fi_WriteToErrorLog("col<0 in in_PickUpFromList");
        return;
    }

    if (creature[player[i].creatureIndex].col >= kMapHeight)
    {
        fi_WriteToErrorLog("col>kMapWidth in in_PickUpFromList");
        return;
    }

    theContainer = containerMap[creature[player[i].creatureIndex].row][creature[player[i].creatureIndex].col];

    if (theContainer == 0)
        return;

    if (item == 0)
    {
        gold = in_GetGoldTotal(container[theContainer][0].itemID, container[theContainer][0].itemCount); // add to carbon 11/27

        if (count > gold)
            count = gold;

        if (count > 0)
        {
            goldAdded = in_AddGoldtoInventory(player[i].creatureIndex, count);

            if (goldAdded > 0)
            {
                in_SetGoldTotal(goldAdded, &gold1, &gold2);
                nw_SendGoldAdd(i, kTakeItem, 0, gold1, gold2);
                gold = gold - goldAdded;
                in_SetGoldTotal(gold, &gold1, &gold2);
                container[theContainer][0].itemID = gold1;
                container[theContainer][0].itemCount = gold2;
            }
        }
    }
    else
    {
        for (j = 1; j < kMaxInventorySize; j++)
            if ((container[theContainer][j].itemID != 0) && (item == j))
            {
                if (in_CanGroup(container[theContainer][j].itemID))
                {
                    if (count > container[theContainer][j].itemCount) // 018
                    {
                        fi_WriteToErrorLog("Pick Up Count Error"); // beta debug
                        count = container[theContainer][j].itemCount;
                    }

                    moveCount = in_AddtoInventory(player[i].creatureIndex, container[theContainer][j].itemID, count);
                }
                else
                    moveCount = in_AddtoInventory(player[i].creatureIndex, container[theContainer][j].itemID, container[theContainer][j].itemCount);

                if (moveCount > 0)
                {
                    if (in_CanGroup(container[theContainer][j].itemID))
                    {
                        nw_SendInventoryAdd(i, container[theContainer][j].itemID, moveCount, kTakeItem, 0);
                        container[theContainer][j].itemCount = container[theContainer][j].itemCount - moveCount;

                        if (container[theContainer][j].itemCount == 0)
                            container[theContainer][j].itemID = 0;
                    }
                    else
                    {
                        nw_SendInventoryAdd(i, container[theContainer][j].itemID, container[theContainer][j].itemCount, kTakeItem, 0);
                        container[theContainer][j].itemCount = 0;
                        container[theContainer][j].itemID = 0;
                    }
                }

                break;
            }
    }

    emptied = true;

    for (j = 0; j < kMaxInventorySize; j++)
        if ((container[theContainer][j].itemID != 0) || (container[theContainer][j].itemCount != 0))
            emptied = false;

    if (containerID[theContainer] == 30)
        emptied = false;

    if ((emptied) && (!containerIsCorpse[containerID[theContainer]]))
    {
        if (containerID[theContainer] == 55)
            fireDungeonTreasureToSpawn++;

        if (containerID[theContainer] == 27)
            dungeonTreasureToSpawn++;

        if (containerID[theContainer] == 28)
            sewerTreasureToSpawn++;

        if (containerID[theContainer] == 29)
            lizardTreasureToSpawn++;

        if (containerID[theContainer] == 32)
            iceTreasureToSpawn++;

        in_ClearContainer(theContainer);
    }
    else if ((emptied) && (containerGM[theContainer]))
    {
        containerDecayTime[theContainer] = TickCount() + (1 * 3600);
    }
}

#endif

#ifdef _SERVER
// ----------------------------------------------------------------- //
void in_PickUpFromBank(int i, int item, int count) // server
// ----------------------------------------------------------------- //

{
    int j;
    int moveCount;
    UInt32 gold;
    UInt32 goldAdded;
    int gold1;
    int gold2;

    if (player[i].creatureIndex == 0)
    {
        fi_WriteToErrorLog("Zero creature index in in_PickUpFromBank");
        return;
    }

    // Match deposits and bank contents. The player may have moved away
    // since opening the bank window, before this withdrawal was processed.
    if (sh_GetShopID(i) != kBank)
        return;

    if (item == 0)
    {
        gold = in_GetGoldTotal(player[i].bank[0].itemID, player[i].bank[0].itemCount);

        if (count > gold)
            count = gold; // version 0.1.1

        if (gold > 0)
        {
            goldAdded = in_AddGoldtoInventory(player[i].creatureIndex, count);

            if (goldAdded > 0)
            {
                in_SetGoldTotal(goldAdded, &gold1, &gold2);
                nw_SendGoldAdd(i, kWithdrawItem, 0, gold1, gold2);
                gold = gold - goldAdded;
                in_SetGoldTotal(gold, &gold1, &gold2);
                player[i].bank[0].itemID = gold1;
                player[i].bank[0].itemCount = gold2;
            }
        }
    }
    else
    {
        for (j = 1; j < kMaxInventorySize; j++)
            if ((player[i].bank[j].itemID != 0) && (item == j))
            {

                if (in_CanGroup(player[i].bank[j].itemID))
                {
                    if (count > player[i].bank[j].itemCount) // 018
                    {
                        fi_WriteToErrorLog("Bank Count Error"); // beta debug
                        count = player[i].bank[j].itemCount;
                    }

                    moveCount = in_AddtoInventory(player[i].creatureIndex, player[i].bank[j].itemID, count);
                }
                else
                    moveCount = in_AddtoInventory(player[i].creatureIndex, player[i].bank[j].itemID, player[i].bank[j].itemCount);

                if (moveCount > 0)
                {
                    if (in_CanGroup(player[i].bank[j].itemID))
                    {
                        nw_SendInventoryAdd(i, player[i].bank[j].itemID, moveCount, kWithdrawItem, 0);
                        player[i].bank[j].itemCount = player[i].bank[j].itemCount - moveCount;

                        if (player[i].bank[j].itemCount == 0)
                            player[i].bank[j].itemID = 0;
                    }
                    else
                    {
                        nw_SendInventoryAdd(i, player[i].bank[j].itemID, player[i].bank[j].itemCount, kWithdrawItem, 0);
                        player[i].bank[j].itemCount = 0;
                        player[i].bank[j].itemID = 0;
                    }
                }

                break;
            }
    }
}

#endif

#ifdef _SERVER
// ----------------------------------------------------------------- //
void in_BuyFromList(int i, int item, int count) // server
// ----------------------------------------------------------------- //
{
    int j;
    int moveCount;
    int trader;
    UInt32 gold;
    UInt32 goldRemoved;
    int gold1;
    int gold2;
    int theShop;
    int value;

    if (player[i].creatureIndex == 0)
    {
        fi_WriteToErrorLog("Zero creature index in in_BuyFromList");
        return;
    }

    theShop = sh_GetShopID(i);

    if (theShop == 0)
        return;

    for (j = 0; j < kMaxInventorySize; j++)
        if ((shop[theShop][j].itemID != 0) && (item == j))
        {

            gold = in_GetGoldTotal(creature[player[i].creatureIndex].inventory[0].itemID, creature[player[i].creatureIndex].inventory[0].itemCount);

            if (shop[theShop][j].cost > gold)
            {
                nw_SendDisplayMessage(i, kNotEnoughGold);
                return;
            }

            if (in_CanGroup(shop[theShop][j].itemID))
                while ((shop[theShop][j].cost * count) > gold)
                {
                    count--;

                    if (count <= 0)
                    {
                        nw_SendDisplayMessage(i, kNotEnoughGold);
                        return;
                    }
                }

            if (itemList[shop[theShop][j].itemID].itemType == kSpellType) // Bought a spell from trader
            {
                trader = sh_GetTrader(i);
                moveCount = 1;

                if (trader == 0)
                    return;

                sk_CastSpellOnCreature(trader, i, shop[theShop][j].itemID, -1, false, &value);
            }
            else
            {
                if (!in_CanGroup(shop[theShop][j].itemID)) // make sure item is in good condition
                    count = 127;

                moveCount = in_AddtoInventory(player[i].creatureIndex, shop[theShop][j].itemID, count);

                if (moveCount > 0)
                {
                    nw_SendInventoryAdd(i, shop[theShop][j].itemID, moveCount, kBoughtItem, 0);
                }
            }

            break;
        }

    gold = in_GetGoldTotal(creature[player[i].creatureIndex].inventory[0].itemID, creature[player[i].creatureIndex].inventory[0].itemCount);

    if (!in_CanGroup(shop[theShop][j].itemID))
        moveCount = 1;

    goldRemoved = shop[theShop][j].cost * moveCount;

    if (goldRemoved > gold)
        goldRemoved = gold;

    if (goldRemoved > 0)
    {
        nw_SendGoldRemove(i, kPaid, goldRemoved, 0);
        gold = gold - goldRemoved;
        in_SetGoldTotal(gold, &gold1, &gold2);
        creature[player[i].creatureIndex].inventory[0].itemID = gold1;
        creature[player[i].creatureIndex].inventory[0].itemCount = gold2;
    }
}

#endif

#ifdef _SERVER
// ----------------------------------------------------------------- //
void in_ClearContainer(int i) // server
// ----------------------------------------------------------------- //

{
    int j;
    int reagentType;

    if ((i < 0) || (i >= kMaxContainers))
    {
        fi_WriteToErrorLog("Out of range in in_ClearContainer");
        return;
    }

    if (containerEmpty[i] == false)
        currentNumberOfContainers--;

    for (j = 0; j < kMaxInventorySize; j++)
    {
        container[i][j].itemID = 0;
        container[i][j].itemCount = 0;
    }

    containerID[i] = 0;
    containerEmpty[i] = true;
    containerDecayTime[i] = 0;

    if ((containerRow[i] >= 0) && (containerRow[i] <= kMapWidth) && (containerCol[i] >= 0) && (containerCol[i] < kMapHeight))
    {
        containerMap[containerRow[i]][containerCol[i]] = 0;
    }

    rs_ClearSpawnResourceContainer(i);

    containerSpawnType[i] = 0;
    containerRow[i] = 0;
    containerCol[i] = 0;
    containerHidden[i] = 0;
    containerLock[i] = 0;
    containerTrap[i] = 0;
    containerMagicLock[i] = 0;
    containerMagicTrap[i] = 0;
    containerGM[i] = false;

    strcpy(containerName[i], "");
    strcpy(containerGift[i], "");
    strcpy(containerTrapName[i], "");
    strcpy(containerMagicTrapName[i], "");
}

#endif

#ifdef _SERVER
// ----------------------------------------------------------------- //
void in_ClearTracks(int i) // server
// ----------------------------------------------------------------- //

{
    // int              j;

    if ((i < 0) || (i >= kMaxTracks))
    {
        fi_WriteToErrorLog("Out of range in in_ClearTracks");
        return;
    }

    if ((tracksRow[i] >= 0) && (tracksRow[i] <= kMapWidth) && (tracksCol[i] >= 0) && (tracksCol[i] < kMapHeight))
    {
        tracksMap[tracksRow[i]][tracksCol[i]] = 0;
        tracksRow[i] = 0;
        tracksCol[i] = 0;
        tracksID[i] = 0;
        tracksDecayTime[i] = 0;
        strcpy(tracksNote[i], "");
        strcpy(tracksGift[i], "");
        currentNumberOfTracks--;
    }
}

#endif

#ifdef _SERVER
// ----------------------------------------------------------------- //
void in_ItemDestroyed(int i, int count) // server
// ----------------------------------------------------------------- //

{

    if ((i < 0) || (i >= kMaxItems))
    {
        fi_WriteToErrorLog("Out of range in in_ItemDestroyed");
        return;
    }

    if (in_CanGroup(i))
        itemList[i].currentCount = itemList[i].currentCount - count;
    else
        itemList[i].currentCount = itemList[i].currentCount--;

    if (itemList[i].currentCount < 0)
        itemList[i].currentCount = 0;
}

#endif

#ifdef _SERVER
// ----------------------------------------------------------------- //
void in_CheckContainerDecay(void) // server
// ----------------------------------------------------------------- //

{
    int i;
    int j;
    unsigned int currentTime = TickCount();
    int r;
    int c;
    int rare;
    int breakout = 0;
    int numItems = 0;
    int itemFound = 0;

    // char             debugStr[kStringLength];
    // char             debugStr2[kStringLength];

#ifdef _FUNCTIONTRACEDEBUGGING
    fi_WriteToErrorLog("in_CheckContainerDecay Entry");
#endif

    for (i = 1; i < kMaxContainers; i++)
        if (containerEmpty[i] == false)
            if ((currentTime > containerDecayTime[i]) && (containerDecayTime[i] != 0) && (containerID[i] != 30)) // permanent chest
            {
                // gs questionable 2/26/03 //  nw_GetMessages();
                if (creatureMap[containerRow[i]][containerCol[i]] == 0)
                {
                    numItems = 0;
                    itemFound = 0;

                    for (j = 0; j < kMaxInventorySize; j++)
                        if (container[i][j].itemID != 0)
                        {
                            numItems++;
                            itemFound = container[i][j].itemID;

                            if (itemList[container[i][j].itemID].desiredCount > 0)
                                in_ItemDestroyed(container[i][j].itemID, container[i][j].itemCount);
                        }

                    if (numItems == 1)
                        if (itemFound == kBrackenSeed)
                            if (canWalkOn[map[containerRow[i]][containerCol[i]]])
                                cr_SpawnCreature(kBracken, containerRow[i], containerCol[i]);

                    in_ClearContainer(i);

                    // qu_SpawnQuest();
                }
                else
                    containerDecayTime[i] = currentTime + 3600;
            }

    for (i = 1; i < kMaxTracks; i++)
        if (currentTime > tracksDecayTime[i] && tracksDecayTime[i] != 0)
            in_ClearTracks(i);

    if (currentTime > treasureSpawnTime)
    {
        fi_SpawnChests();
        treasureSpawnTime = currentTime + (tb_Rnd((3600 * 30), (3600 * 180))); // treasureSpawnTime=currentTime+(3600*20);
    }

#ifdef _FUNCTIONTRACEDEBUGGING
    fi_WriteToErrorLog("in_CheckContainerDecay Exit");

#endif
    return;

    breakout = 0;

    if (fireDungeonTreasureToSpawn > 0)
        if (currentTime > treasureSpawnTime)
        {
            while (fireDungeonTreasureToSpawn > 0) // spawn chests in volcano
            {
                // gs questionable 2/26/03 //  nw_GetMessages();
                breakout++;

                if (breakout > 1000)
                    break;

                if (tb_Rnd(0, 100) < 60) // Volcano first floor
                {
                    r = tb_Rnd(224, 238);
                    c = tb_Rnd(1897, 1953);

                    if ((canWalkOn[map[r][c]]) && (doorway[map[r][c]] == false) && (containerMap[r][c] == 0)) // update
                    {
                        fireDungeonTreasureToSpawn--;
                        in_DropGold(55, tb_Rnd(15, 60), r, c, 0, false, (char *)"");

                        if (tb_Rnd(1, 5) == 1)
                            in_DropItem(0, 55, qu_GetQuestForSpawn(), 1, r, c, 0, false, (char *)"");

                        if (tb_Rnd(1, 50) == 1)
                            in_DropItem(0, 55, kLoafOfBread, 1, r, c, 0, false, (char *)"");

                        if (tb_Rnd(1, 100) == 1)
                            in_DropItem(0, 55, kCrystalRing, 1, r, c, 0, false, (char *)"");

                        if (tb_Rnd(1, 100) == 1)
                            in_DropItem(0, 55, kPlatinumRing, 1, r, c, 0, false, (char *)"");

                        if (tb_Rnd(1, 100) == 1)
                            in_DropItem(0, 55, kGoldRing, 1, r, c, 0, false, (char *)"");

                        if (tb_Rnd(1, 100) == 1)
                            in_DropItem(0, 55, kSilverRing, 1, r, c, 0, false, (char *)"");

                        if (tb_Rnd(1, 100) == 1)
                            in_DropItem(0, 55, kRedDye, 1, r, c, 0, false, (char *)"");

                        if (tb_Rnd(1, 100) == 1)
                            in_DropItem(0, 55, kDiamond, 1, r, c, 0, false, (char *)"");

                        if (tb_Rnd(1, 100) == 1)
                            in_DropItem(0, 55, kRuby, 1, r, c, 0, false, (char *)"");

                        if (tb_Rnd(1, 50) == 1)
                            in_DropItem(0, 55, kPoisonGland, 1, r, c, 0, false, (char *)"");

                        if (tb_Rnd(1, 500) == 1)
                            in_DropItem(0, 55, kBlackOpenPlateHelmet, 127, r, c, 0, false, (char *)"");

                        if (tb_Rnd(1, 500) == 1)
                            in_DropItem(0, 55, kBlackBreastPlate, 127, r, c, 0, false, (char *)"");

                        if (tb_Rnd(1, 500) == 1)
                            in_DropItem(0, 55, kBlackLegsPlate, 127, r, c, 0, false, (char *)"");

                        if (tb_Rnd(1, 500) == 1)
                            in_DropItem(0, 55, kBlackPlateArms, 127, r, c, 0, false, (char *)"");

                        if (tb_Rnd(1, 500) == 1)
                            in_DropItem(0, 55, kBlackPlateGauntlets, 127, r, c, 0, false, (char *)"");

                        if (tb_Rnd(1, 500) == 1)
                            in_DropItem(0, 55, kBlackSlottedPlateHelmet, 127, r, c, 0, false, (char *)"");

                        if (tb_Rnd(1, 500) == 1)
                            in_DropItem(0, 55, kBlackClosedPlateHelmet, 127, r, c, 0, false, (char *)"");

                        if (tb_Rnd(1, 500) == 1)
                            in_DropItem(0, 55, kBlackVikingHelmet, 127, r, c, 0, false, (char *)"");

                        if (tb_Rnd(1, 300) == 1)
                            in_DropItem(0, 55, kDragonTooth, tb_Rnd(1, 5), r, c, 0, false, (char *)""); // put in carbon 11/24

                        if (tb_Rnd(1, 300) == 1)
                        {
                            rare = it_GetRare(0);

                            if (rare > 0) {
                                if (in_CanGroup(rare))
                                    in_DropItem(0, 55, rare, 1, r, c, 0, false, (char *)"");
                                else
                                    in_DropItem(0, 55, rare, 127, r, c, 0, false, (char *)"");
                            }
                        }

                        if (tb_Rnd(1, 2) == 1)
                            in_DropItem(0, 55, kLock, 1, r, c, tb_Rnd(2, 4), false, (char *)"");
                        else
                            in_DropItem(0, 55, kLock, 1, r, c, tb_Rnd(3, 7), false, (char *)"");

                        if (tb_Rnd(1, 50) == 1) {
                            if (tb_Rnd(1, 10) < 10)
                                (0, 55, kTrap, 1, r, c, tb_Rnd(1, 30), false, "");
                            else
                                in_DropItem(0, 55, kTrap, 1, r, c, tb_Rnd(1, 99), false, (char *)"");
                        }
                    }
                }
                else // Volcano second floor
                {
                    r = tb_Rnd(106, 109);
                    c = tb_Rnd(1924, 1957);

                    if ((canWalkOn[map[r][c]]) && (doorway[map[r][c]] == false) && (containerMap[r][c] == 0)) // update
                    {
                        fireDungeonTreasureToSpawn--;
                        in_DropGold(55, tb_Rnd(15, 60), r, c, 0, false, (char *)"");

                        if (tb_Rnd(1, 5) == 1)
                            in_DropItem(0, 55, qu_GetQuestForSpawn(), 1, r, c, 0, false, (char *)"");

                        if (tb_Rnd(1, 50) == 1)
                            in_DropItem(0, 55, kLoafOfBread, 1, r, c, 0, false, (char *)"");

                        if (tb_Rnd(1, 100) == 1)
                            in_DropItem(0, 55, kCrystalRing, 1, r, c, 0, false, (char *)"");

                        if (tb_Rnd(1, 100) == 1)
                            in_DropItem(0, 55, kPlatinumRing, 1, r, c, 0, false, (char *)"");

                        if (tb_Rnd(1, 100) == 1)
                            in_DropItem(0, 55, kGoldRing, 1, r, c, 0, false, (char *)"");

                        if (tb_Rnd(1, 100) == 1)
                            in_DropItem(0, 55, kSilverRing, 1, r, c, 0, false, (char *)"");

                        if (tb_Rnd(1, 100) == 1)
                            in_DropItem(0, 55, kRedDye, 1, r, c, 0, false, (char *)"");

                        if (tb_Rnd(1, 100) == 1)
                            in_DropItem(0, 55, kDiamond, 1, r, c, 0, false, (char *)"");

                        if (tb_Rnd(1, 100) == 1)
                            in_DropItem(0, 55, kRuby, 1, r, c, 0, false, (char *)"");

                        if (tb_Rnd(1, 50) == 1)
                            in_DropItem(0, 55, kPoisonGland, 1, r, c, 0, false, (char *)"");

                        if (tb_Rnd(1, 300) == 1)
                            in_DropItem(0, 55, kBlackOpenPlateHelmet, 127, r, c, 0, false, (char *)"");

                        if (tb_Rnd(1, 300) == 1)
                            in_DropItem(0, 55, kBlackBreastPlate, 127, r, c, 0, false, (char *)"");

                        if (tb_Rnd(1, 300) == 1)
                            in_DropItem(0, 55, kBlackLegsPlate, 127, r, c, 0, false, (char *)"");

                        if (tb_Rnd(1, 300) == 1)
                            in_DropItem(0, 55, kBlackPlateArms, 127, r, c, 0, false, (char *)"");

                        if (tb_Rnd(1, 300) == 1)
                            in_DropItem(0, 55, kBlackPlateGauntlets, 127, r, c, 0, false, (char *)"");

                        if (tb_Rnd(1, 300) == 1)
                            in_DropItem(0, 55, kBlackSlottedPlateHelmet, 127, r, c, 0, false, (char *)"");

                        if (tb_Rnd(1, 300) == 1)
                            in_DropItem(0, 55, kBlackClosedPlateHelmet, 127, r, c, 0, false, (char *)"");

                        if (tb_Rnd(1, 300) == 1)
                            in_DropItem(0, 55, kBlackVikingHelmet, 127, r, c, 0, false, (char *)"");

                        if (tb_Rnd(1, 200) == 1)
                            in_DropItem(0, 55, kDragonTooth, tb_Rnd(1, 5), r, c, 0, false, (char *)""); // put in carbon 11/24

                        if (tb_Rnd(1, 200) == 1)
                        {
                            rare = it_GetRare(0);

                            if (rare > 0) {
                                if (in_CanGroup(rare))
                                    in_DropItem(0, 55, rare, 1, r, c, 0, false, (char *)"");
                                else
                                    in_DropItem(0, 55, rare, 127, r, c, 0, false, (char *)"");
                            }
                        }

                        if (tb_Rnd(1, 2) == 1)
                            in_DropItem(0, 55, kLock, 1, r, c, tb_Rnd(4, 6), false, (char *)"");
                        else
                            in_DropItem(0, 55, kLock, 1, r, c, tb_Rnd(5, 7), false, (char *)"");

                        if (tb_Rnd(1, 50) == 1) {
                            if (tb_Rnd(1, 10) < 10)
                                in_DropItem(0, 55, kTrap, 1, r, c, tb_Rnd(3, 30), false, (char *)"");
                            else
                                in_DropItem(0, 55, kTrap, 1, r, c, tb_Rnd(5, 99), false, (char *)"");
                        }
                    }
                }
            }
        }

    breakout = 0;

    if (dungeonTreasureToSpawn > 0)
        if (currentTime > treasureSpawnTime)
        {
            while (dungeonTreasureToSpawn > 0) // spawn chests in dungeon
            {
                // gs questionable 2/26/03 //  nw_GetMessages();
                breakout++;

                if (breakout > 1000)
                    break;

                r = tb_Rnd(42, 90);

                c = tb_Rnd(54, 227);

                if ((canWalkOn[map[r][c]]) && (doorway[map[r][c]] == false) && (containerMap[r][c] == 0)) // update
                {
                    dungeonTreasureToSpawn--;
                    in_DropGold(27, tb_Rnd(5, 30), r, c, 0, false, (char *)"");

                    if (tb_Rnd(1, 5) == 1)
                        in_DropItem(0, 27, qu_GetQuestForSpawn(), 1, r, c, 0, false, (char *)"");

                    if (tb_Rnd(1, 50) == 1)
                        in_DropItem(0, 27, kLoafOfBread, 1, r, c, 0, false, (char *)"");

                    if (tb_Rnd(1, 100) == 1)
                        in_DropItem(0, 27, kCrystalRing, 1, r, c, 0, false, (char *)"");

                    if (tb_Rnd(1, 100) == 1)
                        in_DropItem(0, 27, kPlatinumRing, 1, r, c, 0, false, (char *)"");

                    if (tb_Rnd(1, 100) == 1)
                        in_DropItem(0, 27, kGoldRing, 1, r, c, 0, false, (char *)"");

                    if (tb_Rnd(1, 100) == 1)
                        in_DropItem(0, 27, kSilverRing, 1, r, c, 0, false, (char *)"");

                    if (tb_Rnd(1, 100) == 1)
                        in_DropItem(0, 27, kRedDye, 1, r, c, 0, false, (char *)"");

                    if (tb_Rnd(1, 100) == 1)
                        in_DropItem(0, 27, kDiamond, 1, r, c, 0, false, (char *)"");

                    if (tb_Rnd(1, 100) == 1)
                        in_DropItem(0, 27, kRuby, 1, r, c, 0, false, (char *)"");

                    if (tb_Rnd(1, 50) == 1)
                        in_DropItem(0, 27, kPoisonGland, 1, r, c, 0, false, (char *)"");

                    if (tb_Rnd(1, 500) == 1)
                        in_DropItem(0, 27, kDragonTooth, tb_Rnd(1, 5), r, c, 0, false, (char *)""); // put in carbon 11/24

                    if (tb_Rnd(1, 250) == 1)
                    {
                        rare = it_GetRare(0);

                        if (rare > 0) {
                            if (in_CanGroup(rare))
                                in_DropItem(0, 27, rare, 1, r, c, 0, false, (char *)"");
                            else
                                in_DropItem(0, 27, rare, 127, r, c, 0, false, (char *)"");
                        }
                    }

                    if (tb_Rnd(1, 2) == 1)
                        in_DropItem(0, 27, kLock, 1, r, c, tb_Rnd(1, 4), false, (char *)"");
                    else
                        in_DropItem(0, 27, kLock, 1, r, c, tb_Rnd(1, 8), false, (char *)"");

                    if (tb_Rnd(1, 50) == 1) {
                        if (tb_Rnd(1, 10) < 10)
                            in_DropItem(0, 27, kTrap, 1, r, c, tb_Rnd(1, 20), false, (char *)"");
                        else
                            in_DropItem(0, 27, kTrap, 1, r, c, tb_Rnd(1, 99), false, (char *)"");
                    }
                }
            }
        }

    breakout = 0;

    if (sewerTreasureToSpawn > 0)
        if (currentTime > treasureSpawnTime)
        {
            while (sewerTreasureToSpawn > 0) // spawn chests in sewer
            {
                // gs questionable 2/26/03 //  nw_GetMessages();
                breakout++;

                if (breakout > 1000)
                    break;

                r = tb_Rnd(1849, 1911); // udpate

                c = tb_Rnd(1931, 1980); // udpate

                if ((canWalkOn[map[r][c]]) && (doorway[map[r][c]] == false) && (containerMap[r][c] == 0)) // update
                {
                    sewerTreasureToSpawn--;
                    fi_WriteToErrorLog("Spawned in sewers");
                    in_DropGold(28, tb_Rnd(1, 8), r, c, 0, false, (char *)"");

                    if (tb_Rnd(1, 10) == 1)
                        in_DropItem(0, 28, qu_GetQuestForSpawn(), 1, r, c, 0, false, (char *)"");

                    if (tb_Rnd(1, 50) == 1)
                        in_DropItem(0, 28, kLoafOfBread, 1, r, c, 0, false, (char *)"");

                    if (tb_Rnd(1, 50) == 1)
                        in_DropItem(0, 28, kLesserHealPotion, 1, r, c, 0, false, (char *)"");

                    if (tb_Rnd(1, 50) == 1)
                        in_DropItem(0, 28, kLesserManaPotion, 1, r, c, 0, false, (char *)"");

                    if (tb_Rnd(1, 100) == 1)
                        in_DropItem(0, 28, kPoisonGland, 1, r, c, 0, false, (char *)"");

                    if (tb_Rnd(1, 100) == 1)
                        in_DropItem(0, 28, kBlueBoots, 1, r, c, 0, false, (char *)"");

                    if (tb_Rnd(1, 50) == 1)
                        in_DropItem(0, 28, kLesserDetoxifyPotion, 1, r, c, 0, false, (char *)"");

                    if (tb_Rnd(1, 50) == 1)
                        in_DropItem(0, 28, kStrengthPotion, 1, r, c, 0, false, (char *)"");

                    if (tb_Rnd(1, 50) == 1)
                        in_DropItem(0, 28, kNightVisionPotion, 1, r, c, 0, false, (char *)"");

                    if (tb_Rnd(1, 100) == 1)
                        in_DropItem(0, 28, kKatana, 127, r, c, 0, false, (char *)"");

                    if (tb_Rnd(1, 100) == 1)
                        in_DropItem(0, 28, kBroadSword, 127, r, c, 0, false, (char *)"");

                    if (tb_Rnd(1, 100) == 1)
                        in_DropItem(0, 28, kScimitar, 127, r, c, 0, false, (char *)"");

                    if (tb_Rnd(1, 50) == 1)
                        in_DropItem(0, 28, kPurpleDye, 1, r, c, 0, false, (char *)"");

                    if (tb_Rnd(1, 50) == 1)
                        in_DropItem(0, 28, kBlueDye, 1, r, c, 0, false, (char *)"");

                    if (tb_Rnd(1, 500) == 1)
                        in_DropItem(0, 28, kDragonTooth, tb_Rnd(1, 5), r, c, 0, false, (char *)""); // put in carbon 11/24

                    in_DropItem(0, 28, kLock, 1, r, c, tb_Rnd(1, 2), false, (char *)"");

                    if (tb_Rnd(1, 50) == 1)
                        in_DropItem(0, 28, kTrap, 1, r, c, tb_Rnd(1, 5), false, (char *)"");
                }
            }
        }

    breakout = 0;

    if (lizardTreasureToSpawn > 0)
        if (currentTime > treasureSpawnTime)
        {
            while (lizardTreasureToSpawn > 0) // spawn chests in strong hold
            {
                // gs questionable 2/26/03 //  nw_GetMessages();
                breakout++;

                if (breakout > 1000)
                    break;

                r = tb_Rnd(835, 896);

                c = tb_Rnd(208, 254);

                if ((canWalkOn[map[r][c]]) && (doorway[map[r][c]] == false) && (containerMap[r][c] == 0)) // update
                {
                    lizardTreasureToSpawn--;
                    in_DropGold(29, tb_Rnd(10, 45), r, c, 0, false, (char *)"");

                    if (tb_Rnd(1, 5) == 1)
                        in_DropItem(0, 29, qu_GetQuestForSpawn(), 1, r, c, 0, false, (char *)"");

                    if (tb_Rnd(1, 50) == 1)
                        in_DropItem(0, 29, kLoafOfBread, 1, r, c, 0, false, (char *)"");

                    if (tb_Rnd(1, 100) == 1)
                        in_DropItem(0, 29, kCrystalRing, 1, r, c, 0, false, (char *)"");

                    if (tb_Rnd(1, 100) == 1)
                        in_DropItem(0, 29, kPlatinumRing, 1, r, c, 0, false, (char *)"");

                    if (tb_Rnd(1, 100) == 1)
                        in_DropItem(0, 29, kGoldRing, 1, r, c, 0, false, (char *)"");

                    if (tb_Rnd(1, 100) == 1)
                        in_DropItem(0, 29, kSilverRing, 1, r, c, 0, false, (char *)"");

                    if (tb_Rnd(1, 100) == 1)
                        in_DropItem(0, 29, kRedDye, 1, r, c, 0, false, (char *)"");

                    if (tb_Rnd(1, 100) == 1)
                        in_DropItem(0, 29, kDiamond, 1, r, c, 0, false, (char *)"");

                    if (tb_Rnd(1, 50) == 1)
                        in_DropItem(0, 29, kPoisonGland, 1, r, c, 0, false, (char *)"");

                    if (tb_Rnd(1, 500) == 1)
                        in_DropItem(0, 29, kDragonTooth, 1, r, c, 0, false, (char *)"");

                    if (tb_Rnd(1, 8) == 1)
                        in_DropItem(0, 29, kQueensRuby, 1, r, c, 0, false, (char *)"");

                    if (tb_Rnd(1, 750) == 1)
                    {
                        rare = it_GetRare(0);

                        if (rare > 0)
                            in_DropItem(0, 29, rare, 1, r, c, 0, false, (char *)"");
                    }

                    if (tb_Rnd(1, 2) == 1)
                        in_DropItem(0, 29, kLock, 1, r, c, tb_Rnd(1, 2), false, (char *)"");
                    else
                        in_DropItem(0, 29, kLock, 1, r, c, tb_Rnd(1, 5), false, (char *)"");

                    if (tb_Rnd(1, 25) == 1) {
                        if (tb_Rnd(1, 10) < 10)
                            in_DropItem(0, 29, kTrap, 1, r, c, tb_Rnd(1, 20), false, (char *)"");
                        else
                            in_DropItem(0, 29, kTrap, 1, r, c, tb_Rnd(1, 99), false, (char *)"");
                    }
                }
            }
        }

    breakout = 0;

    if (iceTreasureToSpawn > 0)
        if (currentTime > treasureSpawnTime)
        {
            while (iceTreasureToSpawn > 0) // spawn chests in dungeon
            {
                // gs questionable 2/26/03 //  nw_GetMessages();
                breakout++;

                if (breakout > 1000)
                    break;

                r = tb_Rnd(200, 329);

                c = tb_Rnd(61, 196);

                if ((canWalkOn[map[r][c]]) && (doorway[map[r][c]] == false) && (containerMap[r][c] == 0)) // update
                {
                    iceTreasureToSpawn--;
                    in_DropGold(32, tb_Rnd(5, 30), r, c, 0, false, (char *)"");

                    if (tb_Rnd(1, 5) == 1)
                        in_DropItem(0, 32, qu_GetQuestForSpawn(), 1, r, c, 0, false, (char *)"");

                    if (tb_Rnd(1, 50) == 1)
                        in_DropItem(0, 32, kLoafOfBread, tb_Rnd(1, 5), r, c, 0, false, (char *)""); // put in carbon 11/24

                    if (tb_Rnd(1, 100) == 1)
                        in_DropItem(0, 32, kCrystalRing, 1, r, c, 0, false, (char *)"");

                    if (tb_Rnd(1, 100) == 1)
                        in_DropItem(0, 32, kPlatinumRing, 1, r, c, 0, false, (char *)"");

                    if (tb_Rnd(1, 100) == 1)
                        in_DropItem(0, 32, kGoldRing, 1, r, c, 0, false, (char *)"");

                    if (tb_Rnd(1, 100) == 1)
                        in_DropItem(0, 32, kSilverRing, 1, r, c, 0, false, (char *)"");

                    if (tb_Rnd(1, 100) == 1)
                        in_DropItem(0, 32, kRedDye, 1, r, c, 0, false, (char *)"");

                    if (tb_Rnd(1, 100) == 1)
                        in_DropItem(0, 32, kDiamond, 1, r, c, 0, false, (char *)"");

                    if (tb_Rnd(1, 100) == 1)
                        in_DropItem(0, 32, kRuby, 1, r, c, 0, false, (char *)"");

                    if (tb_Rnd(1, 50) == 1)
                        in_DropItem(0, 32, kPoisonGland, tb_Rnd(1, 5), r, c, 0, false, (char *)""); // put in carbon 11/24

                    if (tb_Rnd(1, 500) == 1)
                        in_DropItem(0, 32, kDragonTooth, tb_Rnd(1, 5), r, c, 0, false, (char *)""); // put in carbon 11/24

                    if (tb_Rnd(1, 100) == 1)
                        in_DropItem(0, 32, kIceCrystal, 1, r, c, 0, false, (char *)"");

                    if (tb_Rnd(1, 250) == 1)
                    {
                        rare = it_GetRare(0);

                        if (rare > 0)
                            in_DropItem(0, 32, rare, 1, r, c, 0, false, (char *)"");
                    }

                    if (tb_Rnd(1, 2) == 1)
                        in_DropItem(0, 32, kLock, 1, r, c, tb_Rnd(1, 4), false, (char *)"");
                    else
                        in_DropItem(0, 32, kLock, 1, r, c, tb_Rnd(1, 8), false, (char *)"");

                    if (tb_Rnd(1, 50) == 1) {
                        if (tb_Rnd(1, 10) < 10)
                            in_DropItem(0, 32, kTrap, 1, r, c, tb_Rnd(1, 20), false, (char *)"");
                        else
                            in_DropItem(0, 32, kTrap, 1, r, c, tb_Rnd(1, 99), false, (char *)"");
                    }
                }
            }
        }

    if (currentTime > treasureSpawnTime)
        treasureSpawnTime = currentTime + (3600 * 5);
}

#endif

// ----------------------------------------------------------------- //
void in_DropFromInventorySlot(int slot, int count) // client
// ----------------------------------------------------------------- //

{
#ifndef _SERVERONLY

    if (slot >= kMaxInventorySize)
        return;

    if (localInventory[slot].itemID == 0) // paranoid error checking
        return;

    if (localInventory[slot].itemCount == 0) // paranoid error checking
    {
        localInventory[slot].itemID = 0;
        return;
    }

    if (in_CanGroup(localInventory[slot].itemID))
    {
        if (count > localInventory[slot].itemCount) // 018
            localInventory[slot].itemCount = 0;
        else
            localInventory[slot].itemCount = localInventory[slot].itemCount - count;
    }
    else
        localInventory[slot].itemCount = 0;

    if (localInventory[slot].itemCount == 0)
        localInventory[slot].itemID = 0;

    if (localInventory[slot].itemID == 0)
    {
        if (localRightHand == slot)
        {
            localRightHand = 0;
            nw_SendArm(kRightHand, 0);
        }

        else if (localLeftHand == slot)
        {
            localLeftHand = 0;
            nw_SendArm(kLeftHand, 0);
        }

        else if (localLegs == slot)
        {
            localLegs = 0;
            nw_SendArm(kLegs, 0);
        }

        else if (localTorso == slot)
        {
            localTorso = 0;
            nw_SendArm(kTorso, 0);
        }

        else if (localFeet == slot)
        {
            localFeet = 0;
            nw_SendArm(kFeet, 0);
        }

        else if (localRightFinger == slot)
        {
            localRightFinger = 0;
            nw_SendArm(kRightFinger, 0);
        }

        else if (localLeftFinger == slot)
        {
            localLeftFinger = 0;
            nw_SendArm(kLeftFinger, 0);
        }

        else if (localArms == slot)
        {
            localArms = 0;
            nw_SendArm(kArms, 0);
        }

        else if (localHead == slot)
        {
            localHead = 0;
            nw_SendArm(kHead, 0);
        }

        else if (localNeck == slot)
        {
            localNeck = 0;
            nw_SendArm(kNeck, 0);
        }

        else if (localHands == slot)
        {
            localHands = 0;
            nw_SendArm(kHands, 0);
        }

        else if (localWaist == slot)
        {
            localWaist = 0;
            nw_SendArm(kWaist, 0);
        }
    }

    gr_RenderPlayerDisplay(true);

#endif
}

// ----------------------------------------------------------------- //
void in_DamageInventorySlot(int slot, int damage) // client mod 8/9
// ----------------------------------------------------------------- //

{
#ifndef _SERVERONLY
    char message[kStringLength];  //[128];
    char itemName[kStringLength]; //[48];
    TBoolean groupedItem;
    int minimumDurability;

    if (localInventory[slot].itemCount == 0)
    {
        return;
    }

    if (in_CanGroup(localInventory[slot].itemID))
    {
        groupedItem = true;
        strcpy(message, "Your ");
        in_GetItemName(localInventory[slot].itemID, itemName, -2);
        strcat(message, itemName);

        if (localInventory[slot].itemID == kShears)
            strcat(message, " have been destroyed.");
        else
            strcat(message, " has been destroyed.");

        gr_AddText(message, false, true);

        if (localInventory[slot].itemCount > 0) // 018
            localInventory[slot].itemCount--;

        if (localInventory[slot].itemCount == 0)
            localInventory[slot].itemID = 0;
    }
    else
    {
        groupedItem = false;
        // if (!((localInventory[slot].itemCount==0) || (localInventory[slot].itemCount==127)))

        // Calculate minimum durability
        if (itemDurabilitySettings[localInventory[slot].itemID].maxDurability != -1)
        {
            if (localInventory[slot].itemCount > itemDurabilitySettings[localInventory[slot].itemID].maxDurability)
            {
                minimumDurability = itemDurabilitySettings[localInventory[slot].itemID].maxDurability + 1;
            }
            else
            {
                minimumDurability = 0;
            }
        }
        else if (localInventory[slot].itemCount > 127)
        {
            minimumDurability = 127;
        }
        else
        {
            minimumDurability = 0;
        }

        // Decrement the current item count
        localInventory[slot].itemCount -= damage;

        // Verify if broken
        if (localInventory[slot].itemCount <= minimumDurability)
        {
            strcpy(message, "Your ");
            in_GetItemName(localInventory[slot].itemID, itemName, -2);
            strcat(message, itemName);
            strcat(message, " has been destroyed.");
            gr_AddText(message, false, true);
            localInventory[slot].itemID = 0;
            localInventory[slot].itemCount = 0;
        }
    }

    if ((localInventory[slot].itemID == 0) || (groupedItem))
    {
        if (localRightHand == slot)
            localRightHand = 0;

        else if (localLeftHand == slot)
            localLeftHand = 0;

        else if (localLegs == slot)
            localLegs = 0;

        else if (localTorso == slot)
            localTorso = 0;

        else if (localFeet == slot)
            localFeet = 0;

        else if (localRightFinger == slot)
            localRightFinger = 0;

        else if (localLeftFinger == slot)
            localLeftFinger = 0;

        else if (localArms == slot)
            localArms = 0;

        else if (localHead == slot)
            localHead = 0;

        else if (localHands == slot)
            localHands = 0;

        else if (localNeck == slot)
            localNeck = 0;

        else if (localWaist == slot)
            localWaist = 0;
    }

    gr_RenderPlayerDisplay(true);

#endif
}
#ifndef _SERVERONLY
// ----------------------------------------------------------------- //
void in_ConsumeInventorySlot(int slot) // client
// ----------------------------------------------------------------- //

{
    int i;

    if (slot > kMaxInventorySize) // paranoid error checking
        return;

    if (localInventory[slot].itemID == 0)
        return;

    if (nw_CanSend())
    {

        if (itemList[localInventory[slot].itemID].itemType == kBeverageType)
            nw_SendTextToHost((char *)"*hiccup*");
        // fx_CreatureServerFX(player[i].creatureIndex, player[i].creatureIndex, kSparkle3, (5*60), 0);
        // fx_CreatureServerFX(i, i, kLightExplosion, (2*60), 0);
        // Dave
        if (itemList[localInventory[slot].itemID].itemType == kBeverageType2)
            nw_SendTextToHost((char *)"*burp*");

        if (itemList[localInventory[slot].itemID].itemType == kBeverageType3)
            nw_SendTextToHost((char *)"*Ahhhhhhh*");

        if (itemList[localInventory[slot].itemID].itemType == kBeverageType4)
            nw_SendTextToHost((char *)"Go Buckeyes!");

        if (itemList[localInventory[slot].itemID].itemType == kBeverageType5)
            nw_SendTextToHost((char *)"*sips*");

        // Dave add Elixirs
        if (itemList[localInventory[slot].itemID].itemType == kElixirType1)
            nw_SendTextToHost((char *)"* <3 <3 <3 *");
        if (itemList[localInventory[slot].itemID].itemType == kElixirType2)
            nw_SendTextToHost((char *)"* Uh... Duhhhhh.... *");
        if (itemList[localInventory[slot].itemID].itemType == kElixirType3)
            nw_SendTextToHost((char *)"* Zimm Boom Pop *");
        if (itemList[localInventory[slot].itemID].itemType == kElixirType4)
            nw_SendTextToHost((char *)"* KaPoooooow *");
        if (itemList[localInventory[slot].itemID].itemType == kElixirType5)
            nw_SendTextToHost((char *)"* Tingle *");
        // Dave^
        if ((itemList[localInventory[slot].itemID].itemType == kCookedMeatType) || (itemList[localInventory[slot].itemID].itemType == kCookedVegType))
            nw_SendAction(kEat, kNormalPriority, kSendNow, true);

        if (itemList[localInventory[slot].itemID].itemType == kDyeType)
        {
            gr_AddText((char *)"You apply the dye to your hair.", false, true);

            switch (itemList[localInventory[slot].itemID].itemColor)
            {
            case kLightBlue:
                nw_SendAction(kLightBlueHairDye, kNormalPriority, kSendNow, true);
                break;

            case kRed:
                nw_SendAction(kRedHairDye, kNormalPriority, kSendNow, true);
                break;

            case kBlue:
                nw_SendAction(kBlueHairDye, kNormalPriority, kSendNow, true);
                break;

            case kBrown:
                nw_SendAction(kBrownHairDye, kNormalPriority, kSendNow, true);
                break;

            case kBlack:
                nw_SendAction(kBlackHairDye, kNormalPriority, kSendNow, true);
                break;

            case kGreen:
                nw_SendAction(kGreenHairDye, kNormalPriority, kSendNow, true);
                break;

            case kPurple:
                nw_SendAction(kPurpleHairDye, kNormalPriority, kSendNow, true);
                break;

            case kYellow:
                nw_SendAction(kYellowHairDye, kNormalPriority, kSendNow, true);
                break;
            // Dave
            case kGray:
                nw_SendAction(kGrayHairDye, kNormalPriority, kSendNow, true);
                break;

                // case kOrange1:
                // nw_SendAction(kOrangeHairDye,kNormalPriority,kSendNow,true);
                // break;
            }
        }

        if (itemList[localInventory[slot].itemID].itemType == kPotionType)
        {
            if ((localRightHand != 0) || (localLeftHand != 0))
            {

                gr_AddText((char *)"Your hands must be free to use magic.", false, true);
                // gr_RenderInventory(true);
                return;
            }

            gr_AddText((char *)"You drink the potion.", false, true);

            if (localInventory[slot].itemID == kLesserHealPotion)
                nw_SendAction(kDrinkLesserHealPotion, kNormalPriority, kSendNow, true);

            if (localInventory[slot].itemID == kGreaterHealPotion)
                nw_SendAction(kDrinkGreaterHealPotion, kNormalPriority, kSendNow, true);

            if (localInventory[slot].itemID == kFullHealPotion)
                nw_SendAction(kDrinkFullHealPotion, kNormalPriority, kSendNow, true);

            if (localInventory[slot].itemID == kGreaterManaPotion)
                nw_SendAction(kDrinkGreaterManaPotion, kNormalPriority, kSendNow, true);

            if (localInventory[slot].itemID == kLesserManaPotion)
                nw_SendAction(kDrinkLesserManaPotion, kNormalPriority, kSendNow, true);

            if (localInventory[slot].itemID == kLesserDetoxifyPotion)
                nw_SendAction(kDrinkLesserDetoxifyPotion, kNormalPriority, kSendNow, true);

            if (localInventory[slot].itemID == kGreaterDetoxifyPotion)
                nw_SendAction(kDrinkGreaterDetoxifyPotion, kNormalPriority, kSendNow, true);

            if (localInventory[slot].itemID == kFullDetoxifyPotion)
                nw_SendAction(kDrinkFullDetoxifyPotion, kNormalPriority, kSendNow, true);

            if (localInventory[slot].itemID == kStrengthPotion)
                nw_SendAction(kDrinkStrengthPotion, kNormalPriority, kSendNow, true);

            if (localInventory[slot].itemID == kAgilityPotion)
                nw_SendAction(kDrinkAgilityPotion, kNormalPriority, kSendNow, true);

            if (localInventory[slot].itemID == kElevateMindPotion)
                nw_SendAction(kDrinkElevateMindPotion, kNormalPriority, kSendNow, true);

            if (localInventory[slot].itemID == kNightVisionPotion)
                nw_SendAction(kDrinkNightVisionPotion, kNormalPriority, kSendNow, true);

            if (localInventory[slot].itemID == kInvisibilityPotion)
                nw_SendAction(kDrinkInvisibilityPotion, kNormalPriority, kSendNow, true);

            if (localInventory[slot].itemID == kNourishPotion)
                nw_SendAction(kDrinkNourishPotion, kNormalPriority, kSendNow, true);

            if (localInventory[slot].itemID == kOpportunityPotion)
                nw_SendAction(kDrinkOpportunityPotion, kNormalPriority, kSendNow, true);

            if (localInventory[slot].itemID == kLightSkintonePotion)
                nw_SendAction(kDrinkLightSkintonePotion, kNormalPriority, kSendNow, true);
            if (localInventory[slot].itemID == kMediumSkintonePotion)
                nw_SendAction(kDrinkMediumSkintonePotion, kNormalPriority, kSendNow, true);
            if (localInventory[slot].itemID == kDarkSkintonePotion)
                nw_SendAction(kDrinkDarkSkintonePotion, kNormalPriority, kSendNow, true);
            if (localInventory[slot].itemID == kMharanSkintonePotion)
                nw_SendAction(kDrinkMharanSkintonePotion, kNormalPriority, kSendNow, true);
            if (localInventory[slot].itemID == kUndeadSkintonePotion)
                nw_SendAction(kDrinkUndeadSkintonePotion, kNormalPriority, kSendNow, true);
        }

        if (in_CanGroup(localInventory[slot].itemID))
        {
            if (localInventory[slot].itemCount == 1)
                localInventory[slot].itemCount = 0;
            else if (localInventory[slot].itemCount > 0) // 018
                localInventory[slot].itemCount--;
        }
        else
            localInventory[slot].itemCount = 0;

        if (localInventory[slot].itemCount == 0)
            localInventory[slot].itemID = 0;

        localWeight = 0;

        for (i = 1; i < kMaxInventorySize; i++)
        {
            if (localInventory[i].itemID != 0)
            {
                if (in_CanGroup(localInventory[i].itemID))
                {
                    localWeight = localWeight + itemList[localInventory[i].itemID].weight + (itemList[localInventory[i].itemID].weight * localInventory[i].itemCount) / 10;
                }
                else
                {
                    localWeight = localWeight + itemList[localInventory[i].itemID].weight;
                }
            }
        }

        nw_SendDeleteFromInventorySlot(slot);

        gr_RenderPlayerDisplay(true);
    }
}
#endif
#ifdef _SERVER
// ----------------------------------------------------------------- //
void in_MakeContainer(int row, int col, int container, TBoolean gmSpawn) // put in carbon 11/12
// ----------------------------------------------------------------- //

{
    int inContainer = containerMap[row][col];
    int i;
    // int                          j;

    if (inContainer != 0)
    {
        if (!gmSpawn) // To prevent pets from obliterating anything
            return;
        else
            in_ClearContainer(inContainer);
    }

    if (currentNumberOfContainers >= (kMaxContainers - 1)) // no empty containers
        return;

    for (i = currentNumberOfContainers; i < kMaxContainers; i++)
        if (containerEmpty[i])
        {
            in_ClearContainer(i); // poranoid error checking
            inContainer = i;
            containerLock[inContainer] = 0;
            containerTrap[inContainer] = 0;
            containerMagicLock[inContainer] = 0;
            containerMagicTrap[inContainer] = 0;
            strcpy(containerName[inContainer], "");
            strcpy(containerGift[inContainer], "");
            break;
        }

    if (inContainer == 0)
        for (i = 1; i < currentNumberOfContainers; i++)
            if (containerEmpty[i])
            {
                in_ClearContainer(i); // poranoid error checking
                inContainer = i;
                containerLock[inContainer] = 0;
                containerTrap[inContainer] = 0;
                containerMagicLock[inContainer] = 0;
                containerMagicTrap[inContainer] = 0;
                strcpy(containerName[inContainer], "");
                strcpy(containerGift[inContainer], "");
                break;
            }

    if (inContainer == 0) // no empty containers
        return;

    containerID[inContainer] = container;
    containerMap[row][col] = inContainer;
    currentNumberOfContainers++;
    containerEmpty[inContainer] = false;
    containerRow[inContainer] = row;
    containerCol[inContainer] = col;
    containerGM[inContainer] = gmSpawn; // carbon 11/20

    if (gmSpawn)
    {
        containerDecayTime[inContainer] = 0;
    }
    else
    {
        containerDecayTime[inContainer] = TickCount() + (30 * 3600);
    }
}

#endif

#ifdef _SERVER
// ----------------------------------------------------------------- //
int in_MakeTracks(int row, int col, int tracks)
// ----------------------------------------------------------------- //

{
    int inTracks = tracksMap[row][col];
    int i;
    // int                          j;

    if (containerMap[row][col] != 0) // Tracks override containers
    {
        in_ClearContainer(containerMap[row][col]);
    }

    if (inTracks != 0)
        in_ClearTracks(inTracks);

    if (currentNumberOfTracks >= (kMaxTracks - 1))
        return -1;

    for (i = currentNumberOfTracks; i < kMaxTracks; i++)
        if (tracksID[i] == 0)
        {
            // in_ClearTracks(i); // poranoid error checking
            inTracks = i;
            break;
        }

    if (inTracks == 0)
        for (i = 1; i < currentNumberOfTracks; i++)
            if (tracksID[i] == 0)
            {
                // in_ClearTracks(i); // poranoid error checking
                inTracks = i;
                break;
            }

    if (inTracks == 0) // no room for more tracks
    {
        fi_WriteToErrorLog((char *)"No more room. Tracks creation aborted");
        return -1;
    }

    tracksID[inTracks] = tracks;

    tracksMap[row][col] = inTracks;
    tracksDecayTime[inTracks] = 0;
    tracksRow[inTracks] = row;
    tracksCol[inTracks] = col;
    currentNumberOfTracks++;

    return inTracks;
}

#endif

#ifdef _SERVER
// ----------------------------------------------------------------- //
int in_DropProp(int prop, int row, int col)
// ----------------------------------------------------------------- //

{
    int c;
    int i;

    if ((row < 0) || (row >= kMapWidth) || (col < 0) || (col >= kMapHeight))
    {
        fi_WriteToErrorLog((char *)"Out of Range - in_DropProp");
        return (0);
    }

    c = containerMap[row][col];

    if (c != 0)
    {
        in_ClearContainer(c);
        containerMap[row][col] = 0;
    }

    if (currentNumberOfContainers >= (kMaxContainers - 1)) // no empty containers
        return (0);

    for (i = 1; i < kMaxContainers; i++)
        if (containerEmpty[i])
        {
            in_ClearContainer(i); // poranoid error checking
            containerID[i] = prop;
            containerMap[row][col] = i;
            containerDecayTime[i] = 0;
            currentNumberOfContainers++;
            containerEmpty[i] = false;
            containerRow[i] = row;
            containerCol[i] = col;
            return (0);
        }

    return (0);
}

#endif

#ifdef _SERVER
static void in_SetContainerImageTail(int singleItem, int inContainer)
{
    if (singleItem == kFoehanVodka)
        containerID[inContainer] = 160;
    else if (singleItem == kPortGastMoonshine)
        containerID[inContainer] = 160;
    else if (singleItem == kHayateSake)
        containerID[inContainer] = 160;
    else if (singleItem == kBlueMoonGin)
        containerID[inContainer] = 160;
    else if (singleItem == kWhiteWine)
        containerID[inContainer] = 160;
    else if (singleItem == kSheepsMilk)
        containerID[inContainer] = 160;
    else if (singleItem == kElixirDuh)
        containerID[inContainer] = 160;
    else if (singleItem == kPumpkinPie)
        containerID[inContainer] = 161;
    else if (singleItem == kMushroomFlatbread)
        containerID[inContainer] = 161;
    else if (singleItem == kWizardToken)
        containerID[inContainer] = 164;
    else if (singleItem == kDruidToken)
        containerID[inContainer] = 165;
    else if (singleItem == kClericToken)
        containerID[inContainer] = 166;
    else if (singleItem == kFighterToken)
        containerID[inContainer] = 167;
    else if (singleItem == kRangerToken)
        containerID[inContainer] = 168;
    else if (singleItem == kRogueToken)
        containerID[inContainer] = 169;
    else if (singleItem == kTrout)
        containerID[inContainer] = 170;
    else if (singleItem == kTuna)
        containerID[inContainer] = 171;
    else if (singleItem == kSeaBass)
        containerID[inContainer] = 172;
    else if (singleItem == kBrokenRingOfStrength)
        containerID[inContainer] = 173;
    else if (singleItem == kBrokenRingOfBruteStrength)
        containerID[inContainer] = 173;
    else if (singleItem == kRingOfStrength)
        containerID[inContainer] = 174;
    else if (singleItem == kRingOfShadows)
        containerID[inContainer] = 173;
    else if (singleItem == kManaRing)
        containerID[inContainer] = 173;
    else if (singleItem == kNeptunesRing)
        containerID[inContainer] = 173;
    else if (singleItem == kElementalRing)
        containerID[inContainer] = 174;
    else if (singleItem == kBrokenLesserManaRing)
        containerID[inContainer] = 174;
    else if (singleItem == kLesserMeditationRing)
        containerID[inContainer] = 174;
    else if (singleItem == kMediumMeditationRing)
        containerID[inContainer] = 174;
    else if (singleItem == kGreaterMeditationRing)
        containerID[inContainer] = 174;
    else if (singleItem == k15ARRing)
        containerID[inContainer] = 175;
    else if (singleItem == k10ARRing)
        containerID[inContainer] = 175;
    else if (singleItem == k5ARRing)
        containerID[inContainer] = 175;
    else if (singleItem == kRemoveCurseRing)
        containerID[inContainer] = 176;
    else if (singleItem == kLesserHealRing)
        containerID[inContainer] = 176;
    else if (singleItem == kGreaterHealRing)
        containerID[inContainer] = 176;
    else if (singleItem == kLightningBoltRing)
        containerID[inContainer] = 177;
    else if (singleItem == kRingOfBruteStrength)
        containerID[inContainer] = 177;
    else if (singleItem == kDiscretionRing)
        containerID[inContainer] = 177;
    else if (singleItem == kDragonStoneRing)
        containerID[inContainer] = 178;
    else if (singleItem == kPoisonRing)
        containerID[inContainer] = 178;
    else if (singleItem == kHadesRing)
        containerID[inContainer] = 178;
    else if (singleItem == kDruidRing)
        containerID[inContainer] = 179;
    else if (singleItem == kChaosRing)
        containerID[inContainer] = 179;
    else if (singleItem == kRingOfLife)
        containerID[inContainer] = 179;
    else if (singleItem == kRingOfStealth)
        containerID[inContainer] = 179;
    else if (singleItem == kBananaPie)
        containerID[inContainer] = 180;
    else if (singleItem == kApplePie)
        containerID[inContainer] = 181;
    else if (singleItem == kLobsterPie)
        containerID[inContainer] = 182;
    else if (singleItem == kSkull)
        containerID[inContainer] = 185;
    else if (singleItem == kEelPie)
        containerID[inContainer] = 186;
    else if (singleItem == kCrate)
        containerID[inContainer] = 187;
    else if (singleItem == kIceCrystal)
        containerID[inContainer] = 190;
    else if (singleItem == kCandle)
        containerID[inContainer] = 198;
    else if (singleItem == kBirthdayCake)
        containerID[inContainer] = 199;
    else if (singleItem == kBlackEgg)
        containerID[inContainer] = 201;
    else if (singleItem == kCharStatue)
        containerID[inContainer] = 204;
    else if (singleItem == kSkeletonKey)
        containerID[inContainer] = 205;
    else if (singleItem == kSmallKey)
        containerID[inContainer] = 206;
    else if (singleItem == kRustyKey)
        containerID[inContainer] = 207;
    else if (singleItem == kBronzeKey)
        containerID[inContainer] = 207;
    else if (singleItem == kIronKey)
        containerID[inContainer] = 209;
    else if (singleItem == kInfusedRed)
        containerID[inContainer] = 211;
    else if (singleItem == kInfusedGreen)
        containerID[inContainer] = 212;
    else if (singleItem == kInfusedOrange)
        containerID[inContainer] = 213;
    else if (singleItem == kInfusedYellow)
        containerID[inContainer] = 214;
    else if (singleItem == kInfusedBlack)
        containerID[inContainer] = 215;
    else if (singleItem == kInfusedPurple)
        containerID[inContainer] = 216;
    else if (singleItem == kInfusedBlue)
        containerID[inContainer] = 217;
    else if (singleItem == kInfusedFire)
        containerID[inContainer] = 218;
    else if (singleItem == kInfusedPBlue)
        containerID[inContainer] = 219;
    else if (singleItem == kInfusedPRed)
        containerID[inContainer] = 220;
    else if (singleItem == kInfusedPYellow)
        containerID[inContainer] = 221;
    else if (singleItem == kInfusedPOrange)
        containerID[inContainer] = 222;
    else if (singleItem == kInfusedPGreen)
        containerID[inContainer] = 223;
    else if (singleItem == kInfusedPPurple)
        containerID[inContainer] = 224;
    // else if (singleItem==kInfusedPFire)                          containerID[inContainer]=225;
    // else if (singleItem==kInfusedPIce)                           containerID[inContainer]=226;
    else if (singleItem == kInfusedPBlack)
        containerID[inContainer] = 227;
    else if (singleItem == kPurpleRose)
        containerID[inContainer] = 230;
    else if ((singleItem >= 4000) && (singleItem < 5000))
        containerID[inContainer] = 12;
}

int in_DropItem(int c, int id, int theItem, int count, int row, int col, int decay, TBoolean dead, char name[kStringLength])
{
    int inContainer = containerMap[row][col];
    int i;
    int j;
    int added = 0;
    TBoolean foundGroup = false;
    int itemTypes = 0;
    int singleItem = 0;
    TBoolean fire = false;
    TBoolean permanentChest = false;
    char debugStr[kStringLength];

    // if ((row<0) || (row>=kMapWidth) || (col<0) || (col>=kMapHeight))         // beta debug
    // fi_WriteToErrorLog("Out of Range - in_DropItem");

    if ((row < 0) || (row >= kMapWidth) || (col < 0) || (col >= kMapHeight))
    {
        fi_WriteToErrorLog((char *)"Out of Range - in_DropItem");
        return (0);
    }

    if (id == 30)
        permanentChest = true;

    if (!dead)
        if ((map[row][col] >= 747) && (map[row][col] <= 750)) // can't drop in bank
            return (0);

    if (doorway[map[row][col]]) // can't drop in doorway
        return (0);

    if (theItem == kRaft)
        if (canSwimIn[map[row][col]])
            return (0);

    if ((theItem < 1) || (theItem > kMaxItemsUsed))
    {
        fi_WriteToErrorLog((char *)"theItem Out of Range - in_DropItem");
        return (0);
    }

    if (inContainer != 0) // clear gm prop
        if (gmProp[containerID[inContainer]])
        {
            in_ClearContainer(inContainer);
            inContainer = 0;
        }

    if (inContainer != 0) // destroyed in fire
        if (containerID[inContainer] == 8)
            return (count);

    if (inContainer != 0)
        if (containerID[inContainer] == 30)
            permanentChest = true;

    if (inContainer != 0)
        if (containerIsTreasure[containerID[inContainer]]) // update
        {
            if (containerIsCorpse[id])
            {
                if (containerID[inContainer] == 55)
                    fireDungeonTreasureToSpawn++;

                if (containerID[inContainer] == 27)
                    dungeonTreasureToSpawn++;

                if (containerID[inContainer] == 28)
                    sewerTreasureToSpawn++;

                if (containerID[inContainer] == 29)
                    lizardTreasureToSpawn++;

                if (containerID[inContainer] == 32)
                    iceTreasureToSpawn++;

                in_ClearContainer(inContainer);

                inContainer = 0;
            }
        }

    if (inContainer == 0)
    {
        if (currentNumberOfContainers >= (kMaxContainers - 1)) // no empty containers
            return (0);

        if ((theItem == kLock) || (theItem == kTrap))
            return (0);

        for (i = currentNumberOfContainers; i < kMaxContainers; i++)
            if (containerEmpty[i])
            {
                in_ClearContainer(i); // poranoid error checking
                inContainer = i;
                containerLock[inContainer] = 0;
                containerTrap[inContainer] = 0;
                containerMagicLock[inContainer] = 0;
                containerMagicTrap[inContainer] = 0;

                if (strlen(name) < 48)
                    strcpy(containerName[inContainer], name);

                if ((theItem == kKindling) && (id == 1) && (dead == false) && (canSwimIn[map[row][col]] == false))
                    fire = true;

                break;
            }
    }

    if (inContainer == 0)
    {
        for (i = 1; i < currentNumberOfContainers; i++)
            if (containerEmpty[i])
            {
                in_ClearContainer(i); // poranoid error checking
                inContainer = i;
                containerLock[inContainer] = 0;
                containerTrap[inContainer] = 0;
                containerMagicLock[inContainer] = 0;
                containerMagicTrap[inContainer] = 0;

                if (strlen(name) < 48)
                    strcpy(containerName[inContainer], name);

                if ((theItem == kKindling) && (id == 1) && (dead == false) && (canSwimIn[map[row][col]] == false))
                    fire = true;

                break;
            }
    }

    if (inContainer == 0) // no empty containers
        return (0);

    if (theItem == kLock)
    {
        if (dead)
            count = 1;
        else
        {
            if (containerLock[inContainer] < decay)
                containerLock[inContainer] = decay;

            return (count);
        }
    }

    if (theItem == kTrap)
    {
        if (dead)
            count = 1;
        else
        {
            if (containerTrap[inContainer] < decay)
                containerTrap[inContainer] = decay;

            strcpy(containerTrapName[inContainer], "");

            if (c > 0)
                if (creature[c].playerIndex != 0)
                    if (strlen(player[creature[c].playerIndex].playerNameLC) < 15)
                        strcpy(containerTrapName[inContainer], player[creature[c].playerIndex].playerNameLC);

            return (count);
        }
    }

    if (!containerIsCorpse[containerID[inContainer]])
        if (containerGM[inContainer] == false)
            containerID[inContainer] = id;

    containerMap[row][col] = inContainer;

    if (in_CanGroup(theItem))
    {
        if (count > kMaxInventoryItemCount)
        {
            fi_WriteToErrorLog("Drop Limit Exceeded");
            tb_IntegerToString(theItem, debugStr);
            fi_WriteToErrorLog(debugStr);
            tb_IntegerToString(count, debugStr);
            fi_WriteToErrorLog(debugStr);
            count = kMaxInventoryItemCount;
        }

        for (j = 1; j < kMaxInventorySize; j++)
            if (container[inContainer][j].itemID == theItem)
            {
                foundGroup = true;

                for (i = 0; i < count; i++)
                    if (container[inContainer][j].itemCount < kMaxInventoryItemCount)
                    {
                        container[inContainer][j].itemCount++;
                        added++;
                    }
            }
    }

    if ((added == 0) && (foundGroup == false))
        for (j = 1; j < kMaxInventorySize; j++)
            if (container[inContainer][j].itemID == 0)
            {
                container[inContainer][j].itemID = theItem;
                container[inContainer][j].itemCount = count;
                added = count;
                break;
            }

    if (added > 0)
    {
        if (containerGM[inContainer] == false)
        {
            if (decay == kRandomDecay)
                decay = tb_Rnd(10, 30);

            if (decay == 0)
                containerDecayTime[inContainer] = 0;
            else if ((theItem == kBrackenSeed) && (containerDecayTime[inContainer] == 0))
                containerDecayTime[inContainer] = TickCount() + (1 * 3600);
            else
                containerDecayTime[inContainer] = TickCount() + (decay * 3600);
        }

        if (containerEmpty[inContainer])
            currentNumberOfContainers++;

        containerEmpty[inContainer] = false;

        containerRow[inContainer] = row;

        containerCol[inContainer] = col;
    }

    if ((container[inContainer][0].itemID != 0) || (container[inContainer][0].itemCount != 0))
        itemTypes++;

    for (j = 1; j < kMaxInventorySize; j++)
    {
        if ((container[inContainer][j].itemID > kMaxItemsUsed) || (container[inContainer][j].itemCount == 0)) // paranoid error checking
        {
            container[inContainer][j].itemID = 0;
            container[inContainer][j].itemCount = 0;
        }

        if (container[inContainer][j].itemID != 0)
        {
            singleItem = container[inContainer][j].itemID;
            itemTypes++;

            if (itemTypes >= 2)
            {
                if ((!((containerIsCorpse[containerID[inContainer]]) || (containerIsTreasure[containerID[inContainer]]))) && (permanentChest == false))
                    if (containerGM[inContainer] == false)
                        containerID[inContainer] = 1;

                break;
            }
        }
    }

    if (((itemTypes == 1) && (!containerIsCorpse[containerID[inContainer]])) && (permanentChest == false) && (containerGM[inContainer] == false))
    {
        // Container images
        if (singleItem == kGarlic)
            containerID[inContainer] = 6;
        else if (singleItem == kLotusFlower)
            containerID[inContainer] = 7;
        else if (singleItem == kMandrakeRoot)
            containerID[inContainer] = 9;
        else if (singleItem == kVolcanicAsh)
            containerID[inContainer] = 11;
        else if (singleItem == kGinseng)
            containerID[inContainer] = 10;
        else if (singleItem == kGuildHallDeed)
            containerID[inContainer] = 12;
        else if (singleItem == kHouseDeed)
            containerID[inContainer] = 12;
        else if (singleItem == kBrackenSeed)
            containerID[inContainer] = 47;
        else if (singleItem == kLockbox)
            containerID[inContainer] = 48;

        else if (singleItem == kRedEgg)
            containerID[inContainer] = 62;
        else if (singleItem == kPurpleEgg)
            containerID[inContainer] = 63;
        else if (singleItem == kGreenEgg)
            containerID[inContainer] = 64;
        else if (singleItem == kBlueEgg)
            containerID[inContainer] = 65;
        else if (singleItem == kIndigoEgg)
            containerID[inContainer] = 239;
        else if (singleItem == kBlueFlag)
            containerID[inContainer] = 67;
        else if (singleItem == kRedFlag)
            containerID[inContainer] = 68;
        else if (singleItem == kGreenFlag)
            containerID[inContainer] = 69;
        else if (singleItem == kYellowFlag)
            containerID[inContainer] = 70;
        else if (singleItem == kNightVisionPotion)
            containerID[inContainer] = 72;
        else if (singleItem == kInvisibilityPotion)
            containerID[inContainer] = 72;
        else if (singleItem == kOpportunityPotion)
            containerID[inContainer] = 72;
        else if (singleItem == kNourishPotion)
            containerID[inContainer] = 72;
        else if (singleItem == kDragonTooth)
            containerID[inContainer] = 75;
        else if (singleItem == kSharkFin)
            containerID[inContainer] = 75;
        else if (singleItem == kCoal)
            containerID[inContainer] = 76;
        else if (singleItem == kAmber)
            containerID[inContainer] = 77;
        else if (singleItem == kAmberFossil)
            containerID[inContainer] = 240;
        else if (singleItem == kLionTooth)
            containerID[inContainer] = 75;
        else if (singleItem == kLionBalm)
            containerID[inContainer] = 95;
        else if (singleItem == kElectricEel)
            containerID[inContainer] = 78;
        else if (singleItem == kLog)
            containerID[inContainer] = 79;
        else if (singleItem == kPoisonGland)
            containerID[inContainer] = 80;
        else if (singleItem == kEmptyBottle)
            containerID[inContainer] = 81;
        else if (singleItem == kLesserHealPotion)
            containerID[inContainer] = 83;
        else if (singleItem == kGreaterHealPotion)
            containerID[inContainer] = 83;
        else if (singleItem == kFullHealPotion)
            containerID[inContainer] = 83;
        else if (singleItem == kGreaterManaPotion)
            containerID[inContainer] = 83;
        else if (singleItem == kWaterBottle)
            containerID[inContainer] = 83; // Dave
        else if (singleItem == kElixirTingle)
            containerID[inContainer] = 83;
        else if (singleItem == kLesserManaPotion)
            containerID[inContainer] = 84;
        else if (singleItem == kStrengthPotion)
            containerID[inContainer] = 84;
        else if (singleItem == kAgilityPotion)
            containerID[inContainer] = 84;
        else if (singleItem == kElevateMindPotion)
            containerID[inContainer] = 84;
        else if (singleItem == kElixirZimm)
            containerID[inContainer] = 84;
        else if (singleItem == kLesserDetoxifyPotion)
            containerID[inContainer] = 85;
        else if (singleItem == kGreaterDetoxifyPotion)
            containerID[inContainer] = 85;
        else if (singleItem == kFullDetoxifyPotion)
            containerID[inContainer] = 85;
        else if (singleItem == kRedCrystal)
            containerID[inContainer] = 87;
        else if (singleItem == kGreenCrystal)
            containerID[inContainer] = 88;
        else if (singleItem == kOrangeCrystal)
            containerID[inContainer] = 89;
        else if (singleItem == kYellowCrystal)
            containerID[inContainer] = 90;
        else if (singleItem == kBlackCrystal)
            containerID[inContainer] = 91;
        else if (singleItem == kPurpleCrystal)
            containerID[inContainer] = 92;
        else if (singleItem == kBlueCrystal)
            containerID[inContainer] = 93;
        else if (singleItem == kFireCrystal)
            containerID[inContainer] = 94;
        else if (singleItem == kPoison)
            containerID[inContainer] = 95;
        else if (singleItem == kElixirKapow)
            containerID[inContainer] = 95;
        else if (singleItem == kCandy)
            containerID[inContainer] = 98;
        else if (singleItem == kCurio1)
            containerID[inContainer] = 99;
        else if (singleItem == kCurio2)
            containerID[inContainer] = 100;
        else if (singleItem == kCurio3)
            containerID[inContainer] = 101;
        else if (singleItem == kCurioBig)
            containerID[inContainer] = 102;
        else if (singleItem == kSpiderEgg)
            containerID[inContainer] = 102;
        else if (singleItem == kCurioSmall)
            containerID[inContainer] = 103;
        else if (singleItem == kBody)
            containerID[inContainer] = 105;
        else if (singleItem == kGoldenBox)
            containerID[inContainer] = 106;
        else if (singleItem == kPureBlueCrystal)
            containerID[inContainer] = 107;
        else if (singleItem == kPureRedCrystal)
            containerID[inContainer] = 108;
        else if (singleItem == kPureYellowCrystal)
            containerID[inContainer] = 109;
        else if (singleItem == kPureOrangeCrystal)
            containerID[inContainer] = 110;
        else if (singleItem == kPureGreenCrystal)
            containerID[inContainer] = 111;
        else if (singleItem == kPurePurpleCrystal)
            containerID[inContainer] = 112;
        else if (singleItem == kPureFireCrystal)
            containerID[inContainer] = 113;
        else if (singleItem == kPureIceCrystal)
            containerID[inContainer] = 114;
        else if (singleItem == kPureBlackCrystal)
            containerID[inContainer] = 115;
        else if (singleItem == kBrigandHead)
            containerID[inContainer] = 116;
        else if (singleItem == kNPCPrivateerHead)
            containerID[inContainer] = 117;
        else if (singleItem == kSorcererHead)
            containerID[inContainer] = 117;
        else if (singleItem == kDragonEggGreen)
            containerID[inContainer] = 127;
        else if (singleItem == kDragonEggGold)
            containerID[inContainer] = 128;
        else if (singleItem == kDragonEggBlack)
            containerID[inContainer] = 129;
        else if (singleItem == kDragonEggRed)
            containerID[inContainer] = 130;
        else if (singleItem == kDragonEggBlue)
            containerID[inContainer] = 131;
        else if (singleItem == kDragonEggPurple)
            containerID[inContainer] = 132;
        else if (singleItem == kRustyNecklace)
            containerID[inContainer] = 139;
        else if (singleItem == kNeviaFlower)
            containerID[inContainer] = 140;
        else if (singleItem == kPureCrystalRing)
            containerID[inContainer] = 141;
        // Dave
        else if (singleItem == kRedRose)
            containerID[inContainer] = 143;
        else if (singleItem == kYellowRose)
            containerID[inContainer] = 144;
        else if (singleItem == kBlueRose)
            containerID[inContainer] = 145;
        else if (singleItem == kBlackRose)
            containerID[inContainer] = 146;
        else if (singleItem == kMushroom)
            containerID[inContainer] = 147;
        else if (singleItem == kRaft)
            containerID[inContainer] = 148;
        else if (singleItem == kMoldyBook)
            containerID[inContainer] = 149;
        else if (singleItem == kLogbook)
            containerID[inContainer] = 149;
        else if (singleItem == kRuinedBook)
            containerID[inContainer] = 149;
        else if (singleItem == kBookOfTheStars)
            containerID[inContainer] = 150;
        else if (singleItem == kBookOfBlood)
            containerID[inContainer] = 150;
        else if (singleItem == kTomeoftheLost)
            containerID[inContainer] = 150;
        else if (singleItem == kBookofFairyTales)
            containerID[inContainer] = 150;
        else if (singleItem == kBookOfTheDead)
            containerID[inContainer] = 151;
        else if (singleItem == kAncientTome)
            containerID[inContainer] = 152;
        else if (singleItem == kBookOfSky)
            containerID[inContainer] = 152;
        else if (singleItem == kBookofMoons)
            containerID[inContainer] = 152;
        else if (singleItem == kRedWine)
            containerID[inContainer] = 153;
        else if (singleItem == kMaraliWhiskey)
            containerID[inContainer] = 153;
        else if (singleItem == kRedNatesRotgutRum)
            containerID[inContainer] = 153;
        else if (singleItem == kElixirHeart)
            containerID[inContainer] = 153;
        else if (singleItem == kEggNog)
            containerID[inContainer] = 153;
        else if (singleItem == kBuckeyeBeer)
            containerID[inContainer] = 154;
        else if (singleItem == kMugOfAle)
            containerID[inContainer] = 154;
        else if (singleItem == kLerilinCremeale)
            containerID[inContainer] = 154;
        else if (singleItem == kMead)
            containerID[inContainer] = 154;
        else if (singleItem == kMirithPaleAle)
            containerID[inContainer] = 154;
        else if (singleItem == kLobster)
            containerID[inContainer] = 155;
        else if (singleItem == kSilverLeaf)
            containerID[inContainer] = 156;
        else if (singleItem == kJinkDoll)
            containerID[inContainer] = 157;
        else if (singleItem == kVoodooDoll)
            containerID[inContainer] = 158;
        else if (singleItem == kAndrisChampagne)
            containerID[inContainer] = 159;
        else if (singleItem == kRedNatesRotgutRum)
            containerID[inContainer] = 159;
        else if (singleItem == kWhiteWine)
            containerID[inContainer] = 159;
        else
            in_SetContainerImageTail(singleItem, inContainer);
    }

    if (fire)
    {
        containerID[inContainer] = 8;
        containerDecayTime[inContainer] = TickCount() + (5400);
    }

    if (permanentChest)
        containerID[inContainer] = 30;

    return (added);
}

#endif

#ifdef _SERVER
// ----------------------------------------------------------------- //
int in_BankItem(int i, int theItem, int count)
// ----------------------------------------------------------------- //

{
    int j;
    int k;
    int added = 0;
    TBoolean foundGroup = false;

    if ((theItem < 1) || (theItem > kMaxItemsUsed)) // paranoid error checking
        return (0);

    if (in_CanGroup(theItem))
    {
        for (j = 1; j < kMaxInventorySize; j++)
            if (player[i].bank[j].itemID == theItem)
            {
                foundGroup = true;

                for (k = 0; k < count; k++)
                    if (player[i].bank[j].itemCount < kMaxInventoryItemCount)
                    {
                        player[i].bank[j].itemCount++;
                        added++;
                    }
            }
    }

    if ((added == 0) && (foundGroup == false))
        for (j = 1; j < kMaxInventorySize; j++)
            if (player[i].bank[j].itemID == 0)
            {
                player[i].bank[j].itemID = theItem;
                player[i].bank[j].itemCount = count;
                added = count;
                break;
            }

    return (added);
}

#endif

// ----------------------------------------------------------------- //
UInt32 in_CanAddGoldtoInventory_c(UInt32 gold)
// ----------------------------------------------------------------- //

{
    // int                      gold1;
    // int                      gold2;
    UInt32 added = gold;

    if ((gold + in_GetGoldTotal(localInventory[0].itemID, localInventory[0].itemCount)) > kMaxGold)
        added = kMaxGold - in_GetGoldTotal(localInventory[0].itemID, localInventory[0].itemCount);

    return (added);
}

// ----------------------------------------------------------------- //
int in_CanAddtoInventory_c(int item, int count) // client
// ----------------------------------------------------------------- //

{
    int j;

    if ((item == 0) || (count == 0))
        return (0);

    if (itemList[item].itemType == kSpellType || itemList[item].itemType == kSpecialAttackType)
        return (true);

    if (in_CanGroup(item))
        for (j = 1; j < kMaxInventorySize; j++)
            if (localInventory[j].itemID == item)
            {
                int numberAdded = count;

                if (localInventory[j].itemCount + numberAdded > kMaxInventoryItemCount)
                    numberAdded = kMaxInventoryItemCount - localInventory[j].itemCount;

                return (numberAdded);
            }

    for (j = 1; j < kMaxInventorySize; j++)
        if (localInventory[j].itemID == 0)
        {
            if (in_CanGroup(item))
                return (count);
            else
                return (1);
        }

    return (0);
}

// ----------------------------------------------------------------- //
void in_ClearLocalInventory(void)
// ----------------------------------------------------------------- //

{
    int i;

    for (i = 0; i < kMaxInventorySize; i++)
    {
        localInventory[i].itemID = 0;
        localInventory[i].itemCount = 0;
        inventorySlotArmed[i] = false;
    }
}

// ----------------------------------------------------------------- //
void in_ClearPickUpPack(void)
// ----------------------------------------------------------------- //

{
    int i;

    strcpy(localContainerName, "");

    for (i = 0; i < kMaxInventorySize; i++)
    {
        pickUpInventory[i].itemID = 0;
        pickUpInventory[i].itemCount = 0;
    }
}

// ----------------------------------------------------------------- //
void in_ClearBank(void)
// ----------------------------------------------------------------- //

{
    int i;

    for (i = 0; i < kMaxInventorySize; i++)
    {
        bankInventory[i].itemID = 0;
        bankInventory[i].itemCount = 0;
    }
}

// ----------------------------------------------------------------- //
int in_GetEmptyContainer(void)
// ----------------------------------------------------------------- //

{
#ifdef _SERVER
    int i;

    for (i = 1; i < kMaxContainers; i++)
        if (containerEmpty[i])
        {
            in_ClearContainer(i); // poranoid error checking
            containerLock[i] = 0;
            containerTrap[i] = 0;
            containerMagicLock[i] = 0;
            containerMagicTrap[i] = 0;
            strcpy(containerName[i], "");
            strcpy(containerGift[i], "");
            strcpy(containerTrapName[i], "");
            strcpy(containerMagicTrapName[i], "");
            return (i);
            break;
        }

    return (-1);

#else
    return -1;
#endif
}

// ----------------------------------------------------------------- //
void in_InitializeContainers(void)
// ----------------------------------------------------------------- //

{
    int i;
    int j;
    int x;
    int y;
    // int                              r; // beta
    // int                              c;
    // int                              a;
    // int               rare;

    in_ClearLocalInventory();
    in_ClearBank();
    in_ClearPickUpPack();
    strcpy(localContainerName, "");

    for (i = 0; i < kMaxInventorySize; i++)
    {
        makeList[i].itemID = 0;
        makeList[i].itemCount = 0;
    }

#ifdef _SERVER

    for (x = 0; x < kMapWidth; x++)
        for (y = 0; y < kMapHeight; y++)
            containerMap[x][y] = 0;

    for (i = 0; i < kMaxContainers; i++)
    {
        for (j = 0; j < kMaxInventorySize; j++)
        {
            container[i][j].itemID = 0;
            container[i][j].itemCount = 0;
        }

        containerID[i] = 0;

        containerEmpty[i] = true;
        containerDecayTime[i] = 0;
        containerRow[i] = 0;
        containerCol[i] = 0;
        containerLock[i] = 0;
        containerTrap[i] = 0;
        containerSpawnType[i] = 0;
        containerMagicLock[i] = 0;
        containerMagicTrap[i] = 0;
        containerHidden[i] = false;
        strcpy(containerName[i], "");
        strcpy(containerGift[i], "");
        strcpy(containerTrapName[i], "");
        strcpy(containerMagicTrapName[i], "");
    }

    for (i = 0; i < kMaxTracks; i++)
    {
        tracksID[i] = 0;
        tracksDecayTime[i] = 0;
        tracksRow[i] = 0;
        tracksCol[i] = 0;
        strcpy(tracksNote[i], "");
        strcpy(tracksGift[i], "");
    }

    currentNumberOfContainers = 1;
    currentNumberOfTracks = 1;
    treasureSpawnTime = 0;
#endif
}

// ----------------------------------------------------------------- //
TBoolean in_CanGroup(int item)
// ----------------------------------------------------------------- //

{

    if (item == 0)
        return (false); // 018

    if (it_IsQuest(item))
        return (false);

    if (it_IsWeapon(item))
        return (false);

    if (it_IsArmor(item, false))
        return (false);

    // Dave kMountType

    if (itemList[item].itemType == kMountType)
        return (false);

    if (itemList[item].itemType == kMagicRobeType)
        return (false);

    if (itemList[item].itemType == kLesserRingType)
        return (false);

    return (true);
}

#ifdef __cplusplus
}
#endif
