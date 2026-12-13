#include <SDL3/SDL.h>

#include "Globals.h"

#include "Toolbox.h"
#include "Common.h"
#include "FileIO.h"
#include "Players.h"
#include "PlayerHotkeys.h"
#include "Creatures.h"
#include "Graphics.h"
#include "Items.h"
#include "Inventory.h"
#include "Skills.h"
#include "GameText.h"
#include "Shops.h"
#include "CustomTrades.h"
#include "CreatureTriggers.h"
#include "Npc.h"
#include "Resource.h"
#include "CharacterCreationAvailability.h"
#include "AccountLoadParity.h"
#include "AccountPersistenceCBridge.h"
#include "RuntimePaths.h"
#include "TextLog.h"
#include "ServerRuntimeConfig.h"
#include "ServerNotificationService.h"
#include "md5.h"
#include <stdio.h>
#include <time.h>
#include <string.h>
#include <sys/stat.h>


static bool fi_PathExists(const char* path)
{
    if (path == NULL || path[0] == '\0')
    {
        return false;
    }

    struct stat statBuffer;
    return stat(path, &statBuffer) == 0;
}

static void fi_GetHealthbarSettingsPath(char* filename, size_t filenameSize, bool forWrite)
{
    const char* fallbackPaths[] = {
        "/persistent/Oberin Prefs/Healthbar Settings.txt",
        "/persistent/Healthbar Settings.txt",
        "/libsdl/Oberin/Oberin/Healthbar Settings.txt",
        "/Healthbar Settings.txt",
        NULL
    };


    char* prefPath = SDL_GetPrefPath("Oberin", "Oberin");
    if (!prefPath)
    {
        snprintf(filename, filenameSize, "%s", fallbackPaths[2]);
        return;
    }

    snprintf(filename, filenameSize, "%sHealthbar Settings.txt", prefPath);
    SDL_free(prefPath);

    if (forWrite)
    {
        return;
    }

    if (fi_PathExists(filename))
    {
        return;
    }

    for (size_t i = 0; i < sizeof(fallbackPaths) / sizeof(fallbackPaths[0]); ++i)
    {
        if (fallbackPaths[i] == NULL)
        {
            break;
        }

        if (fi_PathExists(fallbackPaths[i]))
        {
            snprintf(filename, filenameSize, "%s", fallbackPaths[i]);
            return;
        }
    }
}

static void fi_SnapshotActivePetPersistenceState(int playerIndex)
{
    int petSlot;

    // Autosave and rename-save paths write account files without stabling pets
    // first. Snapshot active pet runtime fields here so the saved account keeps
    // the pet's live XP/HP instead of the last stable-time values.
    for (petSlot = 0; petSlot < kMaxPets; ++petSlot)
    {
        const int petIndex = player[playerIndex].pet[petSlot];

        if (player[playerIndex].petInStable[petSlot])
        {
            continue;
        }

        if (petIndex <= 0 || petIndex >= kMaxCreatures)
        {
            continue;
        }

        if (creature[petIndex].id == 0)
        {
            continue;
        }

        if (creature[petIndex].master != player[playerIndex].creatureIndex)
        {
            continue;
        }

        player[playerIndex].petType[petSlot] = creature[petIndex].id;
        player[playerIndex].petExperience[petSlot] = creature[petIndex].petExp;
        player[playerIndex].petHealth[petSlot] = creature[petIndex].hitPoints;
    }
}

#include "MissingFunctionality.h"

// Temporary include
#include "Network.h"

