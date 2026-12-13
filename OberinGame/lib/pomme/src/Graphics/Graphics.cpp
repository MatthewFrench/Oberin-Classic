#include "Pomme.h"
#include "PommeFiles.h"
#include "PommeGraphics.h"
#include "PommeMemory.h"
#include "SysFont.h"
#include "Utilities/memstream.h"

#include <iostream>
#include <memory>
#include <cstring>

using namespace Pomme;
using namespace Pomme::Graphics;

// Helper: Check if mask pixel is black (should copy) or white (should skip)
static inline bool MaskIsBlack(UInt32 maskValue)
{
	const UInt32 rgb = maskValue & 0x00FFFFFF;

	// QuickDraw masks in Oberin are overwhelmingly binary black/white. Fast-path
	// those values before falling back to the grayscale threshold logic that
	// preserves the historical "black copies / white keeps destination" behavior.
	if (rgb == 0x000000)
		return true;
	if (rgb == 0xFFFFFF)
		return false;

	const UInt32 maskR = (rgb >> 16) & 0xFF;
	const UInt32 maskG = (rgb >> 8) & 0xFF;
	const UInt32 maskB = rgb & 0xFF;
	return (maskR + maskG + maskB) < (128u * 3u);
}

static bool IntersectRects(const Rect *r1, Rect *r2)
{
	r2->left = std::max(r1->left, r2->left);
	r2->right = std::min(r1->right, r2->right);
	r2->top = std::max(r1->top, r2->top);
	r2->bottom = std::min(r1->bottom, r2->bottom);
	return r2->left < r2->right && r2->top < r2->bottom;
}

// ---------------------------------------------------------------------------- -
// Types

struct GrafPortImpl
{
	GrafPort port;
	ARGBPixmap pixels;
	bool dirty;
	Rect dirtyRect;
	Rect clipRect;
	PixMap macpm;
	PixMap *macpmPtr;

	// Mac Classic text state (per-port, as in original QuickDraw)
	short txFont; // Font ID for this port
	short txSize; // Font size for this port
	short txFace; // Style flags for this port
	short txMode; // Text mode for this port
	
	// Mac Classic pen state (per-port, as in original QuickDraw)
	UInt32 penFG; // Foreground color (ARGB)
	UInt32 penBG; // Background color (ARGB)
	int penX;     // Pen X position
	int penY;     // Pen Y position
	short penWidth;  // Pen width (PenSize)
	short penHeight; // Pen height (PenSize)

	GrafPortImpl(const Rect boundsRect)
		: port({boundsRect, this}), pixels(boundsRect.right - boundsRect.left, boundsRect.bottom - boundsRect.top), dirty(false), dirtyRect{}, clipRect(boundsRect), txFont(0) // Default to systemFont
		  ,
		  txSize(12) // Default to 12pt
		  ,
		  txFace(0) // Default to normal style
		  ,
		  txMode(0) // Default to srcCopy
		  ,
		  penFG(0xFF000000) // Default to opaque black
		  ,
		  penBG(0xFFFFFFFF) // Default to opaque white
		  ,
		  penX(0), penY(0), // Default pen position at origin
		  penWidth(1), penHeight(1) // Default 1x1 pen size
	{
		macpm = {};
		macpm.bounds = boundsRect;
		macpm.pixelSize = 32;
		macpm.rowBytes = (pixels.width * macpm.pixelSize / 8) | (1 << 15); // bit 15 = 1: structure is PixMap, not BitMap
		macpm._impl = (Ptr)&pixels;
		macpmPtr = &macpm;
	}

	void DamageRegion(const Rect &r)
	{
		if (!dirty)
		{
			dirtyRect = r;
		}
		else
		{
			// Already dirty, expand existing dirty rect
			dirtyRect.top = std::min(dirtyRect.top, r.top);
			dirtyRect.left = std::min(dirtyRect.left, r.left);
			dirtyRect.bottom = std::max(dirtyRect.bottom, r.bottom);
			dirtyRect.right = std::max(dirtyRect.right, r.right);
		}
		dirty = true;
	}

	void DamageRegion(SInt16 x, SInt16 y, SInt16 w, SInt16 h)
	{
		Rect r = {y, x, static_cast<SInt16>(y + h), static_cast<SInt16>(x + w)};
		DamageRegion(r);
	}

	~GrafPortImpl()
	{
		macpm._impl = nullptr;
	}
};

// ---------------------------------------------------------------------------- -
// Internal State

static std::unique_ptr<GrafPortImpl> screenPort = nullptr;
static GrafPortImpl *curPort = nullptr;

static Rect GetEffectiveClipRect(const GrafPortImpl* port)
{
	Rect effective = port->clipRect;
	IntersectRects(&port->port.portRect, &effective);
	return effective;
}

static inline bool PointInRect(const Rect& r, int x, int y)
{
	return x >= r.left && x < r.right && y >= r.top && y < r.bottom;
}

// ---------------------------------------------------------------------------- -
// Initialization

CGrafPtr Pomme::Graphics::GetScreenPort(void)
{
	return &screenPort->port;
}

void Pomme::Graphics::Init()
{
	Rect boundsRect = {0, 0, 480, 640};
	screenPort = std::make_unique<GrafPortImpl>(boundsRect);
	curPort = screenPort.get();
}

