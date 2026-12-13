#include "Pomme.h"
#include "PommeGraphics.h"
#include "Utilities/bigendianstreams.h"

// stb_image for JPEG/BMP QuickTime container support
#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_STDIO
#include "../../../stb_image.h"

#include <list>
#include <fstream>
#include <iostream>
#include <vector>
#include <iomanip>
#include <array>
#include <cstring>

using namespace Pomme;
using namespace Pomme::Graphics;

//-----------------------------------------------------------------------------
// Performance optimization: Lookup tables for bit scaling

// 5-bit to 8-bit scaling (for 16-bit RGB555 format in Unpack3)
// Uses bit replication: v8 = (v5 << 3) | (v5 >> 2)
// This matches NetPBM reference implementation
constexpr std::array<uint8_t, 32> scale5to8 = []{
	std::array<uint8_t, 32> table{};
	for (std::size_t i = 0; i < 32; ++i)
		table[i] = static_cast<uint8_t>((i << 3) | (i >> 2));
	return table;
}();

//-----------------------------------------------------------------------------
// Pixel write helper for consistent endianness handling

// ARGBPixmap storage invariant: A 32-bit pixel load via GetPtr() yields 0xAARRGGBB
// on all platforms. Per-byte writes must branch on endianness to maintain this invariant.
// Big-endian: bytes [A,R,G,B], Little-endian: bytes [B,G,R,A]
inline void writeARGB(uint8_t*& out, uint8_t a, uint8_t r, uint8_t g, uint8_t b)
{
#if __BIG_ENDIAN__
	*out++ = a;
	*out++ = r;
	*out++ = g;
	*out++ = b;
#else
	*out++ = b;
	*out++ = g;
	*out++ = r;
	*out++ = a;
#endif
}

#define LOG POMME_GENLOG(POMME_DEBUG_PICT, "PICT")
#define LOG_NOPREFIX POMME_GENLOG_NOPREFIX(POMME_DEBUG_PICT)

class PICTException : public std::runtime_error
{
public:
	PICTException(const char* m) : std::runtime_error(m)
	{}
};

//-----------------------------------------------------------------------------
// Rect helpers

Rect ReadRect(BigEndianIStream& f)
{
	Rect r;
	r.top    = f.Read<SInt16>();
	r.left   = f.Read<SInt16>();
	r.bottom = f.Read<SInt16>();
	r.right  = f.Read<SInt16>();
	return r;
}

bool operator==(const Rect& r1, const Rect& r2)
{
	return
		r1.top == r2.top &&
		r1.left == r2.left &&
		r1.bottom == r2.bottom &&
		r1.right == r2.right;
}

bool operator!=(const Rect& r1, const Rect& r2)
{
	return
		r1.top != r2.top ||
		r1.left != r2.left ||
		r1.bottom != r2.bottom ||
		r1.right != r2.right;
}

std::ostream& operator<<(std::ostream& s, const Rect& r)
{
	return s << "T" << r.top << "L" << r.left << "B" << r.bottom << "R" << r.right;
}

//-----------------------------------------------------------------------------
// Dump Targa

void Pomme::Graphics::DumpTGA(const char* path, short width, short height, const char* argbData)
{
	std::ofstream tga(path, std::ios::binary);
	uint16_t tgaHdr[] = {0, 2, 0, 0, 0, 0, (uint16_t) width, (uint16_t) height, 0x2820};
	tga.write((const char*) tgaHdr, sizeof(tgaHdr));

	// argbData is backed by ARGBPixmap pixels honoring the invariant that
	// dereferencing as a 32-bit value yields 0xAARRGGBB regardless of host endianness.
	// Use 32-bit loads and bit shifts to extract channels portably.
	for (int i = 0; i < 4 * width * height; i += 4)
	{
		UInt32 px;
		std::memcpy(&px, argbData + i, sizeof(px));
		UInt8 a = (UInt8)((px >> 24) & 0xFF);
		UInt8 r = (UInt8)((px >> 16) & 0xFF);
		UInt8 g = (UInt8)((px >> 8) & 0xFF);
		UInt8 b = (UInt8)(px & 0xFF);
		// TGA expects BGRA byte order
		tga.put(b);
		tga.put(g);
		tga.put(r);
		tga.put(a);
	}
	tga.close();
}

//-----------------------------------------------------------------------------
// PackBits

// UnpackBits that writes into an existing vector (buffer reuse optimization)
template<typename T>
static void UnpackBitsIntoVector(BigEndianIStream& f, std::vector<T>& unpacked, UInt16 rowbytes, int packedLength)
{
	unpacked.clear();  // Clear but keep capacity

	if (rowbytes < 8)
	{
		// Bits aren't compressed (rowbytes < 8 threshold per PICT spec)
		for (int j = 0; j < packedLength; j += sizeof(T))
		{
			unpacked.push_back(f.Read<T>());
		}
		return;
	}

	for (int j = 0; j < packedLength;)
	{
		Byte FlagCounter = f.Read<Byte>();

		if (FlagCounter == 0x80)
		{
			// special case: repeat value of 0. Apple says ignore.
			j++;
		}
		else if (FlagCounter & 0x80)
		{
			// Packed data (RLE)
			int len = ((FlagCounter ^ 0xFF) & 0xFF) + 2;
			auto item = f.Read<T>();
			for (int k = 0; k < len; k++)
			{
				unpacked.push_back(item);
			}
			j += 1 + sizeof(T);
		}
		else
		{
			// Unpacked data (literal run)
			int len = (FlagCounter & 0xFF) + 1;
			for (int k = 0; k < len; k++)
			{
				unpacked.push_back(f.Read<T>());
			}
			j += 1 + len * sizeof(T);
		}
	}
}

// Legacy UnpackBits that returns a vector (for compatibility)
template<typename T>
static std::vector<T> UnpackBits(BigEndianIStream& f, UInt16 rowbytes, int packedLength)
{
	std::vector<T> unpacked;
	UnpackBitsIntoVector(f, unpacked, rowbytes, packedLength);
	return unpacked;
}

//-----------------------------------------------------------------------------
// Unpack PICT pixmap formats

template<typename T>
#ifdef POMME_ENABLE_TESTING
std::vector<T> UnpackAllRows(BigEndianIStream& f, int w, int h, UInt16 rowbytes, std::size_t expectedItemCount)
#else
static std::vector<T> UnpackAllRows(BigEndianIStream& f, int w, int h, UInt16 rowbytes, std::size_t expectedItemCount)
#endif
{
	(void) w;

	LOG << "UnpackAllRows<" << typeid(T).name() << "> w=" << w << " h=" << h << " rowbytes=" << rowbytes << " expected=" << expectedItemCount;

	std::vector<T> data;
	data.reserve(expectedItemCount);
	
	// Reusable row buffer (eliminates per-row allocations)
	std::vector<T> rowBuffer;
	rowBuffer.reserve(rowbytes * 2 / sizeof(T));  // Worst-case decompression ratio
	
	for (int y = 0; y < h; y++)
	{
		// Always read row length field (even for rowbytes < 8)
		// rowbytes < 8 means NO compression, but length field is still present
		int packedRowBytes = rowbytes > 250 ? f.Read<UInt16>() : f.Read<UInt8>();
		
		// Decompress into reused buffer (no allocation, just clear)
		UnpackBitsIntoVector<T>(f, rowBuffer, rowbytes, packedRowBytes);
		
		// Append row data (insert is optimized by compiler with reserved capacity)
		data.insert(data.end(), rowBuffer.begin(), rowBuffer.end());
		
		if (y < 3) {
			LOG << " row" << y << ": packedRowBytes=" << packedRowBytes << " unpacked=" << rowBuffer.size();
		}
	}

	LOG << " → actual=" << data.size();
	if (expectedItemCount != data.size())
	{
		// Handle minor compression discrepancies gracefully like pict.py
		LOG << "UnpackAllRows expected " << expectedItemCount 
		    << " but got " << data.size() << " (ratio=" << (double)data.size()/expectedItemCount 
		    << "), continuing with available data\n";
	}

	LOG_NOPREFIX << "\n";
	return data;
}

//-----------------------------------------------------------------------------
// Unpack bitmap (1-bit black & white) format

static ARGBPixmap UnpackBW(BigEndianIStream& f, int w, int h, UInt16 rowbytes)
{
	LOG << "UnpackBW (1-bit bitmap)";
	
	// Validate dimensions and check for overflow
	if (w <= 0 || h <= 0)
		throw PICTException("UnpackBW: invalid dimensions");
	
	size_t totalBytes = static_cast<size_t>(rowbytes) * static_cast<size_t>(h);
	if (totalBytes > (SIZE_MAX / 4))
		throw PICTException("UnpackBW: dimension overflow");
	
	// For bitmaps, data is unpacked if rowbytes < 8, otherwise use PackBits
	std::vector<UInt8> unpacked;
	if (rowbytes < 8) {
		// Data is not compressed - use bulk read
		f.ReadVector(unpacked, totalBytes);
	} else {
		// Use PackBits decompression
		unpacked = UnpackAllRows<UInt8>(f, w, h, rowbytes, totalBytes);
	}
	
	size_t pixels = static_cast<size_t>(w) * static_cast<size_t>(h);
	if (pixels > (SIZE_MAX / 4))
		throw PICTException("UnpackBW: dimension overflow");
	
	ARGBPixmap dst(w, h);
	dst.data.resize(pixels * 4);
	uint8_t* out = dst.data.data();
	
	// Convert 1-bit bitmap to ARGB
	for (int y = 0; y < h; y++) {
		for (int x = 0; x < w; x++) {
			int byteno = y * rowbytes + x / 8;
			int bitno = 7 - (x % 8);
			
			bool black = (byteno < (int)unpacked.size()) ?
				(0 != ((unpacked[byteno] >> bitno) & 1)) : false;
			
			if (black) {
				writeARGB(out, 255, 0, 0, 0);  // Black pixel
			} else {
				writeARGB(out, 255, 255, 255, 255);  // White pixel
			}
		}
	}
	
	LOG_NOPREFIX << "\n";
	return dst;
}


