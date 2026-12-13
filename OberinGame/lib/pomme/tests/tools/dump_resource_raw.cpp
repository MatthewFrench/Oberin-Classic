#include <fstream>
#include <iostream>
#include <iomanip>
#include "Pomme.h"
#include "PommeInit.h"
#include "PommeFiles.h"

int main(int argc, char** argv) {
    if (argc != 4) {
        std::cerr << "Usage: dump_resource_raw <path/to/General.pxt> <pict_id> <output.bin>\n";
        return 2;
    }
    const char* rsrcPath = argv[1];
    const int pictID = std::atoi(argv[2]);
    const char* outPath = argv[3];

    Pomme::Init();

    // Open resource file - try both POSIX path and colon path
    short refNum = -1;
    std::string pathStr(rsrcPath);
    if (pathStr.find('/') != std::string::npos) {
        FSSpec spec = Pomme::Files::HostPathToFSSpec(pathStr);
        refNum = FSpOpenResFile(&spec, fsRdPerm);
    } else {
        refNum = OpenResFile(rsrcPath);
    }
    if (refNum <= 0) {
        std::cerr << "Failed to open resource file: " << rsrcPath << "\n";
        return 1;
    }
    UseResFile(refNum);

    // Get the resource
    Handle h = GetResource('PICT', static_cast<short>(pictID));
    if (!h) {
        std::cerr << "GetResource failed for PICT " << pictID << "\n";
        CloseResFile(refNum);
        return 1;
    }

    // Get resource size
    long size = GetHandleSize(h);
    std::cerr << "Resource PICT " << pictID << " size: " << size << " bytes\n";

    // Dump first 512 bytes as hex for inspection
    std::cerr << "First 512 bytes (hex):\n";
    const unsigned char* data = reinterpret_cast<const unsigned char*>(*h);
    for (int i = 0; i < std::min(512L, size); i++) {
        if (i % 16 == 0) std::cerr << std::hex << std::setw(4) << std::setfill('0') << i << ": ";
        std::cerr << std::hex << std::setw(2) << std::setfill('0') << (int)data[i] << " ";
        if (i % 16 == 15) std::cerr << "\n";
    }
    std::cerr << std::dec << "\n";

    // Write full resource data to output file
    std::ofstream out(outPath, std::ios::binary);
    if (!out.is_open()) {
        std::cerr << "Failed to open output: " << outPath << "\n";
        CloseResFile(refNum);
        return 1;
    }
    out.write(*h, size);
    std::cerr << "Wrote " << size << " bytes to " << outPath << "\n";

    ReleaseResource(h);
    CloseResFile(refNum);
    Pomme::Shutdown();
    return 0;
}
