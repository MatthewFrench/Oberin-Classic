#include "test_helpers.h"
#include "test_timing.h"
#include "Pomme.h"
#include "PommeFiles.h"
#include <fstream>

using namespace PommeTest;

static int width_from_rect(const Rect& r){ return r.right - r.left; }
static int height_from_rect(const Rect& r){ return r.bottom - r.top; }

static bool LoadRGBA(const std::string& path, std::vector<uint8_t>& out) {
    std::ifstream f(path, std::ios::binary);
    if (!f.is_open()) return false;
    out.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    return true;
}

TEST_CASE("Resource PICT pixel-perfect comparisons if fixtures exist", "[regression][resource]") {
    START_TIMER("Resource PICT pixel-perfect comparisons if fixtures exist");
    // Initialize Pomme for resource operations
    PommeTest::EnsurePommeInit();
    
    // Use General.pxt from test_data/resources (self-contained test assets)
    const std::string generalPath = GetTestDataPath("resources/General.pxt");
    REQUIRE(FileExists(generalPath));

    // Open resource file via HostPathToFSSpec to avoid colon-path mapping issues
    FSSpec spec = Pomme::Files::HostPathToFSSpec(generalPath);
    short refNum = FSpOpenResFile(&spec, fsRdPerm);
    REQUIRE(refNum > 0);
    UseResFile(refNum);

    struct Case { short id; const char* rgba; };
    // All 367 PICT resources from General.pxt (100% coverage)
    // Successfully implemented QuickTime bmp1 codec for pictures 4000-4004
    const Case cases[] = {
        {128, "reference_outputs/general_pxt/pict_id_128.rgba"},
        {129, "reference_outputs/general_pxt/pict_id_129.rgba"},
        {130, "reference_outputs/general_pxt/pict_id_130.rgba"},
        {131, "reference_outputs/general_pxt/pict_id_131.rgba"},
        {132, "reference_outputs/general_pxt/pict_id_132.rgba"},
        {133, "reference_outputs/general_pxt/pict_id_133.rgba"},
        {134, "reference_outputs/general_pxt/pict_id_134.rgba"},
        {135, "reference_outputs/general_pxt/pict_id_135.rgba"},
        {136, "reference_outputs/general_pxt/pict_id_136.rgba"},
        {137, "reference_outputs/general_pxt/pict_id_137.rgba"},
        {138, "reference_outputs/general_pxt/pict_id_138.rgba"},
        {139, "reference_outputs/general_pxt/pict_id_139.rgba"},
        {140, "reference_outputs/general_pxt/pict_id_140.rgba"},
        {141, "reference_outputs/general_pxt/pict_id_141.rgba"},
        {142, "reference_outputs/general_pxt/pict_id_142.rgba"},
        {143, "reference_outputs/general_pxt/pict_id_143.rgba"},
        {144, "reference_outputs/general_pxt/pict_id_144.rgba"},
        {145, "reference_outputs/general_pxt/pict_id_145.rgba"},
        {146, "reference_outputs/general_pxt/pict_id_146.rgba"},
        {147, "reference_outputs/general_pxt/pict_id_147.rgba"},
        {148, "reference_outputs/general_pxt/pict_id_148.rgba"},
        {149, "reference_outputs/general_pxt/pict_id_149.rgba"},
        {150, "reference_outputs/general_pxt/pict_id_150.rgba"},
        {151, "reference_outputs/general_pxt/pict_id_151.rgba"},
        {173, "reference_outputs/general_pxt/pict_id_173.rgba"},
        {174, "reference_outputs/general_pxt/pict_id_174.rgba"},
        {175, "reference_outputs/general_pxt/pict_id_175.rgba"},
        {176, "reference_outputs/general_pxt/pict_id_176.rgba"},
        {177, "reference_outputs/general_pxt/pict_id_177.rgba"},
        {178, "reference_outputs/general_pxt/pict_id_178.rgba"},
        {179, "reference_outputs/general_pxt/pict_id_179.rgba"},
        {180, "reference_outputs/general_pxt/pict_id_180.rgba"},
        {181, "reference_outputs/general_pxt/pict_id_181.rgba"},
        {182, "reference_outputs/general_pxt/pict_id_182.rgba"},
        {183, "reference_outputs/general_pxt/pict_id_183.rgba"},
        {184, "reference_outputs/general_pxt/pict_id_184.rgba"},
        {185, "reference_outputs/general_pxt/pict_id_185.rgba"},
        {186, "reference_outputs/general_pxt/pict_id_186.rgba"},
        {187, "reference_outputs/general_pxt/pict_id_187.rgba"},
        {188, "reference_outputs/general_pxt/pict_id_188.rgba"},
        {189, "reference_outputs/general_pxt/pict_id_189.rgba"},
        {190, "reference_outputs/general_pxt/pict_id_190.rgba"},
        {191, "reference_outputs/general_pxt/pict_id_191.rgba"},
        {198, "reference_outputs/general_pxt/pict_id_198.rgba"},
        {199, "reference_outputs/general_pxt/pict_id_199.rgba"},
        {200, "reference_outputs/general_pxt/pict_id_200.rgba"},
        {201, "reference_outputs/general_pxt/pict_id_201.rgba"},
        {202, "reference_outputs/general_pxt/pict_id_202.rgba"},
        {203, "reference_outputs/general_pxt/pict_id_203.rgba"},
        {204, "reference_outputs/general_pxt/pict_id_204.rgba"},
        {206, "reference_outputs/general_pxt/pict_id_206.rgba"},
        {207, "reference_outputs/general_pxt/pict_id_207.rgba"},
        {208, "reference_outputs/general_pxt/pict_id_208.rgba"},
        {209, "reference_outputs/general_pxt/pict_id_209.rgba"},
        {210, "reference_outputs/general_pxt/pict_id_210.rgba"},
        {215, "reference_outputs/general_pxt/pict_id_215.rgba"},
        {216, "reference_outputs/general_pxt/pict_id_216.rgba"},
        {218, "reference_outputs/general_pxt/pict_id_218.rgba"},
        {219, "reference_outputs/general_pxt/pict_id_219.rgba"},
        {220, "reference_outputs/general_pxt/pict_id_220.rgba"},
        {221, "reference_outputs/general_pxt/pict_id_221.rgba"},
        {222, "reference_outputs/general_pxt/pict_id_222.rgba"},
        {226, "reference_outputs/general_pxt/pict_id_226.rgba"},
        {230, "reference_outputs/general_pxt/pict_id_230.rgba"},
        {231, "reference_outputs/general_pxt/pict_id_231.rgba"},
        {232, "reference_outputs/general_pxt/pict_id_232.rgba"},
        {233, "reference_outputs/general_pxt/pict_id_233.rgba"},
        {234, "reference_outputs/general_pxt/pict_id_234.rgba"},
        {235, "reference_outputs/general_pxt/pict_id_235.rgba"},
        {236, "reference_outputs/general_pxt/pict_id_236.rgba"},
        {237, "reference_outputs/general_pxt/pict_id_237.rgba"},
        {238, "reference_outputs/general_pxt/pict_id_238.rgba"},
        {240, "reference_outputs/general_pxt/pict_id_240.rgba"},
        {242, "reference_outputs/general_pxt/pict_id_242.rgba"},
        {243, "reference_outputs/general_pxt/pict_id_243.rgba"},
        {244, "reference_outputs/general_pxt/pict_id_244.rgba"},
        {245, "reference_outputs/general_pxt/pict_id_245.rgba"},
        {246, "reference_outputs/general_pxt/pict_id_246.rgba"},
        {247, "reference_outputs/general_pxt/pict_id_247.rgba"},
        {248, "reference_outputs/general_pxt/pict_id_248.rgba"},
        {249, "reference_outputs/general_pxt/pict_id_249.rgba"},
        {250, "reference_outputs/general_pxt/pict_id_250.rgba"},
        {251, "reference_outputs/general_pxt/pict_id_251.rgba"},
        {252, "reference_outputs/general_pxt/pict_id_252.rgba"},
        {253, "reference_outputs/general_pxt/pict_id_253.rgba"},
        {254, "reference_outputs/general_pxt/pict_id_254.rgba"},
        {255, "reference_outputs/general_pxt/pict_id_255.rgba"},
        {256, "reference_outputs/general_pxt/pict_id_256.rgba"},
        {257, "reference_outputs/general_pxt/pict_id_257.rgba"},
        {258, "reference_outputs/general_pxt/pict_id_258.rgba"},
        {259, "reference_outputs/general_pxt/pict_id_259.rgba"},
        {260, "reference_outputs/general_pxt/pict_id_260.rgba"},
        {261, "reference_outputs/general_pxt/pict_id_261.rgba"},
        {262, "reference_outputs/general_pxt/pict_id_262.rgba"},
        {1000, "reference_outputs/general_pxt/pict_id_1000.rgba"},
        {1001, "reference_outputs/general_pxt/pict_id_1001.rgba"},
        {1002, "reference_outputs/general_pxt/pict_id_1002.rgba"},
        {1003, "reference_outputs/general_pxt/pict_id_1003.rgba"},
        {1004, "reference_outputs/general_pxt/pict_id_1004.rgba"},
        {1005, "reference_outputs/general_pxt/pict_id_1005.rgba"},
        {1006, "reference_outputs/general_pxt/pict_id_1006.rgba"},
        {1007, "reference_outputs/general_pxt/pict_id_1007.rgba"},
        {1008, "reference_outputs/general_pxt/pict_id_1008.rgba"},
        {1009, "reference_outputs/general_pxt/pict_id_1009.rgba"},
        {1010, "reference_outputs/general_pxt/pict_id_1010.rgba"},
        {1011, "reference_outputs/general_pxt/pict_id_1011.rgba"},
        {1012, "reference_outputs/general_pxt/pict_id_1012.rgba"},
        {1013, "reference_outputs/general_pxt/pict_id_1013.rgba"},
        {1014, "reference_outputs/general_pxt/pict_id_1014.rgba"},
        {1015, "reference_outputs/general_pxt/pict_id_1015.rgba"},
        {1016, "reference_outputs/general_pxt/pict_id_1016.rgba"},
        {1017, "reference_outputs/general_pxt/pict_id_1017.rgba"},
        {1018, "reference_outputs/general_pxt/pict_id_1018.rgba"},
        {1019, "reference_outputs/general_pxt/pict_id_1019.rgba"},
        {1020, "reference_outputs/general_pxt/pict_id_1020.rgba"},
        {1021, "reference_outputs/general_pxt/pict_id_1021.rgba"},
        {1022, "reference_outputs/general_pxt/pict_id_1022.rgba"},
        {1023, "reference_outputs/general_pxt/pict_id_1023.rgba"},
        {1024, "reference_outputs/general_pxt/pict_id_1024.rgba"},
        {1025, "reference_outputs/general_pxt/pict_id_1025.rgba"},
        {1026, "reference_outputs/general_pxt/pict_id_1026.rgba"},
        {1027, "reference_outputs/general_pxt/pict_id_1027.rgba"},
        {1028, "reference_outputs/general_pxt/pict_id_1028.rgba"},
        {1029, "reference_outputs/general_pxt/pict_id_1029.rgba"},
        {1030, "reference_outputs/general_pxt/pict_id_1030.rgba"},
        {1031, "reference_outputs/general_pxt/pict_id_1031.rgba"},
        {1032, "reference_outputs/general_pxt/pict_id_1032.rgba"},
        {1033, "reference_outputs/general_pxt/pict_id_1033.rgba"},
        {1034, "reference_outputs/general_pxt/pict_id_1034.rgba"},
        {1035, "reference_outputs/general_pxt/pict_id_1035.rgba"},
        {1036, "reference_outputs/general_pxt/pict_id_1036.rgba"},
        {1037, "reference_outputs/general_pxt/pict_id_1037.rgba"},
        {1038, "reference_outputs/general_pxt/pict_id_1038.rgba"},
        {1039, "reference_outputs/general_pxt/pict_id_1039.rgba"},
        {1040, "reference_outputs/general_pxt/pict_id_1040.rgba"},
        {1041, "reference_outputs/general_pxt/pict_id_1041.rgba"},
        {1042, "reference_outputs/general_pxt/pict_id_1042.rgba"},
        {1043, "reference_outputs/general_pxt/pict_id_1043.rgba"},
        {1044, "reference_outputs/general_pxt/pict_id_1044.rgba"},
        {1045, "reference_outputs/general_pxt/pict_id_1045.rgba"},
        {1046, "reference_outputs/general_pxt/pict_id_1046.rgba"},
        {1047, "reference_outputs/general_pxt/pict_id_1047.rgba"},
        {1049, "reference_outputs/general_pxt/pict_id_1049.rgba"},
        {1050, "reference_outputs/general_pxt/pict_id_1050.rgba"},
        {1051, "reference_outputs/general_pxt/pict_id_1051.rgba"},
        {1052, "reference_outputs/general_pxt/pict_id_1052.rgba"},
        {1053, "reference_outputs/general_pxt/pict_id_1053.rgba"},
        {1054, "reference_outputs/general_pxt/pict_id_1054.rgba"},
        {1055, "reference_outputs/general_pxt/pict_id_1055.rgba"},
        {1056, "reference_outputs/general_pxt/pict_id_1056.rgba"},
        {1057, "reference_outputs/general_pxt/pict_id_1057.rgba"},
        {1058, "reference_outputs/general_pxt/pict_id_1058.rgba"},
        {1059, "reference_outputs/general_pxt/pict_id_1059.rgba"},
        {1060, "reference_outputs/general_pxt/pict_id_1060.rgba"},
        {1061, "reference_outputs/general_pxt/pict_id_1061.rgba"},
        {1062, "reference_outputs/general_pxt/pict_id_1062.rgba"},
        {1063, "reference_outputs/general_pxt/pict_id_1063.rgba"},
        {1064, "reference_outputs/general_pxt/pict_id_1064.rgba"},
        {1065, "reference_outputs/general_pxt/pict_id_1065.rgba"},
        {1066, "reference_outputs/general_pxt/pict_id_1066.rgba"},
        {1067, "reference_outputs/general_pxt/pict_id_1067.rgba"},
        {1068, "reference_outputs/general_pxt/pict_id_1068.rgba"},
        {1069, "reference_outputs/general_pxt/pict_id_1069.rgba"},
        {1070, "reference_outputs/general_pxt/pict_id_1070.rgba"},
        {1071, "reference_outputs/general_pxt/pict_id_1071.rgba"},
        {1072, "reference_outputs/general_pxt/pict_id_1072.rgba"},
        {1077, "reference_outputs/general_pxt/pict_id_1077.rgba"},
        {1078, "reference_outputs/general_pxt/pict_id_1078.rgba"},
        {1079, "reference_outputs/general_pxt/pict_id_1079.rgba"},
        {1080, "reference_outputs/general_pxt/pict_id_1080.rgba"},
        {1081, "reference_outputs/general_pxt/pict_id_1081.rgba"},
        {1082, "reference_outputs/general_pxt/pict_id_1082.rgba"},
        {1083, "reference_outputs/general_pxt/pict_id_1083.rgba"},
        {1084, "reference_outputs/general_pxt/pict_id_1084.rgba"},
        {1085, "reference_outputs/general_pxt/pict_id_1085.rgba"},
        {1086, "reference_outputs/general_pxt/pict_id_1086.rgba"},
        {1087, "reference_outputs/general_pxt/pict_id_1087.rgba"},
        {1088, "reference_outputs/general_pxt/pict_id_1088.rgba"},
        {1089, "reference_outputs/general_pxt/pict_id_1089.rgba"},
        {1090, "reference_outputs/general_pxt/pict_id_1090.rgba"},
        {1091, "reference_outputs/general_pxt/pict_id_1091.rgba"},
        {1092, "reference_outputs/general_pxt/pict_id_1092.rgba"},
        {1093, "reference_outputs/general_pxt/pict_id_1093.rgba"},
        {1094, "reference_outputs/general_pxt/pict_id_1094.rgba"},
        {1095, "reference_outputs/general_pxt/pict_id_1095.rgba"},
        {1096, "reference_outputs/general_pxt/pict_id_1096.rgba"},
        {1097, "reference_outputs/general_pxt/pict_id_1097.rgba"},
        {1098, "reference_outputs/general_pxt/pict_id_1098.rgba"},
        {1099, "reference_outputs/general_pxt/pict_id_1099.rgba"},
        {1100, "reference_outputs/general_pxt/pict_id_1100.rgba"},
        {1101, "reference_outputs/general_pxt/pict_id_1101.rgba"},
        {1102, "reference_outputs/general_pxt/pict_id_1102.rgba"},
        {1103, "reference_outputs/general_pxt/pict_id_1103.rgba"},
        {1104, "reference_outputs/general_pxt/pict_id_1104.rgba"},
        {1105, "reference_outputs/general_pxt/pict_id_1105.rgba"},
        {1106, "reference_outputs/general_pxt/pict_id_1106.rgba"},
        {1107, "reference_outputs/general_pxt/pict_id_1107.rgba"},
        {1108, "reference_outputs/general_pxt/pict_id_1108.rgba"},
        {1109, "reference_outputs/general_pxt/pict_id_1109.rgba"},
        {1110, "reference_outputs/general_pxt/pict_id_1110.rgba"},
        {1111, "reference_outputs/general_pxt/pict_id_1111.rgba"},
        {1112, "reference_outputs/general_pxt/pict_id_1112.rgba"},
        {1113, "reference_outputs/general_pxt/pict_id_1113.rgba"},
        {1114, "reference_outputs/general_pxt/pict_id_1114.rgba"},
        {1115, "reference_outputs/general_pxt/pict_id_1115.rgba"},
        {1116, "reference_outputs/general_pxt/pict_id_1116.rgba"},
        {1117, "reference_outputs/general_pxt/pict_id_1117.rgba"},
        {1118, "reference_outputs/general_pxt/pict_id_1118.rgba"},
        {1119, "reference_outputs/general_pxt/pict_id_1119.rgba"},
        {1120, "reference_outputs/general_pxt/pict_id_1120.rgba"},
        {1121, "reference_outputs/general_pxt/pict_id_1121.rgba"},
        {1122, "reference_outputs/general_pxt/pict_id_1122.rgba"},
        {1123, "reference_outputs/general_pxt/pict_id_1123.rgba"},
        {1124, "reference_outputs/general_pxt/pict_id_1124.rgba"},
        {1125, "reference_outputs/general_pxt/pict_id_1125.rgba"},
        {1126, "reference_outputs/general_pxt/pict_id_1126.rgba"},
        {1127, "reference_outputs/general_pxt/pict_id_1127.rgba"},
        {1128, "reference_outputs/general_pxt/pict_id_1128.rgba"},
        {1129, "reference_outputs/general_pxt/pict_id_1129.rgba"},
        {1130, "reference_outputs/general_pxt/pict_id_1130.rgba"},
        {1131, "reference_outputs/general_pxt/pict_id_1131.rgba"},
        {1132, "reference_outputs/general_pxt/pict_id_1132.rgba"},
        {1133, "reference_outputs/general_pxt/pict_id_1133.rgba"},
        {1134, "reference_outputs/general_pxt/pict_id_1134.rgba"},
        {1135, "reference_outputs/general_pxt/pict_id_1135.rgba"},
        {1136, "reference_outputs/general_pxt/pict_id_1136.rgba"},
        {1137, "reference_outputs/general_pxt/pict_id_1137.rgba"},
        {1138, "reference_outputs/general_pxt/pict_id_1138.rgba"},
        {1139, "reference_outputs/general_pxt/pict_id_1139.rgba"},
        {1140, "reference_outputs/general_pxt/pict_id_1140.rgba"},
        {1141, "reference_outputs/general_pxt/pict_id_1141.rgba"},
        {1142, "reference_outputs/general_pxt/pict_id_1142.rgba"},
        {1143, "reference_outputs/general_pxt/pict_id_1143.rgba"},
        {1144, "reference_outputs/general_pxt/pict_id_1144.rgba"},
        {1145, "reference_outputs/general_pxt/pict_id_1145.rgba"},
        {1146, "reference_outputs/general_pxt/pict_id_1146.rgba"},
        {1147, "reference_outputs/general_pxt/pict_id_1147.rgba"},
        {1148, "reference_outputs/general_pxt/pict_id_1148.rgba"},
        {1149, "reference_outputs/general_pxt/pict_id_1149.rgba"},
        {1150, "reference_outputs/general_pxt/pict_id_1150.rgba"},
        {1151, "reference_outputs/general_pxt/pict_id_1151.rgba"},
        {1152, "reference_outputs/general_pxt/pict_id_1152.rgba"},
        {1153, "reference_outputs/general_pxt/pict_id_1153.rgba"},
        {1154, "reference_outputs/general_pxt/pict_id_1154.rgba"},
        {1155, "reference_outputs/general_pxt/pict_id_1155.rgba"},
        {1156, "reference_outputs/general_pxt/pict_id_1156.rgba"},
        {1157, "reference_outputs/general_pxt/pict_id_1157.rgba"},
        {1158, "reference_outputs/general_pxt/pict_id_1158.rgba"},
        {1159, "reference_outputs/general_pxt/pict_id_1159.rgba"},
        {1160, "reference_outputs/general_pxt/pict_id_1160.rgba"},
        {1239, "reference_outputs/general_pxt/pict_id_1239.rgba"},
        {1240, "reference_outputs/general_pxt/pict_id_1240.rgba"},
        {1241, "reference_outputs/general_pxt/pict_id_1241.rgba"},
        {1242, "reference_outputs/general_pxt/pict_id_1242.rgba"},
        {2411, "reference_outputs/general_pxt/pict_id_2411.rgba"},
        {2412, "reference_outputs/general_pxt/pict_id_2412.rgba"},
        {2500, "reference_outputs/general_pxt/pict_id_2500.rgba"},
        {2501, "reference_outputs/general_pxt/pict_id_2501.rgba"},
        {2502, "reference_outputs/general_pxt/pict_id_2502.rgba"},
        {2503, "reference_outputs/general_pxt/pict_id_2503.rgba"},
        {2504, "reference_outputs/general_pxt/pict_id_2504.rgba"},
        {2505, "reference_outputs/general_pxt/pict_id_2505.rgba"},
        {2506, "reference_outputs/general_pxt/pict_id_2506.rgba"},
        {2507, "reference_outputs/general_pxt/pict_id_2507.rgba"},
        {2508, "reference_outputs/general_pxt/pict_id_2508.rgba"},
        {2509, "reference_outputs/general_pxt/pict_id_2509.rgba"},
        {2510, "reference_outputs/general_pxt/pict_id_2510.rgba"},
        {2511, "reference_outputs/general_pxt/pict_id_2511.rgba"},
        {2512, "reference_outputs/general_pxt/pict_id_2512.rgba"},
        {2513, "reference_outputs/general_pxt/pict_id_2513.rgba"},
        {2514, "reference_outputs/general_pxt/pict_id_2514.rgba"},
        {2515, "reference_outputs/general_pxt/pict_id_2515.rgba"},
        {2516, "reference_outputs/general_pxt/pict_id_2516.rgba"},
        {2517, "reference_outputs/general_pxt/pict_id_2517.rgba"},
        {2518, "reference_outputs/general_pxt/pict_id_2518.rgba"},
        {2519, "reference_outputs/general_pxt/pict_id_2519.rgba"},
        {2520, "reference_outputs/general_pxt/pict_id_2520.rgba"},
        {2521, "reference_outputs/general_pxt/pict_id_2521.rgba"},
        {2522, "reference_outputs/general_pxt/pict_id_2522.rgba"},
        {2523, "reference_outputs/general_pxt/pict_id_2523.rgba"},
        {2524, "reference_outputs/general_pxt/pict_id_2524.rgba"},
        {2525, "reference_outputs/general_pxt/pict_id_2525.rgba"},
        {2526, "reference_outputs/general_pxt/pict_id_2526.rgba"},
        {2527, "reference_outputs/general_pxt/pict_id_2527.rgba"},
        {2528, "reference_outputs/general_pxt/pict_id_2528.rgba"},
        {2529, "reference_outputs/general_pxt/pict_id_2529.rgba"},
        {2530, "reference_outputs/general_pxt/pict_id_2530.rgba"},
        {2531, "reference_outputs/general_pxt/pict_id_2531.rgba"},
        {2532, "reference_outputs/general_pxt/pict_id_2532.rgba"},
        {2533, "reference_outputs/general_pxt/pict_id_2533.rgba"},
        {2534, "reference_outputs/general_pxt/pict_id_2534.rgba"},
        {2535, "reference_outputs/general_pxt/pict_id_2535.rgba"},
        {2536, "reference_outputs/general_pxt/pict_id_2536.rgba"},
        {2537, "reference_outputs/general_pxt/pict_id_2537.rgba"},
        {2538, "reference_outputs/general_pxt/pict_id_2538.rgba"},
        {2539, "reference_outputs/general_pxt/pict_id_2539.rgba"},
        {2540, "reference_outputs/general_pxt/pict_id_2540.rgba"},
        {2541, "reference_outputs/general_pxt/pict_id_2541.rgba"},
        {2542, "reference_outputs/general_pxt/pict_id_2542.rgba"},
        {2543, "reference_outputs/general_pxt/pict_id_2543.rgba"},
        {2544, "reference_outputs/general_pxt/pict_id_2544.rgba"},
        {2545, "reference_outputs/general_pxt/pict_id_2545.rgba"},
        {2546, "reference_outputs/general_pxt/pict_id_2546.rgba"},
        {2547, "reference_outputs/general_pxt/pict_id_2547.rgba"},
        {2548, "reference_outputs/general_pxt/pict_id_2548.rgba"},
        {2549, "reference_outputs/general_pxt/pict_id_2549.rgba"},
        {2550, "reference_outputs/general_pxt/pict_id_2550.rgba"},
        {2551, "reference_outputs/general_pxt/pict_id_2551.rgba"},
        {2552, "reference_outputs/general_pxt/pict_id_2552.rgba"},
        {2553, "reference_outputs/general_pxt/pict_id_2553.rgba"},
        {2554, "reference_outputs/general_pxt/pict_id_2554.rgba"},
        {2555, "reference_outputs/general_pxt/pict_id_2555.rgba"},
        {2556, "reference_outputs/general_pxt/pict_id_2556.rgba"},
        {2557, "reference_outputs/general_pxt/pict_id_2557.rgba"},
        {2558, "reference_outputs/general_pxt/pict_id_2558.rgba"},
        {2559, "reference_outputs/general_pxt/pict_id_2559.rgba"},
        {2560, "reference_outputs/general_pxt/pict_id_2560.rgba"},
        {2561, "reference_outputs/general_pxt/pict_id_2561.rgba"},
        {2562, "reference_outputs/general_pxt/pict_id_2562.rgba"},
        {2563, "reference_outputs/general_pxt/pict_id_2563.rgba"},
        {2564, "reference_outputs/general_pxt/pict_id_2564.rgba"},
        {2565, "reference_outputs/general_pxt/pict_id_2565.rgba"},
        {2566, "reference_outputs/general_pxt/pict_id_2566.rgba"},
        {2567, "reference_outputs/general_pxt/pict_id_2567.rgba"},
        {2568, "reference_outputs/general_pxt/pict_id_2568.rgba"},
        {2569, "reference_outputs/general_pxt/pict_id_2569.rgba"},
        {2570, "reference_outputs/general_pxt/pict_id_2570.rgba"},
        {2571, "reference_outputs/general_pxt/pict_id_2571.rgba"},
        {2572, "reference_outputs/general_pxt/pict_id_2572.rgba"},
        {2573, "reference_outputs/general_pxt/pict_id_2573.rgba"},
        {2574, "reference_outputs/general_pxt/pict_id_2574.rgba"},
        {2575, "reference_outputs/general_pxt/pict_id_2575.rgba"},
        {2576, "reference_outputs/general_pxt/pict_id_2576.rgba"},
        {2577, "reference_outputs/general_pxt/pict_id_2577.rgba"},
        {2578, "reference_outputs/general_pxt/pict_id_2578.rgba"},
        {2579, "reference_outputs/general_pxt/pict_id_2579.rgba"},
        {2580, "reference_outputs/general_pxt/pict_id_2580.rgba"},
        {2581, "reference_outputs/general_pxt/pict_id_2581.rgba"},
        {4100, "reference_outputs/general_pxt/pict_id_4100.rgba"},
        {4110, "reference_outputs/general_pxt/pict_id_4110.rgba"},
        {4130, "reference_outputs/general_pxt/pict_id_4130.rgba"},
        {4140, "reference_outputs/general_pxt/pict_id_4140.rgba"},
        {4141, "reference_outputs/general_pxt/pict_id_4141.rgba"},
        {4200, "reference_outputs/general_pxt/pict_id_4200.rgba"},
        {4240, "reference_outputs/general_pxt/pict_id_4240.rgba"},
        {4300, "reference_outputs/general_pxt/pict_id_4300.rgba"},
        {4340, "reference_outputs/general_pxt/pict_id_4340.rgba"},
        // QuickTime bmp1 codec images (newly supported)
        {4000, "reference_outputs/general_pxt/pict_id_4000.rgba"},
        {4001, "reference_outputs/general_pxt/pict_id_4001.rgba"},
        {4002, "reference_outputs/general_pxt/pict_id_4002.rgba"},
        {4003, "reference_outputs/general_pxt/pict_id_4003.rgba"},
        {4004, "reference_outputs/general_pxt/pict_id_4004.rgba"},
        {4400, "reference_outputs/general_pxt/pict_id_4400.rgba"},
        {4500, "reference_outputs/general_pxt/pict_id_4500.rgba"},
        {4540, "reference_outputs/general_pxt/pict_id_4540.rgba"},
        {4600, "reference_outputs/general_pxt/pict_id_4600.rgba"},
        {4640, "reference_outputs/general_pxt/pict_id_4640.rgba"},
        {4700, "reference_outputs/general_pxt/pict_id_4700.rgba"},
        {4800, "reference_outputs/general_pxt/pict_id_4800.rgba"},
        {4900, "reference_outputs/general_pxt/pict_id_4900.rgba"},
        {5000, "reference_outputs/general_pxt/pict_id_5000.rgba"},
        {6501, "reference_outputs/general_pxt/pict_id_6501.rgba"},
        {6503, "reference_outputs/general_pxt/pict_id_6503.rgba"},
        {9800, "reference_outputs/general_pxt/pict_id_9800.rgba"},
        {9801, "reference_outputs/general_pxt/pict_id_9801.rgba"},
        {9850, "reference_outputs/general_pxt/pict_id_9850.rgba"},
        {9851, "reference_outputs/general_pxt/pict_id_9851.rgba"},
    };

    INFO("Testing " << sizeof(cases)/sizeof(Case) << " PICT resources for pixel-perfect accuracy");
    
    int testedCount = 0;
    
    for (const auto& c : cases) {
        INFO("Testing General.pxt picture " << c.id);
        
        const std::string rgbaPath = GetTestDataPath(c.rgba);
        
        // Fail if reference is missing - all expected references should exist
        REQUIRE(FileExists(rgbaPath));
        
        testedCount++;
        PicHandle ph = GetPicture(c.id);
        REQUIRE(ph != nullptr);
        Picture* pic = *ph;
        const int w = width_from_rect(pic->picFrame);
        const int h = height_from_rect(pic->picFrame);
        const size_t nbytes = static_cast<size_t>(w) * static_cast<size_t>(h) * 4;

        std::vector<uint8_t> expected;
        // Prefer rsrcdump-derived reference if present
        std::string alt = rgbaPath;
        auto pos = alt.find(".rgba");
        if (pos != std::string::npos) {
            alt.insert(pos, ".rsrcdump");
        }
        if (PommeTest::FileExists(alt)) {
            REQUIRE(LoadRGBA(alt, expected));
        } else {
            REQUIRE(LoadRGBA(rgbaPath, expected));
        }
        REQUIRE(expected.size() == nbytes);

        auto* pixels = reinterpret_cast<const uint8_t*>(pic->__pomme_pixelsARGB32);
        
        // Convert to ARGBPixmap for SaveMismatchPNG
        Pomme::Graphics::ARGBPixmap tempPixmap(pic->picFrame.right - pic->picFrame.left, 
                                               pic->picFrame.bottom - pic->picFrame.top);
        memcpy(tempPixmap.data.data(), pixels, nbytes);
        
        for (size_t i = 0; i < nbytes; i++) {
            if (pixels[i] != expected[i]) {
                SaveMismatchPNG(tempPixmap, expected, "resource_pixel_perfect", c.id);  // Save actual + expected PNGs
                FAIL("Mismatch for id=" << c.id << " at byte " << i << 
                     " got=" << (int)pixels[i] << " exp=" << (int)expected[i]);
            }
        }
    }
    
    INFO("Pixel-perfect validation complete: " << testedCount << " images validated");
    REQUIRE(testedCount == sizeof(cases)/sizeof(Case)); // All expected images must be tested

    CloseResFile(refNum);
}