void Pomme::Graphics::SetPortClipRect(const Rect* clipRect)
{
	if (!curPort)
	{
		return;
	}

	if (!clipRect)
	{
		curPort->clipRect = curPort->port.portRect;
		return;
	}

	Rect clipped = *clipRect;
	if (!IntersectRects(&curPort->port.portRect, &clipped))
	{
		// Preserve the requested "empty clip region" semantics.
		clipped = {0, 0, 0, 0};
	}

	curPort->clipRect = clipped;
}

// ---------------------------------------------------------------------------- -
// Internal utils

static UInt32 GetEightColorPaletteValue(long color)
{
	switch (color)
	{
	case whiteColor:
		return clut4[0];
	case yellowColor:
		return clut4[1];
	case redColor:
		return clut4[3];
	case magentaColor:
		return clut4[4];
	case blackColor:
		return clut4[15];
	case cyanColor:
		return clut4[7];
	case greenColor:
		return clut4[8]; // I'm assuming this is light green rather than dark
	case blueColor:
		return clut4[6];
	default:
		return 0xFF'FF'00'FF;
	}
}

// ---------------------------------------------------------------------------- -
// Errors

OSErr QDError(void)
{
	TODOMINOR();
	return noErr;
}

// ---------------------------------------------------------------------------- -
// PICT resources

static PicHandle GetPictureFromStream(std::istream &stream, bool skip512, bool deobfuscate = false)
{
	ARGBPixmap pm = ReadPICT(stream, skip512, false, deobfuscate);

	// Validate pixmap dimensions and data size for memory safety
	if (pm.width <= 0 || pm.height <= 0) {
		std::cerr << "Error: Invalid ARGBPixmap dimensions " << pm.width << "x" << pm.height << "\n";
		return nil;
	}
	
	size_t expectedSize = (size_t)pm.width * (size_t)pm.height * 4;
	if (pm.data.size() != expectedSize) {
		std::cerr << "Error: ARGBPixmap data size mismatch - expected " << expectedSize 
		          << " bytes for " << pm.width << "x" << pm.height 
		          << " but got " << pm.data.size() << " bytes\n";
		return nil;
	}

	// Tack the data onto the end of the Picture struct,
	// so that DisposeHandle frees both the Picture and the data.
	PicHandle ph = (PicHandle)NewHandle(int(sizeof(Picture) + pm.data.size()));

	Picture &pic = **ph;
	Ptr pixels = (Ptr)*ph + sizeof(Picture);

	pic.picFrame = Rect{0, 0, (SInt16)pm.height, (SInt16)pm.width};
	pic.picSize = -1;
	pic.__pomme_pixelsARGB32 = pixels;

	memcpy(pic.__pomme_pixelsARGB32, pm.data.data(), pm.data.size());

	return ph;
}

PicHandle ClonePicture(PicHandle originalPicture)
{
	if (originalPicture == nil)
		return nil;

	Picture *originalPic = *originalPicture;
	if (originalPic == nil)
		return nil;

	// Get dimensions from original picture
	int width = originalPic->picFrame.right - originalPic->picFrame.left;
	int height = originalPic->picFrame.bottom - originalPic->picFrame.top;
	int totalPixels = width * height;
	int pixelDataSize = totalPixels * 4; // 4 bytes per ARGB32 pixel

	// Create new handle using same pattern as GetPictureFromStream
	PicHandle clonedHandle = (PicHandle)NewHandle(int(sizeof(Picture) + pixelDataSize));
	if (clonedHandle == nil)
		return nil;

	Picture &clonedPic = **clonedHandle;
	Ptr clonedPixels = (Ptr)*clonedHandle + sizeof(Picture);

	// Copy all Picture structure fields (not pointers, the values)
	clonedPic.picSize = originalPic->picSize;
	clonedPic.picFrame.left = originalPic->picFrame.left;
	clonedPic.picFrame.top = originalPic->picFrame.top;
	clonedPic.picFrame.right = originalPic->picFrame.right;
	clonedPic.picFrame.bottom = originalPic->picFrame.bottom;

	// Set pixel pointer to our new data area
	clonedPic.__pomme_pixelsARGB32 = clonedPixels;

	// Copy pixel data value by value (not pointer copying)
	if (originalPic->__pomme_pixelsARGB32 != nil && totalPixels > 0)
	{
		UInt32 *srcPixels = (UInt32 *)originalPic->__pomme_pixelsARGB32;
		UInt32 *dstPixels = (UInt32 *)clonedPic.__pomme_pixelsARGB32;

		for (int i = 0; i < totalPixels; i++)
		{
			dstPixels[i] = srcPixels[i]; // Copy each pixel value
		}
	}

	return clonedHandle;
}

PicHandle GetPicture(short PICTresourceID)
{
	Handle rawResource = GetResource('PICT', PICTresourceID);
	if (rawResource == nil)
		return nil;

	memstream stream(*rawResource, GetHandleSize(rawResource));
	PicHandle ph = GetPictureFromStream(stream, false);
	ReleaseResource(rawResource);
	return ph;
}

PicHandle GetPictureFromFile(const FSSpec *spec, bool skip512, bool deobfuscate)
{
	short refNum;

	OSErr error = FSpOpenDF(spec, fsRdPerm, &refNum);
	if (error != noErr)
		return nil;

	auto &stream = Pomme::Files::GetStream(refNum);
	PicHandle ph = GetPictureFromStream(stream, skip512, deobfuscate);
	FSClose(refNum);
	return ph;
}

// ---------------------------------------------------------------------------- -
// Rect

void SetRect(Rect *r, short left, short top, short right, short bottom)
{
	r->left = left;
	r->top = top;
	r->right = right;
	r->bottom = bottom;
}

