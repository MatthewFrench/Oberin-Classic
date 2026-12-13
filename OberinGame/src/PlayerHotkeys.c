/********************************************************************************/
/* INCLUDES
****************************************************************************** */
#include "PlayerHotkeys.h"
#include "Toolbox.h"
#include "FileIO.h"
#include "Inventory.h"
#include "Items.h"
#include "Common.h"
#include "Network.h"
#include "Graphics.h"

#ifdef __cplusplus
extern "C" {
#endif

/********************************************************************************/
/* LOCAL HOTKEY PROPERTIES
*******************************************************************************/
#ifndef _SERVER
    PlayerHotkeyArray localHotkeys;
    char localHotkeyUsername[kStringLength];
#endif

/********************************************************************************/
/* EXTERNAL PROPERTIES
*******************************************************************************/
extern char playerText[kStringLength];
extern int playerAction;
extern TBoolean playerDead;
extern itemType itemList[kMaxItems];
extern inventoryType localInventory[kMaxInventorySize];

/********************************************************************************/
/* Initialise a hotkey array
*******************************************************************************/
void plh_Initialize(PlayerHotkeyArray *array)
{
    array->array = (PlayerHotkeyItem*)malloc(0 * sizeof(PlayerHotkeyItem));
    array->used = 0;
    array->size = 0;
}

/********************************************************************************/
/* Insert item into the hotkey array
*******************************************************************************/
void plh_InsertHotkey(PlayerHotkeyArray *array, PlayerHotkeyItem item)
{
    if (array->used == array->size)
    {
        if (array->size < 1)
        {
            array->size = 2;
        }
        else
        {
            array->size *= 2;
        }

        array->array = (PlayerHotkeyItem*)realloc(array->array, array->size * sizeof(PlayerHotkeyItem));
    }

    array->array[array->used++] = item;
}

/********************************************************************************/
/* Attempt to change an item in the array
 Otherwise, add a new item
*******************************************************************************/
void plh_AddOrChangeHotkey(PlayerHotkeyArray *array, PlayerHotkeyItem item)
{
    int i;

    for (i = 0; i < array->used; i++)
    {
        PlayerHotkeyItem found = array->array[i];
        if (found.modifierKey == item.modifierKey && found.keyCode == item.keyCode)
        {
            array->array[i] = item;
            return;
        }
    }

    plh_InsertHotkey(array, item);
}

/********************************************************************************/
/* Free the hotkey array
*******************************************************************************/
void plh_Free(PlayerHotkeyArray *array)
{
    char temp[kStringLength];
    char text[kStringLength];

    if (array->size > 0 && array->array != NULL)
    {
        free(array->array);
        array->array = NULL;
        array->used = 0;
        array->size = 0;
    }
}

/********************************************************************************/
/* Display all the hotkeys in the hotkey
*******************************************************************************/
void plh_List(PlayerHotkeyArray *array)
{
    // Initialise variables
    char text[kStringLength];
    char temp[kStringLength];
    int i;

    fi_WriteToDebuggerLog("Display current hotkeys available to the client: ");

    strcpy(text, "Size: ");
    tb_IntegerToString((int)array->size, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);

    strcpy(text, "Used: ");
    tb_IntegerToString((int)array->used, temp);
    strcat(text, temp);
    fi_WriteToDebuggerLog(text);

    for (i = 0; i < (int)array->used; i++)
    {
        strcpy(text, "Hotkey ");
        tb_IntegerToString(i, temp);
        strcat(text, temp);
        strcat(text, ":");
        fi_WriteToDebuggerLog(text);

        strcpy(text, "Action id: ");
        tb_IntegerToString((int)array->array[i].actionId, temp);
        strcat(text, temp);
        fi_WriteToDebuggerLog(text);

        strcpy(text, "Key code: ");
        tb_IntegerToString((int)array->array[i].keyCode, temp);
        strcat(text, temp);
        fi_WriteToDebuggerLog(text);

        strcpy(text, "Modifier key: ");
        tb_IntegerToString((int)array->array[i].modifierKey, temp);
        strcat(text, temp);
        fi_WriteToDebuggerLog(text);

        strcpy(text, "Text: ");
        strcat(text, array->array[i].text);
        fi_WriteToDebuggerLog(text);

        fi_WriteToDebuggerLog("    ");
    }

    fi_WriteToDebuggerLog("End of hotkeys.");
}

#ifndef _SERVER
/********************************************************************************/
/* Free the hotkey array
*******************************************************************************/
TBoolean plh_HandleHotkeyPressed(int keyCode, TBoolean useHotkeys, TBoolean enteringText)
{
    // Initialise variables
    char text[kStringLength];
    char temp[kStringLength];

    int i;
    TBoolean handleHotkey = true;
    TBoolean localHotkeyFound = false;
    TBoolean functionKeyPressed = false;
    TBoolean ctrlKey = false;
    TBoolean optionKey = false;
    TBoolean shiftKey = false;
    PlayerHotkeyItem hotkey;

    // Check if an fkey was pressed, this should always interrupt typing
    if (keyCode == Function1Key || keyCode == Function2Key || keyCode == Function3Key || keyCode == Function4Key || keyCode == Function5Key || keyCode == Function6Key || keyCode == Function7Key || keyCode == Function8Key || keyCode == Function9Key || keyCode == Function10Key || keyCode == Function11Key || keyCode == Function11Key || keyCode == Function12Key || keyCode == Function13Key || keyCode == Function14Key || keyCode == Function15Key)
    {
        functionKeyPressed = true;
    }

    // Mode 1: only fkeys
    if (useHotkeys == false || (useHotkeys == true && enteringText == true))
    {
        if (functionKeyPressed == false)
        {
            handleHotkey = false;
        }
    }

    // Verify if hotkey pressing is allowed
    if (handleHotkey == false)
    {
        return functionKeyPressed;
    }

    // Get the modifier keys
    ctrlKey = tb_IsKeyDown(ControlKey);
    optionKey = tb_IsKeyDown(OptionKey);
    shiftKey = tb_IsKeyDown(ShiftKey);

    // Cant have more then one modifier key pressed
    if ((ctrlKey && optionKey) || (ctrlKey && shiftKey) || (optionKey && shiftKey))
    {
        return functionKeyPressed;
    }

    // Loop over the hotkeys to find the pressed hotkey
    for (i = 0; i < (int)localHotkeys.used; i++)
    {
        if ((int)localHotkeys.array[i].keyCode != keyCode)
        {
            continue;
        }

        // No modifier key
        if ((int)localHotkeys.array[i].modifierKey == 0 && !ctrlKey && !optionKey && !shiftKey)
        {
            hotkey = localHotkeys.array[i];
            localHotkeyFound = true;
            break;
        }
        // Control modifier key
        else if ((int)localHotkeys.array[i].modifierKey == ControlKey && ctrlKey && !optionKey && !shiftKey)
        {
            hotkey = localHotkeys.array[i];
            localHotkeyFound = true;
            break;
        }
        // Option key
        else if ((int)localHotkeys.array[i].modifierKey == OptionKey && !ctrlKey && optionKey && !shiftKey)
        {
            hotkey = localHotkeys.array[i];
            localHotkeyFound = true;
            break;
        }
        // Shift key
        else if ((int)localHotkeys.array[i].modifierKey == ShiftKey && !ctrlKey && !optionKey && shiftKey)
        {
            hotkey = localHotkeys.array[i];
            localHotkeyFound = true;
            break;
        }
    }

    // Verify if a hotkey was found
    if (localHotkeyFound == false)
    {
        return functionKeyPressed;
    }

    // Handle text message
    if (hotkey.actionId == 0)
    {
        if (hotkey.text[0] == '+' || hotkey.text[0] == '.' || hotkey.text[0] == '/' || playerAction != 0)
        {
            strcpy(playerText, hotkey.text);
            ParseInputString();
        }
        else
        {
            nw_SendTextToHost(hotkey.text);
        }
    }
    else
    {
        switch (itemList[(int)hotkey.actionId].itemType)
        {
        case kSpellType:
        case kSpecialAttackType:
            it_TryToMakeItem((int)hotkey.actionId, true);
            break;
        case kPotionType:
            plh_DrinkPotion((int)hotkey.actionId);
            break;
        default:
            break;
        }
    }

    return true;
}

/********************************************************************************/
/* Attempt to drink a potion
*******************************************************************************/
void plh_DrinkPotion(int id)
{
    // Initialise properties
    int slot;

    // Verify if player is dead
    if (playerDead)
    {
        return;
    }

    for (slot = 1; slot < kMaxInventorySize; slot++)
    {
        if (localInventory[slot].itemID == id && localInventory[slot].itemCount > 0)
        {
            in_ConsumeInventorySlot(slot);
            break;
        }
    }
}

/********************************************************************************/
/* Attempt to bind a botkey
*******************************************************************************/
int plh_TryBindHotkey(char *playerText)
{
    // Initialise properties
    PlayerHotkeyItem hotkey;
    int positionIndex = 6;
    char temp[kStringLength];

    char txtResult[kStringLength];
    char txtAction[kStringLength];
    char txtKey[kStringLength];
    char txtModifier[kStringLength];
    strcpy(txtResult, "");
    strcpy(txtAction, "");
    strcpy(txtKey, "");
    strcpy(txtModifier, "");

    // Set default hotkey properties
    strcpy(hotkey.text, "");
    hotkey.actionId = 0;
    hotkey.keyCode = 0;
    hotkey.modifierKey = 0;

    // Remove '/bind '
    tb_CopyStringAt(playerText, temp, positionIndex);

    // Get the modifier keys
    if (strstr(temp, "SHIFT") || strstr(temp, "shift"))
    {
        strcpy(txtModifier, "SHIFT");
        hotkey.modifierKey = ShiftKey;
        positionIndex += 6;
    }
    else if (strstr(temp, "CTRL") || strstr(temp, "ctrl"))
    {
        strcpy(txtModifier, "CTRL");
        hotkey.modifierKey = ControlKey;
        positionIndex += 5;
    }
    else if (strstr(temp, "OPTION") || strstr(temp, "option"))
    {
        strcpy(txtModifier, "OPTION");
        hotkey.modifierKey = OptionKey;
        positionIndex += 7;
    }

    // Verify if a modifier key was selected
    // if yes, remove modifier key from string
    if (hotkey.modifierKey != 0)
    {
        // Verify length
        if (positionIndex >= strlen(playerText))
        {
            return 0;
        }

        // Remove modifier key
        tb_CopyStringAt(playerText, temp, positionIndex);
    }

    // Get the keycode
    // function keys
    if (strstr(temp, "F1") || strstr(temp, "f1"))
    {
        strcpy(txtKey, "F1");
        positionIndex += 3;
        hotkey.keyCode = Function1Key;
    }
    else if (strstr(temp, "F2") || strstr(temp, "f2"))
    {
        strcpy(txtKey, "F2");
        positionIndex += 3;
        hotkey.keyCode = Function2Key;
    }
    else if (strstr(temp, "F3") || strstr(temp, "f3"))
    {
        strcpy(txtKey, "F3");
        positionIndex += 3;
        hotkey.keyCode = Function3Key;
    }
    else if (strstr(temp, "F4") || strstr(temp, "f4"))
    {
        strcpy(txtKey, "F4");
        positionIndex += 3;
        hotkey.keyCode = Function4Key;
    }
    else if (strstr(temp, "F5") || strstr(temp, "f5"))
    {
        strcpy(txtKey, "F5");
        positionIndex += 3;
        hotkey.keyCode = Function5Key;
    }
    else if (strstr(temp, "F6") || strstr(temp, "f6"))
    {
        strcpy(txtKey, "F6");
        positionIndex += 3;
        hotkey.keyCode = Function6Key;
    }
    else if (strstr(temp, "F7") || strstr(temp, "f7"))
    {
        strcpy(txtKey, "F7");
        positionIndex += 3;
        hotkey.keyCode = Function7Key;
    }
    else if (strstr(temp, "F8") || strstr(temp, "f8"))
    {
        strcpy(txtKey, "F8");
        positionIndex += 3;
        hotkey.keyCode = Function8Key;
    }
    else if (strstr(temp, "F9") || strstr(temp, "f9"))
    {
        strcpy(txtKey, "F9");
        positionIndex += 3;
        hotkey.keyCode = Function9Key;
    }
    else if (strstr(temp, "F10") || strstr(temp, "f10"))
    {
        strcpy(txtKey, "F10");
        positionIndex += 3;
        hotkey.keyCode = Function10Key;
    }
    else if (strstr(temp, "F11") || strstr(temp, "f11"))
    {
        strcpy(txtKey, "F11");
        positionIndex += 3;
        hotkey.keyCode = Function11Key;
    }
    else if (strstr(temp, "F12") || strstr(temp, "f12"))
    {
        strcpy(txtKey, "F12");
        positionIndex += 3;
        hotkey.keyCode = Function12Key;
    }
    else if (strstr(temp, "F13") || strstr(temp, "f13"))
    {
        strcpy(txtKey, "F13");
        positionIndex += 3;
        hotkey.keyCode = Function13Key;
    }
    else if (strstr(temp, "F14") || strstr(temp, "f14"))
    {
        strcpy(txtKey, "F14");
        positionIndex += 3;
        hotkey.keyCode = Function14Key;
    }
    else if (strstr(temp, "F15") || strstr(temp, "f15"))
    {
        strcpy(txtKey, "F15");
        positionIndex += 3;
        hotkey.keyCode = Function15Key;
    }
    // a-z
    // else if (temp[0] == 'A' || temp[0] == 'a')
    // {
    // positionIndex += 2;
    // hotkey.keyCode = AKey;
    // }
    // else if (temp[0] == 'B' || temp[0] == 'b')
    // {
    // positionIndex += 2;
    // hotkey.keyCode = BKey;
    // }
    // else if (temp[0] == 'C' || temp[0] == 'c')
    // {
    // positionIndex += 2;
    // hotkey.keyCode = CKey;
    // }
    // else if (temp[0] == 'D' || temp[0] == 'd')
    // {
    // positionIndex += 2;
    // hotkey.keyCode = DKey;
    // }
    // else if (temp[0] == 'E' || temp[0] == 'e')
    // {
    // positionIndex += 2;
    // hotkey.keyCode = EKey;
    // }
    // else if (temp[0] == 'F' || temp[0] == 'f')
    // {
    // positionIndex += 2;
    // hotkey.keyCode = FKey;
    // }
    // else if (temp[0] == 'G' || temp[0] == 'g')
    // {
    // positionIndex += 2;
    // hotkey.keyCode = GKey;
    // }
    // else if (temp[0] == 'H' || temp[0] == 'h')
    // {
    // positionIndex += 2;
    // hotkey.keyCode = HKey;
    // }
    // else if (temp[0] == 'I' || temp[0] == 'i')
    // {
    // positionIndex += 2;
    // hotkey.keyCode = IKey;
    // }
    // else if (temp[0] == 'J' || temp[0] == 'j')
    // {
    // positionIndex += 2;
    // hotkey.keyCode = JKey;
    // }
    // else if (temp[0] == 'K' || temp[0] == 'k')
    // {
    // positionIndex += 2;
    // hotkey.keyCode = KKey;
    // }
    // else if (temp[0] == 'L' || temp[0] == 'l')
    // {
    // positionIndex += 2;
    // hotkey.keyCode = LKey;
    // }
    // else if (temp[0] == 'M' || temp[0] == 'm')
    // {
    // positionIndex += 2;
    // hotkey.keyCode = MKey;
    // }
    // else if (temp[0] == 'N' || temp[0] == 'n')
    // {
    // positionIndex += 2;
    // hotkey.keyCode = NKey;
    // }
    // else if (temp[0] == 'O' || temp[0] == 'o')
    // {
    // positionIndex += 2;
    // hotkey.keyCode = OKey;
    // }
    // else if (temp[0] == 'P' || temp[0] == 'p')
    // {
    // positionIndex += 2;
    // hotkey.keyCode = PKey;
    // }
    // else if (temp[0] == 'Q' || temp[0] == 'q')
    // {
    // positionIndex += 2;
    // hotkey.keyCode = QKey;
    // }
    // else if (temp[0] == 'R' || temp[0] == 'r')
    // {
    // positionIndex += 2;
    // hotkey.keyCode = RKey;
    // }
    // else if (temp[0] == 'S' || temp[0] == 's')
    // {
    // positionIndex += 2;
    // hotkey.keyCode = SKey;
    // }
    // else if (temp[0] == 'T' || temp[0] == 't')
    // {
    // positionIndex += 2;
    // hotkey.keyCode = TKey;
    // }
    // else if (temp[0] == 'U' || temp[0] == 'u')
    // {
    // positionIndex += 2;
    // hotkey.keyCode = UKey;
    // }
    // else if (temp[0] == 'V' || temp[0] == 'v')
    // {
    // positionIndex += 2;
    // hotkey.keyCode = VKey;
    // }
    // else if (temp[0] == 'W' || temp[0] == 'w')
    // {
    // positionIndex += 2;
    // hotkey.keyCode = WKey;
    // }
    // else if (temp[0] == 'X' || temp[0] == 'x')
    // {
    // positionIndex += 2;
    // hotkey.keyCode = XKey;
    // }
    // else if (temp[0] == 'Y' || temp[0] == 'y')
    // {
    // positionIndex += 2;
    // hotkey.keyCode = YKey;
    // }
    // else if (temp[0] == 'Z' || temp[0] == 'z')
    // {
    // positionIndex += 2;
    // hotkey.keyCode = ZKey;
    // }
    // Numbers
    else if (temp[0] == '0')
    {
        strcpy(txtKey, "0");
        positionIndex += 2;
        hotkey.keyCode = ZeroKey;
    }
    else if (temp[0] == '1')
    {
        strcpy(txtKey, "1");
        positionIndex += 2;
        hotkey.keyCode = OneKey;
    }
    else if (temp[0] == '2')
    {
        strcpy(txtKey, "2");
        positionIndex += 2;
        hotkey.keyCode = TwoKey;
    }
    else if (temp[0] == '3')
    {
        strcpy(txtKey, "3");
        positionIndex += 2;
        hotkey.keyCode = ThreeKey;
    }
    else if (temp[0] == '4')
    {
        strcpy(txtKey, "4");
        positionIndex += 2;
        hotkey.keyCode = FourKey;
    }
    else if (temp[0] == '5')
    {
        strcpy(txtKey, "5");
        positionIndex += 2;
        hotkey.keyCode = FiveKey;
    }
    else if (temp[0] == '6')
    {
        strcpy(txtKey, "6");
        positionIndex += 2;
        hotkey.keyCode = SixKey;
    }
    else if (temp[0] == '7')
    {
        strcpy(txtKey, "7");
        positionIndex += 2;
        hotkey.keyCode = SevenKey;
    }
    else if (temp[0] == '8')
    {
        strcpy(txtKey, "8");
        positionIndex += 2;
        hotkey.keyCode = EightKey;
    }
    else if (temp[0] == '9')
    {
        strcpy(txtKey, "9");
        positionIndex += 2;
        hotkey.keyCode = NineKey;
    }
    else
    {
        return 0;
    }

    // Verify length
    if (positionIndex >= strlen(playerText))
    {
        return 0;
    }

    // Remove hotkey keycode
    tb_CopyStringAt(playerText, temp, positionIndex);

    // Remove padding from the remaining string
    tb_DeleteStringPadding(temp);

    // Verify string
    if (strcmp(temp, "") == 0)
    {
        return 0;
    }

    /*
     * Magery Cleric
     */
    if (strcmp(temp, "/lesser heal") == 0)
    {
        hotkey.actionId = kLesserHealSpell;
    }
    else if (strcmp(temp, "/lesser detoxify") == 0)
    {
        hotkey.actionId = kLesserDetoxifySpell;
    }
    else if (strcmp(temp, "/elevate mind") == 0)
    {
        hotkey.actionId = kElevateMindSpell;
    }
    else if (strcmp(temp, "/strength") == 0)
    {
        hotkey.actionId = kStrengthSpell;
    }
    else if (strcmp(temp, "/greater heal") == 0)
    {
        hotkey.actionId = kGreaterHealSpell;
    }
    else if (strcmp(temp, "/greater detoxify") == 0)
    {
        hotkey.actionId = kGreaterDetoxifySpell;
    }
    else if (strcmp(temp, "/agility") == 0)
    {
        hotkey.actionId = kAgilitySpell;
    }
    else if (strcmp(temp, "/reflective armor") == 0)
    {
        hotkey.actionId = kReflectiveArmorSpell;
    }
    else if (strcmp(temp, "/magic reflection") == 0)
    {
        hotkey.actionId = kMagicReflectionSpell;
    }
    else if (strcmp(temp, "/remove curse") == 0)
    {
        hotkey.actionId = kRemoveCurseSpell;
    }
    else if (strcmp(temp, "/full detoxify") == 0)
    {
        hotkey.actionId = kFullDetoxifySpell;
    }
    else if (strcmp(temp, "/turn undead") == 0)
    {
        hotkey.actionId = kTurnUndeadSpell;
    }
    else if (strcmp(temp, "/full heal") == 0)
    {
        hotkey.actionId = kFullHealSpell;
    }
    else if (strcmp(temp, "/resurrect") == 0)
    {
        hotkey.actionId = kResurrectSpell;
    }
    else if (strcmp(temp, "/mass heal") == 0)
    {
        hotkey.actionId = kMassHealSpell;
    }
    else if (strcmp(temp, "/smite") == 0)
    {
        hotkey.actionId = kSmiteSpell;
    }

    /*
     * Magery Druid
     */
    else if (strcmp(temp, "/reveal") == 0)
    {
        hotkey.actionId = kRevealSpell;
    }
    else if (strcmp(temp, "/heal pet") == 0)
    {
        hotkey.actionId = kHealPetSpell;
    }
    else if (strcmp(temp, "/night vision") == 0)
    {
        hotkey.actionId = kNightVisionSpell;
    }
    else if (strcmp(temp, "/invisibility") == 0)
    {
        hotkey.actionId = kInvisibilitySpell;
    }
    else if (strcmp(temp, "/create food") == 0)
    {
        hotkey.actionId = kCreateFoodSpell;
    }
    else if (strcmp(temp, "/calm") == 0)
    {
        hotkey.actionId = kCalmSpell;
    }
    else if (strcmp(temp, "/summon pet") == 0)
    {
        hotkey.actionId = kSummonPetSpell;
    }
    else if (strcmp(temp, "/lesser shapeshift") == 0)
    {
        hotkey.actionId = kShapeshiftLesserSpell;
    }
    else if (strcmp(temp, "/teleport") == 0)
    {
        hotkey.actionId = kTeleportSpell;
    }
    else if (strcmp(temp, "/summon creature") == 0)
    {
        hotkey.actionId = kSummonCreatureSpell;
    }
    else if (strcmp(temp, "/provocation") == 0)
    {
        hotkey.actionId = kProvocationSpell;
    }
    else if (strcmp(temp, "/shapeshift") == 0)
    {
        hotkey.actionId = kShapeshiftSpell;
    }
    else if (strcmp(temp, "/opportunity") == 0)
    {
        hotkey.actionId = kOpportunitySpell;
    }
    else if (strcmp(temp, "/greater summon creature") == 0)
    {
        hotkey.actionId = kGreaterSummonCreatureSpell;
    }
    else if (strcmp(temp, "/greater shapeshift") == 0)
    {
        hotkey.actionId = kShapeshiftGreaterSpell;
    }
    else if (strcmp(temp, "/shapeshift dragon") == 0)
    {
        hotkey.actionId = kShapeshiftDragonSpell;
    }
    else if (strcmp(temp, "/shapeshift all") == 0)
    {
        hotkey.actionId = kShapeshiftAllSpell;
    }
    else if (strcmp(temp, "/pacify") == 0)
    {
        hotkey.actionId = kPacifySpell;
    }

    /*
     * Magery Wizard
     */
    else if (strcmp(temp, "/simple mind") == 0)
    {
        hotkey.actionId = kSimpleMindSpell;
    }
    else if (strcmp(temp, "/magic arrow") == 0)
    {
        hotkey.actionId = kMagicMissileSpell;
    }
    else if (strcmp(temp, "/clumsy") == 0)
    {
        hotkey.actionId = kClumsySpell;
    }
    else if (strcmp(temp, "/weaken") == 0)
    {
        hotkey.actionId = kWeakenSpell;
    }
    else if (strcmp(temp, "/poison") == 0)
    {
        hotkey.actionId = kPoisonSpell;
    }
    else if (strcmp(temp, "/magic trap") == 0)
    {
        hotkey.actionId = kMagicTrapSpell;
    }
    else if (strcmp(temp, "/magic disarm") == 0)
    {
        hotkey.actionId = kMagicDisarmSpell;
    }
    else if (strcmp(temp, "/explosion") == 0)
    {
        hotkey.actionId = kExplosionSpell;
    }
    else if (strcmp(temp, "/paralyze") == 0)
    {
        hotkey.actionId = kParalyzeSpell;
    }
    else if (strcmp(temp, "/lightning bolt") == 0)
    {
        hotkey.actionId = kLightningBoltSpell;
    }
    else if (strcmp(temp, "/fire field") == 0)
    {
        hotkey.actionId = kFireFieldSpell;
    }
    else if (strcmp(temp, "/drain mana") == 0)
    {
        hotkey.actionId = kDrainManaSpell;
    }
    else if (strcmp(temp, "/disorient") == 0)
    {
        hotkey.actionId = kDisorientationSpell;
    }
    else if (strcmp(temp, "/paralyze field") == 0)
    {
        hotkey.actionId = kParalyzeFieldSpell;
    }
    else if (strcmp(temp, "/poison field") == 0)
    {
        hotkey.actionId = kPoisonFieldSpell;
    }
    else if (strcmp(temp, "/fireball") == 0)
    {
        hotkey.actionId = kFireballSpell;
    }
    else if (strcmp(temp, "/disorient field") == 0)
    {
        hotkey.actionId = kDisorientFieldSpell;
    }

    /*
     * Special Fighter
     */
    else if (strcmp(temp, "/challenging strike") == 0)
    {
        hotkey.actionId = kAttackTaunt;
    }
    else if (strcmp(temp, "/double strike") == 0)
    {
        hotkey.actionId = kAttackDoubleStrike;
    }
    else if (strcmp(temp, "/battle ready") == 0)
    {
        hotkey.actionId = kAttackQuickDraw;
    }
    else if (strcmp(temp, "/lesser defensive stance") == 0)
    {
        hotkey.actionId = kAttackLesserDefense;
    }
    else if (strcmp(temp, "/knockback") == 0)
    {
        hotkey.actionId = kAttackKnockback;
    }
    else if (strcmp(temp, "/rage") == 0)
    {
        hotkey.actionId = kAttackRage;
    }
    else if (strcmp(temp, "/booming blow") == 0)
    {
        hotkey.actionId = kBoomingBlow;
    }
    else if (strcmp(temp, "/greater defensive stance") == 0)
    {
        hotkey.actionId = kAttackGreaterDefense;
    }

    /*
     * Special Ranger
     */
    else if (strcmp(temp, "/double shot") == 0)
    {
        hotkey.actionId = kAttackDoubleShot;
    }
    else if (strcmp(temp, "/rangers swiftness") == 0)
    {
        hotkey.actionId = kAttackRangerSwiftness;
    }
    else if (strcmp(temp, "/escape move") == 0)
    {
        hotkey.actionId = kAttackEscapeMove;
    }
    else if (strcmp(temp, "/aimed shot") == 0)
    {
        hotkey.actionId = kAttackAimedShot;
    }
    else if (strcmp(temp, "/discombobulating blow") == 0)
    {
        hotkey.actionId = kAttackPoleStrike;
    }
    else if (strcmp(temp, "/grappling shot") == 0)
    {
        hotkey.actionId = kAttackGrapplingShot;
    }

    /*
     * Special Rogue
     */
    else if (strcmp(temp, "/instant strike") == 0)
    {
        hotkey.actionId = kAttackInstantStrike;
    }
    else if (strcmp(temp, "/sting") == 0)
    {
        hotkey.actionId = kAttackSting;
    }
    else if (strcmp(temp, "/explosive dust") == 0)
    {
        hotkey.actionId = kAttackVial;
    }
    else if (strcmp(temp, "/backstab") == 0)
    {
        hotkey.actionId = kAttackBackstab;
    }
    else if (strcmp(temp, "/decimate") == 0)
    {
        hotkey.actionId = kAttackDecimate;
    }

    /*
     * Potions
     */
    else if (strcmp(temp, "/lesser heal potion") == 0)
    {
        hotkey.actionId = kLesserHealPotion;
    }
    else if (strcmp(temp, "/greater heal potion") == 0)
    {
        hotkey.actionId = kGreaterHealPotion;
    }
    else if (strcmp(temp, "/full heal potion") == 0)
    {
        hotkey.actionId = kFullHealPotion;
    }
    else if (strcmp(temp, "/lesser mana potion") == 0)
    {
        hotkey.actionId = kLesserManaPotion;
    }
    else if (strcmp(temp, "/greater mana potion") == 0)
    {
        hotkey.actionId = kGreaterManaPotion;
    }
    else if (strcmp(temp, "/lesser detoxify potion") == 0)
    {
        hotkey.actionId = kLesserDetoxifyPotion;
    }
    else if (strcmp(temp, "/greater detoxify potion") == 0)
    {
        hotkey.actionId = kGreaterDetoxifyPotion;
    }
    else if (strcmp(temp, "/full detoxify potion") == 0)
    {
        hotkey.actionId = kFullDetoxifyPotion;
    }
    else if (strcmp(temp, "/strength potion") == 0)
    {
        hotkey.actionId = kStrengthPotion;
    }
    else if (strcmp(temp, "/agility potion") == 0)
    {
        hotkey.actionId = kAgilityPotion;
    }
    else if (strcmp(temp, "/elevate mind potion") == 0)
    {
        hotkey.actionId = kElevateMindPotion;
    }
    else if (strcmp(temp, "/night vision potion") == 0)
    {
        hotkey.actionId = kNightVisionPotion;
    }
    else if (strcmp(temp, "/invisibility potion") == 0)
    {
        hotkey.actionId = kInvisibilityPotion;
    }
    else if (strcmp(temp, "/nourish potion") == 0)
    {
        hotkey.actionId = kNourishPotion;
    }
    else if (strcmp(temp, "/opportunity potion") == 0)
    {
        hotkey.actionId = kOpportunityPotion;
    }

    /*
     * Text message, skill or command
     */
    else
    {
        strcpy(hotkey.text, temp);
    }

    // Verify the hotkey
    if (hotkey.keyCode == 0)
    {
        return 0;
    }

    // Display result to user
    strcpy(txtResult, "Bound ");
    if (hotkey.actionId > 0)
    {
        in_GetItemName((int)hotkey.actionId, txtAction, 1);
        strcat(txtResult, txtAction);
        strcat(txtResult, " to ");
    }
    else
    {
        strcat(txtResult, "\"");
        strcat(txtResult, temp);
        strcat(txtResult, "\" to ");
    }

    if (hotkey.modifierKey != 0)
    {
        strcat(txtResult, txtModifier);
        strcat(txtResult, " + ");
    }

    strcat(txtResult, txtKey);
    strcat(txtResult, ".");

    gr_AddText(txtResult, false, true);

    // Add new hotkey item to local hotkey array
    plh_AddOrChangeHotkey(&localHotkeys, hotkey);

    // Send the hotkey to the server
    nw_SendPlayerHotkeyToServer(hotkey);

    return 1;
}

void plh_ListLocal()
{
    plh_List(&localHotkeys);
}
#endif

#ifdef __cplusplus
}
#endif
