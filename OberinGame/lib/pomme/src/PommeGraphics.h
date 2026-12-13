#pragma once

#include "PommeTypes.h"
#include <istream>
#include <vector>

namespace Pomme::Graphics
{
	struct Color
	{
		UInt8 a, r, g, b;

		Color(UInt8 red, UInt8 green, UInt8 blue);

		Color(UInt8 red, UInt8 green, UInt8 blue, UInt8 alpha);

		Color();
	};

	// ARGBPixmap stores pixels as 32-bit ARGB values (bits = AARRGGBB).
	//
	// Endianness details (important for callers that read/write 32-bit pixels):
	// - The logical pixel format is ARGB (A in the most-significant byte, B in the least-significant byte).
	// - The physical byte order in memory depends on CPU endianness:
	//     • Big-endian: bytes are [A, R, G, B]
	//     • Little-endian: bytes are [B, G, R, A]
	//   This means that dereferencing a UInt32* obtained via GetPtr() always yields an ARGB-packed
	//   0xAARRGGBB value on all architectures, even though the byte sequence differs.
	//
	// Functions like Fill() and Plot() preserve this invariant so tests and callers can compare
	// ARGB-packed integers portably without caring about native byte order.
	struct ARGBPixmap
	{
		int width;
		int height;
		std::vector<Byte> data;

		ARGBPixmap();

		ARGBPixmap(int w, int h);

		ARGBPixmap(ARGBPixmap&& other) noexcept;

		ARGBPixmap& operator=(ARGBPixmap&& other) noexcept;

		// Fill the entire image with the given color components.
		// See class comment for endianness and packing behavior.
		void Fill(UInt8 red, UInt8 green, UInt8 blue, UInt8 alpha = 0xFF);

		// Plot a single ARGB-packed pixel value at (x,y).
		// The 32-bit color must be in ARGB bit order (0xAARRGGBB).
		void Plot(int x, int y, UInt32 color);

		void WriteTGA(const char* path) const;

		// Returns a pointer to the pixel at (x,y) as a 32-bit ARGB-packed value.
		// On big-endian, the backing bytes are [A,R,G,B]; on little-endian, [B,G,R,A].
		inline UInt32* GetPtr(int x, int y)
		{ return (UInt32*) &data.data()[4 * (y * width + x)]; }
	};

	void Init();

	void Shutdown();

	// Read PICT image from stream
	// skip512: true for .pict/.pct files with 512-byte header, false for raw PICT data in .pxt files
	// strictMode: true to throw on malformed/truncated data, false for graceful degradation (default)
	// deobfuscate: true to handle Oberin .pxt obfuscation - supports two patterns:
	//   Pattern 1: T{n}L{n}B{n}R{n} (all four values identical, e.g., T1200L1200B1200R1200)
	//   Pattern 2: T{h}L{w}B{h}R{w} (top=bottom, left=right, e.g., T593L1100B593R1100)
	//   Both create invalid 0x0 dimensions; actual dimensions from subsequent ClipRgn opcode
	ARGBPixmap ReadPICT(std::istream& f, bool skip512 = true, bool strictMode = false, bool deobfuscate = false);

	void DumpTGA(const char* path, short width, short height, const char* argbData);

	void DrawARGBPixmap(int left, int top, ARGBPixmap& p);

	// QuickDraw-style clip rectangle control for the current port.
	// Coordinates are in the same space as the current port's drawing coordinates.
	void SetPortClipRect(const Rect* clipRect);

	CGrafPtr GetScreenPort(void);

	Handle GetIcl8AsARGB(short i);
	Handle GetIcs8AsARGB(short i);
	Handle GetIcl4AsARGB(short i);
	Handle GetIcs4AsARGB(short i);

	inline int Width(const Rect& r)
	{ return r.right - r.left; }

	inline int Height(const Rect& r)
	{ return r.bottom - r.top; }

	extern const uint32_t clut8[256];
	extern const uint32_t clut4[16];
}