// Expand sub-8-bit pixels to 8-bit indices (matching pict.py's convert_to_8bit)
static std::vector<UInt8> ExpandPixelsTo8Bit(const std::vector<UInt8>& packed, int pixelSize)
{
	if (pixelSize == 8) {
		return packed;  // Already 8-bit
	}
	
	std::vector<UInt8> expanded;
	expanded.reserve(packed.size() * (8 / pixelSize));
	
	for (UInt8 byte : packed) {
		if (pixelSize == 4) {
			// Each byte contains 2 pixels (4 bits each)
			UInt8 high = (byte >> 4) & 0x0F;
			UInt8 low = byte & 0x0F;
			expanded.push_back(high);
			expanded.push_back(low);
		}
		else if (pixelSize == 2) {
			// Each byte contains 4 pixels (2 bits each)
			expanded.push_back((byte >> 6) & 0x03);
			expanded.push_back((byte >> 4) & 0x03);
			expanded.push_back((byte >> 2) & 0x03);
			expanded.push_back(byte & 0x03);
		}
		else if (pixelSize == 1) {
			// Each byte contains 8 pixels (1 bit each)
			for (int bitno = 7; bitno >= 0; bitno--) {
				expanded.push_back(((byte >> bitno) & 1) ? 1 : 0);
			}
		}
	}
	
	return expanded;
}

// Unpack pixel type 0 (indexed color with PackBits compression)
#ifdef POMME_ENABLE_TESTING
ARGBPixmap Unpack0(BigEndianIStream& f, int w, int h, const std::vector<Color>& palette, UInt16 rowbytes, int pixelSize)
#else
static ARGBPixmap Unpack0(BigEndianIStream& f, int w, int h, const std::vector<Color>& palette, UInt16 rowbytes, int pixelSize)
#endif
{
	// Validate dimensions and check for overflow
	if (w <= 0 || h <= 0)
		throw PICTException("Unpack0: invalid dimensions");
	
	size_t pixels = static_cast<size_t>(w) * static_cast<size_t>(h);
	if (pixels > (SIZE_MAX / 4))
		throw PICTException("Unpack0: dimension overflow");
	
	// Use actual rowbytes from pixmap, not width (matching pict.py logic)
	size_t expectedBytes = static_cast<size_t>(rowbytes) * static_cast<size_t>(h);
	auto unpacked = UnpackAllRows<UInt8>(f, w, h, rowbytes, expectedBytes);
	
	// Expand sub-8-bit pixels to 8-bit indices before palette lookup (matching pict.py)
	auto pixels8bit = ExpandPixelsTo8Bit(unpacked, pixelSize);
	
	// After expansion, each row contains (rowbytes * 8 / pixelSize) indices
	// But we only need w indices per row (rowbytes may include padding)
	int pixelsPerRow = (rowbytes * 8) / pixelSize;
	
	ARGBPixmap dst(w, h);
	dst.data.resize(pixels * 4);
	uint8_t* out = dst.data.data();
	LOG << "indexed to RGBA (pixelSize=" << pixelSize << ", pixelsPerRow=" << pixelsPerRow << ")";
	
	// Convert indexed pixels to ARGB, handling rowbytes padding (matching pict.py's trim_excess_columns)
	for (int y = 0; y < h; y++) {
		for (int x = 0; x < w; x++) {
			int pixelIndex = y * pixelsPerRow + x;
			if (pixelIndex < (int)pixels8bit.size()) {
				uint8_t px = pixels8bit[pixelIndex];
				if (px < palette.size()) {
					Color c = palette[px];
					writeARGB(out, c.a, c.r, c.g, c.b);
				} else {
					// Invalid palette index - use magenta as error color
					writeARGB(out, 255, 255, 0, 255);
				}
			}
		}
	}
	LOG_NOPREFIX << "\n";
	return dst;
}

// Unpack pixel type 1 (indexed color, no packing/compression)
static ARGBPixmap Unpack1(BigEndianIStream& f, int w, int h, const std::vector<Color>& palette, UInt16 rowbytes, int pixelSize)
{
	LOG << "Unpack1 (no packing, pixelSize=" << pixelSize << ")";
	
	// Validate dimensions and check for overflow
	if (w <= 0 || h <= 0)
		throw PICTException("Unpack1: invalid dimensions");
	
	size_t pixels = static_cast<size_t>(w) * static_cast<size_t>(h);
	if (pixels > (SIZE_MAX / 4))
		throw PICTException("Unpack1: dimension overflow");
	
	// Read raw uncompressed data
	size_t totalBytes = static_cast<size_t>(rowbytes) * static_cast<size_t>(h);
	std::vector<UInt8> unpacked;
	f.ReadVector(unpacked, totalBytes);
	
	// Expand sub-8-bit pixels to 8-bit indices before palette lookup
	auto pixels8bit = ExpandPixelsTo8Bit(unpacked, pixelSize);
	
	// After expansion, each row contains (rowbytes * 8 / pixelSize) indices
	int pixelsPerRow = (rowbytes * 8) / pixelSize;
	
	ARGBPixmap dst(w, h);
	dst.data.resize(pixels * 4);
	uint8_t* out = dst.data.data();
	
	// Convert indexed pixels to ARGB, handling rowbytes padding
	for (int y = 0; y < h; y++) {
		for (int x = 0; x < w; x++) {
			int pixelIndex = y * pixelsPerRow + x;
			if (pixelIndex < (int)pixels8bit.size()) {
				UInt8 px = pixels8bit[pixelIndex];
				if (px < palette.size()) {
					Color c = palette[px];
					writeARGB(out, c.a, c.r, c.g, c.b);
				} else {
					// Invalid palette index - use magenta as error color
					writeARGB(out, 255, 255, 0, 255);
				}
			}
		}
	}
	
	LOG_NOPREFIX << "\n";
	return dst;
}

// Unpack 16-bit chunky format (RGB with NetPBM bit layout)
#ifdef POMME_ENABLE_TESTING
ARGBPixmap Unpack3(BigEndianIStream& f, int w, int h, UInt16 rowbytes)
#else
static ARGBPixmap Unpack3(BigEndianIStream& f, int w, int h, UInt16 rowbytes)
#endif
{
	// Validate dimensions and check for overflow
	if (w <= 0 || h <= 0)
		throw PICTException("Unpack3: invalid dimensions");
	
	size_t pixels = static_cast<size_t>(w) * static_cast<size_t>(h);
	if (pixels > (SIZE_MAX / 4))
		throw PICTException("Unpack3: dimension overflow");
	
	// Calculate actual item count based on rowbytes, accounting for row padding
	std::size_t itemsPerRow = rowbytes / sizeof(UInt16);
	std::size_t totalItems = itemsPerRow * h;
	auto unpacked = UnpackAllRows<UInt16>(f, w, h, rowbytes, totalItems);
	
	ARGBPixmap dst(w, h);
	dst.data.resize(pixels * 4);
	uint8_t* out = dst.data.data();
	LOG << "Chunky16 to RGBA";
	
	// Process row by row, skipping padding at end of each row
	for (int y = 0; y < h; y++)
	{
		for (int x = 0; x < w; x++)
		{
			size_t srcIndex = static_cast<size_t>(y) * itemsPerRow + x;
			if (srcIndex >= unpacked.size()) {
				// Truncated data - write transparent/background color
				writeARGB(out, 0xFF, 0, 0, 0);
				continue;
			}
			
			UInt16 px = unpacked[srcIndex];
			
			// PICT 16-bit format uses NetPBM bit layout (not standard RGB555):
			// Bit 0: unused, Bits 1-5: red, Bits 6-10: green, Bits 11-15: blue
			UInt8 byte0 = (px >> 8) & 0xFF;   
			UInt8 byte1 = px & 0xFF;          
			
			UInt8 r5 = (byte0 & 0x7c) >> 2;                           
			UInt8 g5 = ((byte0 & 0x03) << 3) | ((byte1 & 0xe0) >> 5); 
			UInt8 b5 = (byte1 & 0x1f);                               
			
			// Scale 5-bit values to 8-bit range using compile-time lookup table
			UInt8 r = scale5to8[r5];
			UInt8 g = scale5to8[g5];
			UInt8 b = scale5to8[b5];
			
			writeARGB(out, 0xFF, r, g, b);
		}
		// Skip padding bytes at end of row (already included in unpacked data)
	}
	LOG_NOPREFIX << "\n";
	return dst;
}

// Unpack 24/32-bit planar format
#ifdef POMME_ENABLE_TESTING
ARGBPixmap Unpack4(BigEndianIStream& f, int w, int h, UInt16 rowbytes, int numPlanes)
#else
static ARGBPixmap Unpack4(BigEndianIStream& f, int w, int h, UInt16 rowbytes, int numPlanes)
#endif
{
	// Validate dimensions and check for overflow
	if (w <= 0 || h <= 0)
		throw PICTException("Unpack4: invalid dimensions");
	
	size_t pixels = static_cast<size_t>(w) * static_cast<size_t>(h);
	if (pixels > (SIZE_MAX / 4))
		throw PICTException("Unpack4: dimension overflow");
	
	// Expected byte count: rowbytes (not width!) × height × numPlanes
	size_t expectedBytes = static_cast<size_t>(rowbytes) * static_cast<size_t>(h) * static_cast<size_t>(numPlanes);
	auto unpacked = UnpackAllRows<Byte>(f, w, h, rowbytes, expectedBytes);
	ARGBPixmap dst(w, h);
	dst.data.resize(pixels * 4);
	uint8_t* out = dst.data.data();
	LOG << "Planar" << numPlanes*8 << " to RGBA";
	for (int y = 0; y < h; y++)
	{
		if (numPlanes == 3)
		{
			for (int x = 0; x < w; x++)
			{
				// Planar format: each ROW has [R pixels][G pixels][B pixels]
				// NOT entire image planes - it's row-interleaved!
				size_t baseIdx = static_cast<size_t>(y) * w * 3;  // Start of this row
				size_t rIdx = baseIdx + x;        // R pixel in this row
				size_t gIdx = baseIdx + x + w;    // G pixel in this row
				size_t bIdx = baseIdx + x + w*2;  // B pixel in this row
				
				// Bounds check for truncated data
				if (rIdx >= unpacked.size() || gIdx >= unpacked.size() || bIdx >= unpacked.size()) {
					writeARGB(out, 0xFF, 0, 0, 0);  // Fallback to black
					continue;
				}
				
				UInt8 r = unpacked[rIdx];
				UInt8 g = unpacked[gIdx]; 
				UInt8 b = unpacked[bIdx];
				writeARGB(out, 0xFF, r, g, b);
			}
		}
		else // 4 planes
		{
			for (int x = 0; x < w; x++)
			{
				// Planar format: each ROW has [A pixels][R pixels][G pixels][B pixels]
				size_t baseIdx = static_cast<size_t>(y) * w * 4;  // Start of this row
				size_t aIdx = baseIdx + x;        // A pixel in this row
				size_t rIdx = baseIdx + x + w;    // R pixel in this row
				size_t gIdx = baseIdx + x + w*2;  // G pixel in this row
				size_t bIdx = baseIdx + x + w*3;  // B pixel in this row
				
				// Bounds check for truncated data
				if (aIdx >= unpacked.size() || rIdx >= unpacked.size() || 
				    gIdx >= unpacked.size() || bIdx >= unpacked.size()) {
					writeARGB(out, 0xFF, 0, 0, 0);  // Fallback to black
					continue;
				}
				
				UInt8 a = unpacked[aIdx];
				UInt8 r = unpacked[rIdx];
				UInt8 g = unpacked[gIdx];
				UInt8 b = unpacked[bIdx];
				writeARGB(out, a, r, g, b);
			}
		}
	}
	LOG_NOPREFIX << "\n";
	return dst;
}

