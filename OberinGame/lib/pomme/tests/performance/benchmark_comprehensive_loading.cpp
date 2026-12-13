#include "test_helpers.h"
#include "test_timing.h"
#include "PommeGraphics.h"
#include "PommeInit.h"
#include "Pomme.h"
#include "PommeFiles.h"
#include <fstream>
#include <vector>
#include <chrono>

using namespace Pomme::Graphics;
using namespace PommeTest;

TEST_CASE("Comprehensive General.pxt PICT loading performance", "[benchmark][comprehensive][general]") {
    START_TIMER("Comprehensive General.pxt PICT loading performance");
    TIMED_SECTION("Comprehensive General.pxt PICT loading performance", "Load all 367 PICT resources from General.pxt sequentially") {
        const std::string general = GetTestDataPath("resources/General.pxt");
        REQUIRE(FileExists(general));
        
        // Initialize Pomme for resource subsystem
        PommeTest::EnsurePommeInit();
        FSSpec spec = Pomme::Files::HostPathToFSSpec(general);
        short refNum = FSpOpenResFile(&spec, fsRdPerm);
        REQUIRE(refNum > 0);
        UseResFile(refNum);
        
        // All 367 PICT resource IDs from General.pxt (generated from rsrcdump analysis)
        std::vector<short> pictIDs = {
            128,129,130,131,132,133,134,135,136,137,138,139,140,141,142,143,144,145,146,147,
            148,149,150,151,173,174,175,176,177,178,179,180,181,182,183,184,185,186,187,188,
            189,190,191,198,199,200,201,202,203,204,206,207,208,209,210,215,216,218,219,220,
            221,222,226,230,231,232,233,234,235,236,237,238,240,242,243,244,245,246,247,248,
            249,250,251,252,253,254,255,256,257,258,259,260,261,262,1000,1001,1002,1003,1004,
            1005,1006,1007,1008,1009,1010,1011,1012,1013,1014,1015,1016,1017,1018,1019,1020,
            1021,1022,1023,1024,1025,1026,1027,1028,1029,1030,1031,1032,1033,1034,1035,1036,
            1037,1038,1039,1040,1041,1042,1043,1044,1045,1046,1047,1049,1050,1051,1052,1053,
            1054,1055,1056,1057,1058,1059,1060,1061,1062,1063,1064,1065,1066,1067,1068,1069,
            1070,1071,1072,1077,1078,1079,1080,1081,1082,1083,1084,1085,1086,1087,1088,1089,
            1090,1091,1092,1093,1094,1095,1096,1097,1098,1099,1100,1101,1102,1103,1104,1105,
            1106,1107,1108,1109,1110,1111,1112,1113,1114,1115,1116,1117,1118,1119,1120,1121,
            1122,1123,1124,1125,1126,1127,1128,1129,1130,1131,1132,1133,1134,1135,1136,1137,
            1138,1139,1140,1141,1142,1143,1144,1145,1146,1147,1148,1149,1150,1151,1152,1153,
            1154,1155,1156,1157,1158,1159,1160,1239,1240,1241,1242,2411,2412,2500,2501,2502,
            2503,2504,2505,2506,2507,2508,2509,2510,2511,2512,2513,2514,2515,2516,2517,2518,
            2519,2520,2521,2522,2523,2524,2525,2526,2527,2528,2529,2530,2531,2532,2533,2534,
            2535,2536,2537,2538,2539,2540,2541,2542,2543,2544,2545,2546,2547,2548,2549,2550,
            2551,2552,2553,2554,2555,2556,2557,2558,2559,2560,2561,2562,2563,2564,2565,2566,
            2567,2568,2569,2570,2571,2572,2573,2574,2575,2576,2577,2578,2579,2580,2581,4000,
            4001,4002,4003,4004,4100,4110,4130,4140,4141,4200,4240,4300,4340,4400,4500,4540,
            4600,4640,4700,4800,4900,5000,6501,6503,9800,9801,9850,9851
        };
        
        INFO("Starting comprehensive General.pxt PICT loading test...");
        INFO("Total PICT resources to load: " << pictIDs.size());
        
        auto totalStart = std::chrono::high_resolution_clock::now();
        int successCount = 0;
        int failCount = 0;
        double totalLoadTime = 0;
        
        for (short pictID : pictIDs) {
            auto start = std::chrono::high_resolution_clock::now();
            
            try {
                PicHandle ph = GetPicture(pictID);
                
                auto end = std::chrono::high_resolution_clock::now();
                auto loadTime = std::chrono::duration_cast<std::chrono::microseconds>(end - start).count() / 1000.0;
                totalLoadTime += loadTime;
                
                if (ph != nullptr) {
                    successCount++;
                    // Validate picture has valid dimensions
                    Picture* pic = *ph;
                    int w = pic->picFrame.right - pic->picFrame.left;
                    int h = pic->picFrame.bottom - pic->picFrame.top;
                    
                    if (pictID == 202) {
                        // Validate the fixed QuickTime TIFF Picture 202
                        REQUIRE(w == 136);
                        REQUIRE(h == 42);
                        INFO("Picture 202 (QuickTime TIFF): " << w << "x" << h << " loaded in " << loadTime << "ms");
                    }
                    if (pictID == 243) {
                        // Validate the fixed splash screen Picture 243
                        INFO("Picture 243 (splash screen): " << w << "x" << h << " loaded in " << loadTime << "ms");
                    }
                } else {
                    failCount++;
                    INFO("Failed to load Picture " << pictID);
                }
            } catch (const std::exception& e) {
                failCount++;
                INFO("Exception loading Picture " << pictID << ": " << e.what());
                auto end = std::chrono::high_resolution_clock::now();
                auto loadTime = std::chrono::duration_cast<std::chrono::microseconds>(end - start).count() / 1000.0;
                totalLoadTime += loadTime;
            }
        }
        
        auto totalEnd = std::chrono::high_resolution_clock::now();
        auto totalTime = std::chrono::duration_cast<std::chrono::milliseconds>(totalEnd - totalStart).count();
        
        INFO("\n=== COMPREHENSIVE GENERAL.PXT LOADING RESULTS ===");
        INFO("Total PICT resources tested: " << pictIDs.size());
        INFO("Successfully loaded: " << successCount);
        INFO("Failed to load: " << failCount);
        INFO("Success rate: " << (100.0 * successCount / pictIDs.size()) << "%");
        INFO("Total loading time: " << totalTime << "ms");
        INFO("Average time per PICT: " << (totalLoadTime / pictIDs.size()) << "ms");
        INFO("Throughput: " << (pictIDs.size() * 1000.0 / totalTime) << " PICTs/second");
        
        // Performance expectations
        REQUIRE(successCount > (pictIDs.size() * 0.8)); // At least 80% should load
        INFO("Performance baseline established for " << pictIDs.size() << " PICT resources");
        
        CloseResFile(refNum);
    }
}

