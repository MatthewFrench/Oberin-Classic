#include "test_helpers.h"
#include "test_timing.h"
#include "Pomme.h"
#include "PommeMemory.h"

using namespace Pomme::Memory;

TEST_CASE("NewHandle/GetHandleSize/DisposeHandle basic lifecycle", "[unit][memory][handle]")
{
    START_TIMER("NewHandle/GetHandleSize/DisposeHandle basic lifecycle");
    long n0 = Pomme_GetNumAllocs();
    Size hsize = 1024;

    Handle h = NewHandle(hsize);
    REQUIRE(h != nullptr);
    REQUIRE(GetHandleSize(h) == hsize);

    // Write and read back
    unsigned char* p = reinterpret_cast<unsigned char*>(*h);
    for (Size i=0;i<hsize;i++) p[i] = static_cast<unsigned char>(i & 0xFF);
    for (Size i=0;i<hsize;i++) REQUIRE(p[i] == static_cast<unsigned char>(i & 0xFF));

    DisposeHandle(h);
    REQUIRE(Pomme_GetNumAllocs() == n0);
}

TEST_CASE("NewPtr/NewPtrClear/GetPtrSize/DisposePtr basic lifecycle", "[unit][memory][ptr]")
{
    START_TIMER("NewPtr/NewPtrClear/GetPtrSize/DisposePtr basic lifecycle");
    long n0 = Pomme_GetNumAllocs();
    Size sz = 256;

    Ptr p = NewPtrClear(sz);
    REQUIRE(p != nullptr);
    REQUIRE(GetPtrSize(p) == sz);

    // Ensure zeroed
    auto* bytes = reinterpret_cast<unsigned char*>(p);
    for (Size i=0;i<sz;i++) REQUIRE(bytes[i] == 0);

    // Write and validate
    for (Size i=0;i<sz;i++) bytes[i] = 0xAA;
    for (Size i=0;i<sz;i++) REQUIRE(bytes[i] == 0xAA);

    DisposePtr(p);
    REQUIRE(Pomme_GetNumAllocs() == n0);
}