//-----------------------------------------------------------------------------
// Rectangle helpers

static inline bool IsEmptyRect(const Rect& r)
{
	return r.right <= r.left || r.bottom <= r.top;
}

static inline Rect IntersectRects(Rect a, const Rect& b)
{
	a.top    = std::max(a.top,    b.top);
	a.left   = std::max(a.left,   b.left);
	a.bottom = std::min(a.bottom, b.bottom);
	a.right  = std::min(a.right,  b.right);
	
	if (IsEmptyRect(a)) {
		a.top = a.left = a.bottom = a.right = 0;
	}
	return a;
}

//-----------------------------------------------------------------------------
// Crop ARGBPixmap to a smaller rectangle (idiomatic row-wise memcpy)

static ARGBPixmap CropARGBPixmap(const ARGBPixmap& src, const Rect& srcRect, const Rect& dstRect)
{
	const int srcW = srcRect.right - srcRect.left;
	const int dstW = dstRect.right - dstRect.left;
	const int dstH = dstRect.bottom - dstRect.top;
	
	if (dstW <= 0 || dstH <= 0) {
		std::cerr << "Warning: CropARGBPixmap invalid dstRect " << dstRect << ", returning empty pixmap\n";
		return ARGBPixmap(0, 0);
	}
	
	const int offsetX = dstRect.left - srcRect.left;
	const int offsetY = dstRect.top  - srcRect.top;
	
	ARGBPixmap out(dstW, dstH);
	out.data.resize(static_cast<size_t>(dstW) * dstH * 4);
	
	const size_t srcStride = static_cast<size_t>(srcW) * 4;
	const size_t dstStride = static_cast<size_t>(dstW) * 4;
	const Byte* srcBase = src.data.data();
	Byte* dstBase = out.data.data();
	
	for (int y = 0; y < dstH; ++y) {
		const size_t srcOff = (static_cast<size_t>(y + offsetY) * srcStride) + (static_cast<size_t>(offsetX) * 4);
		const size_t dstOff = static_cast<size_t>(y) * dstStride;
		std::memcpy(dstBase + dstOff, srcBase + srcOff, dstStride);
	}
	
	return out;
}

//-----------------------------------------------------------------------------
// PICT header



#ifdef POMME_ENABLE_TIFF
// Forward declarations for QuickTime decompression
static bool HasTIFFMagic(const std::vector<uint8_t>& qtData);
static bool HasJPEGMagic(const std::vector<uint8_t>& qtData);
static bool HasBMPMagic(const std::vector<uint8_t>& qtData);
static bool HasVrawMagic(const std::vector<uint8_t>& qtData);
static ARGBPixmap ProcessQuickTimeTIFF(BigEndianIStream& f, UInt32 dataSize, const Rect& /*canvasRect*/);
static ARGBPixmap ProcessQuickTimeJPEG(BigEndianIStream& f, UInt32 dataSize, const Rect& /*canvasRect*/);
static ARGBPixmap ProcessQuickTimeBMP(BigEndianIStream& f, UInt32 dataSize, const Rect& canvasRect);
static ARGBPixmap ProcessQuickTimeVraw(BigEndianIStream& f, UInt32 dataSize, const Rect& canvasRect);
#endif

//-----------------------------------------------------------------------------
// Reserved opcode size handling (matches pict.py implementation)

static int GetReservedOpcodeSize(int opcode)
{
	if (opcode >= 0x0035 && opcode <= 0x0037) return 8;
	if (opcode >= 0x003D && opcode <= 0x003F) return 0;
	if (opcode >= 0x0045 && opcode <= 0x0047) return 8;
	if (opcode >= 0x004D && opcode <= 0x004F) return 0;
	if (opcode >= 0x0055 && opcode <= 0x0057) return 8;
	if (opcode >= 0x005D && opcode <= 0x005F) return 0;
	if (opcode >= 0x0065 && opcode <= 0x0067) return 12;
	if (opcode >= 0x006D && opcode <= 0x006F) return 4;
	if (opcode >= 0x007D && opcode <= 0x007F) return 0;
	if (opcode >= 0x008D && opcode <= 0x008F) return 0;
	if (opcode >= 0x00B0 && opcode <= 0x00CF) return 0;
	if (opcode >= 0x0100 && opcode <= 0x01FF) return 2;
	if (opcode == 0x0200) return 4;
	if (opcode == 0x02FF) return 2;
	if (opcode == 0x0BFF) return 22;
	if (opcode >= 0x0C00 && opcode <= 0x7EFF) return 24;
	if (opcode >= 0x7F00 && opcode <= 0x7FFF) return 254;
	if (opcode >= 0x8000 && opcode <= 0x80FF) return 0;
	return -1; // Not a reserved opcode
}

