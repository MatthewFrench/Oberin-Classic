#include "PommeGraphics.h"
#include <iostream>
#include <stdexcept>

using namespace Pomme::Graphics;

//-----------------------------------------------------------------------------
// Pixmap

// Maximum pixmap size in bytes (256 MiB - reasonable for largest game assets)
static constexpr size_t kMaxARGBPixmapBytes = 256ull * 1024 * 1024;

// Validate dimensions and compute safe byte size
static size_t CheckedByteSize(int w, int h)
{
	// Allow 0x0 (needed for obfuscation/cropping edge cases)
	if (w == 0 && h == 0)
		return 0;
	
	// Reject negative dimensions
	if (w < 0 || h < 0)
		throw std::invalid_argument("ARGBPixmap: negative dimensions");
	
	// Check for multiplication overflow using 64-bit math
	size_t W = static_cast<size_t>(w);
	size_t H = static_cast<size_t>(h);
	
	if (H != 0 && W > SIZE_MAX / 4 / H)
		throw std::overflow_error("ARGBPixmap: dimension overflow");
	
	size_t bytes = W * H * 4;
	
	// Enforce reasonable maximum to prevent memory exhaustion
	if (bytes > kMaxARGBPixmapBytes)
		throw std::length_error("ARGBPixmap: pixmap too large (exceeds 256 MiB limit)");
	
	return bytes;
}

ARGBPixmap::ARGBPixmap()
	: width(0)
	, height(0)
	, data(0)
{
}

ARGBPixmap::ARGBPixmap(int w, int h)
	: width(w)
	, height(h)
	, data(CheckedByteSize(w, h))
{
	// No default fill to keep constructor minimal and fast
}

ARGBPixmap::ARGBPixmap(ARGBPixmap&& other) noexcept
	: width(other.width)
	, height(other.height)
	, data(std::move(other.data))
{
	other.width = -1;
	other.height = -1;
}

ARGBPixmap& ARGBPixmap::operator=(ARGBPixmap&& other) noexcept
{
	if (this != &other)
	{
		width = other.width;
		height = other.height;
		data = std::move(other.data);
		other.width = -1;
		other.height = -1;
	}
	return *this;
}

// Fill the pixmap with the given RGBA components while preserving the invariant
// that dereferencing a 32-bit pixel yields an ARGB-packed (0xAARRGGBB) value
// on all architectures. This requires different byte layouts per endianness:
// - Big-endian: bytes [A,R,G,B]
// - Little-endian: bytes [B,G,R,A]
void ARGBPixmap::Fill(UInt8 red, UInt8 green, UInt8 blue, UInt8 alpha)
{
	for (int i = 0; i < width * height * 4; i += 4)
	{
		#if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
			// Big-endian: store as ARGB in memory
			data[i + 0] = alpha;
			data[i + 1] = red;
			data[i + 2] = green;
			data[i + 3] = blue;
		#else
			// Little-endian: bytes are BGRA so *(UInt32*)&data[...] still equals 0xAARRGGBB
			data[i + 0] = blue;
			data[i + 1] = green;
			data[i + 2] = red;
			data[i + 3] = alpha;
		#endif
	}
}

void ARGBPixmap::Plot(int x, int y, UInt32 color)
{
	if (x < 0 || y < 0 || x >= width || y >= height)
	{
		// Disabled because there is no need to throw errors on this
		// Not logging warning because it would be a ton of clutter
		//throw std::out_of_range("ARGBPixmap::Plot: out of bounds");
	}
	else
	{
		*(UInt32*) &data[4 * (y * width + x)] = color;
	}
}

void ARGBPixmap::WriteTGA(const char* path) const
{
	DumpTGA(path, width, height, (const char*) data.data());
}