void OffsetRect(Rect *r, short dh, short dv)
{
	r->left += dh;
	r->right += dh;
	r->top += dv;
	r->bottom += dv;
}

// ---------------------------------------------------------------------------- -
// GWorld

static inline GrafPortImpl &GetImpl(GWorldPtr offscreenGWorld)
{
	// Check for completely invalid pointer (NULL or clearly garbage)
	if (!offscreenGWorld)
	{
		throw std::runtime_error("GetImpl: NULL GWorld pointer");
	}
	
	// Check for disposed/uninitialized GWorld
	if (!offscreenGWorld->_impl)
	{
		fprintf(stderr, "[ERROR] GetImpl: GWorld %p has NULL _impl - already disposed or never initialized\n", offscreenGWorld);
		fflush(stderr);
		throw std::runtime_error("GetImpl: GWorld has NULL _impl (disposed or uninitialized)");
	}
	
	return *(GrafPortImpl *)offscreenGWorld->_impl;
}

static inline ARGBPixmap &GetImpl(PixMapPtr pixMap)
{
	return *(ARGBPixmap *)pixMap->_impl;
}

OSErr NewGWorld(GWorldPtr *offscreenGWorld, short pixelDepth, const Rect *boundsRect, void *junk1, void *junk2, long junk3)
{
	(void)pixelDepth;
	(void)junk1;
	(void)junk2;
	(void)junk3;

	GrafPortImpl *impl = new GrafPortImpl(*boundsRect);
	*offscreenGWorld = &impl->port;
	return noErr;
}

void DisposeGWorld(GWorldPtr offscreenGWorld)
{
	if (!offscreenGWorld) return;
	if (!offscreenGWorld->_impl) return;  // Already disposed or invalid
	
	auto& impl = GetImpl(offscreenGWorld);
	
	// If this GWorld is the current port, reset to screen port to avoid dangling pointer
	// This prevents crashes when subsequent code calls GetGWorld/SetGWorld
	if (curPort == &impl)
	{
		if (screenPort)
		{
			curPort = screenPort.get();
		}
		else
		{
			curPort = nullptr;
		}
	}
	
	offscreenGWorld->_impl = nullptr;  // Mark as disposed before deletion
	delete &impl;
}

void GetGWorld(CGrafPtr *port, GDHandle *gdh)
{
	*port = &curPort->port;
	*gdh = nil;
}

void SetGWorld(CGrafPtr port, GDHandle gdh)
{
	(void)gdh;
	SetPort(port);
}

PixMapHandle GetGWorldPixMap(GWorldPtr offscreenGWorld)
{
	return &GetImpl(offscreenGWorld).macpmPtr;
}

Ptr GetPixBaseAddr(PixMapHandle pm)
{
	return (Ptr)GetImpl(*pm).data.data();
}

// ---------------------------------------------------------------------------- -
// Port

void SetPort(GrafPtr port)
{
	curPort = &GetImpl(port);
}

void GetPort(GrafPtr *outPort)
{
	*outPort = &curPort->port;
}

Boolean IsPortDamaged(void)
{
	return curPort->dirty;
}

void GetPortDamageRegion(Rect *r)
{
	*r = curPort->dirtyRect;
}

void ClearPortDamage(void)
{
	curPort->dirty = false;
}

void DamagePortRegion(const Rect *r)
{
	curPort->DamageRegion(*r);
}

CGrafPtr GetWindowPort(WindowPtr window)
{
	return window;
}

PixMap *GetPortBitMapForCopyBits(CGrafPtr window)
{
	return GetImpl(window).macpmPtr;
}

Rect *GetPortBounds(CGrafPtr port, Rect *rect)
{
	*rect = port->portRect;
	return rect;
}

void DumpPortTGA(const char *outPath)
{
	curPort->pixels.WriteTGA(outPath);
}

// ---------------------------------------------------------------------------- -
// Pen state manipulation

void MoveTo(short h, short v)
{
	curPort->penX = h;
	curPort->penY = v;
}

void GetPenPosition(Point *pt)
{
	if (pt)
	{
		pt->h = curPort->penX;
		pt->v = curPort->penY;
	}
}

// Mac Classic text state access functions (per-graphics-port)
void SetPortTextFont(short fontID)
{
	if (curPort)
		curPort->txFont = fontID;
}

void SetPortTextSize(short size)
{
	if (curPort)
		curPort->txSize = size;
}

void SetPortTextFace(short face)
{
	if (curPort)
		curPort->txFace = face;
}

void SetPortTextMode(short mode)
{
	if (curPort)
		curPort->txMode = mode;
}

short GetPortTextFont(void)
{
	return curPort ? curPort->txFont : 0;
}

short GetPortTextSize(void)
{
	return curPort ? curPort->txSize : 12;
}

short GetPortTextFace(void)
{
	return curPort ? curPort->txFace : 0;
}

short GetPortTextMode(void)
{
	return curPort ? curPort->txMode : 0;
}

void GetCurrentForegroundColor(RGBColor *color)
{
	if (color && curPort)
	{
		// Convert POMME's internal penFG (UInt32 ARGB) to Mac Classic RGBColor (16-bit components)
		color->red = (UInt16)((curPort->penFG >> 16) & 0xFF) * 257;	// Scale 8-bit to 16-bit
		color->green = (UInt16)((curPort->penFG >> 8) & 0xFF) * 257; // Scale 8-bit to 16-bit
		color->blue = (UInt16)(curPort->penFG & 0xFF) * 257;			// Scale 8-bit to 16-bit
	}
}

