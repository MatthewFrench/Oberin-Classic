#define STB_IMAGE_IMPLEMENTATION
#include "../../../../lib/stb_image.h"
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>

int main(int argc, char** argv) {
    if (argc != 3) {
        std::fprintf(stderr, "Usage: png_to_rgba <input.png> <output.rgba>\n");
        return 2;
    }
    const char* inPath = argv[1];
    const char* outPath = argv[2];

    int w=0, h=0, comp=0;
    unsigned char* data = stbi_load(inPath, &w, &h, &comp, 4);
    if (!data) {
        std::fprintf(stderr, "Failed to load %s\n", inPath);
        return 1;
    }

    // Convert from RGBA bytes to Pomme's ARGBPixmap memory layout
    // Big-endian: [A,R,G,B]; Little-endian: [B,G,R,A]
    size_t n = (size_t)w * (size_t)h;
    std::string out;
    out.resize(n * 4);
    unsigned char* dst = reinterpret_cast<unsigned char*>(&out[0]);
    for (size_t i = 0; i < n; i++) {
        unsigned char r = data[i*4+0];
        unsigned char g = data[i*4+1];
        unsigned char b = data[i*4+2];
        unsigned char a = data[i*4+3];
#if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
        dst[i*4+0] = a; dst[i*4+1] = r; dst[i*4+2] = g; dst[i*4+3] = b;
#else
        dst[i*4+0] = b; dst[i*4+1] = g; dst[i*4+2] = r; dst[i*4+3] = a;
#endif
    }

    std::FILE* f = std::fopen(outPath, "wb");
    if (!f) {
        std::fprintf(stderr, "Failed to open %s\n", outPath);
        stbi_image_free(data);
        return 1;
    }
    std::fwrite(out.data(), 1, out.size(), f);
    std::fclose(f);
    stbi_image_free(data);
    std::fprintf(stderr, "Wrote %zu bytes (%dx%d) to %s\n", out.size(), w, h, outPath);
    return 0;
}
