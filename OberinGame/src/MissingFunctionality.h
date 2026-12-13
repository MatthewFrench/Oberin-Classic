#ifndef MISSING_FUNCTIONALITY_H
#define MISSING_FUNCTIONALITY_H

#include "Remap.h"
#include "Pomme.h"
#include "PommeTypes.h"
#include "PommeEnums.h"
#include <stdlib.h>

#ifndef TRUE
#define TRUE 1
#define FALSE 0
#endif

#define PtInRect(pt, rect)                               \
    ((pt).h >= (rect)->left && (pt).h < (rect)->right && \
     (pt).v >= (rect)->top && (pt).v < (rect)->bottom)

#ifdef __cplusplus
extern "C" {
#endif

// Random number generation shim.
// Defaults preserve platform behavior (arc4random on Apple, rand elsewhere),
// and tests can opt into deterministic output by setting a fixed seed.
unsigned int oberin_Random(void);
void oberin_SetDeterministicRandomSeed(unsigned int seed);
void oberin_ClearDeterministicRandomSeed(void);

#define Random() oberin_Random()

// Menu bar aware GetMouse function
void GetMouseWithMenuBarCorrection(Point* mouseLoc);
void SyncCurrentPortToMouseWindow(void);

// Redirect GetMouse calls to our menu bar aware version
#define GetMouse GetMouseWithMenuBarCorrection

// Menu bar rendering function for event loop integration (surface-only approach)
void RenderMenuBarsOnAllWindows(void);

// Check if ImGui UI is capturing mouse (to prevent gameplay input during menu interaction)
bool UI_IsMouseCaptured(void);

#define CALLBACK_API(rtn,procName)  typedef rtn (*procName)
#define STACK_UPP_TYPE(procName)     procName

typedef struct RgnRecord {
    short rgnSize;      // size of this record in bytes
    Rect  rgnBBox;      // bounding box of the region
    short rgnData[1];   // variable-length region data
} RgnRecord, *RgnPtr;
typedef RgnPtr *RgnHandle;
extern RgnHandle NewRgn(void);

typedef WindowPtr WindowRef;
typedef void (*UniversalProcPtr)(void);

struct TXNObjectRecord;
typedef struct TXNObjectRecord *TXNObject;

typedef struct DialogRecord*   DialogPtr;
typedef unsigned short         DialogItemIndex;
typedef unsigned char          Boolean;

typedef struct
{
    short what;
    intptr_t message;  // Pointer-sized (32-bit on 32-bit, 64-bit on 64-bit)
    int32_t when;
    Point where;
    short modifiers;
} EventRecord;

// Compile-time verification that message field is pointer-sized
#ifdef __cplusplus
static_assert(sizeof(((EventRecord*)0)->message) == sizeof(void*),
               "EventRecord.message must be pointer-sized for storing window pointers");
#else
_Static_assert(sizeof(((EventRecord*)0)->message) == sizeof(void*),
               "EventRecord.message must be pointer-sized for storing window pointers");
#endif

// now, the callback signature:
typedef Boolean (*ModalFilterUPP)(
    DialogPtr        theDialog,
    EventRecord     *theEvent,
    DialogItemIndex *itemHit
);

typedef struct RgnRecord   RgnRec;

// a pointer to a region record
typedef RgnRec *           RgnPtr;

// a “handle” (pointer to a pointer) to a region record
typedef RgnPtr *           RgnHandle;

typedef short MenuID;
// the concrete record for a menu in classic QuickDraw
struct MenuInfo {
  MenuID      menuID;
  short       menuWidth;
  short       menuHeight;
  Handle      menuProc;
  long        enableFlags;
  Str255      menuData;
};
typedef struct MenuInfo        MenuInfo;
typedef MenuInfo             *MenuPtr;
typedef MenuPtr              *MenuHandle;
typedef MenuHandle MenuRef;

// Forward declare SDL types and provide helper function
struct SDL_Window;
typedef struct SDL_Window SDL_Window;
SDL_Window* GetSDLWindowForGWorld(GWorldPtr gworld);

typedef struct CCRsrRecord *CCrsrHandle;

// Process Manager constants
enum {
    extendedBlock = 0,
    launchContinue = 0x4000,
    procNotFound = -600
};

// …other ParamBlockRec types like HVolumeParam, AccessParam, etc.…

/* —————— the individual PBRec structs —————— */

// I/O-style operations (PBRead, PBWrite, etc.)
typedef struct HIOParam {
    // ioParam.ioNamePtr, ioParam.ioVRefNum, ioParam.ioFRefNum, ioParam.ioBuffer, ioParam.ioReqCount, etc.
    UInt8 _opaque;
} HIOParam;

// File-specific ops (PBOpen, PBClose, PBGetFInfo, PBSetFInfo, etc.)
typedef struct HFileParam {
    // fileParam.ioNamePtr, fileParam.ioVRefNum, fileParam.ioFRefNum, fileParam.ioFDirIndex, fileParam.ioFlAttrib, etc.
    UInt8 _opaque;
} HFileParam;

typedef struct QElem {
    struct QElem *qLink;    // next element in async‐call queue
    SInt16        qType;    // record type (always 1 for File Manager)
    SInt16        qData[1]; // placeholder for whatever data follows
} QElem;
typedef QElem *QElemPtr;     // pointer to that queue element :contentReference[oaicite:0]{index=0}

typedef Boolean (*ModalFilterProcPtr)(DialogPtr, EventRecord*, SInt16*);

// ————————————————————————————————————————————————
// 3) FSVolumeRefNum
// Defined in Files.h (CarbonCore.framework)
// ————————————————————————————————————————————————
typedef SInt16 FSVolumeRefNum;

// Directory ops (PBGetCatInfo, PBSetCatInfo, PBCatMove, etc.)
typedef struct HFileInfo {
    StringPtr ioNamePtr;
    short ioVRefNum;
    short ioFRefNum;
    char ioFVersNum;
    char filler1;
    short ioFDirIndex;
    char ioFlAttrib;
    char ioFlVersNum;
    char ioFlFndrInfo[16];
    long ioDirID;
    short ioFlStBlk;
    long ioFlLgLen;
    long ioFlPyLen;
    short ioFlRStBlk;
    long ioFlRLgLen;
    long ioFlRPyLen;
    long ioFlCrDat;
    long ioFlMdDat;
    long ioFlParID;  // Parent directory ID
} HFileInfo;

typedef struct DInfo {
    StringPtr ioNamePtr;
    short ioVRefNum;
    short ioFRefNum;
    char ioFVersNum;
    char filler1;
    short ioFDirIndex;
    char ioFlAttrib;
    char ioFlVersNum;
    short ioDrUsrWds[8];
    long ioDrDirID;
    short ioDrNmFls;
    short pad[9];
} DInfo;

typedef struct CInfoPBRec {
    union {
        HFileInfo hFileInfo;
        DInfo dirInfo;
    };
} CInfoPBRec;

// Create‐file ops (PBHCreate, PBCreateFile, etc.)
typedef struct HCreateParam {
    // createParam.ioNamePtr, createParam.ioVRefNum, createParam.ioFDirIndex, createParam.ioDirID, etc.
    UInt8 _opaque;
} HCreateParam;

// Make directory / remove directory (PBMakeDir, PBHDelete, etc.)
typedef struct HDirParm {
    // dirParam.ioNamePtr, dirParam.ioVRefNum, dirParam.ioDirID, etc.
    UInt8 _opaque;
} HDirParm;

// File ID–based ops (PBHGetFInfo, PBHRstFLock, etc.)
typedef struct FIDParam {
    // fidParam.ioNamePtr, fidParam.ioVRefNum, fidParam.ioFRefNum, fidParam.ioDirID, etc.
    UInt8 _opaque;
} FIDParam;

// Catalog search & iterate (PBGetCatInfoExtended, PBSearch, etc.)
typedef struct CSParam {
    // csParam.ioNamePtr, csParam.ioVRefNum, csParam.ioFDirIndex, csParam.ioCreateDate, etc.
    UInt8 _opaque;
} CSParam;

// Working‐directory ops (PBGetWDInfo, PBSetWDInfo, etc.)
typedef struct WDParam {
    // wdParam.ioNamePtr, wdParam.ioVRefNum, wdParam.ioWDDirID, etc.
    UInt8 _opaque;
} WDParam;

// Object‐based (OpenMetaObj) ops (PBGetCatID, PBSetCatID, etc.)
typedef struct ObjParam {
    // objParam.ioNamePtr, objParam.ioVRefNum, objParam.ioDirID, objParam.ioFlFndrInfo, etc.
    UInt8 _opaque;
} ObjParam;

// File‐copy ops (PBHCopyFile, PBCopyFileAsync, etc.)
typedef struct CopyParam {
    // copyParam.ioNamePtr, copyParam.ioVRefNum, copyParam.ioFRefNum, copyParam.ioNewName, etc.
    UInt8 _opaque;
} CopyParam;

// Foreign/private parameter block for HFS fork metadata (rarely used)
typedef struct ForeignPrivParam {
    // foreignPrivParam.ioNamePtr, foreignPrivParam.ioFlAttrib, foreignPrivParam.ioFlUnused[...], etc.
    UInt8 _opaque;
} ForeignPrivParam;

/* —————— the union of them all —————— */
union HParamBlockRec;
typedef HParamBlockRec *HParmBlkPtr;

typedef void (*IOCompletionProcPtr)(HParmBlkPtr paramBlock, SInt32 result);
typedef IOCompletionProcPtr IOCompletionUPP;

typedef struct HVolumeParam {
    QElemPtr           qLink;           /* queue link in header for async calls */
    SInt16             qType;           /* record type for safety (always 1)       */
    Ptr                ioCmdAddr;       /* File Manager trap dispatch address     */
    IOCompletionUPP    ioCompletion;    /* async completion routine (NULL for sync) */
    volatile OSErr     ioResult;        /* result code (set on return)            */
  
    StringPtr          ioNamePtr;       /* Pascal string: volume name buffer      */
    FSVolumeRefNum     ioVRefNum;       /* input: vRefNum (DrvNum) for mount/unmount */
    SInt16             ioVRefNumStore;  /* output: actual vRefNum assigned         */
    SInt16             ioVolIndex;      /* volume index (0–n) for PBHGetVInfo      */

    UInt32             ioVCrDate;       /* volume creation date/time              */
    UInt32             ioVLsMod;        /* volume last‐modified date/time         */
    UInt32             ioVAtrb;         /* volume attribute flags (e.g. lock/unlock) */
    UInt32             ioVNmFls;        /* number of files on the volume          */
    UInt32             ioVDirSt;        /* allocation block start of the directory */
    UInt32             ioVBlLn;         /* volume allocation block length         */
} HVolumeParam, *HVolumeParamPtr;

typedef union HParamBlockRec {
    HIOParam           ioParam;
    HFileParam         fileParam;
    HVolumeParam       volumeParam;
    CInfoPBRec         catInfoParam;
    HCreateParam       createParam;
    HDirParm           dirParam;
    FIDParam           fidParam;
    CSParam            csParam;
    WDParam            wdParam;
    ObjParam           objParam;
    CopyParam          copyParam;
    ForeignPrivParam   foreignPrivParam;
    // …if you need any other legacy PBRec types, add them here…
} HParamBlockRec;

// HParmBlkPtr is a pointer to that union
typedef HParamBlockRec *HParmBlkPtr;
typedef CInfoPBRec *CInfoPBPtr;

typedef struct OpaqueURLReference*    URLReference;

typedef struct OpaqueEventLoopTimerRef* EventLoopTimerRef;

// This is a stub, functionality will need replaced
typedef struct ListRec ListRec;

typedef ListRec *ListPtr;     // a pointer to a ListRec
typedef ListPtr *ListHandle;  // a handle (pointer‐to‐pointer) to that record
typedef ListHandle ListRef;   // synonym (ListRef is now obsolete) :contentReference[oaicite:1]{index=1}

// in <Dialogs.h> (Carbon.framework)

typedef unsigned char   UInt8;
typedef signed short    SInt16;
typedef UInt32          ResType;
typedef char            Str255[256];

// pure-C equivalent of the AlertHook UPP
typedef void (*AlertHookUPP)(
  short    itemPressed,
  DialogPtr theDialog
);

typedef struct AlertStdAlertParamRec {
    SInt16         dialogWidth;      // 0 = use default width
    ModalFilterUPP dlgStdFilterUPP;  // your filter (or NULL)
    AlertHookUPP   dlgAlertHookUPP;  // your hook (or NULL)
    UInt8          defaultButton;    // 1-based index of default
    UInt8          cancelButton;     // 1-based index of cancel (0 = none)
    UInt32         helpMessageID;    // resource ID of help string (0 = none)
    Str255         alertText;        // the main alert message (Pascal string)
    Str255         defaultText;      // override for “OK” button text
    Str255         cancelText;       // override for “Cancel” button text
    
    
    Boolean          movable;         /* alert is movable?              */
    Boolean          helpButton;      /* include a Help button?         */
    ModalFilterUPP   filterProc;      /* your modal-filter callback     */
    StringPtr        otherText;       /* text for Other (left) button   */
    UInt16           position;        /* window positioning constant */
} AlertStdAlertParamRec, *AlertStdAlertParamPtr;

#define kFontIDGeneva 3
#define kFontIDAppleChancery 100
#define kFontIDNotoSansJP 101
#define kWindowContentRgn 33
#define kWindowStructureRgn 32  
#define kWindowTitleBarRgn 34
#define kWindowDragRgn 20

bool WaitMouseMoved(TPoint startPt);
void ShowWindow(WindowPtr theWindow);
void HideWindow(WindowPtr theWindow);
void BeginMenuBarRedrawBatch(void);
void EndMenuBarRedrawBatch(void);
void KillPicture(PicHandle picHandle);
Boolean SectRect(
  const Rect *r1,
  const Rect *r2,
  Rect       *rResult
);
typedef SndCallBackProcPtr SndCallBackUPP;
SndCallBackUPP NewSndCallBackUPP(SndCallBackProcPtr userRoutine);
OSErr SndPlay(SndChannelPtr chan, SndListHandle sndHdl, bool async);
OSStatus MoveWindowStructure(WindowPtr window, short hGlobal, short vGlobal);
typedef UInt16 WindowRegionCode;
OSStatus SetWindowBounds(WindowRef window, WindowRegionCode regionCode, const Rect *globalBounds);
OSErr ReadDateTime(unsigned long *time);
typedef struct DateTimeRec
{
    short year;      // Full 4-digit year (e.g., 2025)
    short month;     // 1 = January, 12 = December
    short day;       // 1..31
    short hour;      // 0..23
    short minute;    // 0..59
    short second;    // 0..59
    short dayOfWeek; // 1 = Sunday, 7 = Saturday (Mac convention)
} DateTimeRec;
void SecondsToDate(UInt32 secs, DateTimeRec *d);
typedef struct OpaqueDragRef *DragReference;
typedef DragReference DragRef;
typedef OSErr (*DragReceiveHandlerProcPtr)(
    WindowPtr theWindow,
    void *handlerRefCon,
    DragReference theDrag);
typedef enum
{
    kDragTrackingEnterHandler,
    kDragTrackingLeaveHandler,
    kDragTrackingEnterWindow,
    kDragTrackingLeaveWindow,
    kDragTrackingInWindow
} DragTrackingMessage;
typedef OSErr (*DragTrackingHandlerProcPtr)(
    DragTrackingMessage message,
    WindowRef theWindow,
    void *handlerRefCon,
    DragReference theDrag);

typedef DragTrackingHandlerProcPtr DragTrackingHandlerUPP;
typedef DragReceiveHandlerProcPtr DragReceiveHandlerUPP;
OSStatus NewDrag(DragReference *newDrag);

typedef struct
{
    short v;
    short h;
} Cell;

typedef struct
{
    long descriptorType;
    void *dataHandle;
} AEDesc, AEDescList;

typedef struct
{
    long version;
    void *reserved;
} URLEvent;

typedef struct
{
    long version;
    void *reserved;
} URLCallbackInfo;

enum {
    kAlertDefaultOKText       = -1,  /* use system “OK” text */
    kAlertDefaultCancelText   = -1   /* use system “Cancel” text */
};

enum {
    kAlertStdAlertOKButton     = 1,  /* the “OK” (default) button */
    kAlertStdAlertCancelButton = 2   /* the “Cancel” button    */
};

enum {
    kWindowDefaultPosition     = 0   /* center on screen (same as
                                          kWindowAlertPositionParentWindowScreen) */
};

enum {
    kAlertStopAlert     = 0,  // “stop” icon (stop sign / hand)
    kAlertNoteAlert     = 1,  // “note” icon (information ℹ︎)
    kAlertCautionAlert  = 2,  // “caution” icon (exclamation ⚠)
    kAlertPlainAlert    = 3   // no icon
};
typedef SInt16 AlertType;

extern OSStatus
StandardAlert(
    AlertType                      inAlertType,
    ConstStr255Param               inAlertStdText,
    ConstStr255Param               inInformativeText,
    const AlertStdAlertParamRec *  inAlertParam,
    short *                        outItemHit
);

void SetRectRgn(
  RgnHandle rgn,
  short     left,
  short     top,
  short     right,
  short     bottom
);

void RectRgn(RgnHandle rgn, const Rect *r);

// Window Management Functions
void SelectWindow(WindowPtr window);
void SelectDocumentWindowWithoutRaise(WindowPtr window);
void MoveWindow(WindowPtr window, short h, short v, Boolean front);
void SizeWindow(WindowPtr window, short w, short h, Boolean update);
void LocalToGlobal(Point *pt);
void SetPortWindowPort(WindowPtr window);
short GetMBarHeight(void);

// Text Rendering Functions
void TextFont(short font);
void TextFace(short face);
void TextSize(short size);
void DrawString(ConstStr255Param s);

// Region Management Functions
void GetRegionBounds(RgnHandle region, Rect *bounds);
void CopyRgn(RgnHandle srcRgn, RgnHandle dstRgn);
void OffsetRgn(RgnHandle rgn, short dh, short dv);
void DisposeRgn(RgnHandle rgn);
void SetPt(Point *pt, short h, short v);

// Drag & Drop Functions
typedef UInt32 DragImageFlags;
OSErr TrackDrag(DragRef theDrag, const EventRecord *theEvent, RgnHandle limitRect);
void DisposeDrag(DragRef theDrag);
OSErr SetDragImage(DragRef theDrag, PixMapHandle imagePixMap, RgnHandle imageRgn, Point imageOffset, DragImageFlags imageFlags);
void DragManager_ServiceFrame(void);
void DragManager_HandleCancel(void);
Boolean DragManager_GetActiveGlobalPoint(Point *outPoint);

// Missing Menu and Window Constants
#define kDocumentWindowClass 6
#define kModalWindowClass 10
#define kFloatingWindowClass 5

// Window Attribute Constants (Carbon)
// Individual attribute flags (can be combined with bitwise OR)
#define kWindowNoAttributes             0x0000
#define kWindowCloseBoxAttribute        0x0001    // Include close box/button
#define kWindowHorizontalZoomAttribute  0x0002    // Horizontal zoom box
#define kWindowVerticalZoomAttribute    0x0004    // Vertical zoom box  
#define kWindowResizableAttribute       0x0008    // Resize capability
#define kWindowCollapseBoxAttribute     0x0010    // Collapse box (minimize button)
#define kWindowNoActivatesAttribute     0x0020    // Don't activate on click
#define kWindowNoUpdatesAttribute       0x0040    // Don't send update events
#define kWindowOpaqueForEventsAttribute 0x0080    // Opaque for mouse events
#define kWindowNoShadowAttribute        0x0200    // No drop shadow

// Common attribute combinations used in Oberin
#define kWindowStandardFloatingAttributes (kWindowCloseBoxAttribute | kWindowResizableAttribute)  // 0x09 = 9
#define kWindowStandardDocumentAttributes (kWindowCloseBoxAttribute | kWindowCollapseBoxAttribute | kWindowResizableAttribute | kWindowHorizontalZoomAttribute | kWindowVerticalZoomAttribute)

#define kDragStandardTranslucency 0

// Menu Command Type
typedef UInt32 MenuCommand;
#define FOUR_CHAR_CODE(x) (x)

// Apple Event Types (reuse existing AEDesc)
typedef AEDesc AppleEvent;

// File System Functions
OSErr PBHGetVInfoSync(HParmBlkPtr paramBlock);
OSErr PBGetCatInfoSync(CInfoPBPtr paramBlock);
typedef FSSpec* FSSpecPtr;

// File Info Constants
#define ioDirMask 0x10

// Additional Missing Functions
typedef PixMap BitMap;  // BitMap is similar to PixMap
void HiliteWindow(WindowPtr window, Boolean highlight);
void BitMapToRegion(RgnHandle region, const BitMap *bMap);
Boolean PtInRgn(Point pt, RgnHandle rgn);
void GetFNum(ConstStr255Param name, short *familyID);

// Text Edit Constants
#define teFlushLeft 0

// More Missing Functions
void TETextBox(const char *text, int textLength, const Rect *box, short just);
void GetQDGlobalsScreenBits(BitMap *screenBits);
WindowPtr GetNewCWindow(short windowID, void *wStorage, WindowPtr behind);
OSErr CreateNewWindow(short windowClass, short windowAttributes, const Rect *contentBounds, WindowPtr *outWindow);

// Drag Manager Functions
OSErr InstallTrackingHandler(DragTrackingHandlerUPP trackingHandler, WindowPtr window, void *handlerRefCon);
OSErr InstallReceiveHandler(DragReceiveHandlerUPP receiveHandler, WindowPtr window, void *handlerRefCon);
DragReceiveHandlerUPP NewDragReceiveHandlerUPP(DragReceiveHandlerProcPtr userRoutine);

// Core Foundation Types
typedef void* CFStringRef;
#define CFSTR(cStr) ((CFStringRef)(cStr))


// System Constants  
#define gestaltSystemVersion 'sysv'

// More Drag Functions
DragTrackingHandlerUPP NewDragTrackingHandlerUPP(DragTrackingHandlerProcPtr userRoutine);

// File System Functions
OSErr HSetVol(ConstStr255Param volName, short vRefNum, long dirID);

// Apple Event Constants and Functions  
#define kCoreEventClass 'aevt'
#define kAEOpenApplication 'oapp'
#define kAEOpenDocuments 'odoc'
#define kAEPrintDocuments 'pdoc'
#define kAEQuitApplication 'quit'

// Apple Event Error Codes
#define errAEEventNotHandled -1708

typedef OSErr (*AEEventHandlerProcPtr)(const AppleEvent *theAppleEvent, AppleEvent *reply, long handlerRefcon);
typedef AEEventHandlerProcPtr AEEventHandlerUPP;
AEEventHandlerUPP NewAEEventHandlerUPP(AEEventHandlerProcPtr userRoutine);
OSErr AEInstallEventHandler(OSType theAEEventClass, OSType theAEEventID, AEEventHandlerUPP handler, long handlerRefcon, Boolean isSysHandler);

// System Functions
OSErr Gestalt(OSType selector, long *response);

// Modal Dialog Functions
ModalFilterUPP NewModalFilterUPP(ModalFilterProcPtr userRoutine);

// Event Constants
#define nullEvent 0
#define mouseDown 1
#define mouseUp 2
#define keyDown 3
#define autoKey 5
#define activateEvt 8
#define osEvt 15
#define kHighLevelEvent 23
#define charCodeMask 0x000000FF
#define cmdKey 0x0100
#define macShiftKey 0x0200
#define macOptionKey 0x0800
#define macControlKey 0x1000
#define keyDownMask 0x08
#define autoKeyMask 0x10
#define updateMask 0x40
#define mDownMask 0x02
#define mUpMask 0x04
#define suspendResumeMessage 0x01

// Window Finding Functions
typedef char CharParameter;
void GlobalToLocal(Point *pt);
short FindWindow(Point thePoint, WindowPtr *window);
long MenuKey(CharParameter ch);

// Window Part Constants
#define inDrag 4

// Pattern Type
typedef unsigned char Pattern[8];

// Final Missing Functions
MenuHandle GetMenu(short resourceID);
void DragWindow(WindowPtr window, Point startPt, const Rect *boundsRect);

// More System Functions
void GetQDGlobalsBlack(Pattern *black);
Boolean TrackGoAway(WindowPtr window, Point thePt);
void GetDialogItem(DialogPtr theDialog, short itemNo, short *itemType, Handle *item, Rect *box);

// Window Part Constants
#define inGoAway 6

// Control and Dialog Types
typedef struct ControlRecord *ControlHandle;
#define updateEvt 6

// Dialog Functions
WindowPtr GetDialogWindow(DialogPtr dialog);
void SetPortDialogPort(DialogPtr dialog);
void DrawDialog(DialogPtr dialog);

// Volume Functions
OSErr HGetVol(StringPtr volName, short *vRefNum, long *dirID);

// File Control Block Type
typedef struct FCBPBRec {
    StringPtr ioNamePtr;
    short ioFCBIndx;
    short ioVRefNum;
    short ioFCBVRefNum;
    long ioRefNum;
    long ioFCBParID;
} FCBPBRec;

// Control Functions
void HiliteControl(ControlHandle control, short hiliteState);

// Update Functions
void BeginUpdate(WindowPtr window);
void EndUpdate(WindowPtr window);

// Menu Functions
void InsertMenu(MenuHandle menu, short beforeID);
void AppendMenuItemText(MenuHandle menu, ConstStr255Param text);
void SetMenuItemSubmenu(MenuHandle menu, short item, MenuHandle submenu);
void SetItemCmd(MenuHandle menu, short item, CharParameter cmdChar);
void DrawMenuBar(void);
void GetMenuItemText(MenuHandle menu, short item, Str255 itemString);
void HiliteMenu(short menuID);

// Window Class Type
typedef short WindowClass;

// More Window Part Constants
#define inDesk 0
#define inMenuBar 1
#define inSysWindow 2
#define inContent 3
#define inGrow 5
#define inZoomIn 7
#define inZoomOut 8

// Event Mask Constants
#define keyCodeMask 0x0000FF00
#define mDownMask 0x02
#define mUpMask 0x04

// Menu and Window Functions
long MenuSelect(Point startPt);
OSErr GetWindowClass(WindowPtr window, WindowClass *outClass);
WindowPtr FrontWindow(void);

// File System Functions
OSErr PBGetFCBInfoSync(FCBPBRec *paramBlock);

// Menu Item Functions
void DisableMenuItem(MenuHandle menu, short item);
void EnableMenuItem(MenuHandle menu, short item);
short CountMenuItems(MenuHandle menu);
void CheckMenuItem(MenuHandle menu, short item, Boolean checked);

// String Functions
void StringToNum(const char* theString, SInt32 *theNum);

// Event Constants
#define resumeFlag 0x01

// Dialog Functions
DialogPtr GetNewDialog(short dialogID, void *dStorage, WindowPtr behind);
void ParamText(ConstStr255Param param0, ConstStr255Param param1, ConstStr255Param param2, ConstStr255Param param3);
void ModalDialog(ModalFilterUPP modalFilter, short *itemHit);
void DisposeDialog(DialogPtr theDialog);

// Region Painting Functions
void PaintRgn(RgnHandle rgn);
void OpenRgn(void);
void CloseRgn(RgnHandle rgn);


// Event Functions
Boolean WaitNextEvent(short eventMask, EventRecord *theEvent, UInt32 sleep, RgnHandle mouseRgn);
OSErr AEProcessAppleEvent(const EventRecord *theEventRecord);

// SDL Window Bridge Functions
void UpdateSDLWindowFromGWorld(GWorldPtr gworld, const Rect* dstRect);
void UpdateSDLWindowSurfaceFromSourceGWorld(GWorldPtr sourceGWorld,
                                            WindowPtr targetWindow,
                                            const Rect* sourceRect,
                                            const Rect* targetRect);
void RenderDamagedPommeWindows(void);

// Process Types (forward declare ProcessSerialNumber first)
typedef struct ProcessSerialNumber {
    UInt32 highLongOfPSN;
    UInt32 lowLongOfPSN;
} ProcessSerialNumber;

typedef struct {
    short recordSize;
    OSType processInfoMask;
    OSType processType;
    OSType processSignature;
    ProcessSerialNumber processPSN;
    SInt32 processMode;
    UInt32 processSize;
    UInt32 processFreeMemory;
    ProcessSerialNumber nextPSN;
    Str255 processName;
} ProcessInfoRec;

typedef struct LaunchParamBlockRec {
    UInt32 reserved1;
    UInt16 reserved2;
    UInt16 launchBlockID;
    UInt32 launchEPBLength;
    UInt16 launchFileFlags;
    UInt32 launchControlFlags;
    FSSpec launchAppSpec;
    ProcessSerialNumber launchProcessSN;
    UInt32 launchPreferredSize;
    UInt32 launchMinimumSize;
    UInt32 launchAvailableSize;
    void *launchAppParameters;
} LaunchParamBlockRec;

// Process Constants
extern const ProcessSerialNumber kNoProcess;

// Apple Event types (must be before function declarations)
typedef OSType DescType;
typedef OSType AEEventClass;
typedef OSType AEEventID;

// Process Manager Functions
OSErr LaunchApplication(LaunchParamBlockRec *launchParams);
OSErr GetNextProcess(ProcessSerialNumber *psn);
OSErr CopyProcessName(ProcessSerialNumber *psn, CFStringRef *name);
OSErr Mac_GetProcessInformation(ProcessSerialNumber *psn, ProcessInfoRec *info);
#ifndef _WIN32
#define GetProcessInformation Mac_GetProcessInformation
#endif
long CFStringCompare(CFStringRef str1, CFStringRef str2, long options);


// Additional Process Manager constants
enum {
    extendedBlockLen = 0,
    typeProcessSerialNumber = 'psn '
};

// Apple Event constants
enum {
    kAutoGenerateReturnID = -1,
    kAnyTransactionID = 0,
    kAENoReply = 1,
    kAECanInteract = 32,
    kAENormalPriority = 0,
    kAEDefaultTimeout = -1
};

// Apple Event Types
typedef struct AEAddressDesc {
    OSType descriptorType;
    void *dataHandle;
} AEAddressDesc;

// Apple Event Functions (now that AEAddressDesc is defined)
OSErr AECreateDesc(DescType typeCode, const void *dataPtr, Size dataSize, AEAddressDesc *result);
OSErr AECreateAppleEvent(AEEventClass theAEEventClass, AEEventID theAEEventID, const AEAddressDesc *target, short returnID, long transactionID, AppleEvent *result);
OSErr AESend(const AppleEvent *theAppleEvent, AppleEvent *reply, long sendMode, long sendPriority, long timeOutInTicks, void *replyFilter, void *universalProcPtr);

// Font Types
typedef struct FontInfo {
    short ascent;
    short descent;
    short widMax;
    short leading;
} FontInfo;

// Font Functions
const char* GetClassicInterfaceFontName(void);
void GetFontInfo(FontInfo *info);
short StringWidth(ConstStr255Param s);

// Text Drawing Functions
void TextMode(short mode);

// File Permission Constants
#define fsRdWrShPerm 3
#define iuSystemScript 0

// Window Port Functions
WindowPtr GetWindowFromPort(GrafPtr port);


// Text Style Constants
#define underline 2
#define shadow 8
#define outline 4
#define italic 1
#define bold 16

// Note: Text state is now per-graphics-port in POMME (authentic Mac Classic API)

// Notification Manager Types
typedef struct NMRec {
    void *qLink;
    short qType;
    short nmFlags;
    void *nmPrivate;
    short nmReserved;
    short nmMark;
    Handle nmIcon;
    Handle nmSound;
    StringPtr nmStr;
    void *nmResp;
    void *nmRefCon;
} NMRec;

// Notification Manager Constants and Functions
#define nmType 8
OSErr NMInstall(NMRec *nmReqPtr);
OSErr NMRemove(NMRec *nmReqPtr);

// Graphics Types and Functions
typedef PixMapHandle PixPatHandle;
PixPatHandle GetPixPat(short patID);
void FillCRect(const Rect *rect, PixPatHandle pixPat);

// Window Title Functions
void GetWTitle(WindowPtr window, Str255 title);
void SetWTitle(WindowPtr window, ConstStr255Param title);

// Main-loop heartbeat + throttled loop-guard diagnostics.
// Usage:
// 1) Main loop should call oberin_RecordMainLoopHeartbeat() once per cycle/frame.
// 2) Potentially-unbounded loops can periodically call oberin_CheckLoopGuardAndMaybeLog().
typedef struct OberinLoopGuardState
{
    unsigned long nextCheckIteration;
    unsigned long lastLogTick;
    unsigned long firstStallTick;
} OberinLoopGuardState;

void oberin_RecordMainLoopHeartbeat(void);
unsigned long oberin_GetMainLoopHeartbeatTick(void);
void oberin_ResetLoopGuardState(OberinLoopGuardState *state);
Boolean oberin_CheckLoopGuardAndMaybeLog(
    OberinLoopGuardState *state,
    const char *loopTag,
    unsigned long iteration,
    unsigned long checkEveryIterations,
    unsigned long stallThresholdTicks,
    unsigned long logIntervalTicks
);

// Timing Functions
void Delay(long numTicks, unsigned long *finalTicks);

// Graphics Clipping Functions
void ClipRect(const Rect *r);
void SetCPixel(short h, short v, const RGBColor *cPix);

// QuickDraw Functions
Boolean QDIsPortBuffered(CGrafPtr port);
void QDFlushPortBuffer(CGrafPtr port, RgnHandle region);
void QDGetPictureBounds(PicHandle myPicture, Rect *rect);
PicHandle GetPictureCached(short PICTresourceID);
void ResetGetPictureCachedMissCount(void);
int GetGetPictureCachedMissCount(void);

// Pixel Functions
void UnlockPixels(PixMapHandle pm);

// Memory Functions  
void MoveHHi(Handle h);

// GWorld Types
typedef UInt32 GWorldFlags;
#define kNativeEndianPixMap 0x01

// Graphics Device Types and Functions  
#define gdDevType 0
GDHandle GetGDevice(void);
void SetGDevice(GDHandle device);
Boolean HasDepth(GDHandle device, short depth, short whichFlags, short flags);
OSErr SetDepth(GDHandle device, short depth, short whichFlags, short flags);
Boolean TestDeviceAttribute(GDHandle device, short attribute);

// Pixel Pattern Functions
void DisposePixPat(PixPatHandle pixPat);

typedef struct OberinCursorImage
{
    int width;
    int height;
    int hotX;
    int hotY;
    int usedMonochromeFallback;
    unsigned char* rgba;
} OberinCursorImage;

// Cursor Functions
void SetCCursor(CCrsrHandle cCrsr);
CCrsrHandle GetCCursor(short crsrID);
Boolean oberin_CCursorUsesSystemFallback(CCrsrHandle cCrsr);
Boolean oberin_LoadCCursorImage(short crsrID, OberinCursorImage* outImage);
void oberin_FreeCursorImage(OberinCursorImage* image);

// Menu Creation Functions
MenuHandle NewMenu(short menuID, ConstStr255Param menuTitle);
void InsertMenuItem(MenuHandle menu, ConstStr255Param itemString, short afterItem);

// Window Functions
OSErr GetWindowBounds(WindowPtr window, WindowRegionCode regionCode, Rect *globalBounds);
WindowPtr NewCWindow(void *wStorage, const Rect *boundsRect, ConstStr255Param title, Boolean visible, short procID, WindowPtr behind, Boolean goAwayFlag, long refCon);
void DisposeWindow(WindowPtr window);

// Window Region Constants
#define kWindowStructureRgn 32

// Window Procedure Constants
#define noGrowDocProc 0
#define plainDBox 1

#ifdef __cplusplus
}
#endif

#endif // MISSING_FUNCTIONALITY_H