void *GetCurrentPortPixelBuffer(int *width, int *height, int *rowBytes)
{
	if (!curPort)
		return NULL;

	if (width)
		*width = curPort->pixels.width;
	if (height)
		*height = curPort->pixels.height;
	if (rowBytes)
		*rowBytes = curPort->pixels.width * 4; // 4 bytes per pixel

	return curPort->pixels.data.data();
}

void SetPixelsFromSurface(void *surfaceData, int surfaceWidth, int surfaceHeight, int destX, int destY)
{
	if (!curPort || !surfaceData)
		return;

	UInt32 *srcPixels = (UInt32 *)surfaceData;

	// Calculate destination rectangle and clip to port bounds
	Rect dstRect;
	dstRect.top = (SInt16)destY;
	dstRect.left = (SInt16)destX;
	dstRect.bottom = (SInt16)(destY + surfaceHeight);
	dstRect.right = (SInt16)(destX + surfaceWidth);
	Rect clippedRect = dstRect;
	Rect clipRect = GetEffectiveClipRect(curPort);

	if (!IntersectRects(&clipRect, &clippedRect))
	{
		return; // Completely outside bounds
	}

	// Mark damaged region for automatic SDL updates
	curPort->DamageRegion(clippedRect);

	// Copy surface pixels to POMME pixel buffer
	for (int y = clippedRect.top; y < clippedRect.bottom; y++)
	{
		for (int x = clippedRect.left; x < clippedRect.right; x++)
		{
			int srcX = x - destX;
			int srcY = y - destY;

			if (srcX >= 0 && srcX < surfaceWidth && srcY >= 0 && srcY < surfaceHeight)
			{
				UInt32 srcPixel = srcPixels[srcY * surfaceWidth + srcX];
				UInt32 *dstPixel = curPort->pixels.GetPtr(x, y);
				if (dstPixel)
				{
					// Extract alpha channel from source pixel (ARGB format)
					UInt32 srcAlpha = (srcPixel >> 24) & 0xFF;
					
					if (srcAlpha == 0)
					{
						// Fully transparent - skip this pixel (preserve background)
						continue;
					}
					else if (srcAlpha == 255)
					{
						// Fully opaque - direct copy
						*dstPixel = srcPixel;
					}
					else
					{
						// Semi-transparent - alpha blend with existing background
						UInt32 dstPixel_val = *dstPixel;
						UInt32 invAlpha = 255 - srcAlpha;
						
						// Extract RGB components from source and destination
						UInt32 srcR = (srcPixel >> 16) & 0xFF;
						UInt32 srcG = (srcPixel >> 8) & 0xFF;
						UInt32 srcB = srcPixel & 0xFF;
						
						UInt32 dstR = (dstPixel_val >> 16) & 0xFF;
						UInt32 dstG = (dstPixel_val >> 8) & 0xFF;
						UInt32 dstB = dstPixel_val & 0xFF;
						
						// Alpha blend: result = (src * alpha + dst * (255 - alpha)) / 255
						UInt32 blendR = (srcR * srcAlpha + dstR * invAlpha) / 255;
						UInt32 blendG = (srcG * srcAlpha + dstG * invAlpha) / 255;
						UInt32 blendB = (srcB * srcAlpha + dstB * invAlpha) / 255;
						
						// Compose final pixel (preserve destination alpha)
						UInt32 dstAlpha = (dstPixel_val >> 24) & 0xFF;
						*dstPixel = (dstAlpha << 24) | (blendR << 16) | (blendG << 8) | blendB;
					}
				}
			}
		}
	}
}

void ForeColor(long color)
{
	curPort->penFG = GetEightColorPaletteValue(color);
}

void BackColor(long color)
{
	curPort->penBG = GetEightColorPaletteValue(color);
}

void GetForeColor(RGBColor *rgb)
{
	rgb->red = (curPort->penFG >> 16 & 0xFF) << 8;
	rgb->green = (curPort->penFG >> 8 & 0xFF) << 8;
	rgb->blue = (curPort->penFG & 0xFF) << 8;
}

void RGBBackColor(const RGBColor *color)
{
	curPort->penBG = 0xFF'00'00'00 | ((color->red >> 8) << 16) | ((color->green >> 8) << 8) | (color->blue >> 8);
}

void RGBForeColor(const RGBColor *color)
{
	curPort->penFG = 0xFF'00'00'00 | ((color->red >> 8) << 16) | ((color->green >> 8) << 8) | (color->blue >> 8);
}

void RGBBackColor2(const UInt32 color)
{
	curPort->penBG = 0xFF000000 | (color & 0x00FFFFFF);
}

void RGBForeColor2(const UInt32 color)
{
	curPort->penFG = 0xFF000000 | (color & 0x00FFFFFF);
}

void PenNormal(void)
{
	// Preserve currently-supported QuickDraw semantics: reset pen geometry.
	// (Pattern/mode are not modeled in this implementation.)
	curPort->penWidth = 1;
	curPort->penHeight = 1;
}

void PenSize(short width, short height)
{
	// QuickDraw pen size is per-port state and must not collapse to 1px globally.
	curPort->penWidth = std::max<short>(1, width);
	curPort->penHeight = std::max<short>(1, height);
}

// ---------------------------------------------------------------------------- -
// Paint

