// Multi-resource file management integration tests
// Replicates how Oberin manages multiple open resource files
// Tests FSpOpenResFile, GetResource, CloseResFile, resource file switching

#include "test_helpers.h"
#include "test_timing.h"
#include "Pomme.h"
#include "PommeInit.h"
#include "PommeFiles.h"
#include "PommeGraphics.h"

using namespace Pomme::Graphics;
using namespace PommeTest;

TEST_CASE("Multiple resource files open simultaneously", "[integration][resource][oberin]") {
    START_TIMER("Multiple resource files open simultaneously");
    
    EnsurePommeInit();
    
    TIMED_SECTION("Multiple resource files open simultaneously", "General.pxt + OberinClient.pxt like Shell.c") {
        // Oberin opens multiple resource files in Shell.c:
        // - General.pxt (graphics)
        // - Emblems.pxt (guild emblems)
        // - OberinClient.rsrc (additional resources)
        // - Sounds.sds (audio)
        // - OberinServer.rsrc (server resources)
        
        const std::string generalPath = GetTestDataPath("resources/General.pxt");
        const std::string clientPath = GetTestDataPath("resources/OberinClient.pxt");
        
        REQUIRE(FileExists(generalPath));
        
        // Open General.pxt
        FSSpec generalSpec = Pomme::Files::HostPathToFSSpec(generalPath);
        short generalRefNum = FSpOpenResFile(&generalSpec, fsRdPerm);
        REQUIRE(generalRefNum > 0);
        
        INFO("Opened General.pxt with refNum: " << generalRefNum);
        
        // If OberinClient.pxt exists, open it too
        short clientRefNum = -1;
        if (FileExists(clientPath)) {
            FSSpec clientSpec = Pomme::Files::HostPathToFSSpec(clientPath);
            clientRefNum = FSpOpenResFile(&clientSpec, fsRdPerm);
            REQUIRE(clientRefNum > 0);
            INFO("Opened OberinClient.pxt with refNum: " << clientRefNum);
        }
        
        // Load resources from General.pxt
        // Picture 128 should exist in General.pxt
        UseResFile(generalRefNum);
        PicHandle pic128 = GetPicture(128);
        REQUIRE(pic128 != nullptr);
        
        // If client file open, try loading from it
        if (clientRefNum > 0) {
            UseResFile(clientRefNum);
            // Try loading a client-specific resource (minimap images 2230-2264)
            PicHandle picClient = GetPicture(2230);
            // May or may not exist depending on what's in OberinClient.pxt
            if (picClient) {
                INFO("Successfully loaded Picture 2230 from OberinClient.pxt");
                DisposeHandle((Handle)picClient);
            }
        }
        
        // Switch back to General.pxt and load another resource
        UseResFile(generalRefNum);
        PicHandle pic240 = GetPicture(240);
        if (pic240) {
            INFO("Successfully loaded Picture 240 from General.pxt");
            DisposeHandle((Handle)pic240);
        }
        
        // Clean up resources
        DisposeHandle((Handle)pic128);
        
        // Close resource files (like Oberin does in sh_CloseResFiles)
        if (clientRefNum > 0) {
            CloseResFile(clientRefNum);
        }
        CloseResFile(generalRefNum);
        
        INFO("Multi-resource file management validated");
    }
}

TEST_CASE("Resource handle validity across file operations", "[integration][resource][oberin]") {
    START_TIMER("Resource handle validity across file operations");
    
    EnsurePommeInit();
    
    TIMED_SECTION("Resource handle validity across file operations", "Handle lifetime after CloseResFile") {
        const std::string generalPath = GetTestDataPath("resources/General.pxt");
        REQUIRE(FileExists(generalPath));
        
        FSSpec generalSpec = Pomme::Files::HostPathToFSSpec(generalPath);
        short refNum = FSpOpenResFile(&generalSpec, fsRdPerm);
        REQUIRE(refNum > 0);
        
        // Load a picture
        PicHandle pic = GetPicture(128);
        REQUIRE(pic != nullptr);
        
        Picture* picPtr = *pic;
        int width = picPtr->picFrame.right - picPtr->picFrame.left;
        int height = picPtr->picFrame.bottom - picPtr->picFrame.top;
        
        REQUIRE(width > 0);
        REQUIRE(height > 0);
        
        // Close resource file
        CloseResFile(refNum);
        
        // Picture handle should still be valid (POMME copies data)
        // This is important - Oberin keeps pictures after closing files
        Picture* picPtrAfterClose = *pic;
        REQUIRE(picPtrAfterClose != nullptr);
        
        int widthAfter = picPtrAfterClose->picFrame.right - picPtrAfterClose->picFrame.left;
        int heightAfter = picPtrAfterClose->picFrame.bottom - picPtrAfterClose->picFrame.top;
        
        REQUIRE(widthAfter == width);
        REQUIRE(heightAfter == height);
        
        // Should still be able to use the picture
        Rect drawRect = {0, 0, static_cast<SInt16>(height), static_cast<SInt16>(width)};
        GWorldPtr gworld;
        REQUIRE(NewGWorld(&gworld, 32, &drawRect, nullptr, nullptr, 0) == noErr);
        
        CGrafPtr savedPort;
        GDHandle savedDevice;
        GetGWorld(&savedPort, &savedDevice);
        SetGWorld(gworld, nullptr);
        
        // DrawPicture should still work with handle from closed resource file
        DrawPicture(pic, &drawRect);
        
        SetGWorld(savedPort, savedDevice);
        DisposeGWorld(gworld);
        DisposeHandle((Handle)pic);
        
        INFO("Picture handles remain valid after CloseResFile");
    }
}

TEST_CASE("GetResource with multiple open files", "[integration][resource][oberin]") {
    START_TIMER("GetResource with multiple open files");
    
    EnsurePommeInit();
    
    TIMED_SECTION("GetResource with multiple open files", "Resource resolution from correct file") {
        // Test that GetResource finds resources in the current resource file
        // This is how Oberin loads different graphics from different .pxt files
        
        const std::string generalPath = GetTestDataPath("resources/General.pxt");
        if (!FileExists(generalPath)) {
            SKIP("General.pxt not available");
        }
        
        FSSpec spec = Pomme::Files::HostPathToFSSpec(generalPath);
        short refNum = FSpOpenResFile(&spec, fsRdPerm);
        REQUIRE(refNum > 0);
        
        // Make this the current resource file
        UseResFile(refNum);
        
        // Load a PICT resource using GetResource (lower-level than GetPicture)
        Handle rawHandle = GetResource('PICT', 128);
        REQUIRE(rawHandle != nullptr);
        
        // Verify it's a valid handle with data
        Size handleSize = GetHandleSize(rawHandle);
        REQUIRE(handleSize > 0);
        
        INFO("GetResource retrieved " << handleSize << " bytes for PICT 128");
        
        ReleaseResource(rawHandle);
        CloseResFile(refNum);
        
        INFO("GetResource validated for resource loading");
    }
}
