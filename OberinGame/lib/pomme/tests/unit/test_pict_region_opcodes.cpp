#include "test_helpers.h"
#include "test_timing.h"
#include "PommeGraphics.h"
#include <sstream>

using namespace Pomme::Graphics;

// Compose a minimal PICT v2 stream that immediately hits a region-based opcode (0x0091) and throws.
static std::string MakeMinimalPICTV2WithOpcode(uint16_t opcode)
{
    std::string s;
    auto put16 = [&](uint16_t v){ s.push_back(char((v>>8)&0xFF)); s.push_back(char(v&0xFF)); };
    auto put8  = [&](uint8_t v){ s.push_back(char(v)); };

    // v2 header
    put16(0);                   // picture size (unused)
    // canvas rect (0,0,10,10)
    put16(0); put16(0); put16(10); put16(10);
    // version opcode + header
    put16(0x0011); put8(0x02); put8(0xFF);
    // offending opcode
    put16(opcode);
    return s;
}

TEST_CASE("Region-based bitmap opcodes are not implemented and throw", "[unit][pict][opcode]")
{
    START_TIMER("Region-based bitmap opcodes are not implemented and throw");
    for (uint16_t opc : { uint16_t(0x0091), uint16_t(0x0099), uint16_t(0x009B) })
    {
        std::string data = MakeMinimalPICTV2WithOpcode(opc);
        std::istringstream iss(data);
        REQUIRE_THROWS(ReadPICT(iss));
    }
}