#ifdef __cplusplus
extern "C" {
#endif

#define fopen(path, mode) rp_FOpen((path), (mode), __func__)
#define remove(path) rp_Remove((path), __func__)
#define rename(oldPath, newPath) rp_Rename((oldPath), (newPath), __func__)

//-----------------------------------------------

#ifdef _SERVER
extern creatureType creature[kMaxCreatures];
FILE *conversationStream;
int currentDay;
FILE *gmStream;
extern UInt16 map[kMapWidth][kMapHeight];
#endif

#ifndef _SERVER
FILE *conversationStream;
int currentDay;
#endif

int previousBugReport;
unsigned long loopTime;
int traceCharacters = 0;
static TextLogBuffer textLog;

extern latterType ladderJump[kMaxLadders];
extern latterNumType ladderNum[kMapWidth][kMapHeight];

extern FSSpec AppFSSpec;
extern short AppRefNum;

extern TRect shopRect[kMaxShops];
extern char traderName[kMaxShops][48];

extern int containerMap[kMapWidth][kMapHeight];
extern inventoryType container[kMaxContainers][kMaxInventorySize];
extern unsigned long containerDecayTime[kMaxContainers];
extern TBoolean containerEmpty[kMaxContainers];
extern int containerRow[kMaxContainers];
extern int containerCol[kMaxContainers];
extern UInt8 containerID[kMaxContainers];
extern UInt8 containerHidden[kMaxContainers];
extern UInt8 containerLock[kMaxContainers];
extern UInt8 containerTrap[kMaxContainers];
extern char containerTrapName[kMaxContainers][20];
extern UInt8 containerMagicLock[kMaxContainers];
extern UInt8 containerMagicTrap[kMaxContainers];
extern char containerMagicTrapName[kMaxContainers][20];
extern char containerName[kMaxContainers][48]; //[15];
extern char containerGift[kMaxContainers][48]; //[15];
extern UInt16 inData[kDataSize];
extern UInt16 testData[kDataSize];
extern char ban[1000][18];
extern long checkCount;
extern long checkCount1;
extern long checkCount2;
extern long checkCount3;
extern long checkCount4;
extern long checkCount5;
extern long checkCount6;
extern long checkCount7;
extern long checkCount8;
extern long checkCount9;
extern long checkCount10;
extern long checkCount11;
extern long checkCount12;
extern long checkCount13;
extern long checkCount14;
extern long checkCount15;
extern unsigned long checkGold;
extern unsigned long checkMaxGold;
extern guildHallType guildHalls[kMaxGuildHalls];
extern spawnRegionType spawnRegion[kMaxSpawnRegions];
extern int currentNumberOfContainers;
extern int guildHallsPtr;
extern int guildMap[kMapWidth][kMapHeight];
extern int maxSkillLevel[7][kMaxSkills];
#ifndef _SERVERONLY
extern char localMacros[kMaxMacros][2][kStringLength];
#else
char localMacros[kMaxMacros][2][kStringLength];
#endif
// Dave
extern TBoolean canSwimIn[kMaxIcons];
extern TBoolean canWalkOn[kMaxIcons];
extern TBoolean canFlyOver[kMaxIcons];
extern TBoolean doorway[kMaxIcons];
extern UInt16 map[kMapWidth][kMapHeight];
int r;
int c;

// Access to the healthbar settings
extern HealthbarSettings healthbarColourSettings;

#ifndef _SERVERONLY
int rowOffset;
int colOffset;
UInt16 clientMap[kMapWidth][kMapHeight];
FSSpec worldFSSpec;
short worldRefNum;
#endif

#ifdef _SERVER
extern int amountOfLightingAreas;
extern LightingArea lightingAreas[kMaxLightingAreas];
#endif

//********************************************************************************/
//* Get the string in a line of text starting from a certain index towards an end character
//********************************************************************************/
int fi_GetString(char *destination, char *source, int startIndex, char separator)
{
    int i = 0;
    int j = 0;

    // Initialise the destination
    strcpy(destination, "");

    for (i = startIndex; i < strlen(source); i++)
    {
        // Verify the index
        if (separator == source[i])
        {
            break;
        }

        // Add to destination
        destination[j] = source[i];
        destination[j + 1] = '\0';

        // Increment j
        j++;

        // Verify destination length
        if (j == strlen(destination) - 1)
        {
            break;
        }
    }

    return i;
}

//********************************************************************************/
//* Find and return the first occurence of a character in a line, starting from a certain index
//* If not found, return -1
//********************************************************************************/
int fi_GetFirstOccurence(char *line, char character, int index)
{
    int i = 0;

    for (i = index; i < strlen(line); i++)
    {
        if (line[i] == character)
        {
            return i;
        }
    }

    return -1;
}

// ----------------------------------------------------------------- //
void fi_StartDebugTimer(void) //[128])
// ----------------------------------------------------------------- //

{

    loopTime = TickCount();
}

// ----------------------------------------------------------------- //
void fi_CheckDebugTimer(char location[kStringLength]) //[128])
// ----------------------------------------------------------------- //

{

    if (TickCount() > loopTime + (60 * 60))
        fi_WriteToErrorLog(location);
}

// ----------------------------------------------------------------- //
void fi_LoadMacros(void)
// ----------------------------------------------------------------- //
{
    FILE *stream;
    char filename[kStringLength];
    int cpt;

    return;

    // unused^ anub
    strcpy(filename, APP_PATH);
    strcat(filename, "Oberin Cache/Macros");

    for (cpt = 0; cpt < kMaxMacros; cpt++)
    {
        strcpy(localMacros[cpt][0], "");
    }

    cpt = 0;

    stream = fopen(filename, "r");

    if (stream != NULL)
    {
        fseek(stream, 0L, SEEK_SET);

        do
        {
            fgets(localMacros[cpt][0], kStringLength, stream);

            localMacros[cpt][0][strlen(localMacros[cpt][0]) - 1] = '\0';

            fgets(localMacros[cpt][1], kStringLength, stream);

            localMacros[cpt][1][strlen(localMacros[cpt][1]) - 1] = '\0';

            if (localMacros[cpt][0][0] != '/')
            {
                fi_WriteToErrorLog((char *)"Invalid Macro");
                strcpy(localMacros[cpt][0], "");
                strcpy(localMacros[cpt][1], "");
            }
            else
                cpt++;
        } while (!feof(stream) && cpt < kMaxMacros);

        fclose(stream);
    }
}

// ----------------------------------------------------------------- //
void fi_ScanFile(char name[kStringLength]) //[128])
// ----------------------------------------------------------------- //

{
    UInt32 skill[kMaxSkills];
    int j;
    // int             total;
    // int             max;
    // int             level;
    char filename[kStringLength];
    FILE *stream;
    UInt32 inValue;
    char inString[kStringLength];
    UInt32 gold1;
    UInt32 gold2;
    TBoolean inGuild;

    strcpy(filename, APP_PATH);
    strcat(filename, "Accounts Check/");
    strcat(filename, name);

    checkGold = 0;
    inGuild = true;
    stream = fopen(filename, "r");

    if (stream != NULL)
    {

        fseek(stream, 0L, SEEK_SET);

        // fscanf( stream, "%s", inString);//password
        fgets(inString, kStringLength, stream);

        // fscanf( stream, "%s", inString);// player name
        fgets(inString, kStringLength, stream);

        // fscanf( stream, "%s", inString);// guild name
        fgets(inString, kStringLength, stream);

        ///      if (strcmp(inString,"None")!=0)
        // {
        // checkCount++;
        // inGuild=true;
        // }

        // if (strcmp(inString,"MR*Apprentice")==0)
        // {
        // checkCount++;
        // inGuild=true;
        // }

        fscanf(stream, "%i", &inValue); // class
        fgets(inString, kStringLength, stream);

        fscanf(stream, "%i", &inValue); // sharing
        fgets(inString, kStringLength, stream);

        fscanf(stream, "%i", &inValue); // demo
        fgets(inString, kStringLength, stream);

        fscanf(stream, "%i", &inValue); // new player
        fgets(inString, kStringLength, stream);

        fscanf(stream, "%i", &inValue); // account num
        fgets(inString, kStringLength, stream);

        fscanf(stream, "%i", &inValue); // row
        fgets(inString, kStringLength, stream);

        fscanf(stream, "%i", &inValue); // col
        fgets(inString, kStringLength, stream);

        fscanf(stream, "%i", &inValue); // thief
        fgets(inString, kStringLength, stream);

        fscanf(stream, "%i", &inValue); // title
        fgets(inString, kStringLength, stream);

        fscanf(stream, "%i", &inValue); // gender
        fgets(inString, kStringLength, stream);

        fscanf(stream, "%i", &inValue); // category
        fgets(inString, kStringLength, stream);

        if (inValue != 0)
        {
            fclose(stream);
            return;
        }

        fscanf(stream, "%i", &inValue); // dead

        fgets(inString, kStringLength, stream);

        // fscanf( stream, "%s", inString);//line break
        fgets(inString, kStringLength, stream);

        for (j = 0; j < 13; j++)
        {
            fscanf(stream, "%i", &inValue); // arm
            fgets(inString, kStringLength, stream);
        }

        fscanf(stream, "%i", &inValue); // hunger

        fgets(inString, kStringLength, stream);

        // fscanf( stream, "%s", inString);//line break
        fgets(inString, kStringLength, stream);

        fscanf(stream, "%i", &inValue); // str
        fgets(inString, kStringLength, stream);
        fscanf(stream, "%i", &inValue); // int
        fgets(inString, kStringLength, stream);
        fscanf(stream, "%i", &inValue); // dex
        fgets(inString, kStringLength, stream);
        fscanf(stream, "%i", &inValue); // hp
        fgets(inString, kStringLength, stream);
        fscanf(stream, "%i", &inValue); // mp
        fgets(inString, kStringLength, stream);

        // fscanf( stream, "%s", inString);//line break
        fgets(inString, kStringLength, stream);

        for (j = 0; j < kMaxSkills; j++)
        {
            fscanf(stream, "%i", &inValue); // skills
            fgets(inString, kStringLength, stream);
            skill[j] = (UInt32)inValue;
        }

        // fscanf( stream, "%s", inString);//line break
        fgets(inString, kStringLength, stream);

        for (j = 0; j < kMaxInventorySize; j++)
        {
            fscanf(stream, "%i", &gold1); // inv item
            fgets(inString, kStringLength, stream);
            fscanf(stream, "%i", &gold2); // inv count
            fgets(inString, kStringLength, stream);

            if ((j == 0) && (inGuild))
                checkGold = checkGold + in_GetGoldTotal(gold1, gold2);
        }

        // fscanf( stream, "%s", inString);//line break
        fgets(inString, kStringLength, stream);

        for (j = 0; j < kMaxInventorySize; j++)
        {
            fscanf(stream, "%i", &gold1); // bank item
            fgets(inString, kStringLength, stream);
            fscanf(stream, "%i", &gold2); // bank count
            fgets(inString, kStringLength, stream);

            if ((j == 0) && (inGuild))
                checkGold = checkGold + in_GetGoldTotal(gold1, gold2);
        }

        // fscanf( stream, "%s", inString);//line break
        fgets(inString, kStringLength, stream);

        for (j = 0; j < kMaxPets; j++)
        {
            fscanf(stream, "%i", &inValue);
            fgets(inString, kStringLength, stream);
            // fscanf( stream, "%s", inString);
            fgets(inString, kStringLength, stream);
        }

        fclose(stream);
    }

    checkCount++;

    checkMaxGold = checkMaxGold + checkGold;

    if ((checkGold >= 0) && (checkGold < 5000))
        checkCount1++;

    if ((checkGold >= 5000) && (checkGold < 10000))
        checkCount2++;

    if ((checkGold >= 10000) && (checkGold < 15000))
        checkCount3++;

    if ((checkGold >= 15000) && (checkGold < 20000))
        checkCount4++;

    if ((checkGold >= 20000) && (checkGold < 25000))
        checkCount5++;

    if ((checkGold >= 25000) && (checkGold < 35000))
        checkCount6++;

    if ((checkGold >= 35000) && (checkGold < 50000))
        checkCount7++;

    if ((checkGold >= 50000) && (checkGold < 75000))
        checkCount8++;

    if ((checkGold >= 75000) && (checkGold < 100000))
        checkCount9++;

    if ((checkGold >= 100000) && (checkGold < 150000))
        checkCount10++;

    if ((checkGold >= 150000) && (checkGold < 200000))
        checkCount11++;

    if ((checkGold >= 200000) && (checkGold < 300000))
        checkCount12++;

    if ((checkGold >= 300000) && (checkGold < 500000))
        checkCount13++;

    if ((checkGold >= 500000) && (checkGold < 1000000))
        checkCount14++;

    if (checkGold >= 1000000)
        checkCount15++;
}

/*
// ----------------------------------------------------------------- //
void fi_ScanFile(char name[kStringLength]) //[128])
// ----------------------------------------------------------------- //

{
  UInt32          skill[kMaxSkills];
  int             j;
  int             total;
  int             max;
  int             level;
  char            filename[kStringLength];
    FILE                      *stream;
    UInt32                  inValue;
    char                        inString[kStringLength];

    strcpy(filename,":Accounts Check:");
    strcat(filename,name);

    stream = fopen(filename, "r" );
    if (stream != NULL)
        {

            fseek( stream, 0L, SEEK_SET );

            fscanf( stream, "%s", inString);

            fscanf( stream, "%s", inString);

            fscanf( stream, "%s", inString);

            fscanf( stream, "%i", &inValue);

            fscanf( stream, "%i", &inValue);

            fscanf( stream, "%i", &inValue);

            fscanf( stream, "%i", &inValue);

            fscanf( stream, "%i", &inValue);

            fscanf( stream, "%i", &inValue);

            fscanf( stream, "%i", &inValue);

            fscanf( stream, "%i", &inValue);

            fscanf( stream, "%i", &inValue);

            fscanf( stream, "%i", &inValue);

            fscanf( stream, "%i", &inValue);
            if ((inValue==1) || (inValue==2))
              {
      fi_WriteToErrorLog(name);
                fclose( stream );
                return;
              }

            fscanf( stream, "%i", &inValue);

            fscanf( stream, "%s", inString);

            for (j=0;j<13;j++)
                {
                    fscanf( stream, "%i", &inValue);
                }

            fscanf( stream, "%i", &inValue);

            fscanf( stream, "%s", inString);

            fscanf( stream, "%i", &inValue);
            fscanf( stream, "%i", &inValue);
            fscanf( stream, "%i", &inValue);
            fscanf( stream, "%i", &inValue);
            fscanf( stream, "%i", &inValue);

            fscanf( stream, "%s", inString);

            for (j=0;j<kMaxSkills;j++)
                {
                    fscanf( stream, "%i", &inValue);
                    skill[j]  = (UInt32)inValue;
                }

            fscanf( stream, "%s", inString);

            for (j=0;j<kMaxInventorySize;j++)
                {
                    fscanf( stream, "%i", &inValue);
                    if (j>0)
                      {
                      if (in_CanGroup(inValue))
                        {
                            fscanf( stream, "%i", &inValue);
                            if (inValue>kMaxInventoryItemCount)
                    fi_WriteToErrorLog(name);
                        }
                      else
                        {
                            fscanf( stream, "%i", &inValue);
                            if (inValue>255)
                    fi_WriteToErrorLog(name);
                        }
                      }
                    else
                      fscanf( stream, "%i", &inValue);
                }

            fscanf( stream, "%s", inString);

            for (j=0;j<kMaxInventorySize;j++)
                {
                    fscanf( stream, "%i", &inValue);
                    if (j>0)
                      {
                      if (in_CanGroup(inValue))
                        {
                            fscanf( stream, "%i", &inValue);
                            if (inValue>kMaxInventoryItemCount)
                    fi_WriteToErrorLog(name);
                        }
                      else
                        {
                            fscanf( stream, "%i", &inValue);
                            if (inValue>255)
                    fi_WriteToErrorLog(name);
                        }
                      }
                    else
                      fscanf( stream, "%i", &inValue);
                }

            fscanf( stream, "%s", inString);

            for (j=0;j<kMaxPets;j++)
                {
                    fscanf( stream, "%i", &inValue);
                fscanf( stream, "%s", inString);
                }

            fclose( stream );

        }


    level=sk_GetSkillLevel(skill[30]);
    if (level>=8)
    fi_WriteToErrorLog(name);


  max   = 0;
  total = 0;
  level = 0;
  for (j=0;j<kMaxSkills;j++)
    {
      level=sk_GetSkillLevel(skill[j]);
        total=total+level;
        if (level>max)
          max=level;
    }

  if ((max>4) && (total<11))
    {
      fi_WriteToErrorLog("Cheater -------------------");
      fi_WriteToErrorLog(name);
    }
  else if ((max>7) && (total<14))
    {
      fi_WriteToErrorLog("Cheater -------------------");
      fi_WriteToErrorLog(name);
    }
  else if (max>7)
    {
      fi_WriteToErrorLog("Maybe -------------------");
      fi_WriteToErrorLog(name);
    }


}
*/

#ifndef _SERVERONLY
// ----------------------------------------------------------------- //
void fi_OpenMapFile(void)
// ----------------------------------------------------------------- //

{
    OSErr e;

    return; // gs map change

    FSMakeFSSpec(AppFSSpec.vRefNum, AppFSSpec.parID, (char *)"Oberin World", &worldFSSpec);
    e = FSpOpenDF(&worldFSSpec, fsCurPerm, &worldRefNum);
}

// ----------------------------------------------------------------- //
void fi_CloseMapFile(void)
// ----------------------------------------------------------------- //

{
    OSErr e;

    return; // gs map change

    e = FSClose(worldRefNum);
}

// ----------------------------------------------------------------- //
void fi_LoadClientMap(int row, int col)
// ----------------------------------------------------------------- //

{
    // int                      i;
    int x;
    OSErr e;
    long s;
    TBoolean getFromDisk = false;
    int testRow;
    int testCol;
    int prowOffset = rowOffset;
    int pcolOffset = colOffset;
    TBoolean posError;
    TBoolean readError;

    return; // gs map change

    if ((row >= 65000) || (col >= 65000))
        return;

    testRow = (playerRow - 75);

    if (testRow < 0)
        testRow = 0;

    if (testRow < rowOffset)
        getFromDisk = true;

    testCol = (playerCol - 75);

    if (testCol < 0)
        testCol = 0;

    if (testCol < colOffset)
        getFromDisk = true;

    testRow = (playerRow + 75);

    if (testRow >= kMapWidth)
        testRow = kMapWidth - 1;

    if (testRow > rowOffset + 400)
        getFromDisk = true;

    testCol = (playerCol + 75);

    if (testCol >= kMapHeight)
        testCol = kMapHeight - 1;

    if (testCol > colOffset + 400)
        getFromDisk = true;

    if (getFromDisk)
    {

        if (row < 0)
            row = 0;

        if (col < 0)
            col = 0;

        if (row + 400 >= kMapWidth)
            row = kMapWidth - 401;

        if (col + 400 >= kMapHeight)
            col = kMapHeight - 401;

        rowOffset = row;

        colOffset = col;

        if ((rowOffset == prowOffset) && (colOffset = pcolOffset))
            return;

#ifdef _DEBUGGING
        gr_AddText("Loading map segment.", true, true); // beta

#endif

        s = 800;

        posError = false;

        readError = false;

        for (x = 0; x < 400; x = x + 1)
        {
            e = SetFPos(worldRefNum, fsFromStart, (((rowOffset + x) * kMapWidth + colOffset) * 2));

            if (e != noErr)
                posError = true;

            e = FSRead(worldRefNum, &s, (Ptr)&clientMap[x][0]);

            if (e != noErr)
                readError = true;
        }

        if (posError)
            fi_WriteToErrorLog((char *)"Map file position error");

        if (readError)
            fi_WriteToErrorLog((char *)"Map file read error");
    }
}

#endif
#ifdef _SERVER
// ----------------------------------------------------------------- //
void fi_WriteToBugLog(int i, char errorMessage[kStringLength]) //[128])
// ----------------------------------------------------------------- //

{
    FILE *bugStream;
    int j;
    DateTimeRec Date;
    unsigned long Secs;
    char dateAndTime[kStringLength]; //[128];
    char temp[kStringLength];        //[50];
    long t;

    if (previousBugReport == i)
    {
        bugStream = fopen("Oberin Logs/Oberin Bug Log", "a");

        if (bugStream != NULL)
        {
            fprintf(bugStream, "%s", "---------------------------------");
            fprintf(bugStream, "%s", "\n");
            fprintf(bugStream, "%s", errorMessage);
            fprintf(bugStream, "%s", "\n");
            fprintf(bugStream, "%s", "---------------------------------");
            fprintf(bugStream, "%s", "\n");
            fclose(bugStream);
        }

        return;
    }

    previousBugReport = i;

    strcpy(dateAndTime, "Time:   ");

    t = ReadDateTime(&Secs);
    SecondsToDate((unsigned int)Secs, &Date);

    tb_IntegerToString(Date.month, temp);
    strcat(dateAndTime, temp);

    strcat(dateAndTime, "/");

    tb_IntegerToString(Date.day, temp);
    strcat(dateAndTime, temp);

    strcat(dateAndTime, "/");

    tb_IntegerToString(Date.year, temp);
    strcat(dateAndTime, temp);

    strcat(dateAndTime, " at ");

    tb_IntegerToString(Date.hour, temp);
    strcat(dateAndTime, temp);

    strcat(dateAndTime, ":");

    tb_IntegerToString(Date.minute, temp);
    strcat(dateAndTime, temp);

    strcat(dateAndTime, ":");

    tb_IntegerToString(Date.second, temp);
    strcat(dateAndTime, temp);

    bugStream = fopen("Oberin Logs/Oberin Bug Log", "a");

    if (bugStream != NULL)
    {
        fprintf(bugStream, "%s", "---------------------------------");
        fprintf(bugStream, "%s", "\n");

        fprintf(bugStream, "%s", "- NEW BUG -");
        fprintf(bugStream, "%s", "\n");

        fprintf(bugStream, "%s", "---------------------------------");
        fprintf(bugStream, "%s", "\n");

        fprintf(bugStream, "%s", player[i].userName);
        fprintf(bugStream, "%s", "\n");

        fprintf(bugStream, "%s", player[i].playerName);
        fprintf(bugStream, "%s", "\n");

        fprintf(bugStream, "%s", dateAndTime);
        fprintf(bugStream, "%s", "\n");

        fprintf(bugStream, "%s", "--- location");
        fprintf(bugStream, "%s", "\n");

        fprintf(bugStream, "%i", (int)creature[player[i].creatureIndex].row);
        fprintf(bugStream, "%s", "\n");

        fprintf(bugStream, "%i", (int)creature[player[i].creatureIndex].col);
        fprintf(bugStream, "%s", "\n");

        fprintf(bugStream, "%s", "--- inv");
        fprintf(bugStream, "%s", "\n");

        for (j = 0; j < kMaxInventorySize; j++)
        {
            fprintf(bugStream, "%i", (int)creature[player[i].creatureIndex].inventory[j].itemID);
            fprintf(bugStream, "%s", "\n");

            fprintf(bugStream, "%i", (int)creature[player[i].creatureIndex].inventory[j].itemCount);
            fprintf(bugStream, "%s", "\n");
        }

        fprintf(bugStream, "%s", "--- armed");

        fprintf(bugStream, "%s", "\n");

        for (j = 0; j < 13; j++)
        {
            fprintf(bugStream, "%i", (int)player[i].arm[j]);
            fprintf(bugStream, "%s", "\n");
        }

        fprintf(bugStream, "%s", "---------------------------------");

        fprintf(bugStream, "%s", "\n");
        fprintf(bugStream, "%s", errorMessage);
        fprintf(bugStream, "%s", "\n");
        fprintf(bugStream, "%s", "---------------------------------");
        fprintf(bugStream, "%s", "\n");
        fclose(bugStream);
    }
}
#endif
// ----------------------------------------------------------------- //
void fi_WriteToTextLog(const char* message)
{
    if (!tl_Append(&textLog, message, TickCount(), time(NULL)))
        fprintf(stderr, "Could not save a chat log entry. Check the client data directory.\n");
}

void fi_FlushTextLog(void)
{
    if (!tl_Flush(&textLog, TickCount(), time(NULL)))
        fprintf(stderr, "Could not save the chat log. Check the client data directory.\n");
}

// ----------------------------------------------------------------- //
void fi_WriteToDebuggerLog(const char errorMessage[kStringLength]) //[128])
// ----------------------------------------------------------------- //

{
    FILE *errorStream;

#ifdef __MWERKS__
    errorStream = fopen(":Oberin Logs:Oberin Debugger Log", "a");
#else
    errorStream = fopen("Oberin Logs/Oberin Debugger Log", "a");
#endif

    if (errorStream != NULL)
    {
        fprintf(errorStream, "%s", errorMessage);
        fprintf(errorStream, "%s", "\n");
        fclose(errorStream);
    }
}

// ----------------------------------------------------------------- //
void fi_WriteToQuestFile(int number, int gold, int experience, int item, int count, char quest[1024]) //[128])
// ----------------------------------------------------------------- //

{
    FILE *questStream;
    char filename[kStringLength];
    char filenumber[kStringLength];
    // int                   i;

    // for (i=0;i<strlen(quest);i++)
    // if (quest[i]==' ')
    // quest[i]='*';

    tb_IntegerToString(number, filenumber);
    strcpy(filename, "Oberin Cache/");
    strcat(filename, filenumber);

    questStream = fopen(filename, "w");

    if (questStream != NULL)
    {
        fprintf(questStream, "%i", (int)gold);
        fprintf(questStream, "%s", "\n");

        fprintf(questStream, "%i", (int)experience);
        fprintf(questStream, "%s", "\n");

        fprintf(questStream, "%i", (int)item);
        fprintf(questStream, "%s", "\n");

        fprintf(questStream, "%i", (int)count);
        fprintf(questStream, "%s", "\n");

        fprintf(questStream, "%s", quest);
        fprintf(questStream, "%s", "\n");

        fclose(questStream);
    }

    // for (i=0;i<strlen(quest);i++)
    // if (quest[i]=='*')
    // quest[i]=' ';
}

// ----------------------------------------------------------------- //
void fi_SaveSignMessage(int row, int col, char signStr[kStringLength])
// ----------------------------------------------------------------- //

{
#ifdef _SERVER
    FILE *signStream;
    char filename[kStringLength];
    char filenumber[kStringLength];
    // int                   i;
    char theSign[kStringLength];

    strcpy(filename, APP_PATH);
#ifdef __MWERKS__
    strcat(filename, ":Oberin Signs:Sign ");
#else
    strcat(filename, "Oberin Signs/Sign ");
#endif
    tb_IntegerToString(row, filenumber);
    strcat(filename, filenumber);
    strcat(filename, "-");
    tb_IntegerToString(col, filenumber);
    strcat(filename, filenumber);

    signStream = fopen(filename, "w");

    if (signStream != NULL)
    {
        strcpy(theSign, signStr);

        if (strcmp(theSign, "") == 0)
        {
            if (map[row][col] == 1048)
                strcpy(theSign, "This house does not have an owner.");
        }

        fprintf(signStream, "%s", theSign);

        fprintf(signStream, "%s", "\n");

        fclose(signStream);
    }

#endif
}

// ----------------------------------------------------------------- //
void fi_SaveGuildHall(guildHallType theHall)
// ----------------------------------------------------------------- //

{
#ifdef _SERVER
    FILE *hallStream;
    char filename[kStringLength];
    char filenumber[kStringLength];
    int i;
    char theChar[kStringLength];
    char otherChar[kStringLength];

    strcpy(filename, APP_PATH);
#ifdef __MWERKS__
    strcat(filename, ":Oberin Halls:Hall ");
#else
    strcat(filename, "Oberin Halls/Hall ");
#endif
    tb_IntegerToString(theHall.row, filenumber);
    strcat(filename, filenumber);
    strcat(filename, "-");
    tb_IntegerToString(theHall.col, filenumber);
    strcat(filename, filenumber);

    hallStream = fopen(filename, "w");

    if (hallStream != NULL)
    {
        tb_NumToString(theHall.saved, theChar);
        fprintf(hallStream, "%s", theChar);
        fprintf(hallStream, "%s", "\n");
        fprintf(hallStream, "%s", theHall.guild);
        fprintf(hallStream, "%s", "\n");
        tb_NumToString(theHall.size, theChar);
        fprintf(hallStream, "%s", theChar);
        fprintf(hallStream, "%s", "\n");

        for (i = 0; i < kMaxExtras; i++)
        {
            if (theHall.extras[i].type != 0)
            {
                strcpy(theChar, "#extra(");
                tb_NumToString(theHall.extras[i].type, otherChar);
                strcat(theChar, otherChar);
                strcat(theChar, ",");
                tb_NumToString(theHall.extras[i].row, otherChar);
                strcat(theChar, otherChar);
                strcat(theChar, ",");
                tb_NumToString(theHall.extras[i].col, otherChar);
                strcat(theChar, otherChar);
                strcat(theChar, ")");
                fprintf(hallStream, "%s", theChar);
                fprintf(hallStream, "%s", "\n");
            }
        }

        for (i = 0; i < kMaxGuildChests; i++)
        {
            if (theHall.chests[i][0] != 0)
            {
                strcpy(theChar, "#chest(");
                tb_NumToString(theHall.chests[i][1], otherChar);
                strcat(theChar, otherChar);
                strcat(theChar, ",");
                tb_NumToString(theHall.chests[i][2], otherChar);
                strcat(theChar, otherChar);
                strcat(theChar, ")");
                fprintf(hallStream, "%s", theChar);
                fprintf(hallStream, "%s", "\n");
                fi_SaveContainer(theHall.chests[i][1], theHall.chests[i][2]);
            }
        }

        fclose(hallStream);
    }

    fi_SaveAllGuildHalls();

#endif
}

// ----------------------------------------------------------------- //
void fi_SaveAllGuildHalls()
// ----------------------------------------------------------------- //

{
#ifdef _SERVER
    FILE *hallStream;
    char filename[kStringLength];
    int i;
    char theChar[kStringLength];

    strcpy(filename, APP_PATH);
#ifdef __MWERKS__
    strcat(filename, ":Oberin Halls:Halls Locations");
#else
    strcat(filename, "Oberin Halls/Halls Locations");
#endif
    hallStream = fopen(filename, "w");

    if (hallStream != NULL)
    {
        for (i = 1; i <= guildHallsPtr; i++)
        {
            tb_NumToString(guildHalls[i].row, theChar);
            fprintf(hallStream, "%s", theChar);
            fprintf(hallStream, "%s", "-");

            tb_NumToString(guildHalls[i].col, theChar);
            fprintf(hallStream, "%s", theChar);
            fprintf(hallStream, "%s", "\n");
        }

        fclose(hallStream);
    }

#endif
}

// ----------------------------------------------------------------- //
void fi_LoadGuildHalls()
// ----------------------------------------------------------------- //

{
#ifdef _SERVER
    FILE *hallStream;
    char filename[kStringLength];
    char inString[kStringLength];
    strcpy(filename, APP_PATH);
#ifdef __MWERKS__
    strcat(filename, ":Oberin Halls:Halls Locations");
#else
    strcat(filename, "Oberin Halls/Halls Locations");
#endif
    hallStream = fopen(filename, "r");

    if (hallStream == NULL)
        return;

    // The hall table is one-based. A repeated location (including an older
    // index rewritten during loading) must not allocate another hall or chest.
    while (guildHallsPtr < kMaxGuildHalls - 1 && fgets(inString, sizeof(inString), hallStream))
    {
        int row, col;
        char trailing;
        if (sscanf(inString, "%4d-%4d %c", &row, &col, &trailing) != 2 ||
            row <= 0 || row >= kMapHeight || col <= 0 || col >= kMapWidth)
            continue;

        int index = 1;
        while (index <= guildHallsPtr && (guildHalls[index].row != row || guildHalls[index].col != col))
            ++index;
        if (index > guildHallsPtr)
            fi_LoadGuildHall(row, col);
    }
    fclose(hallStream);

#endif
}

// ----------------------------------------------------------------- //
void fi_LoadGuildHall(int row, int col)
// ----------------------------------------------------------------- //

{
#ifdef _SERVER
    FILE *hallStream;
    char filename[kStringLength];
    char fileNumber[kStringLength];
    int oRow, oCol, eRow, eCol, i, j, start, extraPtr = 0, chestPtr = 0;
    SInt32 size, saved;
    SInt32 extras[kMaxExtras][3], chests[kMaxGuildChests][2];
    char guild[kStringLength], theChar[kStringLength], otherChar[kStringLength];
    guildHallType theHall;

    strcpy(filename, APP_PATH);
#ifdef __MWERKS__
    strcat(filename, ":Oberin Halls:Hall ");
#else
    strcat(filename, "Oberin Halls/Hall ");
#endif
    tb_IntegerToString(row, fileNumber);
    strcat(filename, fileNumber);
    strcat(filename, "-");
    tb_IntegerToString(col, fileNumber);
    strcat(filename, fileNumber);

    hallStream = fopen(filename, "r");

    if (hallStream != NULL)
    {
        fseek(hallStream, 0L, SEEK_SET);
        fgets(theChar, kStringLength, hallStream);
        theChar[strlen(theChar) - 1] = '\0';
        tb_StringToNum(theChar, &saved);
        fgets(theChar, kStringLength, hallStream);
        theChar[strlen(theChar) - 1] = '\0';
        strcpy(guild, theChar);
        fgets(theChar, kStringLength, hallStream);
        theChar[strlen(theChar) - 1] = '\0';
        tb_StringToNum(theChar, &size);

        while (!feof(hallStream))
        {
            strcpy(theChar, "");
            fgets(theChar, kStringLength, hallStream);

            if (feof(hallStream))
                goto endread;

            if (strncmp(theChar, "#extra(", 7) == 0)
            {
                j = 0;
                start = 7;

                for (i = 7; i < strlen(theChar); i++)
                {
                    if (theChar[i] != ',')
                    {
                        otherChar[j] = theChar[i];
                        otherChar[j + 1] = '\0';
                        j++;

                        if (j >= kStringLength)
                            break;

                        start++;
                    }
                    else
                        break;
                }

                tb_StringToNum(otherChar, &extras[extraPtr][0]);

                j = 0;
                start++;

                for (i = start; i < strlen(theChar); i++)
                {
                    if (theChar[i] != ',')
                    {
                        otherChar[j] = theChar[i];
                        otherChar[j + 1] = '\0';
                        j++;

                        if (j >= kStringLength)
                            break;

                        start++;
                    }
                    else
                        break;
                }

                tb_StringToNum(otherChar, &extras[extraPtr][1]);

                j = 0;
                start++;

                for (i = start; i < strlen(theChar); i++)
                {
                    if (theChar[i] != ')')
                    {
                        otherChar[j] = theChar[i];
                        otherChar[j + 1] = '\0';
                        j++;

                        if (j >= kStringLength)
                            break;

                        start++;
                    }
                    else
                        break;
                }

                tb_StringToNum(otherChar, &extras[extraPtr][2]);

                extraPtr++;
            }

            if (strncmp(theChar, "#chest(", 7) == 0)
            {
                j = 0;
                start = 7;

                for (i = 7; i < strlen(theChar); i++)
                {
                    if (theChar[i] != ',')
                    {
                        otherChar[j] = theChar[i];
                        otherChar[j + 1] = '\0';
                        j++;

                        if (j >= kStringLength)
                            break;

                        start++;
                    }
                    else
                        break;
                }

                tb_StringToNum(otherChar, &chests[chestPtr][0]);

                j = 0;
                start++;

                for (i = start; i < strlen(theChar); i++)
                {
                    if (theChar[i] != ')')
                    {
                        otherChar[j] = theChar[i];
                        otherChar[j + 1] = '\0';
                        j++;

                        if (j >= kStringLength)
                            break;

                        start++;
                    }
                    else
                        break;
                }

                tb_StringToNum(otherChar, &chests[chestPtr][1]);

                chestPtr++;
            }
        }

    endread:
        if (hallStream != NULL)
        {
            fclose(hallStream);
        }
        guildHallsPtr++;
        theHall.size = size;
        theHall.row = row;
        theHall.col = col;
        theHall.saved = saved;
        strcpy(theHall.guild, guild);

        for (i = 0; i < extraPtr; i++)
        {
            theHall.extras[i].type = extras[i][0];
            theHall.extras[i].row = extras[i][1];
            theHall.extras[i].col = extras[i][2];
        }

        for (i = extraPtr; i < kMaxExtras; i++)
            theHall.extras[i].type = 0;

        for (i = 0; i < chestPtr; i++)
        {
            fi_LoadContainer(30, (int)chests[i][0], (int)chests[i][1]);
            j = containerMap[chests[i][0]][chests[i][1]];
            theHall.chests[i][0] = j;
            theHall.chests[i][1] = (int)chests[i][0];
            theHall.chests[i][2] = (int)chests[i][1];
        }

        for (i = chestPtr; i < kMaxGuildChests; i++)
            theHall.chests[i][0] = 0;

        guildHalls[guildHallsPtr] = theHall;

        switch (size)
        {
        case 1: // Small
            eRow = 7;
            eCol = 9;
            break;
        case 2: // Medium
            eRow = 10;
            eCol = 11;
            break;
        case 3: // Large
            eRow = eCol = 19;
            break;
        default:
            return;
        }

        for (oRow = row; oRow < row + eRow; oRow++)
            for (oCol = col; oCol < col + eCol; oCol++)
            {
                guildMap[oRow][oCol] = guildHallsPtr;
            }

        // Saving here rewrites the index the caller is still reading. On
        // Windows the growing CRLF file can feed the loader its own output.
        gh_BuildGuildHallServer(theHall);
    }

#endif
}

// ----------------------------------------------------------------- //
void fi_LoadSignMessage(int row, int col, char signStr[kStringLength])
// ----------------------------------------------------------------- //

{
    FILE *signStream;
    char filename[kStringLength];
    char filenumber[kStringLength];
    // UInt32                               inValue;
    // int                   i;
    char inStr[kStringLength];

    strcpy(filename, APP_PATH);
#ifdef __MWERKS__
    strcat(filename, ":Oberin Signs:Sign ");
#else
    strcat(filename, "Oberin Signs/Sign ");
#endif
    tb_IntegerToString(row, filenumber);
    strcat(filename, filenumber);
    strcat(filename, "-");
    tb_IntegerToString(col, filenumber);
    strcat(filename, filenumber);

    signStream = fopen(filename, "r");

    if (signStream != NULL)
    {
        fseek(signStream, 0L, SEEK_SET);
        fgets(inStr, kStringLength, signStream);
#ifdef __MWERKS__
        inStr[strlen(inStr) - 1] = '\0';
#endif
        strcpy(signStr, "Sign: ");

        if ((strlen(signStr) + strlen(inStr)) >= kStringLength)
            strcpy(signStr, "Error: Sign text too long.");
        else
            strcat(signStr, inStr);

        fclose(signStream);
    }
    else
    {
        strcpy(signStr, "");
    }
}
#ifdef _SERVER
// ----------------------------------------------------------------- //
void fi_LoadContainer(int type, int row, int col)
// ----------------------------------------------------------------- //

{
    FILE *conStream;
    char filename[kStringLength];
    char filenumber[kStringLength];
    char inString[kStringLength];
    UInt32 inValue;
    // int                   i;
    int j;
    int con;

    con = in_GetEmptyContainer();

    if (con < 0)
        return;

    in_ClearContainer(con);

    strcpy(filename, APP_PATH);
#ifdef __MWERKS__
    strcat(filename, ":Oberin Containers:Con ");
#else
    strcat(filename, "Oberin Containers/Con ");
#endif
    tb_IntegerToString(row, filenumber);

    strcat(filename, filenumber);

    strcat(filename, "-");

    tb_IntegerToString(col, filenumber);

    strcat(filename, filenumber);

    conStream = fopen(filename, "r");

    if (conStream != NULL)
    {
        fseek(conStream, 0L, SEEK_SET);

        for (j = 0; j < kMaxInventorySize; j++)
        {
            fscanf(conStream, "%i", &inValue);
            container[con][j].itemID = (UInt16)inValue;
            fgets(inString, kStringLength, conStream);
            fscanf(conStream, "%i", &inValue);
            container[con][j].itemCount = (UInt16)inValue;
            fgets(inString, kStringLength, conStream);
        }

        fscanf(conStream, "%i", &inValue);
        containerID[con] = (UInt8)inValue;

        fgets(inString, kStringLength, conStream);
        fscanf(conStream, "%i", &inValue);
        containerLock[con] = (UInt8)inValue;
        fgets(inString, kStringLength, conStream);
        fscanf(conStream, "%i", &inValue);
        containerTrap[con] = (UInt8)inValue;
        fgets(inString, kStringLength, conStream);
        fscanf(conStream, "%i", &inValue);
        containerMagicLock[con] = (UInt8)inValue;
        fgets(inString, kStringLength, conStream);
        fscanf(conStream, "%i", &inValue);
        containerMagicTrap[con] = (UInt8)inValue;
        fgets(inString, kStringLength, conStream);

        // fscanf( conStream, "%s", inString);
        fgets(inString, kStringLength, conStream);
        inString[strlen(inString) - 1] = '\0';

        if ((strlen(inString) == 0) || (strlen(inString) >= 48))
            strcpy(containerGift[con], "");
        else
        {
            strcpy(containerGift[con], inString);
            // for (i=0;i<strlen(containerGift[con]);i++)
            // if (containerGift[con][i]=='*')
            // containerGift[con][i]=' ';
        }

        if (strcmp(containerGift[con], "All") == 0)
            strcpy(containerGift[con], "");

        fclose(conStream);
    }
    else
    {
        containerID[con] = type;
    }

    containerHidden[con] = false;

    containerEmpty[con] = false;
    containerMap[row][col] = con;
    containerRow[con] = row;
    containerCol[con] = col;
    containerDecayTime[con] = 0;

    currentNumberOfContainers++;
}

// ----------------------------------------------------------------- //
void fi_LoadAllContainers(void)
// ----------------------------------------------------------------- //

{

    /*OSStatus          status;
    FSSpec              theDir;
    FSRef               containerDir;
    Str255              thePath=":";//":Oberin Containers:";
    CatPositionRec      theIterator;
    HFSUniStr255        theFileUnicode;
    CFStringRef         theFileCFS;
    char*               theFile;
    char                cRow[kStringLength], cCol[kStringLength];
    int                 cpt, cpt2;
    long                row, col;

    theIterator.initialize=0;

    FSMakeFSSpec(0,0, thePath, &theDir);
    FSpMakeFSRef (&theDir,&containerDir);


    while ((status=FSIterateForks(&containerDir, &theIterator, &theFileUnicode,NULL, NULL))==noErr)
    {
        theFileCFS = CFStringCreateWithCharacters( kCFAllocatorDefault, theFileUnicode.unicode, theFileUnicode.length );
        theFile= NewPtr(CFStringGetLength(theFileCFS)+1);
        CFStringGetCString(theFileCFS, theFile, CFStringGetLength(theFileCFS)+1, kCFStringEncodingMacRoman);

        for (cpt=0; cpt<4; cpt++)
        {
            cRow[cpt]='\0';
            cCol[cpt]='\0';
        }

        cpt2=strcspn(theFile, "-");
        for (cpt=0; cpt<cpt2; cpt++)
        {
            cRow[cpt]=theFile[cpt];
        }
        for (cpt=cpt2+1; cpt<strlen(theFile); cpt++)
        {
            cCol[cpt]=theFile[cpt];
        }
        tb_StringToNum(cRow, &row);
        tb_StringToNum(cCol, &col);
        gr_AddText("Loading container", 1, 1);
        fi_LoadContainer(30, row, col);
        CFRelease(theFileCFS);
        DisposePtr(theFile);
        gr_AddText("found", 1, 1);
    }*/

    return;

    /*fi_LoadContainer(30,2294,1919);
    fi_LoadContainer(30,2294,1934);
    fi_LoadContainer(30,2285,1924);
    fi_LoadContainer(30,2285,1923);
    fi_LoadContainer(30,2285,1922);
    fi_LoadContainer(30,2285,1921);
    fi_LoadContainer(30,2285,1920);
    fi_LoadContainer(30,2285,1919);
    fi_LoadContainer(30,2283,1921);
    fi_LoadContainer(30,2283,1922);
    fi_LoadContainer(30,2283,1923);

    // houses------

    fi_LoadContainer(30,2108,1968);
    fi_LoadContainer(30,2099,1969);
    fi_LoadContainer(30,2106,1979);
    fi_LoadContainer(30,2089,1970);
    fi_LoadContainer(30,2092,1978);
    fi_LoadContainer(30,2097,1989);
    fi_LoadContainer(30,2081,1980);
    fi_LoadContainer(30,2084,1988);
    fi_LoadContainer(30,2074,1991);
    fi_LoadContainer(30,2069,1996);
    fi_LoadContainer(30,2061,1994);
    fi_LoadContainer(30,2060,2003);
    fi_LoadContainer(30,2085,2000);
    fi_LoadContainer(30,2084,2000);
    fi_LoadContainer(30,2083,2000);
    fi_LoadContainer(30,2069,2010);
    fi_LoadContainer(30,2068,2010);
    fi_LoadContainer(30,2068,2012);
    fi_LoadContainer(30,2062,2023);
    fi_LoadContainer(30,2061,2021);
    fi_LoadContainer(30,2059,2021);

    fi_LoadContainer(30,2980,2058);
    fi_LoadContainer(30,2987,2054);
    fi_LoadContainer(30,2989,2062);
    fi_LoadContainer(30,2961,2077);
    fi_LoadContainer(30,2972,2078);
    fi_LoadContainer(30,2029,2275);
    fi_LoadContainer(30,2029,2282);
    fi_LoadContainer(30,2014,2275);
    fi_LoadContainer(30,2017,2263);
    fi_LoadContainer(30,2017,2252);
    fi_LoadContainer(30,2636,1525);
    fi_LoadContainer(30,2642,1531);
    fi_LoadContainer(30,2059,1897);
    fi_LoadContainer(30,2068,1895);
    fi_LoadContainer(30,2076,1895);
    fi_LoadContainer(30,2073,1886);
    fi_LoadContainer(30,2086,1899);
    fi_LoadContainer(30,2084,1888);

    fi_LoadContainer(30,810,3274);
    fi_LoadContainer(30,818,3270);
    fi_LoadContainer(30,828,3270);
    fi_LoadContainer(30,838,3268);

    // mince guild
    fi_LoadContainer(30,2027,2295);
    fi_LoadContainer(30,2026,2295);
    fi_LoadContainer(30,2026,2303);
    fi_LoadContainer(30,2024,2303);
    fi_LoadContainer(30,2022,2303);
    fi_LoadContainer(30,2020,2304);
    fi_LoadContainer(30,2020,2303);
    fi_LoadContainer(30,2020,2302);
    fi_LoadContainer(30,2020,2301);
    fi_LoadContainer(30,2022,2301);*/
}

// ----------------------------------------------------------------- //
void fi_SaveAllContainers(void)
// ----------------------------------------------------------------- //

{
    int cpt, cpt2;

    for (cpt = 0; cpt < kMaxGuildHalls; cpt++)
        for (cpt2 = 0; cpt2 < kMaxGuildChests; cpt2++)
            if (guildHalls[cpt].chests[cpt2][0] != 0)
                fi_SaveContainer(guildHalls[cpt].chests[cpt2][1], guildHalls[cpt].chests[cpt2][2]);

    /*fi_SaveContainer(2294,1919);
    fi_SaveContainer(2294,1934);
    fi_SaveContainer(2285,1924);
    fi_SaveContainer(2285,1923);
    fi_SaveContainer(2285,1922);
    fi_SaveContainer(2285,1921);
    fi_SaveContainer(2285,1920);
    fi_SaveContainer(2285,1919);
    fi_SaveContainer(2283,1921);
    fi_SaveContainer(2283,1922);
    fi_SaveContainer(2283,1923);

    fi_SaveContainer(2108,1968);
    fi_SaveContainer(2099,1969);
    fi_SaveContainer(2106,1979);
    fi_SaveContainer(2089,1970);
    fi_SaveContainer(2092,1978);
    fi_SaveContainer(2097,1989);
    fi_SaveContainer(2081,1980);
    fi_SaveContainer(2084,1988);
    fi_SaveContainer(2074,1991);
    fi_SaveContainer(2069,1996);
    fi_SaveContainer(2061,1994);
    fi_SaveContainer(2060,2003);
    fi_SaveContainer(2085,2000);
    fi_SaveContainer(2084,2000);
    fi_SaveContainer(2083,2000);
    fi_SaveContainer(2069,2010);
    fi_SaveContainer(2068,2010);
    fi_SaveContainer(2068,2012);
    fi_SaveContainer(2062,2023);
    fi_SaveContainer(2061,2021);
    fi_SaveContainer(2059,2021);

    fi_SaveContainer(2980,2058);
    fi_SaveContainer(2987,2054);
    fi_SaveContainer(2989,2062);
    fi_SaveContainer(2961,2077);
    fi_SaveContainer(2972,2078);
    fi_SaveContainer(2029,2275);
    fi_SaveContainer(2029,2282);
    fi_SaveContainer(2014,2275);
    fi_SaveContainer(2017,2263);
    fi_SaveContainer(2017,2252);
    fi_SaveContainer(2636,1525);
    fi_SaveContainer(2642,1531);
    fi_SaveContainer(2059,1897);
    fi_SaveContainer(2068,1895);
    fi_SaveContainer(2076,1895);
    fi_SaveContainer(2073,1886);
    fi_SaveContainer(2086,1899);
    fi_SaveContainer(2084,1888);

    fi_SaveContainer(810,3274);
    fi_SaveContainer(818,3270);
    fi_SaveContainer(828,3270);
    fi_SaveContainer(838,3268);

    // mince guild
    fi_SaveContainer(2027,2295);
    fi_SaveContainer(2026,2295);
    fi_SaveContainer(2026,2303);
    fi_SaveContainer(2024,2303);
    fi_SaveContainer(2022,2303);
    fi_SaveContainer(2020,2304);
    fi_SaveContainer(2020,2303);
    fi_SaveContainer(2020,2302);
    fi_SaveContainer(2020,2301);
    fi_SaveContainer(2022,2301);*/
}

// ----------------------------------------------------------------- //
void fi_SaveContainer(int row, int col)
// ----------------------------------------------------------------- //

{
    FILE *conStream;
    char filename[kStringLength];
    char filenumber[kStringLength];
    int j;
    // int                   i;
    int con;
    // UInt32                               inValue;
    char owner[kStringLength];

    con = containerMap[row][col];

    if (con == 0)
        return;

    strcpy(filename, APP_PATH);
#ifdef __MWERKS__
    strcat(filename, ":Oberin Containers:Con ");
#else
    strcat(filename, "Oberin Containers/Con ");
#endif
    tb_IntegerToString(row, filenumber);

    strcat(filename, filenumber);

    strcat(filename, "-");

    tb_IntegerToString(col, filenumber);

    strcat(filename, filenumber);

    conStream = fopen(filename, "w");

    if (conStream != NULL)
    {
        for (j = 0; j < kMaxInventorySize; j++)
        {
            fprintf(conStream, "%i", (int)container[con][j].itemID);
            fprintf(conStream, "%s", "\n");

            fprintf(conStream, "%i", (int)container[con][j].itemCount);
            fprintf(conStream, "%s", "\n");
        }

        fprintf(conStream, "%i", (int)containerID[con]);

        fprintf(conStream, "%s", "\n");

        fprintf(conStream, "%i", (int)containerLock[con]);
        fprintf(conStream, "%s", "\n");

        fprintf(conStream, "%i", (int)containerTrap[con]);
        fprintf(conStream, "%s", "\n");

        fprintf(conStream, "%i", (int)containerMagicLock[con]);
        fprintf(conStream, "%s", "\n");

        fprintf(conStream, "%i", (int)containerMagicTrap[con]);
        fprintf(conStream, "%s", "\n");

        strcpy(owner, containerGift[con]);

        if (strcmp(owner, "") == 0)
            strcpy(owner, "All");

        // for (i=0;i<strlen(owner);i++)
        // if (owner[i]==' ')
        // owner[i]='*';

        fprintf(conStream, "%s", owner);

        fprintf(conStream, "%s", "\n");

        fclose(conStream);
    }
}
#endif
// ----------------------------------------------------------------- //
int fi_GetData(char filename[kStringLength], char searchFor[kStringLength], int defaultValue)
// ----------------------------------------------------------------- //

{
#ifndef _SERVER
    return (defaultValue);
#endif

#ifdef _SERVER
    FILE *dataStream;
    char inStr[kStringLength];
    char rinStr[kStringLength];
    char value[kStringLength];
    SInt32 ivalue;
    SInt32 min;
    SInt32 max;
    TBoolean rangeCheck;
    int i;
    int j;

    fi_StartDebugTimer();
    dataStream = fopen(filename, "r");

    rangeCheck = true;

    if (dataStream != NULL)
    {
        while (!feof(dataStream))
        {
            fi_CheckDebugTimer((char*)"fi_GetData");

            if (!fgets(rinStr, kStringLength, dataStream))
            {
                fclose(dataStream);
                return (defaultValue);
            }

            j = 0;

            strcpy(inStr, "");

            for (i = 0; i < strlen(rinStr); i++)
                if (rinStr[i] != ' ')
                {
                    inStr[j] = rinStr[i];
                    inStr[j + 1] = '\0';
                    j++;
                }

            if (strncmp(searchFor, inStr, strlen(searchFor)) == 0)
            {
                j = 0;

                for (i = (int)strlen(searchFor); i < kStringLength; i++)
                {
                    if (inStr[i] == ';')
                        break;

                    value[j] = inStr[i];

                    value[j + 1] = '\0';

                    j++;
                }

                tb_StringToNum(value, &ivalue);

                fclose(dataStream);

                // --- begin range checking ---
                if (strcmp(searchFor, "SPEED=") == 0)
                {
                    min = 20;
                    max = 1000;
                }
                else if (strcmp(searchFor, "DOMAIN=") == 0)
                {
                    min = 1;
                    max = 3;
                }
                else if (strcmp(searchFor, "HIT_POINTS=") == 0)
                {
                    min = 1;
                    max = 100000;
                }
                else if (strcmp(searchFor, "STRENGTH=") == 0)
                {
                    min = 1;
                    max = 100000;
                }
                else if (strcmp(searchFor, "INTELLIGENCE=") == 0)
                {
                    min = 1;
                    max = 100000;
                }
                else if (strcmp(searchFor, "DEXTERITY=") == 0)
                {
                    min = 1;
                    max = 100000;
                }
                else if (strcmp(searchFor, "ALIGNMENT=") == 0)
                {
                    min = 0;
                    max = 2;
                }
                else if (strcmp(searchFor, "MIN_GOLD=") == 0)
                {
                    min = 0;
                    max = 1000000;
                }
                else if (strcmp(searchFor, "MAX_GOLD=") == 0)
                {
                    min = 0;
                    max = 1000000;
                }
                else if (strcmp(searchFor, "CORPSE_ID=") == 0)
                {
                    min = 0;
                    max = kMaxContainerTypes - 1;
                }
                else if (strcmp(searchFor, "LOCK=") == 0)
                {
                    min = 0;
                    max = 100;
                }
                else if (strcmp(searchFor, "MIN_DAMAGE=") == 0)
                {
                    min = 1;
                    max = 100000;
                }
                else if (strcmp(searchFor, "MAX_DAMAGE=") == 0)
                {
                    min = 1;
                    max = 100000;
                }
                else if (strcmp(searchFor, "ATTACK_RANGE=") == 0)
                {
                    min = 1;
                    max = 10;
                }
                else if (strcmp(searchFor, "ARMOR_RATING=") == 0)
                {
                    min = 1;
                    max = 100000;
                }
                else if (strcmp(searchFor, "MAGIC_RESIST=") == 0)
                {
                    min = 1;
                    max = 1000;
                }
                else if (strcmp(searchFor, "POISONOUS=") == 0)
                {
                    min = 0;
                    max = 100;
                }
                else if (strcmp(searchFor, "CAUSE_FESTERING=") == 0)
                {
                    min = 0;
                    max = 100;
                }
                else if (strcmp(searchFor, "CURSE=") == 0)
                {
                    min = 0;
                    max = 100;
                }
                else if (strcmp(searchFor, "LEVEL=") == 0)
                {
                    min = 1;
                    max = 100;
                }
                else if (strcmp(searchFor, "TRACKING_LEVEL=") == 0)
                {
                    min = 1;
                    max = 101;
                }
                else if (strcmp(searchFor, "TAMING_LEVEL=") == 0)
                {
                    min = 1;
                    max = 101;
                }
                else if (strcmp(searchFor, "MAGERY_LEVEL=") == 0)
                {
                    min = 1;
                    max = 100;
                }
                else if (strcmp(searchFor, "SIZE=") == 0)
                {
                    min = 0;
                    max = 3;
                }
                else if (strcmp(searchFor, "USE_SKILLS=") == 0)
                {
                    min = 0;
                    max = 100;
                }
                else if (strcmp(searchFor, "SELFHEAL_CHANCE=") == 0)
                {
                    min = 0;
                    max = 100;
                }
                else if (strcmp(searchFor, "SELFHEAL_TRIGGER=") == 0)
                {
                    min = 0;
                    max = 100000;
                }
                else if (strcmp(searchFor, "KEEP_DISTANCE=") == 0)
                {
                    min = 0;
                    max = 10;
                }
                else if (strcmp(searchFor, "MAGICAL_ATTACK_SPEED=") == 0)
                {
                    min = 0;
                    max = 100000;
                }
                else if (strcmp(searchFor, "PHYSICAL_ATTACK_SPEED=") == 0)
                {
                    min = 0;
                    max = 100000;
                }
                else if (strcmp(searchFor, "SELF_DETOXIFY_CHANCE=") == 0)
                {
                    min = 0;
                    max = 100;
                }
                else if (strcmp(searchFor, "ATTACK_TYPE=") == 0)
                {
                    min = 1;
                    max = 3;
                }
                else if (strcmp(searchFor, "MAX_AMOUNT_OF_SUCCESS=") == 0)
                {
                    min = 0;
                    max = 65535;
                }
                else
                {
                    return defaultValue;
                }

                if (ivalue < min) {
                    return (int)min;
                }
                if (ivalue > max) {
                    return (int)max;
                }
                return (int)ivalue;
            }
        }

        fclose(dataStream);

        return defaultValue;
    }

    return defaultValue;

#endif
}

// ----------------------------------------------------------------- //
void fi_GetSpellList(char filename[kStringLength], int c)
// ----------------------------------------------------------------- //

{
#ifndef _SERVER
    return;
#endif

#ifdef _SERVER
    FILE *dataStream;
    char inStr[kStringLength];
    char rinStr[kStringLength];
    // char                                 value[kStringLength];
    SInt32 ivalue;
    int i;
    int j;
    int spell = 0;
    char realpathBuffer[kStringLength];
    char *realpathResult;

    fi_StartDebugTimer();
    dataStream = fopen(filename, "r");
    if (dataStream == NULL)
    {
        // realpathResult = realpath(filename, realpathBuffer);
        // fprintf( stderr, "Errno %d, Error %s, opening file %s. \n", errno, strerror(errno), realpathBuffer);
    }

    if (dataStream != NULL)
    {
        while (!feof(dataStream))
        {
            fi_CheckDebugTimer((char*)"fi_GetSpellList");

            if (!fgets(inStr, kStringLength, dataStream))
            {
                fclose(dataStream);
                return;
            }

            j = 0;

            if (strncmp(inStr, "#spell(", 7) == 0 && spell < kMaxCreatureSpells)
            {
                strcpy(rinStr, "");

                j = 7;
                i = 0;

                while (inStr[j] != ',')
                {
                    rinStr[i++] = inStr[j++];
                    rinStr[i] = '\0';
                }

                j++;

                tb_StringToNum(rinStr, &ivalue);

                creatureInfo[c].spellList[spell][0] = (int)ivalue;

                strcpy(rinStr, "");

                i = 0;

                while (inStr[j] != ',')
                {
                    rinStr[i++] = inStr[j++];
                    rinStr[i] = '\0';
                }

                j++;

                tb_StringToNum(rinStr, &ivalue);
                creatureInfo[c].spellList[spell][1] = (int)ivalue;

                strcpy(rinStr, "");

                i = 0;

                while (inStr[j] != ')')
                {
                    rinStr[i++] = inStr[j++];
                    rinStr[i] = '\0';
                }

                tb_StringToNum(rinStr, &ivalue);
                creatureInfo[c].spellList[spell][2] = (int)ivalue;

                spell++;
            }
        }
    }

    if (dataStream != NULL)
    {
        fclose(dataStream);
    }
#endif
}

// Add Skills to creatures - Ariki

// ----------------------------------------------------------------- //
void fi_GetSkillList(char filename[kStringLength], int c)
// ----------------------------------------------------------------- //

{
#ifndef _SERVER
    return;
#endif

#ifdef _SERVER
    FILE *dataStream;
    char inStr[kStringLength];
    char rinStr[kStringLength];
    // char                                 value[kStringLength];
    SInt32 ivalue;
    int i;
    int j;
    int skill = 0;

    fi_StartDebugTimer();
    dataStream = fopen(filename, "r");

    if (dataStream != NULL)
    {
        while (!feof(dataStream))
        {
            fi_CheckDebugTimer((char*)"fi_GetSkillList");

            if (!fgets(inStr, kStringLength, dataStream))
            {
                fclose(dataStream);
                return;
            }

            j = 0;

            if (strncmp(inStr, "#skill(", 7) == 0 && skill < kMaxCreatureSpells)
            {
                strcpy(rinStr, "");

                j = 7;
                i = 0;

                while (inStr[j] != ',')
                {
                    rinStr[i++] = inStr[j++];
                    rinStr[i] = '\0';
                }

                j++;

                tb_StringToNum(rinStr, &ivalue);

                creatureInfo[c].skillList[skill][0] = (int)ivalue;

                strcpy(rinStr, "");

                i = 0;

                while (inStr[j] != ',')
                {
                    rinStr[i++] = inStr[j++];
                    rinStr[i] = '\0';
                }

                j++;

                tb_StringToNum(rinStr, &ivalue);
                creatureInfo[c].skillList[skill][1] = (int)ivalue;

                strcpy(rinStr, "");

                i = 0;

                while (inStr[j] != ')')
                {
                    rinStr[i++] = inStr[j++];
                    rinStr[i] = '\0';
                }

                tb_StringToNum(rinStr, &ivalue);
                creatureInfo[c].skillList[skill][2] = (int)ivalue;

                skill++;
            }
        }
    }
    if (dataStream != NULL)
    {
        fclose(dataStream);
    }
#endif
}

// ----------------------------------------------------------------- //
TBoolean fi_GetBoolean(char filename[kStringLength], char searchFor[kStringLength], TBoolean defaultValue)
// ----------------------------------------------------------------- //

{
    FILE *dataStream;
    char inStr[kStringLength];
    char rinStr[kStringLength];
    char value[kStringLength];
    int i;
    int j;

    fi_StartDebugTimer();
    dataStream = fopen(filename, "r");

    if (dataStream != NULL)
    {
        while (!feof(dataStream))
        {
            fi_CheckDebugTimer((char *)"fi_GetBoolean");

            if (!fgets(rinStr, kStringLength, dataStream))
            {
                fclose(dataStream);
                return (defaultValue);
            }

            j = 0;

            strcpy(inStr, "");

            for (i = 0; i < strlen(rinStr); i++)
                if (rinStr[i] != ' ')
                {
                    inStr[j] = rinStr[i];
                    inStr[j + 1] = '\0';
                    j++;
                }

            if (strncmp(searchFor, inStr, strlen(searchFor)) == 0)
            {
                j = 0;

                for (i = (int)strlen(searchFor); i < kStringLength; i++)
                {
                    if (inStr[i] == ';')
                        break;

                    value[j] = inStr[i];

                    value[j + 1] = '\0';

                    j++;
                }

                fclose(dataStream);

                if (strcmp(value, "TRUE") == 0)
                    return (true);

                if (strcmp(value, "FALSE") == 0)
                    return (false);

                return (defaultValue);
            }
        }

        fclose(dataStream);

        return (defaultValue);
    }

    return (defaultValue);
}

// ----------------------------------------------------------------- //
void fi_GetCreatureTalkScript(char filename[kStringLength], int theCreature)
// ----------------------------------------------------------------- //

{
#ifdef _SERVER
    FILE *dataStream;
    char inStr[kStringLength];
    // char                                 rinStr[kStringLength];
    // char                                 value[kStringLength];
    int i;
    int j;
    int k;
    // char                                 condition[10][kStringLength];
    int scriptLine;
    int start;

    fi_StartDebugTimer();
    dataStream = fopen(filename, "r");

    if (dataStream != NULL)
    {
        scriptLine = 0;

        while (!feof(dataStream))
        {
            fi_CheckDebugTimer((char*)"fi_GetCreatureTalkScript");

            if (!fgets(inStr, kStringLength, dataStream))
            {
                fclose(dataStream);
                return;
            }

            if (strncmp("#if", inStr, 3) == 0)
            {
                creatureInfo[theCreature].talkScript[scriptLine].language = kEnglish;

                if (strstr(inStr, "ENGLISH"))
                    creatureInfo[theCreature].talkScript[scriptLine].language = kEnglish;

                // --- check states ---
                if (strstr(inStr, "CHASING"))
                    creatureInfo[theCreature].talkScript[scriptLine].state = kChasingTalk;

                if (strstr(inStr, "ATTACKING"))
                    creatureInfo[theCreature].talkScript[scriptLine].state = kAttackingTalk;

                if (strstr(inStr, "MORPHED"))
                    creatureInfo[theCreature].talkScript[scriptLine].state = kMorphedTalk;

                if (strstr(inStr, "RETREATING"))
                    creatureInfo[theCreature].talkScript[scriptLine].state = kRetreatingTalk;

                if (strstr(inStr, "KILLING"))
                    creatureInfo[theCreature].talkScript[scriptLine].state = kKillingTalk;

                if (strstr(inStr, "HIDING"))
                    creatureInfo[theCreature].talkScript[scriptLine].state = kHidingTalk;

                if (strstr(inStr, "JUST_HID"))
                    creatureInfo[theCreature].talkScript[scriptLine].state = kJustHidTalk;

                // --- check states ---
                if (strstr(inStr, "HUMAN"))
                    creatureInfo[theCreature].talkScript[scriptLine].target = kHumanTarget;

                if (strstr(inStr, "PET"))
                    creatureInfo[theCreature].talkScript[scriptLine].target = kPetTarget;

                if (strstr(inStr, "CLERIC"))
                    creatureInfo[theCreature].talkScript[scriptLine].target = kClericTarget;

                if (strstr(inStr, "DRUID"))
                    creatureInfo[theCreature].talkScript[scriptLine].target = kDruidTarget;

                if (strstr(inStr, "FIGHTER"))
                    creatureInfo[theCreature].talkScript[scriptLine].target = kFighterTarget;

                if (strstr(inStr, "RANGER"))
                    creatureInfo[theCreature].talkScript[scriptLine].target = kRangerTarget;

                if (strstr(inStr, "ROGUE"))
                    creatureInfo[theCreature].talkScript[scriptLine].target = kRogueTarget;

                if (strstr(inStr, "WIZARD"))
                    creatureInfo[theCreature].talkScript[scriptLine].target = kWizardTarget;

                if (strstr(inStr, "MORPHED"))
                    creatureInfo[theCreature].talkScript[scriptLine].target = kMorphedTarget;

                start = 0;

                for (i = 0; i < strlen(inStr) - 3; i++)
                    if ((inStr[i] == 's') && (inStr[i + 1] == 'a') && (inStr[i + 2] == 'y') && (inStr[i + 3] == '('))
                    {
                        start = i + 4;
                        break;
                    }

                if ((start > 0) && (start < strlen(inStr)))
                {
                    k = 0;

                    for (j = start; j < strlen(inStr); j++)
                    {
                        if (inStr[j] == ')')
                            break;

                        creatureInfo[theCreature].talkScript[scriptLine].say[k] = inStr[j];

                        creatureInfo[theCreature].talkScript[scriptLine].say[k + 1] = '\0';

                        k++;

                        if (k >= kStringLength)
                            break;
                    }

                    scriptLine++;
                }
                else
                {
                    creatureInfo[theCreature].talkScript[scriptLine].language = 0;
                    creatureInfo[theCreature].talkScript[scriptLine].state = 0;
                }

                if (scriptLine >= kMaxTalkScripts)
                {
                    fclose(dataStream);
                    return;
                }
            }
        }

        fclose(dataStream);

        return;
    }

    return;

#endif
}

// ----------------------------------------------------------------- //
void fi_GetCreatureSpawns(void)
// ----------------------------------------------------------------- //
{
#ifdef _SERVER
    FILE *dataStream;
    char inStr[kStringLength] = {0};
    // char                                 rinStr[kStringLength];
    // char                                 value[kStringLength];
    int i;
    int j;
    // int                                      k;
    int start;
    char numStr1[kStringLength] = {0};
    char numStr2[kStringLength] = {0};
    char numStr3[kStringLength] = {0};
    char numStr4[kStringLength] = {0};
    char numStr5[kStringLength] = {0};
    char numStr6[kStringLength] = {0};
    SInt32 num1;
    SInt32 num2;
    SInt32 num3;
    SInt32 num4;
    SInt32 num5;
    SInt32 num6;
    int theCreature;
    char temp[kStringLength] = {0};
    char text[kStringLength] = {0};

    fi_StartDebugTimer();

    char filename[kStringLength];
    strcpy(filename, APP_PATH);
#ifdef __MWERKS__
    strcat(filename, ":Creature Settings:Spawns");
#else
    strcat(filename, "Creature Settings/Spawns");
#endif
    dataStream = fopen(filename, "r");

    if (dataStream != NULL)
    {
        while (!feof(dataStream))
        {
            fi_CheckDebugTimer((char*)"fi_GetCreatureSpawns");

            if (!fgets(inStr, kStringLength, dataStream))
            {
                fclose(dataStream);
                return;
            }

            if (strncmp("#spawn", inStr, 6) == 0)
            {
                theCreature = 0;

                if (strstr(inStr, "GAPER"))
                    theCreature = kGaper;
                else if (strstr(inStr, "AIR ELEMENTAL"))
                    theCreature = kAirElemental;
                else if (strstr(inStr, "WATER ELEMENTAL"))
                    theCreature = kWaterElemental;
                else if (strstr(inStr, "FIRE ELEMENTAL"))
                    theCreature = kFireElemental;
                else if (strstr(inStr, "POISON ELEMENTAL"))
                    theCreature = kPoisonElemental;
                else if (strstr(inStr, "STORM ELEMENTAL"))
                    theCreature = kStormElemental;
                else if (strstr(inStr, "ZEPHYR"))
                    theCreature = kZephyr;
                else if (strstr(inStr, "EARTH ELEMENTAL"))
                    theCreature = kEarthElemental;
                else if (strstr(inStr, "SEA TURTLE"))
                    theCreature = kSeaTurtle;
                else if (strstr(inStr, "SKELETON ARCHER"))
                    theCreature = kSkeletonArcher;
                else if (strstr(inStr, "SKELETON"))
                    theCreature = kSkeleton;
                else if (strstr(inStr, "SLUDGE BEAST"))
                    theCreature = kSludgeBeast;
                else if (strstr(inStr, "HELL HOUND"))
                    theCreature = kHellHound;
                else if (strstr(inStr, "GREY WOLF"))
                    theCreature = kGreyWolf;
                else if (strstr(inStr, "BROWN WOLF"))
                    theCreature = kBrownWolf;
                else if (strstr(inStr, "BLACK WOLF"))
                    theCreature = kBlackWolf;
                else if (strstr(inStr, "GREY DOG"))
                    theCreature = kGreyDog;
                else if (strstr(inStr, "BROWN DOG"))
                    theCreature = kBrownDog;
                else if (strstr(inStr, "BLACK DOG"))
                    theCreature = kBlackDog;
                else if (strstr(inStr, "ANCIENT BLACK DRAGON"))
                    theCreature = kBlackDragonAncient;
                else if (strstr(inStr, "ANCIENT ICE DRAGON"))
                    theCreature = kIceDragonAncient;
                else if (strstr(inStr, "ANCIENT RED DRAGON"))
                    theCreature = kRedDragonAncient;
                else if (strstr(inStr, "ANCIENT FOREST DRAGON"))
                    theCreature = kForestDragonAncient;
                else if (strstr(inStr, "RED DRAGON"))
                    theCreature = kRedDragon;
                else if (strstr(inStr, "BLACK DRAGON"))
                    theCreature = kBlackDragon;
                else if (strstr(inStr, "ICE DRAGON"))
                    theCreature = kIceDragon;
                else if (strstr(inStr, "FOREST DRAGON"))
                    theCreature = kForestDragon;
                else if (strstr(inStr, "ANCIENT BRACKEN"))
                    theCreature = kAncientBracken;
                else if (strstr(inStr, "BRACKEN"))
                    theCreature = kBracken;
                else if (strstr(inStr, "SHEEP"))
                    theCreature = kSheep;
                else if (strstr(inStr, "GIANT SCORPION"))
                    theCreature = kGiantScorpion;
                else if (strstr(inStr, "NIGHT HARPIE"))
                    theCreature = kNightHarpie;
                else if (strstr(inStr, "HARPIE"))
                    theCreature = kHarpie;
                else if (strstr(inStr, "BONE MAGE"))
                    theCreature = kBoneMage;
                else if (strstr(inStr, "GIANT RAT"))
                    theCreature = kGiantRat;
                else if (strstr(inStr, "LIZARD MAN"))
                    theCreature = kLizardMan;
                else if (strstr(inStr, "GIANT BAT"))
                    theCreature = kGiantBat;
                else if (strstr(inStr, "GIANT SNAKE"))
                    theCreature = kGiantSnake;
                else if (strstr(inStr, "GIANT SPIDER"))
                    theCreature = kGiantSpider;
                else if (strstr(inStr, "FROST SPIDER"))
                    theCreature = kFrostSpider;
                else if (strstr(inStr, "LAVA SPIDER"))
                    theCreature = kLavaSpider;
                else if (strstr(inStr, "SAND SPIDER"))
                    theCreature = kSandSpider;
                else if (strstr(inStr, "GIANT SNAIL"))
                    theCreature = kGiantSnail;
                else if (strstr(inStr, "GIANT ANT"))
                    theCreature = kGiantAnt;
                else if (strstr(inStr, "FOREST TROLL"))
                    theCreature = kForestTroll;
                else if (strstr(inStr, "TROLL"))
                    theCreature = kTroll;
                else if (strstr(inStr, "ELDER CENTAUR"))
                    theCreature = kElderCentaur;
                else if (strstr(inStr, "CENTAUR"))
                    theCreature = kCentaur;
                else if (strstr(inStr, "SEA SERPENT"))
                    theCreature = kSeaSerpent;
                else if (strstr(inStr, "ZOMBIE"))
                    theCreature = kZombie;
                else if (strstr(inStr, "RUST BEAST"))
                    theCreature = kRustBeast;
                else if (strstr(inStr, "POISON BEAST"))
                    theCreature = kPoisonBeast;
                else if (strstr(inStr, "HILL GIANT"))
                    theCreature = kHillGiant;
                else if (strstr(inStr, "FROST GIANT"))
                    theCreature = kFrostGiant;
                else if (strstr(inStr, "GIANT"))
                    theCreature = kGiant;
                else if (strstr(inStr, "ABYSS DRAGON"))
                    theCreature = kAbyssDragon;
                else if (strstr(inStr, "QUEEN ANT"))
                    theCreature = kQueenAnt;
                else if (strstr(inStr, "WORKER ANT"))
                    theCreature = kWorkerAnt;
                else if (strstr(inStr, "WARRIOR ANT"))
                    theCreature = kWarriorAnt;
                else if (strstr(inStr, "FORAGER ANT"))
                    theCreature = kForagerAnt;
                else if (strstr(inStr, "BLINK HOUND"))
                    theCreature = kBlinkHound;
                else if (strstr(inStr, "DWARF"))
                    theCreature = kDwarf;
                else if (strstr(inStr, "RED DRACO"))
                    theCreature = kRedDraco;
                else if (strstr(inStr, "BLACK DRACO"))
                    theCreature = kBlackDraco;
                else if (strstr(inStr, "FOREST DRACO"))
                    theCreature = kForestDraco;
                else if (strstr(inStr, "ICE DRACO"))
                    theCreature = kIceDraco;
                else if (strstr(inStr, "GOOEY"))
                    theCreature = kGooey;
                else if (strstr(inStr, "TUSKER"))
                    theCreature = kTusker;

                else if (strstr(inStr, "LICH"))
                    theCreature = kLich;
                else if (strstr(inStr, "LION"))
                    theCreature = kLion;
                else if (strstr(inStr, "STONE GOLEM"))
                    theCreature = kStoneGolem;
                // Dave
                else if (strstr(inStr, "ICE GOLEM"))
                    theCreature = kIceGolem;
                else if (strstr(inStr, "MAGMA GOLEM"))
                    theCreature = kMagmaGolem;
                else if (strstr(inStr, "SAND GOLEM"))
                    theCreature = kSandGolem;
                else if (strstr(inStr, "PIXIE"))
                    theCreature = kPixie;
                else if (strstr(inStr, "SYLPH"))
                    theCreature = kSylph;
                else if (strstr(inStr, "SAND DRAGON"))
                    theCreature = kSandDragon;
                else if (strstr(inStr, "SAND DRACO"))
                    theCreature = kSandDraco;
                else if (strstr(inStr, "PHASE SERPENT"))
                    theCreature = kPhaseSerpent;
                else if (strstr(inStr, "BLACK BEAR"))
                    theCreature = kBlackBear;
                else if (strstr(inStr, "BROWN BEAR"))
                    theCreature = kBrownBear;
                else if (strstr(inStr, "SHARK"))
                    theCreature = kShark;
                else if (strstr(inStr, "LIZARD SHAMAN"))
                    theCreature = kLizardShaman;
                else if (strstr(inStr, "HELL MAGE"))
                    theCreature = kHellMage;
                else if (strstr(inStr, "WRAITH"))
                    theCreature = kWraith;
                else if (strstr(inStr, "BLACK CAT"))
                    theCreature = kBlackCat;
                else if (strstr(inStr, "GREY CAT"))
                    theCreature = kGreyCat;
                else if (strstr(inStr, "BROWN CAT"))
                    theCreature = kBrownCat;
                else if (strstr(inStr, "CALICO CAT"))
                    theCreature = kCalicoCat;
                else if (strstr(inStr, "SPIRITPANDA"))
                    theCreature = kSpiritAnimalPanda;

                if (theCreature == 0)
                    continue;

                start = 0;

                for (i = 0; i < strlen(inStr); i++)
                    if (inStr[i] == ',')
                    {
                        start = i + 1;
                        break;
                    }

                strcpy(numStr1, "");

                strcpy(numStr2, "");
                strcpy(numStr3, "");
                strcpy(numStr4, "");
                strcpy(numStr5, "");
                strcpy(numStr6, "");

                if ((start > 0) && (start < strlen(inStr)))
                {
                    j = 0;

                    for (i = start; i < strlen(inStr); i++)
                    {
                        if (inStr[i] == ',')
                            break;

                        numStr1[j] = inStr[i];

                        numStr1[j + 1] = '\0';

                        j++;

                        start++;
                    }

                    start++;

                    j = 0;

                    for (i = start; i < strlen(inStr); i++)
                    {
                        if (inStr[i] == ',')
                            break;

                        numStr2[j] = inStr[i];

                        numStr2[j + 1] = '\0';

                        j++;

                        start++;
                    }

                    start++;

                    j = 0;

                    for (i = start; i < strlen(inStr); i++)
                    {
                        if (inStr[i] == ',')
                            break;

                        numStr3[j] = inStr[i];

                        numStr3[j + 1] = '\0';

                        j++;

                        start++;
                    }

                    start++;

                    j = 0;

                    for (i = start; i < strlen(inStr); i++)
                    {
                        if (inStr[i] == ',')
                            break;

                        numStr4[j] = inStr[i];

                        numStr4[j + 1] = '\0';

                        j++;

                        start++;
                    }

                    start++;

                    j = 0;

                    for (i = start; i < strlen(inStr); i++)
                    {
                        if (inStr[i] == ',')
                            break;

                        numStr5[j] = inStr[i];

                        numStr5[j + 1] = '\0';

                        j++;

                        start++;
                    }

                    start++;

                    j = 0;

                    for (i = start; i < strlen(inStr); i++)
                    {
                        if (inStr[i] == ')')
                            break;

                        numStr6[j] = inStr[i];

                        numStr6[j + 1] = '\0';

                        j++;

                        start++;
                    }

                    tb_StringToNum(numStr1, &num1);

                    tb_StringToNum(numStr2, &num2);
                    tb_StringToNum(numStr3, &num3);
                    tb_StringToNum(numStr4, &num4);
                    tb_StringToNum(numStr5, &num5);
                    tb_StringToNum(numStr6, &num6);

                    if (num3 < num1)
                        continue;

                    if (num4 < num2)
                        continue;

                    if (num5 == 0)
                        continue;

                    if (num1 < 0)
                        continue;

                    if (num1 >= kMapWidth)
                        continue;

                    if (num2 < 0)
                        continue;

                    if (num2 >= kMapWidth)
                        continue;

                    if (num3 < 0)
                        continue;

                    if (num3 >= kMapWidth)
                        continue;

                    if (num4 < 0)
                        continue;

                    if (num4 >= kMapWidth)
                        continue;

                    for (i = 1; i < kMaxSpawnRegions; i++)
                        if (spawnRegion[i].creatureID == 0)
                        {
                            spawnRegion[i].creatureID = theCreature;
                            tb_SetRect(&spawnRegion[i].theRegion, num1, num2, num3, num4);
                            spawnRegion[i].currentPopulation = 0;
                            spawnRegion[i].maxPopulation = (int)num5;
                            spawnRegion[i].range = (int)num6;

                            break;
                        }
                }
            }
        }

        fclose(dataStream);

        return;
    }

    return;

#endif
}

//********************************************************************************/
//* Get trigger types
//********************************************************************************/
void fi_GetTriggerTypes(char fileName[kStringLength], int theCreature)
{
#ifdef _SERVER
    FILE *dataStream;
    char line[kStringLength];

    dataStream = fopen(fileName, "r");

    if (dataStream != NULL)
    {
        while (!feof(dataStream))
        {
            if (!fgets(line, kStringLength, dataStream))
            {
                fclose(dataStream);
                return;
            }

            if (strncmp("#trigger", line, 8) == 0)
            {
                crt_AddCreatureInfoTrigger(theCreature, line);
            }
        }

        fclose(dataStream);
    }
#endif
}

// ----------------------------------------------------------------- //
void fi_GetCreatureInventory(char filename[kStringLength], int theCreature)
// ----------------------------------------------------------------- //

{
#ifdef _SERVER
    FILE *dataStream;
    char inStr[kStringLength];
    // char                                 rinStr[kStringLength];
    // char                                 value[kStringLength];
    int i;
    int j;
    // int                                      k;
    int start;
    char numStr1[kStringLength];
    char numStr2[kStringLength];
    char numStr3[kStringLength];
    SInt32 num1;
    SInt32 num2;
    SInt32 num3;
    TBoolean goodData;

    fi_StartDebugTimer();
    dataStream = fopen(filename, "r");

    if (dataStream != NULL)
    {
        while (!feof(dataStream))
        {
            fi_CheckDebugTimer((char*)"fi_GetCreatureInventory");

            if (!fgets(inStr, kStringLength, dataStream))
            {
                fclose(dataStream);
                return;
            }

            if (strncmp("#inventory", inStr, 10) == 0)
            {
                start = 0;

                for (i = 0; i < strlen(inStr); i++)
                    if (inStr[i] == '(')
                    {
                        start = i + 1;
                        break;
                    }

                strcpy(numStr1, "");

                strcpy(numStr2, "");
                strcpy(numStr3, "");

                if ((start > 0) && (start < strlen(inStr)))
                {
                    j = 0;

                    for (i = start; i < strlen(inStr); i++)
                    {
                        if (inStr[i] == ',')
                            break;

                        numStr1[j] = inStr[i];

                        numStr1[j + 1] = '\0';

                        j++;

                        start++;
                    }

                    start++;

                    j = 0;

                    for (i = start; i < strlen(inStr); i++)
                    {
                        if (inStr[i] == ',')
                            break;

                        numStr2[j] = inStr[i];

                        numStr2[j + 1] = '\0';

                        j++;

                        start++;
                    }

                    start++;

                    j = 0;

                    for (i = start; i < strlen(inStr); i++)
                    {
                        if (inStr[i] == ')')
                            break;

                        numStr3[j] = inStr[i];

                        numStr3[j + 1] = '\0';

                        j++;

                        start++;
                    }

                    tb_StringToNum(numStr1, &num1);

                    tb_StringToNum(numStr2, &num2);
                    tb_StringToNum(numStr3, &num3);
                    goodData = true;

                    if ((num1 < 0) || (num1 >= kMaxItemsUsed))
                        goodData = false;

                    if (num2 > num3)
                        num2 = 0;

                    if (num3 == 0)
                        goodData = false;

                    if (num3 > 1000)
                        num3 = 1000;

                    if (goodData)
                        cr_AddToCreatureControlInventory(theCreature, (int)num1, (int)num2, (int)num3);
                }
            }
        }

        fclose(dataStream);

        return;
    }

    return;

#endif
}

// ----------------------------------------------------------------- //
void fi_GetWeaponModifier(char filename[kStringLength], int theCreature)
// ----------------------------------------------------------------- //

{
#ifdef _SERVER
    FILE *dataStream;
    char inStr[kStringLength];
    // char                                 rinStr[kStringLength];
    // char                                 value[kStringLength];
    int i;
    int j;
    // int                                      k;
    int start;
    char numStr1[kStringLength];
    SInt32 num1;
    TBoolean foundModifier;
    int weapon;

    fi_StartDebugTimer();
    dataStream = fopen(filename, "r");

    if (dataStream != NULL)
    {

        for (j = 0; j < kMaxWeaponModifiers; j++)
        {
            creatureInfo[theCreature].weaponID[j] = 0;
            creatureInfo[theCreature].weaponModifier[j] = 1.0;
        }

        while (!feof(dataStream))
        {
            fi_CheckDebugTimer((char*)"fi_GetWeaponModifier");

            if (!fgets(inStr, kStringLength, dataStream))
            {
                fclose(dataStream);
                return;
            }

            foundModifier = false;

            if (strncmp("#katana", inStr, strlen("#katana")) == 0)
            {
                weapon = kKatana;
                foundModifier = true;
            }

            if (strncmp("#longsword", inStr, strlen("#longsword")) == 0)
            {
                weapon = kLongSword;
                foundModifier = true;
            }

            if (strncmp("#flamingsword", inStr, strlen("#flamingsword")) == 0)
            {
                weapon = kFireSword;
                foundModifier = true;
            }

            if (strncmp("#broadsword", inStr, strlen("#broadsword")) == 0)
            {
                weapon = kBroadSword;
                foundModifier = true;
            }

            if (strncmp("#scimitar", inStr, strlen("#scimitar")) == 0)
            {
                weapon = kScimitar;
                foundModifier = true;
            }

            if (strncmp("#holydagger", inStr, strlen("#holydagger")) == 0)
            {
                weapon = kHolyDagger;
                foundModifier = true;
            }

            if (strncmp("#blooddagger", inStr, strlen("#blooddagger")) == 0)
            {
                weapon = kBloodDagger;
                foundModifier = true;
            }

            if (strncmp("#knife", inStr, strlen("#knife")) == 0)
            {
                weapon = kKnife;
                foundModifier = true;
            }

            if (strncmp("#stave", inStr, strlen("#stave")) == 0)
            {
                weapon = kStave;
                foundModifier = true;
            }

            if (strncmp("#sickle", inStr, strlen("#sickle")) == 0)
            {
                weapon = kSickle;
                foundModifier = true;
            }

            if (strncmp("#club", inStr, strlen("#club")) == 0)
            {
                weapon = kClub;
                foundModifier = true;
            }

            if (strncmp("#flail", inStr, strlen("#flail")) == 0)
            {
                weapon = kFlail;
                foundModifier = true;
            }

            if (strncmp("#shortbow", inStr, strlen("#shortbow")) == 0)
            {
                weapon = kShortBow;
                foundModifier = true;
            }

            if (strncmp("#longbow", inStr, strlen("#longbow")) == 0)
            {
                weapon = kLongBow;
                foundModifier = true;
            }

            if (strncmp("#battleaxe", inStr, strlen("#battleaxe")) == 0)
            {
                weapon = kBattleAxe;
                foundModifier = true;
            }

            if (strncmp("#frostaxe", inStr, strlen("#frostaxe")) == 0)
            {
                weapon = kFrostAxe;
                foundModifier = true;
            }

            if (strncmp("#handaxe", inStr, strlen("#handaxe")) == 0)
            {
                weapon = kHandAxe;
                foundModifier = true;
            }

            if (strncmp("#dwarvenhandaxe", inStr, strlen("#dwarvenhandaxe")) == 0)
            {
                weapon = kDwarvenHandAxe;
                foundModifier = true;
            }

            if (strncmp("#amberaxe", inStr, strlen("#amberaxe")) == 0)
            {
                weapon = kAmberAxe;
                foundModifier = true;
            }

            if (strncmp("#glaive", inStr, strlen("#glaive")) == 0)
            {
                weapon = kGlaive;
                foundModifier = true;
            }

            if (strncmp("#neptunestrident", inStr, strlen("#neptunestrident")) == 0)
            {
                weapon = kNeptunesTrident;
                foundModifier = true;
            }

            if (strncmp("#spear", inStr, strlen("#spear")) == 0)
            {
                weapon = kSpear;
                foundModifier = true;
            }

            if (strncmp("#warhammer", inStr, strlen("#warhammer")) == 0)
            {
                weapon = kWarHammer;
                foundModifier = true;
            }

            if (strncmp("#mace", inStr, strlen("#mace")) == 0)
            {
                weapon = kMace;
                foundModifier = true;
            }

            if (strncmp("#dagger", inStr, strlen("#dagger")) == 0)
            {
                weapon = kKnife;
                foundModifier = true;
            }

            if (strncmp("#pokingstick", inStr, strlen("#pokingstick")) == 0)
            {
                weapon = kGMStaff;
                foundModifier = true;
            }
            // Dave
            if (strncmp("#runesword", inStr, strlen("#runesword")) == 0)
            {
                weapon = kRuneSword;
                foundModifier = true;
            }

            if (strncmp("#bigjackkatana", inStr, strlen("#bigjackkatana")) == 0)
            {
                weapon = kBigJackKatana;
                foundModifier = true;
            }

            if (strncmp("#scepter", inStr, strlen("#scepter")) == 0)
            {
                weapon = kRoyalSceptre;
                foundModifier = true;
            }

            if (foundModifier)
            {
                start = 0;

                for (i = 0; i < strlen(inStr); i++)
                    if (inStr[i] == '(')
                    {
                        start = i + 1;
                        break;
                    }

                strcpy(numStr1, "");

                if ((start > 0) && (start < strlen(inStr)))
                {
                    j = 0;

                    for (i = start; i < strlen(inStr); i++)
                    {
                        if (inStr[i] == ')')
                            break;

                        numStr1[j] = inStr[i];

                        numStr1[j + 1] = '\0';

                        j++;

                        start++;
                    }

                    tb_StringToNum(numStr1, &num1);

                    for (j = 0; j < kMaxWeaponModifiers; j++)
                        if (creatureInfo[theCreature].weaponID[j] == 0)
                        {
                            creatureInfo[theCreature].weaponID[j] = weapon;
                            creatureInfo[theCreature].weaponModifier[j] = (float)num1 / 100;
                            break;
                        }
                }
            }
        }

        fclose(dataStream);

        return;
    }

    return;

#endif
}

// ----------------------------------------------------------------- //
void fi_GetWeaponSettings(void)
// ----------------------------------------------------------------- //

{
#ifdef _SERVER
    FILE *dataStream;
    char inStr[kStringLength];
    // char                                 rinStr[kStringLength];
    // char                                 value[kStringLength];
    int i;
    int j;
    // int                                      k;
    int start;
    char numStr1[kStringLength];
    char numStr2[kStringLength];
    char numStr3[kStringLength];
    SInt32 num1;
    SInt32 num2;
    SInt32 num3;
    TBoolean foundModifier;
    int weapon;
    char filename[kStringLength];

    fi_StartDebugTimer();
    strcpy(filename, APP_PATH);
    strcat(filename, "Weapon Settings");
    dataStream = fopen(filename, "r");

    if (dataStream != NULL)
    {

        while (!feof(dataStream))
        {
            fi_CheckDebugTimer((char*)"fi_GetWeaponSettings");

            if (!fgets(inStr, kStringLength, dataStream))
            {
                fclose(dataStream);
                return;
            }

            foundModifier = false;

            if (strncmp("#katana", inStr, strlen("#katana")) == 0)
            {
                weapon = kKatana;
                foundModifier = true;
            }

            if (strncmp("#longsword", inStr, strlen("#longsword")) == 0)
            {
                weapon = kLongSword;
                foundModifier = true;
            }

            if (strncmp("#flamingsword", inStr, strlen("#flamingsword")) == 0)
            {
                weapon = kFireSword;
                foundModifier = true;
            }

            if (strncmp("#broadsword", inStr, strlen("#broadsword")) == 0)
            {
                weapon = kBroadSword;
                foundModifier = true;
            }

            if (strncmp("#scimitar", inStr, strlen("#scimitar")) == 0)
            {
                weapon = kScimitar;
                foundModifier = true;
            }

            if (strncmp("#holydagger", inStr, strlen("#holydagger")) == 0)
            {
                weapon = kHolyDagger;
                foundModifier = true;
            }

            if (strncmp("#blooddagger", inStr, strlen("#blooddagger")) == 0)
            {
                weapon = kBloodDagger;
                foundModifier = true;
            }

            if (strncmp("#knife", inStr, strlen("#knife")) == 0)
            {
                weapon = kKnife;
                foundModifier = true;
            }

            if (strncmp("#stave", inStr, strlen("#stave")) == 0)
            {
                weapon = kStave;
                foundModifier = true;
            }

            if (strncmp("#sickle", inStr, strlen("#sickle")) == 0)
            {
                weapon = kSickle;
                foundModifier = true;
            }

            if (strncmp("#club", inStr, strlen("#club")) == 0)
            {
                weapon = kClub;
                foundModifier = true;
            }

            if (strncmp("#flail", inStr, strlen("#flail")) == 0)
            {
                weapon = kFlail;
                foundModifier = true;
            }

            if (strncmp("#shortbow", inStr, strlen("#shortbow")) == 0)
            {
                weapon = kShortBow;
                foundModifier = true;
            }

            if (strncmp("#longbow", inStr, strlen("#longbow")) == 0)
            {
                weapon = kLongBow;
                foundModifier = true;
            }

            if (strncmp("#battleaxe", inStr, strlen("#battleaxe")) == 0)
            {
                weapon = kBattleAxe;
                foundModifier = true;
            }

            if (strncmp("#frostaxe", inStr, strlen("#frostaxe")) == 0)
            {
                weapon = kFrostAxe;
                foundModifier = true;
            }

            if (strncmp("#handaxe", inStr, strlen("#handaxe")) == 0)
            {
                weapon = kHandAxe;
                foundModifier = true;
            }

            if (strncmp("#dwarvenhandaxe", inStr, strlen("#dwarvenhandaxe")) == 0)
            {
                weapon = kDwarvenHandAxe;
                foundModifier = true;
            }

            if (strncmp("#amberaxe", inStr, strlen("#amberaxe")) == 0)
            {
                weapon = kAmberAxe;
                foundModifier = true;
            }

            if (strncmp("#glaive", inStr, strlen("#glaive")) == 0)
            {
                weapon = kGlaive;
                foundModifier = true;
            }

            if (strncmp("#neptunestrident", inStr, strlen("#neptunestrident")) == 0)
            {
                weapon = kNeptunesTrident;
                foundModifier = true;
            }

            if (strncmp("#spear", inStr, strlen("#spear")) == 0)
            {
                weapon = kSpear;
                foundModifier = true;
            }

            if (strncmp("#warhammer", inStr, strlen("#warhammer")) == 0)
            {
                weapon = kWarHammer;
                foundModifier = true;
            }

            if (strncmp("#mace", inStr, strlen("#mace")) == 0)
            {
                weapon = kMace;
                foundModifier = true;
            }

            if (strncmp("#dagger", inStr, strlen("#dagger")) == 0)
            {
                weapon = kKnife;
                foundModifier = true;
            }

            if (strncmp("#pokingstick", inStr, strlen("#pokingstick")) == 0)
            {
                weapon = kGMStaff;
                foundModifier = true;
            }
            // Dave
            if (strncmp("#runesword", inStr, strlen("#runesword")) == 0)
            {
                weapon = kRuneSword;
                foundModifier = true;
            }

            if (strncmp("#bigjackkatana", inStr, strlen("#bigjackkatana")) == 0)
            {
                weapon = kBigJackKatana;
                foundModifier = true;
            }

            if (strncmp("#scepter", inStr, strlen("#scepter")) == 0)
            {
                weapon = kRoyalSceptre;
                foundModifier = true;
            }

            if (foundModifier)
            {
                start = 0;

                for (i = 0; i < strlen(inStr); i++)
                    if (inStr[i] == '(')
                    {
                        start = i + 1;
                        break;
                    }

                strcpy(numStr1, "");

                strcpy(numStr2, "");
                strcpy(numStr3, "");

                if ((start > 0) && (start < strlen(inStr)))
                {
                    j = 0;

                    for (i = start; i < strlen(inStr); i++)
                    {
                        if (inStr[i] == ',')
                            break;

                        numStr1[j] = inStr[i];

                        numStr1[j + 1] = '\0';

                        j++;

                        start++;
                    }

                    start++;

                    j = 0;

                    for (i = start; i < strlen(inStr); i++)
                    {
                        if (inStr[i] == ',')
                            break;

                        numStr2[j] = inStr[i];

                        numStr2[j + 1] = '\0';

                        j++;

                        start++;
                    }

                    start++;

                    j = 0;

                    for (i = start; i < strlen(inStr); i++)
                    {
                        if (inStr[i] == ')')
                            break;

                        numStr3[j] = inStr[i];

                        numStr3[j + 1] = '\0';

                        j++;

                        start++;
                    }

                    tb_StringToNum(numStr1, &num1);

                    tb_StringToNum(numStr2, &num2);
                    tb_StringToNum(numStr3, &num3);

                    itemList[weapon].weaponSpeed = num1;
                    itemList[weapon].weaponDamage = num2;
                    itemList[weapon].durability = num3;
                }
            }
        }

        fclose(dataStream);
    }

#endif

    it_CreateMagicWeapon(kKatanaSpeed, kKatana, 1, kSpeedAttribute);

    it_CreateMagicWeapon(kKatanaPower, kKatana, 1, kPowerAttribute);

    it_CreateMagicWeapon(kKatanaDurability, kKatana, 1, kDurabilityAttribute);

    it_Ingredients(kKatanaPower, kBlacksmithing, 11, 1, kKatana, 10, kIngot, 1, kEssenceOfPower, 0, 0, 0, 0, 1);
    it_Ingredients(kKatanaDurability, kBlacksmithing, 10, 1, kKatana, 10, kIngot, 1, kEssenceOfDurability, 0, 0, 0, 0, 1);
    it_Ingredients(kKatanaSpeed, kBlacksmithing, 12, 1, kKatana, 10, kIngot, 1, kEssenceOfSpeed, 0, 0, 0, 0, 1);

    it_CreateMagicWeapon(kKatanaSilver, kKatana, 1, kSilverAttribute);

    it_CreateMagicWeapon(kKatanaPoison, kKatana, 0, kPoisonAttribute);

    it_Ingredients(kKatanaPoison, kPoisoning, 5, 1, kKatana, 1, kPoison, 0, 0, 0, 0, 0, 0, 1);

    it_CreateMagicWeapon(kLongSwordSpeed, kLongSword, 1, kSpeedAttribute);

    it_CreateMagicWeapon(kLongSwordPower, kLongSword, 1, kPowerAttribute);

    it_CreateMagicWeapon(kLongSwordDurability, kLongSword, 1, kDurabilityAttribute);

    it_Ingredients(kLongSwordPower, kBlacksmithing, 11, 1, kLongSword, 10, kIngot, 1, kEssenceOfPower, 0, 0, 0, 0, 1);
    it_Ingredients(kLongSwordDurability, kBlacksmithing, 10, 1, kLongSword, 10, kIngot, 1, kEssenceOfDurability, 0, 0, 0, 0, 1);
    it_Ingredients(kLongSwordSpeed, kBlacksmithing, 12, 1, kLongSword, 10, kIngot, 1, kEssenceOfSpeed, 0, 0, 0, 0, 1);

    it_CreateMagicWeapon(kLongSwordSilver, kLongSword, 1, kSilverAttribute);

    it_CreateMagicWeapon(kLongSwordPoison, kLongSword, 0, kPoisonAttribute);

    it_Ingredients(kLongSwordPoison, kPoisoning, 7, 1, kLongSword, 1, kPoison, 0, 0, 0, 0, 0, 0, 1);

    it_CreateMagicWeapon(kBroadSwordSpeed, kBroadSword, 1, kSpeedAttribute);

    it_CreateMagicWeapon(kBroadSwordPower, kBroadSword, 1, kPowerAttribute);

    it_CreateMagicWeapon(kBroadSwordDurability, kBroadSword, 1, kDurabilityAttribute);

    it_Ingredients(kBroadSwordPower, kBlacksmithing, 11, 1, kBroadSword, 10, kIngot, 1, kEssenceOfPower, 0, 0, 0, 0, 1);
    it_Ingredients(kBroadSwordDurability, kBlacksmithing, 10, 1, kBroadSword, 10, kIngot, 1, kEssenceOfDurability, 0, 0, 0, 0, 1);
    it_Ingredients(kBroadSwordSpeed, kBlacksmithing, 12, 1, kBroadSword, 10, kIngot, 1, kEssenceOfSpeed, 0, 0, 0, 0, 1);

    it_CreateMagicWeapon(kBroadSwordSilver, kBroadSword, 1, kSilverAttribute);

    it_CreateMagicWeapon(kBroadSwordPoison, kBroadSword, 0, kPoisonAttribute);

    it_Ingredients(kBroadSwordPoison, kPoisoning, 2, 1, kBroadSword, 1, kPoison, 0, 0, 0, 0, 0, 0, 1);

    it_CreateMagicWeapon(kScimitarSpeed, kScimitar, 1, kSpeedAttribute);

    it_CreateMagicWeapon(kScimitarPower, kScimitar, 1, kPowerAttribute);

    it_CreateMagicWeapon(kScimitarDurability, kScimitar, 1, kDurabilityAttribute);

    it_Ingredients(kScimitarPower, kBlacksmithing, 11, 1, kScimitar, 10, kIngot, 1, kEssenceOfPower, 0, 0, 0, 0, 1);
    it_Ingredients(kScimitarDurability, kBlacksmithing, 10, 1, kScimitar, 10, kIngot, 1, kEssenceOfDurability, 0, 0, 0, 0, 1);
    it_Ingredients(kScimitarSpeed, kBlacksmithing, 12, 1, kScimitar, 10, kIngot, 1, kEssenceOfSpeed, 0, 0, 0, 0, 1);

    it_CreateMagicWeapon(kScimitarSilver, kScimitar, 1, kSilverAttribute);

    it_CreateMagicWeapon(kScimitarPoison, kScimitar, 0, kPoisonAttribute);

    it_Ingredients(kScimitarPoison, kPoisoning, 5, 1, kScimitar, 1, kPoison, 0, 0, 0, 0, 0, 0, 1);

    it_CreateMagicWeapon(kKnifeSpeed, kKnife, 1, kSpeedAttribute);

    it_CreateMagicWeapon(kKnifePower, kKnife, 1, kPowerAttribute);

    it_CreateMagicWeapon(kKnifeDurability, kKnife, 1, kDurabilityAttribute);

    it_Ingredients(kKnifePower, kBlacksmithing, 11, 1, kKnife, 10, kIngot, 1, kEssenceOfPower, 0, 0, 0, 0, 1);
    it_Ingredients(kKnifeDurability, kBlacksmithing, 10, 1, kKnife, 10, kIngot, 1, kEssenceOfDurability, 0, 0, 0, 0, 1);
    it_Ingredients(kKnifeSpeed, kBlacksmithing, 12, 1, kKnife, 10, kIngot, 1, kEssenceOfSpeed, 0, 0, 0, 0, 1);

    it_CreateMagicWeapon(kKnifeSilver, kKnife, 1, kSilverAttribute);

    it_CreateMagicWeapon(kKnifePoison, kKnife, 0, kPoisonAttribute);

    it_Ingredients(kKnifePoison, kPoisoning, 1, 1, kKnife, 1, kPoison, 0, 0, 0, 0, 0, 0, 1);

    it_CreateMagicWeapon(kStaveSpeed, kStave, 1, kSpeedAttribute);

    it_CreateMagicWeapon(kStavePower, kStave, 1, kPowerAttribute);

    it_CreateMagicWeapon(kStaveDurability, kStave, 1, kDurabilityAttribute);
    // Dave 09-05-2011
    it_Ingredients(kStavePower, kWoodworking, 10, 1, kStave, 5, kBoard, 1, kEssenceOfPower, 0, 0, 0, 0, 1);
    it_Ingredients(kStaveDurability, kWoodworking, 9, 1, kStave, 5, kBoard, 1, kEssenceOfDurability, 0, 0, 0, 0, 1);
    it_Ingredients(kStaveSpeed, kWoodworking, 11, 1, kStave, 5, kBoard, 1, kEssenceOfSpeed, 0, 0, 0, 0, 1);

    it_CreateMagicWeapon(kSickleSpeed, kSickle, 1, kSpeedAttribute);

    it_CreateMagicWeapon(kSicklePower, kSickle, 1, kPowerAttribute);

    it_CreateMagicWeapon(kSickleDurability, kSickle, 1, kDurabilityAttribute);

    it_Ingredients(kSicklePower, kBlacksmithing, 11, 1, kSickle, 10, kIngot, 1, kEssenceOfPower, 0, 0, 0, 0, 1);
    it_Ingredients(kSickleDurability, kBlacksmithing, 10, 1, kSickle, 10, kIngot, 1, kEssenceOfDurability, 0, 0, 0, 0, 1);
    it_Ingredients(kSickleSpeed, kBlacksmithing, 12, 1, kSickle, 10, kIngot, 1, kEssenceOfSpeed, 0, 0, 0, 0, 1);

    it_CreateMagicWeapon(kSickleSilver, kSickle, 1, kSilverAttribute);

    it_CreateMagicWeapon(kSicklePoison, kSickle, 0, kPoisonAttribute);

    it_Ingredients(kSicklePoison, kPoisoning, 6, 1, kSickle, 1, kPoison, 0, 0, 0, 0, 0, 0, 1);

    it_CreateMagicWeapon(kClubSpeed, kClub, 1, kSpeedAttribute);

    it_CreateMagicWeapon(kClubPower, kClub, 1, kPowerAttribute);

    it_CreateMagicWeapon(kClubDurability, kClub, 1, kDurabilityAttribute);
    // Dave 09-05-2011
    it_Ingredients(kClubPower, kWoodworking, 10, 1, kClub, 5, kBoard, 1, kEssenceOfPower, 0, 0, 0, 0, 1);
    it_Ingredients(kClubDurability, kWoodworking, 9, 1, kClub, 5, kBoard, 1, kEssenceOfDurability, 0, 0, 0, 0, 1);
    it_Ingredients(kClubSpeed, kWoodworking, 11, 1, kClub, 5, kBoard, 1, kEssenceOfSpeed, 0, 0, 0, 0, 1);

    it_CreateMagicWeapon(kFlailSpeed, kFlail, 1, kSpeedAttribute);

    it_CreateMagicWeapon(kFlailPower, kFlail, 1, kPowerAttribute);

    it_CreateMagicWeapon(kFlailDurability, kFlail, 1, kDurabilityAttribute);

    it_Ingredients(kFlailPower, kBlacksmithing, 11, 1, kFlail, 10, kIngot, 1, kEssenceOfPower, 0, 0, 0, 0, 1);
    it_Ingredients(kFlailDurability, kBlacksmithing, 10, 1, kFlail, 10, kIngot, 1, kEssenceOfDurability, 0, 0, 0, 0, 1);
    it_Ingredients(kFlailSpeed, kBlacksmithing, 12, 1, kFlail, 10, kIngot, 1, kEssenceOfSpeed, 0, 0, 0, 0, 1);

    it_CreateMagicWeapon(kShortBowSpeed, kShortBow, 1, kSpeedAttribute);

    it_CreateMagicWeapon(kShortBowPower, kShortBow, 1, kPowerAttribute);

    it_CreateMagicWeapon(kShortBowDurability, kShortBow, 1, kDurabilityAttribute);

    it_Ingredients(kShortBowPower, kWoodworking, 11, 1, kShortBow, 5, kBoard, 1, kEssenceOfPower, 0, 0, 0, 0, 1);
    it_Ingredients(kShortBowDurability, kWoodworking, 10, 1, kShortBow, 5, kBoard, 1, kEssenceOfDurability, 0, 0, 0, 0, 1);
    it_Ingredients(kShortBowSpeed, kWoodworking, 12, 1, kShortBow, 5, kBoard, 1, kEssenceOfSpeed, 0, 0, 0, 0, 1);

    it_CreateMagicWeapon(kLongBowSpeed, kLongBow, 1, kSpeedAttribute);

    it_CreateMagicWeapon(kLongBowPower, kLongBow, 1, kPowerAttribute);

    it_CreateMagicWeapon(kLongBowDurability, kLongBow, 1, kDurabilityAttribute);

    it_Ingredients(kLongBowPower, kWoodworking, 11, 1, kLongBow, 5, kBoard, 1, kEssenceOfPower, 0, 0, 0, 0, 1);
    it_Ingredients(kLongBowDurability, kWoodworking, 10, 1, kLongBow, 5, kBoard, 1, kEssenceOfDurability, 0, 0, 0, 0, 1);
    it_Ingredients(kLongBowSpeed, kWoodworking, 12, 1, kLongBow, 5, kBoard, 1, kEssenceOfSpeed, 0, 0, 0, 0, 1);

    it_CreateMagicWeapon(kBattleAxeSpeed, kBattleAxe, 1, kSpeedAttribute);

    it_CreateMagicWeapon(kBattleAxePower, kBattleAxe, 1, kPowerAttribute);

    it_CreateMagicWeapon(kBattleAxeDurability, kBattleAxe, 1, kDurabilityAttribute);

    it_Ingredients(kBattleAxePower, kBlacksmithing, 11, 1, kBattleAxe, 10, kIngot, 1, kEssenceOfPower, 0, 0, 0, 0, 1);
    it_Ingredients(kBattleAxeDurability, kBlacksmithing, 10, 1, kBattleAxe, 10, kIngot, 1, kEssenceOfDurability, 0, 0, 0, 0, 1);
    it_Ingredients(kBattleAxeSpeed, kBlacksmithing, 12, 1, kBattleAxe, 10, kIngot, 1, kEssenceOfSpeed, 0, 0, 0, 0, 1);

    it_CreateMagicWeapon(kBattleAxeSilver, kBattleAxe, 1, kSilverAttribute);

    it_CreateMagicWeapon(kBattleAxePoison, kBattleAxe, 0, kPoisonAttribute);

    it_Ingredients(kBattleAxePoison, kPoisoning, 8, 1, kBattleAxe, 1, kPoison, 0, 0, 0, 0, 0, 0, 1);

    it_CreateMagicWeapon(kHandAxeSpeed, kHandAxe, 1, kSpeedAttribute);

    it_CreateMagicWeapon(kHandAxePower, kHandAxe, 1, kPowerAttribute);

    it_CreateMagicWeapon(kHandAxeDurability, kHandAxe, 1, kDurabilityAttribute);

    it_CreateMagicWeapon(kHandAxeSilver, kHandAxe, 1, kSilverAttribute);

    it_CreateMagicWeapon(kHandAxePoison, kHandAxe, 0, kPoisonAttribute);

    it_Ingredients(kHandAxePoison, kPoisoning, 1, 1, kHandAxe, 1, kPoison, 0, 0, 0, 0, 0, 0, 1);

    it_CreateMagicWeapon(kGlaiveSpeed, kGlaive, 1, kSpeedAttribute);

    it_CreateMagicWeapon(kGlaivePower, kGlaive, 1, kPowerAttribute);

    it_CreateMagicWeapon(kGlaiveDurability, kGlaive, 1, kDurabilityAttribute);

    it_Ingredients(kGlaivePower, kBlacksmithing, 11, 1, kGlaive, 10, kIngot, 1, kEssenceOfPower, 0, 0, 0, 0, 1);
    it_Ingredients(kGlaiveDurability, kBlacksmithing, 10, 1, kGlaive, 10, kIngot, 1, kEssenceOfDurability, 0, 0, 0, 0, 1);
    it_Ingredients(kGlaiveSpeed, kBlacksmithing, 12, 1, kGlaive, 10, kIngot, 1, kEssenceOfSpeed, 0, 0, 0, 0, 1);

    it_CreateMagicWeapon(kGlaiveSilver, kGlaive, 1, kSilverAttribute);

    it_CreateMagicWeapon(kGlaivePoison, kGlaive, 0, kPoisonAttribute);

    it_Ingredients(kGlaivePoison, kPoisoning, 8, 1, kGlaive, 1, kPoison, 0, 0, 0, 0, 0, 0, 1);

    it_CreateMagicWeapon(kSpearSpeed, kSpear, 1, kSpeedAttribute);

    it_CreateMagicWeapon(kSpearPower, kSpear, 1, kPowerAttribute);

    it_CreateMagicWeapon(kSpearDurability, kSpear, 1, kDurabilityAttribute);

    it_Ingredients(kSpearPower, kBlacksmithing, 11, 1, kSpear, 10, kIngot, 1, kEssenceOfPower, 0, 0, 0, 0, 1);
    it_Ingredients(kSpearDurability, kBlacksmithing, 10, 1, kSpear, 10, kIngot, 1, kEssenceOfDurability, 0, 0, 0, 0, 1);
    it_Ingredients(kSpearSpeed, kBlacksmithing, 12, 1, kSpear, 10, kIngot, 1, kEssenceOfSpeed, 0, 0, 0, 0, 1);

    it_CreateMagicWeapon(kSpearSilver, kSpear, 1, kSilverAttribute);

    it_CreateMagicWeapon(kSpearPoison, kSpear, 0, kPoisonAttribute);

    it_Ingredients(kSpearPoison, kPoisoning, 3, 1, kSpear, 1, kPoison, 0, 0, 0, 0, 0, 0, 1);

    it_CreateMagicWeapon(kWarHammerSpeed, kWarHammer, 1, kSpeedAttribute);

    it_CreateMagicWeapon(kWarHammerPower, kWarHammer, 1, kPowerAttribute);

    it_CreateMagicWeapon(kWarHammerDurability, kWarHammer, 1, kDurabilityAttribute);

    it_Ingredients(kWarHammerPower, kBlacksmithing, 11, 1, kWarHammer, 10, kIngot, 1, kEssenceOfPower, 0, 0, 0, 0, 1);
    it_Ingredients(kWarHammerDurability, kBlacksmithing, 10, 1, kWarHammer, 10, kIngot, 1, kEssenceOfDurability, 0, 0, 0, 0, 1);
    it_Ingredients(kWarHammerSpeed, kBlacksmithing, 12, 1, kWarHammer, 10, kIngot, 1, kEssenceOfSpeed, 0, 0, 0, 0, 1);

    it_CreateMagicWeapon(kMaceSpeed, kMace, 1, kSpeedAttribute);

    it_CreateMagicWeapon(kMacePower, kMace, 1, kPowerAttribute);

    it_CreateMagicWeapon(kMaceDurability, kMace, 1, kDurabilityAttribute);

    it_Ingredients(kMacePower, kBlacksmithing, 11, 1, kMace, 10, kIngot, 1, kEssenceOfPower, 0, 0, 0, 0, 1);
    it_Ingredients(kMaceDurability, kBlacksmithing, 10, 1, kMace, 10, kIngot, 1, kEssenceOfDurability, 0, 0, 0, 0, 1);
    it_Ingredients(kMaceSpeed, kBlacksmithing, 12, 1, kMace, 10, kIngot, 1, kEssenceOfSpeed, 0, 0, 0, 0, 1);
}
#ifdef _SERVER
// ----------------------------------------------------------------- //
void fi_GetBankSettings(void)
// ----------------------------------------------------------------- //

{
    FILE *dataStream;
    char inStr[kStringLength];
    // char                                 rinStr[kStringLength];
    // char                                 value[kStringLength];
    int i;
    int j;
    // int                                      k;
    int start;
    char numStr1[kStringLength];
    char numStr2[kStringLength];
    char numStr3[kStringLength];
    char numStr4[kStringLength];
    SInt32 num1;
    SInt32 num2;
    SInt32 num3;
    SInt32 num4;
    int currentBank;
    char filename[kStringLength];

    fi_StartDebugTimer();

    for (i = 0; i > kMaxBanks; i++)
        tb_SetRect(&bankRect[i], 0, 0, 0, 0);

    currentBank = 0;

    strcpy(filename, APP_PATH);
    strcat(filename, "Server Settings");
    dataStream = fopen(filename, "r");

    if (dataStream != NULL)
    {
        while (!feof(dataStream))
        {
            fi_CheckDebugTimer((char*)"fi_GetBankSettings");

            if (!fgets(inStr, kStringLength, dataStream))
            {
                fclose(dataStream);
                return;
            }

            if (strncmp("#bank", inStr, 5) == 0)
            {
                start = 0;

                for (i = 0; i < strlen(inStr); i++)
                    if (inStr[i] == '(')
                    {
                        start = i + 1;
                        break;
                    }

                strcpy(numStr1, "");

                strcpy(numStr2, "");
                strcpy(numStr3, "");
                strcpy(numStr4, "");

                if ((start > 0) && (start < strlen(inStr)))
                {
                    j = 0;

                    for (i = start; i < strlen(inStr); i++)
                    {
                        if (inStr[i] == ',')
                            break;

                        numStr1[j] = inStr[i];

                        numStr1[j + 1] = '\0';

                        j++;

                        start++;
                    }

                    start++;

                    j = 0;

                    for (i = start; i < strlen(inStr); i++)
                    {
                        if (inStr[i] == ',')
                            break;

                        numStr2[j] = inStr[i];

                        numStr2[j + 1] = '\0';

                        j++;

                        start++;
                    }

                    start++;

                    j = 0;

                    for (i = start; i < strlen(inStr); i++)
                    {
                        if (inStr[i] == ',')
                            break;

                        numStr3[j] = inStr[i];

                        numStr3[j + 1] = '\0';

                        j++;

                        start++;
                    }

                    start++;

                    j = 0;

                    for (i = start; i < strlen(inStr); i++)
                    {
                        if (inStr[i] == ')')
                            break;

                        numStr4[j] = inStr[i];

                        numStr4[j + 1] = '\0';

                        j++;

                        start++;
                    }

                    tb_StringToNum(numStr1, &num1);

                    tb_StringToNum(numStr2, &num2);
                    tb_StringToNum(numStr3, &num3);
                    tb_StringToNum(numStr4, &num4);

                    if (currentBank < kMaxBanks)
                    {
                        tb_SetRect(&bankRect[currentBank], num1, num2, num3, num4);
                        currentBank++;
                    }
                }
            }
        }

        fclose(dataStream);

        return;
    }

    return;
}
#endif
#ifdef _SERVER
// ----------------------------------------------------------------- //
void fi_GetTempleSettings(void)
// ----------------------------------------------------------------- //

{
    FILE *dataStream;
    char inStr[kStringLength];
    // char                                 rinStr[kStringLength];
    // char                                 value[kStringLength];
    int i;
    int j;
    // int                                      k;
    int start;
    char numStr1[kStringLength];
    char numStr2[kStringLength];
    char numStr3[kStringLength];
    char numStr4[kStringLength];
    SInt32 num1;
    SInt32 num2;
    SInt32 num3;
    SInt32 num4;
    int currentTemple;
    char filename[kStringLength];

    for (i = 0; i > kMaxTemples; i++)
        tb_SetRect(&templeRect[i], 0, 0, 0, 0);

    currentTemple = 0;

    fi_StartDebugTimer();

    strcpy(filename, APP_PATH);
    strcat(filename, "Server Settings");
    dataStream = fopen(filename, "r");

    if (dataStream != NULL)
    {
        while (!feof(dataStream))
        {
            fi_CheckDebugTimer((char*)"fi_GetTempleSettings");

            if (!fgets(inStr, kStringLength, dataStream))
            {
                fclose(dataStream);
                return;
            }

            if (strncmp("#temple", inStr, 7) == 0)
            {
                start = 0;

                for (i = 0; i < strlen(inStr); i++)
                    if (inStr[i] == '(')
                    {
                        start = i + 1;
                        break;
                    }

                strcpy(numStr1, "");

                strcpy(numStr2, "");
                strcpy(numStr3, "");
                strcpy(numStr4, "");

                if ((start > 0) && (start < strlen(inStr)))
                {
                    j = 0;

                    for (i = start; i < strlen(inStr); i++)
                    {
                        if (inStr[i] == ',')
                            break;

                        numStr1[j] = inStr[i];

                        numStr1[j + 1] = '\0';

                        j++;

                        start++;
                    }

                    start++;

                    j = 0;

                    for (i = start; i < strlen(inStr); i++)
                    {
                        if (inStr[i] == ',')
                            break;

                        numStr2[j] = inStr[i];

                        numStr2[j + 1] = '\0';

                        j++;

                        start++;
                    }

                    start++;

                    j = 0;

                    for (i = start; i < strlen(inStr); i++)
                    {
                        if (inStr[i] == ',')
                            break;

                        numStr3[j] = inStr[i];

                        numStr3[j + 1] = '\0';

                        j++;

                        start++;
                    }

                    start++;

                    j = 0;

                    for (i = start; i < strlen(inStr); i++)
                    {
                        if (inStr[i] == ')')
                            break;

                        numStr4[j] = inStr[i];

                        numStr4[j + 1] = '\0';

                        j++;

                        start++;
                    }

                    tb_StringToNum(numStr1, &num1);

                    tb_StringToNum(numStr2, &num2);
                    tb_StringToNum(numStr3, &num3);
                    tb_StringToNum(numStr4, &num4);

                    if (currentTemple < kMaxTemples)
                    {
                        tb_SetRect(&templeRect[currentTemple], num1, num2, num3, num4);
                        currentTemple++;
                    }
                }
            }
        }

        fclose(dataStream);

        return;
    }

    return;
}
#endif
#ifdef _SERVER
// ----------------------------------------------------------------- //
void fi_GetPortalSettings(void)
// ----------------------------------------------------------------- //

{
    FILE *dataStream;
    char inStr[kStringLength];
    // char                                 rinStr[kStringLength];
    // char                                 value[kStringLength];
    int i;
    int j;
    // int                                      k;
    int start;
    char numStr1[kStringLength];
    char numStr2[kStringLength];
    char numStr3[kStringLength];
    char numStr4[kStringLength];
    char numStr5[kStringLength];
    char numStr6[kStringLength];
    char numStr7[kStringLength];
    SInt32 num1;
    SInt32 num2;
    SInt32 num3;
    SInt32 num4;
    SInt32 num5;
    SInt32 num6;
    SInt32 num7;
    int currentPortal;
    char filename[kStringLength];

    for (i = 0; i > kMaxPortals; i++)
    {
        tb_SetRect(&portalRect[i], 0, 0, 0, 0);
        portalItem[i] = 0;
        portalRow[i] = 0;
        portalCol[i] = 0;
    }

    currentPortal = 0;

    fi_StartDebugTimer();

    strcpy(filename, APP_PATH);
    strcat(filename, "Server Settings");
    dataStream = fopen(filename, "r");

    if (dataStream != NULL)
    {
        while (!feof(dataStream))
        {
            fi_CheckDebugTimer((char*)"fi_GetPortalSettings");

            if (!fgets(inStr, kStringLength, dataStream))
            {
                fclose(dataStream);
                return;
            }

            if (strncmp("#portal", inStr, 7) == 0)
            {
                start = 0;

                for (i = 0; i < strlen(inStr); i++)
                    if (inStr[i] == '(')
                    {
                        start = i + 1;
                        break;
                    }

                strcpy(numStr1, "");

                strcpy(numStr2, "");
                strcpy(numStr3, "");
                strcpy(numStr4, "");
                strcpy(numStr5, "");
                strcpy(numStr6, "");
                strcpy(numStr7, "");

                if ((start > 0) && (start < strlen(inStr)))
                {
                    j = 0;

                    for (i = start; i < strlen(inStr); i++)
                    {
                        if (inStr[i] == ',')
                            break;

                        numStr1[j] = inStr[i];

                        numStr1[j + 1] = '\0';

                        j++;

                        start++;
                    }

                    start++;

                    j = 0;

                    for (i = start; i < strlen(inStr); i++)
                    {
                        if (inStr[i] == ',')
                            break;

                        numStr2[j] = inStr[i];

                        numStr2[j + 1] = '\0';

                        j++;

                        start++;
                    }

                    start++;

                    j = 0;

                    for (i = start; i < strlen(inStr); i++)
                    {
                        if (inStr[i] == ',')
                            break;

                        numStr3[j] = inStr[i];

                        numStr3[j + 1] = '\0';

                        j++;

                        start++;
                    }

                    start++;

                    j = 0;

                    for (i = start; i < strlen(inStr); i++)
                    {
                        if (inStr[i] == ',')
                            break;

                        numStr4[j] = inStr[i];

                        numStr4[j + 1] = '\0';

                        j++;

                        start++;
                    }

                    start++;

                    j = 0;

                    for (i = start; i < strlen(inStr); i++)
                    {
                        if (inStr[i] == ',')
                            break;

                        numStr5[j] = inStr[i];

                        numStr5[j + 1] = '\0';

                        j++;

                        start++;
                    }

                    start++;

                    j = 0;

                    for (i = start; i < strlen(inStr); i++)
                    {
                        if (inStr[i] == ',')
                            break;

                        numStr6[j] = inStr[i];

                        numStr6[j + 1] = '\0';

                        j++;

                        start++;
                    }

                    start++;

                    j = 0;

                    for (i = start; i < strlen(inStr); i++)
                    {
                        if (inStr[i] == ')')
                            break;

                        numStr7[j] = inStr[i];

                        numStr7[j + 1] = '\0';

                        j++;

                        start++;
                    }

                    tb_StringToNum(numStr1, &num1);

                    tb_StringToNum(numStr2, &num2);
                    tb_StringToNum(numStr3, &num3);
                    tb_StringToNum(numStr4, &num4);
                    tb_StringToNum(numStr5, &num5);
                    tb_StringToNum(numStr6, &num6);
                    tb_StringToNum(numStr7, &num7);

                    if (currentPortal < kMaxPortals)
                    {
                        tb_SetRect(&portalRect[currentPortal], num1, num2, num3, num4);
                        portalItem[currentPortal] = (int)num5;
                        portalRow[currentPortal] = (int)num6;
                        portalCol[currentPortal] = (int)num7;
                        currentPortal++;
                    }
                }
            }
        }

        fclose(dataStream);

        return;
    }

    return;
}
#endif
// ----------------------------------------------------------------- //
void fi_GetStableSettings(void)
// ----------------------------------------------------------------- //

{
    FILE *dataStream;
    char inStr[kStringLength];
    // char                                 rinStr[kStringLength];
    // char                                 value[kStringLength];
    int i;
    int j;
    // int                                      k;
    int start;
    char numStr1[kStringLength];
    char numStr2[kStringLength];
    char numStr3[kStringLength];
    char numStr4[kStringLength];
    SInt32 num1;
    SInt32 num2;
    SInt32 num3;
    SInt32 num4;
    int currentStable;
    char filename[kStringLength];

    for (i = 0; i < kMaxStables; i++)
        tb_SetRect(&stableRect[i], 0, 0, 0, 0);

    currentStable = 0;

    fi_StartDebugTimer();

    strcpy(filename, APP_PATH);
    strcat(filename, "Server Settings");
    dataStream = fopen(filename, "r");

    if (dataStream != NULL)
    {
        while (!feof(dataStream))
        {
            fi_CheckDebugTimer((char *)"fi_GetStableSettings");

            if (!fgets(inStr, kStringLength, dataStream))
            {
                fclose(dataStream);
                return;
            }

            if (strncmp("#stable", inStr, 7) == 0)
            {
                start = 0;

                for (i = 0; i < strlen(inStr); i++)
                    if (inStr[i] == '(')
                    {
                        start = i + 1;
                        break;
                    }

                strcpy(numStr1, "");

                strcpy(numStr2, "");
                strcpy(numStr3, "");
                strcpy(numStr4, "");

                if ((start > 0) && (start < strlen(inStr)))
                {
                    j = 0;

                    for (i = start; i < strlen(inStr); i++)
                    {
                        if (inStr[i] == ',')
                            break;

                        numStr1[j] = inStr[i];

                        numStr1[j + 1] = '\0';

                        j++;

                        start++;
                    }

                    start++;

                    j = 0;

                    for (i = start; i < strlen(inStr); i++)
                    {
                        if (inStr[i] == ',')
                            break;

                        numStr2[j] = inStr[i];

                        numStr2[j + 1] = '\0';

                        j++;

                        start++;
                    }

                    start++;

                    j = 0;

                    for (i = start; i < strlen(inStr); i++)
                    {
                        if (inStr[i] == ',')
                            break;

                        numStr3[j] = inStr[i];

                        numStr3[j + 1] = '\0';

                        j++;

                        start++;
                    }

                    start++;

                    j = 0;

                    for (i = start; i < strlen(inStr); i++)
                    {
                        if (inStr[i] == ')')
                            break;

                        numStr4[j] = inStr[i];

                        numStr4[j + 1] = '\0';

                        j++;

                        start++;
                    }

                    tb_StringToNum(numStr1, &num1);

                    tb_StringToNum(numStr2, &num2);
                    tb_StringToNum(numStr3, &num3);
                    tb_StringToNum(numStr4, &num4);

                    if (currentStable < kMaxStables)
                    {
                        tb_SetRect(&stableRect[currentStable], num1, num2, num3, num4);
                        currentStable++;
                    }
                }
            }
        }

        fclose(dataStream);

        return;
    }

    return;
}

// ----------------------------------------------------------------- //
void fi_GetLadderSettings(void)
// ----------------------------------------------------------------- //

{
    FILE *dataStream;
    char inStr[kStringLength];
    // char                                 rinStr[kStringLength];
    // char                                 value[kStringLength];
    int i;
    int j;
    // int                                      k;
    int start;
    char numStr1[kStringLength];
    char numStr2[kStringLength];
    char numStr3[kStringLength];
    char numStr4[kStringLength];
    SInt32 num1;
    SInt32 num2;
    SInt32 num3;
    SInt32 num4;
    int currentLadder;
    char filename[kStringLength];

    for (i = 1; i < kMaxLadders; i++)
    {
        ladderJump[i].sRow = 0;
        ladderJump[i].sCol = 0;
        ladderJump[i].dRow = 0;
        ladderJump[i].dCol = 0;
    }

    currentLadder = 1;

    fi_StartDebugTimer();

    strcpy(filename, APP_PATH);
    strcat(filename, "Server Settings");
    dataStream = fopen(filename, "r");

    if (dataStream != NULL)
    {
        while (!feof(dataStream))
        {
            fi_CheckDebugTimer((char *)"fi_GetLadderSettings");

            if (!fgets(inStr, kStringLength, dataStream))
            {
                fclose(dataStream);
                return;
            }

            if (strncmp("#jump", inStr, 5) == 0)
            {
                start = 0;

                for (i = 0; i < strlen(inStr); i++)
                    if (inStr[i] == '(')
                    {
                        start = i + 1;
                        break;
                    }

                strcpy(numStr1, "");

                strcpy(numStr2, "");
                strcpy(numStr3, "");
                strcpy(numStr4, "");

                if ((start > 0) && (start < strlen(inStr)))
                {
                    j = 0;

                    for (i = start; i < strlen(inStr); i++)
                    {
                        if (inStr[i] == ',')
                            break;

                        numStr1[j] = inStr[i];

                        numStr1[j + 1] = '\0';

                        j++;

                        start++;
                    }

                    start++;

                    j = 0;

                    for (i = start; i < strlen(inStr); i++)
                    {
                        if (inStr[i] == ',')
                            break;

                        numStr2[j] = inStr[i];

                        numStr2[j + 1] = '\0';

                        j++;

                        start++;
                    }

                    start++;

                    j = 0;

                    for (i = start; i < strlen(inStr); i++)
                    {
                        if (inStr[i] == ',')
                            break;

                        numStr3[j] = inStr[i];

                        numStr3[j + 1] = '\0';

                        j++;

                        start++;
                    }

                    start++;

                    j = 0;

                    for (i = start; i < strlen(inStr); i++)
                    {
                        if (inStr[i] == ')')
                            break;

                        numStr4[j] = inStr[i];

                        numStr4[j + 1] = '\0';

                        j++;

                        start++;
                    }

                    tb_StringToNum(numStr1, &num1);

                    tb_StringToNum(numStr2, &num2);
                    tb_StringToNum(numStr3, &num3);
                    tb_StringToNum(numStr4, &num4);

                    if (num1 < 0)
                        continue;

                    if (num1 >= kMapWidth)
                        continue;

                    if (num2 < 0)
                        continue;

                    if (num2 >= kMapWidth)
                        continue;

                    if (num3 < 0)
                        continue;

                    if (num3 >= kMapWidth)
                        continue;

                    if (num4 < 0)
                        continue;

                    if (num4 >= kMapWidth)
                        continue;

                    if (currentLadder < kMaxLadders)
                    {
                        ladderJump[currentLadder].sRow = num1;
                        ladderJump[currentLadder].sCol = num2;
                        ladderJump[currentLadder].dRow = num3;
                        ladderJump[currentLadder].dCol = num4;

                        ladderNum[ladderJump[currentLadder].sRow][ladderJump[currentLadder].sCol].number = currentLadder;

                        currentLadder++;
                    }
                }
            }
        }

        fclose(dataStream);

        return;
    }

    return;
}

// ----------------------------------------------------------------- //
void fi_GetItemSettings(void)
// ----------------------------------------------------------------- //

{
    FILE *dataStream;
    char inStr[kStringLength];
    // char                                 rinStr[kStringLength];
    // char                                 value[kStringLength];
    int i;
    int j;
    // int                                      k;
    int start;
    char numStr1[kStringLength];
    char numStr2[kStringLength];
    SInt32 num1;
    SInt32 num2;
    char filename[kStringLength];

    fi_StartDebugTimer();
    strcpy(filename, APP_PATH);
    strcat(filename, "Item Settings");
    dataStream = fopen(filename, "r");

    if (dataStream != NULL)
    {
        while (!feof(dataStream))
        {
            fi_CheckDebugTimer((char *)"fi_GetItemSettings");

            if (!fgets(inStr, kStringLength, dataStream))
            {
                fclose(dataStream);
                return;
            }

            if (strncmp("#item", inStr, 5) == 0)
            {
                start = 0;

                for (i = 0; i < strlen(inStr); i++)
                    if (inStr[i] == '(')
                    {
                        start = i + 1;
                        break;
                    }

                strcpy(numStr1, "");

                strcpy(numStr2, "");

                if ((start > 0) && (start < strlen(inStr)))
                {
                    j = 0;

                    for (i = start; i < strlen(inStr); i++)
                    {
                        if (inStr[i] == ',')
                            break;

                        numStr1[j] = inStr[i];

                        numStr1[j + 1] = '\0';

                        j++;

                        start++;
                    }

                    start++;

                    j = 0;

                    for (i = start; i < strlen(inStr); i++)
                    {
                        if (inStr[i] == ')')
                            break;

                        numStr2[j] = inStr[i];

                        numStr2[j + 1] = '\0';

                        j++;

                        start++;
                    }

                    tb_StringToNum(numStr1, &num1);

                    tb_StringToNum(numStr2, &num2);

                    if (num1 < 0)
                        continue;

                    if (num1 >= kMaxItems)
                        continue;

                    if (num2 < 1)
                        continue;

                    if (num2 > 60000)
                        continue;

                    itemList[num1].price = num2;
                }
            }
        }

        fclose(dataStream);

        return;
    }

    return;
}
#ifdef _SERVER
// ----------------------------------------------------------------- //
void fi_GetGMSettings(void)
// ----------------------------------------------------------------- //

{
    FILE *dataStream;
    char inStr[kStringLength] = {0};
    // char                                 rinStr[kStringLength];
    // char                                 value[kStringLength];
    int i;
    int j;
    // int                                      k;
    int start;
    char numStr1[kStringLength] = {0};
    char numStr2[kStringLength] = {0};
    SInt32 num1;
    SInt32 num2;
    // long                                 num3;
    // long                                 num4;
    int currentJump;
    char command[kStringLength] = {0};
    char filename[kStringLength] = {0};

    for (i = 0; i < kMaxGMJumps; i++)
    {
        strcpy(gmJump[i].command, "");
        gmJump[i].row = 0;
        gmJump[i].col = 0;
    }

    currentJump = 0;

    fi_StartDebugTimer();
    strcpy(filename, APP_PATH);
    strcat(filename, "Server Settings");
    dataStream = fopen(filename, "r");

    if (dataStream != NULL)
    {
        fi_CheckDebugTimer((char*)"fi_GetGMSettings");

        while (!feof(dataStream))
        {
            if (!fgets(inStr, kStringLength, dataStream))
            {
                fclose(dataStream);
                return;
            }

            if (strncmp("#gmjump", inStr, 7) == 0)
            {
                start = 0;

                for (i = 0; i < strlen(inStr); i++)
                    if (inStr[i] == '"')
                    {
                        start = i + 1;
                        break;
                    }

                strcpy(command, "");

                j = 0;

                for (i = start; i < strlen(inStr); i++)
                {
                    if (inStr[i] == '"')
                        break;

                    if (j < 47)
                    {
                        command[j] = inStr[i];
                        command[j + 1] = '\0';
                        j++;
                    }
                }

                start = i;

                for (i = start; i < strlen(inStr); i++)
                    if (inStr[i] == ',')
                    {
                        start = i + 1;
                        break;
                    }

                if (start >= strlen(inStr))
                    continue;

                strcpy(numStr1, "");

                strcpy(numStr2, "");

                if ((start > 0) && (start < strlen(inStr)))
                {
                    j = 0;

                    for (i = start; i < strlen(inStr); i++)
                    {
                        if (inStr[i] == ',')
                            break;

                        numStr1[j] = inStr[i];

                        numStr1[j + 1] = '\0';

                        j++;

                        start++;
                    }

                    start++;

                    j = 0;

                    for (i = start; i < strlen(inStr); i++)
                    {
                        if (inStr[i] == ')')
                            break;

                        numStr2[j] = inStr[i];

                        numStr2[j + 1] = '\0';

                        j++;

                        start++;
                    }

                    tb_StringToNum(numStr1, &num1);

                    tb_StringToNum(numStr2, &num2);

                    if (num1 < 0)
                        continue;

                    if (num1 >= kMapWidth)
                        continue;

                    if (num2 < 0)
                        continue;

                    if (num2 >= kMapWidth)
                        continue;

                    if (currentJump < kMaxGMJumps)
                    {
                        if (strlen(command) > kGMJumpStringLength)
                            command[kGMJumpStringLength - 1] = '\0';

                        strcpy(gmJump[currentJump].command, command);

                        gmJump[currentJump].row = (int)num1;

                        gmJump[currentJump].col = (int)num2;

                        currentJump++;
                    }
                }
            }
        }

        fclose(dataStream);

        return;
    }

    return;
}
#endif
#ifdef _SERVER
// ----------------------------------------------------------------- //
void fi_ApplyConfiguredLoginMessage(void)
// ----------------------------------------------------------------- //
{
    const char* configuredMessage = serverruntimeconfig_GetConfiguredLoginMessageText();
    FILE* dataStream;
    char filename[kStringLength];
    const char* cursor;

    if (configuredMessage == NULL || configuredMessage[0] == '\0')
    {
        return;
    }

    strcpy(filename, APP_PATH);
    strcat(filename, "Login Message");
    dataStream = fopen(filename, "w");
    if (dataStream == NULL)
    {
        fi_WriteToErrorLog((char *)"Failed to write configured Login Message.");
        return;
    }

    cursor = configuredMessage;
    while (*cursor != '\0')
    {
        if (cursor[0] == '\\' && cursor[1] == 'n')
        {
            fputc('\n', dataStream);
            cursor += 2;
            continue;
        }

        if (*cursor == '\r')
        {
            cursor++;
            continue;
        }

        fputc(*cursor, dataStream);
        cursor++;
    }

    if (configuredMessage[0] != '\0' && configuredMessage[strlen(configuredMessage) - 1] != '\n')
    {
        fputc('\n', dataStream);
    }

    fclose(dataStream);
}

// ----------------------------------------------------------------- //
void fi_SendLoginMessage(int i)
// ----------------------------------------------------------------- //

{
    FILE *dataStream;
    char inStr[kStringLength];
    char filename[kStringLength];

    strcpy(filename, APP_PATH);
    strcat(filename, "Login Message");
    dataStream = fopen(filename, "r");

    if (dataStream != NULL)
    {
        while (!feof(dataStream))
        {
            if (!fgets(inStr, kStringLength, dataStream))
            {
                fclose(dataStream);
                return;
            }

            if (strlen(inStr) > 0)
            {
                if (inStr[strlen(inStr) - 1] == '\n')
                    inStr[strlen(inStr) - 1] = '\0';

                nw_SendSystemTextToClient(i, inStr);
            }
        }

        fclose(dataStream);

        return;
    }

    return;
}

// ----------------------------------------------------------------- //
void fi_GetShopSettings(void)
// ----------------------------------------------------------------- //

{
    FILE *dataStream;
    char inStr[kStringLength];
    // char                                 rinStr[kStringLength];
    // char                                 value[kStringLength];
    int i;
    int j;
    // int                                      k;
    int start;
    char numStr1[kStringLength];
    char numStr2[kStringLength];
    char numStr3[kStringLength];
    char numStr4[kStringLength];
    SInt32 num1;
    SInt32 num2;
    SInt32 num3;
    SInt32 num4;
    int currentShop;
    int currentSlot;
    TBoolean loadingShop;
    char name[48];
    TBoolean traderShop;
    float fl;
    char filename[kStringLength];

    for (j = 0; j < kMaxShops; j++)
        for (i = 0; i < kMaxInventorySize; i++)
        {
            shop[j][i].itemID = 0;
            shop[j][i].cost = 0;
            shop[j][i].forSale = false;
            shop[j][i].willBuy = false;
            shop[j][i].transactions = 0;
            shop[j][i].availibility = 0;
        }

    for (i = 0; i < kMaxShops; i++)
    {
        tb_SetRect(&shopRect[i], 0, 0, 0, 0);
        strcpy(traderName[i], "");
    }

    currentShop = 1;

    fi_StartDebugTimer();
    strcpy(filename, APP_PATH);
    strcat(filename, "Server Settings");
    dataStream = fopen(filename, "r");

    if (dataStream != NULL)
    {
        while (!feof(dataStream))
        {
            fi_CheckDebugTimer((char*)"fi_GetShopSettings");

            if (!fgets(inStr, kStringLength, dataStream))
            {
                fclose(dataStream);
                return;
            }

            if (strncmp("#shop", inStr, 5) == 0)
            {
                start = 0;

                for (i = 0; i < strlen(inStr); i++)
                    if (inStr[i] == '(')
                    {
                        start = i + 1;
                        break;
                    }

                strcpy(numStr1, "");

                strcpy(numStr2, "");
                strcpy(numStr3, "");
                strcpy(numStr4, "");
                num1 = 0;
                num2 = 0;
                num3 = 0;
                num4 = 0;

                traderShop = false;

                for (i = 0; i < strlen(inStr); i++)
                {
                    if (inStr[i] == ';')
                        break;

                    if (inStr[i] == '"')
                    {
                        traderShop = true;
                        start = i + 1;
                        break;
                    }
                }

                if (traderShop)
                {
                    strcpy(name, "");
                    j = 0;

                    for (i = start; i < strlen(inStr); i++)
                    {
                        if (inStr[i] == '"')
                            break;

                        if (j < 47)
                        {
                            name[j] = inStr[i];
                            name[j + 1] = '\0';
                            j++;
                        }
                    }
                }
                else
                {
                    if ((start > 0) && (start < strlen(inStr)))
                    {
                        j = 0;

                        for (i = start; i < strlen(inStr); i++)
                        {
                            if (inStr[i] == ',')
                                break;

                            numStr1[j] = inStr[i];

                            numStr1[j + 1] = '\0';

                            j++;

                            start++;
                        }

                        start++;

                        j = 0;

                        for (i = start; i < strlen(inStr); i++)
                        {
                            if (inStr[i] == ',')
                                break;

                            numStr2[j] = inStr[i];

                            numStr2[j + 1] = '\0';

                            j++;

                            start++;
                        }

                        start++;

                        j = 0;

                        for (i = start; i < strlen(inStr); i++)
                        {
                            if (inStr[i] == ',')
                                break;

                            numStr3[j] = inStr[i];

                            numStr3[j + 1] = '\0';

                            j++;

                            start++;
                        }

                        start++;

                        j = 0;

                        for (i = start; i < strlen(inStr); i++)
                        {
                            if (inStr[i] == ')')
                                break;

                            numStr4[j] = inStr[i];

                            numStr4[j + 1] = '\0';

                            j++;

                            start++;
                        }

                        tb_StringToNum(numStr1, &num1);

                        tb_StringToNum(numStr2, &num2);
                        tb_StringToNum(numStr3, &num3);
                        tb_StringToNum(numStr4, &num4);
                    }
                }

                if (currentShop < kMaxShops)
                {
                    if (!traderShop)
                        tb_SetRect(&shopRect[currentShop], num1, num2, num3, num4);
                    else
                    {
                        strcpy(traderName[currentShop], name);
                        tb_SetRect(&shopRect[currentShop], 1, 1, 1, 1);
                    }

                    currentSlot = 0;

                    loadingShop = true;

                    while (loadingShop)
                    {
                        if (!fgets(inStr, kStringLength, dataStream))
                        {
                            fclose(dataStream);
                            return;
                        }

                        if (strncmp("#additem", inStr, 8) == 0)
                        {

                            start = 0;

                            for (i = 0; i < strlen(inStr); i++)
                                if (inStr[i] == '(')
                                {
                                    start = i + 1;
                                    break;
                                }

                            strcpy(numStr1, "");

                            strcpy(numStr2, "");
                            strcpy(numStr3, "");

                            if ((start > 0) && (start < strlen(inStr)))
                            {
                                j = 0;

                                for (i = start; i < strlen(inStr); i++)
                                {
                                    if (inStr[i] == ',')
                                        break;

                                    numStr1[j] = inStr[i];

                                    numStr1[j + 1] = '\0';

                                    j++;

                                    start++;
                                }

                                start++;

                                j = 0;

                                for (i = start; i < strlen(inStr); i++)
                                {
                                    if (inStr[i] == ',')
                                        break;

                                    numStr2[j] = inStr[i];

                                    numStr2[j + 1] = '\0';

                                    j++;

                                    start++;
                                }

                                start++;

                                j = 0;

                                for (i = start; i < strlen(inStr); i++)
                                {
                                    if (inStr[i] == ',')
                                        break;

                                    numStr3[j] = inStr[i];

                                    numStr3[j + 1] = '\0';

                                    j++;

                                    start++;
                                }

                                start++;

                                j = 0;

                                for (i = start; i < strlen(inStr); i++)
                                {
                                    if (inStr[i] == ')')
                                        break;

                                    numStr4[j] = inStr[i];

                                    numStr4[j + 1] = '\0';

                                    j++;

                                    start++;
                                }

                                tb_StringToNum(numStr1, &num1);

                                // tb_StringToNum(numStr2, &num2);
                                tb_StringToNum(numStr3, &num3);
                                tb_StringToFloat(numStr4, &fl);

                                if (currentSlot < kMaxInventorySize)
                                {
                                    if (strcmp(numStr2, "SELL") == 0)
                                        sh_AddItemToShop(currentShop, (int)num1, kSellOnly, (int)num3, fl);

                                    if (strcmp(numStr2, "BUY") == 0)
                                        sh_AddItemToShop(currentShop, (int)num1, kBuyOnly, (int)num3, fl);

                                    if (strcmp(numStr2, "BUYANDSELL") == 0)
                                        sh_AddItemToShop(currentShop, (int)num1, kBuyAndSell, (int)num3, fl);

                                    currentSlot++;
                                }

                                // currentSlot++;

                                // if (currentSlot>=kMaxInventorySize)
                                // currentSlot=kMaxInventorySize-1;
                                // goto NEXT_SHOP;
                            }

                            // if ((strncmp("#}shop",inStr,8)==0) || (currentSlot>=kMaxInventorySize))
                            // goto NEXT_SHOP;
                        }

                        if (strncmp("#endshop", inStr, 8) == 0)
                            loadingShop = false;
                    }

                    // NEXT_SHOP:
                    // currentShop++;
                    currentShop++;
                }

                //}
                // NEXT_SHOP:
                // currentShop++;
            }
        }

        fclose(dataStream);

        return;
    }

    return;
}
#endif
#ifdef _SERVER
// ----------------------------------------------------------------- //
void fi_GetNPCSettings(void)
// ----------------------------------------------------------------- //
{
    int cStringLength = 256;
    FILE *dataStream;
    char inStr[256];
    // char                                 rinStr[kStringLength];
    // char                                 value[kStringLength];
    int i;
    int j;
    int k;
    int start;
    char numStr1[kStringLength];
    char numStr2[kStringLength];
    char numStr3[kStringLength];
    char numStr4[kStringLength];
    char numStr5[kStringLength];
    char numStr6[kStringLength];
    char numStr7[kStringLength];
    char numStr8[kStringLength];
    char numStr9[kStringLength];
    char numStr10[kStringLength];
    SInt32 num1;
    SInt32 num2;
    SInt32 num3;
    SInt32 num4;
    SInt32 num5;
    SInt32 num6;
    SInt32 num7;
    SInt32 num8;
    SInt32 num9;
    SInt32 num10;

    char name[kStringLength];
    TBoolean loadingNPC;

    int currentNPC = 1;
    char question[kStringLength];
    char answer[kStringLength];
    char response[kStringLength];

    TBoolean hasSkinTone;
    SInt32 skinTone = kSkinToneWhite;
    char skinToneInput[kStringLength];

    TBoolean hasPants;
    TBoolean hasShirtOrRobe;
    SInt32 pants = -1;
    SInt32 shirtOrRobe = -1;
    char pantsInput[kStringLength];
    char shirtOrRobeInput[kStringLength];
    char filename[kStringLength];

    fi_StartDebugTimer();
    strcpy(filename, APP_PATH);
    strcat(filename, "NPC Settings");
    dataStream = fopen(filename, "r");

    if (dataStream != NULL)
    {
        while (!feof(dataStream))
        {
            fi_CheckDebugTimer((char*)"fi_GetNPCSettings");

            if (!fgets(inStr, cStringLength, dataStream))
            {
                fclose(dataStream);
                np_CheckNPCs();
                return;
            }

            if (strncmp("#npc", inStr, 4) == 0)
            {
                start = 0;

                for (i = 0; i < strlen(inStr); i++)
                    if (inStr[i] == '"')
                    {
                        start = i + 1;
                        break;
                    }

                j = 0;

                for (i = start; i < strlen(inStr); i++)
                    if (inStr[i] != '"')
                    {
                        name[j] = inStr[i];
                        name[j + 1] = '\0';
                        j++;

                        if (j >= kStringLength)
                            break;

                        start++;
                    }
                    else
                        break;

                name[19] = '\0';

                for (i = start; i < strlen(inStr); i++)
                    if (inStr[i] != ',')
                        start++;
                    else
                        break;

                start++;

                strcpy(numStr1, "");

                strcpy(numStr2, "");

                strcpy(numStr3, "");

                strcpy(numStr6, "");

                if ((start > 0) && (start < strlen(inStr)))
                {
                    j = 0;

                    for (i = start; i < strlen(inStr); i++)
                    {
                        if (inStr[i] == ',')
                            break;

                        numStr1[j] = inStr[i];

                        numStr1[j + 1] = '\0';

                        j++;

                        start++;
                    }

                    start++;

                    j = 0;

                    for (i = start; i < strlen(inStr); i++)
                    {
                        if (inStr[i] == ',')
                            break;

                        numStr2[j] = inStr[i];

                        numStr2[j + 1] = '\0';

                        j++;

                        start++;
                    }

                    start++;

                    j = 0;

                    for (i = start; i < strlen(inStr); i++)
                    {
                        if (inStr[i] == ',')
                            break;

                        numStr3[j] = inStr[i];

                        numStr3[j + 1] = '\0';

                        j++;

                        start++;
                    }

                    start++;

                    j = 0;

                    for (i = start; i < strlen(inStr); i++)
                    {
                        if (inStr[i] == ',')
                            break;

                        numStr6[j] = inStr[i];

                        numStr6[j + 1] = '\0';

                        j++;

                        start++;
                    }

                    start++;

                    j = 0;

                    for (i = start; i < strlen(inStr); i++)
                    {
                        if (inStr[i] == ',')
                            break;

                        numStr7[j] = inStr[i];

                        numStr7[j + 1] = '\0';

                        j++;

                        start++;
                    }

                    start++;

                    j = 0;

                    for (i = start; i < strlen(inStr); i++)
                    {
                        if (inStr[i] == ',')
                            break;

                        numStr8[j] = inStr[i];

                        numStr8[j + 1] = '\0';

                        j++;

                        start++;
                    }

                    start++;

                    j = 0;

                    for (i = start; i < strlen(inStr); i++)
                    {
                        if (inStr[i] == ',')
                            break;

                        numStr9[j] = inStr[i];

                        numStr9[j + 1] = '\0';

                        j++;

                        start++;
                    }

                    start++;
                    j = 0;

                    // Initialise optional parameters
                    hasSkinTone = false;
                    hasPants = false;
                    hasShirtOrRobe = false;

                    strcpy(skinToneInput, "");
                    strcpy(pantsInput, "");
                    strcpy(shirtOrRobeInput, "");

                    pants = -1;
                    shirtOrRobe = -1;

                    for (i = start; i < strlen(inStr); i++)
                    {
                        // Verify if the end of file or if there is a skintone set after
                        if (inStr[i] == ',')
                        {
                            hasSkinTone = true;
                            break;
                        }
                        else if (inStr[i] == ')')
                        {
                            break;
                        }

                        numStr10[j] = inStr[i];
                        numStr10[j + 1] = '\0';
                        j++;
                        start++;
                    }

                    // Read in the skintoen value
                    if (hasSkinTone == true)
                    {
                        start++;
                        j = 0;

                        for (i = start; i < strlen(inStr); i++)
                        {
                            if (inStr[i] == ',')
                            {
                                hasPants = true;
                                break;
                            }
                            else if (inStr[i] == ')')
                            {
                                break;
                            }

                            skinToneInput[j] = inStr[i];
                            skinToneInput[j + 1] = '\0';
                            j++;
                            start++;
                        }

                        tb_StringToNum(skinToneInput, &skinTone);
                    }

                    if (skinTone < 1 || skinTone > kSkinToneLimit - 1 || hasSkinTone == false)
                    {
                        skinTone = kSkinToneWhite;
                    }

                    // Read in pants
                    if (hasPants == true)
                    {
                        start++;
                        j = 0;

                        for (i = start; i < strlen(inStr); i++)
                        {
                            if (inStr[i] == ',')
                            {
                                hasShirtOrRobe = true;
                                break;
                            }
                            else if (inStr[i] == ')')
                            {
                                break;
                            }

                            pantsInput[j] = inStr[i];
                            pantsInput[j + 1] = '\0';
                            j++;
                            start++;
                        }
                    }

                    // Read in shirt/robe
                    if (hasShirtOrRobe == true)
                    {
                        start++;
                        j = 0;

                        for (i = start; i < strlen(inStr); i++)
                        {
                            if (inStr[i] == ')')
                            {
                                break;
                            }

                            shirtOrRobeInput[j] = inStr[i];
                            shirtOrRobeInput[j + 1] = '\0';
                            j++;
                            start++;
                        }
                    }

                    // Set properties for shirt/pants/robe
                    shirtOrRobe = -1;
                    pants = -1;

                    if (hasPants)
                    {
                        tb_StringToNum(pantsInput, &pants);
                        shirtOrRobe = 0;

                        if (hasShirtOrRobe)
                        {
                            tb_StringToNum(shirtOrRobeInput, &shirtOrRobe);
                        }
                    }

                    tb_StringToNum(numStr1, &num1);
                    tb_StringToNum(numStr2, &num2);
                    tb_StringToNum(numStr3, &num3);
                    tb_StringToNum(numStr6, &num6);
                    tb_StringToNum(numStr7, &num7);
                    tb_StringToNum(numStr8, &num8);
                    tb_StringToNum(numStr9, &num9);
                    tb_StringToNum(numStr10, &num10);

                    if (num3 > 200)
                        num3 = 200;

                    if ((num1 < 0) || (num1 >= kMapWidth) || (num2 < 0) || (num2 >= kMapHeight))
                    {
                        num1 = 964;
                        num2 = 654;
                        num3 = 4;
                    }

                    if (num6 == kNPCGuard)
                        np_SpawnNPC(currentNPC, num1, num2, num3, kBreastPlate, kLegsPlate, num6, num7, num8, num9, num10, skinTone, false);
                    else if (num6 == kNPCBrigand)
                        np_SpawnNPC(currentNPC, num1, num2, num3, kBreastChain, kBrownLeatherLegs, num6, num7, num8, num9, num10, skinTone, false);
                    else if (num6 == kNPCMercenary)
                        np_SpawnNPC(currentNPC, num1, num2, num3, kBreastChain, kChainLegs, num6, num7, num8, num9, num10, skinTone, false);
                    else if (num6 == kNPCDwarf1)
                        np_SpawnNPC(currentNPC, num1, num2, num3, kBlackBreastPlate, kBlackLegsPlate, num6, num7, num8, num9, num10, skinTone, false);
                    // Dave
                    else if (num6 == kNPCPrivateer)
                        np_SpawnNPC(currentNPC, num1, num2, num3, 0, kBrownLeatherLegs, num6, num7, num8, num9, num10, skinTone, false);
                    else if (hasPants)
                    {
                        np_SpawnNPC(currentNPC, num1, num2, num3, shirtOrRobe, pants, kNPCRegular, num7, num8, num9, num10, skinTone, false);
                    }
                    else
                    {
                        if (tb_Rnd(1, 7) == 1)
                            np_SpawnNPC(currentNPC, num1, num2, num3, tb_Rnd(kGrayRobe, kPurpleRobe), 0, kNPCRegular, num7, num8, num9, num10, skinTone, false);
                        else
                            np_SpawnNPC(currentNPC, num1, num2, num3, tb_Rnd(kGrayShirt, kPurpleShirt), tb_Rnd(kGrayPants, kPurplePants), kNPCRegular, num7, num8, num9, num10, skinTone, false);
                    }

                    if (strlen(name) >= kNPCNameLength)
                        name[kNPCNameLength - 1] = '\0';

                    strcpy(npc[currentNPC].name, name);

                    npc[currentNPC].spawned = false;

                    loadingNPC = true;

                    while (loadingNPC)
                    {
                        if (!fgets(inStr, cStringLength, dataStream))
                        {
                            fclose(dataStream);
                            np_CheckNPCs();
                            return;
                        }

                        if (strncmp("#endnpc", inStr, 7) == 0)
                            loadingNPC = false;

                        //-----------------------------------------------------------------------------//
                        if (strncmp("#if", inStr, 3) == 0)
                        {
                            strcpy(question, "");
                            strcpy(answer, "");
                            start = 0;

                            for (i = 0; i < strlen(inStr); i++)
                                if (inStr[i] == '"')
                                {
                                    start = i + 1;
                                    break;
                                }

                            if (start > 0)
                            {
                                j = 0;

                                for (i = start; i < strlen(inStr); i++)
                                    if (inStr[i] == '"')
                                        break;
                                    else
                                    {
                                        if (j >= kNPCQuestionLength)
                                            break;

                                        question[j] = inStr[i];

                                        question[j + 1] = '\0';

                                        j++;
                                    }
                            }

                            start = 0;

                            for (i = 0; i < strlen(inStr) - 3; i++)
                                if ((inStr[i] == 's') && (inStr[i + 1] == 'a') && (inStr[i + 2] == 'y') && (inStr[i + 3] == '('))
                                {
                                    start = i + 4;
                                    break;
                                }

                            if ((start > 0) && (start < strlen(inStr)))
                            {
                                k = 0;

                                for (j = start; j < strlen(inStr); j++)
                                {
                                    if (inStr[j] == ')')
                                        break;

                                    if (k >= kStringLength - 1)
                                        break;

                                    answer[k] = inStr[j];

                                    answer[k + 1] = '\0';

                                    k++;
                                }
                            }

                            np_AddQuestion(currentNPC, question, answer);
                        }

                        //-----------------------------------------------------------------------------//
                        if (strncmp("#trade", inStr, 6) == 0)
                        {
                            start = 0;

                            for (i = 0; i < strlen(inStr); i++)
                                if (inStr[i] == '(')
                                {
                                    start = i + 1;
                                    break;
                                }

                            strcpy(numStr1, "");
                            strcpy(numStr2, "");
                            strcpy(numStr3, "");
                            strcpy(numStr4, "");
                            strcpy(numStr5, "");
                            strcpy(numStr6, "");
                            strcpy(numStr7, "");
                            strcpy(numStr8, "");
                            strcpy(numStr9, "");

                            if ((start > 0) && (start < strlen(inStr)))
                            {
                                j = 0;

                                for (i = start; i < strlen(inStr); i++)
                                {
                                    if (inStr[i] == ',')
                                        break;

                                    numStr1[j] = inStr[i];

                                    numStr1[j + 1] = '\0';

                                    j++;

                                    start++;
                                }

                                start++;

                                j = 0;

                                for (i = start; i < strlen(inStr); i++)
                                {
                                    if (inStr[i] == ',')
                                        break;

                                    numStr2[j] = inStr[i];

                                    numStr2[j + 1] = '\0';

                                    j++;

                                    start++;
                                }

                                start++;

                                j = 0;

                                for (i = start; i < strlen(inStr); i++)
                                {
                                    if (inStr[i] == ',')
                                        break;

                                    numStr3[j] = inStr[i];

                                    numStr3[j + 1] = '\0';

                                    j++;

                                    start++;
                                }

                                start++;

                                j = 0;

                                for (i = start; i < strlen(inStr); i++)
                                {
                                    if (inStr[i] == ',')
                                        break;

                                    numStr4[j] = inStr[i];

                                    numStr4[j + 1] = '\0';

                                    j++;

                                    start++;
                                }

                                start++;

                                j = 0;

                                for (i = start; i < strlen(inStr); i++)
                                {
                                    if (inStr[i] == ',')
                                        break;

                                    numStr5[j] = inStr[i];

                                    numStr5[j + 1] = '\0';

                                    j++;

                                    start++;
                                }

                                start++;

                                j = 0;

                                for (i = start; i < strlen(inStr); i++)
                                {
                                    if (inStr[i] == ',')
                                        break;

                                    numStr6[j] = inStr[i];

                                    numStr6[j + 1] = '\0';

                                    j++;

                                    start++;
                                }

                                start++;

                                j = 0;

                                for (i = start; i < strlen(inStr); i++)
                                {
                                    if (inStr[i] == ',')
                                        break;

                                    numStr7[j] = inStr[i];

                                    numStr7[j + 1] = '\0';

                                    j++;

                                    start++;
                                }

                                start++;

                                j = 0;

                                for (i = start; i < strlen(inStr); i++)
                                {
                                    if (inStr[i] == ',')
                                        break;

                                    numStr8[j] = inStr[i];

                                    numStr8[j + 1] = '\0';

                                    j++;

                                    start++;
                                }

                                start++;

                                j = 0;

                                for (i = start; i < strlen(inStr); i++)
                                {
                                    if (inStr[i] == ',')
                                        break;

                                    numStr9[j] = inStr[i];

                                    numStr9[j + 1] = '\0';

                                    j++;

                                    start++;
                                }

                                for (i = start; i < strlen(inStr); i++)
                                    if (inStr[i] == '"')
                                    {
                                        start = i + 1;
                                        break;
                                    }

                                j = 0;

                                strcpy(response, "");

                                for (i = start; i < strlen(inStr); i++)
                                    if (inStr[i] != '"')
                                    {
                                        response[j] = inStr[i];
                                        response[j + 1] = '\0';
                                        j++;

                                        if (j >= (kStringLength - 1))
                                            break;
                                    }
                                    else
                                        break;

                                tb_StringToNum(numStr1, &num1);

                                tb_StringToNum(numStr2, &num2);

                                tb_StringToNum(numStr3, &num3);

                                tb_StringToNum(numStr4, &num4);

                                tb_StringToNum(numStr5, &num5);

                                tb_StringToNum(numStr6, &num6);

                                tb_StringToNum(numStr7, &num7);

                                tb_StringToNum(numStr8, &num8);

                                tb_StringToNum(numStr9, &num9);

                                np_AddTrade(currentNPC, (int)num1, (int)num2, (int)num3, (int)num4, (int)num5, (int)num6, (int)num7, (int)num8, (int)num9, response);
                            }
                        }

                        //-----------------------------------------------------------------------------//
                    }

                    if (currentNPC < (kMaxNPCs - 1))
                        currentNPC++;
                }
            }
        }
    }

    if (dataStream != NULL)
    {
        fclose(dataStream);
    }
    np_CheckNPCs();
}
#endif
#ifdef _SERVER
/********************************************************************************
* Verify a character at a certain position
********************************************************************************/
void Bobley_PostChar(int id, char c, int count)
{
    char temp[2];
    char t[kStringLength];
    char text[kStringLength];

    temp[0] = c;
    temp[1] = '\0';

    tb_IntegerToString(count, t);
    strcpy(text, "Char at ");
    strcat(text, t);
    strcat(text, ": ");
    strcat(text, temp);

    nw_SendSystemTextToClient(id, text);
}

/********************************************************************************
* Get the trade settings from the file
********************************************************************************/
// Default trade
void fi_GetCustomTradeSettings(void)
{
    // Initialise properties
    FILE *dataStream;
    char text[kStringLength];
    char temp[kStringLength];
    char line[256];
    int length = 256;
    int start = 0;
    int i = 0;
    int j = 0;
    SInt32 type;
    int id = 0;
    char typeString[kStringLength];
    char name[32];
    TBoolean loading;
    char filename[kStringLength];

    // Open the file to read
    strcpy(filename, APP_PATH);
    strcat(filename, "Custom Trade Settings");
    dataStream = fopen(filename, "r");

    // Verify data stream
    if (dataStream != NULL)
    {
        // Loop over the lines
        while (!feof(dataStream))
        {
            // Get the line
            if (!fgets(line, length, dataStream))
            {
                fclose(dataStream);
                ct_VerifyTrades();
                return;
            }

            // Check if the line starts with '#trade'
            if (strncmp("#trade", line, 6) == 0)
            {
                // Find the first occurence of '""
                start = fi_GetFirstOccurence(line, '"', 0);
                if (start == -1)
                {
                    fclose(dataStream);
                    ct_VerifyTrades();
                    return;
                }

                // Increment start
                start++;
                if (start >= strlen(line))
                {
                    fclose(dataStream);
                    ct_VerifyTrades();
                    return;
                }

                // Find the name
                start = fi_GetString(name, line, start, '"');
                if (start >= strlen(line))
                {
                    fclose(dataStream);
                    ct_VerifyTrades();
                    return;
                }

                // Find the first occurence of ','
                start = fi_GetFirstOccurence(line, ',', start);
                start++;
                if (start >= strlen(line))
                {
                    fclose(dataStream);
                    ct_VerifyTrades();
                    return;
                }

                // Find the type
                fi_GetString(typeString, line, start, ')');

                // Create the number
                tb_StringToNum(typeString, &type);

                // Save the custom trade
                if (id < kMaxCustomTrades)
                {
                    customTrades[id].type = (int)type;
                    strcpy(customTrades[id].name, name);

                    // Fetch the foreteller data
                    if ((int)type == kCustomTradeForeteller)
                    {
                        if (fi_GetCustomTradeForetellerSettings(dataStream, length, id) == false)
                        {
                            fclose(dataStream);
                            ct_VerifyTrades();
                            return;
                        }
                    }

                    id++;
                }
            }
        }
    }
}

// Foreteller trade
TBoolean fi_GetCustomTradeForetellerSettings(FILE *dataStream, int length, int id)
{
    // Initialise properties
    TBoolean loading = true;
    TBoolean costSet = false;
    int messageCount = 0;
    char messages[33][kStringLength];
    char message[kStringLength];
    char line[256];
    char costStr[kStringLength];
    SInt32 cost;
    int start;

    char text[kStringLength];
    char temp[kStringLength];

    // Loop over the lines while loading is true
    while (loading)
    {
        // Fetch a line
        if (!fgets(line, length, dataStream))
        {
            return false;
        }

        // Check if we have looped over all the lines
        if (strncmp("#endtrade", line, 9) == 0)
        {
            // Stop looping
            loading = false;
        }

        // Get the cost
        if (strncmp("#cost", line, 5) == 0)
        {
            // Get start of cost
            start = fi_GetFirstOccurence(line, '(', 0) + 1;
            if (start >= strlen(line))
            {
                return false;
            }

            // Find the cost
            fi_GetString(costStr, line, start, ')');

            // Convert the cost
            tb_StringToNum(costStr, &cost);

            costSet = true;
        }

        // Get a message
        if (strncmp("#message", line, 8) == 0 && messageCount < 33)
        {
            // Get start of message
            start = fi_GetFirstOccurence(line, '(', 0) + 1;
            if (start >= strlen(line))
            {
                return false;
            }

            // Find the message
            strcpy(messages[messageCount], "");
            fi_GetString(messages[messageCount], line, start, ')');

            // Increment mesageCount
            messageCount++;
        }
    }

    // Verify message count
    if (messageCount != 33)
    {
        return false;
    }

    // Verify cost
    if (costSet == false)
    {
        return false;
    }

    return ct_AddForeTeller(id, (UInt32)cost, messages);
}
#endif
#ifdef _SERVER
// ----------------------------------------------------------------- //
void fi_SpawnChests(void)
// ----------------------------------------------------------------- //

{
    int cStringLength = 256;
    FILE *dataStream;
    char inStr[256] = {0};
    int i;
    int j;
    // int                                      k;
    int start;
    char numStr1[kStringLength] = {0};
    char numStr2[kStringLength] = {0};
    char numStr3[kStringLength] = {0};
    char numStr4[kStringLength] = {0};
    char numStr5[kStringLength] = {0};
    char numStr6[kStringLength] = {0};
    char numStr7[kStringLength] = {0};
    SInt32 num1;
    SInt32 num2;
    SInt32 num3;
    SInt32 num4;
    SInt32 num5;
    SInt32 num6;
    SInt32 num7;
    TBoolean loadingChest;
    TBoolean okToSpawn;
    char filename[kStringLength];

    // fi_StartDebugTimer();
    strcpy(filename, APP_PATH);
    strcat(filename, "Chests Settings");
    dataStream = fopen(filename, "r");

    if (dataStream != NULL)
    {
        while (!feof(dataStream))
        {
            strcpy(numStr1, "");
            strcpy(numStr2, "");
            strcpy(numStr3, "");
            strcpy(numStr4, "");
            
            // fi_CheckDebugTimer("fi_SpawnChests");
            if (!fgets(inStr, cStringLength, dataStream))
            {
                fclose(dataStream);
                return;
            }

            if (strncmp("#chest", inStr, 6) == 0)
            {
                start = 0;

                for (i = 0; i < strlen(inStr); i++)
                    if (inStr[i] == '(')
                    {
                        start = i + 1;
                        break;
                    }

                strcpy(numStr1, "");
                strcpy(numStr2, "");
                strncpy(numStr3, "", 128);
                strcpy(numStr4, "");

                if ((start > 0) && (start < strlen(inStr)))
                {
                    j = 0;

                    for (i = start; i < strlen(inStr); i++)
                    {
                        if (inStr[i] == ',')
                            break;

                        numStr1[j] = inStr[i];

                        numStr1[j + 1] = '\0';

                        j++;

                        start++;
                    }

                    start++;

                    j = 0;

                    for (i = start; i < strlen(inStr); i++)
                    {
                        if (inStr[i] == ',')
                            break;

                        numStr2[j] = inStr[i];

                        numStr2[j + 1] = '\0';

                        j++;

                        start++;
                    }

                    start++;

                    j = 0;

                    for (i = start; i < strlen(inStr); i++)
                    {
                        if (inStr[i] == ',')
                            break;

                        numStr3[j] = inStr[i];

                        numStr3[j + 1] = '\0';

                        j++;

                        start++;
                    }

                    start++;

                    j = 0;

                    for (i = start; i < strlen(inStr); i++)
                    {
                        if (inStr[i] == ')')
                            break;

                        numStr4[j] = inStr[i];

                        numStr4[j + 1] = '\0';

                        j++;

                        start++;
                    }

                    tb_StringToNum(numStr1, &num1);
                    tb_StringToNum(numStr2, &num2);
                    tb_StringToNum(numStr3, &num3);
                    tb_StringToNum(numStr4, &num4);

                    // Dave randomize chest spawn location.....

                    // num1=num1+(tb_Rnd(0,1));
                    // num2=num2+(tb_Rnd(0,1)-tb_Rnd(0,1));

                    if ((num1 < 0) || (num1 >= kMapWidth))
                    {
                        num1 = 964;
                    }
                    if ((num2 < 0) || (num2 >= kMapHeight))
                    {
                        num2 = 654;
                    }

                    // if ((kWater==false) && (canWalkOn[map[r][c]]) && (doorway[map[r][c]]==false) && (canFlyOver[map[r][c]]==false) && (containerMap[r][c]==0))
                    okToSpawn = true;

                    if (containerMap[num1][num2] != 0)
                        okToSpawn = false;

                    if (okToSpawn) {
                        in_DropGold(28, tb_Rnd((int)num3, (int)num4), (int)num1, (int)num2, 0, false, (char*)"");
                    }

                    loadingChest = true;

                    while (loadingChest)
                    {
                        if (!fgets(inStr, cStringLength, dataStream))
                        {
                            fclose(dataStream);
                            return;
                        }

                        if (strncmp("#endchest", inStr, 9) == 0)
                            loadingChest = false;

                        //-----------------------------------------------------------------------------//
                        if (strncmp("#lock", inStr, 5) == 0)
                        {
                            strcpy(numStr3, "");
                            strcpy(numStr4, "");
                            strcpy(numStr5, "");
                            start = 0;

                            for (i = 0; i < strlen(inStr); i++)
                                if (inStr[i] == '(')
                                {
                                    start = i + 1;
                                    break;
                                }

                            if (start > 0)
                            {
                                j = 0;

                                for (i = start; i < strlen(inStr); i++)
                                    if (inStr[i] == ',')
                                        break;
                                    else
                                    {
                                        numStr3[j] = inStr[i];
                                        numStr3[j + 1] = '\0';
                                        j++;
                                        start++;
                                    }

                                start++;

                                j = 0;

                                for (i = start; i < strlen(inStr); i++)
                                    if (inStr[i] == ',')
                                        break;
                                    else
                                    {
                                        numStr4[j] = inStr[i];
                                        numStr4[j + 1] = '\0';
                                        j++;
                                        start++;
                                    }

                                start++;

                                j = 0;

                                for (i = start; i < strlen(inStr); i++)
                                    if (inStr[i] == ')')
                                        break;
                                    else
                                    {
                                        numStr5[j] = inStr[i];
                                        numStr5[j + 1] = '\0';
                                        j++;
                                        start++;
                                    }
                            }

                            if (okToSpawn)
                            {
                                tb_StringToNum(numStr3, &num3);
                                tb_StringToNum(numStr4, &num4);
                                tb_StringToNum(numStr5, &num5);

                                if (tb_Rnd(1, 100) < num5)
                                    in_DropItem(0, 28, kLock, 1, (int)num1, (int)num2, tb_Rnd((int)num3, (int)num4), false, (char*)"");
                            }
                        }

                        //-----------------------------------------------------------------------------//
                        if (strncmp("#trap", inStr, 5) == 0)
                        {
                            strcpy(numStr3, "");
                            strcpy(numStr4, "");
                            strcpy(numStr5, "");
                            start = 0;

                            for (i = 0; i < strlen(inStr); i++)
                                if (inStr[i] == '(')
                                {
                                    start = i + 1;
                                    break;
                                }

                            if (start > 0)
                            {
                                j = 0;

                                for (i = start; i < strlen(inStr); i++)
                                    if (inStr[i] == ',')
                                        break;
                                    else
                                    {
                                        numStr3[j] = inStr[i];
                                        numStr3[j + 1] = '\0';
                                        j++;
                                        start++;
                                    }

                                start++;

                                j = 0;

                                for (i = start; i < strlen(inStr); i++)
                                    if (inStr[i] == ',')
                                        break;
                                    else
                                    {
                                        numStr4[j] = inStr[i];
                                        numStr4[j + 1] = '\0';
                                        j++;
                                        start++;
                                    }

                                start++;

                                j = 0;

                                for (i = start; i < strlen(inStr); i++)
                                    if (inStr[i] == ')')
                                        break;
                                    else
                                    {
                                        numStr5[j] = inStr[i];
                                        numStr5[j + 1] = '\0';
                                        j++;
                                        start++;
                                    }
                            }

                            if (okToSpawn)
                            {
                                tb_StringToNum(numStr3, &num3);
                                tb_StringToNum(numStr4, &num4);
                                tb_StringToNum(numStr5, &num5);

                                if (tb_Rnd(1, 100) < num5)
                                    in_DropItem(0, 28, kTrap, 1, (int)num1, (int)num2, tb_Rnd((int)num3, (int)num4), false, (char*)"");
                            }
                        }

                        //-----------------------------------------------------------------------------//
                        if (strncmp("#item", inStr, 5) == 0)
                        {
                            strcpy(numStr3, "");
                            strcpy(numStr4, "");
                            strcpy(numStr5, "");
                            strcpy(numStr6, "");
                            strcpy(numStr7, "");
                            num3 = 0;
                            num4 = 0;
                            num5 = 0;
                            num6 = 0;
                            num7 = 0;
                            start = 0;

                            for (i = 0; i < strlen(inStr); i++)
                                if (inStr[i] == '(')
                                {
                                    start = i + 1;
                                    break;
                                }

                            if (start > 0)
                            {
                                strcpy(numStr3, "");
                                strncpy(numStr4, "", 128);
                                strcpy(numStr5, "");
                                strcpy(numStr6, "");
                                strcpy(numStr7, "");
                                j = 0;

                                for (i = start; i < strlen(inStr); i++)
                                    if (inStr[i] == ',')
                                        break;
                                    else
                                    {
                                        numStr3[j] = inStr[i];
                                        numStr3[j + 1] = '\0';
                                        j++;
                                        start++;
                                    }

                                start++;

                                j = 0;

                                for (i = start; i < strlen(inStr); i++)
                                    if (inStr[i] == ',')
                                        break;
                                    else
                                    {
                                        numStr4[j] = inStr[i];
                                        numStr4[j + 1] = '\0';
                                        j++;
                                        start++;
                                    }

                                start++;

                                j = 0;

                                for (i = start; i < strlen(inStr); i++)
                                    if (inStr[i] == ',')
                                        break;
                                    else
                                    {
                                        numStr5[j] = inStr[i];
                                        numStr5[j + 1] = '\0';
                                        j++;
                                        start++;
                                    }

                                start++;

                                j = 0;

                                for (i = start; i < strlen(inStr); i++)
                                    if (inStr[i] == ',')
                                        break;
                                    else
                                    {
                                        numStr6[j] = inStr[i];
                                        numStr6[j + 1] = '\0';
                                        j++;
                                        start++;
                                    }

                                start++;

                                j = 0;

                                for (i = start; i < strlen(inStr); i++)
                                    if (inStr[i] == ')')
                                        break;
                                    else
                                    {
                                        numStr7[j] = inStr[i];
                                        numStr7[j + 1] = '\0';
                                        j++;
                                        start++;
                                    }
                            }

                            // Always parse item data regardless of spawn location validity
                            tb_StringToNum(numStr3, &num3);
                            tb_StringToNum(numStr4, &num4);
                            tb_StringToNum(numStr5, &num5);
                            tb_StringToNum(numStr6, &num6);
                            tb_StringToNum(numStr7, &num7);

                            if (okToSpawn)
                            {
                                if (tb_Rnd(1, 100) < num6)
                                {
                                    if (in_CanGroup((int)num3))
                                        in_DropItem(0, 28, (int)num3, tb_Rnd((int)num4, (int)num5), (int)num1, (int)num2, 0, false, (char*)"");
                                    else
                                    {
                                        num5 = tb_Rnd(num4, num5);

                                        for (num4 = 0; num4 < num5; num4++)
                                        {
                                            if (itemDurabilitySettings[num3].maxDurability != -1)
                                            {
                                                if (num7 > 127)
                                                {
                                                    num7 = num7 = itemDurabilitySettings[num3].maxDurability + 1 + itemDurabilitySettings[num3].maxDurabilityGM;
                                                }
                                                else
                                                {
                                                    num7 = itemDurabilitySettings[num3].maxDurability;
                                                }
                                            }
                                            else if (num7 > 127)
                                            {
                                                num7 = 255;
                                            }
                                            else
                                            {
                                                num7 = 127;
                                            }

                                            in_DropItem(0, 28, (int)num3, (int)num7, (int)num1, (int)num2, 0, false, (char*)"");
                                        }
                                    }
                                }
                            }
                        }

                        //-----------------------------------------------------------------------------//
                    }
                }
            }
        }
    }

    if (dataStream != NULL)
    {
        fclose(dataStream);
    }
}
#endif
#ifdef _SERVER
// ----------------------------------------------------------------- //
TBoolean fi_ReadQuestFile(int number, int *gold, int *experience, int *item, int *count, char quest[1024]) //[128])
// ----------------------------------------------------------------- //

{
    FILE *questStream;
    char filename[kStringLength];
    char filenumber[kStringLength];
    char inString[kStringLength];
    UInt32 inValue;
    // int                   i;

    tb_IntegerToString(number, filenumber);
    strcpy(filename, "Oberin Cache/");
    strcat(filename, filenumber);

    questStream = fopen(filename, "r");

    if (questStream != NULL)
    {

        fseek(questStream, 0L, SEEK_SET);

        fscanf(questStream, "%i", &inValue);
        fgets(inString, kStringLength, questStream);
        *gold = (int)inValue;

        fscanf(questStream, "%i", &inValue);
        fgets(inString, kStringLength, questStream);
        *experience = (int)inValue;

        fscanf(questStream, "%i", &inValue);
        fgets(inString, kStringLength, questStream);
        *item = (int)inValue;

        fscanf(questStream, "%i", &inValue);
        fgets(inString, kStringLength, questStream);
        *count = (int)inValue;

        fscanf(questStream, "%s", quest);

        fclose(questStream);

        // for (i=0;i<strlen(quest);i++)
        // if (quest[i]=='*')
        // quest[i]=' ';

        return (true);
    }

    return (false);
}

// ----------------------------------------------------------------- //
void fi_LoadBanFile(void) //[128])
// ----------------------------------------------------------------- //

{
    FILE *macStream;
    int j;
    char filename[kStringLength];

    for (j = 0; j < 1000; j++)
        strcpy(ban[j], "");

    j = 0;
    strcpy(filename, APP_PATH);
    strcat(filename, "ban");
    macStream = fopen(filename, "r");

    if (macStream != NULL)
    {
        fseek(macStream, 0L, SEEK_SET);

        while (true)
        {
            // fscanf( macStream, "%s", ban[j]);
            fgets(ban[j], kStringLength, macStream);
            ban[j][strlen(ban[j]) - 1] = '\0';
            j++;

            if (feof(macStream))
                break;
        }
        fclose(macStream);
    }
}

// ----------------------------------------------------------------- //
void fi_LoadCharacterCreatorStatus(void)
// ----------------------------------------------------------------- //

{
    ccavail_LoadPersistedState();
}

// ----------------------------------------------------------------- //
TBoolean fi_IsCharacterCreatorUp(void)
// ----------------------------------------------------------------- //

{
    return ccavail_IsEnabled() ? true : false;
}

// ----------------------------------------------------------------- //
int fi_TurnCharacterCreatorOn(void)
// ----------------------------------------------------------------- //

{
    return ccavail_SetEnabled(true);
}

// ----------------------------------------------------------------- //
int fi_TurnCharacterCreatorOff(void)
// ----------------------------------------------------------------- //

{
    return ccavail_SetEnabled(false);
}

// ----------------------------------------------------------------- //
void fi_AddToBanFile(int i, int c) //[128])
// ----------------------------------------------------------------- //

{
    FILE *macStream;
    // int                   j;
    char filename[kStringLength];

    if (creature[c].playerIndex == 0)
        return;

    // if (player[i].category!=1)
    // if (pl_GMLevel(i)<kGMLevel) // put in carbon 11/27
    if (pl_AuthorizedTo(player[i].creatureIndex, kCanBan) == false) // put in carbon 11/27
        return;

    if (strcmp(player[creature[c].playerIndex].macID, "") == 0)
    {
        nw_SendTextToClient(i, (char*)"No MAC", 0);
        return;
    }

    strcpy(filename, APP_PATH);
    strcat(filename, "ban");
    macStream = fopen(filename, "a");

    if (macStream != NULL)
    {
        fprintf(macStream, "%s", player[creature[c].playerIndex].macID);
        fprintf(macStream, "%s", "\n");
        fclose(macStream);
    }

    fi_LoadBanFile();
}
// ----------------------------------------------------------------- //
void fi_GetAKA(int i, int c) //[128])
// ----------------------------------------------------------------- //

{
    FILE *macStream;
    char filename[kStringLength];
    int j;
    char theName[kStringLength];
    char macFile[kStringLength];
    char *myIP; //[64];
    int k;

    // if (player[i].god==false)
    // return;

    // if (player[i].category!=1)
    // if (pl_GMLevel(i)<kGMLevel) // put in carbon 11/27

    if (pl_AuthorizedTo(player[i].creatureIndex, kCanAKA) == false)
        return;

    if (creature[c].playerIndex == 0)
        return;

    strcpy(macFile, player[creature[c].playerIndex].macID);

    if (strcmp(macFile, "") == 0)
    {
        nw_SendTextToClient(i, (char*)"No MAC", 0);
        return;
    }

    if (strcmp(macFile, "52 54 00 12 34 56") == 0)
    {
        if (NSpPlayer_GetIPAddress(gNetGame, player[creature[c].playerIndex].id, &myIP) == kNMNoError)
        {
            strcpy(filename, "AKA IP/");
            for (k = 0; k < strlen(myIP); k++)
            {
                if (myIP[k] == ':')
                {
                    myIP[k] = '\0';
                }
            }
            strcat(filename, myIP);
            NSpPlayer_FreeAddress(gNetGame, (void **)&myIP);
        }
    }
    else
    {
        strcpy(filename, "AKA Mac/");

        strcat(filename, macFile);
    }
    // anub gdpr
    macStream = fopen(filename, "r");

    if (macStream != NULL)
    {
        fseek(macStream, 0L, SEEK_SET);

        while (true)
        {
            fscanf(macStream, "%s", theName);

            if (feof(macStream))
                break;

            for (j = 0; j < strlen(theName); j++)
                if (theName[j] == '*')
                    theName[j] = ' ';

            nw_SendTextToClient(i, theName, 0);
        }
        fclose(macStream);
    }
}

//// ----------------------------------------------------------------- //
void fi_WriteToMacFile(char macMessage[kStringLength], int c) //[128])
// ----------------------------------------------------------------- //

{
    FILE *macStream;
    char filename[kStringLength];
    char check[kStringLength];
    int j;
    char theName[kStringLength];
    char *myIP; //[64];
    int k;

    strcpy(theName, player[c].playerName);

    for (j = 0; j < strlen(theName); j++)
        if (theName[j] == ' ')
            theName[j] = '*';
    if (strcmp(macMessage, "52 54 00 12 34 56") == 0)
    {
        if (NSpPlayer_GetIPAddress(gNetGame, player[c].id, &myIP) == kNMNoError)
        {
            strcpy(filename, "AKA IP/");
            for (k = 0; k < strlen(myIP); k++)
            {
                if (myIP[k] == ':')
                {
                    myIP[k] = '\0';
                }
            }
            strcat(filename, myIP);
            NSpPlayer_FreeAddress(gNetGame, (void **)&myIP);
        }
    }
    else
    {

        strcpy(filename, "AKA Mac/");

        strcat(filename, macMessage);
    }
    // anub gdpr
    macStream = fopen(filename, "r");

    if (macStream != NULL)
    {
        fseek(macStream, 0L, SEEK_SET);

        while (true)
        {
            fscanf(macStream, "%s", check);

            if (feof(macStream))
                break;

            if (strcmp(check, theName) == 0)
            {
                fclose(macStream);
                return;
            }
        }

        fclose(macStream);
    }

    //--------------------------------------------------

    macStream = fopen(filename, "a");

    if (macStream != NULL)
    {
        fprintf(macStream, "%s", theName);
        fprintf(macStream, "%s", "\n");
        fclose(macStream);
    }
}
#endif
// ----------------------------------------------------------------- //
void fi_WriteNumberToErrorLog(int number) //[128])
// ----------------------------------------------------------------- //

{
    FILE *errorStream;
    int e;
    char errorMessage[kStringLength];

    tb_NumToString(number, errorMessage);

#ifdef __MWERKS__
    errorStream = fopen(":Oberin Logs:Oberin Error Log", "a");
#else
    errorStream = fopen("Oberin Logs/Oberin Error Log", "a");
#endif

    if (errorStream != NULL)
    {
        e = fprintf(errorStream, "%s", errorMessage);
        e = fprintf(errorStream, "%s", "\n");
        e = fclose(errorStream);
    }
}

// ----------------------------------------------------------------- //
void fi_WriteToTraceLog(const char errorMessage[kStringLength]) //[128])
// ----------------------------------------------------------------- //

{
    FILE *errorStream;
    int e;

    return;

    errorStream = fopen("Oberin Logs/Oberin Trace Log", "a");

    if (errorStream != NULL)
    {
        e = fprintf(errorStream, "%s", errorMessage);
        traceCharacters++;

        if (traceCharacters >= 80)
        {
            e = fprintf(errorStream, "%s", "\n");
            traceCharacters = 0;
        }

        e = fclose(errorStream);
    }
}

// ----------------------------------------------------------------- //
void fi_WriteToErrorLog(const char errorMessage[kStringLength]) //[128])
// ----------------------------------------------------------------- //

{
    FILE *errorStream;
    int e;
    char filename[kStringLength];
    strcpy(filename, APP_PATH);
#ifdef __MWERKS__
    strcat(filename, ":Oberin Logs:Oberin Error Log");
#else
    strcat(filename, "Oberin Logs/Oberin Error Log");
#endif
    errorStream = fopen(filename, "a");

    if (errorStream != NULL)
    {
        e = fprintf(errorStream, "%s", errorMessage);
        e = fprintf(errorStream, "%s", "\n");
        e = fclose(errorStream);
    }
}

// ----------------------------------------------------------------- //
void fi_WriteToCSLog(char csMessage[kStringLength]) //[128])
// ----------------------------------------------------------------- //

{
    FILE *csStream;
    int e;

    csStream = fopen("Oberin Logs/Oberin CS Log", "a");

    if (csStream != NULL)
    {
        e = fprintf(csStream, "%s", csMessage);
        e = fclose(csStream);
    }
}

// ----------------------------------------------------------------- //
void fi_DumpTestData(int length) //[128])
// ----------------------------------------------------------------- //

{
    FILE *errorStream;
    int i;

    errorStream = fopen("Server Flash Bug", "a");

    if (errorStream != NULL)
    {

        fprintf(errorStream, "%s", "---------------------------------");
        fprintf(errorStream, "%s", "\n");

        for (i = 0; i <= length; i++)
        {
            fprintf(errorStream, "%i", testData[i]);
            fprintf(errorStream, "%s", "\n");
        }

        fclose(errorStream);
    }
}

// ----------------------------------------------------------------- //
void fi_DumpInData(void) //[128])
// ----------------------------------------------------------------- //

{
    FILE *errorStream;
    int i;

    return;

    errorStream = fopen("Oberin Logs/Send this to Stefan@oberin.com", "a");

    if (errorStream != NULL)
    {

        fprintf(errorStream, "%s", "---------------------------------");
        fprintf(errorStream, "%s", "\n");

        for (i = 0; i < kDataSize; i++)
        {
            fprintf(errorStream, "%i", inData[i]);
            fprintf(errorStream, "%s", "\n");
        }

        fclose(errorStream);
    }
}

#ifdef _SERVER
// ----------------------------------------------------------------- //
void fi_OpenGMLog(void)
// ----------------------------------------------------------------- //

{
    char filename[kStringLength]; //[50];
    // int                                        j;
    // long                                   t;
    // DateTimeRec                        Date;
    // unsigned long                  Secs;
    // char                                   temp[kStringLength]; //[50];

    // strcpy(filename,"GM Log");

    // gmStream = fopen(filename, "a" );

    // if (gmStream != NULL)
    // fseek( gmStream, 0L, SEEK_SET );
    //
}

// ----------------------------------------------------------------- //
void fi_WriteToGMLog(int i, char playerText[kStringLength])
// ----------------------------------------------------------------- //

{
    FILE *stream;
    char filename[kStringLength]; //[50];
    // int                                      j;
    long t;
    DateTimeRec Date;
    unsigned long Secs;
    char dateAndTime[kStringLength]; //[128];
    char temp[kStringLength];        //[50];
    char *myIP;

    strcpy(filename, APP_PATH);
#ifdef __MWERKS__
    strcat(filename, ":GM Logs:");
#else
    strcat(filename, "GM Logs/");
#endif
    strcat(filename, player[i].playerName);
    strcat(filename, " - GMLog");
    stream = fopen(filename, "a");
    if (stream != NULL)
    {

        fseek(stream, 0L, SEEK_SET);
        fprintf(stream, "%s", playerText);
        fprintf(stream, "%s", "\n");
        fclose(stream);
    }
}

// ----------------------------------------------------------------- //
void fi_CloseGMLog(void)
// ----------------------------------------------------------------- //

{
    if (gmStream != NULL)
        fclose(gmStream);
}

// ----------------------------------------------------------------- //
void fi_OpenConversationLog(void)
// ----------------------------------------------------------------- //

{
    char filename[kStringLength]; //[50];
    // int                                      j;
    long t;
    DateTimeRec Date;
    unsigned long Secs;
    char temp[kStringLength]; //[50];

    previousBugReport = -1;

    strcpy(filename, "Conversation Logs/");
    strcat(filename, "Transcript from ");

    t = ReadDateTime(&Secs);
    SecondsToDate((unsigned int)Secs, &Date);

    tb_IntegerToString(Date.month, temp);
    strcat(filename, temp);

    strcat(filename, "/");

    tb_IntegerToString(Date.day, temp);
    strcat(filename, temp);
    currentDay = Date.day;

    strcat(filename, "/");

    tb_IntegerToString(Date.year, temp);
    strcat(filename, temp);

    conversationStream = fopen(filename, "a");

    if (conversationStream != NULL)
        fseek(conversationStream, 0L, SEEK_SET);
}

// ----------------------------------------------------------------- //
void fi_WriteToConversationLog(int i, char playerText[kStringLength]) //[kCommandStringMaxLength])
// ----------------------------------------------------------------- //

{
    // int                                      j;
    long t;
    DateTimeRec Date;
    unsigned long Secs;
    // char                                 temp[kStringLength]; //[50];

    t = ReadDateTime(&Secs);
    SecondsToDate((unsigned int)Secs, &Date);

    if (Date.day != currentDay)
    {
        fi_CloseConversationLog();
        fi_OpenConversationLog();
    }

    if (conversationStream != NULL)
    {

        fprintf(conversationStream, "%s", "(");
        fprintf(conversationStream, "%s", player[i].userName);
        fprintf(conversationStream, "%s", "/");
        fprintf(conversationStream, "%s", player[i].playerName);
        fprintf(conversationStream, "%s", "):  ");
        fprintf(conversationStream, "%s", playerText);
        fprintf(conversationStream, "%s", "\n");
    }
}

// ----------------------------------------------------------------- //
void fi_CloseConversationLog(void)
// ----------------------------------------------------------------- //

{
    if (conversationStream != NULL)
        fclose(conversationStream);
}

static void fi_ReportPlayerSaveFailure(int i, const char* failureReason)
{
    char sourceIp[kStringLength];
    notifysvc_AuditSourceMetadata sourceMetadata = {};
    char logText[1024];
    const char* accountName = "";
    const char* playerName = "";
    const char* reasonText = failureReason != NULL ? failureReason : "No failure reason was provided.";

    if (i > 0 && i < kMaxPlayers)
    {
        accountName = player[i].userName;
        playerName = player[i].playerName;
        fi_GetPlayerIPAddressText(player[i].id, sourceIp);
        fi_GetPlayerAuditSourceMetadata(player[i].id, &sourceMetadata);
    }
    else
    {
        sourceIp[0] = '\0';
    }

    snprintf(logText,
             sizeof(logText),
             "PLAYER SAVE FAILED account=%s player=%s reason=%s",
             accountName,
             playerName,
             reasonText);
    fi_WriteToErrorLog(logText);

    if (i > 0 && i < kMaxPlayers)
    {
        notifysvc_EmitPlayerSaveFailureDetailed(playerName, sourceIp, &sourceMetadata, logText);
    }
}

// ----------------------------------------------------------------- //
void fi_SavePlayerData(int i)
// ----------------------------------------------------------------- //

{
    FILE *stream;
    char filename[kStringLength]; //[50];

    strcpy(filename, APP_PATH);
#ifdef __MWERKS__
    strcat(filename, ":Accounts:");
#else
    strcat(filename, "Accounts/");
#endif
    strcat(filename, player[i].userName);

    fi_SnapshotActivePetPersistenceState(i);

    stream = fopen(filename, "r"); // Used to prevent a player from deleting his char (via the CC)

    if (stream == NULL) // But still having it online and thus saved again.
    {
        TBoolean handled = false;
        char saveError[kStringLength];
        if (!apb_TrySaveJsonAccount(&player[i], &creature[player[i].creatureIndex], &handled, saveError))
        {
            if (handled)
            {
                if (saveError[0] == '\0')
                {
                    snprintf(saveError,
                             sizeof(saveError),
                             "Account save failed for user '%s': neither a legacy nor JSON account file was available to save.",
                             player[i].userName);
                }
                fi_ReportPlayerSaveFailure(i, saveError);
            }
        }
        return;
    }

    {
        TBoolean handled = false;
        char saveError[kStringLength];
        fclose(stream);
        if (!apb_TrySaveJsonAccount(&player[i], &creature[player[i].creatureIndex], &handled, saveError))
        {
            if (handled)
            {
                if (saveError[0] == '\0')
                {
                    snprintf(saveError,
                             sizeof(saveError),
                             "Account save failed for user '%s': JSON save path aborted without an error message.",
                             player[i].userName);
                }
                fi_ReportPlayerSaveFailure(i, saveError);
                return;
            }
        }
        else if (handled)
        {
            return;
        }
    }
    {
        char saveError[kStringLength];
        snprintf(saveError,
                 sizeof(saveError),
                 "Account save failed for user '%s': JSON save path did not handle the existing account file.",
                 player[i].userName);
        fi_ReportPlayerSaveFailure(i, saveError);
    }
}

// ----------------------------------------------------------------- //
void fi_SaveAllActivePlayerData(void)
// ----------------------------------------------------------------- //
{
    int i;

    for (i = 1; i < kMaxPlayers; i++)
    {
        if (!player[i].active)
        {
            continue;
        }

        if (player[i].userName[0] == '\0')
        {
            continue;
        }

        fi_SavePlayerData(i);
    }
}

// ----------------------------------------------------------------- //
void fi_SaveServerRuntimeCheckpoint(void)
// ----------------------------------------------------------------- //
{
    fi_SaveAllActivePlayerData();
    fi_SaveAllGuildHalls();
    fi_SaveAllContainers();
}

// ----------------------------------------------------------------- //
void fi_UpdatePlayerLog(int i, int logStatus)
// ----------------------------------------------------------------- //

{
    FILE *stream;
    char filename[kStringLength]; //[50];
    // int                                      j;
    long t;
    DateTimeRec Date;
    unsigned long Secs;
    char dateAndTime[kStringLength]; //[128];
    char temp[kStringLength];        //[50];
    char *myIP;

    if (logStatus == 0)
        strcpy(dateAndTime, "Log On:   ");
    else
        strcpy(dateAndTime, "Log Off:  ");

    t = ReadDateTime(&Secs);

    SecondsToDate((unsigned int)Secs, &Date);

    tb_IntegerToString(Date.month, temp);

    strcat(dateAndTime, temp);

    strcat(dateAndTime, "/");

    tb_IntegerToString(Date.day, temp);

    strcat(dateAndTime, temp);

    strcat(dateAndTime, "/");

    tb_IntegerToString(Date.year, temp);

    strcat(dateAndTime, temp);

    strcat(dateAndTime, " at ");

    tb_IntegerToString(Date.hour, temp);

    if (Date.hour < 10)
        strcat(dateAndTime, "0");

    strcat(dateAndTime, temp);

    strcat(dateAndTime, ":");

    tb_IntegerToString(Date.minute, temp);

    if (Date.minute < 10)
        strcat(dateAndTime, "0");

    strcat(dateAndTime, temp);

    strcat(dateAndTime, ":");

    tb_IntegerToString(Date.second, temp);

    if (Date.second < 10)
        strcat(dateAndTime, "0");

    strcat(dateAndTime, temp);

    strcat(dateAndTime, " - ");

    if (NSpPlayer_GetIPAddress(gNetGame, player[i].id, &myIP) == kNMNoError)
    {
        strcat(dateAndTime, myIP);
        NSpPlayer_FreeAddress(gNetGame, (void **)&myIP);
    }

#ifdef __MWERKS__
    strcpy(filename, ":Activity Logs:");
#else
    strcpy(filename, "Activity Logs/");
#endif

    strcat(filename, player[i].userName);
    strcat(filename, " Activity Log");

    // remove(filename);
    // anub gdpr
    stream = fopen(filename, "a");

    if (stream != NULL)
    {

        fseek(stream, 0L, SEEK_SET);

        fprintf(stream, "%s", dateAndTime);
        fprintf(stream, "%s", "\n");

        fclose(stream);
    }
}

// ----------------------------------------------------------------- //
void fi_UpdateActivityLog(int i)
// ----------------------------------------------------------------- //

{
    FILE *stream;
    // char                                 filename[kStringLength];
    // int                                      j;
    long t;
    DateTimeRec Date;
    unsigned long Secs;
    char dateAndTime[kStringLength];
    char temp[kStringLength];
    char *myIP;

    const char *ipText = "";

    t = ReadDateTime(&Secs);
    SecondsToDate((unsigned int)Secs, &Date);

    if (NSpPlayer_GetIPAddress(gNetGame, player[i].id, &myIP) == kNMNoError)
    {
        ipText = myIP;
    }

    std::snprintf(dateAndTime,
                  sizeof(dateAndTime),
                  "Log On:   %d/%d/%d at %02d:%02d:%02d - %s - %s",
                  Date.month,
                  Date.day,
                  Date.year,
                  Date.hour,
                  Date.minute,
                  Date.second,
                  player[i].userName,
                  ipText);

    if (ipText[0] != '\0')
    {
        NSpPlayer_FreeAddress(gNetGame, (void **)&myIP);
    }

    // remove(filename);
    // anub gdpr
    stream = fopen("Connection Log", "a");

    if (stream != NULL)
    {

        fseek(stream, 0L, SEEK_SET);

        fprintf(stream, "%s", dateAndTime);
        fprintf(stream, "%s", "\n");

        fclose(stream);
    }
}

// ----------------------------------------------------------------- //
void fi_UpdateIPLog(NSpPlayerID playerID)
// ----------------------------------------------------------------- //

{
    FILE *stream;
    // char                                 filename[kStringLength];
    // int                                      j;
    long t;
    DateTimeRec Date;
    unsigned long Secs;
    char dateAndTime[kStringLength];
    char temp[kStringLength];
    char *myIP;

    const char *ipText = "";

    t = ReadDateTime(&Secs);
    SecondsToDate((unsigned int)Secs, &Date);

    if (NSpPlayer_GetIPAddress(gNetGame, playerID, &myIP) == kNMNoError)
    {
        ipText = myIP;
    }

    std::snprintf(dateAndTime,
                  sizeof(dateAndTime),
                  "Log On:   %d/%d/%d at %02d:%02d:%02d - %s",
                  Date.month,
                  Date.day,
                  Date.year,
                  Date.hour,
                  Date.minute,
                  Date.second,
                  ipText);

    if (ipText[0] != '\0')
    {
        NSpPlayer_FreeAddress(gNetGame, (void **)&myIP);
    }

    // remove(filename);
    // anub gdpr
    stream = fopen("IP Log", "a");

    if (stream != NULL)
    {

        fseek(stream, 0L, SEEK_SET);

        fprintf(stream, "%s", dateAndTime);
        fprintf(stream, "%s", "\n");

        fclose(stream);
    }
}

// ----------------------------------------------------------------- //
void fi_GetPlayerIPAddressText(NSpPlayerID playerID, char destination[kStringLength])
// ----------------------------------------------------------------- //

{
    char *myIP = NULL;

    if (destination == NULL)
    {
        return;
    }

    destination[0] = '\0';

    if (NSpPlayer_GetIPAddress(gNetGame, playerID, &myIP) == kNMNoError)
    {
        strncpy(destination, myIP, kStringLength - 1);
        destination[kStringLength - 1] = '\0';
        NSpPlayer_FreeAddress(gNetGame, (void **)&myIP);
    }
}

// ----------------------------------------------------------------- //
void fi_GetPlayerAuditSourceDetailsText(NSpPlayerID playerID, char* destination, int destinationLength)
// ----------------------------------------------------------------- //

{
    char* sourceDetails = NULL;

    if (destination == NULL || destinationLength <= 0)
    {
        return;
    }

    destination[0] = '\0';

    if (NSpPlayer_GetAuditSourceDetails(gNetGame, playerID, &sourceDetails) == kNMNoError
        && sourceDetails != NULL)
    {
        strncpy(destination, sourceDetails, destinationLength - 1);
        destination[destinationLength - 1] = '\0';
        NSpPlayer_FreeAddress(gNetGame, (void **)&sourceDetails);
    }
}

static void fi_CopyAuditSourceMetadataField(const char* sourceDetails,
                                            const char* key,
                                            char* destination,
                                            size_t destinationLength)
{
    const char* valueStart;
    const char* cursor;

    if (destination == NULL || destinationLength == 0)
    {
        return;
    }

    destination[0] = '\0';
    if (sourceDetails == NULL || key == NULL || key[0] == '\0')
    {
        return;
    }

    {
        char token[64];
        snprintf(token, sizeof(token), "%s=\"", key);
        valueStart = strstr(sourceDetails, token);
        if (valueStart == NULL)
        {
            return;
        }
        valueStart += strlen(token);
    }

    cursor = valueStart;
    size_t written = 0;
    while (*cursor != '\0' && written + 1 < destinationLength)
    {
        if (*cursor == '"')
        {
            break;
        }
        if (*cursor == '\\' && cursor[1] != '\0')
        {
            ++cursor;
        }
        destination[written++] = *cursor++;
    }
    destination[written] = '\0';
}

// ----------------------------------------------------------------- //
void fi_GetPlayerAuditSourceMetadata(NSpPlayerID playerID, notifysvc_AuditSourceMetadata* destination)
// ----------------------------------------------------------------- //

{
    char sourceDetails[512];

    if (destination == NULL)
    {
        return;
    }

    memset(destination, 0, sizeof(*destination));
    fi_GetPlayerAuditSourceDetailsText(playerID, sourceDetails, sizeof(sourceDetails));
    fi_CopyAuditSourceMetadataField(sourceDetails, "sourceKind", destination->kind, sizeof(destination->kind));
    fi_CopyAuditSourceMetadataField(sourceDetails, "peerIp", destination->peerIp, sizeof(destination->peerIp));
    fi_CopyAuditSourceMetadataField(sourceDetails, "origin", destination->origin, sizeof(destination->origin));
    fi_CopyAuditSourceMetadataField(sourceDetails, "userAgent", destination->userAgent, sizeof(destination->userAgent));
    fi_CopyAuditSourceMetadataField(sourceDetails, "cfRequestId", destination->cloudFrontRequestId, sizeof(destination->cloudFrontRequestId));
    fi_CopyAuditSourceMetadataField(sourceDetails, "serverId", destination->serverId, sizeof(destination->serverId));
    fi_CopyAuditSourceMetadataField(sourceDetails, "viewerIpHeader", destination->viewerIpHeader, sizeof(destination->viewerIpHeader));
    fi_CopyAuditSourceMetadataField(sourceDetails, "xForwardedFor", destination->forwardedFor, sizeof(destination->forwardedFor));
    fi_CopyAuditSourceMetadataField(sourceDetails, "path", destination->path, sizeof(destination->path));
}

// ----------------------------------------------------------------- //
void fi_Logout(int i)
// ----------------------------------------------------------------- //

{
    char sourceIp[kStringLength];
    notifysvc_AuditSourceMetadata sourceMetadata = {};
    int remainingOnlinePlayers;

    // #ifdef _SERVERONLY
    // return;
    // #endif

    pl_StablePets(i);

    fi_GetPlayerIPAddressText(player[i].id, sourceIp);
    fi_GetPlayerAuditSourceMetadata(player[i].id, &sourceMetadata);
    remainingOnlinePlayers = pl_GetOnlinePlayerCount();
    if (player[i].online)
    {
        remainingOnlinePlayers--;
    }
    if (remainingOnlinePlayers < 0)
    {
        remainingOnlinePlayers = 0;
    }
    notifysvc_EmitPlayerLogoutDetailed(player[i].playerName, sourceIp, &sourceMetadata, remainingOnlinePlayers);

    fi_SavePlayerData(i);

    fi_UpdatePlayerLog(i, 1);

    numberOfPlayersOnline--;
    numberOfLogoffs++;
}

// ----------------------------------------------------------------- //
TBoolean fi_Logon(char userName[kStringLength], char password[kStringLength], playerType *player, creatureType *creature, TBoolean passwordRequired)
// ----------------------------------------------------------------- //

{
    FILE *stream;
    char filename[kStringLength];  //[50];
    char fpassword[kStringLength]; //[15];
    int j;
    UInt32 inValue;
    char inString[kStringLength];
    char itName[kStringLength];
    char debugStr[kStringLength];
    float version;
    MD5_CTX mdContext;
    int strLen, kh;
    // Temporarily removing hashing until we can improve/use it with the new Character Creator
    // char *tmphash, *hashing, *finishedHash;
    int size;
    PlayerHotkeyItem hotkey;
    char parityError[kStringLength];

    char text[kStringLength];
    char temp[kStringLength];

    int maxPets = kMaxPets;

    //-- clear creature record --------------------------
    creature->id = 0;
    creature->row = 0;
    creature->col = 0;
    creature->nextMoveTime = 0;
    creature->dieTime = 0;
    creature->moveDirection = 0;
    creature->hiding = false;
    creature->alignment = kGood;
    creature->strength = 0;
    creature->intelligence = 0;
    creature->dexterity = 0;
    creature->strengthOffset = 0;
    creature->intelligenceOffset = 0;
    creature->regeneratingTime = 0;
    creature->regeneratingPower = 0;
    creature->dexterityOffset = 0;
    creature->strengthTime = 0;
    creature->intelligenceTime = 0;
    creature->dexterityTime = 0;
    creature->hitPoints = 0;
    creature->magicPoints = 0;
    creature->armorRating = 0;
    creature->stamina = 0;
    creature->specialAttackType = -1;
    creature->specialAttackArg1 = -1;
    creature->specialAttackArg2 = -1;
    creature->playerIndex = 0;
    creature->npcIndex = 0;
    creature->facing = 0;
    creature->strikePose = 0;
    creature->nextStrikeTime = 0;
    creature->attackTarget = 0;
    creature->nextAttackTime = 0;
    creature->missedLastHit = true;
    creature->activeFX = false;
    creature->finalStrikeSound = 0;
    creature->soundFX = 0;
    creature->soundFXTime = 0;
    creature->soundID = 0;
    creature->trackRow = 0;
    creature->trackCol = 0;
    creature->tracking = false;
    creature->master = 0;
    creature->command = 0;
    creature->poison = 0;
    creature->fester = 0;
    creature->nextStatTime = 0;
    creature->paralyzed = 0;
    creature->entangled = 0;
    creature->silenced = 0;
    creature->reflectDamage = 0;
    creature->disorientation = 0;
    creature->lifespan = 0;
    creature->magicReflection = false;
    creature->beingAttacked = 0;
    creature->hunger = 0;
    creature->range = 0;
    creature->startRow = 0;
    creature->startCol = 0;
    creature->respawn = false;
    creature->respawnTime = 0;
    creature->taunted = 0;
    creature->level = 1;
    creature->cornered = false;
    creature->wounded = false;
    creature->home = 0;
    creature->skipSpell = 0;
    creature->nextTrackRow = 0;
    creature->nextTrackCol = 0;
    creature->possibleTarget = 0;
    creature->mute = false;
    creature->petExp = 0;
    creature->noDrop = false;
    creature->godMode = false;
    creature->noDeath = false;
    creature->autoLock = false;
    creature->opportunityTime = 0;
    creature->damageReduc = 1.0f;
    creature->skinTone = kSkinToneWhite;

    for (j = 0; j < kMaxCreatureEffects; j++)
    {
        creature->fx[j] = 0;
        creature->fxTarget[j] = 0;
        creature->fxTargetRow[j] = 0;
        creature->fxTargetCol[j] = 0;
    }

    for (j = 0; j < kMaxInventorySize; j++)
    {
        creature->inventory[j].itemID = 0;
        creature->inventory[j].itemCount = 0;
    }

    creature->pathPtr = 0;
    for (j = 0; j < kMaxPath; j++)
    {
        creature->pathRow[j] = 0;
        creature->pathRow[j] = 0;
    }

    //-- clear player record -----------------------------
    player->active = false;
    player->online = false;
    player->skipNextRefresh = false;
    player->sendStatsRefresh = false;
    player->sendPetsRefresh = false;
    player->creatureIndex = 0;
    player->id = 0;
    player->lastRefresh = 0;
    player->thiefUntil = 0;
    player->lastTalkRefresh = 0;
    player->playerRefreshTime = 0;
    player->previousStenchMessage = 0;
    player->gathering = 0;
    player->gatherType = 0;
    player->gatherRow = 0;
    player->gatherCol = 0;
    player->strengthCounter = 0;
    player->intelligenceCounter = 0;
    player->dexterityCounter = 0;
    player->meditating = false;
    player->healing = false;
    player->previousMessageID = 9999999;
    // strcpy(player->talk, "");
    strcpy(player->playerName, "");
    strcpy(player->playerNameTemp, "None");
    strcpy(player->guildName, "None");
    strcpy(player->titleCustom, "None");
    player->accountNumber = 0;
    // player->talkTime                                                     =   0;
    // player->talkID                                                         = 0;
    player->category = 0;
    player->god = false;
    player->revealHidden = 0;
    player->title = 0;
    player->gender = 0;
    player->router = true;
    player->totalRefresh = 0;
    player->stealthCool = 0;
    player->stealth = false;
    player->meet = 0;
    player->turnUntil = 0;
    player->characterClass = 0;
    player->sharing = false;
    player->retaliate = true;
    player->demo = true;
    player->helper = false;
    player->noGain = false;
    player->slow = false;
    player->morph = 0;
    player->newPlayer = true;
    player->paralyzeField = 0;
    player->poisonField = 0;
    player->creatureField = 0;
    player->creatureFieldSuccessChance = 0;
    player->fieldFrom = 0;
    player->speed = 0;
    player->previousRow = 0;
    player->previousCol = 0;
    player->magicAttacker = 0;
    player->resistanceGained = 0;
    player->normalAttacker = 0;
    player->fightingSkillGained = 0;
    player->lastSkillGain = 0;
    player->hairColor = 0;
    player->hairStyle = 0;
    player->stealthMoves = 0;
    player->lastBackstabTarget = 0;
    player->possibleBackstab = false;
    player->noTrack = false;
    player->npcDressup = 0;
    player->speed = 0;
    player->morphTime = 0;
    player->orbOfSeeingEnabled = true;

    for (j = 0; j < kHeardSize; j++)
        player->heard[j] = 0;

    for (j = 0; j < kMaxPlayers; j++)
        player->sentName[j] = false;

    for (j = 0; j < 16; j++)
    {
        strcpy(player->friendName[j], "");
        player->friendID[j] = 0;
    }

    for (j = 0; j < kMaxMacroTrace; j++)
    {
        player->anatomyTarget[j] = 0;
        player->tamingTarget[j] = 0;
        player->detectingHiddenTarget[j] = 0;
        player->thieveryTarget[j] = 0;
    }

    player->lastHideRow = 0;
    player->lastHideCol = 0;
    player->lastTrackingRow = 0;
    player->lastTrackingCol = 0;

    for (j = 0; j < kMaxPets; j++)
    {
        player->pet[j] = 0;
        player->petInStable[j] = false;
        player->petType[j] = 0;
        player->petExperience[j] = 0;
        player->petHealth[j] = 0;
        strcpy(player->petName[j], "");
        player->petLoyalty[j] = 0;
    }

    for (j = 0; j < 13; j++)
        player->arm[j] = 0;

    for (j = 0; j < kMaxSkills; j++)
    {
        player->skill[j].level = 0;
        // player->skill[j].direction                           =   0;
        // player->skill[j].counter                             =   0;
    }

    for (j = 0; j < kMaxInventorySize; j++)
    {
        player->bank[j].itemID = 0;
        player->bank[j].itemCount = 0;
    }

    for (j = 0; j < kMaxTrail; j++)
    {
        player->rowTrail[j] = 0;
        player->colTrail[j] = 0;
    }

    // Initialise player hotkeys
    plh_Initialize(&player->hotkeys);

    //----------------------------------------------------

    {
        TBoolean handled = false;
        char jsonLogonError[kStringLength];
        if (!apb_TryLogonJsonAccount(userName, password, player, creature, passwordRequired, &handled, jsonLogonError))
        {
            if (handled)
            {
                if (jsonLogonError[0] != '\0')
                {
                    fi_WriteToErrorLog(jsonLogonError);
                }
                return false;
            }
        }
        else if (handled)
        {
            return true;
        }
    }

    strcpy(filename, APP_PATH);
#ifdef __MWERKS__
    strcat(filename, ":Accounts:");
#else
    strcat(filename, "Accounts/");
#endif
    strcat(filename, userName);

    stream = fopen(filename, "r");

    if (stream != NULL)
    {
        fseek(stream, 0L, SEEK_SET);

        fgets(fpassword, kStringLength, stream);

        if (strlen(fpassword) > 5)
        {
            version = 0;
        }
        else
        {
            fpassword[strlen(fpassword) - 1] = '\0';
            tb_StringToFloat(fpassword, &version);
        }

        // Account-file compatibility has been reset. The live loader now only
        // accepts the current schema and always reads the full modern payload.
        if (version != (float) kOberinAccountFileFormatVersion)
        {
            fclose(stream);
            return false;
        }

        fgets(fpassword, kStringLength, stream);

        fpassword[strlen(fpassword) - 1] = '\0';

        /* Temporarily removing hashing until we can improve/use it with the new Character Creator
        if (version < 44f)
        {
            fi_WriteToErrorLog("Hashing");
            hashing = HASH_MD5(fpassword);
            strcpy(fpassword, hashing);
            // fi_WriteToErrorLog(hashing);
        }
        */

        if ((strcmp(password, fpassword) != 0) && (passwordRequired))
        {
            fclose(stream);
            return (false);
        }

        // fscanf( stream, "%s", inString);
        fgets(inString, kStringLength, stream);

        inString[strlen(inString) - 1] = '\0';

        if (strlen(inString) > 14)
        {
            fi_WriteToErrorLog("--------------------------");
            fi_WriteToErrorLog(filename);
            fi_WriteToErrorLog("Name too long");
            fi_WriteToErrorLog("--------------------------");
        }

        for (j = 0; j < 15; j++)
        {
            player->playerName[j] = inString[j];
        }

        player->playerName[14] = '\0';

        fgets(inString, kStringLength, stream);
        inString[strlen(inString) - 1] = '\0';

        if (strlen(inString) > 14)
        {
            fi_WriteToErrorLog("--------------------------");
            fi_WriteToErrorLog(filename);
            fi_WriteToErrorLog("Temp Name too long");
            fi_WriteToErrorLog("--------------------------");
        }

        for (j = 0; j < 15; j++)
        {
            player->playerNameTemp[j] = inString[j];
        }

        player->playerNameTemp[14] = '\0';

        // fscanf( stream, "%s", inString);
        fgets(inString, kStringLength, stream);

        inString[strlen(inString) - 1] = '\0';

        if (strlen(inString) > 20)
        {
            fi_WriteToErrorLog("--------------------------");
            fi_WriteToErrorLog(filename);
            fi_WriteToErrorLog("Guild name too long");
            fi_WriteToErrorLog("--------------------------");
        }

        for (j = 0; j < 20; j++)
            player->guildName[j] = inString[j];

        player->guildName[20] = '\0';

        fgets(inString, kStringLength, stream);
        inString[strlen(inString) - 1] = '\0';

        if (strlen(inString) > 20)
        {
            fi_WriteToErrorLog("--------------------------");
            fi_WriteToErrorLog(filename);
            fi_WriteToErrorLog("Custom title too long");
            fi_WriteToErrorLog("--------------------------");
        }

        for (j = 0; j < 21; j++)
            player->titleCustom[j] = inString[j];

        player->titleCustom[20] = '\0';

        fscanf(stream, "%i", &inValue);
        player->characterClass = (UInt8)inValue;

        fgets(inString, kStringLength, stream);

        fscanf(stream, "%i", &inValue);
        player->sharing = (TBoolean)inValue;
        fgets(inString, kStringLength, stream);

        fscanf(stream, "%i", &inValue);
        player->retaliate = (TBoolean)inValue;
        fgets(inString, kStringLength, stream);

        fscanf(stream, "%i", &inValue);
        player->demo = (TBoolean)inValue;
        fgets(inString, kStringLength, stream);

        fscanf(stream, "%i", &inValue);
        player->newPlayer = (TBoolean)inValue;
        fgets(inString, kStringLength, stream);

        fscanf(stream, "%i", &inValue);
        player->accountNumber = (int)inValue;
        fgets(inString, kStringLength, stream);

        fscanf(stream, "%i", &inValue);
        creature->row = (UInt16)inValue;
        fgets(inString, kStringLength, stream);

        fscanf(stream, "%i", &inValue);
        creature->col = (UInt16)inValue;

        fgets(inString, kStringLength, stream);

        fscanf(stream, "%i", &inValue);
        fgets(inString, kStringLength, stream);
        creature->skinTone = (int)inValue;

        fscanf(stream, "%i", &inValue);
        fgets(inString, kStringLength, stream);

        if ((int)inValue == 0)
        {
            player->orbOfSeeingEnabled = false;
        }
        else
        {
            player->orbOfSeeingEnabled = true;
        }

        fscanf(stream, "%i", &inValue);
        player->thiefUntil = TickCount() + (inValue * 3600);

        fgets(inString, kStringLength, stream);

        fscanf(stream, "%i", &inValue);
        player->title = (int)inValue;
        fgets(inString, kStringLength, stream);

        fscanf(stream, "%i", &inValue);
        player->gender = (UInt8)inValue;
        fgets(inString, kStringLength, stream);

        fscanf(stream, "%i", &inValue);
        player->category = (UInt8)inValue;

        fgets(inString, kStringLength, stream);

        fscanf(stream, "%i", &inValue);
        player->dead = (UInt8)inValue;

        fgets(inString, kStringLength, stream);

        fscanf(stream, "%i", &inValue);
        player->curse = (UInt16)inValue;

        fgets(inString, kStringLength, stream);

        // fscanf( stream, "%s", inString);

        fgets(inString, kStringLength, stream);

        creature->mute = (TBoolean)atoi(inString);

        fgets(inString, kStringLength, stream);

        creature->poison = (UInt8)atoi(inString);

        fgets(inString, kStringLength, stream);

        player->hairColor = (UInt8)atoi(inString);

        fgets(inString, kStringLength, stream);

        player->hairStyle = (UInt8)atoi(inString);

        fgets(inString, kStringLength, stream);

        for (j = 0; j < 13; j++)
        {
            fscanf(stream, "%i", &inValue);

            player->arm[j] = (UInt16)inValue;

            fgets(inString, kStringLength, stream);
        }

        fscanf(stream, "%i", &inValue);
        creature->hunger = (UInt16)inValue;

        fgets(inString, kStringLength, stream);

        // fscanf( stream, "%s", inString);
        fgets(inString, kStringLength, stream);

        fscanf(stream, "%i", &inValue);
        creature->strength = (UInt8)inValue;
        fgets(inString, kStringLength, stream);
        fscanf(stream, "%i", &inValue);
        creature->intelligence = (UInt8)inValue;
        fgets(inString, kStringLength, stream);
        fscanf(stream, "%i", &inValue);
        creature->dexterity = (UInt8)inValue;
        fgets(inString, kStringLength, stream);
        fscanf(stream, "%i", &inValue);
        creature->hitPoints = (float)inValue;
        fgets(inString, kStringLength, stream);
        fscanf(stream, "%i", &inValue);
        creature->magicPoints = (UInt8)inValue;
        fgets(inString, kStringLength, stream);

        fscanf(stream, "%i", &inValue);
        creature->stamina = (UInt8)inValue;
        fgets(inString, kStringLength, stream);

        // fscanf( stream, "%s", inString);
        fgets(inString, kStringLength, stream);

        for (j = 0; j < kMaxSkills; j++)
        {
            fscanf(stream, "%i", &inValue);
            player->skill[j].level = (UInt32)inValue;

            fgets(inString, kStringLength, stream);
        }

        fgets(inString, kStringLength, stream);

        for (j = 0; j < kMaxInventorySize; j++)
        {
            fscanf(stream, "%hu", &(creature->inventory[j].itemID));
            fgets(inString, kStringLength, stream);
            fscanf(stream, "%hu", &(creature->inventory[j].itemCount));

            fgets(inString, kStringLength, stream);

            if (j > 0)
                if (creature->inventory[j].itemID == 0)
                    creature->inventory[j].itemCount = 0;

            if (j > 0 && player->category == 0 && it_IsSpecialItem(creature->inventory[j].itemID, creature->inventory[j].itemCount))
            {
                in_GetItemName(creature->inventory[j].itemID, itName, creature->inventory[j].itemCount);
                snprintf(debugStr, sizeof(debugStr), "Item Warning: %s has %d %s in their inventory.", userName, creature->inventory[j].itemCount, itName);
                fi_WriteToErrorLog(debugStr);
            }
        }

        // fscanf( stream, "%s", inString);
        fgets(inString, kStringLength, stream);

        for (j = 0; j < kMaxInventorySize; j++)
        {
            fscanf(stream, "%hu", &(player->bank[j].itemID));
            fgets(inString, kStringLength, stream);
            fscanf(stream, "%hu", &(player->bank[j].itemCount));
            fgets(inString, kStringLength, stream);

            if (j > 0)
                if (player->bank[j].itemID == 0)
                    player->bank[j].itemCount = 0;

            if (j > 0 && player->category == 0 && it_IsSpecialItem(player->bank[j].itemID, player->bank[j].itemCount))
            {
                in_GetItemName(player->bank[j].itemID, itName, player->bank[j].itemCount);
                snprintf(debugStr, sizeof(debugStr), "Item Warning: %s has %d %s in their bank.", userName, player->bank[j].itemCount, itName);
                // fi_WriteToErrorLog(debugStr);
            }
        }

        fgets(inString, kStringLength, stream);

        for (j = 0; j < maxPets; j++)
        {
            fscanf(stream, "%i", &inValue);
            player->petType[j] = (UInt16)inValue;
            fgets(inString, kStringLength, stream);

            if (player->petType[j] != 0)
                player->petInStable[j] = true;

            fgets(inString, kStringLength, stream);

            inString[strlen(inString) - 1] = '\0';

            if (strlen(inString) < 15)
                strcpy(player->petName[j], inString);
            else
                strcpy(player->petName[j], "None");

            if (player->petType[j] == 0)
                strcpy(player->petName[j], "None");

            fscanf(stream, "%i", &inValue);
            player->petExperience[j] = (UInt32)inValue;
            fgets(inString, kStringLength, stream);

            if (player->petType[j] == 0)
                player->petExperience[j] = 0;

            fscanf(stream, "%i", &inValue);
            player->petHealth[j] = (UInt32)inValue;
            fgets(inString, kStringLength, stream);

            fscanf(stream, "%i", &inValue);
            player->petLastActive[j] = (TBoolean)inValue;
            fgets(inString, kStringLength, stream);
        }

        /********************************************************************************
        * Load player hotkeys
        ********************************************************************************/
        fgets(inString, kStringLength, stream);
        if (strstr(inString, "-------Begin-Hotkeys------"))
        {
            // Get the size
            fscanf(stream, "%i", &inValue);
            size = inValue;
            fgets(inString, kStringLength, stream);

            // Loop over the array
            for (j = 0; j < size; j++)
            {
                // Get the text
                fgets(inString, kStringLength, stream);
                inString[strlen(inString) - 1] = '\0';
                strcpy(hotkey.text, inString);

                // Get the action id
                fscanf(stream, "%i", &inValue);
                hotkey.actionId = (UInt16)inValue;
                fgets(inString, kStringLength, stream);

                // Get the key code
                fscanf(stream, "%i", &inValue);
                hotkey.keyCode = (UInt16)inValue;
                fgets(inString, kStringLength, stream);

                // Get the modifier key
                fscanf(stream, "%i", &inValue);
                hotkey.modifierKey = (UInt16)inValue;
                fgets(inString, kStringLength, stream);

                // Save the hotkey
                plh_AddOrChangeHotkey(&player->hotkeys, hotkey);
            }
        }

        fclose(stream);
        if (!alp_ApplyLegacyLoadParity(player, creature, parityError))
        {
            fi_WriteToErrorLog("--------------------------");
            fi_WriteToErrorLog(filename);
            fi_WriteToErrorLog(parityError);
            fi_WriteToErrorLog("--------------------------");
            return (false);
        }

        //------------------------------------
        {
            char upgradeError[kStringLength];
            if (!apb_TryUpgradeLegacyAccountToJson(userName, password, player, creature, upgradeError))
            {
                if (upgradeError[0] != '\0')
                {
                    fi_WriteToErrorLog(upgradeError);
                }
            }
        }
        return (true);
    }
    else
    {
        if (stream != NULL)
        {
            fclose(stream);
        }
        return (false);
    }
}

// ----------------------------------------------------------------- //
void fi_UpdateCCData(int i, char oldName[kStringLength], char newName[kStringLength])
// ----------------------------------------------------------------- //
{
    FILE *stream;
    char fileName[kStringLength];
    char inString[kStringLength];
    char nameTest[kStringLength];
    char reWrite[255][kStringLength];
    int cpt, cpt2, cpt3, cpt4;

    strcpy(fileName, "CC Logs/");
    strcat(fileName, player[i].macID);
    strcat(fileName, " ");

    stream = fopen(fileName, "r+");

    if (stream != NULL)
    {
        fseek(stream, 0L, SEEK_SET);
        cpt3 = 0;

        while (!feof(stream))
        {
            strcpy(reWrite[cpt3], "");
            strcpy(inString, "");
            strcpy(nameTest, "");

            fgets(inString, kStringLength, stream);

            if (strcmp(inString, "") == 0)
                break;

            cpt = 0;

            while (inString[cpt] != '*' && inString[cpt] != '\n' && inString[cpt] != '\r')
            {
                reWrite[cpt3][cpt] = inString[cpt];
                reWrite[cpt3][cpt + 1] = '\0';
                cpt++;
            }

            reWrite[cpt3][cpt] = '*';
            reWrite[cpt3][cpt + 1] = ' ';
            reWrite[cpt3][cpt + 2] = '\0';
            cpt += 2;
            cpt2 = 0;
            cpt4 = cpt;

            while (inString[cpt] != '*' && inString[cpt] != '\n' && inString[cpt] != '\r')
            {
                nameTest[cpt2++] = inString[cpt];
                nameTest[cpt2] = '\0';
                cpt++;
            }

            cpt--;

            nameTest[cpt2 - 1] = '\0';

            if (strcmp(nameTest, oldName) == 0)
                strcpy(nameTest, newName);

            strcat(reWrite[cpt3], nameTest);

            cpt4 += strlen(nameTest);

            while (inString[cpt] != '\n' && inString[cpt] != '\r')
            {
                reWrite[cpt3][cpt4++] = inString[cpt];
                reWrite[cpt3][cpt4] = '\0';
                cpt++;
            }

            cpt3++;

            if (cpt3 == 255)
                break;
        }

        fseek(stream, 0L, SEEK_SET);

        for (cpt = 0; cpt < cpt3; cpt++)
        {
            fprintf(stream, "%s", reWrite[cpt]);
            fprintf(stream, "%s", "\n");
        }

        fclose(stream);
    }
}

// ----------------------------------------------------------------- //
void fi_ScanForRares(void)
// ----------------------------------------------------------------- //

{
    FILE *stream;
    char filename[kStringLength]; //[50];
    creatureType theCreature;
    playerType thePlayer;
    int j;

    // anub unused
    return;

    stream = fopen("Accounts/accounts", "r");

    if (stream != NULL)
    {
        fseek(stream, 0L, SEEK_SET);

        while (true)
        {
            // fscanf( stream, "%s", filename);
            fgets(filename, kStringLength, stream);

            if (feof(stream))
            {
                fclose(stream);
                return;
            }

            if (fi_Logon(filename, (char*)"password", &thePlayer, &theCreature, false))
            {

                for (j = 1; j < kMaxInventorySize; j++)
                    if ((theCreature.inventory[j].itemID > 0) && (theCreature.inventory[j].itemID <= kMaxItemsUsed))
                        if (itemList[theCreature.inventory[j].itemID].desiredCount > 0)
                        {
                            if (in_CanGroup(theCreature.inventory[j].itemID))
                                itemList[theCreature.inventory[j].itemID].currentCount = itemList[theCreature.inventory[j].itemID].currentCount + theCreature.inventory[j].itemCount;
                            else
                                itemList[theCreature.inventory[j].itemID].currentCount++;
                        }

                for (j = 1; j < kMaxInventorySize; j++)
                    if ((thePlayer.bank[j].itemID > 0) && (thePlayer.bank[j].itemID <= kMaxItemsUsed))
                        if (itemList[thePlayer.bank[j].itemID].desiredCount > 0)
                        {
                            if (in_CanGroup(thePlayer.bank[j].itemID))
                                itemList[thePlayer.bank[j].itemID].currentCount = itemList[thePlayer.bank[j].itemID].currentCount + thePlayer.bank[j].itemCount;
                            else
                                itemList[thePlayer.bank[j].itemID].currentCount++;
                        }
            }
        }
    }
}

#endif

#ifndef _SERVER
//********************************************************************************/
//* Read the health bar colour settings from the configuration file
//********************************************************************************/
void fi_ReadHealthbarColourSettings()
{
    // Define properties
    FILE *stream;
    char line[kStringLength];
    HealthbarColourSettingResponse data;
    char filename[kStringLength];

    //******************************************************/
    //* Properties for default colours
    //******************************************************/
    TBoolean updateDefaultHealthColour = false;
    int defaultHealthRed = 0;
    int defaultHealthGreen = 0;
    int defaultHealthBlue = 0;

    TBoolean updateDefaultDangerousHealthColour = false;
    int defaultDangerousHealthRed = 0;
    int defaultDangerousHealthGreen = 0;
    int defaultDangerousHealthBlue = 0;

    TBoolean updateDefaultFesteringHealthColour = false;
    int defaultFesteringHealthRed = 0;
    int defaultFesteringHealthGreen = 0;
    int defaultFesteringHealthBlue = 0;

    TBoolean updateDefaultPoisonedHealthColour = false;
    int defaultPoisonedHealthRed = 0;
    int defaultPoisonedHealthGreen = 0;
    int defaultPoisonedHealthBlue = 0;

    TBoolean updateDefaultPoisonedAndFesteringHealthColour = false;
    int defaultPoisonedAndFesteringHealthRed = 0;
    int defaultPoisonedAndFesteringHealthGreen = 0;
    int defaultPoisonedAndFesteringHealthBlue = 0;

    TBoolean updateDefaultRegeneratingHealthColour = false;
    int defaultRegeneratingHealthRed = 0;
    int defaultRegeneratingHealthGreen = 0;
    int defaultRegeneratingHealthBlue = 0;

    TBoolean updateDefaultStaminaColour = false;
    int defaultStaminaRed = 0;
    int defaultStaminaGreen = 0;
    int defaultStaminaBlue = 0;

    TBoolean updateDefaultMagicPointsColour = false;
    int defaultMagicPointsRed = 0;
    int defaultMagicPointsGreen = 0;
    int defaultMagicPointsBlue = 0;

    //******************************************************/
    //* Properties for sand colours
    //******************************************************/
    TBoolean updateSandHealthColour = false;
    int sandHealthRed = 0;
    int sandHealthGreen = 0;
    int sandHealthBlue = 0;

    TBoolean updateSandDangerousHealthColour = false;
    int sandDangerousHealthRed = 0;
    int sandDangerousHealthGreen = 0;
    int sandDangerousHealthBlue = 0;

    TBoolean updateSandFesteringHealthColour = false;
    int sandFesteringHealthRed = 0;
    int sandFesteringHealthGreen = 0;
    int sandFesteringHealthBlue = 0;

    TBoolean updateSandPoisonedHealthColour = false;
    int sandPoisonedHealthRed = 0;
    int sandPoisonedHealthGreen = 0;
    int sandPoisonedHealthBlue = 0;

    TBoolean updateSandPoisonedAndFesteringHealthColour = false;
    int sandPoisonedAndFesteringHealthRed = 0;
    int sandPoisonedAndFesteringHealthGreen = 0;
    int sandPoisonedAndFesteringHealthBlue = 0;

    TBoolean updateSandRegeneratingHealthColour = false;
    int sandRegeneratingHealthRed = 0;
    int sandRegeneratingHealthGreen = 0;
    int sandRegeneratingHealthBlue = 0;

    TBoolean updateSandStaminaColour = false;
    int sandStaminaRed = 0;
    int sandStaminaGreen = 0;
    int sandStaminaBlue = 0;

    TBoolean updateSandMagicPointsColour = false;
    int sandMagicPointsRed = 0;
    int sandMagicPointsGreen = 0;
    int sandMagicPointsBlue = 0;

    //******************************************************/
    //* Properties for snow colours
    //******************************************************/
    TBoolean updateSnowHealthColour = false;
    int snowHealthRed = 0;
    int snowHealthGreen = 0;
    int snowHealthBlue = 0;

    TBoolean updateSnowDangerousHealthColour = false;
    int snowDangerousHealthRed = 0;
    int snowDangerousHealthGreen = 0;
    int snowDangerousHealthBlue = 0;

    TBoolean updateSnowFesteringHealthColour = false;
    int snowFesteringHealthRed = 0;
    int snowFesteringHealthGreen = 0;
    int snowFesteringHealthBlue = 0;

    TBoolean updateSnowPoisonedHealthColour = false;
    int snowPoisonedHealthRed = 0;
    int snowPoisonedHealthGreen = 0;
    int snowPoisonedHealthBlue = 0;

    TBoolean updateSnowPoisonedAndFesteringHealthColour = false;
    int snowPoisonedAndFesteringHealthRed = 0;
    int snowPoisonedAndFesteringHealthGreen = 0;
    int snowPoisonedAndFesteringHealthBlue = 0;

    TBoolean updateSnowRegeneratingHealthColour = false;
    int snowRegeneratingHealthRed = 0;
    int snowRegeneratingHealthGreen = 0;
    int snowRegeneratingHealthBlue = 0;

    TBoolean updateSnowStaminaColour = false;
    int snowStaminaRed = 0;
    int snowStaminaGreen = 0;
    int snowStaminaBlue = 0;

    TBoolean updateSnowMagicPointsColour = false;
    int snowMagicPointsRed = 0;
    int snowMagicPointsGreen = 0;
    int snowMagicPointsBlue = 0;

    fi_GetHealthbarSettingsPath(filename, sizeof(filename), false);
    if (!fi_PathExists(filename))
    {
        fi_WriteDefaultHealthbarColourSettings();
        return;
    }

    try
    {
        stream = fopen(filename, "r");
        if (stream == NULL)
        {
            printf("fi_ReadHealthbarColourSettings: Failed to open file: %s\n", filename);
            fi_WriteDefaultHealthbarColourSettings();
            return;
        }
    }
    catch (...)
    {
        printf("fi_ReadHealthbarColourSettings: Failed to open file: %s\n", filename);
        fi_WriteDefaultHealthbarColourSettings();
        return;
    }

    // First, set the default values, just in case
    fi_SetDefaultHealthbarColourSettings();

    // Read the settings
    while (fgets(line, kStringLength, stream) != NULL)
    {
        // Skip lines that start with '//'
        if (strncmp(line, "//", 2) == 0)
        {
            continue;
        }

        // Read the data and see if a setting file has been found
        data = fi_ReadHealthbarSettingFromLine(line);
        if (data.skip == true)
        {
            continue;
        }

        //******************************************************/
        //* Health Tipping Point
        //******************************************************/
        if (strcmp(data.setting, "HEALTH_TIPPING_POINT=") == 0)
        {
            if (data.value >= 0 && data.value <= 30)
            {
                healthbarColourSettings.healthTippingPoint = data.value;
            }
        }

        //******************************************************/
        //* DEFAULT COLOURS
        //******************************************************/

        //******************************************************/
        //* Default - health colour
        //******************************************************/
        else if (strcmp(data.setting, "DEFAULT_HEALTH_COLOUR_RED=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateDefaultHealthColour = true;
                defaultHealthRed = data.value;
            }
        }
        else if (strcmp(data.setting, "DEFAULT_HEALTH_COLOUR_GREEN=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateDefaultHealthColour = true;
                defaultHealthGreen = data.value;
            }
        }
        else if (strcmp(data.setting, "DEFAULT_HEALTH_COLOUR_BLUE=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateDefaultHealthColour = true;
                defaultHealthBlue = data.value;
            }
        }
        //******************************************************/
        //* Default - dangerous health colour
        //******************************************************/
        else if (strcmp(data.setting, "DEFAULT_DANGEROUS_HEALTH_COLOUR_RED=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateDefaultDangerousHealthColour = true;
                defaultDangerousHealthRed = data.value;
            }
        }
        else if (strcmp(data.setting, "DEFAULT_DANGEROUS_HEALTH_COLOUR_GREEN=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateDefaultDangerousHealthColour = true;
                defaultDangerousHealthGreen = data.value;
            }
        }
        else if (strcmp(data.setting, "DEFAULT_DANGEROUS_HEALTH_COLOUR_BLUE=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateDefaultDangerousHealthColour = true;
                defaultDangerousHealthBlue = data.value;
            }
        }
        //******************************************************/
        //* Default - festering health colour
        //******************************************************/
        else if (strcmp(data.setting, "DEFAULT_FESTERING_HEALTH_COLOUR_RED=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateDefaultFesteringHealthColour = true;
                defaultFesteringHealthRed = data.value;
            }
        }
        else if (strcmp(data.setting, "DEFAULT_FESTERING_HEALTH_COLOUR_GREEN=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateDefaultFesteringHealthColour = true;
                defaultFesteringHealthGreen = data.value;
            }
        }
        else if (strcmp(data.setting, "DEFAULT_FESTERING_HEALTH_COLOUR_BLUE=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateDefaultFesteringHealthColour = true;
                defaultFesteringHealthBlue = data.value;
            }
        }
        //******************************************************/
        //* Default - poisoned health colour
        //******************************************************/
        else if (strcmp(data.setting, "DEFAULT_POISONED_HEALTH_COLOUR_RED=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateDefaultPoisonedHealthColour = true;
                defaultPoisonedHealthRed = data.value;
            }
        }
        else if (strcmp(data.setting, "DEFAULT_POISONED_HEALTH_COLOUR_GREEN=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateDefaultPoisonedHealthColour = true;
                defaultPoisonedHealthGreen = data.value;
            }
        }
        else if (strcmp(data.setting, "DEFAULT_POISONED_HEALTH_COLOUR_BLUE=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateDefaultPoisonedHealthColour = true;
                defaultPoisonedHealthBlue = data.value;
            }
        }
        //******************************************************/
        //* Default - festering and poisoned health colour
        //******************************************************/
        else if (strcmp(data.setting, "DEFAULT_FESTERING_AND_POISONED_HEALTH_COLOUR_RED=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateDefaultPoisonedAndFesteringHealthColour = true;
                defaultPoisonedAndFesteringHealthRed = data.value;
            }
        }
        else if (strcmp(data.setting, "DEFAULT_FESTERING_AND_POISONED_HEALTH_COLOUR_GREEN=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateDefaultPoisonedAndFesteringHealthColour = true;
                defaultPoisonedAndFesteringHealthGreen = data.value;
            }
        }
        else if (strcmp(data.setting, "DEFAULT_FESTERING_AND_POISONED_HEALTH_COLOUR_BLUE=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateDefaultPoisonedAndFesteringHealthColour = true;
                defaultPoisonedAndFesteringHealthBlue = data.value;
            }
        }
        //******************************************************/
        //* Default - dangerous health colour
        //******************************************************/
        else if (strcmp(data.setting, "DEFAULT_REGENERATING_HEALTH_COLOUR_RED=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateDefaultRegeneratingHealthColour = true;
                defaultRegeneratingHealthRed = data.value;
            }
        }
        else if (strcmp(data.setting, "DEFAULT_REGENERATING_HEALTH_COLOUR_GREEN=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateDefaultRegeneratingHealthColour = true;
                defaultRegeneratingHealthGreen = data.value;
            }
        }
        else if (strcmp(data.setting, "DEFAULT_REGENERATING_HEALTH_COLOUR_BLUE=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateDefaultRegeneratingHealthColour = true;
                defaultRegeneratingHealthBlue = data.value;
            }
        }
        //******************************************************/
        //* Default - Stamina colour
        //******************************************************/
        else if (strcmp(data.setting, "DEFAULT_STAMINA_COLOUR_RED=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateDefaultStaminaColour = true;
                defaultStaminaRed = data.value;
            }
        }
        else if (strcmp(data.setting, "DEFAULT_STAMINA_COLOUR_GREEN=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateDefaultStaminaColour = true;
                defaultStaminaGreen = data.value;
            }
        }
        else if (strcmp(data.setting, "DEFAULT_STAMINA_COLOUR_BLUE=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateDefaultStaminaColour = true;
                defaultStaminaBlue = data.value;
            }
        }
        //******************************************************/
        //* Default - Magic Points colour
        //******************************************************/
        else if (strcmp(data.setting, "DEFAULT_MAGIC_POINTS_COLOUR_RED=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateDefaultMagicPointsColour = true;
                defaultMagicPointsRed = data.value;
            }
        }
        else if (strcmp(data.setting, "DEFAULT_MAGIC_POINTS_COLOUR_GREEN=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateDefaultMagicPointsColour = true;
                defaultMagicPointsGreen = data.value;
            }
        }
        else if (strcmp(data.setting, "DEFAULT_MAGIC_POINTS_COLOUR_BLUE=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateDefaultMagicPointsColour = true;
                defaultMagicPointsBlue = data.value;
            }
        }

        //******************************************************/
        //* SAND COLOURS
        //******************************************************/

        //******************************************************/
        //* Sand - health colour
        //******************************************************/
        else if (strcmp(data.setting, "SAND_HEALTH_COLOUR_RED=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateSandHealthColour = true;
                sandHealthRed = data.value;
            }
        }
        else if (strcmp(data.setting, "SAND_HEALTH_COLOUR_GREEN=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateSandHealthColour = true;
                sandHealthGreen = data.value;
            }
        }
        else if (strcmp(data.setting, "SAND_HEALTH_COLOUR_BLUE=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateSandHealthColour = true;
                sandHealthBlue = data.value;
            }
        }
        //******************************************************/
        //* Sand - dangerous health colour
        //******************************************************/
        else if (strcmp(data.setting, "SAND_DANGEROUS_HEALTH_COLOUR_RED=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateSandDangerousHealthColour = true;
                sandDangerousHealthRed = data.value;
            }
        }
        else if (strcmp(data.setting, "SAND_DANGEROUS_HEALTH_COLOUR_GREEN=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateSandDangerousHealthColour = true;
                sandDangerousHealthGreen = data.value;
            }
        }
        else if (strcmp(data.setting, "SAND_DANGEROUS_HEALTH_COLOUR_BLUE=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateSandDangerousHealthColour = true;
                sandDangerousHealthBlue = data.value;
            }
        }
        //******************************************************/
        //* Sand - festering health colour
        //******************************************************/
        else if (strcmp(data.setting, "SAND_FESTERING_HEALTH_COLOUR_RED=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateSandFesteringHealthColour = true;
                sandFesteringHealthRed = data.value;
            }
        }
        else if (strcmp(data.setting, "SAND_FESTERING_HEALTH_COLOUR_GREEN=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateSandFesteringHealthColour = true;
                sandFesteringHealthGreen = data.value;
            }
        }
        else if (strcmp(data.setting, "SAND_FESTERING_HEALTH_COLOUR_BLUE=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateSandFesteringHealthColour = true;
                sandFesteringHealthBlue = data.value;
            }
        }
        //******************************************************/
        //* Sand - poisoned health colour
        //******************************************************/
        else if (strcmp(data.setting, "SAND_POISONED_HEALTH_COLOUR_RED=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateSandPoisonedHealthColour = true;
                sandPoisonedHealthRed = data.value;
            }
        }
        else if (strcmp(data.setting, "SAND_POISONED_HEALTH_COLOUR_GREEN=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateSandPoisonedHealthColour = true;
                sandPoisonedHealthGreen = data.value;
            }
        }
        else if (strcmp(data.setting, "SAND_POISONED_HEALTH_COLOUR_BLUE=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateSandPoisonedHealthColour = true;
                sandPoisonedHealthBlue = data.value;
            }
        }
        //******************************************************/
        //* Sand - festering and poisoned health colour
        //******************************************************/
        else if (strcmp(data.setting, "SAND_FESTERING_AND_POISONED_HEALTH_COLOUR_RED=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateSandPoisonedAndFesteringHealthColour = true;
                sandPoisonedAndFesteringHealthRed = data.value;
            }
        }
        else if (strcmp(data.setting, "SAND_FESTERING_AND_POISONED_HEALTH_COLOUR_GREEN=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateSandPoisonedAndFesteringHealthColour = true;
                sandPoisonedAndFesteringHealthGreen = data.value;
            }
        }
        else if (strcmp(data.setting, "SAND_FESTERING_AND_POISONED_HEALTH_COLOUR_BLUE=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateSandPoisonedAndFesteringHealthColour = true;
                sandPoisonedAndFesteringHealthBlue = data.value;
            }
        }
        //******************************************************/
        //* Sand - dangerous health colour
        //******************************************************/
        else if (strcmp(data.setting, "SAND_REGENERATING_HEALTH_COLOUR_RED=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateSandRegeneratingHealthColour = true;
                sandRegeneratingHealthRed = data.value;
            }
        }
        else if (strcmp(data.setting, "SAND_REGENERATING_HEALTH_COLOUR_GREEN=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateSandRegeneratingHealthColour = true;
                sandRegeneratingHealthGreen = data.value;
            }
        }
        else if (strcmp(data.setting, "SAND_REGENERATING_HEALTH_COLOUR_BLUE=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateSandRegeneratingHealthColour = true;
                sandRegeneratingHealthBlue = data.value;
            }
        }
        //******************************************************/
        //* Sand - Stamina colour
        //******************************************************/
        else if (strcmp(data.setting, "SAND_STAMINA_COLOUR_RED=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateSandStaminaColour = true;
                sandStaminaRed = data.value;
            }
        }
        else if (strcmp(data.setting, "SAND_STAMINA_COLOUR_GREEN=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateSandStaminaColour = true;
                sandStaminaGreen = data.value;
            }
        }
        else if (strcmp(data.setting, "SAND_STAMINA_COLOUR_BLUE=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateSandStaminaColour = true;
                sandStaminaBlue = data.value;
            }
        }
        //******************************************************/
        //* Sand - Magic Points colour
        //******************************************************/
        else if (strcmp(data.setting, "SAND_MAGIC_POINTS_COLOUR_RED=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateSandMagicPointsColour = true;
                sandMagicPointsRed = data.value;
            }
        }
        else if (strcmp(data.setting, "SAND_MAGIC_POINTS_COLOUR_GREEN=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateSandMagicPointsColour = true;
                sandMagicPointsGreen = data.value;
            }
        }
        else if (strcmp(data.setting, "SAND_MAGIC_POINTS_COLOUR_BLUE=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateSandMagicPointsColour = true;
                sandMagicPointsBlue = data.value;
            }
        }

        //******************************************************/
        //* SNOW COLOURS
        //******************************************************/

        //******************************************************/
        //* Snow - health colour
        //******************************************************/
        else if (strcmp(data.setting, "SNOW_HEALTH_COLOUR_RED=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateSnowHealthColour = true;
                snowHealthRed = data.value;
            }
        }
        else if (strcmp(data.setting, "SNOW_HEALTH_COLOUR_GREEN=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateSnowHealthColour = true;
                snowHealthGreen = data.value;
            }
        }
        else if (strcmp(data.setting, "SNOW_HEALTH_COLOUR_BLUE=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateSnowHealthColour = true;
                snowHealthBlue = data.value;
            }
        }
        //******************************************************/
        //* Snow - dangerous health colour
        //******************************************************/
        else if (strcmp(data.setting, "SNOW_DANGEROUS_HEALTH_COLOUR_RED=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateSnowDangerousHealthColour = true;
                snowDangerousHealthRed = data.value;
            }
        }
        else if (strcmp(data.setting, "SNOW_DANGEROUS_HEALTH_COLOUR_GREEN=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateSnowDangerousHealthColour = true;
                snowDangerousHealthGreen = data.value;
            }
        }
        else if (strcmp(data.setting, "SNOW_DANGEROUS_HEALTH_COLOUR_BLUE=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateSnowDangerousHealthColour = true;
                snowDangerousHealthBlue = data.value;
            }
        }
        //******************************************************/
        //* Snow - festering health colour
        //******************************************************/
        else if (strcmp(data.setting, "SNOW_FESTERING_HEALTH_COLOUR_RED=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateSnowFesteringHealthColour = true;
                snowFesteringHealthRed = data.value;
            }
        }
        else if (strcmp(data.setting, "SNOW_FESTERING_HEALTH_COLOUR_GREEN=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateSnowFesteringHealthColour = true;
                snowFesteringHealthGreen = data.value;
            }
        }
        else if (strcmp(data.setting, "SNOW_FESTERING_HEALTH_COLOUR_BLUE=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateSnowFesteringHealthColour = true;
                snowFesteringHealthBlue = data.value;
            }
        }
        //******************************************************/
        //* Snow - poisoned health colour
        //******************************************************/
        else if (strcmp(data.setting, "SNOW_POISONED_HEALTH_COLOUR_RED=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateSnowPoisonedHealthColour = true;
                snowPoisonedHealthRed = data.value;
            }
        }
        else if (strcmp(data.setting, "SNOW_POISONED_HEALTH_COLOUR_GREEN=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateSnowPoisonedHealthColour = true;
                snowPoisonedHealthGreen = data.value;
            }
        }
        else if (strcmp(data.setting, "SNOW_POISONED_HEALTH_COLOUR_BLUE=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateSnowPoisonedHealthColour = true;
                snowPoisonedHealthBlue = data.value;
            }
        }
        //******************************************************/
        //* Snow - festering and poisoned health colour
        //******************************************************/
        else if (strcmp(data.setting, "SNOW_FESTERING_AND_POISONED_HEALTH_COLOUR_RED=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateSnowPoisonedAndFesteringHealthColour = true;
                snowPoisonedAndFesteringHealthRed = data.value;
            }
        }
        else if (strcmp(data.setting, "SNOW_FESTERING_AND_POISONED_HEALTH_COLOUR_GREEN=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateSnowPoisonedAndFesteringHealthColour = true;
                snowPoisonedAndFesteringHealthGreen = data.value;
            }
        }
        else if (strcmp(data.setting, "SNOW_FESTERING_AND_POISONED_HEALTH_COLOUR_BLUE=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateSnowPoisonedAndFesteringHealthColour = true;
                snowPoisonedAndFesteringHealthBlue = data.value;
            }
        }
        //******************************************************/
        //* Snow - dangerous health colour
        //******************************************************/
        else if (strcmp(data.setting, "SNOW_REGENERATING_HEALTH_COLOUR_RED=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateSnowRegeneratingHealthColour = true;
                snowRegeneratingHealthRed = data.value;
            }
        }
        else if (strcmp(data.setting, "SNOW_REGENERATING_HEALTH_COLOUR_GREEN=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateSnowRegeneratingHealthColour = true;
                snowRegeneratingHealthGreen = data.value;
            }
        }
        else if (strcmp(data.setting, "SNOW_REGENERATING_HEALTH_COLOUR_BLUE=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateSnowRegeneratingHealthColour = true;
                snowRegeneratingHealthBlue = data.value;
            }
        }
        //******************************************************/
        //* Snow - Stamina colour
        //******************************************************/
        else if (strcmp(data.setting, "SNOW_STAMINA_COLOUR_RED=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateSnowStaminaColour = true;
                snowStaminaRed = data.value;
            }
        }
        else if (strcmp(data.setting, "SNOW_STAMINA_COLOUR_GREEN=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateSnowStaminaColour = true;
                snowStaminaGreen = data.value;
            }
        }
        else if (strcmp(data.setting, "SNOW_STAMINA_COLOUR_BLUE=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateSnowStaminaColour = true;
                snowStaminaBlue = data.value;
            }
        }
        //******************************************************/
        //* Snow - Magic Points colour
        //******************************************************/
        else if (strcmp(data.setting, "SNOW_MAGIC_POINTS_COLOUR_RED=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateSnowMagicPointsColour = true;
                snowMagicPointsRed = data.value;
            }
        }
        else if (strcmp(data.setting, "SNOW_MAGIC_POINTS_COLOUR_GREEN=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateSnowMagicPointsColour = true;
                snowMagicPointsGreen = data.value;
            }
        }
        else if (strcmp(data.setting, "SNOW_MAGIC_POINTS_COLOUR_BLUE=") == 0)
        {
            if (data.value >= 0 && data.value <= 65535)
            {
                updateSnowMagicPointsColour = true;
                snowMagicPointsBlue = data.value;
            }
        }
    }

    //******************************************************/
    //* Default - update colours
    //******************************************************/
    // Set snow to default colours
    healthbarColourSettings.snowHealthColour.red = healthbarColourSettings.defaultHealthColour.red;
    healthbarColourSettings.snowHealthColour.green = healthbarColourSettings.defaultHealthColour.green;
    healthbarColourSettings.snowHealthColour.blue = healthbarColourSettings.defaultHealthColour.blue;
    healthbarColourSettings.snowDangerousHealthColour.red = healthbarColourSettings.defaultDangerousHealthColour.red;
    healthbarColourSettings.snowDangerousHealthColour.green = healthbarColourSettings.defaultDangerousHealthColour.green;
    healthbarColourSettings.snowDangerousHealthColour.blue = healthbarColourSettings.defaultDangerousHealthColour.blue;
    healthbarColourSettings.snowFesteringHealthColour.red = healthbarColourSettings.defaultFesteringHealthColour.red;
    healthbarColourSettings.snowFesteringHealthColour.green = healthbarColourSettings.defaultFesteringHealthColour.green;
    healthbarColourSettings.snowFesteringHealthColour.blue = healthbarColourSettings.defaultFesteringHealthColour.blue;
    healthbarColourSettings.snowPoisonedHealthColour.red = healthbarColourSettings.defaultPoisonedHealthColour.red;
    healthbarColourSettings.snowPoisonedHealthColour.green = healthbarColourSettings.defaultPoisonedHealthColour.green;
    healthbarColourSettings.snowPoisonedHealthColour.blue = healthbarColourSettings.defaultPoisonedHealthColour.blue;
    healthbarColourSettings.snowRegeneratingHealthColour.red = healthbarColourSettings.defaultRegeneratingHealthColour.red;
    healthbarColourSettings.snowRegeneratingHealthColour.green = healthbarColourSettings.defaultRegeneratingHealthColour.green;
    healthbarColourSettings.snowRegeneratingHealthColour.blue = healthbarColourSettings.defaultRegeneratingHealthColour.blue;
    healthbarColourSettings.snowFesteringAndPoisonedHealthColour.red = healthbarColourSettings.defaultFesteringAndPoisonedHealthColour.red;
    healthbarColourSettings.snowFesteringAndPoisonedHealthColour.green = healthbarColourSettings.defaultFesteringAndPoisonedHealthColour.green;
    healthbarColourSettings.snowFesteringAndPoisonedHealthColour.blue = healthbarColourSettings.defaultFesteringAndPoisonedHealthColour.blue;
    healthbarColourSettings.snowStaminaColour.red = healthbarColourSettings.defaultStaminaColour.red;
    healthbarColourSettings.snowStaminaColour.green = healthbarColourSettings.defaultStaminaColour.green;
    healthbarColourSettings.snowStaminaColour.blue = healthbarColourSettings.defaultStaminaColour.blue;
    healthbarColourSettings.snowMagicPointsColour.red = healthbarColourSettings.defaultMagicPointsColour.red;
    healthbarColourSettings.snowMagicPointsColour.green = healthbarColourSettings.defaultMagicPointsColour.green;
    healthbarColourSettings.snowMagicPointsColour.blue = healthbarColourSettings.defaultMagicPointsColour.blue;

    // Set snow to specific colours
    if (updateDefaultHealthColour == true)
    {
        healthbarColourSettings.defaultHealthColour.red = defaultHealthRed;
        healthbarColourSettings.defaultHealthColour.green = defaultHealthGreen;
        healthbarColourSettings.defaultHealthColour.blue = defaultHealthBlue;
    }

    if (updateDefaultDangerousHealthColour == true)
    {
        healthbarColourSettings.defaultDangerousHealthColour.red = defaultDangerousHealthRed;
        healthbarColourSettings.defaultDangerousHealthColour.green = defaultDangerousHealthGreen;
        healthbarColourSettings.defaultDangerousHealthColour.blue = defaultDangerousHealthBlue;
    }

    if (updateDefaultFesteringHealthColour == true)
    {
        healthbarColourSettings.defaultFesteringHealthColour.red = defaultFesteringHealthRed;
        healthbarColourSettings.defaultFesteringHealthColour.green = defaultFesteringHealthGreen;
        healthbarColourSettings.defaultFesteringHealthColour.blue = defaultFesteringHealthBlue;
    }

    if (updateDefaultPoisonedHealthColour == true)
    {
        healthbarColourSettings.defaultPoisonedHealthColour.red = defaultPoisonedHealthRed;
        healthbarColourSettings.defaultPoisonedHealthColour.green = defaultPoisonedHealthGreen;
        healthbarColourSettings.defaultPoisonedHealthColour.blue = defaultPoisonedHealthBlue;
    }

    if (updateDefaultPoisonedAndFesteringHealthColour == true)
    {
        healthbarColourSettings.defaultFesteringAndPoisonedHealthColour.red = defaultPoisonedAndFesteringHealthRed;
        healthbarColourSettings.defaultFesteringAndPoisonedHealthColour.green = defaultPoisonedAndFesteringHealthGreen;
        healthbarColourSettings.defaultFesteringAndPoisonedHealthColour.blue = defaultPoisonedAndFesteringHealthBlue;
    }

    if (updateDefaultRegeneratingHealthColour == true)
    {
        healthbarColourSettings.defaultRegeneratingHealthColour.red = defaultRegeneratingHealthRed;
        healthbarColourSettings.defaultRegeneratingHealthColour.green = defaultRegeneratingHealthGreen;
        healthbarColourSettings.defaultRegeneratingHealthColour.blue = defaultRegeneratingHealthBlue;
    }

    if (updateDefaultStaminaColour == true)
    {
        healthbarColourSettings.defaultStaminaColour.red = defaultStaminaRed;
        healthbarColourSettings.defaultStaminaColour.green = defaultStaminaGreen;
        healthbarColourSettings.defaultStaminaColour.blue = defaultStaminaBlue;
    }

    if (updateDefaultMagicPointsColour == true)
    {
        healthbarColourSettings.defaultMagicPointsColour.red = defaultMagicPointsRed;
        healthbarColourSettings.defaultMagicPointsColour.green = defaultMagicPointsGreen;
        healthbarColourSettings.defaultMagicPointsColour.blue = defaultMagicPointsBlue;
    }

    //******************************************************/
    //* Sand - update colours
    //******************************************************/
    // Set sand to default colours
    healthbarColourSettings.sandHealthColour.red = healthbarColourSettings.defaultHealthColour.red;
    healthbarColourSettings.sandHealthColour.green = healthbarColourSettings.defaultHealthColour.green;
    healthbarColourSettings.sandHealthColour.blue = healthbarColourSettings.defaultHealthColour.blue;
    healthbarColourSettings.sandDangerousHealthColour.red = healthbarColourSettings.defaultDangerousHealthColour.red;
    healthbarColourSettings.sandDangerousHealthColour.green = healthbarColourSettings.defaultDangerousHealthColour.green;
    healthbarColourSettings.sandDangerousHealthColour.blue = healthbarColourSettings.defaultDangerousHealthColour.blue;
    healthbarColourSettings.sandFesteringHealthColour.red = healthbarColourSettings.defaultFesteringHealthColour.red;
    healthbarColourSettings.sandFesteringHealthColour.green = healthbarColourSettings.defaultFesteringHealthColour.green;
    healthbarColourSettings.sandFesteringHealthColour.blue = healthbarColourSettings.defaultFesteringHealthColour.blue;
    healthbarColourSettings.sandPoisonedHealthColour.red = healthbarColourSettings.defaultPoisonedHealthColour.red;
    healthbarColourSettings.sandPoisonedHealthColour.green = healthbarColourSettings.defaultPoisonedHealthColour.green;
    healthbarColourSettings.sandPoisonedHealthColour.blue = healthbarColourSettings.defaultPoisonedHealthColour.blue;
    healthbarColourSettings.sandRegeneratingHealthColour.red = healthbarColourSettings.defaultRegeneratingHealthColour.red;
    healthbarColourSettings.sandRegeneratingHealthColour.green = healthbarColourSettings.defaultRegeneratingHealthColour.green;
    healthbarColourSettings.sandRegeneratingHealthColour.blue = healthbarColourSettings.defaultRegeneratingHealthColour.blue;
    healthbarColourSettings.sandFesteringAndPoisonedHealthColour.red = healthbarColourSettings.defaultFesteringAndPoisonedHealthColour.red;
    healthbarColourSettings.sandFesteringAndPoisonedHealthColour.green = healthbarColourSettings.defaultFesteringAndPoisonedHealthColour.green;
    healthbarColourSettings.sandFesteringAndPoisonedHealthColour.blue = healthbarColourSettings.defaultFesteringAndPoisonedHealthColour.blue;
    healthbarColourSettings.sandStaminaColour.red = healthbarColourSettings.defaultStaminaColour.red;
    healthbarColourSettings.sandStaminaColour.green = healthbarColourSettings.defaultStaminaColour.green;
    healthbarColourSettings.sandStaminaColour.blue = healthbarColourSettings.defaultStaminaColour.blue;
    healthbarColourSettings.sandMagicPointsColour.red = healthbarColourSettings.defaultMagicPointsColour.red;
    healthbarColourSettings.sandMagicPointsColour.green = healthbarColourSettings.defaultMagicPointsColour.green;
    healthbarColourSettings.sandMagicPointsColour.blue = healthbarColourSettings.defaultMagicPointsColour.blue;

    // Set sand to specific colours
    if (updateSandHealthColour == true)
    {
        healthbarColourSettings.sandHealthColour.red = sandHealthRed;
        healthbarColourSettings.sandHealthColour.green = sandHealthGreen;
        healthbarColourSettings.sandHealthColour.blue = sandHealthBlue;
    }

    if (updateSandDangerousHealthColour == true)
    {
        healthbarColourSettings.sandDangerousHealthColour.red = sandDangerousHealthRed;
        healthbarColourSettings.sandDangerousHealthColour.green = sandDangerousHealthGreen;
        healthbarColourSettings.sandDangerousHealthColour.blue = sandDangerousHealthBlue;
    }

    if (updateSandFesteringHealthColour == true)
    {
        healthbarColourSettings.sandFesteringHealthColour.red = sandFesteringHealthRed;
        healthbarColourSettings.sandFesteringHealthColour.green = sandFesteringHealthGreen;
        healthbarColourSettings.sandFesteringHealthColour.blue = sandFesteringHealthBlue;
    }

    if (updateSandPoisonedHealthColour == true)
    {
        healthbarColourSettings.sandPoisonedHealthColour.red = sandPoisonedHealthRed;
        healthbarColourSettings.sandPoisonedHealthColour.green = sandPoisonedHealthGreen;
        healthbarColourSettings.sandPoisonedHealthColour.blue = sandPoisonedHealthBlue;
    }

    if (updateSandPoisonedAndFesteringHealthColour == true)
    {
        healthbarColourSettings.sandFesteringAndPoisonedHealthColour.red = sandPoisonedAndFesteringHealthRed;
        healthbarColourSettings.sandFesteringAndPoisonedHealthColour.green = sandPoisonedAndFesteringHealthGreen;
        healthbarColourSettings.sandFesteringAndPoisonedHealthColour.blue = sandPoisonedAndFesteringHealthBlue;
    }

    if (updateSandRegeneratingHealthColour == true)
    {
        healthbarColourSettings.sandRegeneratingHealthColour.red = sandRegeneratingHealthRed;
        healthbarColourSettings.sandRegeneratingHealthColour.green = sandRegeneratingHealthGreen;
        healthbarColourSettings.sandRegeneratingHealthColour.blue = sandRegeneratingHealthBlue;
    }

    if (updateSandStaminaColour == true)
    {
        healthbarColourSettings.sandStaminaColour.red = sandStaminaRed;
        healthbarColourSettings.sandStaminaColour.green = sandStaminaGreen;
        healthbarColourSettings.sandStaminaColour.blue = sandStaminaBlue;
    }

    if (updateSandMagicPointsColour == true)
    {
        healthbarColourSettings.sandMagicPointsColour.red = sandMagicPointsRed;
        healthbarColourSettings.sandMagicPointsColour.green = sandMagicPointsGreen;
        healthbarColourSettings.sandMagicPointsColour.blue = sandMagicPointsBlue;
    }

    //******************************************************/
    //* Snow - update colours
    //******************************************************/
    if (updateSnowHealthColour == true)
    {
        healthbarColourSettings.snowHealthColour.red = snowHealthRed;
        healthbarColourSettings.snowHealthColour.green = snowHealthGreen;
        healthbarColourSettings.snowHealthColour.blue = snowHealthBlue;
    }

    if (updateSnowDangerousHealthColour == true)
    {
        healthbarColourSettings.snowDangerousHealthColour.red = snowDangerousHealthRed;
        healthbarColourSettings.snowDangerousHealthColour.green = snowDangerousHealthGreen;
        healthbarColourSettings.snowDangerousHealthColour.blue = snowDangerousHealthBlue;
    }

    if (updateSnowFesteringHealthColour == true)
    {
        healthbarColourSettings.snowFesteringHealthColour.red = snowFesteringHealthRed;
        healthbarColourSettings.snowFesteringHealthColour.green = snowFesteringHealthGreen;
        healthbarColourSettings.snowFesteringHealthColour.blue = snowFesteringHealthBlue;
    }

    if (updateSnowPoisonedHealthColour == true)
    {
        healthbarColourSettings.snowPoisonedHealthColour.red = snowPoisonedHealthRed;
        healthbarColourSettings.snowPoisonedHealthColour.green = snowPoisonedHealthGreen;
        healthbarColourSettings.snowPoisonedHealthColour.blue = snowPoisonedHealthBlue;
    }

    if (updateSnowPoisonedAndFesteringHealthColour == true)
    {
        healthbarColourSettings.snowFesteringAndPoisonedHealthColour.red = snowPoisonedAndFesteringHealthRed;
        healthbarColourSettings.snowFesteringAndPoisonedHealthColour.green = snowPoisonedAndFesteringHealthGreen;
        healthbarColourSettings.snowFesteringAndPoisonedHealthColour.blue = snowPoisonedAndFesteringHealthBlue;
    }

    if (updateSnowRegeneratingHealthColour == true)
    {
        healthbarColourSettings.snowRegeneratingHealthColour.red = snowRegeneratingHealthRed;
        healthbarColourSettings.snowRegeneratingHealthColour.green = snowRegeneratingHealthGreen;
        healthbarColourSettings.snowRegeneratingHealthColour.blue = snowRegeneratingHealthBlue;
    }

    if (updateSnowStaminaColour == true)
    {
        healthbarColourSettings.snowStaminaColour.red = snowStaminaRed;
        healthbarColourSettings.snowStaminaColour.green = snowStaminaGreen;
        healthbarColourSettings.snowStaminaColour.blue = snowStaminaBlue;
    }

    if (updateSnowMagicPointsColour == true)
    {
        healthbarColourSettings.snowMagicPointsColour.red = snowMagicPointsRed;
        healthbarColourSettings.snowMagicPointsColour.green = snowMagicPointsGreen;
        healthbarColourSettings.snowMagicPointsColour.blue = snowMagicPointsBlue;
    }

    fclose(stream);
}

void fi_WriteDefaultHealthbarColourSettings()
{
    // Define properties
    FILE *stream;
    char filename[512];

    // Set the default settings
    fi_SetDefaultHealthbarColourSettings();

    fi_GetHealthbarSettingsPath(filename, sizeof(filename), true);

    // Open the file stream for writing
    try
    {
        stream = fopen(filename, "w");
        if (stream == NULL)
        {
            printf("fi_WriteDefaultHealthbarColourSettings: Failed to create file: %s\n", filename);
            return;
        }
    }
    catch (...)
    {
        printf("fi_WriteDefaultHealthbarColourSettings: Failed to open file: %s\n", filename);
        return;
    }

    // Explanation part
    fprintf(stream, "%s", "// Welcome to the Oberin file for managing your healthbar settings.\n");
    fprintf(stream, "%s", "// If something starts with '//', it means it is commented out and won't be used.\n");
    fprintf(stream, "%s", "// Default settingss will be used if none have been filled in.\n");
    fprintf(stream, "%s", "// Specific values will always take precedence over default values.\n");
    fprintf(stream, "%s", "\n");
    fprintf(stream, "%s", "// Settings are made out of Red Green and Blue values (RGB).\n");
    fprintf(stream, "%s", "// The red value goes from 0 to 65535 (in modern days this is from 0 to 255)\n");
    fprintf(stream, "%s", "// The green value goes from 0 to 65535 (in modern days this is from 0 to 255)\n");
    fprintf(stream, "%s", "// The blue value goes from 0 to 65535 (in modern days this is from 0 to 255)\n");
    fprintf(stream, "%s", "// If the values all are 65535, you will get white.\n");
    fprintf(stream, "%s", "// If the values all are 0, you will get black.\n");
    fprintf(stream, "%s", "// Lower values mean darker.\n");
    fprintf(stream, "%s", "// A website to try this out: https://www.w3schools.com/colors/colors_rgb.asp\n");
    fprintf(stream, "%s", "// Note that this is a reference only, and they will not fully match with what you see on screen.\n");
    fprintf(stream, "%s", "\n");
    fprintf(stream, "%s", "// There is a health tipping point.\n");
    fprintf(stream, "%s", "// When this point reaches, the health goes from 'good' to 'dangerous'.\n");
    fprintf(stream, "%s", "// In default settings, this is very low, and it's indicates by the green healthbar becoming red.\n");
    fprintf(stream, "%s", "// The healthbar works on a value from 0 (dead) to 30 (full health).\n");
    fprintf(stream, "%s", "\n");
    fprintf(stream, "%s", "// Regenerating is for when a pet is being healed by their druid.\n");
    fprintf(stream, "%s", "\n");
    fprintf(stream, "%s", "// Each value must end with a ';', if not, it will fail to set the value correctly.\n");
    fprintf(stream, "%s", "\n");
    fprintf(stream, "%s", "// Use '/reload healthbar colours' in-game to instantly reload the settings from the file.\n");
    fprintf(stream, "%s", "\n");
    fprintf(stream, "%s", "// The endline of this file must be Classic Mac CR. Make sure it is this in your text editor, otherwise it won't work.\n");
    fprintf(stream, "%s", "\n");
    fprintf(stream, "%s", "\n");

    // Default settings
    fprintf(stream, "%s", "//*************************************************************************//\n");
    fprintf(stream, "%s", "// Default settings\n");
    fprintf(stream, "%s", "//*************************************************************************//\n");
    fprintf(stream, "%s", "HEALTH_TIPPING_POINT=5;\n");
    fprintf(stream, "%s", "\n");
    fprintf(stream, "%s", "DEFAULT_HEALTH_COLOUR_RED=0;\n");
    fprintf(stream, "%s", "DEFAULT_HEALTH_COLOUR_GREEN=65535;\n");
    fprintf(stream, "%s", "DEFAULT_HEALTH_COLOUR_BLUE=0;\n");
    fprintf(stream, "%s", "\n");
    fprintf(stream, "%s", "DEFAULT_DANGEROUS_HEALTH_COLOUR_RED=65535;\n");
    fprintf(stream, "%s", "DEFAULT_DANGEROUS_HEALTH_COLOUR_GREEN=0;\n");
    fprintf(stream, "%s", "DEFAULT_DANGEROUS_HEALTH_COLOUR_BLUE=0;\n");
    fprintf(stream, "%s", "\n");
    fprintf(stream, "%s", "DEFAULT_FESTERING_HEALTH_COLOUR_RED=65535;\n");
    fprintf(stream, "%s", "DEFAULT_FESTERING_HEALTH_COLOUR_GREEN=0;\n");
    fprintf(stream, "%s", "DEFAULT_FESTERING_HEALTH_COLOUR_BLUE=0;\n");
    fprintf(stream, "%s", "\n");
    fprintf(stream, "%s", "DEFAULT_POISONED_HEALTH_COLOUR_RED=65535;\n");
    fprintf(stream, "%s", "DEFAULT_POISONED_HEALTH_COLOUR_GREEN=0;\n");
    fprintf(stream, "%s", "DEFAULT_POISONED_HEALTH_COLOUR_BLUE=65535;\n");
    fprintf(stream, "%s", "\n");
    fprintf(stream, "%s", "DEFAULT_FESTERING_AND_POISONED_HEALTH_COLOUR_RED=32125;\n");
    fprintf(stream, "%s", "DEFAULT_FESTERING_AND_POISONED_HEALTH_COLOUR_GREEN=12850;\n");
    fprintf(stream, "%s", "DEFAULT_FESTERING_AND_POISONED_HEALTH_COLOUR_BLUE=0;\n");
    fprintf(stream, "%s", "\n");
    fprintf(stream, "%s", "DEFAULT_REGENERATING_HEALTH_COLOUR_RED=65535;\n");
    fprintf(stream, "%s", "DEFAULT_REGENERATING_HEALTH_COLOUR_GREEN=39578;\n");
    fprintf(stream, "%s", "DEFAULT_REGENERATING_HEALTH_COLOUR_BLUE=0;\n");
    fprintf(stream, "%s", "\n");
    fprintf(stream, "%s", "DEFAULT_STAMINA_COLOUR_RED=65278;\n");
    fprintf(stream, "%s", "DEFAULT_STAMINA_COLOUR_GREEN=64507;\n");
    fprintf(stream, "%s", "DEFAULT_STAMINA_COLOUR_BLUE=14392;\n");
    fprintf(stream, "%s", "\n");
    fprintf(stream, "%s", "DEFAULT_MAGIC_POINTS_COLOUR_RED=8481;\n");
    fprintf(stream, "%s", "DEFAULT_MAGIC_POINTS_COLOUR_GREEN=13621;\n");
    fprintf(stream, "%s", "DEFAULT_MAGIC_POINTS_COLOUR_BLUE=64507;\n");
    fprintf(stream, "%s", "\n");

    // Snow settings
    fprintf(stream, "%s", "//*************************************************************************//\n");
    fprintf(stream, "%s", "// Settings for SNOW TILES\n");
    fprintf(stream, "%s", "//*************************************************************************//\n");
    fprintf(stream, "%s", "SNOW_HEALTH_COLOUR_RED=0;\n");
    fprintf(stream, "%s", "SNOW_HEALTH_COLOUR_GREEN=65535;\n");
    fprintf(stream, "%s", "SNOW_HEALTH_COLOUR_BLUE=0;\n");
    fprintf(stream, "%s", "\n");
    fprintf(stream, "%s", "SNOW_DANGEROUS_HEALTH_COLOUR_RED=65535;\n");
    fprintf(stream, "%s", "SNOW_DANGEROUS_HEALTH_COLOUR_GREEN=0;\n");
    fprintf(stream, "%s", "SNOW_DANGEROUS_HEALTH_COLOUR_BLUE=0;\n");
    fprintf(stream, "%s", "\n");
    fprintf(stream, "%s", "SNOW_FESTERING_HEALTH_COLOUR_RED=65535;\n");
    fprintf(stream, "%s", "SNOW_FESTERING_HEALTH_COLOUR_GREEN=0;\n");
    fprintf(stream, "%s", "SNOW_FESTERING_HEALTH_COLOUR_BLUE=0;\n");
    fprintf(stream, "%s", "\n");
    fprintf(stream, "%s", "SNOW_POISONED_HEALTH_COLOUR_RED=65535;\n");
    fprintf(stream, "%s", "SNOW_POISONED_HEALTH_COLOUR_GREEN=0;\n");
    fprintf(stream, "%s", "SNOW_POISONED_HEALTH_COLOUR_BLUE=65535;\n");
    fprintf(stream, "%s", "\n");
    fprintf(stream, "%s", "SNOW_FESTERING_AND_POISONED_HEALTH_COLOUR_RED=32125;\n");
    fprintf(stream, "%s", "SNOW_FESTERING_AND_POISONED_HEALTH_COLOUR_GREEN=12850;\n");
    fprintf(stream, "%s", "SNOW_FESTERING_AND_POISONED_HEALTH_COLOUR_BLUE=0;\n");
    fprintf(stream, "%s", "\n");
    fprintf(stream, "%s", "SNOW_REGENERATING_HEALTH_COLOUR_RED=65535;\n");
    fprintf(stream, "%s", "SNOW_REGENERATING_HEALTH_COLOUR_GREEN=39578;\n");
    fprintf(stream, "%s", "SNOW_REGENERATING_HEALTH_COLOUR_BLUE=0;\n");
    fprintf(stream, "%s", "\n");
    fprintf(stream, "%s", "SNOW_STAMINA_COLOUR_RED=65278;\n");
    fprintf(stream, "%s", "SNOW_STAMINA_COLOUR_GREEN=64507;\n");
    fprintf(stream, "%s", "SNOW_STAMINA_COLOUR_BLUE=14392;\n");
    fprintf(stream, "%s", "\n");
    fprintf(stream, "%s", "SNOW_MAGIC_POINTS_COLOUR_RED=8481;\n");
    fprintf(stream, "%s", "SNOW_MAGIC_POINTS_COLOUR_GREEN=13621;\n");
    fprintf(stream, "%s", "SNOW_MAGIC_POINTS_COLOUR_BLUE=64507;\n");
    fprintf(stream, "%s", "\n");

    // Snow settings
    fprintf(stream, "%s", "//*************************************************************************//\n");
    fprintf(stream, "%s", "// Settings for SAND TILES\n");
    fprintf(stream, "%s", "//*************************************************************************//\n");
    fprintf(stream, "%s", "SAND_HEALTH_COLOUR_RED=0;\n");
    fprintf(stream, "%s", "SAND_HEALTH_COLOUR_GREEN=65535;\n");
    fprintf(stream, "%s", "SAND_HEALTH_COLOUR_BLUE=0;\n");
    fprintf(stream, "%s", "\n");
    fprintf(stream, "%s", "SAND_DANGEROUS_HEALTH_COLOUR_RED=65535;\n");
    fprintf(stream, "%s", "SAND_DANGEROUS_HEALTH_COLOUR_GREEN=0;\n");
    fprintf(stream, "%s", "SAND_DANGEROUS_HEALTH_COLOUR_BLUE=0;\n");
    fprintf(stream, "%s", "\n");
    fprintf(stream, "%s", "SAND_FESTERING_HEALTH_COLOUR_RED=65535;\n");
    fprintf(stream, "%s", "SAND_FESTERING_HEALTH_COLOUR_GREEN=0;\n");
    fprintf(stream, "%s", "SAND_FESTERING_HEALTH_COLOUR_BLUE=0;\n");
    fprintf(stream, "%s", "\n");
    fprintf(stream, "%s", "SAND_POISONED_HEALTH_COLOUR_RED=65535;\n");
    fprintf(stream, "%s", "SAND_POISONED_HEALTH_COLOUR_GREEN=0;\n");
    fprintf(stream, "%s", "SAND_POISONED_HEALTH_COLOUR_BLUE=65535;\n");
    fprintf(stream, "%s", "\n");
    fprintf(stream, "%s", "SAND_FESTERING_AND_POISONED_HEALTH_COLOUR_RED=32125;\n");
    fprintf(stream, "%s", "SAND_FESTERING_AND_POISONED_HEALTH_COLOUR_GREEN=12850;\n");
    fprintf(stream, "%s", "SAND_FESTERING_AND_POISONED_HEALTH_COLOUR_BLUE=0;\n");
    fprintf(stream, "%s", "\n");
    fprintf(stream, "%s", "SAND_REGENERATING_HEALTH_COLOUR_RED=65535;\n");
    fprintf(stream, "%s", "SAND_REGENERATING_HEALTH_COLOUR_GREEN=39578;\n");
    fprintf(stream, "%s", "SAND_REGENERATING_HEALTH_COLOUR_BLUE=0;\n");
    fprintf(stream, "%s", "\n");
    fprintf(stream, "%s", "SAND_STAMINA_COLOUR_RED=65278;\n");
    fprintf(stream, "%s", "SAND_STAMINA_COLOUR_GREEN=64507;\n");
    fprintf(stream, "%s", "SAND_STAMINA_COLOUR_BLUE=14392;\n");
    fprintf(stream, "%s", "\n");
    fprintf(stream, "%s", "SAND_MAGIC_POINTS_COLOUR_RED=8481;\n");
    fprintf(stream, "%s", "SAND_MAGIC_POINTS_COLOUR_GREEN=13621;\n");
    fprintf(stream, "%s", "SAND_MAGIC_POINTS_COLOUR_BLUE=64507;\n");
    fprintf(stream, "%s", "\n");

    // Close the stream
    fclose(stream);
}

void fi_SetDefaultHealthbarColourSettings()
{
    // Set defaults
    healthbarColourSettings.healthTippingPoint = 5;
    healthbarColourSettings.defaultHealthColour.red = 0;
    healthbarColourSettings.defaultHealthColour.green = 65535;
    healthbarColourSettings.defaultHealthColour.blue = 0;

    healthbarColourSettings.defaultDangerousHealthColour.red = 65535;
    healthbarColourSettings.defaultDangerousHealthColour.green = 0;
    healthbarColourSettings.defaultDangerousHealthColour.blue = 0;

    healthbarColourSettings.defaultFesteringHealthColour.red = 65535;
    healthbarColourSettings.defaultFesteringHealthColour.green = 0;
    healthbarColourSettings.defaultFesteringHealthColour.blue = 0;

    healthbarColourSettings.defaultPoisonedHealthColour.red = 65535;
    healthbarColourSettings.defaultPoisonedHealthColour.green = 0;
    healthbarColourSettings.defaultPoisonedHealthColour.blue = 65535;

    healthbarColourSettings.defaultRegeneratingHealthColour.red = 65535;
    healthbarColourSettings.defaultRegeneratingHealthColour.green = 39578;
    healthbarColourSettings.defaultRegeneratingHealthColour.blue = 0;

    healthbarColourSettings.defaultFesteringAndPoisonedHealthColour.red = 32125;
    healthbarColourSettings.defaultFesteringAndPoisonedHealthColour.green = 0;
    healthbarColourSettings.defaultFesteringAndPoisonedHealthColour.blue = 12850;

    healthbarColourSettings.defaultStaminaColour.red = 65278;
    healthbarColourSettings.defaultStaminaColour.green = 64507;
    healthbarColourSettings.defaultStaminaColour.blue = 14392;

    healthbarColourSettings.defaultMagicPointsColour.red = 8481;
    healthbarColourSettings.defaultMagicPointsColour.green = 13621;
    healthbarColourSettings.defaultMagicPointsColour.blue = 64507;

    // Set sand
    healthbarColourSettings.sandHealthColour.red = healthbarColourSettings.defaultHealthColour.red;
    healthbarColourSettings.sandHealthColour.green = healthbarColourSettings.defaultHealthColour.green;
    healthbarColourSettings.sandHealthColour.blue = healthbarColourSettings.defaultHealthColour.blue;
    healthbarColourSettings.sandDangerousHealthColour.red = healthbarColourSettings.defaultDangerousHealthColour.red;
    healthbarColourSettings.sandDangerousHealthColour.green = healthbarColourSettings.defaultDangerousHealthColour.green;
    healthbarColourSettings.sandDangerousHealthColour.blue = healthbarColourSettings.defaultDangerousHealthColour.blue;
    healthbarColourSettings.sandFesteringHealthColour.red = healthbarColourSettings.defaultFesteringHealthColour.red;
    healthbarColourSettings.sandFesteringHealthColour.green = healthbarColourSettings.defaultFesteringHealthColour.green;
    healthbarColourSettings.sandFesteringHealthColour.blue = healthbarColourSettings.defaultFesteringHealthColour.blue;
    healthbarColourSettings.sandPoisonedHealthColour.red = healthbarColourSettings.defaultPoisonedHealthColour.red;
    healthbarColourSettings.sandPoisonedHealthColour.green = healthbarColourSettings.defaultPoisonedHealthColour.green;
    healthbarColourSettings.sandPoisonedHealthColour.blue = healthbarColourSettings.defaultPoisonedHealthColour.blue;
    healthbarColourSettings.sandRegeneratingHealthColour.red = healthbarColourSettings.defaultRegeneratingHealthColour.red;
    healthbarColourSettings.sandRegeneratingHealthColour.green = healthbarColourSettings.defaultRegeneratingHealthColour.green;
    healthbarColourSettings.sandRegeneratingHealthColour.blue = healthbarColourSettings.defaultRegeneratingHealthColour.blue;
    healthbarColourSettings.sandFesteringAndPoisonedHealthColour.red = healthbarColourSettings.defaultFesteringAndPoisonedHealthColour.red;
    healthbarColourSettings.sandFesteringAndPoisonedHealthColour.green = healthbarColourSettings.defaultFesteringAndPoisonedHealthColour.green;
    healthbarColourSettings.sandFesteringAndPoisonedHealthColour.blue = healthbarColourSettings.defaultFesteringAndPoisonedHealthColour.blue;
    healthbarColourSettings.sandStaminaColour.red = healthbarColourSettings.defaultStaminaColour.red;
    healthbarColourSettings.sandStaminaColour.green = healthbarColourSettings.defaultStaminaColour.green;
    healthbarColourSettings.sandStaminaColour.blue = healthbarColourSettings.defaultStaminaColour.blue;
    healthbarColourSettings.sandMagicPointsColour.red = healthbarColourSettings.defaultMagicPointsColour.red;
    healthbarColourSettings.sandMagicPointsColour.green = healthbarColourSettings.defaultMagicPointsColour.green;
    healthbarColourSettings.sandMagicPointsColour.blue = healthbarColourSettings.defaultMagicPointsColour.blue;

    // Set snow
    healthbarColourSettings.snowHealthColour.red = healthbarColourSettings.defaultHealthColour.red;
    healthbarColourSettings.snowHealthColour.green = healthbarColourSettings.defaultHealthColour.green;
    healthbarColourSettings.snowHealthColour.blue = healthbarColourSettings.defaultHealthColour.blue;
    healthbarColourSettings.snowDangerousHealthColour.red = healthbarColourSettings.defaultDangerousHealthColour.red;
    healthbarColourSettings.snowDangerousHealthColour.green = healthbarColourSettings.defaultDangerousHealthColour.green;
    healthbarColourSettings.snowDangerousHealthColour.blue = healthbarColourSettings.defaultDangerousHealthColour.blue;
    healthbarColourSettings.snowFesteringHealthColour.red = healthbarColourSettings.defaultFesteringHealthColour.red;
    healthbarColourSettings.snowFesteringHealthColour.green = healthbarColourSettings.defaultFesteringHealthColour.green;
    healthbarColourSettings.snowFesteringHealthColour.blue = healthbarColourSettings.defaultFesteringHealthColour.blue;
    healthbarColourSettings.snowPoisonedHealthColour.red = healthbarColourSettings.defaultPoisonedHealthColour.red;
    healthbarColourSettings.snowPoisonedHealthColour.green = healthbarColourSettings.defaultPoisonedHealthColour.green;
    healthbarColourSettings.snowPoisonedHealthColour.blue = healthbarColourSettings.defaultPoisonedHealthColour.blue;
    healthbarColourSettings.snowRegeneratingHealthColour.red = healthbarColourSettings.defaultRegeneratingHealthColour.red;
    healthbarColourSettings.snowRegeneratingHealthColour.green = healthbarColourSettings.defaultRegeneratingHealthColour.green;
    healthbarColourSettings.snowRegeneratingHealthColour.blue = healthbarColourSettings.defaultRegeneratingHealthColour.blue;
    healthbarColourSettings.snowFesteringAndPoisonedHealthColour.red = healthbarColourSettings.defaultFesteringAndPoisonedHealthColour.red;
    healthbarColourSettings.snowFesteringAndPoisonedHealthColour.green = healthbarColourSettings.defaultFesteringAndPoisonedHealthColour.green;
    healthbarColourSettings.snowFesteringAndPoisonedHealthColour.blue = healthbarColourSettings.defaultFesteringAndPoisonedHealthColour.blue;
    healthbarColourSettings.snowStaminaColour.red = healthbarColourSettings.defaultStaminaColour.red;
    healthbarColourSettings.snowStaminaColour.green = healthbarColourSettings.defaultStaminaColour.green;
    healthbarColourSettings.snowStaminaColour.blue = healthbarColourSettings.defaultStaminaColour.blue;
    healthbarColourSettings.snowMagicPointsColour.red = healthbarColourSettings.defaultMagicPointsColour.red;
    healthbarColourSettings.snowMagicPointsColour.green = healthbarColourSettings.defaultMagicPointsColour.green;
    healthbarColourSettings.snowMagicPointsColour.blue = healthbarColourSettings.defaultMagicPointsColour.blue;
}

HealthbarColourSettingResponse fi_ReadHealthbarSettingFromLine(char line[kStringLength])
{
    // Initialise values
    HealthbarColourSettingResponse response;
    char settingName[kStringLength];
    char settingValue[kStringLength];
    int i = 0;
    int settingNameIndex = 0;
    int settingValueIndex = 0;
    SInt32 value;
    TBoolean foundEqualSign = false;
    TBoolean readingNumberCompleted = false;

    // Set default response value
    response.skip = true;
    strcpy(response.setting, "");
    response.value = -1;

    strcpy(settingName, "");
    strcpy(settingValue, "");

    // Loop over the individual characters of the line
    for (i = 0; i < strlen(line); i++)
    {
        if (foundEqualSign == true)
        {
            if (readingNumberCompleted == true)
            {
                continue;
            }

            if (line[i] == ';')
            {
                readingNumberCompleted = true;
            }
            else if (line[i] != ' ')
            {
                settingValue[settingValueIndex] = line[i];
                settingValue[settingValueIndex + 1] = '\0';
                settingValueIndex++;
            }
        }
        else
        {
            if (line[i] != ' ')
            {
                settingName[settingNameIndex] = line[i];
                settingName[settingNameIndex + 1] = '\0';
                settingNameIndex++;

                if (line[i] == '=')
                {
                    foundEqualSign = true;
                }
            }
        }
    }

    // Verify if all the properties have been found
    if (foundEqualSign == false || readingNumberCompleted == false || strcmp(settingValue, "") == 0)
    {
        return response;
    }

    // Update the values
    response.skip = false;
    strcpy(response.setting, settingName);
    tb_StringToNum(settingValue, &value);
    response.value = (int)value;

    return response;
}
#endif

//********************************************************************************/
//* Load the lightign areas
//********************************************************************************/
void fi_LoadLightingAreas()
{
#ifdef _SERVER
    // Define properties
    int start, i, j, index;
    SInt32 left, top, right, bottom, type;
    FILE *stream;
    char line[kStringLength];
    char sLeft[kStringLength];
    char sTop[kStringLength];
    char sRight[kStringLength];
    char sBottom[kStringLength];
    char sType[kStringLength];

    char text[kStringLength];
    char temp[kStringLength];
    char filename[kStringLength];

    index = 0;

    // Reset lighting areas
    for (i = 0; i < kMaxLightingAreas; i++)
    {
        lightingAreas[i].left = 0;
        lightingAreas[i].top = 0;
        lightingAreas[i].right = 0;
        lightingAreas[i].bottom = 0;
        lightingAreas[i].type = kLightingAreaNone;
    }

    // Open stream
    strcpy(filename, APP_PATH);
    strcat(filename, "Lighting Areas");
    stream = fopen(filename, "r");
    if (stream == NULL)
    {
        fi_WriteToErrorLog("Failed to open the Lighting Areas file.");
        return;
    }

    // Read the file
    while (!feof(stream))
    {
        // Read a line
        if (!fgets(line, kStringLength, stream))
        {
            fclose(stream);
            return;
        }

        // Verify if it starts with a '//'
        if (strstr(line, "//"))
        {
            continue;
        }

        // Verify if it starts with '#lightingArea('
        if (!strstr(line, "#lightingArea("))
        {
            continue;
        }

        // Find start position
        start = 0;
        for (i = 0; i < strlen(line); i++)
        {
            if (line[i] == '(')
            {
                start = i + 1;
                break;
            }
        }

        // Initialise properties
        left = 0;
        top = 0;
        right = 0;
        bottom = 0;
        type = 0;

        strcpy(sLeft, "");
        strcpy(sTop, "");
        strcpy(sRight, "");
        strcpy(sBottom, "");
        strcpy(sType, "");

        // Get left
        if (start < 0 && start >= strlen(line))
        {
            continue;
        }

        j = 0;
        for (i = start; i < strlen(line); i++)
        {
            start++;
            if (line[i] == ',')
            {
                break;
            }

            sLeft[j] = line[i];
            sLeft[j + 1] = '\0';
            j++;
        }

        // Get top
        if (start < 0 && start >= strlen(line))
        {
            continue;
        }

        j = 0;
        for (i = start; i < strlen(line); i++)
        {
            start++;
            if (line[i] == ',')
            {
                break;
            }

            sTop[j] = line[i];
            sTop[j + 1] = '\0';
            j++;
        }

        // Get right
        if (start < 0 && start >= strlen(line))
        {
            continue;
        }

        j = 0;
        for (i = start; i < strlen(line); i++)
        {
            start++;
            if (line[i] == ',')
            {
                break;
            }

            sRight[j] = line[i];
            sRight[j + 1] = '\0';
            j++;
        }

        // Get bottom
        if (start < 0 && start >= strlen(line))
        {
            continue;
        }

        j = 0;
        for (i = start; i < strlen(line); i++)
        {
            start++;
            if (line[i] == ',')
            {
                break;
            }

            sBottom[j] = line[i];
            sBottom[j + 1] = '\0';
            j++;
        }

        // Get type
        if (start < 0 && start >= strlen(line))
        {
            continue;
        }

        j = 0;
        for (i = start; i < strlen(line); i++)
        {
            start++;
            if (line[i] == ')')
            {
                break;
            }

            sType[j] = line[i];
            sType[j + 1] = '\0';
            j++;
        }

        // Convert strings to numbers
        tb_StringToNum(sLeft, &left);
        tb_StringToNum(sTop, &top);
        tb_StringToNum(sRight, &right);
        tb_StringToNum(sBottom, &bottom);
        tb_StringToNum(sType, &type);

        // Verify boundaries
        if (left <= 0 || left >= kMapWidth)
        {
            continue;
        }

        if (top <= 0 || top >= kMapHeight)
        {
            continue;
        }

        if (right <= 0 || right >= kMapWidth)
        {
            continue;
        }

        if (bottom <= 0 || bottom >= kMapWidth)
        {
            continue;
        }

        if (type < 1 || type > kMaxLightingType)
        {
            continue;
        }

        // Set properties
        lightingAreas[index].left = (int)left;
        lightingAreas[index].top = (int)top;
        lightingAreas[index].right = (int)right;
        lightingAreas[index].bottom = (int)bottom;
        lightingAreas[index].type = (int)type;

        // Increment the index
        index++;
    }

    amountOfLightingAreas = index;
    fclose(stream);
#endif
}

#ifdef __cplusplus
}
#endif
