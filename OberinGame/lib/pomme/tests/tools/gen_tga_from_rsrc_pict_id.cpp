#include <fstream>
#include <iostream>
#include "PommeGraphics.h"
#include "Pomme.h"
#include "PommeInit.h"
#include "PommeFiles.h"

using namespace Pomme;

int main(int argc, char** argv) {
    if (argc != 4) {
        std::cerr << "Usage: gen_tga_from_rsrc_pict_id <General.pxt> <pict_id> <output.tga>\n";
        return 2;
    }
    const char* generalPath = argv[1];
    short pictID = static_cast<short>(std::stoi(argv[2]));
    const char* outPath = argv[3];

    // Initialize Pomme subsystems to ensure resource system is ready
    Pomme::Init();

    FSSpec spec = Pomme::Files::HostPathToFSSpec(generalPath);
    short refNum = FSpOpenResFile(&spec, fsRdPerm);
    if (refNum <= 0) {
        std::cerr << "FSpOpenResFile failed: " << generalPath << "\n";
        return 1;
    }
    UseResFile(refNum);

    PicHandle ph = GetPicture(pictID);
    if (!ph) {
        std::cerr << "GetPicture failed for id: " << pictID << "\n";
        CloseResFile(refNum);
        return 1;
    }

    Picture* pic = *ph;
    const int w = pic->picFrame.right - pic->picFrame.left;
    const int h = pic->picFrame.bottom - pic->picFrame.top;
    const char* argb = (const char*) pic->__pomme_pixelsARGB32;

    Pomme::Graphics::DumpTGA(outPath, (short)w, (short)h, argb);
    std::cerr << "Wrote TGA to " << outPath << " (" << w << "x" << h << ")\n";

    CloseResFile(refNum);
    return 0;
}