#ifdef POMME_ENABLE_TESTING
ARGBPixmap ReadPICTBits(BigEndianIStream& f, int opcode, const Rect& canvasRect, int /*pictVersion*/, bool /*strictMode*/ = false)
#else
static ARGBPixmap ReadPICTBits(BigEndianIStream& f, int opcode, const Rect& canvasRect, int /*pictVersion*/, bool /*strictMode*/ = false)
#endif
{
	bool directBitsOpcode = opcode == 0x009A || opcode == 0x009B;

	if (directBitsOpcode) f.Skip(4); //skip junk

	UInt16 rowbytes = f.Read<UInt16>();

	// Determine if this is a bitmap or pixmap based on MSB (matching pict.py logic)
	bool isPixmap = 0 != (rowbytes & 0x8000);
	LOG << "rowbytes raw = 0x" << std::hex << rowbytes << std::dec << ", MSB = " << (isPixmap ? "high" : "low") << " -> " << (isPixmap ? "PIXMAP" : "BITMAP") << "\n";
	rowbytes &= 0x7FFF; // Get rid of MSB for actual rowbytes value

	Rect frameRect = ReadRect(f);
	LOG << "frameRect " << frameRect << "\n";
	if (frameRect != canvasRect) {
		LOG << "frame rect " << frameRect << " != canvas rect " << canvasRect << " (common in real PICTs)\n";
	}

	// Initialize default values for bitmap case
	int packType = 0;  // Default for bitmap
	int pixelSize = 1; // Default for bitmap (1-bit)
	int componentCount = 1;
	SInt16 pixmapVersion = 0;
	SInt32 packSize = 0;
	Fixed hResolution = 0x00480000; // 72 DPI default
	Fixed vResolution = 0x00480000; // 72 DPI default
	SInt16 pixelType = 0;
	SInt16 componentSize = 1;
	SInt32 planeBytes = 0;
	SInt32 table = 0;

	if (isPixmap) {
		// Read pixmap structure (matching pict.py Pixmap struct)
		pixmapVersion	= f.Read<SInt16>();
		packType		= f.Read<SInt16>();
		packSize		= f.Read<SInt32>();
		hResolution		= f.Read<Fixed >();
		vResolution		= f.Read<Fixed >();
		pixelType		= f.Read<SInt16>();
		pixelSize		= f.Read<UInt16>();
		componentCount	= f.Read<UInt16>();
		componentSize	= f.Read<SInt16>();
		planeBytes		= f.Read<SInt32>();
		table			= f.Read<SInt32>();

		// Always skip 4 bytes after pixmap structure (matching pict.py: "4x" in format string)
		f.Skip(4);

		LOG << "----PICT PIXMAP----"
			<< "\n\tpixmap version  " << pixmapVersion
			<< "\n\tpack type       " << packType
			<< "\n\tpack size       " << packSize
			<< "\n\tresolution      " << (hResolution>>16) << "x" << (vResolution>>16)
			<< "\n\tpixel type      " << pixelType
			<< "\n\tbpp             " << pixelSize
			<< "\n\tcomponent count " << componentCount
			<< "\n\tcomponent size  " << componentSize
			<< "\n\tplane bytes     " << planeBytes
			<< "\n\ttable           " << table
			<< "\n\trowbytes        " << rowbytes << " (pixmap)"
			<< "\n";

		if (pixelSize > 32) {
			std::cerr << "Warning: pixmap has unusual bpp (" << pixelSize << "), continuing\n";
		}
		if (componentCount > 4) {
			std::cerr << "Warning: pixmap has unusual component count (" << componentCount << "), continuing\n";
		}
		if (componentSize <= 0) {
			std::cerr << "Warning: pixmap has invalid component size (" << componentSize << "), continuing\n";
		}
	}
	else
	{
		// Bitmap structure - much simpler, no additional fields to read
		LOG << "----PICT BITMAP----"
			<< "\n\trowbytes        " << rowbytes << " (bitmap)"
			<< "\n\tframe rect      " << frameRect
			<< "\n";
	}

	auto palette = std::vector<Color>();
	// Read palette only for pixmaps (not bitmaps) and non-direct bits opcodes
	// Matching pict.py logic: palette = None if direct_bits_opcode or isinstance(raster, Bitmap)
	if (!directBitsOpcode && isPixmap)
	{
		LOG << "Reading color table at stream position " << f.Tell();
		
		// Read the next 12 bytes to see what we're actually parsing
		auto debugPos = f.Tell();
		UInt32 debug1 = f.Read<UInt32>();
		UInt32 debug2 = f.Read<UInt32>();
		UInt32 debug3 = f.Read<UInt32>();
		f.Goto(debugPos); // Rewind
		
		LOG << " next12bytes: " << std::hex << debug1 << " " << debug2 << " " << debug3 << std::dec;
		
		// Read color table header properly (matching pict.py: seed, flags, numcolors = u.unpack(">LHH"))
		UInt32 seed = f.Read<UInt32>();
		UInt16 flags = f.Read<UInt16>();
		int nColors = 1 + f.Read<UInt16>();

		LOG << " → Colormap: seed=0x" << std::hex << seed << std::dec << ", flags=0x" << std::hex << flags << std::dec << ", " << nColors << " colors";
		
		if (nColors <= 0 || nColors > 256) {
			throw PICTException("unsupported palette size");
		}

		palette.resize(nColors);

		for (int i = 0; i < nColors; i++)
		{
			int index;
				if (flags & 0x8000)
				{
					// ignore junk index (usually just set to 0)
					f.Skip(2);
					index = i;
					if (i < 3) { LOG << " color[" << i << "]: index=" << index << " (sequential)"; }
				}
				else
				{
					index = f.Read<UInt16>();
					if (i < 3) { LOG << " color[" << i << "]: index=" << index << " (from file)"; }
					if (index >= nColors)
					{
						LOG << " ERROR: color[" << i << "] has illegal index " << index << " >= " << nColors;
					// Try to recover by using sequential index instead of throwing
					index = i;
					LOG << " → recovering with sequential index " << index;
				}
			}

			UInt8 r = (f.Read<UInt16>() >> 8) & 0xFF;
			UInt8 g = (f.Read<UInt16>() >> 8) & 0xFF;
			UInt8 b = (f.Read<UInt16>() >> 8) & 0xFF;
			palette[index] = Color(r, g, b);
			if (i < 3) { LOG << " RGB=(" << (int)r << "," << (int)g << "," << (int)b << ")"; }
		}
	}
	else if (!directBitsOpcode && !isPixmap)
	{
		LOG << "Bitmap detected - no color table to read\n";
	}

	Rect srcRect = ReadRect(f);
	Rect dstRect = ReadRect(f);
	if (srcRect != dstRect) {
		LOG << "src rect != dst rect (scaling not supported)\n";
	}
	if (srcRect != canvasRect) {
		LOG << "src/dst rects != canvas rect (common in real PICTs)\n";
	}
	f.Skip(2);

	if (opcode == 0x0091 || opcode == 0x0099 || opcode == 0x009b)
	{
	 throw PICTException("region-based bitmap opcode not fully implemented");
	}

	// CRITICAL: Use frameRect dimensions for unpacking, not canvasRect!
	// The pixel data is organized according to frameRect dimensions.
	// If srcRect != frameRect, we'll need to crop after unpacking.
	// This matches pict.py behavior: unpack uses raster.width/height (frame rect)
	int fw = Width(frameRect);
	int fh = Height(frameRect);

	ARGBPixmap result;

	// Handle bitmap vs pixmap unpacking (matching pict.py logic)
	if (!isPixmap) {
		// Bitmap: 1-bit black & white
		result = UnpackBW(f, fw, fh, rowbytes);
	}
	else if (packType == 1 || rowbytes < 8) {
		// Pixmap: no packing/compression (or small rowbytes means no compression)
		result = Unpack1(f, fw, fh, palette, rowbytes, pixelSize);
	}
	else {
		// Pixmap: packed format
		switch (packType)
		{
			case 0: // Indexed color (1/2/4/8-bit), packed bytewise
				result = Unpack0(f, fw, fh, palette, rowbytes, pixelSize);
				break;

			case 3: // 16-bit color, stored chunky, packed pixelwise
				result = Unpack3(f, fw, fh, rowbytes);
				break;

			case 4: // 24- or 32-bit color, stored planar, packed bytewise
				result = Unpack4(f, fw, fh, rowbytes, componentCount);
				break;

			default:
				throw PICTException("don't know how to unpack this pixel size");
		}
	}


	// Crop to match pict.py behavior:
	// pict.py blits the raster image onto a canvas and clips to canvas bounds.
	// 
	// We unpack using frameRect dimensions (the actual pixel data layout).
	// Then crop to finalRect = dstRect ∩ canvasRect ∩ frameRect to ensure:
	//   - dstRect: where the image should be placed
	//   - canvasRect: overall PICT canvas bounds (final output size)
	//   - frameRect: available pixel data (prevents reading beyond unpacked buffer)
	Rect finalRect = IntersectRects(IntersectRects(dstRect, canvasRect), frameRect);
	
	if (IsEmptyRect(finalRect)) {
		LOG << "Empty intersection for cropping, returning empty pixmap\n";
		return ARGBPixmap(0, 0);
	}
	
	// Crop if the final rect differs from what we unpacked
	if (finalRect != frameRect) {
		LOG << "Cropping from frame " << frameRect << " to final " << finalRect << "\n";
		result = CropARGBPixmap(result, frameRect, finalRect);
	}

	return result;
}

//-----------------------------------------------------------------------------
// PICT Graphics Context for rendering vector operations

struct PICTGraphicsState 
{
	// Pen state
	Color penColor = {0, 0, 0, 255};     // Black pen
	Color fillColor = {0, 0, 0, 255};    // Black fill
	Color backColor = {255, 255, 255, 255}; // White background
	UInt16 penSize = 1;
	
	// Current position (for LineTo operations)
	SInt16 penX = 0;
	SInt16 penY = 0;
	
	// Text state
	UInt16 textFont = 0;
	UInt16 textSize = 12;
	UInt16 textFace = 0;
};

// Helper function to draw a rectangle on the pixmap
static void DrawRect(ARGBPixmap& pm, const Rect& rect, const Color& color, bool filled)
{
	int left = std::max(0, (int)rect.left);
	int top = std::max(0, (int)rect.top);
	int right = std::min(pm.width, (int)rect.right);
	int bottom = std::min(pm.height, (int)rect.bottom);
	
	if (left >= right || top >= bottom) return; // Invalid rect
	
	if (filled)
	{
		// Fill the rectangle
		for (int y = top; y < bottom; y++)
		{
			for (int x = left; x < right; x++)
			{
				int idx = (y * pm.width + x) * 4;
				if (idx >= 0 && idx + 3 < (int)pm.data.size())
				{
					uint8_t* out = &pm.data[idx];
					writeARGB(out, color.a, color.r, color.g, color.b);
				}
			}
		}
	}
	else
	{
		// Draw rectangle outline
		// Top and bottom edges
		for (int x = left; x < right; x++)
		{
			// Top edge
			int idx = (top * pm.width + x) * 4;
			if (idx >= 0 && idx + 3 < (int)pm.data.size())
			{
				uint8_t* out = &pm.data[idx];
				writeARGB(out, color.a, color.r, color.g, color.b);
			}
			// Bottom edge
			if (bottom - 1 != top)
			{
				idx = ((bottom - 1) * pm.width + x) * 4;
				if (idx >= 0 && idx + 3 < (int)pm.data.size())
				{
					uint8_t* out = &pm.data[idx];
					writeARGB(out, color.a, color.r, color.g, color.b);
				}
			}
		}
		// Left and right edges
		for (int y = top; y < bottom; y++)
		{
			// Left edge
			int idx = (y * pm.width + left) * 4;
			if (idx >= 0 && idx + 3 < (int)pm.data.size())
			{
				uint8_t* out = &pm.data[idx];
				writeARGB(out, color.a, color.r, color.g, color.b);
			}
			// Right edge
			if (right - 1 != left)
			{
				idx = (y * pm.width + (right - 1)) * 4;
				if (idx >= 0 && idx + 3 < (int)pm.data.size())
				{
					uint8_t* out = &pm.data[idx];
					writeARGB(out, color.a, color.r, color.g, color.b);
				}
			}
		}
	}
}

// Invert RGB channels inside rect while preserving alpha (QuickDraw InvertRect behavior).
static void InvertRectPixels(ARGBPixmap& pm, const Rect& rect)
{
	int left = std::max(0, (int)rect.left);
	int top = std::max(0, (int)rect.top);
	int right = std::min(pm.width, (int)rect.right);
	int bottom = std::min(pm.height, (int)rect.bottom);

	if (left >= right || top >= bottom)
	{
		return;
	}

	for (int y = top; y < bottom; y++)
	{
		for (int x = left; x < right; x++)
		{
			UInt32* pixel = pm.GetPtr(x, y);
			UInt32 value = *pixel;
			*pixel = (value & 0xFF000000) | ((~value) & 0x00FFFFFF);
		}
	}
}