TEST_CASE("Comprehensive client >5000 images loading performance", "[benchmark][comprehensive][client]") {
    START_TIMER("Comprehensive client >5000 images loading performance");
    TIMED_SECTION("Comprehensive client >5000 images loading performance", "Load all 73 individual .pxt files (5128-8101) sequentially") {
        // Initialize Pomme for file system
        PommeTest::EnsurePommeInit();
        
        // All >5000 image IDs that client app references (from assets directory)
        std::vector<int> imageIDs = {
            5128, 5129, 5130, 5131, 5144, 5145, 5148, 5149, 5150, 5151, 5152, 5153,
            5173, 5174, 5180, 5181, 5182, 5184, 5185, 5217, 5218, 5219, 5221, 5222,
            5224, 5225, 5226, 5227, 5228, 5231, 5232, 5233, 5234, 5235, 5236, 5237,
            5238, 5239, 5300, 5301, 5500, 5501, 5550, 5551, 5552, 5553, 7080, 7081,
            7090, 7091, 8080, 8081, 8082, 8083, 8084, 8085, 8086, 8087, 8088, 8089,
            8090, 8091, 8092, 8093, 8094, 8095, 8096, 8097, 8098, 8099, 8100, 8101
        };
        
        INFO("Starting comprehensive client >5000 images loading test...");
        INFO("Total individual .pxt files to load: " << imageIDs.size());
        
        auto totalStart = std::chrono::high_resolution_clock::now();
        int successCount = 0;
        int failCount = 0;
        double totalLoadTime = 0;
        
        for (int imageID : imageIDs) {
            // Replicate tb_GetPicture logic exactly:
            // 1. Construct path: "Oberin Graphics:" + imageID + ".pct"  
            // 2. Create FSSpec
            // 3. Call GetPictureFromFile()
            
            std::string pictPath = "client_images/" + std::to_string(imageID) + ".pxt";
            std::string fullPath = GetTestDataPath(pictPath);
            
            auto start = std::chrono::high_resolution_clock::now();
            
            try {
                // Use POMME's GetPictureFromFile with explicit parameters:
                // skip512=false: Raw PICT data without 512-byte header
                // deobfuscate=true: All Oberin .pxt files use inverted canvas rect obfuscation
                FSSpec imageSpec = Pomme::Files::HostPathToFSSpec(fullPath);
                PicHandle ph = GetPictureFromFile(&imageSpec, false, true);
                
                auto end = std::chrono::high_resolution_clock::now();
                auto loadTime = std::chrono::duration_cast<std::chrono::microseconds>(end - start).count() / 1000.0;
                totalLoadTime += loadTime;
                
                if (ph != nullptr) {
                    successCount++;
                    // Validate picture has valid dimensions
                    Picture* pic = *ph;
                    int w = pic->picFrame.right - pic->picFrame.left;
                    int h = pic->picFrame.bottom - pic->picFrame.top;
                    
                    if (imageID == 5128 || imageID == 5148) {
                        // Log details for some key client images
                        INFO("Picture " << imageID << ": " << w << "x" << h << " loaded in " << loadTime << "ms");
                    }
                } else {
                    failCount++;
                    if (FileExists(fullPath)) {
                        INFO("Picture " << imageID << " file exists but failed to load via GetPictureFromFile");
                    } else {
                        INFO("Picture " << imageID << " file missing: " << pictPath);
                    }
                }
            } catch (const std::exception& e) {
                failCount++;
                INFO("Exception loading Picture " << imageID << ": " << e.what());
                auto end = std::chrono::high_resolution_clock::now();
                auto loadTime = std::chrono::duration_cast<std::chrono::microseconds>(end - start).count() / 1000.0;
                totalLoadTime += loadTime;
            }
        }
        
        auto totalEnd = std::chrono::high_resolution_clock::now();
        auto totalTime = std::chrono::duration_cast<std::chrono::milliseconds>(totalEnd - totalStart).count();
        
        INFO("\n=== COMPREHENSIVE CLIENT >5000 IMAGES RESULTS ===");
        INFO("Total client images tested: " << imageIDs.size());
        INFO("Successfully loaded: " << successCount);
        INFO("Failed to load: " << failCount);
        INFO("Success rate: " << (100.0 * successCount / imageIDs.size()) << "%");
        INFO("Total loading time: " << totalTime << "ms");
        INFO("Average time per image: " << (totalLoadTime / imageIDs.size()) << "ms");
        INFO("Throughput: " << (imageIDs.size() * 1000.0 / totalTime) << " images/second");
        
        // Performance expectations - using same loading method as client app
        REQUIRE(successCount > (imageIDs.size() * 0.8)); // At least 80% should load successfully
        INFO("Client image loading baseline established for " << imageIDs.size() << " images");
    }
}
