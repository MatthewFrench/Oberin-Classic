// Benchmark for Oberin startup - replicates exact gr_CreateBitmaps() behavior
// Traced from: Shell.c → Initialize() → Common.c BeginEvent() → Graphics.c gr_CreateBitmaps()

#include "test_helpers.h"
#include "test_timing.h"
#include "Pomme.h"
#include "PommeInit.h"
#include "PommeFiles.h"
#include "PommeGraphics.h"

using namespace PommeTest;
using namespace Pomme::Graphics;

TEST_CASE("Oberin gr_CreateBitmaps startup benchmark", "[benchmark][oberin][startup]") {
    START_TIMER("Oberin gr_CreateBitmaps startup benchmark");
    
    TIMED_SECTION("Oberin gr_CreateBitmaps startup benchmark", "gr_CreateBitmaps - 97 images with GWorld+DrawPicture (matches tb_CreateBitmap)") {
        // Replicates Graphics.c gr_CreateBitmaps() line-by-line
        // Each tb_CreateBitmap(rect, pictureID, depth) does:
        //   1. Load picture (GetPictureCached for ≤5000, GetPictureFromFile for >5000)
        //   2. Create GWorld offscreen buffer
        //   3. Draw picture into GWorld
        
        EnsurePommeInit();
        
        // Open General.pxt resource file
        const std::string general = GetTestDataPath("resources/General.pxt");
        FSSpec generalSpec = Pomme::Files::HostPathToFSSpec(general);
        short generalRefNum = FSpOpenResFile(&generalSpec, fsRdPerm);
        REQUIRE(generalRefNum > 0);
        // Open OberinClient.rsrc for minimap images
        const std::string clientRsrc = GetTestDataPath("resources/OberinClient.pxt");
        FSSpec clientSpec = Pomme::Files::HostPathToFSSpec(clientRsrc);
        short clientRefNum = FSpOpenResFile(&clientSpec, fsRdPerm);
        REQUIRE(clientRefNum > 0);
        
        // Both resource files open - GetPicture searches all open files
        
        // ALL unique General.pxt images (≤5000) used in gr_CreateBitmaps
        // Extracted from Graphics.c:15650-15882
        // NOTE: Login images (198-203, 243) are NOT in gr_CreateBitmaps - loaded later by sp_DrawSplash
        std::vector<short> generalIDs = {
            // UI components
            128, 130, 133, 134, 216, 218, 219, 220, 231, 239, 240, 249,
            // Minimap tracking
            2230, 2231, 2240, 2241, 2242, 2243, 2244, 
            2250, 2251, 2252, 2253, 2254,
            2260, 2261, 2262, 2263, 2264,
            // Stats/Calendar
            2411, 2500
        };
        
        int generalLoaded = 0;
        for (short id : generalIDs) {
            PicHandle ph = GetPicture(id);
            if (ph) {
                // Replicate tb_CreateBitmap behavior
                Rect bounds;
                Picture* pic = *ph; bounds = pic->picFrame;
                GWorldPtr gworld;
                if (NewGWorld(&gworld, 32, &bounds, nil, nil, 0) == noErr) {
                    SetGWorld(gworld, nil);
                    DrawPicture(ph, &bounds);
                    DisposeGWorld(gworld);
                }
                generalLoaded++;
            }
        }
        
        if (clientRefNum > 0) CloseResFile(clientRefNum);
        CloseResFile(generalRefNum);
        
        // Load all client .pxt images (>5000)  
        const std::string clientDir = GetTestDataPath("client_images");
        
        // ALL unique client images used in gr_CreateBitmaps
        // Extracted from Graphics.c:15758-15878
        std::vector<int> clientIDs = {
            // Player sprites/equipment
            5128, 5129, 5144, 5145, 5148, 5149, 5150, 5151, 5173, 5174,
            5180, 5181, 5182, 5183, 5184, 5185, 5217, 5218, 5219, 5221,
            5222, 5225, 5226, 5227, 5228, 5231, 5232, 5233, 5234, 5235,
            5236, 5239, 5300, 5301, 5500, 5501, 5550, 5551, 5552, 5553,
            // Advanced armor
            7080, 7081, 7090, 7091,
            // Creature variations
            8080, 8081, 8082, 8083, 8084, 8085, 8086, 8087, 8088, 8089,
            8090, 8091, 8092, 8093, 8094, 8095, 8096, 8097, 8098, 8099,
            8100, 8101
        };
        
        int clientLoaded = 0;
        for (int id : clientIDs) {
            std::string pxtFile = clientDir + "/" + std::to_string(id) + ".pxt";
            if (FileExists(pxtFile)) {
                FSSpec spec = Pomme::Files::HostPathToFSSpec(pxtFile);
                PicHandle ph = GetPictureFromFile(&spec, false, true);  // skip512=false, deobfuscate=true
                if (ph) {
                    // Replicate tb_CreateBitmap behavior
                    Rect bounds;
                    Picture* pic = *ph; bounds = pic->picFrame;
                    GWorldPtr gworld;
                    if (NewGWorld(&gworld, 32, &bounds, nil, nil, 0) == noErr) {
                        SetGWorld(gworld, nil);
                        DrawPicture(ph, &bounds);
                        DisposeGWorld(gworld);
                    }
                    clientLoaded++;
                }
            }
        }
        
        int total = generalLoaded + clientLoaded;
        INFO("gr_CreateBitmaps: " << total << " images (Load + NewGWorld + DrawPicture)");
        
        REQUIRE(total >= 90);
    }
    
    TIMED_SECTION("Oberin gr_CreateBitmaps startup benchmark", "sp_DrawSplash - First screen draw (243, 203)") {
        // After gr_CreateBitmaps, sp_DrawSplash() draws the login screen
        // From Splash.c:160-180
        
        EnsurePommeInit();
        
        const std::string general = GetTestDataPath("resources/General.pxt");
        FSSpec spec = Pomme::Files::HostPathToFSSpec(general);
        short refNum = FSpOpenResFile(&spec, fsRdPerm);
        REQUIRE(refNum > 0);
        UseResFile(refNum);
        
        // sp_DrawSplash loads:
        // 243 - Complete login background (line 177)
        // 203 - Text fields (via sp_DrawSplashText line 115)
        
        int screenLoaded = 0;
        for (short id : {243, 203}) {
            PicHandle ph = GetPicture(id);
            if (ph) {
                // These are drawn via tb_DrawPictureToBitmap, which calls DrawPicture
                Rect bounds;
                Picture* pic = *ph; bounds = pic->picFrame;
                GWorldPtr gworld;
                if (NewGWorld(&gworld, 32, &bounds, nil, nil, 0) == noErr) {
                    SetGWorld(gworld, nil);
                    DrawPicture(ph, &bounds);
                    DisposeGWorld(gworld);
                }
                screenLoaded++;
            }
        }
        
        CloseResFile(refNum);
        
        REQUIRE(screenLoaded == 2);
        INFO("First screen draw: 2 images (243, 203)");
    }
}