ARGBPixmap Pomme::Graphics::ReadPICT(std::istream& theF, bool skip512, bool strictMode, bool deobfuscate)
{
	BigEndianIStream f(theF);

	LOG << "-----------------------------\n";
	auto startOff = f.Tell();
	


	if (skip512) {
		f.Skip(512); // junk

	}

	[[maybe_unused]] auto pictureSize = f.Read<UInt16>(); // Version 1 picture size.
	Rect canvasRect = ReadRect(f);
	
	// Handle Oberin .pxt obfuscation when explicitly requested
	// Two obfuscation patterns exist:
	// Pattern 1: T{dim}L{dim}B{dim}R{dim} - all four values identical (e.g., T1200L1200B1200R1200)
	// Pattern 2: T{h}L{w}B{h}R{w} - top==bottom, left==right (e.g., T593L1100B593R1100)
	// Both create invalid 0x0 dimensions. Actual dimensions in subsequent ClipRgn opcode.
	bool isObfuscated = false;
	if (deobfuscate && canvasRect.top == canvasRect.bottom && canvasRect.left == canvasRect.right) {
		// Check pattern 1: all four equal
		if (canvasRect.top == canvasRect.left && canvasRect.top > 0) {
			LOG << "Detected obfuscation pattern 1 (all equal) " << canvasRect << "\n";
			isObfuscated = true;
		}
		// Check pattern 2: top==bottom, left==right (but different from each other)
		else if (canvasRect.top > 0 && canvasRect.left > 0 && canvasRect.top != canvasRect.left) {
			LOG << "Detected obfuscation pattern 2 (T=B, L=R) " << canvasRect << "\n";
			isObfuscated = true;
		}
	}
	
	if (isObfuscated) {
		// Set to 0x0 - ClipRgn will provide actual dimensions later
		canvasRect.top = 0;
		canvasRect.left = 0;
		canvasRect.bottom = 0;
		canvasRect.right = 0;
	}
	
	// Validate dimensions (but allow 0x0 if obfuscated - ClipRgn will fix it)
	if (!isObfuscated && (Width(canvasRect) <= 0 || Height(canvasRect) <= 0))
	{
		throw PICTException("invalid width/height");
	}

	LOG << std::dec << "Pict canvas: " << canvasRect << " (obfuscated=" << isObfuscated << ")\n";

	// Version detection matching pict.py logic
	auto posBeforeVersionCheck = f.Tell();  // Save position before reading version byte
	auto firstByte = f.Read<Byte>();
	
	int pictVersion = 0; // Track PICT version for opcode parsing
	if (0x11 == firstByte) {
		// Version 1
		auto version = f.Read<Byte>();
		if (0x01 != version) throw PICTException("unsupported PICT version (expected 1)");
		pictVersion = 1;
		LOG << "PICT Version 1 detected - using 1-byte opcode parsing\n";
	} else {
		// Version 2 - go back to start of version header and read as 16-bit
		f.Goto(posBeforeVersionCheck);  // Return to start of version header
		auto versionOpcode = f.Read<UInt16>();
		if (0x0011 != versionOpcode) throw PICTException("bad v2 PICT header");
		if (0x02 != f.Read<Byte>()) throw PICTException("unrecognized PICT version");
		if (0xFF != f.Read<Byte>()) throw PICTException("bad PICT header");
		pictVersion = 2;
		LOG << "PICT Version 2 detected - using 2-byte opcode parsing\n";
	}

	// Initialize output pixmap with canvas size
	int canvasWidth = Width(canvasRect);
	int canvasHeight = Height(canvasRect);
	ARGBPixmap pm(canvasWidth, canvasHeight);
	
	// Initialize with white background
	for (size_t i = 0; i < pm.data.size(); i += 4)
	{
		pm.data[i + 0] = 255; // a
		pm.data[i + 1] = 255; // r
		pm.data[i + 2] = 255; // g
		pm.data[i + 3] = 255; // b
	}
	
	// Initialize graphics state
	PICTGraphicsState gfxState;
	Rect lastRect = {0, 0, 0, 0};
	bool hasLastRect = false;
	bool readPixmap = false;
	bool quickTimeDecoded = false; // once a QuickTime image is decoded, ignore later raster ops
	bool unsupportedOpcodeWarningPrinted = false; // Only warn once per ReadPICT call

	while (true)
	{
		int opcode;

		// Align position to short (v2 PICT only, matching pict.py behavior)
		if (pictVersion == 2) {
			auto alignmentSkip = (f.Tell() - startOff) % 2;
			f.Skip(alignmentSkip);
		}

		// Check if we have enough bytes to read opcode
		// This prevents "Read past end of stream!" crashes for truncated PICT files
		// Matches pict.py behavior which gracefully handles missing EOF opcodes
		try {

		// Version-specific opcode reading (matching pict.py implementation)
		// Version 1 opcodes are 1 byte and match version 2 opcodes exactly
		// (Version 2 opcodes are just version 1 opcodes with 0x00 prepended)
		if (pictVersion == 1) {
			opcode = f.Read<UInt8>();  // Version 1: 1-byte opcodes
		} else {
			opcode = f.Read<UInt16>(); // Version 2: 2-byte opcodes  
		}

		// Handle CompressedQuickTime opcode
		if (opcode == 0x8200)
		{
			LOG << __func__ << ": CompressedQuickTime opcode (processing QuickTime TIFF data)\n";
			
			UInt32 dataSize = f.Read<UInt32>();
			if (dataSize >= 4 && dataSize < 10000000)
			{
#ifdef POMME_ENABLE_TIFF
			// Detect QuickTime format first, then call appropriate decoder
			auto dataStartPos = f.Tell();
			std::vector<uint8_t> qtData;
			f.ReadVector(qtData, dataSize);
			
			// Reset stream position for actual decoder
			f.Goto(dataStartPos);
			
			if (HasTIFFMagic(qtData)) {
			pm = ProcessQuickTimeTIFF(f, dataSize, canvasRect);
			readPixmap = true;
			quickTimeDecoded = true;
			 LOG << "Successfully decoded QuickTime TIFF image\n";
			} else if (HasJPEGMagic(qtData)) {
			pm = ProcessQuickTimeJPEG(f, dataSize, canvasRect);
			readPixmap = true;
			 quickTimeDecoded = true;
			LOG << "Successfully decoded QuickTime JPEG image\n";
			} else if (HasBMPMagic(qtData)) {
			pm = ProcessQuickTimeBMP(f, dataSize, canvasRect);
					readPixmap = true;
					quickTimeDecoded = true;
					LOG << "Successfully decoded QuickTime BMP image\n";
			} else if (HasVrawMagic(qtData)) {
			pm = ProcessQuickTimeVraw(f, dataSize, canvasRect);
					readPixmap = true;
					quickTimeDecoded = true;
					LOG << "Successfully decoded QuickTime Vraw image\n";
			} else {
				LOG << "Unsupported QuickTime format (not TIFF, JPEG, BMP, or Vraw), skipping\n";
				f.Skip(dataSize);
			}
#else
			// Fallback: skip QuickTime data if no decompression support compiled
			f.Skip(dataSize); 
#endif
		}
			else
			{
				throw PICTException("corrupted CompressedQuickTime data");
			}
			continue;
		}

		// Handle UncompressedQuickTime opcode  
		if (opcode == 0x8201)
		{
			LOG << __func__ << ": UncompressedQuickTime opcode (skipping uncompressed data)\n";
			UInt32 dataSize = f.Read<UInt32>();
			if (dataSize >= 4 && dataSize < 10000000)
			{
				f.Skip(dataSize); // Skip uncompressed QuickTime data
			}
			else
			{
				throw PICTException("corrupted UncompressedQuickTime data");
			}
			continue;
		}

		// Skip reserved opcodes (comprehensive handling matching pict.py)
		int reservedOpcodeSize = GetReservedOpcodeSize(opcode);
		if (reservedOpcodeSize >= 0)
		{
			f.Skip(reservedOpcodeSize);
			continue;
		}

		switch (opcode)
		{
		case 0x0000: // nop
		case 0x001E: // DefHilite
			LOG << __func__ << ": skipping opcode " << opcode << "\n";
			break;

		// Pattern opcodes
		case 0x0002: // BkPat
		case 0x0009: // PnPat  
		case 0x000A: // FillPat
			f.Skip(8);
			break;

		case 0x000C: // Origin
			f.Skip(4);
			break;

		case 0x0004: // TxFace - text face style (1 byte)
		{
			UInt8 face = f.Read<UInt8>();
			gfxState.textFace = face;
			break;
		}

			case 0x0005: // TxMode - text mode (1 byte)  
			{
				[[maybe_unused]] UInt8 mode = f.Read<UInt8>();
				// Store text mode (not used for bitmap extraction)
				break;
			}

		// Text and pen opcodes (2 bytes)
		case 0x0003: // TxFont
		case 0x000D: // TxSize
		case 0x0008: // PnMode
		case 0x0015: // PnLocHFrac
		case 0x0016: // ChExtra
			f.Skip(2);
			break;

			case 0x0007: // PnSize - pen size (v,h)
			{
				UInt16 v = f.Read<UInt16>(); // Vertical pen size
				[[maybe_unused]] UInt16 h = f.Read<UInt16>(); // Horizontal pen size
				gfxState.penSize = v; // Store vertical size (common practice)
				break;
			}

			case 0x0006: // SpExtra - extra space for text
			{
				[[maybe_unused]] UInt32 extraSpace = f.Read<UInt32>(); // Fixed-point extra space value
				// Store in text state (not used for bitmap extraction)
				break;
			}

			case 0x000B: // OvSize - oval size (v,h)
			{
				[[maybe_unused]] UInt16 v = f.Read<UInt16>(); // Vertical oval size
				[[maybe_unused]] UInt16 h = f.Read<UInt16>(); // Horizontal oval size
				// Store in graphics state (not used for bitmap extraction)
				break;
			}

		case 0x000E: // FgColor  
		{
			UInt32 macColor = f.Read<UInt32>();
			UInt8 intensity = (macColor >> 24) & 0xFF;
			gfxState.penColor = Color(intensity, intensity, intensity, 255);
			break;
		}

		case 0x000F: // BgColor
		{
			UInt32 macColor = f.Read<UInt32>();
			UInt8 intensity = (macColor >> 24) & 0xFF;
			gfxState.backColor = Color(intensity, intensity, intensity, 255);
			break;
		}



		case 0x0010: // TxRatio
			f.Skip(8);
			break;

		case 0x001A: // RGBFgCol
		{
			UInt16 red = f.Read<UInt16>();
			UInt16 green = f.Read<UInt16>();  
			UInt16 blue = f.Read<UInt16>();
			gfxState.penColor = Color((red >> 8) & 0xFF, (green >> 8) & 0xFF, (blue >> 8) & 0xFF, 255);
			gfxState.fillColor = gfxState.penColor;
			break;
		}

		case 0x001B: // RGBBkCol
		{
			UInt16 red = f.Read<UInt16>();
			UInt16 green = f.Read<UInt16>();
			UInt16 blue = f.Read<UInt16>();
			gfxState.backColor = Color((red >> 8) & 0xFF, (green >> 8) & 0xFF, (blue >> 8) & 0xFF, 255);
			break;
		}

		case 0x001C: // HiliteMode
			break;

		case 0x001D: // HiliteColor
		case 0x001F: // OpColor
			f.Skip(6);
			break;

		case 0x0001: // clip
		{
			auto length = f.Read<UInt16>();
			if (length != 0x0A){
				f.Skip(length - 2);
			}
			Rect frameRect = ReadRect(f);
			//LOG << "CLIP:" << frameRect << "\n";
			
			// Handle invalid clip rects gracefully like pict.py (e.g., negative coords like -32767)
			// Just skip invalid rects rather than crashing
			if (frameRect.left < 0 || frameRect.top < 0 || frameRect.right < frameRect.left || frameRect.bottom < frameRect.top) {
				LOG << "invalid clip rect " << frameRect << ", ignoring\n";
				break;  // Skip this clip rect but continue parsing
			}
			
			if (frameRect != canvasRect)
			{
				LOG << "clip rect " << frameRect << " != canvas rect " << canvasRect << ", using clip rect (expected for obfuscated .pxt files)\n";
				
				// CRITICAL OBFUSCATION HANDLING FOR OBERIN:
				// All 73 Oberin .pxt client images use intentional anti-piracy obfuscation where
				// canvas rect is set to T{dim}L{dim}B{dim}R{dim} (inverted, creating 0x0 dimensions).
				// The actual dimensions are encoded in the ClipRgn opcode that follows.
				// Example: Canvas T1200L1200B1200R1200 + ClipRgn T0L0B1200R1200 = actual 1200x1200 image
				// This fallback is REQUIRED for Oberin compatibility. Without it, all client images
				// would parse as 0x0 and fail to render. pict.py doesn't handle this obfuscation.
				// Pattern discovered: 100% of .pxt files (vs .pict) use this protection scheme.
				canvasRect = frameRect;
			}
			break;
		}

		// Rectangle drawing opcodes
			case 0x0030: // FrameRect
			{
				Rect rect = ReadRect(f);
				lastRect = rect;
				hasLastRect = true;
				DrawRect(pm, rect, gfxState.penColor, false);
				break;
			}

			case 0x0031: // PaintRect
			{
				Rect rect = ReadRect(f);
				lastRect = rect;
				hasLastRect = true;
				DrawRect(pm, rect, gfxState.penColor, true);
				break;
			}

			case 0x0032: // EraseRect
			{
				Rect rect = ReadRect(f);
				lastRect = rect;
				hasLastRect = true;
				DrawRect(pm, rect, gfxState.backColor, true);
				break;
			}

			case 0x0033: // InvertRect
			case 0x0034: // FillRect
			{
				Rect rect = ReadRect(f);
				lastRect = rect;
				hasLastRect = true;
				if (opcode == 0x0034) // FillRect
				{
					DrawRect(pm, rect, gfxState.fillColor, true);
				}
				else
				{
					InvertRectPixels(pm, rect);
				}
				break;
			}

			// "Same" rectangle opcodes (no extra data - use previous rectangle)
			case 0x0038: // FrameSameRect
			case 0x0039: // PaintSameRect
			case 0x003A: // EraseSameRect  
			case 0x003B: // InvertSameRect
			case 0x003C: // FillSameRect
			{
				if (!hasLastRect)
				{
					break;
				}

				switch (opcode)
				{
					case 0x0038:
						DrawRect(pm, lastRect, gfxState.penColor, false);
						break;
					case 0x0039:
						DrawRect(pm, lastRect, gfxState.penColor, true);
						break;
					case 0x003A:
						DrawRect(pm, lastRect, gfxState.backColor, true);
						break;
					case 0x003B:
						InvertRectPixels(pm, lastRect);
						break;
					case 0x003C:
						DrawRect(pm, lastRect, gfxState.fillColor, true);
						break;
				}
				break;
			}

		// Rounded Rectangle Operations (0x40-0x4F)
			case 0x0040: // frameRRect
			case 0x0041: // paintRRect
			case 0x0042: // eraseRRect
			case 0x0043: // invertRRect  
			case 0x0044: // fillRRect
			{
				[[maybe_unused]] Rect rect = ReadRect(f); // Read 8-byte rectangle
				// Skip rounded rectangle drawing (not needed for bitmap extraction)
				break;
			}

		case 0x0048: // frameSameRRect
		case 0x0049: // paintSameRRect
		case 0x004A: // eraseSameRRect
		case 0x004B: // invertSameRRect
		case 0x004C: // fillSameRRect
			// No additional data - use previous rounded rectangle
			break;

		// Oval Operations (0x50-0x5F)
			case 0x0050: // frameOval
			case 0x0051: // paintOval
			case 0x0052: // eraseOval
			case 0x0053: // invertOval
			case 0x0054: // fillOval
			{
				[[maybe_unused]] Rect rect = ReadRect(f); // Read 8-byte oval bounds
				// Skip oval drawing (not needed for bitmap extraction)
				break;
			}

		case 0x0058: // frameSameOval
		case 0x0059: // paintSameOval
		case 0x005A: // eraseSameOval
		case 0x005B: // invertSameOval
		case 0x005C: // fillSameOval
			// No additional data - use previous oval
			break;

		// Arc Operations (0x60-0x6F)
			case 0x0060: // frameArc
			case 0x0061: // paintArc
			case 0x0062: // eraseArc
			case 0x0063: // invertArc
			case 0x0064: // fillArc
			{
				[[maybe_unused]] Rect rect = ReadRect(f); // Read 8-byte rectangle
				[[maybe_unused]] SInt16 startAngle = f.Read<SInt16>(); // Start angle
				[[maybe_unused]] SInt16 arcAngle = f.Read<SInt16>(); // Arc angle
				// Skip arc drawing (not needed for bitmap extraction)
				break;
			}

		case 0x0068: // frameSameArc
		case 0x0069: // paintSameArc
		case 0x006A: // eraseSameArc
		case 0x006B: // invertSameArc
		case 0x006C: // fillSameArc
			// No additional data - use previous arc
			break;

		// Polygon Operations (0x70-0x7F)  
		case 0x0070: // framePoly
		case 0x0071: // paintPoly
		case 0x0072: // erasePoly
		case 0x0073: // invertPoly
		case 0x0074: // fillPoly
		{
			UInt16 datalen = f.Read<UInt16>(); // Read polygon data length
			f.Skip(datalen - 2); // Skip polygon data (datalen includes the 2-byte length field)
			break;
		}

		case 0x0078: // frameSamePoly
		case 0x0079: // paintSamePoly
		case 0x007A: // eraseSamePoly
		case 0x007B: // invertSamePoly
		case 0x007C: // fillSamePoly
			// No additional data - use previous polygon
			break;

		// Region Operations (0x80-0x8F)
		case 0x0080: // frameRgn
		case 0x0081: // paintRgn
		case 0x0082: // eraseRgn
		case 0x0083: // invertRgn
		case 0x0084: // fillRgn
		{
			UInt16 datalen = f.Read<UInt16>(); // Read region data length
			f.Skip(datalen - 2); // Skip region data (datalen includes the 2-byte length field)
			break;
		}

		case 0x0088: // frameSameRgn
		case 0x0089: // paintSameRgn
		case 0x008A: // eraseSameRgn
		case 0x008B: // invertSameRgn
		case 0x008C: // fillSameRgn
			// No additional data - use previous region
			break;

		// Line drawing opcodes (ignored - for bitmap extraction only)
		case 0x0020: // Line
			f.Skip(8); // Line from (top,left) to (bottom,right)
			break;

		case 0x0021: // LineFrom
			f.Skip(4); // Destination point
			break;

		case 0x0022: // ShortLine  
			f.Skip(6); // Start point + delta
			break;

		case 0x0023: // ShortLineFrom
			f.Skip(2); // Delta only
			break;

		case 0x0090: // BitsRect
		case 0x0098: // PackBitsRect  
		case 0x009A: // DirectBitsRect
			// If we've already decoded a QuickTime image, later raster ops must be ignored
			if (quickTimeDecoded) {
				LOG << "Ignoring subsequent raster opcode after QuickTime decode (opcode=0x" << std::hex << opcode << std::dec << ")\n";
				return pm; // final image already decoded from QuickTime
			}
			// Allow multiple pixmaps per PICT file (matching pict.py semantics when no QuickTime image)
			{
				try {
					ARGBPixmap newPixmap = ReadPICTBits(f, opcode, canvasRect, pictVersion, strictMode);
					if (!readPixmap) {
						pm = std::move(newPixmap);
						readPixmap = true;
					} else {
						pm = std::move(newPixmap);
					}
				} catch (const std::exception& e) {
					if (strictMode) {
						// Strict mode: Always throw errors
						throw;
					} else if (readPixmap) {
						// Graceful mode with existing image: Return what we have
						std::cerr << "!!! pixmap opcode 0x" << std::hex << opcode << std::dec << " failed after successful image decode - returning existing image\n";
						return pm;
					} else {
						// Graceful mode with no image yet: Still throw (nothing to return)
						throw;
					}
				}
			}
			break;

		case 0x0028: // LongText - skip variable-length text data
		{
			f.Skip(4); // Skip v,h position (2+2 bytes)
			UInt8 textLen = f.Read<UInt8>(); // Read text length
			f.Skip(textLen); // Skip the actual text data
			break;
		}

			case 0x0029: // DHText - delta horizontal text
			{
				[[maybe_unused]] UInt8 dh = f.Read<UInt8>(); // Delta horizontal
				UInt8 textLen = f.Read<UInt8>(); // Text length
				f.Skip(textLen); // Skip text data
				break;
			}

			case 0x002A: // DVText - delta vertical text
			{
				[[maybe_unused]] UInt8 dv = f.Read<UInt8>(); // Delta vertical
				UInt8 textLen = f.Read<UInt8>(); // Text length
				f.Skip(textLen); // Skip text data
				break;
			}

			case 0x002B: // DHDVText - delta horizontal + vertical text
			{
				[[maybe_unused]] UInt8 dh = f.Read<UInt8>(); // Delta horizontal
				[[maybe_unused]] UInt8 dv = f.Read<UInt8>(); // Delta vertical
				UInt8 textLen = f.Read<UInt8>(); // Text length
				f.Skip(textLen); // Skip text data
				break;
			}

			case 0x002C: // fontName - font name with old font ID
			{
				[[maybe_unused]] UInt16 datalen = f.Read<UInt16>(); // Data length
				[[maybe_unused]] UInt16 oldFontID = f.Read<UInt16>(); // Old font ID
				UInt8 nameLen = f.Read<UInt8>(); // Font name length
				f.Skip(nameLen); // Skip font name
				break;
		}

			case 0x002D: // lineJustify - line justification
			{
				UInt16 datalen = f.Read<UInt16>(); // Data length
				[[maybe_unused]] UInt32 interchar = f.Read<UInt32>(); // Inter-character spacing
				[[maybe_unused]] UInt32 total = f.Read<UInt32>(); // Total spacing
				f.Skip(datalen - 10); // Skip remaining variable data
				break;
			}

			case 0x002E: // glyphState - glyph rendering state
			{
				UInt16 datalen = f.Read<UInt16>(); // Data length
				[[maybe_unused]] UInt8 outlinePreferred = f.Read<UInt8>();
				[[maybe_unused]] UInt8 preserveGlyph = f.Read<UInt8>();
				[[maybe_unused]] UInt8 fractionalWidths = f.Read<UInt8>();
				[[maybe_unused]] UInt8 scalingDisabled = f.Read<UInt8>();
				f.Skip(datalen - 6); // Skip remaining variable data
				break;
			}

		case 0x00A0: // Short comment
			f.Skip(2);
			break;

		case 0x00A1: // Long comment
			f.Skip(2);
			f.Skip(f.Read<UInt16>());
			break;

		case 0x0011: // VersionOp
			f.Skip(2); // Already handled in header parsing
			break;



		case 0x00FF: // done
			return pm;

		default:
			// Check if we're reading garbage data (opcodes outside reasonable range)
			if (opcode > 0x8300 || (opcode > 0x00FF && opcode < 0x8000)) {
				if (!unsupportedOpcodeWarningPrinted) {
					LOG << __func__ << ": Invalid opcode " << std::hex << opcode << std::dec << " detected, likely reading garbage data. Stopping parser to prevent spam.\n";
					unsupportedOpcodeWarningPrinted = true;
				}
				return pm; // Return partial result instead of infinite loop
			}
			
			// Only print unsupported opcode warning once per ReadPICT call
			if (!unsupportedOpcodeWarningPrinted) {
				std::cerr << "!!! skipping unsupported opcode " << opcode << " (0x" << std::hex << (UInt16)opcode << std::dec << ") at offset " << f.Tell() << " (further warnings suppressed for this image)\n";
				unsupportedOpcodeWarningPrinted = true;
			}
			
			// For unknown opcodes, try to skip a reasonable amount of data
			try {
				f.Skip(2); // Skip potential data for unknown opcode
			} catch (...) {
				return pm; // End of stream
			}
			break;
		}
		
		} catch (const std::out_of_range& e) {
			// Handle "Read past end of stream!" based on strictMode setting
			if (strictMode) {
				// Strict mode: Re-throw exception for malformed/truncated data
				throw;
			} else {
				// Graceful mode: Return partial result (default behavior)
				// This happens when PICT files don't end with proper EOF opcode (0x00FF)
				LOG << __func__ << ": Reached end of stream without EOF opcode (0x00FF), returning partial result\n";
				break;
			}
		}
	}

	return pm;
}



