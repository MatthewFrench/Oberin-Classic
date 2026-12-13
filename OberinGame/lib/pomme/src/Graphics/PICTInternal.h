#pragma once

// Internal PICT parser functions exposed for unit testing
// DO NOT use these in production code - use ReadPICT() instead

#ifdef POMME_ENABLE_TESTING
#include "PommeGraphics.h"
#include "Utilities/bigendianstreams.h"
#include <vector>

using namespace Pomme::Graphics;
using namespace Pomme;

// Forward declarations of internal functions exposed for testing
// These are implemented in PICT.cpp when POMME_ENABLE_TESTING is defined
ARGBPixmap Unpack0(BigEndianIStream& f, int w, int h, const std::vector<Color>& palette, UInt16 rowbytes);
ARGBPixmap Unpack3(BigEndianIStream& f, int w, int h, UInt16 rowbytes);
ARGBPixmap Unpack4(BigEndianIStream& f, int w, int h, UInt16 rowbytes, int numPlanes);
ARGBPixmap ReadPICTBits(BigEndianIStream& f, int opcode, const Rect& canvasRect, int pictVersion);

// Template function for row processing optimization
template<typename T>
std::vector<T> UnpackAllRows(BigEndianIStream& f, int w, int h, UInt16 rowbytes, std::size_t expectedItemCount);

#endif
