#include <fstream>
#include <iostream>
#include <string>
#include <algorithm>
#include "PommeGraphics.h"

int main(int argc, char** argv) {
    if (argc != 3) {
        std::cerr << "Usage: gen_tga_from_pict <input.pict> <output.tga>\n";
        return 2;
    }
    const char* inPath = argv[1];
    const char* outPath = argv[2];
    
    // Detect file type by extension
    std::string path(inPath);
    std::string ext;
    auto dot = path.find_last_of('.');
    if (dot != std::string::npos) {
        ext = path.substr(dot + 1);
        std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
    }
    
    // .pxt files: raw PICT data with obfuscation (Oberin >5000 series)
    // .pict/.pct files: standard Mac PICT with 512-byte header
    bool isObfuscated = (ext == "pxt");
    
    std::ifstream in(inPath, std::ios::binary);
    if (!in.is_open()) {
        std::cerr << "Failed to open input: " << inPath << "\n";
        return 1;
    }
    
    // .pxt files are RAW PICT data (skip512=false), .pict files have 512-byte header (skip512=true)
    bool skip512 = !isObfuscated;  // .pict files have header, .pxt files don't
    auto pm = Pomme::Graphics::ReadPICT(in, skip512, false, isObfuscated);
    pm.WriteTGA(outPath);
    std::cerr << "Wrote TGA to " << outPath << " (" << pm.width << "x" << pm.height << ")\n";
    return 0;
}