#ifdef POMME_ENABLE_TIFF
//-----------------------------------------------------------------------------
// QuickTime TIFF Unwrapping - Extract and decode TIFF data from QuickTime container

#include <tiffio.h>
#include <sstream>

//-----------------------------------------------------------------------------
// QuickTime Format Detection

static bool HasTIFFMagic(const std::vector<uint8_t>& qtData)
{
	// Search for TIFF magic bytes within QuickTime container
	for (size_t i = 0; i < qtData.size() - 4; i++) {
		// Look for TIFF magic (MM or II followed by 42)
		if ((qtData[i] == 0x4D && qtData[i+1] == 0x4D && qtData[i+2] == 0x00 && qtData[i+3] == 0x2A) ||
		    (qtData[i] == 0x49 && qtData[i+1] == 0x49 && qtData[i+2] == 0x2A && qtData[i+3] == 0x00)) {
			return true;
		}
	}
	return false;
}

static bool HasJPEGMagic(const std::vector<uint8_t>& qtData)
{
	// Search for JPEG magic bytes within QuickTime container  
	const uint8_t jpeg_magic[] = {0xFF, 0xD8, 0xFF}; // JPEG SOI + marker
	
	for (size_t i = 0; i < qtData.size() - 3; i++) {
		if (memcmp(qtData.data() + i, jpeg_magic, 3) == 0) {
			return true;
		}
	}
	return false;
}

