// Convert POMME RGBA reference file to TGA for visual inspection  
// Ensures output shows EXACTLY what the RGBA test data contains
//
// POMME RGBA format (ARGBPixmap memory layout):
//   - Little-endian: [B,G,R,A] byte order
//   - Big-endian:    [A,R,G,B] byte order

#include "PommeGraphics.h"
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <vector>
#include <cmath>

int main(int argc, char** argv) {
    if (argc != 4) {
        std::fprintf(stderr, "Usage: rgba_to_tga <input.rgba> <width> <height>\n");
        std::fprintf(stderr, "  Converts POMME RGBA format to TGA\n");
        std::fprintf(stderr, "  Output: replaces .rgba with .tga\n");
        return 2;
    }
    
    const char* inPath = argv[1];
    int width = std::atoi(argv[2]);
    int height = std::atoi(argv[3]);
    
    if (width <= 0 || height <= 0) {
        std::fprintf(stderr, "Invalid dimensions: %dx%d\n", width, height);
        return 1;
    }
    
    // Read RGBA file
    std::FILE* f = std::fopen(inPath, "rb");
    if (!f) {
        std::fprintf(stderr, "Failed to open %s\n", inPath);
        return 1;
    }
    
    size_t expected = static_cast<size_t>(width) * height * 4;
    std::vector<uint8_t> rgba_data(expected);
    size_t read = std::fread(rgba_data.data(), 1, expected, f);
    std::fclose(f);
    
    if (read != expected) {
        std::fprintf(stderr, "Size mismatch: expected %zu bytes for %dx%d, got %zu bytes\n", 
                     expected, width, height, read);
        return 1;
    }
    
    // Generate output path (replace .rgba with .tga)
    std::string outPath(inPath);
    size_t ext = outPath.rfind(".rgba");
    if (ext != std::string::npos) {
        outPath.replace(ext, 5, ".tga");
    } else {
        outPath += ".tga";
    }
    
    // Use POMME's DumpTGA function (handles endianness correctly)
    Pomme::Graphics::DumpTGA(outPath.c_str(), width, height, 
                             reinterpret_cast<const char*>(rgba_data.data()));
    
    std::fprintf(stderr, "Wrote %dx%d TGA to %s\n", width, height, outPath.c_str());
    return 0;
}