static void _FillRect(const int left, const int top, const int right, const int bottom, UInt32 fillColor)
{
	if (!curPort)
	{
		throw std::runtime_error("_FillRect: no port set");
	}

	Rect dstRect;
	dstRect.left = left;
	dstRect.top = top;
	dstRect.right = right;
	dstRect.bottom = bottom;
	Rect clippedDstRect = dstRect;
	Rect clipRect = GetEffectiveClipRect(curPort);
	if (!IntersectRects(&clipRect, &clippedDstRect))
	{
		return;
	}
	curPort->DamageRegion(clippedDstRect);

	// fillColor is already in correct ARGB format - don't swap bytes
	// ARGBPixmap handles endianness internally

	UInt32 *dst = curPort->pixels.GetPtr(clippedDstRect.left, clippedDstRect.top);

	for (int y = clippedDstRect.top; y < clippedDstRect.bottom; y++)
	{
		for (int x = 0; x < clippedDstRect.right - clippedDstRect.left; x++)
		{
			dst[x] = fillColor;
		}
		dst += curPort->pixels.width;
	}
}

void PaintRect(const struct Rect *r)
{
	_FillRect(r->left, r->top, r->right, r->bottom, curPort->penFG);
}

void EraseRect(const struct Rect *r)
{
	_FillRect(r->left, r->top, r->right, r->bottom, curPort->penBG);
}

void LineTo(short x1, short y1)
{
	UInt32 color = curPort->penFG;
	Rect clipRect = GetEffectiveClipRect(curPort);
	const bool hasClip = clipRect.left < clipRect.right && clipRect.top < clipRect.bottom;

	auto offx = curPort->port.portRect.left;
	auto offy = curPort->port.portRect.top;
	const int penWidth = std::max<int>(1, curPort->penWidth);
	const int penHeight = std::max<int>(1, curPort->penHeight);
	const int penHalfWidth = penWidth / 2;
	const int penHalfHeight = penHeight / 2;

	int x0 = curPort->penX;
	int y0 = curPort->penY;
	const int endX = static_cast<int>(x1);
	const int endY = static_cast<int>(y1);
	const int startX = x0;
	const int startY = y0;
	int dx = std::abs(endX - x0);
	int sx = x0 < endX ? 1 : -1;
	int dy = -std::abs(endY - y0);
	int sy = y0 < endY ? 1 : -1;
	int err = dx + dy;

	auto stampPen = [&](int cx, int cy)
	{
		const int left = cx - penHalfWidth;
		const int top = cy - penHalfHeight;
		const int right = left + penWidth;
		const int bottom = top + penHeight;

		for (int py = top; py < bottom; ++py)
		{
			for (int px = left; px < right; ++px)
			{
				if (hasClip && PointInRect(clipRect, px, py))
				{
					curPort->pixels.Plot(px - offx, py - offy, color);
				}
			}
		}
	};

	const int minX = std::min(startX, endX) - penHalfWidth;
	const int maxX = std::max(startX, endX) + (penWidth - penHalfWidth);
	const int minY = std::min(startY, endY) - penHalfHeight;
	const int maxY = std::max(startY, endY) + (penHeight - penHalfHeight);
	Rect damageRect{
		static_cast<short>(minY),
		static_cast<short>(minX),
		static_cast<short>(maxY),
		static_cast<short>(maxX),
	};
	if (hasClip && IntersectRects(&clipRect, &damageRect))
	{
		curPort->DamageRegion(damageRect);
	}

	while (1)
	{
		stampPen(x0, y0);
		if (x0 == endX && y0 == endY)
			break;
		int e2 = 2 * err;
		if (e2 >= dy)
		{
			err += dy;
			x0 += sx;
		}
		if (e2 <= dx)
		{
			err += dx;
			y0 += sy;
		}
	}
	curPort->penX = x0;
	curPort->penY = y0;
}

void FrameRect(const Rect *r)
{
	UInt32 color = curPort->penFG;
	Rect clipRect = GetEffectiveClipRect(curPort);
	if (clipRect.left >= clipRect.right || clipRect.top >= clipRect.bottom)
	{
		return;
	}

	auto &pm = curPort->pixels;
	auto offx = curPort->port.portRect.left;
	auto offy = curPort->port.portRect.top;

	for (int x = r->left; x < r->right; x++)
		if (PointInRect(clipRect, x, r->top))
			pm.Plot(x - offx, r->top - offy, color);
	for (int x = r->left; x < r->right; x++)
		if (PointInRect(clipRect, x, r->bottom - 1))
			pm.Plot(x - offx, r->bottom - 1 - offy, color);
	for (int y = r->top; y < r->bottom; y++)
		if (PointInRect(clipRect, r->left, y))
			pm.Plot(r->left - offx, y - offy, color);
	for (int y = r->top; y < r->bottom; y++)
		if (PointInRect(clipRect, r->right - 1, y))
			pm.Plot(r->right - 1 - offx, y - offy, color);

	Rect clippedRect = *r;
	if (IntersectRects(&clipRect, &clippedRect))
	{
		curPort->DamageRegion(clippedRect);
	}
}

void FrameArc(const Rect *r, short startAngle, short arcAngle)
{
	(void)r;
	(void)startAngle;
	(void)arcAngle;

	TODOMINOR();
}