static bool HasBMPMagic(const std::vector<uint8_t>& qtData)
{
	// Search for BMP magic bytes within QuickTime container
	const uint8_t bmp_magic[] = {0x42, 0x4D}; // "BM" signature
	
	for (size_t i = 0; i < qtData.size() - 2; i++) {
		if (memcmp(qtData.data() + i, bmp_magic, 2) == 0) {
			return true;
		}
	}
	return false;
}

static bool HasVrawMagic(const std::vector<uint8_t>& qtData)
{
	// Search for "Vraw " codec identifier in QuickTime ImageDescription
	// Can appear at varying offsets depending on how opcode data is structured
	const uint8_t vraw_magic[] = {'V', 'r', 'a', 'w'};
	
	// Search within first 256 bytes of QuickTime data
	for (size_t i = 0; i + 4 <= qtData.size() && i < 256; i++) {
		if (memcmp(qtData.data() + i, vraw_magic, 4) == 0) {
			return true;
		}
	}
	return false;
}

//-----------------------------------------------------------------------------
// QuickTime JPEG Unwrapping - Extract and decode JPEG data from QuickTime container

// Custom TIFF I/O for memory buffer reading
struct TIFFMemoryBuffer {
	const uint8_t* data;
	size_t size;
	size_t pos;
};

static tmsize_t TIFFReadMemory(thandle_t handle, void* buf, tmsize_t size) {
	TIFFMemoryBuffer* buffer = (TIFFMemoryBuffer*)handle;
	if (buffer->pos >= buffer->size) return 0;
	
	tmsize_t available = buffer->size - buffer->pos;
	tmsize_t to_read = (size < available) ? size : available;
	
	std::memcpy(buf, buffer->data + buffer->pos, to_read);
	buffer->pos += to_read;
	return to_read;
}

static tmsize_t TIFFWriteMemory(thandle_t, void*, tmsize_t) { return 0; }  // Read-only

static toff_t TIFFSeekMemory(thandle_t handle, toff_t offset, int whence) {
	TIFFMemoryBuffer* buffer = (TIFFMemoryBuffer*)handle;
	
	switch (whence) {
		case SEEK_SET: buffer->pos = offset; break;
		case SEEK_CUR: buffer->pos += offset; break;  
		case SEEK_END: buffer->pos = buffer->size + offset; break;
	}
	
	if (buffer->pos > buffer->size) buffer->pos = buffer->size;
	return buffer->pos;
}

static int TIFFCloseMemory(thandle_t) { return 0; }

static toff_t TIFFSizeMemory(thandle_t handle) {
	TIFFMemoryBuffer* buffer = (TIFFMemoryBuffer*)handle;
	return buffer->size;
}

static ARGBPixmap ProcessQuickTimeTIFF(BigEndianIStream& f, UInt32 dataSize, const Rect& /*canvasRect*/)
{
	
	// Read entire QuickTime data block (dataSize includes the 4-byte length field already read)
	std::vector<uint8_t> qtData;
	f.ReadVector(qtData, dataSize - 4);
	
	// Search for TIFF magic bytes within QuickTime container
	const uint8_t* tiffStart = nullptr;
	size_t tiffSize = 0;
	
	for (size_t i = 0; i < qtData.size() - 4; i++) {
		// Look for TIFF magic (MM or II followed by 42)
		if ((qtData[i] == 0x4D && qtData[i+1] == 0x4D && qtData[i+2] == 0x00 && qtData[i+3] == 0x2A) ||
		    (qtData[i] == 0x49 && qtData[i+1] == 0x49 && qtData[i+2] == 0x2A && qtData[i+3] == 0x00)) {
			tiffStart = qtData.data() + i;
			tiffSize = qtData.size() - i;
			break;
		}
	}
	
	if (!tiffStart) {
		throw PICTException("No TIFF data found in QuickTime container");
	}
	
	// Set up libtiff memory buffer
	TIFFMemoryBuffer memBuffer = { tiffStart, tiffSize, 0 };
	
	// Open TIFF from memory using libtiff
	TIFF* tiff = TIFFClientOpen("memory", "r", &memBuffer,
		TIFFReadMemory, TIFFWriteMemory, TIFFSeekMemory, 
		TIFFCloseMemory, TIFFSizeMemory, nullptr, nullptr);
		
	if (!tiff) {
		throw PICTException("Failed to open TIFF from QuickTime container");
	}
	
	// Read TIFF image properties
	uint32_t width, height;
	uint16_t bitsPerSample, samplesPerPixel, compression;
	
	TIFFGetField(tiff, TIFFTAG_IMAGEWIDTH, &width);
	TIFFGetField(tiff, TIFFTAG_IMAGELENGTH, &height);
	TIFFGetField(tiff, TIFFTAG_BITSPERSAMPLE, &bitsPerSample);
	TIFFGetField(tiff, TIFFTAG_SAMPLESPERPIXEL, &samplesPerPixel);
	TIFFGetField(tiff, TIFFTAG_COMPRESSION, &compression);
	
	// Create output pixmap
	ARGBPixmap result(width, height);
	
	// Read TIFF scanlines
	uint32_t scanlineSize = TIFFScanlineSize(tiff);
	std::vector<uint8_t> scanline(scanlineSize);
	
	for (uint32_t row = 0; row < height; row++) {
		if (TIFFReadScanline(tiff, scanline.data(), row) < 0) {
			TIFFClose(tiff);
			throw PICTException("Failed to read TIFF scanline");
		}
		
		// Convert scanline to ARGB format
		for (uint32_t col = 0; col < width; col++) {
			size_t pixelIndex = (row * width + col) * 4;
			if (samplesPerPixel >= 3) {  // RGB
				result.data[pixelIndex + 0] = scanline[col * 3 + 2];  // B
				result.data[pixelIndex + 1] = scanline[col * 3 + 1];  // G
				result.data[pixelIndex + 2] = scanline[col * 3 + 0];  // R
				result.data[pixelIndex + 3] = 255;                    // A
			} else {  // Grayscale
				uint8_t gray = scanline[col];
				result.data[pixelIndex + 0] = gray;  // B
				result.data[pixelIndex + 1] = gray;  // G
				result.data[pixelIndex + 2] = gray;  // R
				result.data[pixelIndex + 3] = 255;   // A
			}
		}
	}
	
	TIFFClose(tiff);
	return result;
}
#endif // POMME_ENABLE_TIFF



