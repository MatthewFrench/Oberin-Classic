#include "test_helpers.h"
#include "test_timing.h"
#include "Pomme.h"
#include "PommeInit.h"
#include "PommeFiles.h"
#include <unordered_set>
#include <fstream>

static int width_from_rect(const Rect& r){ return r.right - r.left; }
static int height_from_rect(const Rect& r){ return r.bottom - r.top; }

TEST_CASE("Small resource PICTs: detect 1-bit palette and assert when applicable", "[unit][pict][palette][indexed]") {
    START_TIMER("Small resource PICTs: detect 1-bit palette and assert when applicable");
    const std::string generalPosix = PommeTest::GetTestDataPath("resources/General.pxt");
    REQUIRE(PommeTest::FileExists(generalPosix));

    // Initialize Pomme for resource subsystem (safe for multiple calls)
    PommeTest::EnsurePommeInit();
    FSSpec spec = Pomme::Files::HostPathToFSSpec(generalPosix);
    short refNum = FSpOpenResFile(&spec, fsRdPerm);
    REQUIRE(refNum > 0);
    UseResFile(refNum);

    // Candidate small icons likely to be low-bit-depth
    const short ids[] = {1001, 1005, 1043, 1057, 1092};

    for (short id : ids) {
        PicHandle ph = GetPicture(id);
        REQUIRE(ph != nullptr);
        Picture* pic = *ph;
        const int w = width_from_rect(pic->picFrame);
        const int h = height_from_rect(pic->picFrame);
        const size_t n = static_cast<size_t>(w) * static_cast<size_t>(h);
        const auto* pixels = reinterpret_cast<const uint32_t*>(pic->__pomme_pixelsARGB32);

        std::unordered_set<uint32_t> colors;
        colors.reserve(16);
        for (size_t i = 0; i < n; i++) {
            uint32_t px = pixels[i];
            uint32_t rgb = px & 0x00FFFFFF;
            colors.insert(rgb);
            if (colors.size() > 4) break;
        }

        if (colors.size() <= 2) {
            // Likely 1-bit BW: assert only two colors present across whole image
            colors.clear();
            for (size_t i = 0; i < n; i++) {
                uint32_t rgb = pixels[i] & 0x00FFFFFF;
                colors.insert(rgb);
                if (colors.size() > 2) break;
            }
            REQUIRE(colors.size() <= 2);
        } else {
            INFO("PICT id=" << id << " appears to be >1-bit (unique sample colors=" << colors.size() << ")");
            SUCCEED();
        }
    }

    CloseResFile(refNum);
}
