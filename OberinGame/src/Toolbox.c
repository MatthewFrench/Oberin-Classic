// SDL3 must be included before OpenPlay to avoid macro conflicts
#include <SDL3/SDL.h>

#include "OpenPlay.h"
#include "Toolbox.h"
#include "Keys.h"
#include "Remap.h"
// #include <InternetConfig.h>

#include "Items.h"
#include "Globals.h"
#include "FileIO.h"
#include "FXRuntimeContext.h"
#include "OberinFXHelpers.h"
#include "md5.h"
#include "MissingFunctionality.h"
#include "RuntimePaths.h"
#include <time.h>

#ifdef __cplusplus
extern "C" {
#endif

#if defined(__APPLE__)
static int tb_GetNativePrefsFilePath(char* outPath, size_t outPathSize)
{
    if (outPath == NULL || outPathSize == 0)
    {
        return -1;
    }

    char prefDir[PATH_MAX];
    if (!rp_GetPreferencesDirectory(prefDir, sizeof(prefDir)))
    {
        return -1;
    }

    const int written = snprintf(outPath, outPathSize, "%s/%s", prefDir, PrefsName);
    if (written < 0 || (size_t)written >= outPathSize)
    {
        return -1;
    }

    return 0;
}

static int tb_GetNativePrefsDirectorySpec(FSSpec* outSpec)
{
    char prefDir[PATH_MAX];
    OSErr error;

    if (outSpec == NULL)
    {
        return -1;
    }

    if (!rp_GetPreferencesDirectory(prefDir, sizeof(prefDir)))
    {
        return -1;
    }

    error = FSMakeFSSpec(0, 0, prefDir, outSpec);
    if (error != noErr)
    {
        return -1;
    }

    return 0;
}

static int tb_OpenNativePrefsFile(bool forWrite)
{
    char prefsPath[PATH_MAX];
    FSSpec spec;
    FILE* seedFile = NULL;
    OSErr error;

    if (tb_GetNativePrefsFilePath(prefsPath, sizeof(prefsPath)) != 0)
    {
        return -1;
    }

    if (forWrite)
    {
        // Create the prefs file if it does not exist, but do not truncate an
        // existing file before the higher-level rewrite succeeds.
        seedFile = fopen(prefsPath, "ab");
        if (seedFile == NULL)
        {
            return -1;
        }
        fclose(seedFile);
        seedFile = NULL;
    }

    error = FSMakeFSSpec(0, 0, prefsPath, &spec);
    if (error != noErr)
    {
        return -1;
    }

    error = FSpOpenDF(&spec, forWrite ? fsRdWrShPerm : fsRdPerm, &refNum);
    if (error != noErr)
    {
        return -1;
    }

    return 0;
}
#endif

//---------------------------------------------------------------------------
extern WindowPtr Window;
extern ModalFilterUPP myGenericFilter;
extern UniversalProcPtr mySplashFilter;

TRect screenBounds;

TBitmap fxBuffer;
TBitmap filterBuffer;
TBitmap scratchBMP;

GWorldPtr gw[MaxGWorlds];
TBoolean gwFree[MaxGWorlds];
TRect gwRect[MaxGWorlds];
RGBColor gwForeColor[MaxGWorlds];
RGBColor gwBackColor[MaxGWorlds];

PixMapHandle gwPixMapHdl[MaxGWorlds];
Ptr gwBaseAddress[MaxGWorlds];
UInt16 gwRowBytes[MaxGWorlds];

MenuHandle theMenus[10];
TBoolean MenuFree[10];

WindowPtr win[MaxWindows];
TBoolean winFree[MaxWindows];
TRect winRect[MaxWindows];
RGBColor winForeColor[MaxGWorlds];
RGBColor winBackColor[MaxGWorlds];

RgnHandle tbRgn[MaxRegions];
TBoolean RgnFree[MaxRegions + 1];

RGBColor myWhite;
RGBColor myBlack;
RGBColor myRed;
RGBColor myGray;

CCrsrHandle cur[MaxCursors];
// Cached 'crsr' resource IDs (0 means unused slot). IDs currently fit in uint8.
TBoolean curID[MaxCursors];

PicHandle PHandle;
CGrafPtr tbsavedPort;
GDHandle tbsavedDevice;
// StandardFileReply currentFile;
short refNum;
TBoolean tb_SoundOn;
int FileCheck;

short AppRefNum;
FSSpec AppFSSpec;

// TPPrPort printPort;
short printerStartPage;
short printeRendPage;
long pageNumber;
Boolean doneReport;
short printerErrNum;
// THPrint hAppPrintRec;
// THPrint hDocPrintRec;
// TPrStatus printStatus;
CGrafPtr prSavedPort;
GDHandle prSavedDevice;
// EventHandlerUPP  PrintProgressEventUPP;
short progressWindowNum;
TBoolean printerRecInitialized;

short restoreOldVRefNum;
long restoreOldDirID;
TBoolean restoreValid;

short tbCurrentvRefNum;
long tbCurrentDirID;
int tbFileType;

short previousCursor = -1;

extern void gr_AddText(char newLine[kStringLength], TBoolean systemMessage, TBoolean log);
extern void GetKeyEvents(void);

extern TBoolean playerDead;
extern Boolean applicationSuspended;
extern TBoolean usingX;
extern TBoolean backgroundnotification;

extern TBoolean tt;

int localLightingAreaType;
#ifdef _SERVER
int amountOfLightingAreas;
LightingArea lightingAreas[kMaxLightingAreas];
#endif

TBoolean tb_ConvertToPxt(char *inStr, char *outStr)
{
    PicHandle thePict;
    FSSpec PictFSSpec;
    FSSpec xPictFSSpec;
    long dataLength;
    Str255 name = {0}; // Initialize to prevent crashes from garbage length byte
    Str255 outputName = {0}; // Initialize to prevent crashes from garbage length byte
    long theDirID;
    TBoolean isDirectory;

    tb_CtoPStr255(inStr, (unsigned char *)name);

    Error = GetDirectoryID(AppFSSpec.vRefNum, AppFSSpec.parID, (const char *)"Oberin Graphics", &theDirID, &isDirectory);
    Error = FSMakeFSSpec(AppFSSpec.vRefNum, theDirID, name, &PictFSSpec);
    Error = FSpOpenDF(&PictFSSpec, fsRdPerm, &refNum);
    Error = GetEOF(refNum, &dataLength);

    Error = SetFPos(refNum, fsFromStart, 512);
    dataLength = dataLength - 512;

    thePict = (PicHandle)NewHandle(dataLength);

    if (thePict != nil)
    {
        HLock((Handle)thePict);
        Error = FSRead(refNum, &dataLength, (Ptr)*thePict);

        HUnlock((Handle)thePict);
        Error = FSClose(refNum);

        (**(thePict)).picFrame.left = (**(thePict)).picFrame.right;
        (**(thePict)).picFrame.top = (**(thePict)).picFrame.bottom;

        tb_CtoPStr255(outStr, (unsigned char *)outputName);

        Error = GetDirectoryID(AppFSSpec.vRefNum, AppFSSpec.parID, (const char *)"Oberin Graphics", &theDirID, &isDirectory);
        Error = FSMakeFSSpec(AppFSSpec.vRefNum, theDirID, outputName, &xPictFSSpec);
        Error = FSpDelete(&xPictFSSpec);
        Error = FSpCreate(&xPictFSSpec, Creator, FileType, smSystemScript);
        Error = FSpOpenDF(&xPictFSSpec, fsRdWrPerm, &refNum);
        Error = FSWrite(refNum, &dataLength, (Ptr)*thePict);
        Error = FSClose(refNum);
        KillPicture(thePict);

        return true;
    }
    else
    {
        return false;
    }
}

TBoolean tb_ConvertToPct(char *inStr, char *outStr)
{
    PicHandle thePict;
    FSSpec PictFSSpec;
    FSSpec xPictFSSpec;
    long dataLength;
    Str255 name = {0}; // Initialize to prevent crashes from garbage length byte
    Str255 outputName = {0}; // Initialize to prevent crashes from garbage length byte
    long theDirID;
    TBoolean isDirectory;

    tb_CtoPStr255(inStr, (unsigned char *)name);

    Error = GetDirectoryID(AppFSSpec.vRefNum, AppFSSpec.parID, (const char *)"Oberin Graphics", &theDirID, &isDirectory);
    Error = FSMakeFSSpec(AppFSSpec.vRefNum, theDirID, name, &PictFSSpec);
    Error = FSpOpenDF(&PictFSSpec, fsRdPerm, &refNum);
    Error = GetEOF(refNum, &dataLength);

    thePict = (PicHandle)NewHandle(dataLength);

    if (thePict != nil)
    {
        HLock((Handle)thePict);
        Error = FSRead(refNum, &dataLength, (Ptr)*thePict);

        HUnlock((Handle)thePict);
        Error = FSClose(refNum);

        (**(thePict)).picFrame.left = 0;
        (**(thePict)).picFrame.top = 0;

        tb_CtoPStr255(outStr, (unsigned char *)outputName);

        Error = GetDirectoryID(AppFSSpec.vRefNum, AppFSSpec.parID, (const char *)"Oberin Graphics", &theDirID, &isDirectory);
        Error = FSMakeFSSpec(AppFSSpec.vRefNum, theDirID, outputName, &xPictFSSpec);
        Error = FSpDelete(&xPictFSSpec);
        Error = FSpCreate(&xPictFSSpec, Creator, FileType, smSystemScript);
        Error = FSpOpenDF(&xPictFSSpec, fsRdWrPerm, &refNum);
        Error = FSWrite(refNum, &dataLength, (Ptr)*thePict);
        Error = FSClose(refNum);
        KillPicture(thePict);

        return true;
    }
    else
    {
        return false;
    }
}

TBoolean tb_ConvertPicture(char *inStr, char *outStr)
{
    PicHandle thePict;
    FSSpec PictFSSpec;
    FSSpec xPictFSSpec;
    long dataLength;
    Str255 name = {0}; // Initialize to prevent crashes from garbage length byte
    Str255 outputName = {0}; // Initialize to prevent crashes from garbage length byte
    long theDirID;
    TBoolean isDirectory;

    tb_CtoPStr255(inStr, (unsigned char *)name);

    Error = GetDirectoryID(AppFSSpec.vRefNum, AppFSSpec.parID, (const char *)"Oberin Graphics", &theDirID, &isDirectory);
    Error = FSMakeFSSpec(AppFSSpec.vRefNum, theDirID, name, &PictFSSpec);
    Error = FSpOpenDF(&PictFSSpec, fsRdPerm, &refNum);
    Error = GetEOF(refNum, &dataLength);

    Error = SetFPos(refNum, fsFromStart, 512);
    dataLength = dataLength - 512;

    thePict = (PicHandle)NewHandle(dataLength);

    if (thePict != nil)
    {
        HLock((Handle)thePict);
        Error = FSRead(refNum, &dataLength, (Ptr)*thePict);

        HUnlock((Handle)thePict);
        Error = FSClose(refNum);

        (**(thePict)).picFrame.left = 0;
        (**(thePict)).picFrame.top = 0;

        (**(thePict)).picFrame.left = (**(thePict)).picFrame.right;
        (**(thePict)).picFrame.top = (**(thePict)).picFrame.bottom;

        tb_CtoPStr255(outStr, (unsigned char *)outputName);

        Error = GetDirectoryID(AppFSSpec.vRefNum, AppFSSpec.parID,
                               (const char *)"Oberin Graphics", &theDirID, &isDirectory);

        Error = GetDirectoryID(AppFSSpec.vRefNum, AppFSSpec.parID, (const char *)"Oberin Graphics", &theDirID, &isDirectory);
        FSMakeFSSpec(AppFSSpec.vRefNum, theDirID, outputName, &xPictFSSpec);
        Error = FSpDelete(&xPictFSSpec);
        Error = FSpCreate(&xPictFSSpec, Creator, FileType, smSystemScript);
        Error = FSpOpenDF(&xPictFSSpec, fsRdWrPerm, &refNum);
        Error = FSWrite(refNum, &dataLength, (Ptr)*thePict);
        Error = FSClose(refNum);
        KillPicture(thePict);

        return true;
    }
    else
    {
        return false;
    }
}

TBoolean tb_ConvertPictureBack(char *inStr, char *outStr)
{
    // Initialise variables
    PicHandle thePict;
    FSSpec PictFSSpec;
    FSSpec xPictFSSpec;
    char cname[kStringLength];
    long dataLength;
    Str255 name = {0}; // Initialize to prevent crashes from garbage length byte
    Str255 outputName = {0}; // Initialize to prevent crashes from garbage length byte
    long theDirID;
    TBoolean isDirectory;

    // Test variables
    char text[kStringLength];
    char temp[kStringLength];

    // Convert the name
    tb_CtoPStr255(inStr, (unsigned char *)name);

    // Get the picture
    Error = GetDirectoryID(AppFSSpec.vRefNum, AppFSSpec.parID, (const char *)"Oberin Graphics", &theDirID, &isDirectory);
    Error = FSMakeFSSpec(AppFSSpec.vRefNum, theDirID, name, &PictFSSpec);
    Error = FSpOpenDF(&PictFSSpec, fsRdPerm, &refNum);
    Error = GetEOF(refNum, &dataLength);

    // Get the handle
    thePict = (PicHandle)NewHandle(dataLength);
    if (thePict == nil)
    {
        fi_WriteToDebuggerLog("Failed to get a new handle");
        return false;
    }

    // Lock and unlock
    HLock((Handle)thePict);
    Error = FSRead(refNum, &dataLength, (Ptr)*thePict);

    HUnlock((Handle)thePict);
    Error = FSClose(refNum);

    // Set new positions
    // (**(thePict)).picFrame.left = 0;
    // (**(thePict)).picFrame.top = 0;
    (**(thePict)).picFrame.right = (**(thePict)).picFrame.left;
    (**(thePict)).picFrame.bottom = (**(thePict)).picFrame.top;

    dataLength = dataLength + 512;

    // Output string
    tb_CtoPStr255(outStr, (unsigned char *)outputName);

    // Get the picture
    Error = GetDirectoryID(AppFSSpec.vRefNum, AppFSSpec.parID, (const char *)"Oberin Graphics", &theDirID, &isDirectory);
    Error = FSMakeFSSpec(AppFSSpec.vRefNum, theDirID, outputName, &xPictFSSpec);
    Error = FSpDelete(&xPictFSSpec);
    Error = FSpCreate(&xPictFSSpec, Creator, FileType, smSystemScript);
    Error = FSpOpenDF(&xPictFSSpec, fsRdWrPerm, &refNum);
    Error = FSWrite(refNum, &dataLength, (Ptr)*thePict);
    Error = FSClose(refNum);
    KillPicture(thePict);

    return true;
}

// ----------------------------------------------------------------- //
// int RC(int value, int range)
// ----------------------------------------------------------------- //

//{

// if (value>=range)
// {
// fi_WriteToErrorLog("Out of Range.");
// }

// return (value);

//}

// ----------------------------------------------------------------- //
void tb_InitializeFilter(pTFilter filter)
// ----------------------------------------------------------------- //
{
    int i, j;

    for (i = 0; i < 5; i++)
    {
        for (j = 0; j < 5; j++)
        {
            filter->C[i][j] = 0;
        }
    }

    filter->D = 1;

    filter->B = 0;
    filter->r = true;
    filter->g = true;
    filter->b = true;

    filter->rand = false;
    filter->min = 0;
    filter->max = 0;
}

/*******************************************************************
Add this function to your filters file
*******************************************************************/

// This is an optimized version of f_blur specifically written
// to help speed up the blur effect used in lightning special effect
void f_QuickBlur(int bitmap, TRect *rect)
{

    TFilter filter;
    int r, c;

    tb_InitializeFilter(&filter);

    for (r = 0; r < 5; r++)
        for (c = 0; c < 5; c++)
            filter.C[r][c] = 1;

    filter.D = 25;

    filter.B = 0;

    tb_QuickApplyFilter(bitmap, rect, &filter);
}

// ----------------------------------------------------------------- //
/*  This function is very similar to tb_RenderLightSource except that
    you can control the color bias, i.e., you can specify the dominant
    color component red, green or blue.

    A "clr" value of 0 emphaizes red, 1 green and 2 blue.

    "level" controls the maximum randomly selected intensity.
*/

// ----------------------------------------------------------------- //
void tb_RenderColoredLightSource(int bitmap, int x, int y, int radius, int clr, int level, int gameTime)
// ----------------------------------------------------------------- //

{
    UInt32 *myPixelPtr = nil;
    unsigned int r = 0;
    unsigned int g = 0;
    unsigned int b = 0;
    int xi;
    int yi;
    float rn;
    float d;
    float intensity;
    long maxDistance;
    float falloff1;
    float falloff2;
    float falloff3;
    TRect gwRect;

    if (fxrt_GetInDungeonFlag())
        gameTime = 1;

    if (fxrt_GetNightVisionFlag() || fxrt_GetDarknessFlag())
        gameTime = 0;

    if ((bitmap < 0) || (bitmap >= MaxGWorlds)) // mod 8/4
    {
        fi_WriteToErrorLog("tb_RenderColoredLightSource BMP out of range");
        return;
    }

    if (gwFree[bitmap]) // mod 8/4
    {
        fi_WriteToErrorLog("tb_RenderColoredLightSource BMP free");
        return;
    }

    tb_GetBitmapRect(bitmap, &gwRect);

    intensity = (float)tb_Rnd(1, level) / 100;
    maxDistance = radius * radius;
    falloff1 = maxDistance * 0.375;
    falloff2 = maxDistance * 0.625;
    falloff3 = maxDistance * 0.875;

    for (xi = (x - radius); xi < (x + radius); xi++)
        for (yi = (y - radius); yi < (y + radius); yi++)
        {
            // if out of bounds then skip
            if (xi <= gwRect.left)
                continue;

            if (xi >= gwRect.right)
                continue;

            if (yi <= gwRect.top)
                continue;

            if (yi >= gwRect.bottom)
                continue;

            // calculate brightness
            d = ((x - xi) * (x - xi)) + ((y - yi) * (y - yi));

            if (d > maxDistance)
                continue;

            if ((gameTime == 1) || (gameTime == 2) || (gameTime == 3))
            {
                rn = (0.965 + (1 / (d / radius)) + intensity) * 1.8;

                if (rn > 2.5)
                    rn = 2.5;

                if (d > falloff1)
                    rn = rn * 0.9;

                if (d > falloff2)
                    rn = rn * 0.75;

                if (d > falloff3)
                    rn = rn * 0.65;

                if (rn < 1)
                    rn = 1;
            }
            else
            {
                rn = 0.965 + (1 / (d / radius)) + intensity;

                if (rn > 1.5)
                    rn = 1.5;

                if (d > falloff1)
                    rn = rn * 0.9;

                if (d > falloff2)
                    rn = rn * 0.9;

                if (d > falloff3)
                    rn = rn * 0.9;

                if (rn < 1)
                    rn = 1;
            }

            // Get current pixel in ARGB32 format (4 bytes per pixel)
            myPixelPtr = (UInt32 *)(gwBaseAddress[bitmap] + (yi * gwRowBytes[bitmap]) + (xi * 4));
            UInt32 pixel = *myPixelPtr;

            // Extract 8-bit color channels from ARGB32 (0xAARRGGBB format)
            r = (pixel >> 16) & 0xFF;  // Red channel: bits 23-16
            g = (pixel >> 8) & 0xFF;   // Green channel: bits 15-8
            b = pixel & 0xFF;          // Blue channel: bits 7-0

            // increase brightness of each component with emphasis on desired RGB comp.

            if (clr == 0)
            {
                r = r * (0.3 + rn);
                g = g * (rn);
                b = b * (rn);

                if (r > 255)
                    r = 255;

                if (g > (0.9 * 255))
                    g = (0.9 * 255);

                if (b > (0.9 * 255))
                    b = (0.9 * 255);
            }
            else if (clr == 1)
            {
                r = r * (rn);
                g = g * (0.3 + rn);
                b = b * (rn);

                if (r > (0.9 * 255))
                    r = (0.9 * 255);

                if (g > 255)
                    g = 255;

                if (b > (0.9 * 255))
                    b = (0.9 * 255);
            }
            else
            {
                r = r * (rn);
                g = g * (rn);
                b = b * (0.3 + rn);

                if (r > (0.9 * 255))
                    r = (0.9 * 255);

                if (g > (0.9 * 255))
                    g = (0.9 * 255);

                if (b > 255)
                    b = 255;
            }

            // Pack ARGB32: Alpha=0xFF (opaque), RGB in 8-bit channels
            *myPixelPtr = 0xFF000000 | (r << 16) | (g << 8) | b;
        }
}

static int tb_LightningRound(double value)
{
    // Use an explicit biased rounding rule so tiny libm/arch floating-point
    // differences do not send edge values to opposite integer pixels.
    if (value >= 0.0)
    {
        return (int)(value + 0.500001);
    }
    return (int)(value - 0.500001);
}

static unsigned int tb_BlendLightningChannel(unsigned int destination, unsigned int source)
{
    // Integer-only channel boost keeps lightning compositing deterministic
    // across architectures and runtime math library implementations.
    const unsigned int boosted = (source + ((source * source + 32767u) / 65535u)) / 2u;
    return oberin_ClampToMacRgb16(destination + boosted);
}

static int tb_IsLightningTraceEnabled(void)
{
    static int initialized = 0;
    static int enabled = 0;

    if (!initialized)
    {
        const char *value = getenv("OBERIN_LIGHTNING_TRACE");
        enabled = (value != NULL) && (value[0] != '\0') &&
                  (!strcmp(value, "1") || !strcmp(value, "true") || !strcmp(value, "TRUE") || !strcmp(value, "yes") || !strcmp(value, "YES"));
        initialized = 1;
    }

    return enabled;
}

static int tb_GetLightningTraceMaxCalls(void)
{
    static int initialized = 0;
    static int maxCalls = 0;

    if (!initialized)
    {
        const char *value = getenv("OBERIN_LIGHTNING_TRACE_MAX_CALLS");
        if (value != NULL && value[0] != '\0')
        {
            maxCalls = atoi(value);
            if (maxCalls < 0)
                maxCalls = 0;
        }
        initialized = 1;
    }

    return maxCalls;
}

// ----------------------------------------------------------------- //
/*
    This function Renders a lightning bolt.

    x1,y1:  the starting coordinates
    x2,y2:  the }ing coordinates
    r,g,b:  the color components
    thk:    line thickness
    blur:   true if the bolt is to be blurred, false if not (it looks better
            blurred but is slower to draw)
*/

// ----------------------------------------------------------------- //
void tb_RenderLightning(int bitmap, int x1, int y1, int x2, int y2, unsigned int r, unsigned int g, unsigned int b, int thk, TBoolean blur)
// ----------------------------------------------------------------- //
// r: 65 535
// g: 40 000
// g: 40 000
{
#define _NUMSEGMENTS 20
#define _NUMBRANCHES 2
#define _MAXXOFFSET 10
#define _MAXYOFFSET 10

    typedef struct TFPointTag
    {
        float x;
        float y;
    } TFPoint;

    double fee;
    double angle;
    double length;
    // char debug[255];
    TFPoint EndPoints[_NUMSEGMENTS];
    TFPoint Branch[_NUMBRANCHES];
    double c, s;
    double x, y;
    int i, j;
    int m;
    double lg;

    // double   slope;
    // double   icept;
    unsigned int r2 = 0, g2 = 0, b2 = 0;
    TRect brect;
    // TBitmap  buf;
    int w, h;
    int xOffset, yOffset;
    int doTrace = 0;
    static unsigned int sLightningCallCount = 0;

    xOffset = _MAXXOFFSET + thk / 2;
    yOffset = _MAXYOFFSET + thk / 2;
    sLightningCallCount++;

    w = abs(x2 - x1) + 2 * xOffset;
    h = abs(y2 - y1) + 2 * yOffset;

    if (w > 560)
        w = 560;

    if (h > 560)
        h = 560;

    tb_SetRect(&brect, 0, 0, w, h);

    tb_SetForeColor(fxBuffer, 0, 0, 0);
    tb_PaintRect(fxBuffer, &brect);

    // first get the line angle (ccw, 0 right, 90 up, 180 left, 270 down)
    if (y2 == y1 && x2 > x1)
    {
        fee = 0;
        angle = 0;
    }
    else if (y2 == y1 && x2 < x1)
    {
        fee = 180;
        angle = 180;
    }
    else if (x2 == x1 && y2 < y1)
    {
        fee = 90;
        angle = 90;
    }
    else if (x2 == x1 && y2 > y1)
    {
        fee = 270;
        angle = 270;
    }
    else if (x2 > x1 && y2 < y1)
    {
        fee = atan((double)(y1 - y2) / (double)(x2 - x1)) * 180 / tbPI;
        angle = fee;
    }
    else if (x2 > x1 && y2 > y1)
    {
        fee = atan((double)(y2 - y1) / (double)(x2 - x1)) * 180 / tbPI;
        angle = 360 - fee;
    }
    else if (x2 < x1 && y2 > y1)
    {
        fee = atan((double)(y2 - y1) / (double)(x1 - x2)) * 180 / tbPI;
        angle = 180 + fee;
    }
    else if (x2 < x1 && y2 < y1)
    {
        fee = atan((double)(y1 - y2) / (double)(x1 - x2)) * 180 / tbPI;
        angle = 180 - fee;
    }
    else
    {
        fee = 0;
        angle = 0;
    }

    // next, get the length of the line
    length = sqrt((x2 - x1) * (x2 - x1) + (y2 - y1) * (y2 - y1));

    lg = length / (_NUMSEGMENTS - 1);

    // next, set the initial, unrotated, coordinates of the
    // } points of each line segment
    for (i = 0; i < _NUMSEGMENTS; i++)
    {
        if (tb_Rnd(0, 1) == 0)
            m = -1;
        else
            m = 1;

        EndPoints[i].x = i * (lg);
        EndPoints[i].y = (m * tb_Rnd(0, _MAXYOFFSET));
    }

    EndPoints[0].y = 0;
    EndPoints[_NUMSEGMENTS - 1].y = 0;

    for (i = 0; i < _NUMBRANCHES; i++)
    {
        m = tb_Rnd(0, _NUMSEGMENTS - 1);
        Branch[i].x = EndPoints[m].x;
        Branch[i].y = EndPoints[m].y;
    }

    for (i = 1; i < _NUMBRANCHES; i += 2)
    {
        Branch[i].x = Branch[i - 1].x + tb_Rnd(0, _MAXXOFFSET);

        if (tb_Rnd(0, 1) == 0)
            m = -1;
        else
            m = 1;

        Branch[i].y = Branch[i - 1].y + (m * tb_Rnd(0, _MAXYOFFSET));
    }

    c = cos(angle * tbPI / 180.0f);
    s = sin(angle * tbPI / 180.0f);

    if (tb_IsLightningTraceEnabled())
    {
        const int maxCalls = tb_GetLightningTraceMaxCalls();
        doTrace = (maxCalls <= 0) || ((int)sLightningCallCount <= maxCalls);
    }

    for (i = 0; i < _NUMSEGMENTS; i++)
    {
        x = EndPoints[i].x;
        y = EndPoints[i].y;

        if ((x2 >= x1) && (y2 >= y1))
        {
            EndPoints[i].x = xOffset + (c * x + s * y);
            EndPoints[i].y = yOffset + (-s * x + c * y);
        }
        else if ((x2 >= x1) && (y2 <= y1))
        {
            EndPoints[i].x = xOffset + (c * x + s * y);
            EndPoints[i].y = h - yOffset + (-s * x + c * y);
        }
        else if ((x2 <= x1) && (y2 >= y1))
        {
            EndPoints[i].x = w - xOffset + (c * x + s * y);
            EndPoints[i].y = yOffset + (-s * x + c * y);
        }
        else if ((x2 <= x1) && (y2 <= y1))
        {
            EndPoints[i].x = w - xOffset + (c * x + s * y);
            EndPoints[i].y = h - yOffset + (-s * x + c * y);
        }
    }

    for (i = 0; i < _NUMBRANCHES; i++)
    {
        x = Branch[i].x;
        y = Branch[i].y;

        if ((x2 >= x1) && (y2 >= y1))
        {
            Branch[i].x = xOffset + (c * x + s * y);
            Branch[i].y = yOffset + (-s * x + c * y);
        }
        else if ((x2 >= x1) && (y2 <= y1))
        {
            Branch[i].x = xOffset + (c * x + s * y);
            Branch[i].y = h - yOffset + (-s * x + c * y);
        }
        else if ((x2 <= x1) && (y2 >= y1))
        {
            Branch[i].x = w - xOffset + (c * x + s * y);
            Branch[i].y = yOffset + (-s * x + c * y);
        }
        else if ((x2 <= x1) && (y2 <= y1))
        {
            Branch[i].x = w - xOffset + (c * x + s * y);
            Branch[i].y = h - yOffset + (-s * x + c * y);
        }
    }

    if (doTrace)
    {
        printf("[LTNTRACE] call=%u in=(%d,%d)->(%d,%d) wh=(%d,%d) off=(%d,%d) angle=%.17g len=%.17g lg=%.17g c=%.17g s=%.17g\n",
               sLightningCallCount, x1, y1, x2, y2, w, h, xOffset, yOffset, angle, length, lg, c, s);

        for (i = 0; i < _NUMSEGMENTS; i++)
        {
            printf("[LTNTRACE] call=%u seg=%d raw=(%.17g,%.17g) rnd=(%d,%d)\n",
                   sLightningCallCount,
                   i,
                   (double)EndPoints[i].x,
                   (double)EndPoints[i].y,
                   tb_LightningRound(EndPoints[i].x),
                   tb_LightningRound(EndPoints[i].y));
        }

        for (i = 0; i < _NUMBRANCHES; i++)
        {
            printf("[LTNTRACE] call=%u branch=%d raw=(%.17g,%.17g) rnd=(%d,%d)\n",
                   sLightningCallCount,
                   i,
                   (double)Branch[i].x,
                   (double)Branch[i].y,
                   tb_LightningRound(Branch[i].x),
                   tb_LightningRound(Branch[i].y));
        }
    }

    tb_SetForeColor(bitmap, r, g, b);

    tb_SetForeColor(fxBuffer, r, g, b);

    for (i = 0; i < (_NUMSEGMENTS - 1); i++)
    {
        tb_Line(fxBuffer,
                tb_LightningRound(EndPoints[i].x),
                tb_LightningRound(EndPoints[i].y),
                tb_LightningRound(EndPoints[i + 1].x),
                tb_LightningRound(EndPoints[i + 1].y), thk);
    }

    for (i = 0; i < (_NUMBRANCHES - 1); i += 2)
    {
        tb_Line(fxBuffer,
                tb_LightningRound(Branch[i].x),
                tb_LightningRound(Branch[i].y),
                tb_LightningRound(Branch[i + 1].x),
                tb_LightningRound(Branch[i + 1].y), thk);
    }

    if (blur)
        f_QuickBlur(fxBuffer, &brect);

    for (i = 1; i < (w - 1); i++)
        for (j = 1; j < (h - 1); j++)
        {
            tb_GetPixelRGB(fxBuffer, i, j, &r, &g, &b);

            if (r + g + b > 0)
            {
                if ((x2 >= x1) && (y2 >= y1))
                {
                    x = x1 + i - xOffset;
                    y = y1 + j - yOffset;
                }
                else if ((x2 >= x1) && (y2 <= y1))
                {
                    x = x1 + i - xOffset;
                    y = y1 + j + yOffset - h;
                }
                else if ((x2 <= x1) && (y2 >= y1))
                {
                    x = x1 + i + xOffset - w;
                    y = y1 + j - yOffset;
                }
                else if ((x2 <= x1) && (y2 <= y1))
                {
                    x = x1 + i + xOffset - w;
                    y = y1 + j + yOffset - h;
                }

                // Preserve the classic clamp on large canvases, but clip
                // against the actual target before reading the background.
                if (x > 560)
                    x = 560;
                if (y > 560)
                    y = 560;
                if (x < gwRect[bitmap].left || x >= gwRect[bitmap].right ||
                    y < gwRect[bitmap].top || y >= gwRect[bitmap].bottom)
                    continue;

                tb_GetPixelRGB(bitmap, x, y, &r2, &g2, &b2);

                r = tb_BlendLightningChannel(r2, r);
                g = tb_BlendLightningChannel(g2, g);
                b = tb_BlendLightningChannel(b2, b);

                tb_SetPixelRGB(bitmap, x, y, r, g, b);
            }
        }

    // FOR DEBUGGING ONLY:
    // tb_CopyBitmap(buf, bitmap, &brect, &brect, false);

    // tb_DisposeBitmap(buf);
}

/*
// ----------------------------------------------------------------- //
void    tb_RenderLightning(int bitmap, int x1, int y1, int x2, int y2, unsigned int r, unsigned int g, unsigned int b, int thk, TBoolean blur)
// ----------------------------------------------------------------- //

{

#define _NUMSEGMENTS    20
#define _NUMBRANCHES    10
#define _MAXXOFFSET     10
#define _MAXYOFFSET     10

    typedef struct TFPointTag {
        float x;
        float y;
    } TFPoint;

    double fee;
    double angle;
    double length;
    TFPoint EndPoints[_NUMSEGMENTS];
    TFPoint Branch[_NUMBRANCHES];
    double c,s;
    double x, y;
    int i,j;
    int m;
    double  lg;

    double  slope;
    double  icept;
    unsigned int    r2,g2,b2;
    TRect   brect;
    TBitmap buf;
    int     w,h;


    w = abs(x2-x1)+2*_MAXXOFFSET;
    h = abs(y2-y1)+2*_MAXYOFFSET;
    tb_SetRect(&brect, 0, 0, w, h);
    buf = tb_CreateBitmap(&brect, 0, 16);
    tb_SetForeColor(buf, 0, 0, 0);
    tb_PaintRect(buf, &brect);

    // first get the line angle (ccw, 0 right, 90 up, 180 left, 270 down)
    if(y2 == y1 &&  x2 > x1) {
        fee = 0;
        angle = 0;
    } else if(y2 == y1 && x2 < x1) {
        fee = 180;
        angle = 180;
    } else if(x2 == x1 && y2 < y1) {
        fee = 90;
        angle = 90;
    } else if(x2 == x1 && y2 > y1) {
        fee = 270;
        angle = 270;
    } else if(x2>x1 && y2<y1) {
        fee = atan((double)(y1-y2)/(double)(x2-x1)) * 180 / tbPI;
        angle = fee;
    } else if(x2>x1 && y2>y1) {
        fee = atan((double)(y2-y1)/(double)(x2-x1)) * 180 / tbPI;
        angle = 360-fee;
    } else if(x2<x1 && y2>y1) {
        fee = atan((double)(y2-y1)/(double)(x1-x2)) * 180 / tbPI;
        angle = 180+fee;
    } else if(x2<x1 && y2<y1) {
        fee = atan((double)(y1-y2)/(double)(x1-x2)) * 180 / tbPI;
        angle = 180-fee;
    } else {
        fee = 0;
        angle = 0;
    }

    //  next, get the length of the line
    length = sqrt((x2-x1)*(x2-x1) + (y2-y1)*(y2-y1));
    lg = length/(_NUMSEGMENTS-1);

    //  next, set the initial, unrotated, coordinates of the
    //  } points of each line segment
    for(i=0; i<_NUMSEGMENTS; i++)
    {
        EndPoints[i].x = i*(lg);
        if(tb_Rnd(0,1) == 0)
            m = -1;
        else
            m = 1;
        EndPoints[i].y = (m*tb_Rnd(0,_MAXYOFFSET));
    }
    EndPoints[0].y = 0;
    EndPoints[_NUMSEGMENTS-1].y = 0;

    for(i=0; i<_NUMBRANCHES; i++)
    {
        m = tb_Rnd(0, _NUMSEGMENTS);
        Branch[i].x = EndPoints[m].x;
        Branch[i].y = EndPoints[m].y;
    }

    for(i=1;i<_NUMBRANCHES; i+=2)
    {
        Branch[i].x = Branch[i-1].x + tb_Rnd(0,_MAXXOFFSET);

        if(tb_Rnd(0,1) == 0)
            m = -1;
        else
            m = 1;
        Branch[i].y = Branch[i-1].y + (m*tb_Rnd(0,_MAXYOFFSET));

    }

    c = cos(angle*tbPI/180.0f);
    s = sin(angle*tbPI/180.0f);
    for (i = 0; i<_NUMSEGMENTS; i++) {
        x = EndPoints[i].x;
        y = EndPoints[i].y;
        if( (x2>x1) && (y2>y1) )
        {
            EndPoints[i].x = _MAXXOFFSET+(c * x + s * y);
            EndPoints[i].y = _MAXYOFFSET+(-s * x + c * y);
        } else if( (x2>x1) && (y2<y1) )
        {
            EndPoints[i].x = _MAXXOFFSET+(c * x + s * y);
            EndPoints[i].y = h-_MAXYOFFSET+(-s * x + c * y);
        } else if( (x2<x1) && (y2>y1) )
        {
            EndPoints[i].x = w-_MAXXOFFSET+(c * x + s * y);
            EndPoints[i].y = _MAXYOFFSET+(-s * x + c * y);
        } else if( (x2<x1) && (y2<y1) )
        {
            EndPoints[i].x = w-_MAXXOFFSET+(c * x + s * y);
            EndPoints[i].y = h-_MAXYOFFSET+(-s * x + c * y);
        }
    }

    for(i=0; i<_NUMBRANCHES; i++)
    {
        x = Branch[i].x;
        y = Branch[i].y;
        if( (x2>x1) && (y2>y1) )
        {
            Branch[i].x = _MAXXOFFSET+(c * x + s * y);
            Branch[i].y = _MAXYOFFSET+(-s * x + c * y);
        } else if( (x2>x1) && (y2<y1) )
        {
            Branch[i].x = _MAXXOFFSET+(c * x + s * y);
            Branch[i].y = h-_MAXYOFFSET+(-s * x + c * y);
        } else if( (x2<x1) && (y2>y1) )
        {
            Branch[i].x = w-_MAXXOFFSET+(c * x + s * y);
            Branch[i].y = _MAXYOFFSET+(-s * x + c * y);
        } else if( (x2<x1) && (y2<y1) )
        {
            Branch[i].x = w-_MAXXOFFSET+(c * x + s * y);
            Branch[i].y = h-_MAXYOFFSET+(-s * x + c * y);
        }
    }

    tb_SetForeColor(bitmap, r, g, b);
    tb_SetForeColor(buf, r, g, b);

    for(i=0; i<(_NUMSEGMENTS-1); i++)
    {
        tb_Line(    buf,
                    tb_Round(EndPoints[i].x),
                    tb_Round(EndPoints[i].y),
                    tb_Round(EndPoints[i+1].x),
                    tb_Round(EndPoints[i+1].y), thk);
    }

    for(i=0; i<_NUMBRANCHES; i+=2)
    {
        tb_Line(buf, Branch[i].x, Branch[i].y, Branch[i+1].x, Branch[i+1].y, thk);
    }

    if (blur)
        f_QuickBlur(buf, &brect);

    for(i=1; i<(w-1); i++)
        for(j=1; j<(h-1); j++)
        {
            tb_GetPixelRGB(buf, i, j, &r, &g, &b);
            if(r+g+b > 0)
            {
                if( (x2>x1) && (y2>y1) )
                {
                    x = x1 + i- _MAXXOFFSET;
                    y = y1 + j- _MAXYOFFSET;
                } else if( (x2>x1) && (y2<y1) )
                {
                    x = x1 + i- _MAXXOFFSET;
                    y = y1 + j+ _MAXYOFFSET-h;
                } else if( (x2<x1) && (y2>y1) )
                {
                    x = x1 + i+ _MAXXOFFSET-w;
                    y = y1 + j- _MAXYOFFSET;
                } else if( (x2<x1) && (y2<y1) )
                {
                    x = x1 + i+ _MAXXOFFSET-w;
                    y = y1 + j+ _MAXYOFFSET-h;
                }


                tb_GetPixelRGB(bitmap, x, y, &r2, &g2, &b2);
                r = r2+tb_Round((float)r*(1+(float)r/65535.0f))/2;
                g = g2+tb_Round((float)g*(1+(float)g/65535.0f))/2;
                b = b2+tb_Round((float)b*(1+(float)b/65535.0f))/2;
                if(r>65535) r=65535;
                if(g>65535) g=65535;
                if(b>65535) b=65535;

                tb_SetPixelRGB(bitmap, x, y, r, g, b);
            }
        }

    // FOR DEBUGGING ONLY:
    //tb_CopyBitmap(buf, bitmap, &brect, &brect, false);

    tb_DisposeBitmap(buf);

}
*/
// ----------------------------------------------------------------- //
/*  This function Renders a warping effect that looks as though the
    area being warped is being shaken vigourously.  (I figure that this
    would be a good effect to apply when a character is under a disorient
    curse or spell.)

    x,y:    center of the effect
    radius: affected radius
    str:    strength of the shaking effect
*/

// ----------------------------------------------------------------- //
void tb_RenderWarp(int bitmap, int x, int y, int radius, int str)
// ----------------------------------------------------------------- //

{
    // UInt16*                          myPixelPtr  = nil;

    unsigned int r = 0;
    unsigned int g = 0;
    unsigned int b = 0;

    int xi;
    int yi;
    float rn;
    float d;
    float intensity;
    long maxDistance;
    // float                            falloff1;
    // float                            falloff2;
    // float                            falloff3;

    unsigned int r2 = 0;
    unsigned int g2 = 0;
    unsigned int b2 = 0;

    int m, dx, dy;
    int fdx, fdy;
    TBitmap buf;
    TRect brect;
    TRect crect;
    int xl, yl;
    int dsize;

    TRect gwRect;

    tb_GetBitmapRect(bitmap, &gwRect);

    intensity = (float)tb_Rnd(1, 25) / 100;
    maxDistance = radius;

    if (tb_Rnd(0, 1) == 0)
        m = -1;
    else
        m = 1;

    dx = m * tb_Rnd(0, str);

    if (tb_Rnd(0, 1) == 0)
        m = -1;
    else
        m = 1;

    dy = m * tb_Rnd(0, str);

    if (abs(dx) > abs(dy))
        dsize = abs(dx);
    else
        dsize = abs(dy);

    tb_SetRect(&brect, 0, 0, 2 * radius + 2 * dsize, 2 * radius + 2 * dsize);

    buf = tb_CreateBitmap(&brect, 0, 16);

    tb_SetRect(&crect, x - radius - dsize, y - radius - dsize, x + radius + dsize, y + radius + dsize);

    tb_CopyBitmap(bitmap, buf, &crect, &brect, false);

    for (xi = (x - radius); xi < (x + radius); xi++)
        for (yi = (y - radius); yi < (y + radius); yi++)
        {
            // if out of bounds then skip
            if (xi <= gwRect.left)
                continue;

            if (xi >= gwRect.right)
                continue;

            if (yi <= gwRect.top)
                continue;

            if (yi >= gwRect.bottom)
                continue;

            d = sqrt(((x - xi) * (x - xi)) + ((y - yi) * (y - yi)));

            if (d > maxDistance)
                continue;

            rn = (d / radius);

            tb_GetPixelRGB(bitmap, xi, yi, &r, &g, &b);

            fdx = dx - tb_Round((float)dx * rn);

            fdy = dy - tb_Round((float)dy * rn);

            xl = xi + radius - x + fdx + dsize;

            yl = yi + radius - y + fdy + dsize;

            if ((xl < 0) || (xl > brect.right - 1) || (yl < 0) || (yl > brect.bottom - 1))
            {
                r2 = r;
                g2 = g;
                b2 = b;
            }
            else
                tb_GetPixelRGB(buf, xl, yl, &r2, &g2, &b2);

            r2 = (r + r2) / 2;

            g2 = (g + g2) / 2;

            b2 = (b + b2) / 2;

            r = r2 * (1 + (intensity - intensity * rn));

            g = g2 * (1 + (intensity - intensity * rn));

            b = b2 * (1 + (intensity - intensity * rn));

            tb_SetPixelRGB(bitmap, xi, yi, r, g, b);
        }

    tb_DisposeBitmap(buf);
}

// ----------------------------------------------------------------- //
/*  This function is similar to tb_RenderColoredLightSource except that
    a ring of light is drawn. "rfactor" specifies the size of the hole
    in the ring as a percentage of the radius; 100 implies a complete hole,
    while 0 implies no hole at all (a filled circle of light)
*/
// ----------------------------------------------------------------- //
void tb_RenderLightRing(int bitmap, int x, int y, int radius, int rfactor, int clr, int level, int gameTime)
// ----------------------------------------------------------------- //

{
    // UInt16*                          myPixelPtr  = nil;
    unsigned int r = 0;
    unsigned int g = 0;
    unsigned int b = 0;
    int xi;
    int yi;
    float rn;
    float d;
    float intensity;
    long maxDistance;
    float falloff1;
    float falloff2;
    float falloff3;
    float minDistance;
    TRect gwRect;

    if (fxrt_GetInDungeonFlag())
        gameTime = 1;

    if (fxrt_GetNightVisionFlag() || fxrt_GetDarknessFlag())
        gameTime = 0;

    tb_GetBitmapRect(bitmap, &gwRect);

    intensity = (float)tb_Rnd(1, level) / 100;

    maxDistance = radius * radius;

    minDistance = maxDistance * (float)rfactor / 100;

    falloff1 = minDistance + (maxDistance - minDistance) / 4;

    falloff2 = minDistance + (maxDistance - minDistance) / 4 * 2;

    falloff3 = minDistance + (maxDistance - minDistance) / 4 * 3;

    for (xi = (x - radius); xi < (x + radius); xi++)
        for (yi = (y - radius); yi < (y + radius); yi++)
        {
            // if out of bounds then skip
            if (xi <= gwRect.left)
                continue;

            if (xi >= gwRect.right)
                continue;

            if (yi <= gwRect.top)
                continue;

            if (yi >= gwRect.bottom)
                continue;

            // calculate brightness
            d = ((x - xi) * (x - xi)) + ((y - yi) * (y - yi));

            if (d > maxDistance)
                continue;

            if (d < minDistance)
                continue;

            if ((gameTime == 1) || (gameTime == 2) || (gameTime == 3))
            {
                rn = (0.965 + (1 / (maxDistance / d)) + intensity) * 1.5;

                if (rn > 2.5)
                    rn = 2.5;

                if ((d > falloff1) && (d < falloff2))
                    rn = rn * 1.4;

                if ((d > falloff2) && (d < falloff3))
                    rn = rn * 1.8;

                if (d > falloff3)
                    rn = rn * 1.4;

                if (rn < 1)
                    rn = 1;
            }
            else
            {
                rn = (0.965 + (1 / (maxDistance / d)) + intensity) * 0.5;

                if (rn > 1.5)
                    rn = 1.5;

                if ((d > falloff1) && (d < falloff2))
                    rn = rn * 1.3;

                if ((d > falloff2) && (d < falloff3))
                    rn = rn * 1.6;

                if (d > falloff3)
                    rn = rn * 1.3;

                if (rn < 1)
                    rn = 1;
            }

            // the next four line get the (R,G,B) values.  Each ranges from 0-65535.
            // myPixelPtr   = (UInt16*) (gwBaseAddress[bitmap] + (yi * gwRowBytes[bitmap]) + (xi * 2));

            // r = (*myPixelPtr << 1) & 0xF800;
            // g = (*myPixelPtr << 6) & 0xF800;
            // b = (*myPixelPtr << 11) & 0xF800;
            tb_GetPixelRGB(bitmap, xi, yi, &r, &g, &b);

            // increase brightness of each component with emphasis on desired RGB comp.

            if (clr == 0)
            {
                r = r * (0.3 + rn);
                g = g * (rn);
                b = b * (rn);

                if (r > 65535)
                    r = 65535;

                if (g > (0.9 * 65535))
                    g = (0.9 * 65535);

                if (b > (0.9 * 65535))
                    b = (0.9 * 65535);
            }
            else if (clr == 1)
            {
                r = r * (rn);
                g = g * (0.3 + rn);
                b = b * (rn);

                if (r > (0.9 * 65535))
                    r = (0.9 * 65535);

                if (g > (65535))
                    g = 65535;

                if (b > (0.9 * 65535))
                    b = (0.9 * 65535);
            }
            else
            {
                r = r * (rn);
                g = g * (rn);
                b = b * (0.3 + rn);

                if (r > (0.9 * 65535))
                    r = (0.9 * 65535);

                if (g > (0.9 * 65535))
                    g = (0.9 * 65535);

                b = oberin_ClampToMacRgb16(b);
            }

            // set the pixel.
            //*myPixelPtr = (((r >> 11) & 0x1F) << 10) | (((g >> 11) & 0x1F) << 5) | ((b >> 11) & 0x1F);
            tb_SetPixelRGB(bitmap, xi, yi, r, g, b);
        }
}

// ----------------------------------------------------------------- //
/*  This function takes the source bitmap and transparently Renders it
    to the destination, where the source bitmap is used as a color intensity
    map to scale the given color components cr, cg and cb.

    dest:   destination bitmap
    src:    src bitmap (intensity map)
    xc,yc:  center of the area on the destination to apply the effect
    frames: number of image frames in the src map; each time this function
            is called a frame to be drawn will be randomly selected
    cr, cg, cb: color components for the resulting effect
    alpha:  controls the level of intensity for the effect (the higher the number
            the more intense the effect, the lower the number the more transparent the effect)
*/
// ----------------------------------------------------------------- //
void tb_RenderBitmap(TBitmap dest, int src, int xc, int yc, int frames, int cr, int cg, int cb, int alpha)
// ----------------------------------------------------------------- //
{
    TBitmap bmp;
    TRect brect;
    TRect frect;
    int dx;
    int fr;
    int x;
    int h;
    int i, j;
    unsigned int r, g, b, r2, g2, b2;
    int xi, yi;
    float f1;

    bmp = tb_CreateBitmap(&brect, src, 16);
    dx = (brect.right - brect.left) / frames;
    fr = tb_Rnd(0, frames - 1);
    h = brect.bottom - brect.top;
    x = fr * dx;
    tb_SetRect(&frect, x, 0, x + dx, h);
    f1 = (float)alpha / 100.0f;

    for (i = x; i < x + dx; i++)
        for (j = 0; j < h; j++)
        {
            xi = xc + i - x - dx / 2;
            yi = yc + j - h / 2;
            // The frame may extend off the canvas even when its center is visible.
            if (xi < gwRect[dest].left || xi >= gwRect[dest].right ||
                yi < gwRect[dest].top || yi >= gwRect[dest].bottom)
                continue;

            tb_GetPixelRGB(bmp, i, j, &r, &g, &b);
            if (r + g + b > 0)
            {
                tb_GetPixelRGB(dest, xi, yi, &r2, &g2, &b2);
                r = tb_Round((r2 + f1 * (float)cr * ((float)r / 65535.0f)));
                g = tb_Round((g2 + f1 * (float)cg * ((float)g / 65535.0f)));
                b = tb_Round((b2 + f1 * (float)cb * ((float)b / 65535.0f)));

                r = oberin_ClampToMacRgb16(r);
                g = oberin_ClampToMacRgb16(g);
                b = oberin_ClampToMacRgb16(b);

                tb_SetPixelRGB(dest, xi, yi, r, g, b);
            }
        }

    tb_DisposeBitmap(bmp);
}

// ----------------------------------------------------------------- //
void tb_RenderBitmapFrame(TBitmap dest, int src, int xc, int yc, int frames, int fra, int cr, int cg, int cb, int alpha)
// ----------------------------------------------------------------- //
{
    TBitmap bmp;
    TRect brect;
    TRect frect;
    int dx;
    // int          fr;
    int x;
    int h;
    int i, j;
    unsigned int r, g, b, r2, g2, b2;
    int xi, yi;
    float f1;

    if ((xc < 0) || (yc < 0) || (xc > 560) || (yc > 560))
        return;

    bmp = tb_CreateBitmap(&brect, src, 16);

    dx = (brect.right - brect.left) / frames;

    h = brect.bottom - brect.top;

    x = fra * dx;

    tb_SetRect(&frect, x, 0, x + dx, h);

    f1 = (float)alpha / 100.0f;

    for (i = x; i < x + dx; i++)
        for (j = 0; j < h; j++)
        {
            xi = xc + i - x - dx / 2;
            yi = yc + j - h / 2;
            // The frame may extend off the canvas even when its center is visible.
            if (xi < gwRect[dest].left || xi >= gwRect[dest].right ||
                yi < gwRect[dest].top || yi >= gwRect[dest].bottom)
                continue;

            tb_GetPixelRGB(bmp, i, j, &r, &g, &b);
            if (r + g + b > 0)
            {
                tb_GetPixelRGB(dest, xi, yi, &r2, &g2, &b2);
                r = tb_Round((r2 + f1 * (float)cr * ((float)r / 65535.0f)));
                g = tb_Round((g2 + f1 * (float)cg * ((float)g / 65535.0f)));
                b = tb_Round((b2 + f1 * (float)cb * ((float)b / 65535.0f)));

                r = oberin_ClampToMacRgb16(r);
                g = oberin_ClampToMacRgb16(g);
                b = oberin_ClampToMacRgb16(b);

                tb_SetPixelRGB(dest, xi, yi, r, g, b);
            }
        }

    tb_DisposeBitmap(bmp);
}

// ----------------------------------------------------------------- //
/*  Like tb_RenderColoredLightSource but makes an ellipse instead of a circle.
 */

// ----------------------------------------------------------------- //
void tb_RenderLightEllipse(int bitmap, int x, int y, int w, int h, int clr, int level, int gameTime)
// ----------------------------------------------------------------- //

{
    UInt32 *myPixelPtr = nil;
    unsigned int r = 0;
    unsigned int g = 0;
    unsigned int b = 0;
    int xi;
    int yi;
    float rn;
    float d;
    float intensity;
    float maxDistance;
    float falloff1;
    float falloff2;
    float falloff3;
    TRect gwRect;

    if (fxrt_GetInDungeonFlag())
        gameTime = 1;

    if (fxrt_GetNightVisionFlag() || fxrt_GetDarknessFlag())
        gameTime = 0;

    tb_GetBitmapRect(bitmap, &gwRect);

    intensity = (float)tb_Rnd(1, 25) / 100;

    maxDistance = 0.25f;

    falloff1 = maxDistance * 0.375;

    falloff2 = maxDistance * 0.625;

    falloff3 = maxDistance * 0.875;

    for (xi = (x - w / 2); xi < (x + w / 2); xi++)
        for (yi = (y - h / 2); yi < (y + h / 2); yi++)
        {
            if (xi <= gwRect.left)
                continue;

            if (xi >= gwRect.right)
                continue;

            if (yi <= gwRect.top)
                continue;

            if (yi >= gwRect.bottom)
                continue;

            d = ((float)(x - xi) * (float)(x - xi)) / (float)(w * w) + ((float)(y - yi) * (float)(y - yi)) / (float)(h * h);

            if (d > maxDistance)
                continue;

            if ((gameTime == 1) || (gameTime == 2) || (gameTime == 3))
            {
                rn = (0.965 + (1 / (maxDistance / d)) + intensity) * 1.8;

                if (rn > 2.5)
                    rn = 2.5;

                if (d > falloff1)
                    rn = rn * 0.9;

                if (d > falloff2)
                    rn = rn * 0.75;

                if (d > falloff3)
                    rn = rn * 0.65;

                if (rn < 1)
                    rn = 1;
            }
            else
            {
                rn = 0.965 + (1 / (maxDistance / d)) + intensity;

                if (rn > 1.5)
                    rn = 1.5;

                if (d > falloff1)
                    rn = rn * 0.9;

                if (d > falloff2)
                    rn = rn * 0.9;

                if (d > falloff3)
                    rn = rn * 0.9;

                if (rn < 1)
                    rn = 1;
            }

            myPixelPtr = (UInt32 *)(gwBaseAddress[bitmap] + (yi * gwRowBytes[bitmap]) + (xi * 4));

            r = (*myPixelPtr >> 16) & 0xFF;
            g = (*myPixelPtr >> 8) & 0xFF;
            b = *myPixelPtr & 0xFF;

            if (clr == 0)
            {
                r = r * (0.3 + rn);
                g = g * (rn);
                b = b * (rn);

                if (r > 255)
                    r = 255;

                if (g > (0.9 * 255))
                    g = (0.9 * 255);

                if (b > (0.9 * 255))
                    b = (0.9 * 255);
            }
            else if (clr == 1)
            {
                r = r * (rn);
                g = g * (0.3 + rn);
                b = b * (rn);

                if (r > (0.9 * 255))
                    r = (0.9 * 255);

                if (g > (255))
                    g = 255;

                if (b > (0.9 * 255))
                    b = (0.9 * 255);
            }
            else
            {
                r = r * (rn);
                g = g * (rn);
                b = b * (0.3 + rn);

                if (r > (0.9 * 255))
                    r = (0.9 * 255);

                if (g > (0.9 * 255))
                    g = (0.9 * 255);

                if (b > 255)
                    b = 255;
            }

            // Pack ARGB32: Alpha=0xFF (opaque), RGB in 8-bit channels
            *myPixelPtr = 0xFF000000 | (r << 16) | (g << 8) | b;
        }
}

// ----------------------------------------------------------------- //
/*  Like tb_RenderLightRing but makes an ellipse instead of a circle.
 */

// ----------------------------------------------------------------- //
void tb_RenderLightRingEllipse(int bitmap, int x, int y, int w, int h, int rfactor, int clr, int level, int gameTime)
// ----------------------------------------------------------------- //

{
    UInt32 *myPixelPtr = nil;
    unsigned int r = 0;
    unsigned int g = 0;
    unsigned int b = 0;
    int xi;
    int yi;
    float rn;
    float d;
    float intensity;
    float maxDistance;
    float falloff1;
    float falloff2;
    float falloff3;
    TRect gwRect;
    float minDistance;

    if (fxrt_GetInDungeonFlag())
        gameTime = 1;

    if (fxrt_GetNightVisionFlag() || fxrt_GetDarknessFlag())
        gameTime = 0;

    tb_GetBitmapRect(bitmap, &gwRect);

    intensity = (float)tb_Rnd(1, level) / 100;

    maxDistance = 0.25f;

    minDistance = maxDistance * (float)rfactor / 100;

    falloff1 = minDistance + (maxDistance - minDistance) / 4;

    falloff2 = minDistance + (maxDistance - minDistance) / 4 * 2;

    falloff3 = minDistance + (maxDistance - minDistance) / 4 * 3;

    for (xi = (x - w / 2); xi < (x + w / 2); xi++)
        for (yi = (y - h / 2); yi < (y + h / 2); yi++)
        {
            if (xi <= gwRect.left)
                continue;

            if (xi >= gwRect.right)
                continue;

            if (yi <= gwRect.top)
                continue;

            if (yi >= gwRect.bottom)
                continue;

            d = ((float)(x - xi) * (float)(x - xi)) / (float)(w * w) + ((float)(y - yi) * (float)(y - yi)) / (float)(h * h);

            if (d > maxDistance)
                continue;

            if (d < minDistance)
                continue;

            if ((gameTime == 1) || (gameTime == 2) || (gameTime == 3))
            {
                rn = (0.965 + (1 / (maxDistance / d)) + intensity) * 0.8;

                if (rn > 2.5)
                    rn = 2.5;

                if ((d > falloff1) && (d < falloff2))
                    rn = rn * 1.5;

                if ((d > falloff2) && (d < falloff3))
                    rn = rn * 1.8;

                if (d > falloff3)
                    rn = rn * 1.5;

                if (rn < 1)
                    rn = 1;
            }
            else
            {
                rn = (0.965 + (1 / (maxDistance / d)) + intensity) * 0.5;

                if (rn > 1.5)
                    rn = 1.5;

                if ((d > falloff1) && (d < falloff2))
                    rn = rn * 1.3;

                if ((d > falloff2) && (d < falloff3))
                    rn = rn * 1.6;

                if (d > falloff3)
                    rn = rn * 1.3;

                if (rn < 1)
                    rn = 1;
            }

            myPixelPtr = (UInt32 *)(gwBaseAddress[bitmap] + (yi * gwRowBytes[bitmap]) + (xi * 4));

            r = (*myPixelPtr >> 16) & 0xFF;
            g = (*myPixelPtr >> 8) & 0xFF;
            b = *myPixelPtr & 0xFF;

            if (clr == 0)
            {
                r = r * (0.3 + rn);
                g = g * (rn);
                b = b * (rn);

                if (r > 255)
                    r = 255;

                if (g > (0.9 * 255))
                    g = (0.9 * 255);

                if (b > (0.9 * 255))
                    b = (0.9 * 255);
            }
            else if (clr == 1)
            {
                r = r * (rn);
                g = g * (0.3 + rn);
                b = b * (rn);

                if (r > (0.9 * 255))
                    r = (0.9 * 255);

                if (g > (255))
                    g = 255;

                if (b > (0.9 * 255))
                    b = (0.9 * 255);
            }
            else
            {
                r = r * (rn);
                g = g * (rn);
                b = b * (0.3 + rn);

                if (r > (0.9 * 255))
                    r = (0.9 * 255);

                if (g > (0.9 * 255))
                    g = (0.9 * 255);

                if (b > 255)
                    b = 255;
            }

            // Pack ARGB32: Alpha=0xFF (opaque), RGB in 8-bit channels
            *myPixelPtr = 0xFF000000 | (r << 16) | (g << 8) | b;
        }
}

// ----------------------------------------------------------------- //
// This is an optimized version of tb_ApplyFilter specifically written
// to help speed up the f_blur effect used in lightning effect
void tb_QuickApplyFilter(int bitmap, TRect *frect, pTFilter filter)
{
    // int      tmp;
    long x, y;
    long left, top, right, bottom;
    long maxX, maxY;
    long u, v;
    long rP, gP, bP, sumrP, sumgP, sumbP;
    unsigned int r, g, b;
    unsigned int ir, ig, ib;
    long i, j;
    long c;
    long w, h;
    TRect brect;
    int fC;
    TRect irect;
    TBoolean DoFilter;
    long sumclr;
    TRect theRect;

    tb_GetBitmapRect(bitmap, &brect);
    w = tb_GetBitmapWidth(bitmap);
    h = tb_GetBitmapHeight(bitmap);
    maxX = w - 2;
    maxY = h - 2;

    // tmp = tb_CreateBitmap(&brect, 0, 16);

    DoFilter = tb_IntersectRect(&irect, frect, &brect);

    if (!DoFilter)
        return;

    left = irect.left;

    top = irect.top;

    right = irect.right;

    bottom = irect.bottom;

    y = bottom;

    while (y > top)
    {
        y--;
        x = right;

        while (x > left)
        {
            x--;
            sumrP = sumgP = sumbP = 0;

            // Sample only the center here. The two-pixel blur neighbors
            // are read below, after the boundary check.
            tb_GetPixelRGB(bitmap, (int)x, (int)y, &ir, &ig, &ib);
            sumclr = (ir + ig + ib) / 256;

            if (sumclr > 0)
            {

                for (j = -2; j <= 2; j++)
                {
                    v = y + j;

                    for (i = -2; i <= 2; i++)
                    {
                        u = x + i;

                        if (v > 0 && v <= maxY && u > 0 && u <= maxX)
                        {
                            tb_GetPixelRGB(bitmap, (int)u, (int)v, &r, &g, &b);
                            r = r / 256;
                            g = g / 256;
                            b = b / 256;
                            fC = filter->C[j + 2][i + 2];

                            if (filter->rand)
                                fC = fC * tb_Rnd(filter->min, filter->max);

                            if (filter->r)
                            {
                                rP = (long)r * fC;
                                sumrP += rP;
                            }

                            if (filter->g)
                            {
                                gP = (long)g * fC;
                                sumgP += gP;
                            }

                            if (filter->b)
                            {
                                bP = (long)b * fC;
                                sumbP += bP;
                            }
                        }
                    }
                }
            }

            c = (sumrP / filter->D) + filter->B;
            if (c > 255)
                c = 255;
            else if (c < 0)
                c = 0;
            if (filter->r)
                r = (UInt8)c;
            else
                r = ir;

            c = (sumgP / filter->D) + filter->B;
            if (c > 255)
                c = 255;
            else if (c < 0)
                c = 0;
            if (filter->g)
                g = (UInt8)c;
            else
                g = ig;

            c = (sumbP / filter->D) + filter->B;
            if (c > 255)
                c = 255;
            else if (c < 0)
                c = 0;
            if (filter->b)
                b = (UInt8)c;
            else
                b = ib;

            r = r * 256;

            g = g * 256;

            b = b * 256;

            tb_SetPixelRGB(filterBuffer, (int)x, (int)y, r, g, b);
        }
    }

    // DIB_CopyBits(DIBs[tmp], left, top, (right-left), (bottom-top), DIBs[bitmap], left, top, 0);
    tb_SetRect(&theRect, left, top, right, bottom);

    tb_CopyBitmap(filterBuffer, bitmap, &theRect, &theRect, false);

    // tb_DisposeBitmap(tmp);
}

// ----------------------------------------------------------------- //
OSErr GetVolumeInfoNoName(ConstStr255Param pathname,
                          short vRefNum,
                          HParmBlkPtr pb)
// ----------------------------------------------------------------- //

{
    Str255 tempPathname = {0}; // Initialize to prevent crashes from garbage length byte
    OSErr error;

    /* Make sure pb parameter is not NULL */

    if (pb != NULL)
    {
        pb->volumeParam.ioVRefNum = vRefNum;

        if (pathname == NULL)
        {
            pb->volumeParam.ioNamePtr = NULL;
            pb->volumeParam.ioVolIndex = 0; /* use ioVRefNum only */
        }
        else
        {
            BlockMoveData(pathname, tempPathname, pathname[0] + 1); /* make a copy of the string and */
            pb->volumeParam.ioNamePtr = (StringPtr)tempPathname;    /* use the copy so original isn't trashed */
            pb->volumeParam.ioVolIndex = -1;                        /* use ioNamePtr/ioVRefNum combination */
        }

        error = PBHGetVInfoSync(pb);

        pb->volumeParam.ioNamePtr = NULL; /* ioNamePtr may point to local   tempPathname, so don't return it */
    }
    else
    {
        error = paramErr;
    }

    return (error);
}

// ----------------------------------------------------------------- //
OSErr DetermineVRefNum(ConstStr255Param pathname,
                       short vRefNum,
                       short *realVRefNum)
// ----------------------------------------------------------------- //

{
    HParamBlockRec pb;
    OSErr error;

    error = GetVolumeInfoNoName(pathname, vRefNum, &pb);

    if (error == noErr)
    {
        *realVRefNum = pb.volumeParam.ioVRefNum;
    }

    return (error);
}

// ----------------------------------------------------------------- //
OSErr GetDirItems(short vRefNum,
                  long dirID,
                  ConstStr255Param name,
                  Boolean getFiles,
                  Boolean getDirectories,
                  FSSpecPtr items,
                  short reqItemCount,
                  short *actItemCount,
                  short *itemIndex) /* start with 1, then use what's returned */
// ----------------------------------------------------------------- //

{
    CInfoPBRec pb;
    OSErr error;
    long theDirID;
    Boolean isDirectory;
    FSSpec *endItemsArray;

    if (*itemIndex > 0)
    {
        /* NOTE: If I could be sure that the caller passed a real vRefNum and real directory */
        /* to this routine, I could rip out calls to DetermineVRefNum and GetDirectoryID and this */
        /* routine would be much faster because of the overhead of DetermineVRefNum and */
        /* GetDirectoryID and because GetDirectoryID blows away the directory index hint the Macintosh */
        /* file system keeps for indexed calls. I can't be sure, so for maximum throughput, */
        /* pass a big array of FSSpecs so you can get the directory's contents with few calls */
        /* to this routine. */

        /* get the real volume reference number */
        error = DetermineVRefNum(name, vRefNum, &pb.hFileInfo.ioVRefNum);

        if (error == noErr)
        {
            /* and the real directory ID of this directory (and make sure it IS a directory) */
            error = GetDirectoryID(vRefNum, dirID, name, &theDirID, &isDirectory);

            if (error == noErr)
            {
                if (isDirectory)
                {
                    *actItemCount = 0;
                    endItemsArray = items + reqItemCount;

                    while ((items < endItemsArray) && (error == noErr))
                    {
                        pb.hFileInfo.ioNamePtr = (StringPtr)&items->cName;
                        pb.hFileInfo.ioDirID = theDirID;
                        pb.hFileInfo.ioFDirIndex = *itemIndex;
                        error = PBGetCatInfoSync(&pb);

                        if (error == noErr)
                        {
                            items->parID = pb.hFileInfo.ioFlParID;   /* return item's parID */
                            items->vRefNum = pb.hFileInfo.ioVRefNum; /* return item's vRefNum */
                            ++*itemIndex;                            /* prepare to get next item in directory */

                            if ((pb.hFileInfo.ioFlAttrib & ioDirMask) != 0)
                            {
                                if (getDirectories)
                                {
                                    ++*actItemCount; /* keep this item */
                                    ++items;         /* point to next item */
                                }
                            }
                            else
                            {
                                if (getFiles)
                                {
                                    ++*actItemCount; /* keep this item */
                                    ++items;         /* point to next item */
                                }
                            }
                        }
                    }
                }
                else
                {
                    /* it wasn't a directory */
                    error = dirNFErr;
                }
            }
        }
    }
    else
    {
        /* bad itemIndex */
        error = paramErr;
    }

    return (error);
}

// ----------------------------------------------------------------- //
OSErr GetCatInfoNoName(short vRefNum,
                       long dirID,
                       ConstStr255Param name,
                       CInfoPBPtr pb)
// ----------------------------------------------------------------- //

{
    Str31 tempName;
    OSErr error;

    /* Protection against File Sharing problem */

    if ((name == NULL) || (name[0] == 0))
    {
        tempName[0] = 0;
        pb->dirInfo.ioNamePtr = tempName;
        pb->dirInfo.ioFDirIndex = -1; /* use ioDirID */
    }
    else
    {
        pb->dirInfo.ioNamePtr = (StringPtr)name;
        pb->dirInfo.ioFDirIndex = 0; /* use ioNamePtr and ioDirID */
    }

    pb->dirInfo.ioVRefNum = vRefNum;

    pb->dirInfo.ioDrDirID = dirID;
    error = PBGetCatInfoSync(pb);
    pb->dirInfo.ioNamePtr = NULL;
    return (error);
}

// ----------------------------------------------------------------- //
OSErr GetDirectoryID(short vRefNum,
                     long dirID,
                     ConstStr255Param name,
                     long *theDirID,
                     Boolean *isDirectory)
// ----------------------------------------------------------------- //

{
    CInfoPBRec pb;
    OSErr error;

    error = GetCatInfoNoName(vRefNum, dirID, name, &pb);

    if (error == noErr)
    {
        *isDirectory = (pb.hFileInfo.ioFlAttrib & ioDirMask) != 0;

        if (*isDirectory)
        {
            *theDirID = pb.dirInfo.ioDrDirID;
        }
        else
        {
            *theDirID = pb.hFileInfo.ioFlParID;
        }
    }

    return (error);
}

// ----------------------------------------------------------------- //
void tb_RemoveClip(TBitmap dstBitmap)
// ----------------------------------------------------------------- //

{
    TRect r;

    if (dstBitmap < 5000)
    {
        tb_GetBitmapRect(dstBitmap, &r);
    }
    else
    {
        tb_GetClientRect(dstBitmap, &r);
    }

    tb_SetClip(dstBitmap, &r);
}

OSStatus tb_LaunchURL(ConstStr255Param urlStr)
{
    /*
        OSStatus            err;
        ICInstance      inst;
        long                    startSel;
        long                    }Sel;


        err = ICStart(&inst, 'qdCV');
        if (err == noErr) {
            err = ICFindConfigFile(inst, 0, nil);
                if (err == noErr) {
                    startSel = 0;
                    endSel = urlStr[0];
                    err = ICLaunchURL(inst, "", (char *) &urlStr[1], urlStr[0], &startSel, &endSel);
                }
            (void) ICStop(inst);
        }
        return (err);
        */
    return noErr;
}
/*
// ----------------------------------------------------------------- //
void tb_DeleteFile(char filename[kStringLength])
// ----------------------------------------------------------------- //

{
    Str255 name = {0}; // Initialize to prevent crashes from garbage length byte
    short vRefNum;
    long dirID;

    tb_CtoPStr255(filename, name);
    Error = HGetVol(NULL, &vRefNum, &dirID);
    FSMakeFSSpec(vRefNum, dirID, name, &currentFile.sfFile);
    Error = FSpDelete(&currentFile.sfFile);
}
*/
// ----------------------------------------------------------------- //
void tb_SwithToApplicationFolder(void)
// ----------------------------------------------------------------- //

{
    // int              Error;

    restoreValid = false;

    if (SetDefault(AppFSSpec.vRefNum, AppFSSpec.parID, &restoreOldVRefNum, &restoreOldDirID) == noErr)
        restoreValid = true;
}

// ----------------------------------------------------------------- //
void tb_SwithToPrefsFolder(void)
// ----------------------------------------------------------------- //

{
    restoreValid = false;

#if defined(__APPLE__)
    FSSpec prefsDirSpec;
    long nativePrefsDirID;
    Boolean isDirectory;

    // Keep legacy folder-switch behavior pointed at the same canonical writable
    // root as tb_OpenPrefsForInput/Output so macOS never falls back to
    // ~/Library/Preferences for Oberin prefs state.
    if (tb_GetNativePrefsDirectorySpec(&prefsDirSpec) != 0)
        return;

    if (GetDirectoryID(prefsDirSpec.vRefNum, prefsDirSpec.parID, prefsDirSpec.cName, &nativePrefsDirID, &isDirectory) != noErr || !isDirectory)
        return;

    if (SetDefault(prefsDirSpec.vRefNum, nativePrefsDirID, &restoreOldVRefNum, &restoreOldDirID) == noErr)
        restoreValid = true;
#else
    short prefsVRefNum;
    long prefsDirID;

    if (FindFolder(kOnSystemDisk, 'pref', false, &prefsVRefNum, &prefsDirID) != noErr)
        return;

    if (SetDefault(prefsVRefNum, prefsDirID, &restoreOldVRefNum, &restoreOldDirID) == noErr)
        restoreValid = true;
#endif
}

// ----------------------------------------------------------------- //
void tb_RestorePreviousFolder(void)
// ----------------------------------------------------------------- //

{

    if (restoreValid)
        RestoreDefault(restoreOldVRefNum, restoreOldDirID);

    restoreValid = false;
}

// ----------------------------------------------------------------- //
OSErr SetDefault(short newVRefNum, long newDirID, short *oldVRefNum, long *oldDirID)
// ----------------------------------------------------------------- //
{
    OSErr error;

    /* Get the current default volume/directory. */
    error = HGetVol(NULL, oldVRefNum, oldDirID);

    if (error == noErr)
    {
        /* Set the new default volume/directory */
        error = HSetVol(NULL, newVRefNum, newDirID);
    }

    return (error);
}

// ----------------------------------------------------------------- //
OSErr RestoreDefault(short oldVRefNum, long oldDirID)
// ----------------------------------------------------------------- //

{
    // gs carbon
    /*
        OSErr   error;
        short   defaultVRefNum;
        long    defaultDirID;
        long    defaultProcID;

        error = GetWDInfo(oldVRefNum, &defaultVRefNum, &defaultDirID, &defaultProcID);
        if ( error == noErr )
        {
            if ( defaultDirID != fsRtDirID )
            {
                error = SetVol(NULL, oldVRefNum);
            }
            else
            {
                error = HSetVol(NULL, oldVRefNum, oldDirID);
            }
        }

        return ( error );
    */
    return noErr;
}

// ----------------------------------------------------------------- //
OSErr GetFileLocation(short refNum, short *vRefNum, long *dirID, StringPtr fileName)
// ----------------------------------------------------------------- //

{
    FCBPBRec pb;
    OSErr error;

    pb.ioNamePtr = fileName;
    pb.ioVRefNum = 0;
    pb.ioRefNum = refNum;
    pb.ioFCBIndx = 0;
    error = PBGetFCBInfoSync(&pb);

    if (error == noErr)
    {
        *vRefNum = pb.ioFCBVRefNum;
        *dirID = pb.ioFCBParID;
    }

    return (error);
}

// ----------------------------------------------------------------- //
OSErr FSpGetFileLocation(short refNum, FSSpec *spec)
// ----------------------------------------------------------------- //

{
    return (GetFileLocation(refNum, &(spec->vRefNum), &(spec->parID), spec->cName));
}

// ----------------------------------------------------------------- //
// void tb_SetRect(&Intensity(TBitmap Bitmap, TRect r, short intensity)
// ----------------------------------------------------------------- //

//{
// OffPixBase = GetPixBaseAddr(srcBuffer->pixmap) + ( y * ((*srcBuffer->pixmap)->rowBytes & 0x1FFF) + x );

// UInt16* tRGB16Ptr = (UInt16*) baseaddr + (y * rowBytes) + (x * 2);

// UInt16* tRGB16Ptr = GetPixBaseAddr(srcBuffer->pixmap) + ( y * ((*srcBuffer->pixmap)->rowBytes & 0x1FFF) + x );

// UInt16 value = *tRGB16Ptr;
// UInt8 red = (0x1F & (value >> 10)) + intensity;
// UInt8 green = (0x1F & (value >> 5)) + intensity;
// UInt8 blue = (0x1F & (value >> 0)) + intensity;
// if (red > 0x1F) red = 0x1F;
// if (green > 0x1F) green = 0x1F;
// if (blue > 0x1F) blue = 0x1F;
// value = (red << 10) | (green << 5) | (blue << 0);
// *tRGB16Ptr = value;

//}

// ----------------------------------------------------------------- //
void tb_ShowMessage(int id, char errMess[kStringLength])
// ----------------------------------------------------------------- //

{

    DialogPtr d;
    short itemHit = 0;
    Str255 s;

    GetGWorld(&tbsavedPort, &tbsavedDevice);
    tb_CtoPStr255((char *)errMess, (unsigned char *)s);
    // Message dialogs force the neutral arrow for consistent click affordance.
    tb_SetCursor(0);
    d = GetNewDialog(id, nil, (WindowPtr)-1L);
    SetPortWindowPort(GetDialogWindow(d));
    ShowWindow(GetDialogWindow(d));
    ParamText(s, "", "", "");

    while (itemHit != 1)
        ModalDialog((ModalFilterUPP)myGenericFilter, &itemHit);

    SetGWorld(tbsavedPort, tbsavedDevice);

    DisposeDialog(d);
}

// ----------------------------------------------------------------- //
GWorldPtr tb_PtrToGWorld(TBitmap Bitmap)
// ----------------------------------------------------------------- //

{

    return (gw[Bitmap]);
}

// ----------------------------------------------------------------- //
void tb_FlushMouseEvents(void)
// ----------------------------------------------------------------- //

{

    FlushEvents(mDownMask + mUpMask, 0);
}

// ----------------------------------------------------------------- //
TBoolean tb_PointInRegion(TPoint pt, TRegion theRegion)
// ----------------------------------------------------------------- //

{

    if (RgnFree[theRegion] == true)
        return (false);

    if ((theRegion < 1) || (theRegion > MaxRegions))
        return (false);

#if (Debug == true)
    if (tbRgn[theRegion] == nil)
        return (false);

#endif

    if (PtInRgn(pt, tbRgn[theRegion]))
        return (true);

    return (false);
}

// ----------------------------------------------------------------- //
void tb_DisposeRegion(TRegion theRegion)
// ----------------------------------------------------------------- //

{

#if (Debug == true)

    if (RgnFree[theRegion] == true)
        return;

    if ((theRegion < 1) || (theRegion > MaxRegions))
        return;

#endif

    if (tbRgn[theRegion] != NULL)
        DisposeRgn(tbRgn[theRegion]);

    RgnFree[theRegion] = true;
}

// ----------------------------------------------------------------- //
void tb_PaintRegion(int dstBitmap, TRegion r)
// ----------------------------------------------------------------- //

{

    GetGWorld(&tbsavedPort, &tbsavedDevice);

    if (dstBitmap > 4999)
    {
        SetPortWindowPort(win[dstBitmap - 5000]);
        RGBForeColor(&winForeColor[dstBitmap - 5000]);
        RGBBackColor(&winBackColor[dstBitmap - 5000]);
        PaintRgn(tbRgn[r]);
        RGBForeColor(&myBlack);
        RGBBackColor(&myWhite);
    }
    else
    {
        SetGWorld(gw[dstBitmap], nil);
        RGBForeColor(&gwForeColor[dstBitmap]);
        RGBBackColor(&gwBackColor[dstBitmap]);
        PaintRgn(tbRgn[r]);
        RGBForeColor(&myBlack);
        RGBBackColor(&myWhite);
    }

    SetGWorld(tbsavedPort, tbsavedDevice);

    return;
}

/**
 * tb_CreateRegion - Creates a collision detection region from a polygon point array
 *
 * PURPOSE:
 * Creates geometric regions used for directional movement detection in the game.
 * The primary use case is creating 8 compass-direction zones (N, NE, E, SE, S, SW, W, NW)
 * that determine cursor appearance and player movement direction based on mouse position.
 *
 * PARAMETERS:
 * @param RgnArray - Array of TPoint structures defining polygon vertices
 *                   Must be terminated by point (-1, -1)
 *                   Maximum size: tb_MaxRegionsPoints (15 points)
 *
 * EXAMPLE USAGE:
 * TPoint RgnArray[tb_MaxRegionsPoints];
 * RgnArray[0].h = 146; RgnArray[0].v = 69;   // First vertex
 * RgnArray[1].h = 280; RgnArray[1].v = 270;  // Second vertex
 * RgnArray[2].h = 401; RgnArray[2].v = 69;   // Third vertex
 * RgnArray[3].h = -1;  RgnArray[3].v = -1;   // Terminator
 * TRegion directionRegion = tb_CreateRegion(RgnArray);
 *
 * RETURNS:
 * TRegion (int) - Index into global tbRgn array (1-100), or -1 if failed
 *                 Use with tb_PointInRegion() for collision detection
 *
 * GLOBAL VARIABLES MODIFIED:
 * - tbRgn[found] - Allocated RgnHandle with calculated bounding box
 * - RgnFree[found] - Set to false to mark region slot as used
 *
 * IMPLEMENTATION NOTES:
 * This function bypasses Mac Classic's OpenRgn/MoveTo/LineTo/CloseRgn region recording
 * system because POMME doesn't support recording-mode graphics. Instead, it directly
 * calculates the bounding rectangle from the input point array, which is sufficient
 * for rectangular collision detection used in directional movement.
 *
 * The original Mac Classic approach would have been:
 *   OpenRgn() -> MoveTo() -> LineTo()... -> CloseRgn()
 * But this causes crashes with POMME's immediate-mode drawing system.
 */
// ----------------------------------------------------------------- //
TRegion tb_CreateRegion(TPoint RgnArray[tb_MaxRegionsPoints])
// ----------------------------------------------------------------- //

{
    int i;
    int found = -1;

    if ((RgnArray[0].h == -1) && (RgnArray[0].v == -1))
        return (-1);

    for (i = 1; i <= MaxRegions; i++)
        if (RgnFree[i] == true)
        {
            found = i;
            break;
        }

#if (Debug == true)
    if (found == -1)
        tb_DisplayError("tb_CreateRegion:  Free rgn not found.");

#endif

    if (found == -1)
        return (-1);

    i = 1;

    tbRgn[found] = NewRgn();

    // Direct region creation from point array - no OpenRgn/MoveTo/LineTo needed
    // This avoids POMME's immediate-mode drawing during region calculation
    if (tbRgn[found] && *tbRgn[found])
    {
        short minX = 32767, minY = 32767, maxX = -32768, maxY = -32768;

        // Calculate bounding box from all points in RgnArray
        for (int j = 0; j < tb_MaxRegionsPoints && RgnArray[j].h != -1 && RgnArray[j].v != -1; j++)
        {
            if (RgnArray[j].h < minX)
                minX = RgnArray[j].h;
            if (RgnArray[j].h > maxX)
                maxX = RgnArray[j].h;
            if (RgnArray[j].v < minY)
                minY = RgnArray[j].v;
            if (RgnArray[j].v > maxY)
                maxY = RgnArray[j].v;
        }

        // Set region bounds for collision detection
        (*tbRgn[found])->rgnBBox.left = minX;
        (*tbRgn[found])->rgnBBox.top = minY;
        (*tbRgn[found])->rgnBBox.right = maxX;
        (*tbRgn[found])->rgnBBox.bottom = maxY;
    }

    RgnFree[found] = false;

    return (found);

    i = 1;
    LineTo(RgnArray[i].h, RgnArray[i].v);
    i = 1;
    i = 1;
}

// ----------------------------------------------------------------- //
void tb_CopyString(char str1[kStringLength], char str2[kStringLength])
// ----------------------------------------------------------------- //

{

    int i = -1;

    if (str2[0] == '\0')
    {
        str1[0] = '\0';
        return;
    }

    do
    {
        i++;
        str1[i] = str2[i];
    } while (str2[i] != '\0');
}

// ----------------------------------------------------------------- //
void tb_MakeLowerCase(char str[kStringLength])
// ----------------------------------------------------------------- //

{
    int i;

    if (strcmp(str, "") == 0)
        return;

    for (i = 0; i < strlen(str); i++)
        if (((int)str[i] >= 65) && ((int)str[i] <= 90))
            str[i] = (char)((int)str[i] + 32);
}

// ----------------------------------------------------------------- //
void tb_ConcatString(char str1[kStringLength], char str2[kStringLength], char str3[kStringLength])
// ----------------------------------------------------------------- //

{
    int i;
    int i1 = -1;
    int i2 = -1;
    char sb1[kStringLength];
    char sb2[kStringLength];
    char sb3[kStringLength];

    for (i = 0; i < kStringLength; i++)
    {
        sb1[i] = str1[i];
        sb2[i] = str2[i];
        sb3[i] = str3[i];
    }

    do
    {
        i1++;
        i2++;
        sb1[i1] = sb2[i2];
    } while (sb2[i2] != '\0');

    i1--;

    i2 = -1;

    do
    {
        i1++;
        i2++;

        if (i1 > (kStringLength - 1))
            break;

        sb1[i1] = sb3[i2];
    } while (sb3[i2] != '\0');

    for (i = 0; i < kStringLength; i++)
        str1[i] = sb1[i];
}

void tb_StringToNum(char str[kStringLength], SInt32 *number)
// ----------------------------------------------------------------- //
{
    //Str255 pStr; //, pStr2;
    //tb_CtoPStr255((char *)str, (unsigned char *)pStr);
    StringToNum(str, number);
}

// ----------------------------------------------------------------- //
void tb_StringToFloat(char str[kStringLength], float *number)
// ----------------------------------------------------------------- //

{
    Str255 pStr, pStr2;
    char intg[kStringLength], decm[kStringLength];
    int i, j;
    SInt32 num1;
    SInt32 num2;
    SInt32 div;
    TBoolean decimal = false;

    j = 0;
    i = 0;

    while (str[i] != '\0')
    {
        if (str[i] == '.')
        {
            decimal = true;
            i++;
        }

        if (decimal)
        {
            decm[j] = str[i];
            decm[j + 1] = '\0';
            j++;
        }
        else
        {
            intg[i] = str[i];
            intg[i + 1] = '\0';
        }

        i++;
    }

    if (!decimal)
    {
        StringToNum(intg, &num1);
        *number = num1;
    }
    else
    {
        StringToNum(intg, &num1);
        StringToNum(decm, &num2);

        div = 1;
        i = 0;

        while (decm[i] != '\0')
        {
            div = div * 10;
            i++;
        }

        *number = (float)num2 / (float)div;

        *number += num1;
    }
}

// ----------------------------------------------------------------- //
void tb_NumToString(long number, char str[kStringLength])
// ----------------------------------------------------------------- //

{
    Str255 pStr;

    NumToString(number, pStr);
    tb_PascaltoCStr(pStr, str);
}

// ----------------------------------------------------------------- //
void tb_IntegerToString(long number, char str1[kStringLength])
// ----------------------------------------------------------------- //

{
    long i, j, k, l, z, count;

    if (number > 1000000000) // 018
    {
        strcpy(str1, "OOR");
        return;
    }

    i = 1;

    j = 0;

    if (number < 0)
        number = fabs(number);

    if (number == 0)
    {
        str1[0] = '0';
        str1[1] = '\0';
        return;
    }

    while (number >= i)
    {
        j++;
        i *= 10;
    }

    if (j)
    {
        k = 1;

        for (z = 1; z < j; z++)
            k *= 10;

        for (count = 0; count < j; count++)
        {
            l = number / k;

            if (l == 0)
                str1[count] = '0';

            if (l == 1)
                str1[count] = '1';

            if (l == 2)
                str1[count] = '2';

            if (l == 3)
                str1[count] = '3';

            if (l == 4)
                str1[count] = '4';

            if (l == 5)
                str1[count] = '5';

            if (l == 6)
                str1[count] = '6';

            if (l == 7)
                str1[count] = '7';

            if (l == 8)
                str1[count] = '8';

            if (l == 9)
                str1[count] = '9';

            number -= l * k;

            k /= 10;
        }
    }

    str1[j] = '\0';
}

// ----------------------------------------------------------------- //
void tb_GetFontInfo(TBitmap dstBitmap, short *maxAscent, short *maxDescent)
// ----------------------------------------------------------------- //

{
    FontInfo info;

    GetGWorld(&tbsavedPort, &tbsavedDevice);

    if (dstBitmap > 4999)
        SetPortWindowPort(win[dstBitmap - 5000]);
    else
        SetGWorld(gw[dstBitmap], nil);

    GetFontInfo(&info);

    *maxAscent = info.ascent;

    *maxDescent = info.descent;

    SetGWorld(tbsavedPort, tbsavedDevice);
}

// ----------------------------------------------------------------- //
int tb_StringWidth(TBitmap dstBitmap, char s[kStringLength])
// ----------------------------------------------------------------- //

{

    Str255 ps;
    int w = 0;

    tb_CtoPStr255((char *)s, (unsigned char *)ps);
    GetGWorld(&tbsavedPort, &tbsavedDevice);

    if (dstBitmap > 4999)
    {
        SetPortWindowPort(win[dstBitmap - 5000]);
        w = StringWidth(ps);
    }
    else
    {
        SetGWorld(gw[dstBitmap], nil);
        w = StringWidth(ps);
    }

    SetGWorld(tbsavedPort, tbsavedDevice);

    return (w);
}

// ----------------------------------------------------------------- //
void tb_DrawNumber(TBitmap dstBitmap, int h, int v, long n, int justify)
// ----------------------------------------------------------------- //

{

    Str255 ps;
    char s[kStringLength];

    // tb_IntegerToString(n,    s);

    tb_NumToString(n, s);

    if (justify == tb_Left)
        h = h;

    if (justify == tb_Center)
        h = h - (tb_StringWidth(dstBitmap, s) / 2);

    if (justify == tb_Right)
        h = h - tb_StringWidth(dstBitmap, s);

    tb_CtoPStr255((char *)s, (unsigned char *)ps);

    GetGWorld(&tbsavedPort, &tbsavedDevice);

    if (dstBitmap > 4999)
    {
        SetPortWindowPort(win[dstBitmap - 5000]);
        RGBForeColor(&winForeColor[dstBitmap - 5000]);
        RGBBackColor(&winBackColor[dstBitmap - 5000]);
        MoveTo(h, v);
        DrawString(ps);
    }
    else
    {
        SetGWorld(gw[dstBitmap], nil);
        RGBForeColor(&gwForeColor[dstBitmap]);
        RGBBackColor(&gwBackColor[dstBitmap]);
        MoveTo(h, v);
        DrawString(ps);
    }

    RGBForeColor(&myBlack);

    RGBBackColor(&myWhite);
    SetGWorld(tbsavedPort, tbsavedDevice);
}

// ----------------------------------------------------------------- //
void tb_DrawString(TBitmap dstBitmap, int h, int v, const char s[kStringLength])
// ----------------------------------------------------------------- //

{

    Str255 ps;

    tb_CtoPStr255((char *)s, (unsigned char *)ps);
    GetGWorld(&tbsavedPort, &tbsavedDevice);

    if (dstBitmap > 4999)
    {
        SetPortWindowPort(win[dstBitmap - 5000]);
        RGBForeColor(&winForeColor[dstBitmap - 5000]);
        RGBBackColor(&winBackColor[dstBitmap - 5000]);
        MoveTo(h, v);
        DrawString(ps);
    }
    else
    {
        SetGWorld(gw[dstBitmap], nil);
        RGBForeColor(&gwForeColor[dstBitmap]);
        RGBBackColor(&gwBackColor[dstBitmap]);
        MoveTo(h, v);
        DrawString(ps);
    }

    RGBForeColor(&myBlack);

    RGBBackColor(&myWhite);
    SetGWorld(tbsavedPort, tbsavedDevice);
}

// ----------------------------------------------------------------- //
void tb_SetFontTransfer(TBitmap dstBitmap, int transfer)
// ----------------------------------------------------------------- //

{

    GetGWorld(&tbsavedPort, &tbsavedDevice);

    if (dstBitmap > 4999)
    {
        SetPortWindowPort(win[dstBitmap - 5000]);

        if (transfer == tb_TextOr)
            TextMode(srcOr);

        if (transfer == tb_TextCopy)
            TextMode(srcCopy);
    }
    else
    {
        SetGWorld(gw[dstBitmap], nil);

        if (transfer == tb_TextOr)
            TextMode(srcOr);

        if (transfer == tb_TextCopy)
            TextMode(srcCopy);
    }

    SetGWorld(tbsavedPort, tbsavedDevice);
}

// ----------------------------------------------------------------- //
void tb_SetFontStyle(TBitmap dstBitmap, int style)
// ----------------------------------------------------------------- //

{
    int theStyle = style;

    GetGWorld(&tbsavedPort, &tbsavedDevice);

    if (dstBitmap > 4999)
    {
        SetPortWindowPort(win[dstBitmap - 5000]);
        TextFace(0);

        if (theStyle >= tb_Underline)
        {
            TextFace(underline);
            theStyle = theStyle - tb_Underline;
        }

        if (theStyle >= tb_Shadow)
        {
            TextFace(shadow);
            theStyle = theStyle - tb_Shadow;
        }

        if (theStyle >= tb_Outline)
        {
            TextFace(outline);
            theStyle = theStyle - tb_Outline;
        }

        if (theStyle >= tb_Italic)
        {
            TextFace(italic);
            theStyle = theStyle - tb_Italic;
        }

        if (theStyle >= tb_Bold)
        {
            TextFace(bold);
            theStyle = theStyle - tb_Bold;
        }
    }
    else
    {
        SetGWorld(gw[dstBitmap], nil);
        TextFace(0);

        if (theStyle >= tb_Underline)
        {
            TextFace(underline);
            theStyle = theStyle - tb_Underline;
        }

        if (theStyle >= tb_Shadow)
        {
            TextFace(shadow);
            theStyle = theStyle - tb_Shadow;
        }

        if (theStyle >= tb_Outline)
        {
            TextFace(outline);
            theStyle = theStyle - tb_Outline;
        }

        if (theStyle >= tb_Italic)
        {
            TextFace(italic);
            theStyle = theStyle - tb_Italic;
        }

        if (theStyle >= tb_Bold)
        {
            TextFace(bold);
            theStyle = theStyle - tb_Bold;
        }
    }

    SetGWorld(tbsavedPort, tbsavedDevice);
}

// ----------------------------------------------------------------- //
void tb_SetFont(TBitmap dstBitmap, int theFont)
// ----------------------------------------------------------------- //

{

    GetGWorld(&tbsavedPort, &tbsavedDevice);

    if (dstBitmap > 4999)
    {
        SetPortWindowPort(win[dstBitmap - 5000]);
        TextFont(theFont);
    }
    else
    {
        SetGWorld(gw[dstBitmap], nil);
        TextFont(theFont);
    }

    SetGWorld(tbsavedPort, tbsavedDevice);
}

// ----------------------------------------------------------------- //
void tb_SetFontSize(TBitmap dstBitmap, int theSize)
// ----------------------------------------------------------------- //

{

    GetGWorld(&tbsavedPort, &tbsavedDevice);

    if (dstBitmap > 4999)
    {
        SetPortWindowPort(win[dstBitmap - 5000]);
        TextSize(theSize);
    }
    else
    {
        SetGWorld(gw[dstBitmap], nil);
        TextSize(theSize);
    }

    SetGWorld(tbsavedPort, tbsavedDevice);
}

// ----------------------------------------------------------------- //
void tb_SetForeColor(TBitmap dstBitmap, UInt16 red, UInt16 green, UInt16 blue)
// ----------------------------------------------------------------- //

{

    // GetGWorld(&tbsavedPort, &tbsavedDevice);
    if (dstBitmap > 4999)
    {
        winForeColor[dstBitmap - 5000].red = red;
        winForeColor[dstBitmap - 5000].green = green;
        winForeColor[dstBitmap - 5000].blue = blue;
        // SetPort(win[dstBitmap-5000]);
        // RGBForeColor(&winForeColor[dstBitmap-5000]);
    }
    else
    {
        gwForeColor[dstBitmap].red = red;
        gwForeColor[dstBitmap].green = green;
        gwForeColor[dstBitmap].blue = blue;
        // SetGWorld(gw[dstBitmap], nil);
        // RGBForeColor(&gwForeColor[dstBitmap]);
    }

    // SetGWorld(tbsavedPort, tbsavedDevice);
}

// ----------------------------------------------------------------- //
void tb_SetBackColor(TBitmap dstBitmap, unsigned int red, unsigned int green, unsigned int blue)
// ----------------------------------------------------------------- //

{

    // GetGWorld(&tbsavedPort, &tbsavedDevice);
    if (dstBitmap > 4999)
    {
        winBackColor[dstBitmap - 5000].red = red;
        winBackColor[dstBitmap - 5000].green = green;
        winBackColor[dstBitmap - 5000].blue = blue;
        // SetPort(win[dstBitmap-5000]);
        // RGBBackColor(&winBackColor[dstBitmap-5000]);
    }
    else
    {
        gwBackColor[dstBitmap].red = red;
        gwBackColor[dstBitmap].green = green;
        gwBackColor[dstBitmap].blue = blue;
        // SetGWorld(gw[dstBitmap], nil);
        // RGBBackColor(&gwBackColor[dstBitmap]);
    }

    // SetGWorld(tbsavedPort, tbsavedDevice);
}

// ----------------------------------------------------------------- //
int tb_DoDialog(int id)
// ----------------------------------------------------------------- //

{
    DialogPtr Dialog;
    short itemHit = 0;

    // GetGWorld(&tbsavedPort, &tbsavedDevice);
    // anub xcode flags this as using an rvalue here from the return of the cast but it still builds
    GetPort((GrafPtr *)&tbsavedPort);
    // Modal dialogs should not inherit gameplay cursor state.
    tb_SetCursor(0);
    Dialog = GetNewDialog(id, nil, (WindowPtr)-1L);

    if (Dialog != NULL)
    {
        SetPortWindowPort(GetDialogWindow(Dialog));
        ShowWindow(GetDialogWindow(Dialog));

        while (itemHit < 1)
            ModalDialog((ModalFilterUPP)myGenericFilter, &itemHit);

        SetGWorld(tbsavedPort, tbsavedDevice);

        DisposeDialog(Dialog);

        return (itemHit);
    }

    // SetGWorld(tbsavedPort, tbsavedDevice);
    // SetPortWindowPort((GrafPtr)tbsavedPort);
    SetPortWindowPort(GetWindowFromPort(tbsavedPort));

    return (itemHit);
}

// ----------------------------------------------------------------- //
int tb_OpenPartyFileForOutput(char filename[kStringLength])
// ----------------------------------------------------------------- //

{
    int Error;
    long DirID;
    FSSpec Spec;
    short vRefNum;
    Str255 name;

    tb_CtoPStr255((char *)filename, (unsigned char *)name);
    Error = FindFolder(kOnSystemDisk, 'pref', true, &vRefNum, &DirID);

    if (Error != noErr)
        return (-1);

    Error = FSMakeFSSpec(vRefNum, DirID, name, &Spec);

    Error = FSpDelete(&Spec);

    Error = FSpCreate(&Spec, Creator, 'pref', iuSystemScript);

    if (Error != noErr)
        return (-1);

    Error = FSpOpenDF(&Spec, fsRdWrShPerm, &refNum);

    if (Error != noErr)
    {
        Error = FSpDelete(&Spec);
        return (-1);
    }

    return (0);
}

// ----------------------------------------------------------------- //
int tb_OpenPartyFileForInput(char filename[kStringLength])
// ----------------------------------------------------------------- //

{
    int Error;
    long DirID;
    FSSpec Spec;
    short vRefNum;
    Str255 name = {0};  // Initialize to prevent crashes from garbage length byte

    tb_CtoPStr255((char *)filename, (unsigned char *)name);
    Error = FindFolder(kOnSystemDisk, 'pref', false, &vRefNum, &DirID);
    Error = FSMakeFSSpec(vRefNum, DirID, name, &Spec);
    Error = FSpOpenDF(&Spec, fsRdPerm, &refNum);

    if (Error != noErr)
    {
        Error = FSpDelete(&Spec);
        return (-1);
    }

    return (0);
}

// ----------------------------------------------------------------- //
int tb_OpenPrefsForOutput(void)
// ----------------------------------------------------------------- //

{
#if defined(__APPLE__)
    return tb_OpenNativePrefsFile(true);
#else
    int Error;
    long DirID;
    FSSpec Spec;
    short vRefNum;

    Error = FindFolder(kOnSystemDisk, 'pref', true, &vRefNum, &DirID);

    if (Error != noErr)
        return (-1);

    Error = FSMakeFSSpec(vRefNum, DirID, PrefsName, &Spec);

    Error = FSpDelete(&Spec);

    Error = FSpCreate(&Spec, Creator, 'pref', iuSystemScript);

    if (Error != noErr)
        return (-1);

    Error = FSpOpenDF(&Spec, fsRdWrShPerm, &refNum);

    if (Error != noErr)
    {
        Error = FSpDelete(&Spec);
        return (-1);
    }

    return (0);
#endif
}

// ----------------------------------------------------------------- //
int tb_OpenPrefsForInput(void)
// ----------------------------------------------------------------- //

{
#if defined(__APPLE__)
    return tb_OpenNativePrefsFile(false);
#else
    int Error;
    long DirID;
    FSSpec Spec;
    short vRefNum;

    Error = FindFolder(kOnSystemDisk, 'pref', false, &vRefNum, &DirID);
    Error = FSMakeFSSpec(vRefNum, DirID, PrefsName, &Spec);
    Error = FSpOpenDF(&Spec, fsRdPerm, &refNum);

    if (Error != noErr)
    {
        Error = FSpDelete(&Spec);
        return (-1);
    }

    return (0);
#endif
}

// ----------------------------------------------------------------- //
void tb_Beep(int sound)
// ----------------------------------------------------------------- //

{
    NMRec theNot;
    Handle theHnd;

    theNot.qType = nmType;
    theNot.nmMark = 1;
    theNot.nmIcon = NULL;

    if (sound == 0)
        theNot.nmSound = NULL;
    else
    {
        theHnd = GetResource('snd ', sound);

        if (theHnd == NULL)
            SysBeep(0);

        theNot.nmSound = theHnd;
    }

    theNot.nmStr = NULL;

    theNot.nmResp = NULL;

    if (applicationSuspended && backgroundnotification)
    {
        if (NMInstall(&theNot) == noErr)
        {
            if (sound == 0)
                SysBeep(0);

            NMRemove(&theNot);

            if (sound != 0)
                ReleaseResource(theHnd);
        }
    }
    else
    {
        if (sound == 0)
            SysBeep(0);
        else
            tb_PlaySound(sound);
    }
}

// ----------------------------------------------------------------- //
void tb_AlertMessage(char alertMess[kStringLength])
// ----------------------------------------------------------------- //

{

    DialogPtr d;
    short itemHit = 0;
    Str255 s;

    // DrawEverything();
    GetGWorld(&tbsavedPort, &tbsavedDevice);
    tb_CtoPStr255((char *)alertMess, (unsigned char *)s);
    SysBeep(0);
    // Alerts always present neutral arrow cursor for predictable dismissal.
    tb_SetCursor(0);
    d = GetNewDialog(132, nil, (WindowPtr)-1L);
    SetPortWindowPort(GetDialogWindow(d));
    ShowWindow(GetDialogWindow(d));
    ParamText(s, "", "", "");

    while (itemHit != 1)
        ModalDialog(nil, &itemHit);

    // ModalDialog((ModalFilterUPP)myGenericFilter, &itemHit);
    SetGWorld(tbsavedPort, tbsavedDevice);

    DisposeDialog(d);
}

// ----------------------------------------------------------------- //
void tb_AlertMessage2(char alertMess1[kStringLength], char alertMess2[kStringLength])
// ----------------------------------------------------------------- //

{

    DialogPtr d;
    short itemHit = 0;
    Str255 s;
    Str255 t;

    // DrawEverything();

    GetGWorld(&tbsavedPort, &tbsavedDevice);
    tb_CtoPStr255((char *)alertMess1, (unsigned char *)s);
    tb_CtoPStr255((char *)alertMess2, (unsigned char *)t);
    // Alerts always present neutral arrow cursor for predictable dismissal.
    tb_SetCursor(0);
    d = GetNewDialog(163, nil, (WindowPtr)-1L);
    SetPortWindowPort(GetDialogWindow(d));
    ShowWindow(GetDialogWindow(d));
    ParamText(s, t, "", "");

    while (itemHit != 1)
        ModalDialog((ModalFilterUPP)myGenericFilter, &itemHit);

    SetGWorld(tbsavedPort, tbsavedDevice);

    DisposeDialog(d);
}

// ----------------------------------------------------------------- //
int tb_AlertMessage3(int id, char alertMess[kStringLength])
// ----------------------------------------------------------------- //

{

    DialogPtr d;
    short itemHit = 0;
    Str255 s;

    // DrawEverything();
    GetGWorld(&tbsavedPort, &tbsavedDevice);
    tb_CtoPStr255((char *)alertMess, (unsigned char *)s);
    SysBeep(0);
    // Alerts always present neutral arrow cursor for predictable dismissal.
    tb_SetCursor(0);
    d = GetNewDialog(id, nil, (WindowPtr)-1L);
    SetPortWindowPort(GetDialogWindow(d));
    ShowWindow(GetDialogWindow(d));
    ParamText(s, "", "", "");

    while (itemHit < 1)
        ModalDialog((ModalFilterUPP)myGenericFilter, &itemHit);

    SetGWorld(tbsavedPort, tbsavedDevice);

    DisposeDialog(d);

    return (itemHit);
}

// ----------------------------------------------------------------- //
void tb_SetWindowTitle(int theWindow, char WindowTitle[kStringLength])
// ----------------------------------------------------------------- //

{

    Str255 Title;
    Str255 OldName;
    
    // Cast Str255 (char[]) to unsigned char for tb_PascalStringsEqual

    tb_CtoPStr255((char *)WindowTitle, (unsigned char *)Title);
    GetWTitle(win[theWindow - 5000], OldName);

    if (tb_PascalStringsEqual((unsigned char*)OldName, (unsigned char*)Title))
        return;

    SetWTitle(win[theWindow - 5000], Title);
}
/*
// ----------------------------------------------------------------- //
int tb_OpenOutputFile(char name[kStringLength], TBoolean PromptForName)
// ----------------------------------------------------------------- //

{

    Str255 filename;
    StandardFileReply reply;
    FSSpec temp;

    tb_CtoPStr255(name, filename);

    if ((PromptForName == true) || (tb_PascalStringsEqual(filename, "Untitled")))
    {
        // StandardPutFile("Save As?", filename, &reply);
        if (reply.sfGood)
        {
            currentFile = reply;

            if (reply.sfReplacing == true)
            {
                temp = currentFile.sfFile;
                Error = FSpDelete(&temp);

                if (Error != 0)
                {
                    tb_AlertMessage("Sorry, but I was unable to replace the selected file.  Try using a different filename.");
                    return (-1);
                }
            }

            Error = FSpCreate(&currentFile.sfFile, Creator, FileType, currentFile.sfScript);

            if (Error == dskFulErr)
            {
                tb_AlertMessage("Sorry, but I was unable to save the game because the disk is full.");
                return (-1);
            }

            if ((Error == wPrErr) || (Error == vLckdErr))
            {
                tb_AlertMessage("Sorry, but I was unable to save the game because the disk is locked.");
                return (-1);
            }

            if (Error != noErr)
            {
                tb_AlertMessage("Sorry, but I was unable to save the game because a disk error occured.");
                return (-1);
            }

            Error = FSpOpenDF(&currentFile.sfFile, fsRdWrPerm, &refNum);

            if (Error != noErr)
            {
                tb_AlertMessage("Sorry, but I was unable to save the game because a disk error occured.");
                return (-1);
            }

            tb_PascaltoCStr(currentFile.sfFile.name, name);
        }
        else
            return (-1);
    }
    else
        FSMakeFSSpec(0, 0, "obie world 2", &temp);

    Error = FSpCreate(&temp, Creator, FileType, smSystemScript);

    if (Error == dskFulErr)
    {
        tb_AlertMessage("Sorry, but I was unable to save the game because the disk is full.");
        return (-1);
    }

    if ((Error == wPrErr) || (Error == vLckdErr))
    {
        tb_AlertMessage("Sorry, but I was unable to save the game because the disk is locked.");
        return (-1);
    }

    if (Error != noErr)
    {
        tb_AlertMessage("Sorry, but I was unable to save the game because a disk error occured.");
        return (-1);
    }

    Error = FSpOpenDF(&temp, fsRdWrPerm, &refNum);

    if (Error != noErr)
    {
        tb_AlertMessage("Sorry, but I was unable to save the game because a disk error occured.");
        return (-1);
    }

    return (1);
}
*/
/*
// ----------------------------------------------------------------- //
int tb_OpenNamedInputFile(char filename[kStringLength])
// ----------------------------------------------------------------- //

{
    // SFTypeList                       typeList;
    // StandardFileReply            reply;
    Str255 name;
    // short                                vRefNum;
    // long                                     dirID;

    // AppRefNum = CurResFile();
    // FSpGetFileLocation(AppRefNum, &AppFSSpec);
    // tbCurrentvRefNum    =   AppFSSpec.vRefNum;
    // tbCurrentDirID      =   AppFSSpec.parID;

    tb_CtoPStr255(filename, name);
    // Error = HGetVol(NULL, &vRefNum, &dirID);
    FSMakeFSSpec(AppFSSpec.vRefNum, AppFSSpec.parID, name, &currentFile.sfFile);
    Error = FSpOpenDF(&currentFile.sfFile, fsRdPerm, &refNum);

    if (Error != noErr)
    {
        tb_AlertMessage("Sorry, but I was unable to open that game file because a disk error occured.");
        return (-1);
    }

    tb_PascaltoCStr(currentFile.sfFile.name, filename);

    return (1);
}
*/

// Todo: The original machoberin source had an ifdef PASCAL_TRUE, why is that?
// ----------------------------------------------------------------- //
// int tb_OpenInputFile(char * filename[kStringLength])
// ----------------------------------------------------------------- //

//{
// gs carbon
/*
    SFTypeList                      typeList;
    StandardFileReply           reply;

    typeList[0] = FileType;
    StandardGetFile(nil, 1, typeList, &reply);
    if (reply.sfGood)
        {
            currentFile=reply;
            Error=FSpOpenDF(&currentFile.sfFile, fsRdPerm, &refNum);
                if (Error!=noErr) { tb_AlertMessage("Sorry, but I was unable to open that game file because a disk error occured."); return (-1);   }
            tb_PascaltoCStr(currentFile.sfFile.name,filename);
        }
    else
        return (-1);

    return (1);
*/
//}

// ----------------------------------------------------------------- //
void tb_CloseFile(void)
// ----------------------------------------------------------------- //

{

    Error = FSClose(refNum);
}

// ----------------------------------------------------------------- //
int tb_WriteToFile(void *d, long s)
// ----------------------------------------------------------------- //

{

    // if (FileCheck!=-1) return (1);

#ifndef _WIN32  // FSWrite disabled on Windows
    Error = FSWrite(refNum, &s, (Ptr)d);
#else
    Error = noErr;  // Stub on Windows
#endif

    if (Error == noErr)
        return (0);

    // FileCheck=0;
    if (Error == dskFulErr)
    {
        tb_AlertMessage((char *)"Sorry, but I was unable to save the game file because the selected disk is full.");
        return (1);
    }

    tb_AlertMessage((char *)"Sorry, but I was unable to save the game file because a disk error occured.");

    return (1);
}

// ----------------------------------------------------------------- //
int tb_ReadFromFile(void *d, long s)
// ----------------------------------------------------------------- //

{
    OSErr e;

    e = FSRead(refNum, &s, (Ptr)d);

    if (e != noErr)
        return (1);

    return (0);
}

// ----------------------------------------------------------------- //
unsigned long tb_CurrentTick(void)
// ----------------------------------------------------------------- //

{

    return (TickCount());
}

// ----------------------------------------------------------------- //
void tb_WaitTick(unsigned long t)
// ----------------------------------------------------------------- //

{
    unsigned long dummy;

    Delay(t, &dummy);
}

// ----------------------------------------------------------------- //
unsigned long tb_CurrentMillisecond(void)
// ----------------------------------------------------------------- //

{
    double ms;
    unsigned long result = 0;
    UnsignedWide myTime;

    Microseconds(&myTime);

    // ms = ((((double) myTime->hi) * (4294967296.0)) + myTime->lo)/1000;
    ms = ((((double)myTime.hi) * (4294967296.0)) + myTime.lo) / 1000;
    result = ((unsigned long)ms);

    if (result > (ULONG_MAX - 4000))
        result = 0;

    return (result);
}

// ----------------------------------------------------------------- //
void tb_Wait(unsigned long ms)
// ----------------------------------------------------------------- //

{

    unsigned long myStart = tb_CurrentMillisecond();
    unsigned long myEnd = myStart + ms;
    ;

    do
    {
        tb_Idle();
    } while (tb_CurrentMillisecond() < myEnd);
}

// ----------------------------------------------------------------- //
void tb_SetClip(TBitmap dstBitmap, TRect *crect)
// ----------------------------------------------------------------- //

{

    GetGWorld(&tbsavedPort, &tbsavedDevice);

    if (dstBitmap > 4999)
    {
        SetPortWindowPort(win[dstBitmap - 5000]);
        ClipRect(crect);
    }
    else
    {
        // LockPixels(GetGWorldPixMap(gw[dstBitmap]));
        SetGWorld(gw[dstBitmap], nil);
        ClipRect(crect);
        // UnlockPixels(GetGWorldPixMap(gw[dstBitmap]));
    }

    SetGWorld(tbsavedPort, tbsavedDevice);

    return;
}

// ----------------------------------------------------------------- //
void tb_Rectangle(TBitmap Bitmap, TRect *drect)
// ----------------------------------------------------------------- //

{

#if (Debug == true)

    if ((Bitmap < 5000) && (gwFree[Bitmap] == true))
    {
        tb_DisplayError("tb_Rectangle:  Illegal destination bitmap.");
        return;
    }

    if ((Bitmap > 4999) && (winFree[Bitmap - 5000] == true))
    {
        tb_DisplayError("tb_Rectangle:  Illegal destination window.");
        return;
    }

    if ((Bitmap < 5000) && ((Bitmap < 0) || (Bitmap >= MaxGWorlds)))
    {
        tb_DisplayError("tb_Rectangle:  Illegal destination bitmap bounds.");
        return;
    }

    if ((Bitmap >= MaxGWorlds) && ((Bitmap < 5000) || (Bitmap >= 5000 + MaxWindows)))
    {
        tb_DisplayError("tb_Rectangle:  Illegal destination windows bounds.");
        return;
    }

#endif

    if (Bitmap > 4999)
    {

#if (Debug == true)

        if (win[Bitmap - 5000] == NULL)
        {
            tb_DisplayError("tb_Rectangle:  Null window.");
            return;
        }

#endif

        GetGWorld(&tbsavedPort, &tbsavedDevice);

        SetPortWindowPort(win[Bitmap - 5000]);

        RGBForeColor(&myWhite);

        PaintRect(drect);

        RGBForeColor(&myBlack);

        RGBBackColor(&myWhite);

        SetGWorld(tbsavedPort, tbsavedDevice);
    }
    else
    {

#if (Debug == true)

        if (gw[Bitmap] == NULL)
        {
            tb_DisplayError("tb_Rectangle:  Null GWorld.");
            return;
        }

#endif

        GetGWorld(&tbsavedPort, &tbsavedDevice);

        // LockPixels(GetGWorldPixMap(gw[Bitmap]));
        SetGWorld(gw[Bitmap], nil);

        RGBForeColor(&myWhite);

        PaintRect(drect);

        // UnlockPixels(GetGWorldPixMap(gw[Bitmap]));
        RGBForeColor(&myBlack);

        RGBBackColor(&myWhite);

        SetGWorld(tbsavedPort, tbsavedDevice);
    }

    return;
}

// ----------------------------------------------------------------- //
void tb_Line(TBitmap dstBitmap, int h1, int v1, int h2, int v2, int width)
// ----------------------------------------------------------------- //

{

    GetGWorld(&tbsavedPort, &tbsavedDevice);

    if (dstBitmap > 4999)
    {
        SetPortWindowPort(win[dstBitmap - 5000]);
        RGBForeColor(&winForeColor[dstBitmap - 5000]);
        RGBBackColor(&winBackColor[dstBitmap - 5000]);
        PenSize(width, width);
        MoveTo(h1, v1);
        LineTo(h2, v2);
        RGBForeColor(&myBlack);
        RGBBackColor(&myWhite);
    }
    else
    {
        SetGWorld(gw[dstBitmap], nil);
        RGBForeColor(&gwForeColor[dstBitmap]);
        RGBBackColor(&gwBackColor[dstBitmap]);
        PenSize(width, width);
        MoveTo(h1, v1);
        LineTo(h2, v2);
        RGBForeColor(&myBlack);
        RGBBackColor(&myWhite);
    }

    SetGWorld(tbsavedPort, tbsavedDevice);

    return;
}

// ----------------------------------------------------------------- //
void tb_EraseRect(TBitmap dstBitmap, TRect *drect)
// ----------------------------------------------------------------- //

{

    GetGWorld(&tbsavedPort, &tbsavedDevice);

    if (dstBitmap > 4999)
    {
        SetPortWindowPort(win[dstBitmap - 5000]);
        EraseRect(drect);
    }
    else
    {
        SetGWorld(gw[dstBitmap], nil);
        EraseRect(drect);
    }

    SetGWorld(tbsavedPort, tbsavedDevice);

    return;
}

// ----------------------------------------------------------------- //
void tb_PaintRect(TBitmap dstBitmap, TRect *drect)
// ----------------------------------------------------------------- //

{

    GetGWorld(&tbsavedPort, &tbsavedDevice);

    if (dstBitmap > 4999)
    {
        SetPortWindowPort(win[dstBitmap - 5000]);
        RGBForeColor(&winForeColor[dstBitmap - 5000]);
        RGBBackColor(&winBackColor[dstBitmap - 5000]);
        PaintRect(drect);
        RGBForeColor(&myBlack);
        RGBBackColor(&myWhite);
    }
    else
    {
        SetGWorld(gw[dstBitmap], nil);
        RGBForeColor(&gwForeColor[dstBitmap]);
        RGBBackColor(&gwBackColor[dstBitmap]);
        PaintRect(drect);
        RGBForeColor(&myBlack);
        RGBBackColor(&myWhite);
    }

    SetGWorld(tbsavedPort, tbsavedDevice);

    return;
}

// ----------------------------------------------------------------- //
void tb_FillRect(TBitmap dstBitmap, short PatternID, TRect *drect)
// ----------------------------------------------------------------- //

{
    PixPatHandle pat;

    pat = GetPixPat(PatternID);

    if (pat != nil)
    {
        GetGWorld(&tbsavedPort, &tbsavedDevice);

        if (dstBitmap > 4999)
        {
            SetPortWindowPort(win[dstBitmap - 5000]);
            RGBForeColor(&winForeColor[dstBitmap - 5000]);
            RGBBackColor(&winBackColor[dstBitmap - 5000]);
            FillCRect(drect, pat);
            RGBForeColor(&myBlack);
            RGBBackColor(&myWhite);
        }
        else
        {
            SetGWorld(gw[dstBitmap], nil);
            RGBForeColor(&gwForeColor[dstBitmap]);
            RGBBackColor(&gwBackColor[dstBitmap]);
            PaintRect(drect);
            FillCRect(drect, pat);
            RGBForeColor(&myBlack);
            RGBBackColor(&myWhite);
        }

        SetGWorld(tbsavedPort, tbsavedDevice);

        DisposePixPat(pat);
    }

    return;
}

// ----------------------------------------------------------------- //
void tb_FrameRect(TBitmap dstBitmap, TRect *drect)
// ----------------------------------------------------------------- //

{

    GetGWorld(&tbsavedPort, &tbsavedDevice);

    if (dstBitmap > 4999)
    {
        SetPortWindowPort(win[dstBitmap - 5000]);
        RGBForeColor(&winForeColor[dstBitmap - 5000]);
        RGBBackColor(&winBackColor[dstBitmap - 5000]);
        FrameRect(drect);
        RGBForeColor(&myBlack);
        RGBBackColor(&myWhite);
    }
    else
    {
        // LockPixels(GetGWorldPixMap(gw[dstBitmap]));
        SetGWorld(gw[dstBitmap], nil);
        RGBForeColor(&gwForeColor[dstBitmap]);
        RGBBackColor(&gwBackColor[dstBitmap]);
        FrameRect(drect);
        // UnlockPixels(GetGWorldPixMap(gw[dstBitmap]));
        RGBForeColor(&myBlack);
        RGBBackColor(&myWhite);
    }

    SetGWorld(tbsavedPort, tbsavedDevice);

    return;
}

// ----------------------------------------------------------------- //
void tb_GetLocalMousePosition(TBitmap theWindow, TPoint *pt)
// ----------------------------------------------------------------- //

{
    if (!pt) {
        return;
    }

    GetGWorld(&tbsavedPort, &tbsavedDevice);

    if (theWindow > 4999)
    {
        // Use canonical GetMouse conversion for consistent
        // local-coordinate behavior for the target window.
        SetPortWindowPort(win[theWindow - 5000]);
        GetMouse(pt);
    }
    else
    {
        pt->h = 0;
        pt->v = 0;
    }

    SetGWorld(tbsavedPort, tbsavedDevice);
}

// ----------------------------------------------------------------- //
TBoolean tb_LocalPointInContent(TBitmap theWindow, TPoint pt)
// ----------------------------------------------------------------- //

{
    WindowPtr wp;
    short windowPart;
    int match = -1;
    TBoolean mouseInContent = false;
    TPoint globalPt;

    GetGWorld(&tbsavedPort, &tbsavedDevice);

    if (theWindow > 4999)
    {
        SetPortWindowPort(win[theWindow - 5000]);
        globalPt = pt;
        LocalToGlobal(&globalPt);
        windowPart = FindWindow(globalPt, &wp);
        match = tb_GetWindowMatch(wp);

        if (match != theWindow)
            mouseInContent = false;
        else if (windowPart == inDesk || windowPart == inMenuBar)
            mouseInContent = false;
        else
            // The caller only needs to know whether the pointer is still over the
            // target window rather than some other window/menu surface. Downstream
            // play-area checks (`playScreenRect`) handle the stricter gameplay gate.
            mouseInContent = true;

    }

    SetGWorld(tbsavedPort, tbsavedDevice);

    return (mouseInContent);
}

// ----------------------------------------------------------------- //
int tb_Trunc(double x)
// ----------------------------------------------------------------- //

{

    long y;

    y = x;
    return (int)(y);
}

// ----------------------------------------------------------------- //
// int tb_Round(double x)
// ----------------------------------------------------------------- //

//{

// long y;

// y = x;
// x = x - y;

// if(x > .5)
// return(y + 1);
// else
// return(y);

// return ((int)(x+0.5));

//}

// ----------------------------------------------------------------- //
void tb_Idle(void)
// ----------------------------------------------------------------- //

{
    if (!usingX)
    {
        return;
    }

    // Yield without dequeuing events from the Mac event conversion path.
    // This keeps held-button loops responsive without consuming queued clicks.
    SDL_PumpEvents();
    SDL_Delay(1);
}

// ----------------------------------------------------------------- //
void tb_DisplayError(char errMess[kStringLength])
// ----------------------------------------------------------------- //

{

    DialogPtr d;
    short itemHit = 0;
    Str255 s;

    GetGWorld(&tbsavedPort, &tbsavedDevice);
    tb_CtoPStr255((char *)errMess, (unsigned char *)s);
    SysBeep(0);
    // Error dialogs force neutral arrow so clicks align with dialog affordances.
    tb_SetCursor(0);
    d = GetNewDialog(128, nil, (WindowPtr)-1L);
    SetPortWindowPort(GetDialogWindow(d));
    ShowWindow(GetDialogWindow(d));
    ParamText(s, "", "", "");

    while (itemHit != 1)
        ModalDialog(nil, &itemHit);

    SetGWorld(tbsavedPort, tbsavedDevice);

    DisposeDialog(d);

    // tb_Halt();
}

// ----------------------------------------------------------------- //
void tb_SetCursor(short id)
// ----------------------------------------------------------------- //

{
    int i;

    // if (id==previousCursor)
    // return;

    // Cursor 140 is the pathfinding/watch cursor; yield once so long path-hold
    // loops stay responsive while this cursor is active.
    if (id == 140)
        tb_Idle();

    if (id == 0)
    {
        // Cursor 0 is the neutral system arrow.
        // Route neutral resets through SetCCursor(NULL) so cursor cache state is
        // cleared and re-entering the same custom cursor ID re-applies correctly.
        SetCCursor(nil);
        previousCursor = 0;
        return;
    }

    // Reuse an already loaded custom cursor if we have this resource cached.
    for (i = 0; i < MaxCursors; i++)
        if (curID[i] == id)
            if (cur[i] != nil)
            {
                SetCCursor(cur[i]);
                previousCursor = id;
                return;
            };

    // First use of this cursor ID: load from 'crsr' resources and cache it.
    for (i = 0; i < MaxCursors; i++)
        if (curID[i] == 0)
        {
            cur[i] = GetCCursor(id);

            if (cur[i] != nil)
            {
                curID[i] = id;
                SetCCursor(cur[i]);
                previousCursor = id;
            }

            return;
        }

    // No cache slot available; mark as unresolved so next request retries.
    previousCursor = -1;
}

// ----------------------------------------------------------------- //
void tb_PlaySound(int id)
// ----------------------------------------------------------------- //

{

    if (applicationSuspended)
        return;

    // if (tb_SoundOn==true)
    if (id != 0)
        PlayAsyncSound(id);
}

// ----------------------------------------------------------------- //
// int tb_Rnd (int min, int max)
// ----------------------------------------------------------------- //

//{

// return (((abs(Random())%(max-min+1))+min));

//}

// ----------------------------------------------------------------- //
void tb_GetClientRect(TWindow theWindow, TRect *crect)
// ----------------------------------------------------------------- //

{
    if (crect == NULL)
    {
        return;
    }

#if (Debug == true)

    if ((theWindow < 5000))
    {
        tb_DisplayError("tb_GetClientRect:  Illegal window reference.");
        return;
    }

    if (winFree[theWindow - 5000] == true)
    {
        tb_DisplayError("tb_GetClientRect:  Window is free.");
        return;
    }

#endif

    GetPortBounds((CGrafPtr)win[theWindow - 5000], crect);
}

// ----------------------------------------------------------------- //
void tb_GetWindowRect(TWindow theWindow, TRect *wrect)
// ----------------------------------------------------------------- //

{
    OSStatus Error;
    char debugStr[kStringLength];

#if (Debug == true)

    if ((theWindow < 5000))
    {
        tb_DisplayError("tb_GetWindowRect:  Illegal window reference.");
        return;
    }

    if (winFree[theWindow - 5000] == true)
    {
        tb_DisplayError("tb_GetWindowRect:  Window is free.");
        return;
    }

#endif

    Error = GetWindowBounds(win[theWindow - 5000], kWindowStructureRgn, wrect);

    if (Error != noErr)
    {
        tb_IntegerToString(Error, debugStr);
        fi_WriteToErrorLog(debugStr);
    }

    // *wrect = (*(((WindowPeek)win[theWindow-5000])->strucRgn))->rgnBBox;
    // tb_OffsetRect(wrect,-wrect->left,-wrect->top);

    //*wrect = ((((WindowPeek)win[theWindow-5000])->port.portRect));
}

// ----------------------------------------------------------------- //
TBoolean tb_IsButtonDown(void)
// ----------------------------------------------------------------- //

{
    // Use our Mac Classic API compatible tb_Button() function for consistent behavior
    return tb_Button();
}

// ----------------------------------------------------------------- //
void tb_GetMonitorRect(TRect *r)
// ----------------------------------------------------------------- //

{

    *r = screenBounds;
}

// ----------------------------------------------------------------- //
TBoolean tb_IsKeyDown(short KeyCode)
// ----------------------------------------------------------------- //

{
    KeyMap myKeyMap;
    short byteIndex;
    char theByte, theBit;
    char *thePointer;

    GetKeys(myKeyMap);
    byteIndex = KeyCode >> 3;
    thePointer = (char *)&myKeyMap[0];
    theByte = *(char *)(thePointer + byteIndex);
    theBit = 1L << (KeyCode & 7);
    return ((theByte & theBit) != 0);
}

// ----------------------------------------------------------------- //
int tb_InsertTheMenu(char *MenuTitle)
// ----------------------------------------------------------------- //

{

    int i;
    int found = -1;
    Str255 Title;

    tb_CtoPStr255((char *)MenuTitle, (unsigned char *)Title);

    for (i = 1; i < 10; i++)
        if (MenuFree[i] == true)
        {
            found = i;
            break;
        }

    if (found == -1)
        return (0);

    theMenus[found] = NewMenu(128 + found, Title);

    InsertMenu(theMenus[found], 0);

    DrawMenuBar();

    MenuFree[found] = false;

    return (128 + found);
}

// ----------------------------------------------------------------- //
int tb_InsertTheMenuItem(int theMenu, char *MenuItemTitle, char Key)
// ----------------------------------------------------------------- //

{

    Str255 Title;

    tb_CtoPStr255((char *)MenuItemTitle, (unsigned char *)Title);
    InsertMenuItem(theMenus[theMenu - 128], Title, 1000);

    if (Key != ' ')
        SetItemCmd(theMenus[theMenu - 128], CountMenuItems(theMenus[theMenu - 128]), (short)Key);

    return ((100 * theMenu) + CountMenuItems(theMenus[theMenu - 128]));
}

// ----------------------------------------------------------------- //
void tb_Halt(void)
// ----------------------------------------------------------------- //

{
    fi_WriteToErrorLog("tb_halt");

    ExitToShell();
}

// ----------------------------------------------------------------- //
int tb_SetWindowPtr(WindowPtr w)
// ----------------------------------------------------------------- //

{

    int i;
    int found = -1;

    for (i = 0; i < MaxWindows; i++)
        if (winFree[i])
        {
            found = i;
            break;
        }

    if (found == -1)
        return (WindowError);

    winFree[found] = false;

    win[found] = w;

    return (found + 5000);
}

// ----------------------------------------------------------------- //
int tb_OpenWindow(TRect *r, char *WindowTitle)
// ----------------------------------------------------------------- //

{

    int i;
    int found = -1;
    TRect t = *r;
    Str255 Title;
    TBoolean DragBar = true;

    tb_CtoPStr255((char *)WindowTitle, (unsigned char *)Title);

    for (i = 0; i < MaxWindows; i++)
        if (winFree[i])
        {
            found = i;
            break;
        }

    if (found == -1)
        return (WindowError);

    if (t.top < GetMBarHeight())
        OffsetRect(&t, 0, GetMBarHeight() + 18);

    if (DragBar == true)
        win[found] = NewCWindow(nil, &t, Title, true, noGrowDocProc, (WindowPtr)-1L, false, 0);
    else
        win[found] = NewCWindow(nil, &t, Title, true, plainDBox, (WindowPtr)-1L, false, 0);

    SetPortWindowPort(win[found]);

    ShowWindow(win[found]);

    SelectWindow(win[found]);

    winRect[found] = t;

    winFree[found] = false;

    return (found + 5000);
}

// ----------------------------------------------------------------- //
void tb_GetBitmapRect(TBitmap Bitmap, TRect *r)
// ----------------------------------------------------------------- //

{

    *r = gwRect[Bitmap];
}

// ----------------------------------------------------------------- //
int tb_GetBitmapWidth(TBitmap Bitmap)
// ----------------------------------------------------------------- //

{

    if (gwFree[Bitmap] == true)
        return (-1);

    return (gwRect[Bitmap].right - gwRect[Bitmap].left + 1);
}

// ----------------------------------------------------------------- //
int tb_GetBitmapHeight(TBitmap Bitmap)
// ----------------------------------------------------------------- //

{

    if (gwFree[Bitmap] == true)
        return (-1);

    return (gwRect[Bitmap].bottom - gwRect[Bitmap].top + 1);
}

// ----------------------------------------------------------------- //
void tb_CopyORMaskBitmapStd(TBitmap srcBitmap, TBitmap dstBitmap, TRect *srcRect, TRect *dstRect)
// ----------------------------------------------------------------- //

{
    /*
    GetGWorld(&tbsavedPort, &tbsavedDevice);
    if (dstBitmap>4999)
        {
            SetPortWindowPort(win[dstBitmap-5000]);
            RGBForeColor(&myBlack);
            RGBBackColor(&myWhite);
            CopyBits( GetPortBitMapForCopyBits( gw[srcBitmap] ), GetPortBitMapForCopyBits(GetWindowPort( win[dstBitmap-5000] )), srcRect, dstRect, srcOr, NULL );
        }
    else
        {
            #if (Debug==true)
                if (gw[srcBitmap]==NULL)
                    {
                        tb_DisplayError("tb_CopyBitmap:  Null source bitmap.");
                        SetGWorld(tbsavedPort, tbsavedDevice);
                        return;
                    }
                if (gw[dstBitmap]==NULL)
                    {
                        tb_DisplayError("tb_CopyBitmap:  Null destination bitmap.");
                        SetGWorld(tbsavedPort, tbsavedDevice);
                        return;
                    }
            #endif
            SetGWorld(gw[dstBitmap], nil);
            CopyBits( GetPortBitMapForCopyBits( gw[srcBitmap] ), GetPortBitMapForCopyBits( gw[dstBitmap] ), srcRect, dstRect, srcOr, NULL );
        }
    SetGWorld(tbsavedPort, tbsavedDevice);
    */
}

// ----------------------------------------------------------------- //
void tb_GetPixelRGB(int bitmap, int x, int y, unsigned int *r, unsigned int *g, unsigned int *b)
// ----------------------------------------------------------------- //

{

    /*if (bitmap>4999)
        {
            RGBColor            color;

            GetGWorld(&tbsavedPort, &tbsavedDevice);
            SetPortWindowPort(win[bitmap-5000]);
            GetCPixel(x,y, &color);
            *r=color.red;
            *g=color.green;
            *b=color.blue;
            SetGWorld(tbsavedPort, tbsavedDevice);
        }
    else
        {*/
    // POMME uses 32-bit ARGB format (4 bytes per pixel)
    UInt32 *myPixelPtr = (UInt32 *)(gwBaseAddress[bitmap] + (y * gwRowBytes[bitmap]) + (x * 4));
    
    UInt32 pixel = *myPixelPtr;
    // Extract ARGB32 channels: Red at bits 23-16, Green at 15-8, Blue at 7-0
    // Shift << 8 to convert from 8-bit (0-255) to 16-bit Mac RGBColor range (0-65535)
    *r = ((pixel >> 16) & 0xFF) << 8;  // Extract 8-bit red, shift to 16-bit range
    *g = ((pixel >> 8) & 0xFF) << 8;   // Extract 8-bit green, shift to 16-bit range
    *b = (pixel & 0xFF) << 8;          // Extract 8-bit blue, shift to 16-bit range
}

// ----------------------------------------------------------------- //
void tb_GetPixelGray(int bitmap, int x, int y, unsigned int *g)
// ----------------------------------------------------------------- //

{
    // POMME uses 32-bit ARGB format
    UInt32 *myPixelPtr = (UInt32 *)(gwBaseAddress[bitmap] + (y * gwRowBytes[bitmap]) + (x * 4));
    
    UInt32 pixel = *myPixelPtr;
    // Extract green channel (middle 8 bits) and shift to 16-bit range
    *g = ((pixel >> 8) & 0xFF) << 8;
}

// ----------------------------------------------------------------- //
void tb_SetWindowPixelRGB(int bitmap, int x, int y, unsigned int r, unsigned int g, unsigned int b)
// ----------------------------------------------------------------- //

{
    RGBColor color;

    GetGWorld(&tbsavedPort, &tbsavedDevice);
    SetPortWindowPort(win[bitmap - 5000]);
    color.red = r;
    color.green = g;
    color.blue = b;
    SetCPixel(x, y, &color);
    SetGWorld(tbsavedPort, tbsavedDevice);
}

// Helper: Get/Set pixel as ARGB32 (internal use)
// POMME uses 32-bit ARGB format: 0xAARRGGBB (Alpha, Red, Green, Blue - 8 bits each)
// Byte offset calculation: (x * 4) because each pixel is 4 bytes (32 bits)
static inline UInt32 tb_GetPixel32(int bitmap, int x, int y)
{
    UInt32 *ptr = (UInt32 *)(gwBaseAddress[bitmap] + (y * gwRowBytes[bitmap]) + (x * 4));
    return *ptr;
}

static inline void tb_SetPixel32(int bitmap, int x, int y, UInt32 argb)
{
    UInt32 *ptr = (UInt32 *)(gwBaseAddress[bitmap] + (y * gwRowBytes[bitmap]) + (x * 4));
    *ptr = argb;
}

// ----------------------------------------------------------------- //
void tb_SetPixelRGB(int bitmap, int x, int y, unsigned int r, unsigned int g, unsigned int b)
// ----------------------------------------------------------------- //

{
    if (x < gwRect[bitmap].left || x >= gwRect[bitmap].right ||
        y < gwRect[bitmap].top || y >= gwRect[bitmap].bottom)
    {
        return;
    }

    // POMME uses 32-bit ARGB format (not 16-bit like Mac Classic)
    // Input: Mac RGBColor uses 16-bit per channel (0-65535)
    // Output: ARGB32 uses 8-bit per channel (0-255)
    // Conversion: Shift right 8 bits to convert 16-bit → 8-bit
    UInt8 R = (r >> 8) & 0xFF;
    UInt8 G = (g >> 8) & 0xFF;
    UInt8 B = (b >> 8) & 0xFF;
    
    // Pack ARGB32: 0xAARRGGBB format
    // Alpha=0xFF (fully opaque), Red at bits 23-16, Green at 15-8, Blue at 7-0
    // 0xFF000000 = alpha channel (bits 31-24), always fully opaque for game graphics
    UInt32 *myPixelPtr = (UInt32 *)(gwBaseAddress[bitmap] + (y * gwRowBytes[bitmap]) + (x * 4));
    *myPixelPtr = 0xFF000000 | (R << 16) | (G << 8) | B;
}

// ----------------------------------------------------------------- //
void tb_ColorizeWorkSpace(int workBMP, int color, TRect *r)
// ----------------------------------------------------------------- //

{
    unsigned int red;
    unsigned int g;
    unsigned int b;
    int x;
    int y;

    if (playerDead)
        return;

    if ((workBMP < 0) || (workBMP >= MaxGWorlds)) // mod 8/4
    {
        fi_WriteToErrorLog("Work BMP out of range");
        return;
    }

    if (gwFree[workBMP]) // mod 8/4
    {
        fi_WriteToErrorLog("Work BMP free");
        return;
    }

    if (r->right > gwRect[workBMP].right)
    {
        fi_WriteToErrorLog("tb_ColorizeWorkSpace width out of range");
        return;
    }

    if (r->left < 0)
    {
        fi_WriteToErrorLog("tb_ColorizeWorkSpace height less than zero");
        return;
    }

    if (r->bottom > gwRect[workBMP].bottom)
    {
        fi_WriteToErrorLog("tb_ColorizeWorkSpace height out of range");
        return;
    }

    if (r->top < 0)
    {
        fi_WriteToErrorLog("tb_ColorizeWorkSpace height less than zero");
        return;
    }

    if (color == kLightBlue)
    {
        for (x = r->left; x < r->right; x++)
            for (y = r->top; y < r->bottom; y++)
            {
                UInt32 pixel = tb_GetPixel32(workBMP, x, y);
                // Extract 8-bit channels from ARGB32 (0xAARRGGBB)
                UInt8 pr = (pixel >> 16) & 0xFF;  // Red: bits 23-16
                UInt8 pg = (pixel >> 8) & 0xFF;   // Green: bits 15-8
                UInt8 pb = pixel & 0xFF;          // Blue: bits 7-0

                // Skip near-white pixels (brightness > 250 in all channels)
                if (pr > 250 && pg > 250 && pb > 250)
                    continue;

                UInt8 nr = (UInt8)(pr * 0.42);
                tb_SetPixel32(workBMP, x, y, 0xFF000000 | (nr << 16) | (pr << 8) | pr);
            }

        return;
    }

    if (color == kRed)
    {
        for (x = r->left; x < r->right; x++)
            for (y = r->top; y < r->bottom; y++)
            {
                UInt32 pixel = tb_GetPixel32(workBMP, x, y);
                UInt8 pr = (pixel >> 16) & 0xFF;
                UInt8 pg = (pixel >> 8) & 0xFF;
                UInt8 pb = pixel & 0xFF;

                if (pr > 250 && pg > 250 && pb > 250)
                    continue;

                tb_SetPixel32(workBMP, x, y, 0xFF000000 | (pr << 16));
            }

        return;
    }

    if (color == kGreen)
    {
        for (x = r->left; x < r->right; x++)
            for (y = r->top; y < r->bottom; y++)
            {
                UInt32 pixel = tb_GetPixel32(workBMP, x, y);
                UInt8 pr = (pixel >> 16) & 0xFF;
                UInt8 pg = (pixel >> 8) & 0xFF;
                UInt8 pb = pixel & 0xFF;

                if (pr > 250 && pg > 250 && pb > 250)
                    continue;

                tb_SetPixel32(workBMP, x, y, 0xFF000000 | (pr << 8));
            }

        return;
    }

    if (color == kBlue)
    {
        for (x = r->left; x < r->right; x++)
            for (y = r->top; y < r->bottom; y++)
            {
                UInt32 pixel = tb_GetPixel32(workBMP, x, y);
                UInt8 pr = (pixel >> 16) & 0xFF;
                UInt8 pg = (pixel >> 8) & 0xFF;
                UInt8 pb = pixel & 0xFF;

                if (pr > 250 && pg > 250 && pb > 250)
                    continue;

                tb_SetPixel32(workBMP, x, y, 0xFF000000 | pr);
            }

        return;
    }

    if (color == kBrown)
    {
        for (x = r->left; x < r->right; x++)
            for (y = r->top; y < r->bottom; y++)
            {
                UInt32 pixel = tb_GetPixel32(workBMP, x, y);
                UInt8 pr = (pixel >> 16) & 0xFF;
                UInt8 pg = (pixel >> 8) & 0xFF;
                UInt8 pb = pixel & 0xFF;

                if (pr > 250 && pg > 250 && pb > 250)
                    continue;

                UInt8 nr = pr;
                UInt8 ng = (UInt8)(pr * 0.50);
                tb_SetPixel32(workBMP, x, y, 0xFF000000 | (nr << 16) | (ng << 8));
            }

        return;
    }

    if (color == kBlack)
    {
        for (x = r->left; x < r->right; x++)
            for (y = r->top; y < r->bottom; y++)
            {
                UInt32 pixel = tb_GetPixel32(workBMP, x, y);
                UInt8 pr = (pixel >> 16) & 0xFF;
                UInt8 pg = (pixel >> 8) & 0xFF;
                UInt8 pb = pixel & 0xFF;

                if (pr > 250 && pg > 250 && pb > 250)
                    continue;

                UInt8 nr = (UInt8)(pr * 0.2);
                UInt8 ng = (UInt8)(pr * 0.2);
                UInt8 nb = (UInt8)(pr * 0.2);
                tb_SetPixel32(workBMP, x, y, 0xFF000000 | (nr << 16) | (ng << 8) | nb);
            }

        return;
    }

    if (color == kPurple)
    {
        for (x = r->left; x < r->right; x++)
            for (y = r->top; y < r->bottom; y++)
            {
                UInt32 pixel = tb_GetPixel32(workBMP, x, y);
                UInt8 pr = (pixel >> 16) & 0xFF;
                UInt8 pg = (pixel >> 8) & 0xFF;
                UInt8 pb = pixel & 0xFF;

                if (pr > 250 && pg > 250 && pb > 250)
                    continue;

                tb_SetPixel32(workBMP, x, y, 0xFF000000 | (pr << 16) | pr);
            }

        return;
    }

    if (color == kYellow)
    {
        for (x = r->left; x < r->right; x++)
            for (y = r->top; y < r->bottom; y++)
            {
                UInt32 pixel = tb_GetPixel32(workBMP, x, y);
                UInt8 pr = (pixel >> 16) & 0xFF;
                UInt8 pg = (pixel >> 8) & 0xFF;
                UInt8 pb = pixel & 0xFF;

                if (pr > 250 && pg > 250 && pb > 250)
                    continue;

                tb_SetPixel32(workBMP, x, y, 0xFF000000 | (pr << 16) | (pr << 8));
            }

        return;
    }

    // Bobley colors update 46
    // To get the robe colors
    // Divide the desired r, g, b value by 150, and use that as a factor to apply to c
    if (color == kSandyBrown)
    {
        // 252 184 83
        for (x = r->left; x < r->right; x++)
        {
            for (y = r->top; y < r->bottom; y++)
            {
                UInt32 pixel = tb_GetPixel32(workBMP, x, y);
                UInt8 pr = (pixel >> 16) & 0xFF;
                UInt8 pg = (pixel >> 8) & 0xFF;
                UInt8 pb = pixel & 0xFF;

                if (pr > 250 && pg > 250 && pb > 250)
                    continue;

                unsigned int nr = (unsigned int)(pr * 1.48);
                unsigned int ng = (unsigned int)(pr * 1.08);
                unsigned int nb = (unsigned int)(pr * 0.49);

                if (nr > 255) nr = 255;
                if (ng > 255) ng = 255;
                if (nb > 255) nb = 255;

                tb_SetPixel32(workBMP, x, y, 0xFF000000 | (nr << 16) | (ng << 8) | nb);
            }
        }

        return;
    }

    if (color == kSlate)
    {
        // 85 103 115
        for (x = r->left; x < r->right; x++)
        {
            for (y = r->top; y < r->bottom; y++)
            {
                UInt32 pixel = tb_GetPixel32(workBMP, x, y);
                UInt8 pr = (pixel >> 16) & 0xFF;
                UInt8 pg = (pixel >> 8) & 0xFF;
                UInt8 pb = pixel & 0xFF;

                if (pr > 250 && pg > 250 && pb > 250)
                    continue;

                unsigned int nr = (unsigned int)(pr * 0.57);
                unsigned int ng = (unsigned int)(pr * 0.69);
                unsigned int nb = (unsigned int)(pr * 0.77);

                if (nr > 255) nr = 255;
                if (ng > 255) ng = 255;
                if (nb > 255) nb = 255;

                tb_SetPixel32(workBMP, x, y, 0xFF000000 | (nr << 16) | (ng << 8) | nb);
            }
        }

        return;
    }

    if (color == kLotus)
    {
        // 206 61 102
        for (x = r->left; x < r->right; x++)
        {
            for (y = r->top; y < r->bottom; y++)
            {
                UInt32 pixel = tb_GetPixel32(workBMP, x, y);
                UInt8 pr = (pixel >> 16) & 0xFF;
                UInt8 pg = (pixel >> 8) & 0xFF;
                UInt8 pb = pixel & 0xFF;

                if (pr > 250 && pg > 250 && pb > 250)
                    continue;

                unsigned int nr = (unsigned int)(pr * 1.37);
                unsigned int ng = (unsigned int)(pr * 0.41);
                unsigned int nb = (unsigned int)(pr * 0.68);

                if (nr > 255) nr = 255;
                if (ng > 255) ng = 255;
                if (nb > 255) nb = 255;

                tb_SetPixel32(workBMP, x, y, 0xFF000000 | (nr << 16) | (ng << 8) | nb);
            }
        }

        return;
    }

    if (color == kCopper)
    {
        // 197 126 90
        for (x = r->left; x < r->right; x++)
        {
            for (y = r->top; y < r->bottom; y++)
            {
                UInt32 pixel = tb_GetPixel32(workBMP, x, y);
                UInt8 pr = (pixel >> 16) & 0xFF;
                UInt8 pg = (pixel >> 8) & 0xFF;
                UInt8 pb = pixel & 0xFF;

                if (pr > 250 && pg > 250 && pb > 250)
                    continue;

                unsigned int nr = (unsigned int)(pr * 1.31);
                unsigned int ng = (unsigned int)(pr * 0.84);
                unsigned int nb = (unsigned int)(pr * 0.6);

                if (nr > 255) nr = 255;
                if (ng > 255) ng = 255;
                if (nb > 255) nb = 255;

                tb_SetPixel32(workBMP, x, y, 0xFF000000 | (nr << 16) | (ng << 8) | nb);
            }
        }

        return;
    }

    if (color == kDarkJade)
    {
        // 48 79 64
        for (x = r->left; x < r->right; x++)
        {
            for (y = r->top; y < r->bottom; y++)
            {
                UInt32 pixel = tb_GetPixel32(workBMP, x, y);
                UInt8 pr = (pixel >> 16) & 0xFF;
                UInt8 pg = (pixel >> 8) & 0xFF;
                UInt8 pb = pixel & 0xFF;

                if (pr > 250 && pg > 250 && pb > 250)
                    continue;

                unsigned int nr = (unsigned int)(pr * 0.32);
                unsigned int ng = (unsigned int)(pr * 0.53);
                unsigned int nb = (unsigned int)(pr * 0.53);

                if (nr > 255) nr = 255;
                if (ng > 255) ng = 255;
                if (nb > 255) nb = 255;

                tb_SetPixel32(workBMP, x, y, 0xFF000000 | (nr << 16) | (ng << 8) | nb);
            }
        }

        return;
    }

    if (color == kAqua)
    {
        for (x = r->left; x < r->right; x++)
        {
            for (y = r->top; y < r->bottom; y++)
            {
                UInt32 pixel = tb_GetPixel32(workBMP, x, y);
                UInt8 pr = (pixel >> 16) & 0xFF;
                UInt8 pg = (pixel >> 8) & 0xFF;
                UInt8 pb = pixel & 0xFF;

                if (pr > 250 && pg > 250 && pb > 250)
                    continue;

                unsigned int nr = (unsigned int)(pr * 0.13);
                unsigned int ng = (unsigned int)(pr * 1.03);
                unsigned int nb = (unsigned int)(pr * 1.16);

                if (nr > 255) nr = 255;
                if (ng > 255) ng = 255;
                if (nb > 255) nb = 255;

                tb_SetPixel32(workBMP, x, y, 0xFF000000 | (nr << 16) | (ng << 8) | nb);
            }
        }

        return;
    }

    if (color == kJam)
    {
        // 183 67 78
        for (x = r->left; x < r->right; x++)
        {
            for (y = r->top; y < r->bottom; y++)
            {
                UInt32 pixel = tb_GetPixel32(workBMP, x, y);
                UInt8 pr = (pixel >> 16) & 0xFF;
                UInt8 pg = (pixel >> 8) & 0xFF;
                UInt8 pb = pixel & 0xFF;

                if (pr > 250 && pg > 250 && pb > 250)
                    continue;

                unsigned int nr = (unsigned int)(pr * 1.22);
                unsigned int ng = (unsigned int)(pr * 0.44);
                unsigned int nb = (unsigned int)(pr * 0.52);

                if (nr > 255) nr = 255;
                if (ng > 255) ng = 255;
                if (nb > 255) nb = 255;

                tb_SetPixel32(workBMP, x, y, 0xFF000000 | (nr << 16) | (ng << 8) | nb);
            }
        }

        return;
    }

    if (color == kPeach)
    {
        // 248 120 107
        for (x = r->left; x < r->right; x++)
        {
            for (y = r->top; y < r->bottom; y++)
            {
                UInt32 pixel = tb_GetPixel32(workBMP, x, y);
                UInt8 pr = (pixel >> 16) & 0xFF;
                UInt8 pg = (pixel >> 8) & 0xFF;
                UInt8 pb = pixel & 0xFF;

                if (pr > 250 && pg > 250 && pb > 250)
                    continue;

                unsigned int nr = (unsigned int)(pr * 1.65);
                unsigned int ng = (unsigned int)(pr * 0.8);
                unsigned int nb = (unsigned int)(pr * 0.71);

                if (nr > 255) nr = 255;
                if (ng > 255) ng = 255;
                if (nb > 255) nb = 255;

                tb_SetPixel32(workBMP, x, y, 0xFF000000 | (nr << 16) | (ng << 8) | nb);
            }
        }

        return;
    }

    if (color == kHibiscus)
    {
        // 209 48 118
        for (x = r->left; x < r->right; x++)
        {
            for (y = r->top; y < r->bottom; y++)
            {
                UInt32 pixel = tb_GetPixel32(workBMP, x, y);
                UInt8 pr = (pixel >> 16) & 0xFF;
                UInt8 pg = (pixel >> 8) & 0xFF;
                UInt8 pb = pixel & 0xFF;

                if (pr > 250 && pg > 250 && pb > 250)
                    continue;

                unsigned int nr = (unsigned int)(pr * 1.39);
                unsigned int ng = (unsigned int)(pr * 0.32);
                unsigned int nb = (unsigned int)(pr * 0.79);

                if (nr > 255) nr = 255;
                if (ng > 255) ng = 255;
                if (nb > 255) nb = 255;

                tb_SetPixel32(workBMP, x, y, 0xFF000000 | (nr << 16) | (ng << 8) | nb);
            }
        }

        return;
    }

    if (color == kPlum)
    {
        // 162 87 118
        for (x = r->left; x < r->right; x++)
        {
            for (y = r->top; y < r->bottom; y++)
            {
                UInt32 pixel = tb_GetPixel32(workBMP, x, y);
                UInt8 pr = (pixel >> 16) & 0xFF;
                UInt8 pg = (pixel >> 8) & 0xFF;
                UInt8 pb = pixel & 0xFF;

                if (pr > 250 && pg > 250 && pb > 250)
                    continue;

                unsigned int nr = (unsigned int)(pr * 1.08);
                unsigned int ng = (unsigned int)(pr * 0.58);
                unsigned int nb = (unsigned int)(pr * 0.79);

                if (nr > 255) nr = 255;
                if (ng > 255) ng = 255;
                if (nb > 255) nb = 255;

                tb_SetPixel32(workBMP, x, y, 0xFF000000 | (nr << 16) | (ng << 8) | nb);
            }
        }

        return;
    }

    if (color == kPearlColour)
    {
        // 250 250 220
        for (x = r->left; x < r->right; x++)
        {
            for (y = r->top; y < r->bottom; y++)
            {
                UInt32 pixel = tb_GetPixel32(workBMP, x, y);
                UInt8 pr = (pixel >> 16) & 0xFF;
                UInt8 pg = (pixel >> 8) & 0xFF;
                UInt8 pb = pixel & 0xFF;

                if (pr > 250 && pg > 250 && pb > 250)
                    continue;

                unsigned int nr = (unsigned int)(pr * 1.47);
                unsigned int ng = (unsigned int)(pr * 1.47);
                unsigned int nb = (unsigned int)(pr * 1.29);

                if (nr > 255) nr = 255;
                if (ng > 255) ng = 255;
                if (nb > 255) nb = 255;

                tb_SetPixel32(workBMP, x, y, 0xFF000000 | (nr << 16) | (ng << 8) | nb);
            }
        }

        return;
    }

    if (color == kViolet)
    {
        // 128 0 255
        for (x = r->left; x < r->right; x++)
        {
            for (y = r->top; y < r->bottom; y++)
            {
                UInt32 pixel = tb_GetPixel32(workBMP, x, y);
                UInt8 pr = (pixel >> 16) & 0xFF;
                UInt8 pg = (pixel >> 8) & 0xFF;
                UInt8 pb = pixel & 0xFF;

                if (pr > 250 && pg > 250 && pb > 250)
                    continue;

                unsigned int nr = (unsigned int)(pr * 0.85);
                unsigned int ng = 0;
                unsigned int nb = (unsigned int)(pr * 1.7);

                if (nr > 255) nr = 255;
                if (ng > 255) ng = 255;
                if (nb > 255) nb = 255;

                tb_SetPixel32(workBMP, x, y, 0xFF000000 | (nr << 16) | (ng << 8) | nb);
            }
        }

        return;
    }

    if (color == kIndigo)
    {
        // 65 0 255
        for (x = r->left; x < r->right; x++)
        {
            for (y = r->top; y < r->bottom; y++)
            {
                UInt32 pixel = tb_GetPixel32(workBMP, x, y);
                UInt8 pr = (pixel >> 16) & 0xFF;
                UInt8 pg = (pixel >> 8) & 0xFF;
                UInt8 pb = pixel & 0xFF;

                if (pr > 250 && pg > 250 && pb > 250)
                    continue;

                unsigned int nr = (unsigned int)(pr * 0.43);
                unsigned int ng = 0;
                unsigned int nb = (unsigned int)(pr * 1.7);

                if (nr > 255) nr = 255;
                if (ng > 255) ng = 255;
                if (nb > 255) nb = 255;

                tb_SetPixel32(workBMP, x, y, 0xFF000000 | (nr << 16) | (ng << 8) | nb);
            }
        }

        return;
    }

    if (color == kAmethystColour)
    {
        // 50 0 100
        for (x = r->left; x < r->right; x++)
        {
            for (y = r->top; y < r->bottom; y++)
            {
                UInt32 pixel = tb_GetPixel32(workBMP, x, y);
                UInt8 pr = (pixel >> 16) & 0xFF;
                UInt8 pg = (pixel >> 8) & 0xFF;
                UInt8 pb = pixel & 0xFF;

                if (pr > 250 && pg > 250 && pb > 250)
                    continue;

                unsigned int nr = (unsigned int)(pr * 0.33);
                unsigned int ng = 0;
                unsigned int nb = (unsigned int)(pr * 0.67);

                if (nr > 255) nr = 255;
                if (ng > 255) ng = 255;
                if (nb > 255) nb = 255;

                tb_SetPixel32(workBMP, x, y, 0xFF000000 | (nr << 16) | (ng << 8) | nb);
            }
        }

        return;
    }

    if (color == kUniversity)
    {
        // 55 0 0
        for (x = r->left; x < r->right; x++)
        {
            for (y = r->top; y < r->bottom; y++)
            {
                UInt32 pixel = tb_GetPixel32(workBMP, x, y);
                UInt8 pr = (pixel >> 16) & 0xFF;
                UInt8 pg = (pixel >> 8) & 0xFF;
                UInt8 pb = pixel & 0xFF;

                if (pr > 250 && pg > 250 && pb > 250)
                    continue;

                unsigned int nr = (unsigned int)(pr * 0.6);
                unsigned int ng = 0;
                unsigned int nb = 0;

                if (nr > 255) nr = 255;
                if (ng > 255) ng = 255;
                if (nb > 255) nb = 255;

                tb_SetPixel32(workBMP, x, y, 0xFF000000 | (nr << 16) | (ng << 8) | nb);
            }
        }

        return;
    }

    if (color == kCobalt)
    {
        // 11 70 134
        for (x = r->left; x < r->right; x++)
        {
            for (y = r->top; y < r->bottom; y++)
            {
                UInt32 pixel = tb_GetPixel32(workBMP, x, y);
                UInt8 pr = (pixel >> 16) & 0xFF;
                UInt8 pg = (pixel >> 8) & 0xFF;
                UInt8 pb = pixel & 0xFF;

                if (pr > 250 && pg > 250 && pb > 250)
                    continue;

                unsigned int nr = (unsigned int)(pr * 0.07);
                unsigned int ng = (unsigned int)(pr * 0.46);
                unsigned int nb = (unsigned int)(pr * 0.89);

                if (nr > 255) nr = 255;
                if (ng > 255) ng = 255;
                if (nb > 255) nb = 255;

                tb_SetPixel32(workBMP, x, y, 0xFF000000 | (nr << 16) | (ng << 8) | nb);
            }
        }

        return;
    }

    if (color == kMaraliMoss)
    {
        // 70 109 29
        for (x = r->left; x < r->right; x++)
        {
            for (y = r->top; y < r->bottom; y++)
            {
                UInt32 pixel = tb_GetPixel32(workBMP, x, y);
                UInt8 pr = (pixel >> 16) & 0xFF;
                UInt8 pg = (pixel >> 8) & 0xFF;
                UInt8 pb = pixel & 0xFF;

                if (pr > 250 && pg > 250 && pb > 250)
                    continue;

                unsigned int nr = (unsigned int)(pr * 0.46);
                unsigned int ng = (unsigned int)(pr * 0.73);
                unsigned int nb = (unsigned int)(pr * 0.19);

                if (nr > 255) nr = 255;
                if (ng > 255) ng = 255;
                if (nb > 255) nb = 255;

                tb_SetPixel32(workBMP, x, y, 0xFF000000 | (nr << 16) | (ng << 8) | nb);
            }
        }

        return;
    }

    if (color == kOlive)
    {
        // 107 142 35
        for (x = r->left; x < r->right; x++)
        {
            for (y = r->top; y < r->bottom; y++)
            {
                UInt32 pixel = tb_GetPixel32(workBMP, x, y);
                UInt8 pr = (pixel >> 16) & 0xFF;
                UInt8 pg = (pixel >> 8) & 0xFF;
                UInt8 pb = pixel & 0xFF;

                if (pr > 250 && pg > 250 && pb > 250)
                    continue;

                unsigned int nr = (unsigned int)(pr * 0.71);
                unsigned int ng = (unsigned int)(pr * 0.95);
                unsigned int nb = (unsigned int)(pr * 0.23);

                if (nr > 255) nr = 255;
                if (ng > 255) ng = 255;
                if (nb > 255) nb = 255;

                tb_SetPixel32(workBMP, x, y, 0xFF000000 | (nr << 16) | (ng << 8) | nb);
            }
        }

        return;
    }

    if (color == kWelifPine)
    {
        // 35 79 19
        for (x = r->left; x < r->right; x++)
        {
            for (y = r->top; y < r->bottom; y++)
            {
                UInt32 pixel = tb_GetPixel32(workBMP, x, y);
                UInt8 pr = (pixel >> 16) & 0xFF;
                UInt8 pg = (pixel >> 8) & 0xFF;
                UInt8 pb = pixel & 0xFF;

                if (pr > 250 && pg > 250 && pb > 250)
                    continue;

                unsigned int nr = (unsigned int)(pr * 0.23);
                unsigned int ng = (unsigned int)(pr * 0.53);
                unsigned int nb = (unsigned int)(pr * 0.13);

                if (nr > 255) nr = 255;
                if (ng > 255) ng = 255;
                if (nb > 255) nb = 255;

                tb_SetPixel32(workBMP, x, y, 0xFF000000 | (nr << 16) | (ng << 8) | nb);
            }
        }

        return;
    }

    if (color == kMharine)
    {
        // 0 175 133
        for (x = r->left; x < r->right; x++)
        {
            for (y = r->top; y < r->bottom; y++)
            {
                UInt32 pixel = tb_GetPixel32(workBMP, x, y);
                UInt8 pr = (pixel >> 16) & 0xFF;
                UInt8 pg = (pixel >> 8) & 0xFF;
                UInt8 pb = pixel & 0xFF;

                if (pr > 250 && pg > 250 && pb > 250)
                    continue;

                unsigned int nr = pr / 2;
                unsigned int ng = (unsigned int)(pr * 2.5);
                unsigned int nb = (unsigned int)(pr * 1.5);

                if (nr > 255) nr = 255;
                if (ng > 255) ng = 255;
                if (nb > 255) nb = 255;

                tb_SetPixel32(workBMP, x, y, 0xFF000000 | (nr << 16) | (ng << 8) | nb);
            }
        }

        return;
    }

    if (color == kLavender)
    {
        // 0 175 133
        for (x = r->left; x < r->right; x++)
        {
            for (y = r->top; y < r->bottom; y++)
            {
                UInt32 pixel = tb_GetPixel32(workBMP, x, y);
                UInt8 pr = (pixel >> 16) & 0xFF;
                UInt8 pg = (pixel >> 8) & 0xFF;
                UInt8 pb = pixel & 0xFF;

                if (pr > 250 && pg > 250 && pb > 250)
                    continue;

                unsigned int nr = pr / 2;
                unsigned int ng = (unsigned int)(pr * 2.5);
                unsigned int nb = (unsigned int)(pr * 1.5);

                if (nr > 255) nr = 255;
                if (ng > 255) ng = 255;
                if (nb > 255) nb = 255;

                tb_SetPixel32(workBMP, x, y, 0xFF000000 | (nr << 16) | (ng << 8) | pr);
            }
        }

        return;
    }

    if (color == kOrange)
    {
        // 255 160 0
        for (x = r->left; x < r->right; x++)
        {
            for (y = r->top; y < r->bottom; y++)
            {
                UInt32 pixel = tb_GetPixel32(workBMP, x, y);
                UInt8 pr = (pixel >> 16) & 0xFF;
                UInt8 pg = (pixel >> 8) & 0xFF;
                UInt8 pb = pixel & 0xFF;

                if (pr > 250 && pg > 250 && pb > 250)
                    continue;

                unsigned int nr = (unsigned int)(pr * 1.7);
                unsigned int ng = (unsigned int)(pr * 0.85);
                unsigned int nb = 0;

                if (nr > 255) nr = 255;
                if (ng > 255) ng = 255;
                if (nb > 255) nb = 255;

                tb_SetPixel32(workBMP, x, y, 0xFF000000 | (nr << 16) | (ng << 8) | nb);
            }
        }

        return;
    }
    /**/
    // Dave

    /*  for (x=0;x<64;x++)
            for (y=0;y<103;y++)
                {
                    myPixelPtr  = (UInt16*) (gwBaseAddress[workBMP] + (y * gwRowBytes[workBMP]) + (x * 2));

                    r = (*myPixelPtr << 1) & 0xF800;
                    g = (*myPixelPtr << 6) & 0xF800;
                    b = (*myPixelPtr << 11) & 0xF800;

                    if (!((r>65000) && (g>65000) && (b>65000)))
                        {
                            if (color==kLightBlue)
                                 *myPixelPtr = ((((int)(r*0.42) >> 11) & 0x1F) << 10) | (((g >> 11) & 0x1F) << 5) | ((b >> 11) & 0x1F);
                            else if (color==kRed)
                                 *myPixelPtr = (((r >> 11) & 0x1F) << 10) | (((0 >> 11) & 0x1F) << 5) | ((0 >> 11) & 0x1F);
                            else if (color==kGreen)
                                 *myPixelPtr = (((0 >> 11) & 0x1F) << 10) | (((g >> 11) & 0x1F) << 5) | ((0 >> 11) & 0x1F);
                            else if (color==kBlue)
                                 *myPixelPtr = (((0 >> 11) & 0x1F) << 10) | (((0 >> 11) & 0x1F) << 5) | ((b >> 11) & 0x1F);
                            else if (color==kBrown)
                                 *myPixelPtr = ((((int)(r*0.85) >> 11) & 0x1F) << 10) | ((((int)(g*0.64) >> 11) & 0x1F) << 5) | ((0 >> 11) & 0x1F);
                            else if (color==kBlack)
                                 *myPixelPtr = ((((int)(r*0.2) >> 11) & 0x1F) << 10) | ((((int)(g*0.2) >> 11) & 0x1F) << 5) | (((int)(b*0.2) >> 11) & 0x1F);
                            else if (color==kPurple)
                                 *myPixelPtr = (((r >> 11) & 0x1F) << 10) | (((0 >> 11) & 0x1F) << 5) | ((b >> 11) & 0x1F);
                            else if (color==kYellow)
                                 *myPixelPtr = (((r >> 11) & 0x1F) << 10) | (((g >> 11) & 0x1F) << 5) | ((0 >> 11) & 0x1F);

                        }
                }
    */
}

// ----------------------------------------------------------------- //
void tb_ColorizeCreature(int workBMP, int color, TRect *a)
// ----------------------------------------------------------------- //

{
    UInt32 *myPixelPtr = nil;
    unsigned int r;
    unsigned int g;
    unsigned int b;
    unsigned int c;
    int x;
    int y;

    if (playerDead)
        return;

    if (a->right > 250)
        return;

    if (a->bottom > 250)
        return;

    if ((workBMP < 0) || (workBMP >= MaxGWorlds)) // mod 8/4
    {
        fi_WriteToErrorLog("Creature work BMP out of range");
        return;
    }

    if (gwFree[workBMP]) // mod 8/4
    {
        fi_WriteToErrorLog("Creature work BMP free");
        return;
    }

    if (a->right > gwRect[workBMP].right)
    {
        fi_WriteToErrorLog("tb_ColorizeWorkSpace width out of range");
        return;
    }

    if (a->left < 0)
    {
        fi_WriteToErrorLog("tb_ColorizeWorkSpace height less than zero");
        return;
    }

    if (a->bottom > gwRect[workBMP].bottom)
    {
        fi_WriteToErrorLog("tb_ColorizeWorkSpace height out of range");
        return;
    }

    if (a->top < 0)
    {
        fi_WriteToErrorLog("tb_ColorizeWorkSpace height less than zero");
        return;
    }

    if (color == kBlackWolfColor)
    {
        for (x = 0; x < a->right; x++)
            for (y = 0; y < a->bottom; y++)
            {
                myPixelPtr = (UInt32 *)(gwBaseAddress[workBMP] + (y * gwRowBytes[workBMP]) + (x * 4));
                c = (*myPixelPtr >> 16) & 0xFF;

                if (c > 250)
                    continue;

                c = c * 0.2;

                *myPixelPtr = 0xFF000000 | (c << 16) | (c << 8) | c;
            }

        return;
    }

    if (color == kBrownWolfColor)
    {
        for (x = 0; x < a->right; x++)
            for (y = 0; y < a->bottom; y++)
            {
                myPixelPtr = (UInt32 *)(gwBaseAddress[workBMP] + (y * gwRowBytes[workBMP]) + (x * 4));
                c = (*myPixelPtr >> 16) & 0xFF;

                if (c > 250)
                    continue;

                r = c * 1.212;

                b = c * 0.635;

                if (r > 255)
                    r = 255;

                *myPixelPtr = 0xFF000000 | (r << 16) | (c << 8) | b;
            }

        return;
    }

    if (color == kBlackDragonColor)
    {
        for (x = 0; x < a->right; x++)
            for (y = 0; y < a->bottom; y++)
            {
                myPixelPtr = (UInt32 *)(gwBaseAddress[workBMP] + (y * gwRowBytes[workBMP]) + (x * 4));
                c = (*myPixelPtr >> 16) & 0xFF;

                if (c > 250)
                    continue;

                r = c >> 1;

                *myPixelPtr = 0xFF000000 | (r << 16) | (r << 8) | r;
            }

        return;
    }

    if (color == kRedDragonColor)
    {
        for (x = 0; x < a->right; x++)
            for (y = 0; y < a->bottom; y++)
            {
                myPixelPtr = (UInt32 *)(gwBaseAddress[workBMP] + (y * gwRowBytes[workBMP]) + (x * 4));
                c = (*myPixelPtr >> 16) & 0xFF;

                if (c > 250)
                    continue;

                r = c * 1.75;

                if (r > 255)
                    r = 255;

                *myPixelPtr = 0xFF000000 | (r << 16) | 0 | 0;
            }

        return;
    }

    if (color == kAbyssDragonColor)
    {
        for (x = 0; x < a->right; x++)
            for (y = 0; y < a->bottom; y++)
            {
                myPixelPtr = (UInt32 *)(gwBaseAddress[workBMP] + (y * gwRowBytes[workBMP]) + (x * 4));
                c = (*myPixelPtr >> 16) & 0xFF;

                if (c > 250)
                    continue;

                r = c * 2.2;

                g = c * 1.75;

                if (r > 255)
                    r = 255;

                *myPixelPtr = 0xFF000000 | (r << 16) | (c << 8) | g;
            }

        return;
    }

    if (color == kPoisonElementalColor)
    {
        for (x = 0; x < a->right; x++)
            for (y = 0; y < a->bottom; y++)
            {
                myPixelPtr = (UInt32 *)(gwBaseAddress[workBMP] + (y * gwRowBytes[workBMP]) + (x * 4));
                c = (*myPixelPtr >> 16) & 0xFF;

                if (c > 250)
                    continue;

                *myPixelPtr = 0xFF000000 | 0 | (c << 8) | 0;
            }

        return;
    }

    if (color == kWaterElementalColor)
    {
        for (x = 0; x < a->right; x++)
            for (y = 0; y < a->bottom; y++)
            {
                myPixelPtr = (UInt32 *)(gwBaseAddress[workBMP] + (y * gwRowBytes[workBMP]) + (x * 4));

                c = (*myPixelPtr >> 16) & 0xFF;
                if (c > 250)
                    continue;

                r = c / 5;

                *myPixelPtr = 0xFF000000 | (r << 16) | (c << 8) | c;
            }

        return;
    }

    if (color == kStormElementalColor)
    {
        for (x = 0; x < a->right; x++)
        {
            for (y = 0; y < a->bottom; y++)
            {
                // Set base pointer
                myPixelPtr = (UInt32 *)(gwBaseAddress[workBMP] + (y * gwRowBytes[workBMP]) + (x * 4));

                // Equal for all ementals
                c = (*myPixelPtr >> 16) & 0xFF;
                if (c > 250)
                    continue;

                // Create colours
                r = c / 2.0;
                g = c / 1.4;
                b = c / 1.6;

                // Pack ARGB32: Alpha=0xFF (opaque), RGB in 8-bit channels
            *myPixelPtr = 0xFF000000 | (r << 16) | (g << 8) | b;
            }
        }
    }

    if (color == kZephyrColor)
    {
        for (x = 0; x < a->right; x++)
        {
            for (y = 0; y < a->bottom; y++)
            {
                // Set base pointer
                myPixelPtr = (UInt32 *)(gwBaseAddress[workBMP] + (y * gwRowBytes[workBMP]) + (x * 4));

                // Equal for all ementals
                c = (*myPixelPtr >> 16) & 0xFF;
                if (c > 250)
                    continue;

                // Create colours
                r = c / 2;
                g = c * 2.5;
                b = c * 1.5;

                if (r > 255)
                    r = 255;
                if (g > 255)
                    g = 255;
                if (b > 255)
                    b = 255;

                // Pack ARGB32: Alpha=0xFF (opaque), RGB in 8-bit channels
            *myPixelPtr = 0xFF000000 | (r << 16) | (g << 8) | b;
            }
        }
    }

    if (color == kAncientBrackenColor)
    {
        for (x = 0; x < a->right; x++)
            for (y = 0; y < a->bottom; y++)
            {
                myPixelPtr = (UInt32 *)(gwBaseAddress[workBMP] + (y * gwRowBytes[workBMP]) + (x * 4));
                c = (*myPixelPtr >> 16) & 0xFF;

                if (c > 250)
                    continue;

                r = c * 0.714;
                g = c * 0.643;
                b = c * 0.286;

                // Pack ARGB32: Alpha=0xFF (opaque), RGB in 8-bit channels
            *myPixelPtr = 0xFF000000 | (r << 16) | (g << 8) | b;
            }

        return;
    }

    if (color == kSylphColor)
    {
        for (x = 0; x < a->right; x++)
            for (y = 0; y < a->bottom; y++)
            {
                myPixelPtr = (UInt32 *)(gwBaseAddress[workBMP] + (y * gwRowBytes[workBMP]) + (x * 4));
                c = (*myPixelPtr >> 16) & 0xFF;

                if (c > 250)
                {
                    r = c * 0.34;
                    g = c;
                    b = c * 0.18;

                    if (r > 255)
                        r = 255;
                    if (g > 255)
                        g = 255;
                    if (b > 255)
                        b = 255;

                    *myPixelPtr = 0xFF000000 | (r << 16) | (c << 8) | b;
                }
            }

        return;
    }

    if (color == kSylphCorpseColor)
    {
        for (x = 0; x < a->right; x++)
            for (y = 0; y < a->bottom; y++)
            {
                myPixelPtr = (UInt32 *)(gwBaseAddress[workBMP] + (y * gwRowBytes[workBMP]) + (x * 4));
                c = (*myPixelPtr >> 16) & 0xFF;

                if (c > 118)
                {
                    r = c * 0.34;
                    g = c;
                    b = c * 0.18;

                    if (r > 255)
                        r = 255;
                    if (g > 255)
                        g = 255;
                    if (b > 255)
                        b = 255;

                    *myPixelPtr = 0xFF000000 | (r << 16) | (c << 8) | b;
                }
            }

        return;
    }

    if (color == kFireElementalColor)
    {
        for (x = 0; x < a->right; x++)
            for (y = 0; y < a->bottom; y++)
            {
                myPixelPtr = (UInt32 *)(gwBaseAddress[workBMP] + (y * gwRowBytes[workBMP]) + (x * 4));
                c = (*myPixelPtr >> 16) & 0xFF;

                if (c > 250)
                    continue;

                r = c * 1.75;

                if (r > 255)
                    r = 255;

                g = c / 3;

                *myPixelPtr = 0xFF000000 | (r << 16) | (g << 8) | 0;
            }

        return;
    }

    if (color == kIceDragonColor)
    {
        for (x = 0; x < a->right; x++)
            for (y = 0; y < a->bottom; y++)
            {
                myPixelPtr = (UInt32 *)(gwBaseAddress[workBMP] + (y * gwRowBytes[workBMP]) + (x * 4));
                c = (*myPixelPtr >> 16) & 0xFF;

                if (c > 250)
                    continue;

                r = c / 2;

                g = c * 1.75;

                if (g > 255)
                    g = 255;

                *myPixelPtr = 0xFF000000 | (r << 16) | (g << 8) | g;
            }

        return;
    }

    if (color == kForestDragonColor)
    {
        for (x = 0; x < a->right; x++)
            for (y = 0; y < a->bottom; y++)
            {
                myPixelPtr = (UInt32 *)(gwBaseAddress[workBMP] + (y * gwRowBytes[workBMP]) + (x * 4));
                c = (*myPixelPtr >> 16) & 0xFF;

                if (c > 250)
                    continue;

                g = c;

                *myPixelPtr = 0xFF000000 | 0 | (g << 8) | 0;
            }

        return;
    }

    if (color == kSandSpiderColor)
    {
        for (x = 0; x < a->right; x++)
            for (y = 0; y < a->bottom; y++)
            {
                myPixelPtr = (UInt32 *)(gwBaseAddress[workBMP] + (y * gwRowBytes[workBMP]) + (x * 4));
                c = (*myPixelPtr >> 16) & 0xFF;

                if (c > 250)
                    continue;

                g = c * 0.64;

                b = c * 0.8;

                c = c * 1.75;

                if (c > 255)
                    c = 255;

                *myPixelPtr = 0xFF000000 | (c << 16) | (c << 8) | 0;
            }

        return;
    }

    if (color == kIndigoEggColor)
    {
        for (x = 0; x < a->right; x++)
            for (y = 0; y < a->bottom; y++)
            {
                myPixelPtr = (UInt32 *)(gwBaseAddress[workBMP] + (y * gwRowBytes[workBMP]) + (x * 4));
                c = (*myPixelPtr >> 16) & 0xFF;

                // Create colours
                r = c * 0.43;
                g = c * 0;
                b = c * 1.7;

                if (r > 255)
                    r = 255;
                if (g > 255)
                    g = 255;
                if (b > 255)
                    b = 255;

                // Pack ARGB32: Alpha=0xFF (opaque), RGB in 8-bit channels
            *myPixelPtr = 0xFF000000 | (r << 16) | (g << 8) | b;
            }

        return;
    }

    if (color == kAmberFossilColor)
    {
        for (x = 0; x < a->right; x++)
            for (y = 0; y < a->bottom; y++)
            {
                myPixelPtr = (UInt32 *)(gwBaseAddress[workBMP] + (y * gwRowBytes[workBMP]) + (x * 4));
                c = (*myPixelPtr >> 16) & 0xFF;

                // Create colours
                r = c * 0.6 * 1.17;
                g = c * 1.0 * 0.68;
                b = c * 0;

                if (r > 255)
                    r = 255;
                if (g > 255)
                    g = 255;
                if (b > 255)
                    b = 255;

                // Pack ARGB32: Alpha=0xFF (opaque), RGB in 8-bit channels
            *myPixelPtr = 0xFF000000 | (r << 16) | (g << 8) | b;
            }

        return;
    }
}

// ----------------------------------------------------------------- //
void tb_RenderLightSource(int bitmap, int x, int y, int radius, int gameTime)
// ----------------------------------------------------------------- //

{
    UInt32 *myPixelPtr = nil;
    unsigned int r = 0;
    unsigned int g = 0;
    unsigned int b = 0;
    int xi;
    int yi;
    float rn;
    float d;
    float intensity;
    long maxDistance;
    float falloff1;
    float falloff2;
    float falloff3;

    if (fxrt_GetNightVisionFlag() || fxrt_GetDarknessFlag())
        gameTime = 0;

    if (fxrt_GetInDungeonFlag())
        gameTime = 1;

    if ((gameTime == 1) || (gameTime == 2) || (gameTime == 3))
        radius = radius * 1.5;

    intensity = (float)tb_Rnd(1, 25) / 100;

    maxDistance = radius * radius;

    falloff1 = maxDistance * 0.375;

    falloff2 = maxDistance * 0.625;

    falloff3 = maxDistance * 0.875;

    for (xi = (x - radius); xi < (x + radius); xi++)
        for (yi = (y - radius); yi < (y + radius); yi++)
        {
            if (xi <= gwRect[bitmap].left)
                continue;

            if (xi >= gwRect[bitmap].right)
                continue;

            if (yi <= gwRect[bitmap].top)
                continue;

            if (yi >= gwRect[bitmap].bottom)
                continue;

            d = ((x - xi) * (x - xi)) + ((y - yi) * (y - yi));

            if (d > maxDistance)
                continue;

            if ((gameTime == 1) || (gameTime == 2) || (gameTime == 3))
            {
                rn = (0.965 + (1 / (d / radius)) + intensity) * 1.8;

                if (rn > 2.5)
                    rn = 2.5;

                if (d > falloff1)
                    rn = rn * 0.9;

                if (d > falloff2)
                    rn = rn * 0.75;

                if (d > falloff3)
                    rn = rn * 0.65;

                if (rn < 1)
                    rn = 1;
            }
            else
            {
                rn = 0.965 + (1 / (d / radius)) + intensity;

                if (rn > 1.5)
                    rn = 1.5;

                if (d > falloff1)
                    rn = rn * 0.9;

                if (d > falloff2)
                    rn = rn * 0.9;

                if (d > falloff3)
                    rn = rn * 0.9;

                if (rn < 1)
                    rn = 1;
            }

            myPixelPtr = (UInt32 *)(gwBaseAddress[bitmap] + (yi * gwRowBytes[bitmap]) + (xi * 4));
            UInt32 pixel = *myPixelPtr;

            r = (pixel >> 16) & 0xFF;
            g = (pixel >> 8) & 0xFF;
            b = pixel & 0xFF;

            r = r * (0.2 + rn);
            g = g * rn;
            b = b * rn;

            if (r > 255)
                r = 255;

            if (g > 255)
                g = 255;

            if (b > 255)
                b = 255;

            // Pack ARGB32: Alpha=0xFF (opaque), RGB in 8-bit channels
            *myPixelPtr = 0xFF000000 | (r << 16) | (g << 8) | b;
        }
}

// ----------------------------------------------------------------- //
void tb_DarkenBitmap(int bitmap, TRect *s, int level)
// ----------------------------------------------------------------- //

{
    // POMME uses 32-bit ARGB format
    // Mac Classic version used kLongMask to process two RGB555 pixels simultaneously
    // Modern version processes each ARGB32 pixel individually
    
    int xi;
    int yi;
    float darkenFactor = 1.0;  // 1.0 = no darkening
    int lightingAreaType = kLightingAreaNone;

    if (playerDead)
    {
        return;
    }

    // The player is affected by darkness - darken significantly (4 right shifts = 1/16 = 0.0625)
    if (fxrt_GetDarknessFlag())
    {
        darkenFactor = 0.0625;
        
        for (yi = s->top; yi <= s->bottom; yi++)
        {
            for (xi = s->left; xi <= s->right; xi++)
            {
                UInt32 pixel = tb_GetPixel32(bitmap, xi, yi);
                UInt8 r = ((pixel >> 16) & 0xFF) * darkenFactor;
                UInt8 g = ((pixel >> 8) & 0xFF) * darkenFactor;
                UInt8 b = (pixel & 0xFF) * darkenFactor;
                tb_SetPixel32(bitmap, xi, yi, 0xFF000000 | (r << 16) | (g << 8) | b);
            }
        }

        return;
    }

    // Set lighting area type based on time of day if necessary
    if (localLightingAreaType == kLightingCycle)
    {
        // Daylight
        if (level == 0 || fxrt_GetNightVisionFlag())
        {
            lightingAreaType = kLightingDaylight;
        }
        // Dawn
        else if (level == 1)
        {
            lightingAreaType = kLightingDawn;
        }
        // Night
        else if (level == 2)
        {
            lightingAreaType = kLightingNight;
        }
        // Dusk
        else
        {
            lightingAreaType = kLightingDusk;
        }
    }
    else if (localLightingAreaType == kLightingDungeon)
    {
        lightingAreaType = kLightingDawn;
    }
    else
    {
        lightingAreaType = localLightingAreaType;
    }

    // Darken the bitmap based on lighting - each right shift darkens by 50%
    switch (lightingAreaType)
    {
    case kLightingDawn:     // 1 right shift = 50% brightness
    case kLightingDusk:
        darkenFactor = 0.5;
        break;
    case kLightingNight:    // 2 right shifts = 25% brightness  
        darkenFactor = 0.25;
        break;
    default:
        return;  // Daylight or unknown - no darkening
    }
    
    // Apply darkening to all pixels in rectangle
    for (yi = s->top; yi <= s->bottom; yi++)
    {
        for (xi = s->left; xi <= s->right; xi++)
        {
            UInt32 pixel = tb_GetPixel32(bitmap, xi, yi);
            UInt8 r = ((pixel >> 16) & 0xFF) * darkenFactor;
            UInt8 g = ((pixel >> 8) & 0xFF) * darkenFactor;
            UInt8 b = (pixel & 0xFF) * darkenFactor;
            tb_SetPixel32(bitmap, xi, yi, 0xFF000000 | (r << 16) | (g << 8) | b);
        }
    }
}

// ----------------------------------------------------------------- //
void tb_GrayBMP(int bitmap, TRect *t)
// ----------------------------------------------------------------- //

{
    // UInt16*                                 myPixelPtr  = nil;
    // unsigned int                        a                       =   0;
    // int                                         xi;
    // int                                         yi;
    int rowInc;
    UInt32 *myPixelPtr = nil;
    unsigned int a = 0;
    unsigned int r, g, b;
    int xi;
    int yi;

    myPixelPtr = (UInt32 *)(gwBaseAddress[bitmap] + (t->top * gwRowBytes[bitmap]) + (t->left * 4));
    rowInc = (gwRowBytes[bitmap] - (4 * (t->right - t->left)) - 4) / 4;

    for (yi = t->top; yi <= t->bottom; yi++)
    {
        for (xi = t->left; xi <= t->right; xi++)
        {
            r = (*myPixelPtr >> 16) & 0xFF;
            g = (*myPixelPtr >> 8) & 0xFF;
            b = *myPixelPtr & 0xFF;
            a = (r + g + b) / 3;
            *myPixelPtr = 0xFF000000 | (a << 16) | (a << 8) | a;
            myPixelPtr++;
        }

        myPixelPtr = myPixelPtr + rowInc;
    }

    /*
        left=t->left*2;
        for (yi=t->top;yi<=t->bottom;yi++)
            {

                myPixelPtr  = (UInt16*) (gwBaseAddress[bitmap] + (yi * gwRowBytes[bitmap]) + left);

                for (xi=t->left;xi<=t->right;xi++)
                    {

                        a=(((*myPixelPtr << 1) & 0xF800) + ((*myPixelPtr << 6) & 0xF800) + ((*myPixelPtr << 11) & 0xF800))>>2;

                    *myPixelPtr = (((a >> 11) & 0x1F) << 10) | (((a >> 11) & 0x1F) << 5) | ((a >> 11) & 0x1F);

                        myPixelPtr++;

                    }

            }
    */
}

// ----------------------------------------------------------------- //
void tb_DarkenTextBackground(int bitmap, TRect *t)
// ----------------------------------------------------------------- //

{
    UInt32 *myPixelPtr = nil;
    unsigned int r = 0;
    unsigned int g = 0;
    unsigned int b = 0;
    int xi;
    int yi;
    int steps;
    float inc;
    float intensity;
    float edge;
    TRect z;

    z.left = t->left;
    z.top = t->top;
    z.right = t->right;
    z.bottom = t->bottom;

    z.top = z.top - 5;
    z.bottom = z.bottom + 5;
    z.left = z.left - 4;
    z.right = z.right + 4;

    steps = (z.bottom - z.top) / 2;
    inc = -((50 / (float)steps) / 100);

    intensity = 0.95;

    for (yi = z.top; yi <= z.bottom; yi++)
    {

        for (xi = z.left; xi <= z.right; xi++)
        {

            if (xi <= gwRect[bitmap].left)
                continue;

            if (xi >= gwRect[bitmap].right)
                continue;

            if (yi <= gwRect[bitmap].top)
                continue;

            if (yi >= gwRect[bitmap].bottom)
                continue;

            myPixelPtr = (UInt32 *)(gwBaseAddress[bitmap] + (yi * gwRowBytes[bitmap]) + (xi * 4));

            r = (*myPixelPtr >> 16) & 0xFF;

            g = (*myPixelPtr >> 8) & 0xFF;

            b = *myPixelPtr & 0xFF;

            if ((xi < z.left + 3) || (xi > z.right - 3))
            {
                edge = intensity * 1.2;

                if (edge > 1.0)
                    edge = 1.0;

                r = (float)r * edge;

                g = (float)g * edge;

                b = (float)b * edge;
            }
            else
            {
                r = (float)r * intensity;
                g = (float)g * intensity;
                b = (float)b * intensity;
            }

            // Pack ARGB32: Alpha=0xFF (opaque), RGB in 8-bit channels
            *myPixelPtr = 0xFF000000 | (r << 16) | (g << 8) | b;
        }

        intensity = intensity + inc;

        if (intensity <= 0.5)
            inc = fabs(inc);

        if (intensity > 0.95)
            intensity = 0.95;
    }
}

// ----------------------------------------------------------------- //
void tb_CopyMaskBitmap(TBitmap srcBitmap, TBitmap maskBitmap, TBitmap dstBitmap, TRect *srcRect, TRect *maskRect, TRect *dstRect)
// ----------------------------------------------------------------- //

{
    CGrafPtr thePort;

    if (dstBitmap > 4999)
    {
        GetGWorld(&tbsavedPort, &tbsavedDevice);
        SetPortWindowPort(win[dstBitmap - 5000]);
        RGBForeColor(&myBlack);
        RGBBackColor(&myWhite);
        CopyMask(GetPortBitMapForCopyBits(gw[srcBitmap]), GetPortBitMapForCopyBits(gw[maskBitmap]), GetPortBitMapForCopyBits(GetWindowPort(win[dstBitmap - 5000])), srcRect, maskRect, dstRect);
        thePort = GetWindowPort(win[dstBitmap - 5000]);

        if (QDIsPortBuffered(thePort))
        {
            RgnHandle theRgn;
            theRgn = NewRgn();
            SetRectRgn(theRgn, dstRect->left, dstRect->top, dstRect->right, dstRect->bottom);
            QDFlushPortBuffer(thePort, theRgn);
            DisposeRgn(theRgn);
        }

        SetGWorld(tbsavedPort, tbsavedDevice);
    }
    else
    {
        if ((dstBitmap) >= MaxGWorlds)
            return;

        if (gwFree[dstBitmap])
            return;

        GetGWorld(&tbsavedPort, &tbsavedDevice);

        SetGWorld(gw[dstBitmap], nil);

        RGBForeColor(&myBlack);

        RGBBackColor(&myWhite);

        CopyMask(GetPortBitMapForCopyBits(gw[srcBitmap]), GetPortBitMapForCopyBits(gw[maskBitmap]), GetPortBitMapForCopyBits(gw[dstBitmap]), srcRect, maskRect, dstRect);

        SetGWorld(tbsavedPort, tbsavedDevice);
    }
}

// ----------------------------------------------------------------- //
void tb_SetGWorld(TBitmap theBitmap)
// ----------------------------------------------------------------- //

{

    GetGWorld(&tbsavedPort, &tbsavedDevice);
    SetGWorld(gw[theBitmap], nil);
    RGBForeColor(&myBlack);
    RGBBackColor(&myWhite);
}

// ----------------------------------------------------------------- //
void tb_RestorePort(void)
// ----------------------------------------------------------------- //

{

    SetGWorld(tbsavedPort, tbsavedDevice);
}

// ----------------------------------------------------------------- //
void tb_FastCopyMaskBitmap(TBitmap srcBitmap, TBitmap maskBitmap, TBitmap dstBitmap, TRect *srcRect, TRect *maskRect, TRect *dstRect)
// ----------------------------------------------------------------- //

{

    if (srcBitmap < 5000) // mod 8/4
    {
        if ((srcBitmap) >= MaxGWorlds)
            return;

        if (gwFree[srcBitmap])
            return;
    }
    else
        return;

    if (maskBitmap < 5000) // mod 8/4
    {
        if ((maskBitmap) >= MaxGWorlds)
            return;

        if (gwFree[maskBitmap])
            return;
    }
    else
        return;

    if (dstBitmap < 5000) // mod 8/4
    {
        if ((dstBitmap) >= MaxGWorlds)
            return;

        if (gwFree[dstBitmap])
            return;
    }

    GetGWorld(&tbsavedPort, &tbsavedDevice);

    SetGWorld(gw[dstBitmap], nil);
    CopyMask(GetPortBitMapForCopyBits(gw[srcBitmap]), GetPortBitMapForCopyBits(gw[maskBitmap]), GetPortBitMapForCopyBits(gw[dstBitmap]), srcRect, maskRect, dstRect);
    SetGWorld(tbsavedPort, tbsavedDevice);
}

// ----------------------------------------------------------------- //
void tb_CopyMaskBitmapClr(TBitmap srcBitmap, TBitmap maskBitmap, TBitmap dstBitmap, TRect *srcRect, TRect *maskRect, TRect *dstRect, unsigned int red, unsigned int green, unsigned int blue)
// ----------------------------------------------------------------- //

{
    RGBColor backColor;

    backColor.red = red;
    backColor.green = green;
    backColor.blue = blue;

    if (dstBitmap > 4999)
    {
        GetGWorld(&tbsavedPort, &tbsavedDevice);
        SetPortWindowPort(win[dstBitmap - 5000]);
        RGBForeColor(&myBlack);
        RGBBackColor(&backColor);
        CopyMask(GetPortBitMapForCopyBits(gw[srcBitmap]), GetPortBitMapForCopyBits(gw[maskBitmap]), GetPortBitMapForCopyBits(GetWindowPort(win[dstBitmap - 5000])), srcRect, maskRect, dstRect);
        RGBForeColor(&myBlack);
        RGBBackColor(&myWhite);
        SetGWorld(tbsavedPort, tbsavedDevice);
    }
    else
    {
        GetGWorld(&tbsavedPort, &tbsavedDevice);
        SetGWorld(gw[dstBitmap], nil);
        RGBForeColor(&myBlack);
        RGBBackColor(&backColor);
        CopyMask(GetPortBitMapForCopyBits(gw[srcBitmap]), GetPortBitMapForCopyBits(gw[maskBitmap]), GetPortBitMapForCopyBits(gw[dstBitmap]), srcRect, maskRect, dstRect);
        RGBForeColor(&myBlack);
        RGBBackColor(&myWhite);
        SetGWorld(tbsavedPort, tbsavedDevice);
    }
}

// ----------------------------------------------------------------- //
void tb_CopyBitmapClr(TBitmap srcBitmap, TBitmap dstBitmap, TRect *srcRect, TRect *dstRect, unsigned int red, unsigned int green, unsigned int blue)
// ----------------------------------------------------------------- //

{
    RGBColor backColor;

    backColor.red = red;
    backColor.green = green;
    backColor.blue = blue;

    if (dstBitmap > 4999)
    {
        GetGWorld(&tbsavedPort, &tbsavedDevice);
        SetPortWindowPort(win[dstBitmap - 5000]);
        RGBForeColor(&myBlack);
        RGBBackColor(&backColor);
        CopyBits(GetPortBitMapForCopyBits(gw[srcBitmap]), GetPortBitMapForCopyBits(GetWindowPort(win[dstBitmap - 5000])), srcRect, dstRect, srcCopy, NULL);
        RGBForeColor(&myBlack);
        RGBBackColor(&myWhite);
        SetGWorld(tbsavedPort, tbsavedDevice);
    }
    else
    {
        GetGWorld(&tbsavedPort, &tbsavedDevice);
        SetGWorld(gw[dstBitmap], nil);
        RGBForeColor(&myBlack);
        RGBBackColor(&backColor);
        CopyBits(GetPortBitMapForCopyBits(gw[srcBitmap]), GetPortBitMapForCopyBits(gw[dstBitmap]), srcRect, dstRect, srcCopy, NULL);
        RGBForeColor(&myBlack);
        RGBBackColor(&myWhite);
        SetGWorld(tbsavedPort, tbsavedDevice);
    }
}

// ----------------------------------------------------------------- //
void tb_SetPort(TBitmap theBitmap)
// ----------------------------------------------------------------- //

{

    if (theBitmap > 4999)
    {
#if (Debug == true)

        if (win[theBitmap - 5000] == NULL)
        {
            tb_DisplayError("tb_SetPort:  Null window.");
            return;
        }

#endif
        SetPortWindowPort(win[theBitmap - 5000]);
    }
    else
    {
#if (Debug == true)

        if (gw[theBitmap] == NULL)
        {
            tb_DisplayError("tb_SetPort:  Null GWorld.");
            return;
        }

#endif
        SetGWorld(gw[theBitmap], nil);
    }
}

// ----------------------------------------------------------------- //
void tb_CopyBitmap(TBitmap srcBitmap, TBitmap dstBitmap, TRect *srcRect, TRect *dstRect, TBoolean Transparent)
// ----------------------------------------------------------------- //

{
    CGrafPtr thePort;

    // int t1, t2;
    // Str255 tt, ttt;

    if ((srcRect->right - srcRect->left) != (dstRect->right - dstRect->left))
    {
        printf("DEBUG: tb_CopyBitmap - Wrong pict width, src=%d dst=%d\n",
               srcRect->right - srcRect->left, dstRect->right - dstRect->left);
        fi_WriteToErrorLog("Wrong pict width");
        return;
    }

    if ((srcRect->bottom - srcRect->top) != (dstRect->bottom - dstRect->top))
    {
        printf("DEBUG: tb_CopyBitmap - Wrong pic height, src=%d dst=%d\n",
               srcRect->bottom - srcRect->top, dstRect->bottom - dstRect->top);
        fi_WriteToErrorLog("Wrong pic height");
        return;
    }

    GetGWorld(&tbsavedPort, &tbsavedDevice);

    if (dstBitmap > 4999)
    {
        SetPortWindowPort(win[dstBitmap - 5000]);
        RGBForeColor(&myBlack);
        RGBBackColor(&myWhite);
        CopyBits(GetPortBitMapForCopyBits(gw[srcBitmap]), GetPortBitMapForCopyBits(GetWindowPort(win[dstBitmap - 5000])), srcRect, dstRect, srcCopy, NULL);

        // TEMPORARY: Manual damage marking for POMME damage tracking
        // TODO: Investigate if POMME's CopyBits should automatically mark damage
        // Currently required because POMME's CopyBits doesn't trigger damage tracking automatically
        // Future improvement: Patch POMME's CopyBits to call DamagePortRegion internally
        DamagePortRegion(dstRect);

        thePort = GetWindowPort(win[dstBitmap - 5000]);

        if (QDIsPortBuffered(thePort))
        {
            RgnHandle theRgn;
            theRgn = NewRgn();
            SetRectRgn(theRgn, dstRect->left, dstRect->top, dstRect->right, dstRect->bottom);
            QDFlushPortBuffer(thePort, theRgn);
            DisposeRgn(theRgn);
        }
    }
    else
    {
        if (dstBitmap >= MaxGWorlds)
        {
            fi_WriteToErrorLog("tb_CopyBitmap 3");
            SetGWorld(tbsavedPort, tbsavedDevice);
            return;
        }

        if (gwFree[dstBitmap])
        {
            fi_WriteToErrorLog("tb_CopyBitmap 4");
            SetGWorld(tbsavedPort, tbsavedDevice);
            return;
        }

        if (srcBitmap >= MaxGWorlds)
        {
            fi_WriteToErrorLog("tb_CopyBitmap 5");
            SetGWorld(tbsavedPort, tbsavedDevice);
            return;
        }

        if (gwFree[srcBitmap])
        {
            fi_WriteToErrorLog("tb_CopyBitmap 6");
            SetGWorld(tbsavedPort, tbsavedDevice);
            return;
        }

        SetGWorld(gw[dstBitmap], nil);

        RGBForeColor(&myBlack);
        RGBBackColor(&myWhite);
        CopyBits(GetPortBitMapForCopyBits(gw[srcBitmap]), GetPortBitMapForCopyBits(gw[dstBitmap]), srcRect, dstRect, srcCopy, NULL);
    }

    SetGWorld(tbsavedPort, tbsavedDevice);
}

// ----------------------------------------------------------------- //
void tb_CopyBitmapGray(TBitmap srcBitmap, TBitmap dstBitmap, TRect *srcRect, TRect *dstRect, TBoolean Transparent)
// ----------------------------------------------------------------- //

{
    if ((srcRect->right - srcRect->left) != (dstRect->right - dstRect->left))
    {
        // fi_WriteToErrorLog("tb_CopyBitmap 1");
        return;
    }

    if ((srcRect->bottom - srcRect->top) != (dstRect->bottom - dstRect->top))
    {
        // fi_WriteToErrorLog("tb_CopyBitmap 2");
        return;
    }

    GetGWorld(&tbsavedPort, &tbsavedDevice);

    if (dstBitmap > 4999)
    {
        SetPortWindowPort(win[dstBitmap - 5000]);
        RGBForeColor(&myBlack);
        RGBBackColor(&myGray);
        CopyBits(GetPortBitMapForCopyBits(gw[srcBitmap]), GetPortBitMapForCopyBits(GetWindowPort(win[dstBitmap - 5000])), srcRect, dstRect, srcCopy, NULL);
    }
    else
    {
        if (dstBitmap >= MaxGWorlds)
        {
            fi_WriteToErrorLog("tb_CopyBitmap 3");
            SetGWorld(tbsavedPort, tbsavedDevice);
            return;
        }

        if (gwFree[dstBitmap])
        {
            fi_WriteToErrorLog("tb_CopyBitmap 4");
            SetGWorld(tbsavedPort, tbsavedDevice);
            return;
        }

        if (srcBitmap >= MaxGWorlds)
        {
            fi_WriteToErrorLog("tb_CopyBitmap 5");
            SetGWorld(tbsavedPort, tbsavedDevice);
            return;
        }

        if (gwFree[srcBitmap])
        {
            fi_WriteToErrorLog("tb_CopyBitmap 6");
            SetGWorld(tbsavedPort, tbsavedDevice);
            return;
        }

        SetGWorld(gw[dstBitmap], nil);

        RGBForeColor(&myGray);
        RGBBackColor(&myWhite);
        CopyBits(GetPortBitMapForCopyBits(gw[srcBitmap]), GetPortBitMapForCopyBits(gw[dstBitmap]), srcRect, dstRect, srcCopy, NULL);
    }

    SetGWorld(tbsavedPort, tbsavedDevice);
}

// ----------------------------------------------------------------- //
void tb_SetDefaultFolder(void)
// ----------------------------------------------------------------- //

{

    HSetVol(NULL, AppFSSpec.vRefNum, AppFSSpec.parID);
}

// ----------------------------------------------------------------- //
static void tb_InitializeBitmapCoreState(void)
// ----------------------------------------------------------------- //
{
    int i;
    BitMap screenBits;

    tb_SetCursor(0);

    // GetDateTime((unsigned long*) &qd.randSeed);
    // csrandom = (unsigned long) clock();
    srand((unsigned)time(NULL));
    // TODO: CurResFile() crashes on modern macOS - resource system incompatible
    // AppRefNum = CurResFile();
    AppRefNum = -1; // Stub value
    // FSpGetFileLocation(AppRefNum, &AppFSSpec);

    // Initialize AppFSSpec with safe default values
    AppFSSpec.vRefNum = 0;
    AppFSSpec.parID = 0;
    strcpy((char *)AppFSSpec.cName, "");

    tbCurrentvRefNum = AppFSSpec.vRefNum;
    tbCurrentDirID = AppFSSpec.parID;

    short prefsVRefNum = 0;
    long prefsDirID = 0;
    OSErr findErr = FindFolder(kOnSystemDisk, 'pref', false, &prefsVRefNum, &prefsDirID);
    if (findErr != noErr)
    {
        // Set default values if preferences folder access fails
        prefsVRefNum = 0;
        prefsDirID = 0;
    }

    restoreValid = false;

    GetQDGlobalsScreenBits(&screenBits);
    screenBounds = screenBits.bounds;

    myWhite.red = 65535;
    myWhite.green = 65535;
    myWhite.blue = 65535;

    myBlack.red = 0;
    myBlack.green = 0;
    myBlack.blue = 0;

    myRed.red = 65535;
    myRed.green = 0;
    myRed.blue = 0;

    myGray.red = 51968;
    myGray.green = 51968;
    myGray.blue = 51968;

    for (i = 0; i < MaxGWorlds; i++)
    {
        gw[i] = nil;
        gwFree[i] = true;
        gwForeColor[i].red = 0;
        gwForeColor[i].green = 0;
        gwForeColor[i].blue = 0;
        gwBackColor[i].red = 65535;
        gwBackColor[i].green = 65535;
        gwBackColor[i].blue = 65535;
    }

    for (i = 0; i < MaxWindows; i++)
    {
        win[i] = nil;
        winFree[i] = true;
        winForeColor[i].red = 0;
        winForeColor[i].green = 0;
        winForeColor[i].blue = 0;
        winBackColor[i].red = 65535;
        winBackColor[i].green = 65535;
        winBackColor[i].blue = 65535;
    }

    MenuFree[0] = false;
    for (i = 1; i < 10; i++)
    {
        MenuFree[i] = true;
    }

    for (i = 0; i < MaxCursors; i++)
    {
        curID[i] = 0;
    }

    for (i = 0; i < MaxRegions; i++)
    {
        RgnFree[i] = true;
    }
}

// ----------------------------------------------------------------- //
static TBoolean tb_CreateSharedEffectBitmaps(void)
// ----------------------------------------------------------------- //
{
    TRect r;

    tb_SetRect(&r, 0, 0, 560, 560);
    fxBuffer = tb_CreateBitmap(&r, 0, kScreenDepth);
    filterBuffer = tb_CreateBitmap(&r, 0, kScreenDepth);

    tb_SetRect(&r, 0, 0, 128, 128);
    scratchBMP = tb_CreateBitmap(&r, 0, kScreenDepth);

    if ((fxBuffer < 0) || (filterBuffer < 0) || (scratchBMP < 0))
    {
        fi_WriteToErrorLog("tb_CreateSharedEffectBitmaps: failed to allocate shared bitmaps");
        return false;
    }

    return true;
}

// ----------------------------------------------------------------- //
TBoolean tb_InitializeBitmapHarness(void)
// ----------------------------------------------------------------- //
{
    BitMap screenBits;

    AppRefNum = -1;
    AppFSSpec.vRefNum = 0;
    AppFSSpec.parID = 0;
    strcpy((char *)AppFSSpec.cName, "");

    tbCurrentvRefNum = AppFSSpec.vRefNum;
    tbCurrentDirID = AppFSSpec.parID;
    restoreValid = false;
    tb_SoundOn = false;

    GetQDGlobalsScreenBits(&screenBits);
    screenBounds = screenBits.bounds;

    tb_InitializeBitmapCoreState();
    return tb_CreateSharedEffectBitmaps();
}

// ----------------------------------------------------------------- //
void tb_InitializeToolbox(void)
// ----------------------------------------------------------------- //

{
    BitMap screenBits;

    // Ensure startup begins with neutral cursor before any gameplay state exists.
    tb_SetCursor(0);

    // GetDateTime((unsigned long*) &qd.randSeed);
    // csrandom = (unsigned long) clock();
    // srand(csrandom);
    // TODO: CurResFile() crashes on modern macOS - resource system incompatible
    // AppRefNum = CurResFile();
    AppRefNum = -1; // Stub value
    // FSpGetFileLocation(AppRefNum, &AppFSSpec);

    // Initialize AppFSSpec with safe default values
    AppFSSpec.vRefNum = 0;
    AppFSSpec.parID = 0;
    strcpy((char *)AppFSSpec.cName, "");

    tbCurrentvRefNum = AppFSSpec.vRefNum;
    tbCurrentDirID = AppFSSpec.parID;
    restoreValid = false;

    GetQDGlobalsScreenBits(&screenBits);
    screenBounds = screenBits.bounds;

    tb_InitializeBitmapCoreState();

    InitializeAsyncSoundPlayer();

    tb_SwithToApplicationFolder();
    tb_CreateSharedEffectBitmaps();
}

// ----------------------------------------------------------------- //
void tb_CloseToolbox(void)
// ----------------------------------------------------------------- //

{
    int i;

    CleanUpSounds(true);

    for (i = 0; i < MaxGWorlds; i++)
        if (gwFree[i] == false)
        {
            if (gw[i] != nil)
            {
                DisposeGWorld(gw[i]);
                gw[i] = nil;
                gwFree[i] = true;
            }
        }
}

PicHandle tb_GetPicture(int i, TBoolean convert) {
    // Load individual .pxt files (>5000 series) using POMME's GetPictureFromFile
    // These files use obfuscated canvas rect (anti-piracy protection) - two patterns:
    //   Pattern 1: T{n}L{n}B{n}R{n} (all four equal, e.g., T1200L1200B1200R1200)
    //   Pattern 2: T{h}L{w}B{h}R{w} (T=B, L=R, e.g., T593L1100B593R1100)
    // POMME's deobfuscation detects both patterns and uses ClipRgn for actual dimensions
    char pixrsrc[64] = {0};
    char tempstr[64] = {0};
    strcpy(pixrsrc, "Oberin Graphics:");
    tb_IntegerToString(i, tempstr);
    strcat(pixrsrc, tempstr);
    strcat(pixrsrc, ".pxt");  // Use original .pxt files (raw PICT data)
    FSSpec tb_FSSpec;
    int e = FSMakeFSSpec(AppFSSpec.vRefNum, 0, pixrsrc, &tb_FSSpec);
    
    // skip512=false: .pxt files are raw PICT data without 512-byte header
    // deobfuscate=true: handle obfuscated canvas rect patterns
    return GetPictureFromFile(&tb_FSSpec, false, true);
}

/*
 This is the original function. We're commenting it out because Pomme doesn't use
 the raw data that this tries to generate. Oberin obfuscates some of the pictures
 by swapping rect sizing parameters. Pomme doesn't use the same formats expected
 and has its own PicHandle format. For simplicity, we're re-writing this function.
 This function here is for historical and documentation purposes.
 
PicHandle tb_GetPicture(int i, TBoolean convert)
{
    PicHandle thePict;
    FSSpec PictFSSpec;
    // FSSpec                   xPictFSSpec;
    char cname[kStringLength];
    // char                     xname[kStringLength];
    long dataLength;
    Str255 name;
    // Str255                   namex;
    long theDirID;
    TBoolean isDirectory;

    char text[kStringLength];
    char temp[kStringLength];

#ifndef _DEBUGGING
    tb_IntegerToString(i, cname);
    strcat(cname, ".pxt");

    tb_CtoPStr255((char *)cname, (unsigned char *)name);
#endif

#ifdef _DEBUGGING
    tb_IntegerToString(i, cname);
    strcat(cname, ".pct");
    tb_CtoPStr255(cname, name);
#endif

    // Use C string directly - POMME expects C strings, not Pascal strings
    char fullPath[256];
    strcpy(fullPath, "Oberin Graphics:");
    strcat(fullPath, cname);
    
    Error = FSMakeFSSpec(AppFSSpec.vRefNum, 0, fullPath, &PictFSSpec);
    if (Error != noErr)
    {
        printf("tb_GetPicture: FSMakeFSSpec failed for picture %d, error %d\n", i, Error);
        return nil;
    }

    Error = FSpOpenDF(&PictFSSpec, fsRdPerm, &refNum);
    if (Error != noErr)
    {
        printf("tb_GetPicture: FSpOpenDF failed for picture %d, error %d\n", i, Error);
        return nil;
    }

    Error = GetEOF(refNum, &dataLength);
    if (Error != noErr || dataLength <= 0 || dataLength > 10 * 1024 * 1024)
    { // Max 10MB sanity check
        printf("tb_GetPicture: GetEOF failed or invalid size for picture %d, error %d, size %ld\n", i, Error, dataLength);
        FSClose(refNum);
        return nil;
    }

#ifdef _DEBUGGING
    Error = SetFPos(refNum, fsFromStart, 512);
    dataLength = dataLength - 512;
#endif

    thePict = (PicHandle)NewHandle(dataLength);

    if (thePict != nil)
    {
        HLock((Handle)thePict);
        Error = FSRead(refNum, &dataLength, (Ptr)*thePict);

        HUnlock((Handle)thePict);
        Error = FSClose(refNum);

#ifndef _DEBUGGING
        (**(thePict)).picFrame.left = 0;
        (**(thePict)).picFrame.top = 0;
#endif

#ifdef _DEBUGGING

        if (convert)
        {
            (**(thePict)).picFrame.left = (**(thePict)).picFrame.right;
            (**(thePict)).picFrame.top = (**(thePict)).picFrame.bottom;

            tb_IntegerToString(i, xname);
            strcat(xname, ".pxt");
            
            // Bypass GetDirectoryID - construct path directly for POMME compatibility
            char fullSavePath[256];
            strcpy(fullSavePath, "Oberin Graphics:");
            strcat(fullSavePath, xname);
            tb_CtoPStr255(fullSavePath, namex);
            FSMakeFSSpec(AppFSSpec.vRefNum, AppFSSpec.parID, namex, &xPictFSSpec);
            Error = FSpDelete(&xPictFSSpec);
            Error = FSpCreate(&xPictFSSpec, Creator, FileType, smSystemScript);
            Error = FSpOpenDF(&xPictFSSpec, fsRdWrPerm, &refNum);
            Error = FSWrite(refNum, &dataLength, *thePict);
            Error = FSClose(refNum);
            KillPicture(thePict);
            return (nil);
        }

#endif

        return (thePict);
    }

    fi_WriteToErrorLog("Unable to load graphic");

    return (nil);
}
 */

/*
FUNCTION MyDrawFilePicture(pictFileRefNum: Integer; destRect: Rect): OSErr;

CONST
����cPicFileHeaderSize = 512;

VAR
����myPic:����������PicHandle;
����dataLength:�����LongInt;
����err:������������OSErr;

{�������{This listing assumes the current graphics port is set.}

����err := GetEOF(pictFileRefNum,dataLength);�������������������{get file length}
����IF err = noErr THEN {
��������err := SetFPos(pictFileRefNum,fsFromStart,
����������������������������cPicFileHeaderSize);��������{move past the 512-byte 'PICT' }
��������������������������������������������������������{ file headeRend
��������dataLength := dataLength - cPicFileHeaderSize;������������������{remove 512-byte }
������������������������������������������������{ 'PICT' file header from file length}
��������myPic := PicHandle(NewHandle(dataLength)); {allocate picture handle}
��������IF (err = noErr) & (myPic <> NIL) THEN {
������������HLock(Handle(myPic));�����������{lock picture handle before using FSRead}
������������err := FSRead(pictFileRefNum,dataLength,Ptr(myPic^));�������������������{read file}
������������HUnlock(Handle(myPic));���������{unlock picture handle after using FSRead}
������������MyAdjustDestRect(myPic,destRect);���������������{see Listing 7-7}
������������DrawPicture(myPic,destRect);
������������IF QDError <> noErr THEN
����������������; {likely error is that there is insufficient memory}
������������KillPicture(myPic);
��������};
����};
����MyDrawFilePicture := err;

};
*/
// ----------------------------------------------------------------- //
void tb_DrawPictureToBitmap(TBitmap dstBitmap, int Picture, int h, int v, TRect *r)
// ----------------------------------------------------------------- //

{
    // WindowRef             oldWindow;
    // TRect                                    s;
    CGrafPtr thePort;

    SetRect(r, 0, 0, 0, 0);

    // if (dstBitmap>4999)
    // {
    // h=h+hOffset;
    // v=v+vOffset;
    // }

#if (Debug == true)

    if ((dstBitmap < 5000) && (gwFree[dstBitmap] == true))
    {
        tb_DisplayError("tb_DrawPictureToBitmap:  Illegal destination bitmap.");
        return;
    }

    if ((dstBitmap > 4999) && (winFree[dstBitmap - 5000] == true))
    {
        tb_DisplayError("tb_DrawPictureToBitmap:  Illegal destination window.");
        return;
    }

    if ((dstBitmap < 5000) && ((dstBitmap < 0) || (dstBitmap >= MaxGWorlds)))
    {
        tb_DisplayError("tb_DrawPictureToBitmap:  Illegal destination bitmap bounds.");
        return;
    }

    if ((dstBitmap >= MaxGWorlds) && ((dstBitmap < 5000) || (dstBitmap >= 5000 + MaxWindows)))
    {
        tb_DisplayError("tb_DrawPictureToBitmap:  Illegal destination windows bounds.");
        return;
    }

#endif

    // Picture loading split by ID range:
    // > 5000: Individual .pxt files from disk (data fork) - ALL OBFUSCATED with inverted canvas rect
    // ≤ 5000: General.pxt resource fork - NOT OBFUSCATED (standard PICT format)
    // Exception: Picture 10000 loads from General.pxt despite being > 5000
    if ((Picture > 5000) && (Picture != 10000))
        PHandle = tb_GetPicture(Picture, false);
    else
    {
        // Use POMME's GetPicture with caching - now fully compatible with 100% opcode support
        PHandle = GetPictureCached(Picture);
    }
    if (PHandle == nil && (Picture > 5000) && (Picture != 10000))
    {
        // Some migrated assets can live in General.pxt even for IDs > 5000.
        PHandle = GetPictureCached(Picture);
    }

    if (PHandle != nil)
    {
        HLock((Handle)PHandle);

        // QDGetPictureBounds was introduced in the framework for mach-o, must not be in the libs provided by CW
#ifdef __MWERKS__
        r->right = r->left + ((**(PHandle)).picFrame.right - (**(PHandle)).picFrame.left);
        r->bottom = r->top + ((**(PHandle)).picFrame.bottom - (**(PHandle)).picFrame.top);
#else
        Rect tempRect;
        QDGetPictureBounds(PHandle, &tempRect);
        r->right = r->left + tempRect.right - tempRect.left;
        r->bottom = r->top + tempRect.bottom - tempRect.top;
#endif
        OffsetRect(r, h, v);

        if (dstBitmap > 4999)
        {
#if (Debug == true)

            if (win[dstBitmap - 5000] == NULL)
            {
                HUnlock((Handle)PHandle);

                if ((Picture > 5000) && (Picture != 10000))
                    KillPicture(PHandle);
                else
                    ReleaseResource((Handle)PHandle);

                return;
            }

#endif
            // GetGWorld(&tbsavedPort, &tbsavedDevice);
            // SetGWorld(gw[scratchBMP], nil);
            // DrawPicture(PHandle,&s);
            // SetGWorld(tbsavedPort, tbsavedDevice);
            /// CopyBits( GetPortBitMapForCopyBits( gw[scratchBMP] ), GetPortBitMapForCopyBits(GetWindowPort( win[dstBitmap-5000] )), &s, r, srcCopy, NULL );
            GetGWorld(&tbsavedPort, &tbsavedDevice);

            SetPortWindowPort(win[dstBitmap - 5000]);

            // POMME DrawPicture workaround: Ensure exact size match
            Rect picBounds;
#ifdef __MWERKS__
            picBounds = (**(PHandle)).picFrame;
#else
            QDGetPictureBounds(PHandle, &picBounds);
#endif
            // Create rect with picture's natural size at the desired position
            Rect drawRect;
            drawRect.left = r->left;
            drawRect.top = r->top;
            drawRect.right = r->left + (picBounds.right - picBounds.left);
            drawRect.bottom = r->top + (picBounds.bottom - picBounds.top);

            DrawPicture(PHandle, &drawRect);

            SetGWorld(tbsavedPort, tbsavedDevice);

            thePort = GetWindowPort(win[dstBitmap - 5000]);

            if (QDIsPortBuffered(thePort))
            {
                RgnHandle theRgn;
                theRgn = NewRgn();
                SetRectRgn(theRgn, r->left, r->top, r->right, r->bottom);
                QDFlushPortBuffer(thePort, theRgn);
                DisposeRgn(theRgn);
            }
        }
        else
        {
#if (Debug == true)

            if (gw[dstBitmap] == NULL)
            {
                HUnlock((Handle)PHandle);

                if ((Picture > 5000) && (Picture != 10000))
                    KillPicture(PHandle);
                else
                    ReleaseResource((Handle)PHandle);

                return;
            }

#endif
            GetGWorld(&tbsavedPort, &tbsavedDevice);

            SetGWorld(gw[dstBitmap], nil);

            // POMME DrawPicture workaround: Ensure exact size match
            Rect picBounds;
#ifdef __MWERKS__
            picBounds = (**(PHandle)).picFrame;
#else
            QDGetPictureBounds(PHandle, &picBounds);
#endif
            // Create rect with picture's natural size at the desired position
            Rect drawRect;
            drawRect.left = r->left;
            drawRect.top = r->top;
            drawRect.right = r->left + (picBounds.right - picBounds.left);
            drawRect.bottom = r->top + (picBounds.bottom - picBounds.top);

            DrawPicture(PHandle, &drawRect);

            SetGWorld(tbsavedPort, tbsavedDevice);
        }

        HUnlock((Handle)PHandle);

        if ((Picture > 5000) && (Picture != 10000))
            KillPicture(PHandle);
        else
            ReleaseResource((Handle)PHandle);
    }
    else
    {
        // tb_DisplayError("tb_DrawPictureToBitmap:  Null Picture.");
        return;
    }

    return;
}

// ----------------------------------------------------------------- //
void tb_DisposeBitmap(TBitmap Bitmap)
// ----------------------------------------------------------------- //

{
    int i;

    if (Bitmap > 4999)
        return;

    if (gwFree[Bitmap] == true)
        return;

    if (gw[Bitmap] != nil)
    {
        for (i = 0; i < MaxWindows; i++)
            if (winFree[i] == false)
                if (win[i] != nil)
                {
                    SetPortWindowPort(win[i]);
                    break;
                }

        UnlockPixels(GetGWorldPixMap(gw[Bitmap]));

        DisposeGWorld(gw[Bitmap]);
        gw[Bitmap] = nil;
        gwFree[Bitmap] = true;
    }
}

// ----------------------------------------------------------------- //
void tb_DisposeOfWindow(TWindow theWindow)
// ----------------------------------------------------------------- //

{

    if (theWindow < 5000)
        return;

    if (winFree[theWindow - 5000] == true)
        return;

    if (win[theWindow - 5000] != nil)
    {
        DisposeWindow(win[theWindow - 5000]);
        win[theWindow - 5000] = nil;
        winFree[theWindow - 5000] = true;
    }
}

// ----------------------------------------------------------------- //
int tb_CreateBitmap(TRect *r, int Picture, int Depth)
// ----------------------------------------------------------------- //

{

    int i;
    int found = -1;
    TRect t;
    char *q;
    char *w;
    short tempRight;
    short tempLeft;
    short tempBottom;
    short tempTop;
    FSSpec tb_FSSpec;
    int e;

    for (i = 0; i < MaxGWorlds; i++)
        if (gwFree[i] == true)
        {
            found = i;
            break;
        }

    if (found == -1)
        return (GWorldError);

    if (Picture > 0)
    {
        // Picture loading split by ID range (same logic as tb_DrawPictureToBitmap):
        // > 5000: Individual .pxt files (data fork) - ALL OBFUSCATED
        // ≤ 5000: General.pxt resource fork - NOT OBFUSCATED
        if ((Picture > 5000) && (Picture != 10000))
        {
            PHandle = tb_GetPicture(Picture, false);
        }
        else
        {
            PHandle = GetPictureCached(Picture);
        }
        if (PHandle == nil && (Picture > 5000) && (Picture != 10000))
        {
            // Some migrated assets can live in General.pxt even for IDs > 5000.
            PHandle = GetPictureCached(Picture);
        }
        if (PHandle == nil)
        {
            return (GWorldError);
        }

        SetRect(r, 0, 0, 0, 0);

        if (PHandle != nil)
        {
            HLock((Handle)PHandle);

            // QDGetPictureBounds was introduced in the framework for mach-o, must not be in the libs provided by CW
#ifdef __MWERKS__
            r->right = r->left + ((**(PHandle)).picFrame.right - (**(PHandle)).picFrame.left);
            r->bottom = r->top + ((**(PHandle)).picFrame.bottom - (**(PHandle)).picFrame.top);
#else
            Rect tempRect;
            QDGetPictureBounds(PHandle, &tempRect);
            r->right = r->left + tempRect.right - tempRect.left;
            r->bottom = r->top + tempRect.bottom - tempRect.top;
#endif
            GWorldFlags gWorldFlags = 0;
#ifndef __MWERKS__
            gWorldFlags = kNativeEndianPixMap;
#endif
            Error = NewGWorld(&gw[found], Depth, r, nil, nil, gWorldFlags);
            gwRect[found] = *r;

            if (Error != noErr)
            {
                tb_NumToString(Picture, q);
                strcpy(w, "tb_CreateBitmap: Unable to create GWorld, error with ");
                strcat(w, q);
#if (Debug == true)
                tb_DisplayError(w);
                strcpy(w, "Error code: ");
                tb_NumToString(Error, q);
                strcat(w, q);
                tb_DisplayError(w);
#endif
                strcpy(w, "Unable to create GWorld, error with ");
                strcat(w, q);
                fi_WriteToErrorLog(w);
                return (GWorldError);
            }

            MoveHHi((Handle)gw[found]);
            GetGWorld(&tbsavedPort, &tbsavedDevice);
            LockPixels(GetGWorldPixMap(gw[found]));
            SetGWorld(gw[found], nil);

            DrawPicture(PHandle, r);

            HUnlock((Handle)PHandle);

            if ((Picture > 5000) && (Picture != 10000))
                KillPicture(PHandle);
            else
                ReleaseResource((Handle)PHandle);

            RGBForeColor(&myBlack);
            RGBBackColor(&myWhite);
            gwForeColor[found].red = 0;
            gwForeColor[found].green = 0;
            gwForeColor[found].blue = 0;
            gwBackColor[found].red = 65535;
            gwBackColor[found].green = 65535;
            gwBackColor[found].blue = 65535;
            gwPixMapHdl[found] = GetGWorldPixMap(gw[found]);
            gwBaseAddress[found] = GetPixBaseAddr(gwPixMapHdl[found]);
            gwRowBytes[found] = (*gwPixMapHdl[found])->rowBytes & 0x3FFF;
            SetGWorld(tbsavedPort, tbsavedDevice);
        }
        else
        {
            SysBeep(0);
#if (Debug == true)
            tb_DisplayError("tb_CreateBitmap:  Nil picture.");
#endif
            fi_WriteToErrorLog("Nil Picture");
        }
    }
    else
    {
        GWorldFlags gWorldFlags = 0;
#ifndef __MWERKS__
        gWorldFlags = kNativeEndianPixMap;
#endif
        t = *r;
        OffsetRect(&t, -t.left, -t.top);
        Error = NewGWorld(&gw[found], Depth, &t, NULL, NULL, gWorldFlags);
        gwRect[found] = t;
        MoveHHi((Handle)gw[found]);
        GetGWorld(&tbsavedPort, &tbsavedDevice);
        LockPixels(GetGWorldPixMap(gw[found]));
        SetGWorld(gw[found], nil);
        // RGBForeColor(&myWhite);
        // PaintRect(&t);
        RGBForeColor(&myBlack);
        RGBBackColor(&myWhite);
        gwForeColor[found].red = 0;
        gwForeColor[found].green = 0;
        gwForeColor[found].blue = 0;
        gwBackColor[found].red = 65535;
        gwBackColor[found].green = 65535;
        gwBackColor[found].blue = 65535;
        gwPixMapHdl[found] = GetGWorldPixMap(gw[found]);
        gwBaseAddress[found] = GetPixBaseAddr(gwPixMapHdl[found]);
        gwRowBytes[found] = (*gwPixMapHdl[found])->rowBytes & 0x3FFF;
        SetGWorld(tbsavedPort, tbsavedDevice);
    }

    gwFree[found] = false;

    return (found);
}

// ----------------------------------------------------------------- //
TBoolean tb_PascalStringsEqual(unsigned char str1[], unsigned char str2[])
// ----------------------------------------------------------------- //

{

    int len1 = 0;
    int len2 = 0;
    int i;

    len1 = str1[0];
    len2 = str2[0];

    if (len1 != len2)
        return (false);

    for (i = 1; i <= len1; i++)
        if (str1[i] != str2[i])
            return (false);

    return (true);
}

// ----------------------------------------------------------------- //
void tb_PascaltoCStr(Str255 thePString, char StrC[kStringLength])
// ----------------------------------------------------------------- //

{

    int len;

    len = thePString[0];
    BlockMove(&thePString[1], &StrC[0], len);
    StrC[len] = '\0';
}

// ----------------------------------------------------------------- //
void tb_CopyStringAt(char *str1, char *str2, int pos)
// ----------------------------------------------------------------- //

{
    int i;

    strcpy(str2, "");

    if (strlen(str1) < pos)
        return;

    i = pos;

    do
    {
        str2[i - pos] = str1[i];
        i++;
    } while ((str1[i] != '\0') && (i < strlen(str1)));

    str2[i - pos] = '\0';
}

// ----------------------------------------------------------------- //
void tb_DeleteStringPadding(char *str1)
// ----------------------------------------------------------------- //

{
    int i;
    char str2[kStringLength];
    int s;
    int e;

    if (strcmp(str1, "") == 0)
        return;

    s = 0;

    e = (int)strlen(str1);

    i = 0;

    while (str1[s] == ' ')
        s++;

    while (str1[e - 1] == ' ')
        e--;

    if ((s == 0) && (e == strlen(str1)))
        return;

    strcpy(str2, "");

    if (s >= e)
        return;

    for (i = s; i < e; i++)
    {
        str2[i - s] = str1[i];
        str2[i - s + 1] = '\0';
    }

    strcpy(str1, str2);
}

// ----------------------------------------------------------------- //
void tb_CtoPStr255(char *str, unsigned char str2[])
// ----------------------------------------------------------------- //

{

    int len = 0;
    int i;

    for (i = 0; i < 255; i++)
        if (str[i] == '\0')
        {
            len = i;
            break;
        }

    str2[0] = len;

    for (i = 1; i <= len; i++)
        str2[i] = str[i - 1];
}

void tb_CtoPStr31(char *str, unsigned char str2[])
{

    int len = 0;
    int i;

    for (i = 0; i < 31; i++)
        if (str[i] == '\0')
        {
            len = i;
            break;
        }

    str2[0] = len;

    for (i = 1; i <= len; i++)
        str2[i] = str[i - 1];
}

// ----------------------------------------------------------------- //
int tb_GetWindowMatch(WindowPtr wp) // Ignore this function.  It is Mac specific.
// ----------------------------------------------------------------- //

{
    int i;

    for (i = 0; i < MaxWindows; i++)
        if (wp == win[i])
            return (i + 5000);

    return (-1);
}

char *tb_Unscramble(char text[kStringLength])
{
    int len = (int)strlen(text);
    int cpt;
    static char real[kStringLength];

    int k[10] = {5, 3, 3, 4, 1, 4, 3, 1, 0, 3};

    strcpy(real, "");

    for (cpt = 0; cpt < len; cpt++)
    {
        if ((int)text[cpt] < 91)
            real[cpt] = text[cpt] + k[cpt % 10];
        else
            real[cpt] = text[cpt] - k[cpt % 10];
    }

    real[len] = '\0';

    return (real);
}

// Return date or time
// ----------------------------------------------------------------- //
char *tb_getTimeAndDate(char getWhat[kStringLength])
// ----------------------------------------------------------------- //

{
    long t;
    DateTimeRec Date;
    unsigned long Secs;
    static char dateAndTime[kStringLength]; //[128];
    char temp[kStringLength];        //[50];

    t = ReadDateTime(&Secs);
    strcpy(dateAndTime, "[");
    SecondsToDate((unsigned int)Secs, &Date);

    if (strcmp(getWhat, "date&time") == 0 || strcmp(getWhat, "date") == 0)
    {
        tb_IntegerToString(Date.day, temp);

        strcat(dateAndTime, temp);

        strcat(dateAndTime, "/");

        tb_IntegerToString(Date.month, temp);

        strcat(dateAndTime, temp);

        strcat(dateAndTime, "/");

        tb_IntegerToString(Date.year, temp);

        strcat(dateAndTime, temp);
    }
    if (strcmp(getWhat, "date&time") == 0)
        strcat(dateAndTime, " at ");

    if (strcmp(getWhat, "date&time") == 0 || strcmp(getWhat, "time") == 0)
    {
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

        strcat(dateAndTime, "]");
    }
    return (dateAndTime);
};

// MaxScreenDepth returns the maximum bit depth that the monitor is capable of
// (i.e. 8 for 256 colors).
short MaxScreenDepth(GDHandle theGDevice)
{
    short x;
    short hasThisDepth = 1;

    for (x = 2; x <= 32; x *= 2)
        if (HasDepth(theGDevice, x, gdDevType, 1))
            hasThisDepth = x;
        else
            break;

    return hasThisDepth;
}

// Returns true if the monitor supports the given depth
Boolean SupportsDepth(GDHandle theGDevice, short aDepth)
{
    GDHandle savedDevice;
    Boolean val;

    savedDevice = GetGDevice();
    SetGDevice(theGDevice);

    val = HasDepth(theGDevice, aDepth, 1 << gdDevType, GetScreenMode(theGDevice));

    SetGDevice(savedDevice);

    return val;
}

// GetScreenDepth returns the current bit depth of this monitor.
short GetScreenDepth(GDHandle theGDevice)
{
    return 32; // Default depth - stub implementation
}

// SetScreenDepth changes the bit depth of the screen (the number of colors that it can
// display at once).
void SetScreenDepth(GDHandle theGDevice, short newDepth)
{
    GDHandle savedDevice;

    savedDevice = GetGDevice();
    SetGDevice(theGDevice);

    if (newDepth != GetScreenDepth(theGDevice))
        if (HasDepth(theGDevice, newDepth, 1 << gdDevType, GetScreenMode(theGDevice)))
            SetDepth(theGDevice, newDepth, 1 << gdDevType, GetScreenMode(theGDevice));

    SetGDevice(savedDevice);
}

// Returns true if the monitor supports the given mode
Boolean SupportsMode(GDHandle theGDevice, short aMode)
{
    GDHandle savedDevice;
    Boolean val;

    savedDevice = GetGDevice();
    SetGDevice(theGDevice);

    val = HasDepth(theGDevice, GetScreenDepth(theGDevice), 1 << gdDevType, aMode);

    SetGDevice(savedDevice);

    return val;
}

// GetScreenMode returns one if the monitor is displaying colors, zero if it's displaying in grays.
short GetScreenMode(GDHandle theGDevice)
{
    if (TestDeviceAttribute(theGDevice, gdDevType))
        return 1; // colors
    else
        return 0; // grays
}

// SetScreenMode sets this monitor to color if 1 is sent, or grays if zero is sent.
void SetScreenMode(GDHandle theGDevice, short newMode)
{
    GDHandle savedDevice;

    savedDevice = GetGDevice();
    SetGDevice(theGDevice);

    if (newMode != GetScreenMode(theGDevice))
        if (HasDepth(theGDevice, GetScreenDepth(theGDevice), 1 << gdDevType, newMode))
            SetDepth(theGDevice, GetScreenDepth(theGDevice), 1 << gdDevType, newMode);

    SetGDevice(savedDevice);
}

// SetScreenModeDepth sets the monitor to the color mode and depth specified.
void SetScreenModeDepth(GDHandle theGDevice, short newDepth, short newMode)
{
    GDHandle savedDevice;

    savedDevice = GetGDevice();
    SetGDevice(theGDevice);

    if ((newDepth != GetScreenDepth(theGDevice)) || (newMode != GetScreenMode(theGDevice)))
        if (HasDepth(theGDevice, newDepth, 1 << gdDevType, newMode))
            SetDepth(theGDevice, newDepth, 1 << gdDevType, newMode);

    SetGDevice(savedDevice);
}

/*
static char* MDString (inString)
char *inString;
{
  MD5_CTX mdContext;
    int i;
  char q[32], t[32];
  unsigned int len = strlen (inString);

//fi_WriteToErrorLog("Start");
  MD5Init (&mdContext);
  MD5Update (&mdContext, inString, len);
  MD5Final (&mdContext);
  t[0]='\0';
    for (i = 0; i < 16; i++)
  {
    sprintf(q,"%02x",mdContext.digest[i]);
    strcat(t,q);
  }
  t[14]='\0';
  //fi_WriteToErrorLog(t);
  return t;

}

*/
char *HASH_MD5(char *inString)
{
    MD5_CTX mdContext;
    int i;
    char q[32];
    static char t[32];
    unsigned long len = strlen(inString);

    // fi_WriteToErrorLog("Start");
    MD5Init(&mdContext);
    MD5Update(&mdContext, (unsigned char *)inString, (unsigned int) len);
    MD5Final(&mdContext);
    t[0] = '\0';
    for (i = 0; i < 16; i++)
    {
        snprintf(q, 3, "%02x", mdContext.digest[i]);
        strcat(t, q);
    }
    t[14] = '\0';
    // fi_WriteToErrorLog(t);
    return t;
}

#ifdef __cplusplus
}
#endif