void Pomme::Graphics::DrawARGBPixmap(int left, int top, ARGBPixmap &pixmap)
{
	if (!curPort)
	{
		throw std::runtime_error("DrawARGBPixmap: no port set");
	}

	Rect dstRect;
	dstRect.left = left;
	dstRect.top = top;
	dstRect.right = left + pixmap.width;
	dstRect.bottom = top + pixmap.height;
	Rect clippedDstRect = dstRect;
	Rect clipRect = GetEffectiveClipRect(curPort);
	if (!IntersectRects(&clipRect, &clippedDstRect))
	{
		return; // wholly outside bounds
	}
	curPort->DamageRegion(clippedDstRect);

	UInt32 *src = pixmap.GetPtr(clippedDstRect.left - dstRect.left, clippedDstRect.top - dstRect.top);
	UInt32 *dst = curPort->pixels.GetPtr(clippedDstRect.left, clippedDstRect.top);

	for (int y = clippedDstRect.top; y < clippedDstRect.bottom; y++)
	{
		memcpy(dst, src, Width(clippedDstRect) * sizeof(UInt32));
		dst += curPort->pixels.width;
		src += pixmap.width;
	}
}

void DrawPicture(PicHandle myPicture, const Rect *dstRect)
{
	auto &pic = **myPicture;

	UInt32 *srcPixels = (UInt32 *)pic.__pomme_pixelsARGB32;

	int dstWidth = Width(*dstRect);
	int dstHeight = Height(*dstRect);
	int srcWidth = Width(pic.picFrame);
	int srcHeight = Height(pic.picFrame);

	if (srcWidth != dstWidth || srcHeight != dstHeight)
		TODOFATAL2("we only support dstRect with the same width/height as the source picture");

	Rect clippedDstRect = *dstRect;
	Rect clipRect = GetEffectiveClipRect(curPort);
	if (!IntersectRects(&clipRect, &clippedDstRect))
	{
		return;
	}

	int srcStartX = clippedDstRect.left - dstRect->left;
	int srcStartY = clippedDstRect.top - dstRect->top;
	int copyWidth = Width(clippedDstRect);

	for (int y = 0; y < Height(clippedDstRect); y++)
	{
		memcpy(
			curPort->pixels.GetPtr(clippedDstRect.left, clippedDstRect.top + y),
			srcPixels + (srcStartY + y) * srcWidth + srcStartX,
			4 * copyWidth);
	}

	curPort->DamageRegion(clippedDstRect);
}

void CopyBits(
	const PixMap *srcBits,
	PixMap *dstBits,
	const Rect *srcRect,
	const Rect *dstRect,
	short mode,
	void *maskRgn)
{
	(void)maskRgn;

	auto &srcPM = GetImpl((PixMapPtr)srcBits);
	auto &dstPM = GetImpl(dstBits);

	const auto &srcBounds = srcBits->bounds;
	const auto &dstBounds = dstBits->bounds;

	int srcRectWidth = Width(*srcRect);
	int srcRectHeight = Height(*srcRect);
	int dstRectWidth = Width(*dstRect);
	int dstRectHeight = Height(*dstRect);

	bool needsScaling = (srcRectWidth != dstRectWidth || srcRectHeight != dstRectHeight);

	switch (mode)
	{
	case srcCopy:
		if (!needsScaling)
		{
			// Fast path: no scaling, use memcpy per row
			for (int y = 0; y < srcRectHeight; y++)
			{
				memcpy(
					dstPM.GetPtr(dstRect->left - dstBounds.left, dstRect->top - dstBounds.top + y),
					srcPM.GetPtr(srcRect->left - srcBounds.left, srcRect->top - srcBounds.top + y),
					4 * srcRectWidth);
			}
		}
		else
		{
			// Scaling path: nearest-neighbor sampling
			for (int dstY = 0; dstY < dstRectHeight; dstY++)
			{
				int srcY = (dstY * srcRectHeight) / dstRectHeight;
				UInt32 *dstPix = dstPM.GetPtr(dstRect->left - dstBounds.left, dstRect->top - dstBounds.top + dstY);
				UInt32 *srcRow = srcPM.GetPtr(srcRect->left - srcBounds.left, srcRect->top - srcBounds.top + srcY);

				for (int dstX = 0; dstX < dstRectWidth; dstX++)
				{
					int srcX = (dstX * srcRectWidth) / dstRectWidth;
					*dstPix++ = srcRow[srcX];
				}
			}
		}
		break;

	case srcCopy | transparent:
	{
		// Replaces the destination pixel with the source pixel
		// if the source pixel is not equal to the background color.
		UInt32 transparentColor = curPort->penBG;

		if (!needsScaling)
		{
			// Fast path: no scaling
			for (int y = 0; y < srcRectHeight; y++)
			{
				UInt32 *dstPix = dstPM.GetPtr(dstRect->left - dstBounds.left, dstRect->top - dstBounds.top + y);
				UInt32 *srcPix = srcPM.GetPtr(srcRect->left - srcBounds.left, srcRect->top - srcBounds.top + y);
				for (int x = 0; x < srcRectWidth; x++)
				{
					if (*srcPix != transparentColor)
					{
						*dstPix = *srcPix;
					}
					dstPix++;
					srcPix++;
				}
			}
		}
		else
		{
			// Scaling path: nearest-neighbor sampling with transparency
			for (int dstY = 0; dstY < dstRectHeight; dstY++)
			{
				int srcY = (dstY * srcRectHeight) / dstRectHeight;
				UInt32 *dstPix = dstPM.GetPtr(dstRect->left - dstBounds.left, dstRect->top - dstBounds.top + dstY);
				UInt32 *srcRow = srcPM.GetPtr(srcRect->left - srcBounds.left, srcRect->top - srcBounds.top + srcY);

				for (int dstX = 0; dstX < dstRectWidth; dstX++)
				{
					int srcX = (dstX * srcRectWidth) / dstRectWidth;
					UInt32 srcPixel = srcRow[srcX];
					if (srcPixel != transparentColor)
					{
						*dstPix = srcPixel;
					}
					dstPix++;
				}
			}
		}
		break;
	}

	default:
		TODOFATAL2("unsupported CopyBits mode " << mode);
		break;
	}

	curPort->DamageRegion(*dstRect);
}