static ARGBPixmap ProcessQuickTimeJPEG(BigEndianIStream& f, UInt32 dataSize, const Rect& /*canvasRect*/)
{
	// Read entire QuickTime data block
	std::vector<uint8_t> qtData;
	f.ReadVector(qtData, dataSize);
	
	// Search for JPEG magic bytes within QuickTime container
	const uint8_t jpeg_magic[] = {0xFF, 0xD8, 0xFF}; // JPEG SOI + marker
	const uint8_t* jpegStart = nullptr;
	size_t jpegSize = 0;
	
	for (size_t i = 0; i < qtData.size() - 3; i++) {
		if (memcmp(qtData.data() + i, jpeg_magic, 3) == 0) {
			jpegStart = qtData.data() + i;
			
			// Look for JPEG EOI marker (0xFFD9)
			const uint8_t jpeg_eoi[] = {0xFF, 0xD9};
			for (size_t j = i + 3; j < qtData.size() - 1; j++) {
				if (memcmp(qtData.data() + j, jpeg_eoi, 2) == 0) {
					jpegSize = (j + 2) - i;
					break;
				}
			}
			
			if (jpegSize == 0) {
				jpegSize = qtData.size() - i; // Use remaining data if no EOI found
			}
			break;
		}
	}
	
	if (!jpegStart) {
		throw PICTException("No JPEG data found in QuickTime container");
	}
	
	// Use stb_image to properly decode JPEG data
	int width, height, channels;
	unsigned char* rgbData = stbi_load_from_memory(
		jpegStart, (int)jpegSize,
		&width, &height, &channels, 
		3 // Force RGB output
	);
	
	if (!rgbData) {
		std::string error = "stb_image JPEG decode failed: ";
		const char* reason = stbi_failure_reason();
		if (reason) error += reason;
		throw PICTException(error.c_str());
	}
	
	// Convert RGB to BGRA format for consistency with POMME
	ARGBPixmap result(width, height);
	
	result.data.clear();
	result.data.reserve(width * height * 4);
	
	for (int i = 0; i < width * height; i++) {
		uint8_t r = rgbData[i * 3 + 0];
		uint8_t g = rgbData[i * 3 + 1]; 
		uint8_t b = rgbData[i * 3 + 2];
		
#if __BIG_ENDIAN__
		// Big-endian systems: store as ARGB
		result.data.push_back(255); // A
		result.data.push_back(r);   // R
		result.data.push_back(g);   // G
		result.data.push_back(b);   // B
#else
		// Little-endian systems: store as BGRA for SDL compatibility
		result.data.push_back(b);   // B
		result.data.push_back(g);   // G
		result.data.push_back(r);   // R
		result.data.push_back(255); // A
#endif
	}
	
	// Free stb_image memory
	stbi_image_free(rgbData);
	
	LOG << "Successfully decoded QuickTime JPEG: " << width << "x" << height << " pixels (" << channels << " channels)\n";
	return result;
}

static ARGBPixmap ProcessQuickTimeBMP(BigEndianIStream& f, UInt32 dataSize, const Rect& canvasRect)
{
	// Read entire QuickTime data block
	std::vector<uint8_t> qtData;
	f.ReadVector(qtData, dataSize);
	

	
	// QuickTime bmp1 codec (Windows BMP codec)
	// Stores raw uncompressed 8-bit grayscale pixel data with specific layout:
	// - Row stride: width * 3 bytes per row
	// - Pixels stored every 3rd byte within row
	// - Pixel data starts at offset 179 (0x00B3) after QuickTime headers
	// - Grayscale values stored directly (index = gray value)
	
	// Parse QuickTime ImageDescription to find dimensions and pixel format
	int width = canvasRect.right - canvasRect.left;
	int height = canvasRect.bottom - canvasRect.top;
	
	// Pixel data starts at fixed offset for Oberin bmp1 images
	// All 5 images (4000-4004) use consistent QuickTime header structure
	const size_t pixelDataOffset = 179;
	
	// Calculate expected pixel data size for 8-bit indexed
	size_t expectedPixels = width * height;
	size_t availableData = qtData.size() - pixelDataOffset;
	
	if (availableData < expectedPixels) {
		throw PICTException("bmp1 codec: insufficient pixel data");
	}
	
	// Extract 8-bit indexed pixel data
	const uint8_t* pixels = qtData.data() + pixelDataOffset;
	
	// Create result pixmap
	ARGBPixmap result(width, height);
	result.data.clear();
	result.data.reserve(width * height * 4);
	
	// bmp1 codec stores 24-bit RGB data (3 bytes per pixel)
	// Row stride = width * 3 (e.g., 168 bytes for 56 pixels)
	int rowStride = width * 3;
	
	for (int y = 0; y < height; y++) {
		for (int x = 0; x < width; x++) {
			int pixelOffset = y * rowStride + x * 3;
			
			// Read RGB values (3 bytes per pixel)
			uint8_t r = pixels[pixelOffset + 0];
			uint8_t g = pixels[pixelOffset + 1];
			uint8_t b = pixels[pixelOffset + 2];
			
#if __BIG_ENDIAN__
			// Big-endian systems: store as ARGB
			result.data.push_back(255); // A
			result.data.push_back(r);   // R
			result.data.push_back(g);   // G
			result.data.push_back(b);   // B
#else
			// Little-endian systems: store as BGRA for SDL compatibility
			result.data.push_back(b);   // B
			result.data.push_back(g);   // G
			result.data.push_back(r);   // R
			result.data.push_back(255); // A
#endif
		}
	}
	
	LOG << "Successfully decoded QuickTime bmp1 codec: " << width << "x" << height << " pixels\n";
	return result;
}

static ARGBPixmap ProcessQuickTimeVraw(BigEndianIStream& f, UInt32 dataSize, const Rect& canvasRect)
{
	// Read entire QuickTime data block
	std::vector<uint8_t> qtData;
	f.ReadVector(qtData, dataSize);
	
	// QuickTime Vraw codec (uncompressed raw RGB)
	// Stores 24-bit RGB pixel data (3 bytes per pixel) after ImageDescription header
	// - Format: Sequential RGB triplets (no compression, no palette)
	// - Layout: R G B R G B R G B ... (left-to-right, top-to-bottom)
	
	int width = canvasRect.right - canvasRect.left;
	int height = canvasRect.bottom - canvasRect.top;
	
	// Find "Vraw" codec identifier to calculate pixel data offset
	const uint8_t vraw_magic[] = {'V', 'r', 'a', 'w'};
	size_t vrawOffset = 0;
	bool foundVraw = false;
	for (size_t i = 0; i + 4 <= qtData.size() && i < 256; i++) {
		if (memcmp(qtData.data() + i, vraw_magic, 4) == 0) {
			vrawOffset = i;
			foundVraw = true;
			break;
		}
	}
	
	if (!foundVraw) {
		throw PICTException("Vraw codec identifier not found in QuickTime data");
	}
	
	// Pixel data starts 0x53 (83) bytes after "Vraw" identifier
	// (observed offset in Picture 254: Vraw at 0x83, pixels at 0xD6)
	const size_t pixelDataOffset = vrawOffset + 0x53;
	
	// Calculate expected pixel data size for 24-bit RGB
	size_t expectedBytes = width * height * 3;
	size_t availableData = qtData.size() - pixelDataOffset;
	
	if (availableData < expectedBytes) {
		throw PICTException("Vraw codec: insufficient pixel data");
	}
	
	const uint8_t* pixels = qtData.data() + pixelDataOffset;
	
	// Create result pixmap
	ARGBPixmap result(width, height);
	result.data.clear();  // Clear constructor-initialized data before building
	result.data.reserve(width * height * 4);
	
	// Decode 24-bit RGB to ARGB32
	for (int y = 0; y < height; y++) {
		for (int x = 0; x < width; x++) {
			int offset = (y * width + x) * 3;
			
			// Read RGB values (3 bytes per pixel)
			uint8_t r = pixels[offset + 0];
			uint8_t g = pixels[offset + 1];
			uint8_t b = pixels[offset + 2];
			
#if __BIG_ENDIAN__
			// Big-endian systems: store as ARGB
			result.data.push_back(255); // A
			result.data.push_back(r);   // R
			result.data.push_back(g);   // G
			result.data.push_back(b);   // B
#else
			// Little-endian systems: store as BGRA for SDL compatibility
			result.data.push_back(b);   // B
			result.data.push_back(g);   // G
			result.data.push_back(r);   // R
			result.data.push_back(255); // A
#endif
		}
	}
	
	LOG << "Successfully decoded QuickTime Vraw codec: " << width << "x" << height << " pixels\n";
	return result;
}
