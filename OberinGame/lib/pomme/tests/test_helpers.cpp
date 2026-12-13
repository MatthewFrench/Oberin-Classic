#include "test_helpers.h"
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <filesystem>
#include <stdexcept>
#include <sys/stat.h>
#include "Pomme.h"
#include "PommeInit.h"
#include "PommeGraphics.h"

#ifdef _WIN32
#include <direct.h>
#include <process.h>
#define mkdir(path, mode) _mkdir(path)
#else
#include <unistd.h>
#endif

// stb_image_write for cross-platform PNG generation.
// Keep third-party deprecation noise scoped to this include so strict warning gates
// still apply to the rest of the codebase.
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#elif defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#endif
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../../../lib/stb_image_write.h"
#if defined(__clang__)
#pragma clang diagnostic pop
#elif defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

namespace PommeTest {

static bool g_pommeInited = false;
static std::string g_tempTestProcessDir;
static bool g_tempCleanupRegistered = false;

static void be16(std::vector<uint8_t>& out, uint16_t v){ out.push_back((v>>8)&0xFF); out.push_back(v&0xFF);} 
static void be32(std::vector<uint8_t>& out, uint32_t v){ out.push_back((v>>24)&0xFF); out.push_back((v>>16)&0xFF); out.push_back((v>>8)&0xFF); out.push_back(v&0xFF);} 

static void CleanupProcessTempDir() {
    if (g_tempTestProcessDir.empty()) {
        return;
    }
    std::error_code ec;
    std::filesystem::remove_all(g_tempTestProcessDir, ec);
}

static void RegisterProcessTempDirCleanup(const std::string& path) {
    g_tempTestProcessDir = path;
    if (!g_tempCleanupRegistered) {
        std::atexit(CleanupProcessTempDir);
        g_tempCleanupRegistered = true;
    }
}

static void PruneStaleTemporaryTestDirs(const std::filesystem::path& baseDir) {
    std::error_code ec;
    if (!std::filesystem::exists(baseDir, ec) || ec) {
        return;
    }

    const auto now = std::filesystem::file_time_type::clock::now();
    const auto maxAge = std::chrono::hours(24 * 7);
    for (const auto& entry : std::filesystem::directory_iterator(
             baseDir,
             std::filesystem::directory_options::skip_permission_denied,
             ec)) {
        if (ec) {
            ec.clear();
            continue;
        }

        if (!entry.is_directory(ec)) {
            ec.clear();
            continue;
        }

        const std::string name = entry.path().filename().string();
        const bool isKnownTempPrefix =
            name.rfind("debug-", 0) == 0 ||
            name.rfind("release-", 0) == 0 ||
            name.rfind("asan-", 0) == 0;
        if (!isKnownTempPrefix) {
            continue;
        }

        const auto lastWrite = entry.last_write_time(ec);
        if (ec) {
            ec.clear();
            continue;
        }

        if (now - lastWrite > maxAge) {
            std::filesystem::remove_all(entry.path(), ec);
            ec.clear();
        }
    }
}

bool EnsurePommeInit() {
    if (!g_pommeInited) {
        // Headless CI and sandboxed local runs may not expose a usable playback
        // device even on macOS. Force SDL's dummy backend for tests unless the
        // caller has explicitly selected something else.
#if defined(__linux__) || defined(__APPLE__)
        if (!std::getenv("SDL_AUDIODRIVER")) {
            setenv("SDL_AUDIODRIVER", "dummy", 0);
        }
#endif
        Pomme::Init();
        g_pommeInited = true;
        return true;
    }
    return false;
}

bool GenerateMinimalPlanarPICT(const std::string& path, int w, int h) {
    try {
        std::vector<uint8_t> bytes;
        bytes.reserve(1024);
        // picture size (unused)
        be16(bytes, 0);
        // canvas rect: top,left,bottom,right
        be16(bytes, 0); be16(bytes, 0); be16(bytes, (uint16_t)h); be16(bytes, (uint16_t)w);
        // Version 2 header: 0x0011, 0x02, 0xFF
        be16(bytes, 0x0011); bytes.push_back(0x02); bytes.push_back(0xFF);
        // Opcode: DirectBitsRect (0x009A)
        be16(bytes, 0x009A);
        // DirectBitsRect requires 4 bytes of "junk" data after opcode (critical!)
        be32(bytes, 0x00000000);
        // rowBytes with MSB set to indicate PixMap; planar needs rowbytes = w * planes (3)
        uint16_t rowbytes = (uint16_t)(w * 3);
        be16(bytes, (uint16_t)(rowbytes | 0x8000));
        // bounds rect (for the PixMap structure itself - this was the missing field!)
        be16(bytes, 0); be16(bytes, 0); be16(bytes, (uint16_t)h); be16(bytes, (uint16_t)w);
        // PixMap fields
        be16(bytes, 0x0000);                // pmVersion
        be16(bytes, 0x0004);                // packType = 4 (planar)
        be32(bytes, 0x00000000);            // packSize
        be32(bytes, 0x00480000);            // hRes (72 dpi)
        be32(bytes, 0x00480000);            // vRes (72 dpi)
        be16(bytes, 0x0010);                // pixelType (direct)
        be16(bytes, 24);                    // pixelSize (24-bit)
        be16(bytes, 3);                     // cmpCount (R,G,B)
        be16(bytes, 8);                     // cmpSize (8-bit)
        be32(bytes, (uint32_t)w);           // planeBytes (bytes per component row)
        be32(bytes, 0x00000000);            // pmTable (None)
        be32(bytes, 0x00000000);            // skip 4 (as per reader)
        // srcRect and dstRect
        be16(bytes, 0); be16(bytes, 0); be16(bytes, (uint16_t)h); be16(bytes, (uint16_t)w);
        be16(bytes, 0); be16(bytes, 0); be16(bytes, (uint16_t)h); be16(bytes, (uint16_t)w);
        // mode (transfer mode)
        be16(bytes, 0x0000);
        // PROPER PackBits rows: Encode pixel data using PackBits compression
        for (int y = 0; y < h; y++) {
            // Generate rowbytes of pixel data first: R plane, G plane, B plane
            std::vector<uint8_t> rowData;
            for (int x = 0; x < w; x++) rowData.push_back((uint8_t)((x * 255) / (w ? w : 1)));  // R plane
            for (int x = 0; x < w; x++) rowData.push_back((uint8_t)((y * 255) / (h ? h : 1)));  // G plane
            for (int x = 0; x < w; x++) rowData.push_back(0);  // B plane
            
            // Encode using PackBits - use literal encoding since data has gradients
            std::vector<uint8_t> packedData;
            
            size_t pos = 0;
            while (pos < rowData.size()) {
                // Determine how many bytes to encode as literal (max 128 at a time)
                size_t remaining = rowData.size() - pos;
                size_t chunkSize = std::min(remaining, (size_t)128);
                
                // PackBits literal flag: (length - 1) for literal runs
                packedData.push_back((uint8_t)(chunkSize - 1));
                
                // Add the literal data
                for (size_t i = 0; i < chunkSize; i++) {
                    packedData.push_back(rowData[pos + i]);
                }
                
                pos += chunkSize;
            }
            
            // Write packed row byte count
            bytes.push_back((uint8_t)packedData.size());
            
            // Write the properly encoded PackBits data
            for (uint8_t byte : packedData) {
                bytes.push_back(byte);
            }
        }
        // End of picture opcode 0x00FF (parser performs its own alignment before reading opcodes)
        be16(bytes, 0x00FF);
        // Write to disk
        std::ofstream out(path, std::ios::binary | std::ios::trunc);
        if (!out.is_open()) return false;
        out.write(reinterpret_cast<const char*>(bytes.data()), (std::streamsize)bytes.size());
        return true;
    } catch (...) {
        return false;
    }
}

bool InspectPlanarPICTHeader(const std::string& path, PICTPixmapInfo& out) {
    try {
        std::ifstream f(path, std::ios::binary);
        if (!f.is_open()) return false;
        auto rd8 = [&](uint8_t& v){ int c = f.get(); if (c==EOF) return false; v=(uint8_t)c; return true; };
        auto rd16 = [&](uint16_t& v){ uint8_t a,b; if(!rd8(a)||!rd8(b)) return false; v=(uint16_t)((a<<8)|b); return true; };
        auto rd32 = [&](uint32_t& v){ uint8_t a,b,c,d; if(!rd8(a)||!rd8(b)||!rd8(c)||!rd8(d)) return false; v=((uint32_t)a<<24)|((uint32_t)b<<16)|((uint32_t)c<<8)|d; return true; };
        uint16_t u16;
        // skip size
        if (!rd16(u16)) return false;
        // skip rect (8 bytes)
        for(int i=0;i<4;i++){ if(!rd16(u16)) return false; }
        // version opcode 0x0011
        if (!rd16(u16)) return false; if (u16!=0x0011) return false;
        uint8_t v8; if(!rd8(v8)) return false; if(v8!=0x02) return false; if(!rd8(v8)) return false; if(v8!=0xFF) return false;
        // opcode
        if (!rd16(u16)) return false; // expect 0x009A DirectBitsRect
        // DirectBitsRect has 4 bytes of junk data after opcode (per PICT spec)
        uint32_t junk; if (!rd32(junk)) return false;
        // rowbytes
        if (!rd16(u16)) return false; // has MSB set
        // frame rect again (8 bytes)
        for(int i=0;i<4;i++){ if(!rd16(u16)) return false; }
        // pmVersion
        if (!rd16(u16)) return false;
        // packType
        if (!rd16(out.packType)) return false;
        uint32_t u32; if(!rd32(u32)) return false; // packSize
        if(!rd32(u32)) return false; // hRes
        if(!rd32(u32)) return false; // vRes
        uint16_t pixelType; if(!rd16(pixelType)) return false;
        if (!rd16(out.pixelSize)) return false;
        if (!rd16(out.componentCount)) return false;
        if (!rd16(out.componentSize)) return false;
        return true;
    } catch(...) {
        return false;
    }
}

bool CopyFile(const std::string& src, const std::string& dst) {
    std::ifstream in(src, std::ios::binary);
    if (!in.is_open()) return false;
    std::ofstream out(dst, std::ios::binary | std::ios::trunc);
    if (!out.is_open()) return false;
    out << in.rdbuf();
    return true;
}

std::vector<uint8_t> LoadBinaryFile(const std::string& filename) {
    std::ifstream file(filename, std::ios::binary);
    if (!file.is_open()) {
        throw std::runtime_error("Failed to open test file: " + filename);
    }
    
    // Get file size
    file.seekg(0, std::ios::end);
    size_t size = file.tellg();
    file.seekg(0, std::ios::beg);
    
    // Read entire file
    std::vector<uint8_t> data(size);
    file.read(reinterpret_cast<char*>(data.data()), size);
    
    return data;
}

bool FileExists(const std::string& path) {
    return std::filesystem::exists(path);
}

std::string GetTestDataPath(const std::string& filename) {
    if (filename.rfind("reference_outputs/", 0) == 0) {
        return std::string(POMME_REFERENCE_DATA_DIR) + "/" + filename;
    }
    return std::string(POMME_TEST_DATA_DIR) + "/" + filename;
}

std::string GetTemporaryTestDataPath(const std::string& filename) {
    static const std::string tempRoot = []() {
        const std::string baseDir = std::string(POMME_TEST_DATA_DIR) + "/temporary";
        PruneStaleTemporaryTestDirs(std::filesystem::path(baseDir));

#if defined(__SANITIZE_ADDRESS__)
        const char* buildVariant = "asan";
#elif defined(__has_feature)
#if __has_feature(address_sanitizer)
        const char* buildVariant = "asan";
#elif defined(NDEBUG)
        const char* buildVariant = "release";
#else
        const char* buildVariant = "debug";
#endif
#elif defined(NDEBUG)
        const char* buildVariant = "release";
#else
        const char* buildVariant = "debug";
#endif
#ifdef _WIN32
        const int pid = _getpid();
#else
        const int pid = static_cast<int>(getpid());
#endif

        const std::string scopedDir = baseDir + "/" + buildVariant + "-" + std::to_string(pid);
        std::error_code ec;
        std::filesystem::create_directories(scopedDir, ec);
        if (!ec) {
            RegisterProcessTempDirCleanup(scopedDir);
            return scopedDir;
        }

        ec.clear();
        std::filesystem::create_directories(baseDir, ec);
        return baseDir;
    }();

    return tempRoot + "/" + filename;
}

bool ValidatePixmapDimensions(const Pomme::Graphics::ARGBPixmap& pixmap, int expectedWidth, int expectedHeight) {
    return pixmap.width == expectedWidth && 
           pixmap.height == expectedHeight &&
           pixmap.data.size() == static_cast<size_t>(expectedWidth * expectedHeight * 4);
}

bool ValidatePixmapMemory(Pomme::Graphics::ARGBPixmap& pixmap) {
    // Basic memory validation
    if (pixmap.width <= 0 || pixmap.height <= 0) return false;
    if (pixmap.data.empty()) return false;
    if (pixmap.data.size() != static_cast<size_t>(pixmap.width * pixmap.height * 4)) return false;
    
    // Verify GetPtr works for corner pixels
    try {
        auto* topLeft = pixmap.GetPtr(0, 0);
        auto* bottomRight = pixmap.GetPtr(pixmap.width - 1, pixmap.height - 1);
        
        if (!topLeft || !bottomRight) return false;
        
        // Verify pointers are within expected range
        uintptr_t dataStart = reinterpret_cast<uintptr_t>(pixmap.data.data());
        uintptr_t dataEnd = dataStart + pixmap.data.size();
        
        uintptr_t topLeftAddr = reinterpret_cast<uintptr_t>(topLeft);
        uintptr_t bottomRightAddr = reinterpret_cast<uintptr_t>(bottomRight);
        
        return (topLeftAddr >= dataStart && topLeftAddr < dataEnd &&
                bottomRightAddr >= dataStart && bottomRightAddr < dataEnd);
                
    } catch (...) {
        return false;
    }
}

void DumpPixmapInfo(Pomme::Graphics::ARGBPixmap& pixmap) {
    std::cout << "ARGBPixmap Info:\n";
    std::cout << "  Dimensions: " << pixmap.width << "x" << pixmap.height << "\n";
    std::cout << "  Data size: " << pixmap.data.size() << " bytes\n";
    std::cout << "  Expected size: " << (pixmap.width * pixmap.height * 4) << " bytes\n";
    
    if (pixmap.width > 0 && pixmap.height > 0) {
        // Show first few pixels
        std::cout << "  First pixel (0,0): ";
        auto* pixel = pixmap.GetPtr(0, 0);
        if (pixel) {
            uint8_t* bytes = reinterpret_cast<uint8_t*>(pixel);
            printf("0x%02X%02X%02X%02X", bytes[0], bytes[1], bytes[2], bytes[3]);
        }
        std::cout << "\n";
    }
}

uint32_t CreateTestPixel(uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    #if POMME_TEST_BIG_ENDIAN
        return (a << 24) | (r << 16) | (g << 8) | b;  // ARGB
    #else
        return (a << 24) | (r << 16) | (g << 8) | b;  // Same format, endianness handled in storage
    #endif
}

void ValidateEndianness(Pomme::Graphics::ARGBPixmap& pixmap, int x, int y, 
                       uint8_t expectedR, uint8_t expectedG, uint8_t expectedB, uint8_t expectedA) {
    auto* pixel = pixmap.GetPtr(x, y);
    REQUIRE(pixel != nullptr);
    
    uint8_t* bytes = reinterpret_cast<uint8_t*>(pixel);
    
    // Extract bytes and verify they match expected values based on platform endianness
    // This matches the conditional pattern used in PICT.cpp
    
    #if POMME_TEST_BIG_ENDIAN
        REQUIRE(bytes[0] == expectedA);  // Alpha first (ARGB)
        REQUIRE(bytes[1] == expectedR);  // Red
        REQUIRE(bytes[2] == expectedG);  // Green
        REQUIRE(bytes[3] == expectedB);  // Blue
    #else
        // Little-endian: should match PICT.cpp BGRA pattern
        REQUIRE(bytes[0] == expectedB);  // Blue first (BGRA)
        REQUIRE(bytes[1] == expectedG);  // Green
        REQUIRE(bytes[2] == expectedR);  // Red
        REQUIRE(bytes[3] == expectedA);  // Alpha
    #endif
}

PerformanceComparison ComparePerformance(
    const std::string& description,
    std::function<void()> baselineFunction,
    std::function<void()> optimizedFunction,
    int iterations) {
    
    PerformanceComparison result;
    result.description = description;
    
    // Warm up
    baselineFunction();
    optimizedFunction();
    
    // Measure baseline
    PerformanceTimer timer;
    timer.Start();
    for (int i = 0; i < iterations; i++) {
        baselineFunction();
    }
    result.baselineMs = timer.ElapsedMs() / iterations;
    
    // Measure optimized
    timer.Start();
    for (int i = 0; i < iterations; i++) {
        optimizedFunction();
    }
    result.optimizedMs = timer.ElapsedMs() / iterations;
    
    result.speedupFactor = result.baselineMs / result.optimizedMs;
    
    return result;
}

// Helper to write PNG using stb_image_write (cross-platform, no dependencies)
static bool WritePNG(const std::string& path, int width, int height, const uint8_t* rgbaData) {
// stb_image_write expects RGBA byte order, but ARGBPixmap is platform-specific
// We need to convert from ARGBPixmap format to standard RGBA

std::vector<uint8_t> rgbaConverted(width * height * 4);

for (int i = 0; i < width * height; i++) {
    uint32_t pixel;
    memcpy(&pixel, &rgbaData[i * 4], 4);
    
    // Extract ARGB components (platform-independent via bit shifts)
    uint8_t a = (pixel >> 24) & 0xFF;
    uint8_t r = (pixel >> 16) & 0xFF;
    uint8_t g = (pixel >> 8) & 0xFF;
    uint8_t b = pixel & 0xFF;
    
    // Write as RGBA for PNG
    rgbaConverted[i * 4 + 0] = r;
    rgbaConverted[i * 4 + 1] = g;
    rgbaConverted[i * 4 + 2] = b;
    rgbaConverted[i * 4 + 3] = a;
}

return stbi_write_png(path.c_str(), width, height, 4, rgbaConverted.data(), width * 4) != 0;
}

void SaveMismatchPNG(const Pomme::Graphics::ARGBPixmap& actual, const std::vector<uint8_t>& expected, 
                 const std::string& testName, int imageId) {
// Create mismatch directory in test_data
std::string mismatchDir = std::string(POMME_TEST_DATA_DIR) + "/mismatch";
mkdir(mismatchDir.c_str(), 0755);

// Generate filename: testname_imageID
std::string sanitizedTestName = testName;
std::replace(sanitizedTestName.begin(), sanitizedTestName.end(), ' ', '_');
std::replace(sanitizedTestName.begin(), sanitizedTestName.end(), '/', '_');
std::replace(sanitizedTestName.begin(), sanitizedTestName.end(), '>', '_');

std::string baseName = sanitizedTestName + "_" + std::to_string(imageId);

// Save actual PNG using stb_image_write (cross-platform)
std::string actualPngPath = mismatchDir + "/" + baseName + "_actual.png";
bool actualSuccess = WritePNG(actualPngPath, actual.width, actual.height, actual.data.data());

// Save expected PNG
std::string expectedPngPath = mismatchDir + "/" + baseName + "_expected.png";
bool expectedSuccess = WritePNG(expectedPngPath, actual.width, actual.height, expected.data());

if (actualSuccess && expectedSuccess) {
        std::cout << "\n[MISMATCH] Saved actual PNG: " << actualPngPath << "\n";
        std::cout << "[MISMATCH] Saved expected PNG: " << expectedPngPath << "\n";
    } else {
        // Fallback: save as RGBA
        std::string actualRgbaPath = mismatchDir + "/" + baseName + "_actual.rgba";
        std::string expectedRgbaPath = mismatchDir + "/" + baseName + "_expected.rgba";
        
        std::ofstream actualRgba(actualRgbaPath, std::ios::binary);
        actualRgba.write(reinterpret_cast<const char*>(actual.data.data()), actual.data.size());
        
        std::ofstream expectedRgba(expectedRgbaPath, std::ios::binary);
        expectedRgba.write(reinterpret_cast<const char*>(expected.data()), expected.size());
        
        std::cout << "\n[MISMATCH] PNG write failed - saved RGBA files instead\n";
        std::cout << "[MISMATCH] Actual: " << actualRgbaPath << "\n";
        std::cout << "[MISMATCH] Expected: " << expectedRgbaPath << "\n";
    }
}

bool ValidateReference(const Pomme::Graphics::ARGBPixmap& pixmap,
                                  const std::string& refName,
                                  const std::string& testName) {
    std::string refPath = GetTestDataPath("reference_outputs/" + refName + ".rgba");
    
    size_t expectedBytes = static_cast<size_t>(pixmap.width) * pixmap.height * 4;
    
    if (FileExists(refPath)) {
        // Reference exists - validate pixel-perfect
        std::vector<uint8_t> expected;
        std::ifstream ref(refPath, std::ios::binary);
        expected.assign(std::istreambuf_iterator<char>(ref), std::istreambuf_iterator<char>());
        
        if (expected.size() != expectedBytes) {
            FAIL("Reference size mismatch for " << refName << ": expected " << expectedBytes << " got " << expected.size());
        }
        
        // Byte-by-byte comparison
        for (size_t i = 0; i < expectedBytes; i++) {
            if (pixmap.data[i] != expected[i]) {
                SaveMismatchPNG(pixmap, expected, testName, 0);
                FAIL("Pixel mismatch in " << refName << " at byte " << i 
                     << " got=" << (int)pixmap.data[i] << " exp=" << (int)expected[i]);
            }
        }
        
        return true;  // Validation passed
    } else {
        throw std::runtime_error("Missing required pixel reference: " + refPath);
    }
}

} // namespace PommeTest