// attempt to implement copymask as described in documentation
// https://developer.apple.com/library/archive/documentation/mac/pdf/Imaging_With_QuickDraw/QuickDraw_Drawing.pdf
void CopyMask(
	const PixMap* srcBits,
	const PixMap* maskBits,
	PixMap* dstBits,
	const Rect* srcRect,
	const Rect* maskRect,
	const Rect* dstRect)
{
	auto& srcPM = GetImpl((PixMapPtr)srcBits);
	auto& maskPM = GetImpl((PixMapPtr)maskBits);
	auto& dstPM = GetImpl(dstBits);

	const auto& srcBounds = srcBits->bounds;
	const auto& maskBounds = maskBits->bounds;
	const auto& dstBounds = dstBits->bounds;
	
	// Clip destination rect to actual destination bounds (handles non-zero origins)
	Rect clippedDstRect = *dstRect;
	if (!IntersectRects(&dstBounds, &clippedDstRect))
	{
		return; // Destination completely outside pixmap bounds
	}

	int srcRectWidth = Width(*srcRect);
	int srcRectHeight = Height(*srcRect);
	int dstRectWidth = Width(*dstRect);
	int dstRectHeight = Height(*dstRect);
	int maskRectWidth = Width(*maskRect);
	int maskRectHeight = Height(*maskRect);

	// Check that source and mask rectangles are the same size (as per Apple documentation)
	if (srcRectWidth != maskRectWidth || srcRectHeight != maskRectHeight)
		TODOFATAL2("CopyMask: source rect and mask rect must be the same size");

	bool needsScaling = (srcRectWidth != dstRectWidth || srcRectHeight != dstRectHeight);

	if (!needsScaling)
	{
		// Fast path: no scaling, 1:1 copy with mask
		int clipHeight = Height(clippedDstRect);
		int clipWidth = Width(clippedDstRect);
		const int srcStartX = clippedDstRect.left - dstRect->left;
		const int srcStartY = clippedDstRect.top - dstRect->top;
		const int absDstBaseX = clippedDstRect.left - dstBounds.left;
		const int absDstBaseY = clippedDstRect.top - dstBounds.top;
		const int absSrcBaseX = srcRect->left - srcBounds.left + srcStartX;
		const int absSrcBaseY = srcRect->top - srcBounds.top + srcStartY;
		const int absMaskBaseX = maskRect->left - maskBounds.left + srcStartX;
		const int absMaskBaseY = maskRect->top - maskBounds.top + srcStartY;
		const bool hasContiguousInBoundsRows =
			srcStartX >= 0 &&
			srcStartY >= 0 &&
			srcStartX + clipWidth <= srcRectWidth &&
			srcStartY + clipHeight <= srcRectHeight &&
			absDstBaseX >= 0 &&
			absDstBaseY >= 0 &&
			absSrcBaseX >= 0 &&
			absSrcBaseY >= 0 &&
			absMaskBaseX >= 0 &&
			absMaskBaseY >= 0 &&
			absDstBaseX + clipWidth <= dstPM.width &&
			absDstBaseY + clipHeight <= dstPM.height &&
			absSrcBaseX + clipWidth <= srcPM.width &&
			absSrcBaseY + clipHeight <= srcPM.height &&
			absMaskBaseX + clipWidth <= maskPM.width &&
			absMaskBaseY + clipHeight <= maskPM.height;

		if (hasContiguousInBoundsRows)
		{
			for (int y = 0; y < clipHeight; y++)
			{
				UInt32* dstPix = dstPM.GetPtr(absDstBaseX, absDstBaseY + y);
				UInt32* srcPix = srcPM.GetPtr(absSrcBaseX, absSrcBaseY + y);
				UInt32* maskPix = maskPM.GetPtr(absMaskBaseX, absMaskBaseY + y);

				for (int x = 0; x < clipWidth; x++)
				{
					if (MaskIsBlack(maskPix[x]))
					{
						dstPix[x] = srcPix[x];
					}
				}
			}

			curPort->DamageRegion(clippedDstRect);
			return;
		}
		
		for (int y = 0; y < clipHeight; y++)
		{
			int srcY = y + srcStartY;
			int dstY = clippedDstRect.top - dstBounds.top + y;
			
			if (srcY < 0 || srcY >= srcRectHeight) continue;
			
			// Calculate absolute row indices in pixmap bounds (prevent negative GetPtr coordinates)
			int absSrcRow = srcRect->top - srcBounds.top + srcY;
			int absMaskRow = maskRect->top - maskBounds.top + srcY;
			
			// Validate row indices are within pixmap bounds
			if (absSrcRow < 0 || absSrcRow >= srcPM.height) continue;
			if (absMaskRow < 0 || absMaskRow >= maskPM.height) continue;
			
			// Get row pointers at column 0 (always safe)
			UInt32* dstPix = dstPM.GetPtr(clippedDstRect.left - dstBounds.left, dstY);
			UInt32* srcRow0 = srcPM.GetPtr(0, absSrcRow);
			UInt32* maskRow0 = maskPM.GetPtr(0, absMaskRow);

			for (int x = 0; x < clipWidth; x++)
			{
				int srcX = x + (clippedDstRect.left - dstRect->left);
				if (srcX < 0 || srcX >= srcRectWidth) continue;
				
				// Calculate absolute column index
				int absSrcCol = srcRect->left - srcBounds.left + srcX;
				int absMaskCol = maskRect->left - maskBounds.left + srcX;
				
				// Validate column indices
				if (absSrcCol < 0 || absSrcCol >= srcPM.width) continue;
				if (absMaskCol < 0 || absMaskCol >= maskPM.width) continue;
				
				if (MaskIsBlack(maskRow0[absMaskCol]))
				{
					dstPix[x] = srcRow0[absSrcCol];
				}
			}
		}
	}
	else
	{
		// Scaling path: nearest-neighbor sampling with mask
		int clipHeight = Height(clippedDstRect);
		int clipWidth = Width(clippedDstRect);
		
		// Guard against division by zero
		if (dstRectHeight == 0 || dstRectWidth == 0) return;
		
		for (int y = 0; y < clipHeight; y++)
		{
			int dstY = y;
			int srcY = ((clippedDstRect.top - dstRect->top + dstY) * srcRectHeight) / dstRectHeight;
			if (srcY < 0 || srcY >= srcRectHeight) continue;
			
			// Calculate absolute row indices (prevent negative GetPtr coordinates)
			int absSrcRow = srcRect->top - srcBounds.top + srcY;
			int absMaskRow = maskRect->top - maskBounds.top + srcY;
			
			// Validate row indices are within pixmap bounds
			if (absSrcRow < 0 || absSrcRow >= srcPM.height) continue;
			if (absMaskRow < 0 || absMaskRow >= maskPM.height) continue;
			
			// Get row pointers at column 0 (always safe)
			UInt32* dstRow = dstPM.GetPtr(clippedDstRect.left - dstBounds.left, clippedDstRect.top - dstBounds.top + dstY);
			UInt32* srcRow0 = srcPM.GetPtr(0, absSrcRow);
			UInt32* maskRow0 = maskPM.GetPtr(0, absMaskRow);

			for (int x = 0; x < clipWidth; x++)
			{
				int dstX = x;
				int srcX = ((clippedDstRect.left - dstRect->left + dstX) * srcRectWidth) / dstRectWidth;
				if (srcX < 0 || srcX >= srcRectWidth) continue;
				
				// Calculate absolute column indices
				int absSrcCol = srcRect->left - srcBounds.left + srcX;
				int absMaskCol = maskRect->left - maskBounds.left + srcX;
				
				// Validate column indices
				if (absSrcCol < 0 || absSrcCol >= srcPM.width) continue;
				if (absMaskCol < 0 || absMaskCol >= maskPM.width) continue;
				
				if (MaskIsBlack(maskRow0[absMaskCol]))
				{
					dstRow[x] = srcRow0[absSrcCol];
				}
			}
		}
	}

	curPort->DamageRegion(clippedDstRect);
}

