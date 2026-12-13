#include <fstream>
#include <iostream>
#include <cstdlib>
#include <string>
#include "Pomme.h"
#include "PommeInit.h"
#include "PommeGraphics.h"
#include "PommeFiles.h"

static int width_from_rect(const Rect& r){ return r.right - r.left; }
static int height_from_rect(const Rect& r){ return r.bottom - r.top; }

int main(int argc, char** argv) {
    if (argc != 4) {
        std::cerr << "Usage: gen_rgba_from_rsrc_pict_id <colon:path:to:General.pxt> <pict_id> <out.rgba>\n";
        return 2;
    }
    const char* colonPath = argv[1];
    const int pictID = std::atoi(argv[2]);
    const char* outPath = argv[3];

    // Initialize Pomme subsystems (files/resources)
    Pomme::Init();

    short refNum = -1;
    std::string pathStr(colonPath);
    if (pathStr.find('/') != std::string::npos) {
        // POSIX path: use HostPathToFSSpec + FSpOpenResFile
        FSSpec spec = Pomme::Files::HostPathToFSSpec(pathStr);
        refNum = FSpOpenResFile(&spec, fsRdPerm);
    } else {
        // Colon path
        refNum = OpenResFile(colonPath);
    }
    if (refNum <= 0) {
        std::cerr << "Failed to open resource file: " << colonPath << "\n";
        return 1;
    }
    UseResFile(refNum);

    PicHandle ph = GetPicture(static_cast<short>(pictID));
    if (!ph) {
        std::cerr << "GetPicture failed for id=" << pictID << "\n";
        CloseResFile(refNum);
        return 1;
    }

    Picture* pic = *ph;
    const int w = width_from_rect(pic->picFrame);
    const int h = height_from_rect(pic->picFrame);
    const size_t nbytes = static_cast<size_t>(w) * static_cast<size_t>(h) * 4;

    std::ofstream out(outPath, std::ios::binary);
    if (!out.is_open()) {
        std::cerr << "Failed to open output: " << outPath << "\n";
        CloseResFile(refNum);
        return 1;
    }
    out.write(reinterpret_cast<const char*>(pic->__pomme_pixelsARGB32), static_cast<std::streamsize>(nbytes));
    
    // Write dimensions file for PNG conversion
    std::string dimsPath = std::string(outPath) + ".dims";
    std::ofstream dimsFile(dimsPath);
    dimsFile << w << " " << h << "\n";
    
    std::cerr << "Wrote " << nbytes << " bytes (" << w << "x" << h << ") for PICT " << pictID << " to " << outPath << "\n";

    CloseResFile(refNum);
    Pomme::Shutdown();
    return 0;
}
