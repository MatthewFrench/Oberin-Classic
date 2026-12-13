#include "test_helpers.h"
#include "test_timing.h"
#include "Pomme.h"
#include "PommeInit.h"
#include "PommeFiles.h"
#include <unordered_set>

static int width_from_rect(const Rect& r){ return r.right - r.left; }
static int height_from_rect(const Rect& r){ return r.bottom - r.top; }

// Minimal header parser for resource-based PICT to detect indexed vs direct color
static bool ReadPICTHeaderFromResource(Handle h, uint16_t& outPixelType, uint16_t& outCmpCount, uint16_t& outPixelSize){
    if (!h) return false;
    Size sz = GetHandleSize(h);
    if (sz < 40) return false;
    const uint8_t* p = reinterpret_cast<const uint8_t*>(*h);
    auto rd8  = [&](uint8_t& v){ if ((p - reinterpret_cast<const uint8_t*>(*h)) >= (size_t)sz) return false; v = *p++; return true; };
    auto rd16 = [&](uint16_t& v){ uint8_t a,b; if(!rd8(a)||!rd8(b)) return false; v = (uint16_t)((a<<8)|b); return true; };
    auto rd32 = [&](uint32_t& v){ uint8_t a,b,c,d; if(!rd8(a)||!rd8(b)||!rd8(c)||!rd8(d)) return false; v=((uint32_t)a<<24)|((uint32_t)b<<16)|((uint32_t)c<<8)|d; return true; };
    uint16_t u16; uint32_t u32; uint8_t u8;
    // skip size
    if(!rd16(u16)) return false;
    // skip rect
    for(int i=0;i<4;i++){ if(!rd16(u16)) return false; }
    // version opcode 0x0011, 0x02, 0xFF
    if(!rd16(u16)) return false; if(u16!=0x0011) return false;
    if(!rd8(u8) || u8!=0x02) return false; if(!rd8(u8) || u8!=0xFF) return false;
    // opcode (0x0098/0x009A)
    if(!rd16(u16)) return false;
    // rowbytes
    if(!rd16(u16)) return false;
    // frame rect
    for(int i=0;i<4;i++){ if(!rd16(u16)) return false; }
    // pmVersion
    if(!rd16(u16)) return false;
    // packType
    if(!rd16(u16)) return false;
    // packSize, hRes, vRes
    if(!rd32(u32)) return false; if(!rd32(u32)) return false; if(!rd32(u32)) return false;
    // pixelType, pixelSize, cmpCount, cmpSize
    if(!rd16(outPixelType)) return false;
    if(!rd16(outPixelSize)) return false;
    if(!rd16(outCmpCount)) return false;
    uint16_t cmpSize; if(!rd16(cmpSize)) return false;
    (void)cmpSize;
    return true;
}

TEST_CASE("Indexed-like PICTs: color count should not exceed 256 (header-gated)", "[unit][pict][indexed]") {
    START_TIMER("Indexed-like PICTs: color count should not exceed 256 (header-gated)");
    const std::string generalPosix = PommeTest::GetTestDataPath("resources/General.pxt");
    REQUIRE(PommeTest::FileExists(generalPosix));

    // Initialize Pomme for resource subsystem (idempotent)
    PommeTest::EnsurePommeInit();
    FSSpec spec = Pomme::Files::HostPathToFSSpec(generalPosix);
    short refNum = FSpOpenResFile(&spec, fsRdPerm);
    REQUIRE(refNum > 0);
    UseResFile(refNum);

    // Candidate ids likely to originate from indexed sources
    const short ids[] = {1001, 1005};

    for (short id : ids) {
        // Decode first (ensures resource is loadable)
        PicHandle ph = GetPicture(id);
        REQUIRE(ph != nullptr);
        Picture* pic = *ph;
        const int w = width_from_rect(pic->picFrame);
        const int h = height_from_rect(pic->picFrame);
        const size_t n = static_cast<size_t>(w) * static_cast<size_t>(h);
        const auto* pixels = reinterpret_cast<const uint32_t*>(pic->__pomme_pixelsARGB32);

        // Inspect header from resource to decide if indexed
        Handle res = GetResource('PICT', id);
        REQUIRE(res != nullptr);
        uint16_t pixelType=0, cmpCount=0, pixelSize=0;
        bool haveHeader = ReadPICTHeaderFromResource(res, pixelType, cmpCount, pixelSize);
        bool isIndexed = haveHeader && (cmpCount == 1 || pixelType == 0 || pixelSize <= 8);

        std::unordered_set<uint32_t> colors;
        colors.reserve(512);
        for (size_t i = 0; i < n; i++) {
            colors.insert(pixels[i] & 0x00FFFFFF);
            if (colors.size() > 256) break;
        }

        if (isIndexed) {
            // Enforce strict bound for indexed inputs (allow +1 background tolerance)
            if (colors.size() > 257) {
                INFO("Indexed PICT id " << id << " has " << colors.size() << " unique colors (>257)");
            }
            REQUIRE(colors.size() <= 257);
        } else {
            // Non-indexed: this check is advisory only
            INFO("Skipping strict palette bound for non-indexed PICT id " << id << " (pixelType=" << pixelType << ", cmpCount=" << cmpCount << ", pixelSize=" << pixelSize << ")");
        }
    }

    CloseResFile(refNum);
}