// ---------------------------------------------------------------------------- -
// Text rendering

short TextWidthC(const char *cstr)
{
	if (!cstr)
		return 0;

	int totalWidth = -SysFont::charSpacing;
	for (; *cstr; cstr++)
	{
		totalWidth += SysFont::charSpacing;
		totalWidth += SysFont::GetGlyph(*cstr).width;
	}
	return totalWidth;
}

void DrawStringC(const char *cstr)
{
	if (!cstr)
		return;

	_FillRect(
		curPort->penX,
		curPort->penY - SysFont::ascend,
		curPort->penX + TextWidthC(cstr),
		curPort->penY + SysFont::descend,
		curPort->penBG);

	curPort->penX -= SysFont::charSpacing;
	for (; *cstr; cstr++)
	{
		curPort->penX += SysFont::charSpacing;
		DrawChar(*cstr);
	}
}

void DrawChar(char c)
{
	UInt32 fg = curPort->penFG;

	auto &glyph = SysFont::GetGlyph(c);

	// Theoretical coordinates of top-left corner of glyph (may be outside port bounds!)
	Rect dstRect;
	dstRect.left = curPort->penX - SysFont::leftMargin;
	dstRect.top = curPort->penY - SysFont::ascend;
	dstRect.right = dstRect.left + SysFont::widthBits;
	dstRect.bottom = dstRect.top + SysFont::rows;

	// Advance pen position
	curPort->penX += glyph.width;

	Rect clippedDstRect = dstRect;
	Rect clipRect = GetEffectiveClipRect(curPort);
	if (!IntersectRects(&clipRect, &clippedDstRect))
	{
		return; // wholly outside bounds
	}
	curPort->DamageRegion(clippedDstRect);

	// Glyph boundaries
	int minCol = clippedDstRect.left - dstRect.left;
	int minRow = clippedDstRect.top - dstRect.top;

	auto *dst2 = curPort->pixels.GetPtr(clippedDstRect.left, clippedDstRect.top);

	for (int glyphY = minRow; glyphY < minRow + Height(clippedDstRect); glyphY++)
	{
		auto rowBits = glyph.bits[glyphY];

		rowBits >>= minCol;

		auto *dstRow = dst2;

		for (int glyphX = minCol; glyphX < minCol + Width(clippedDstRect); glyphX++)
		{
			if (rowBits & 1)
			{
				*dstRow = fg;
			}
			rowBits >>= 1;
			dstRow++;
		}

		dst2 += curPort->pixels.width;
	}
}
