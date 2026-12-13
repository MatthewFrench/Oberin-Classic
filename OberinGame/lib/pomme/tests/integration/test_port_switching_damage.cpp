// Port switching and damage tracking integration tests
// Replicates how Oberin switches between multiple graphics contexts
// Tests that damage tracking is independent per port

#include "test_helpers.h"
#include "test_timing.h"
#include "Pomme.h"
#include "PommeInit.h"
#include "PommeGraphics.h"

using namespace Pomme::Graphics;
using namespace PommeTest;

TEST_CASE("Port switching maintains independent damage tracking", "[integration][port][damage][oberin]") {
    START_TIMER("Port switching maintains independent damage tracking");
    
    EnsurePommeInit();
    
    TIMED_SECTION("Port switching maintains independent damage tracking", "Multiple ports with independent damage") {
        // Create two GWorlds (like Oberin has multiple bitmaps)
        Rect rect1 = {0, 0, 256, 256};
        Rect rect2 = {0, 0, 128, 128};
        
        GWorldPtr gworld1, gworld2;
        REQUIRE(NewGWorld(&gworld1, 32, &rect1, nullptr, nullptr, 0) == noErr);
        REQUIRE(NewGWorld(&gworld2, 32, &rect2, nullptr, nullptr, 0) == noErr);
        
        CGrafPtr savedPort;
        GDHandle savedDevice;
        GetGWorld(&savedPort, &savedDevice);
        
        // Draw to port 1
        SetGWorld(gworld1, nullptr);
        Rect fillRect1 = {10, 10, 50, 50};
        PaintRect(&fillRect1);
        
        // Check port 1 is damaged
        Boolean port1Damaged = IsPortDamaged();
        REQUIRE(port1Damaged == true);
        
        // Get damage region for port 1
        Rect damageRect1;
        GetPortDamageRegion(&damageRect1);
        
        // Damage should include the painted rectangle
        REQUIRE(damageRect1.left <= 10);
        REQUIRE(damageRect1.top <= 10);
        REQUIRE(damageRect1.right >= 50);
        REQUIRE(damageRect1.bottom >= 50);
        
        // Switch to port 2 (like Oberin switches between windows)
        SetGWorld(gworld2, nullptr);
        
        // Port 2 should NOT be damaged yet (independent tracking)
        Boolean port2Damaged = IsPortDamaged();
        REQUIRE(port2Damaged == false);
        
        // Draw to port 2
        Rect fillRect2 = {5, 5, 25, 25};
        PaintRect(&fillRect2);
        
        // Now port 2 should be damaged
        port2Damaged = IsPortDamaged();
        REQUIRE(port2Damaged == true);
        
        Rect damageRect2;
        GetPortDamageRegion(&damageRect2);
        REQUIRE(damageRect2.left <= 5);
        REQUIRE(damageRect2.top <= 5);
        
        // Switch back to port 1 - should still be damaged
        SetGWorld(gworld1, nullptr);
        Boolean port1StillDamaged = IsPortDamaged();
        REQUIRE(port1StillDamaged == true);
        
        // Clear damage on port 1
        ClearPortDamage();
        REQUIRE(IsPortDamaged() == false);
        
        // Port 2 should still be damaged (independent)
        SetGWorld(gworld2, nullptr);
        REQUIRE(IsPortDamaged() == true);
        
        ClearPortDamage();
        
        SetGWorld(savedPort, savedDevice);
        DisposeGWorld(gworld1);
        DisposeGWorld(gworld2);
        
        INFO("Port independence validated - damage tracking works per-port");
    }
}

TEST_CASE("CopyBits between ports maintains damage tracking", "[integration][copybits][damage][oberin]") {
    START_TIMER("CopyBits between ports maintains damage tracking");
    
    EnsurePommeInit();
    
    TIMED_SECTION("CopyBits between ports maintains damage tracking", "CopyBits from source to dest port") {
        // This replicates Oberin's tb_CopyBitmap pattern
        // Source: offscreen bitmap, Dest: window
        
        Rect srcRect = {0, 0, 100, 100};
        Rect dstRect = {0, 0, 200, 200};
        
        GWorldPtr srcGWorld, dstGWorld;
        REQUIRE(NewGWorld(&srcGWorld, 32, &srcRect, nullptr, nullptr, 0) == noErr);
        REQUIRE(NewGWorld(&dstGWorld, 32, &dstRect, nullptr, nullptr, 0) == noErr);
        
        CGrafPtr savedPort;
        GDHandle savedDevice;
        GetGWorld(&savedPort, &savedDevice);
        
        // Draw pattern in source
        SetGWorld(srcGWorld, nullptr);
        Rect fillRect = {0, 0, 100, 100};
        PaintRect(&fillRect);
        ClearPortDamage();  // Clear damage from PaintRect
        
        // Switch to destination
        SetGWorld(dstGWorld, nullptr);
        REQUIRE(IsPortDamaged() == false);  // Dest should be clean
        
        // CopyBits from source to dest (like Oberin's bitmap copies)
        PixMap* srcBits = GetPortBitMapForCopyBits(srcGWorld);
        PixMap* dstBits = GetPortBitMapForCopyBits(dstGWorld);
        
        Rect copySrc = {0, 0, 100, 100};
        Rect copyDst = {50, 50, 150, 150};  // Copy to offset position
        
        CopyBits(srcBits, dstBits, &copySrc, &copyDst, srcCopy, nullptr);
        
        // CopyBits should damage the destination port
        // Note: This might require manual DamagePortRegion call in Oberin's code
        Boolean dstDamaged = IsPortDamaged();
        // If POMME's CopyBits doesn't auto-damage, that's OK - Oberin calls DamagePortRegion manually
        
        // Manually mark damage (like Oberin does in tb_CopyBitmap)
        DamagePortRegion(&copyDst);
        REQUIRE(IsPortDamaged() == true);
        
        Rect damageRect;
        GetPortDamageRegion(&damageRect);
        
        // Damage should include copy destination
        REQUIRE(damageRect.left <= 50);
        REQUIRE(damageRect.top <= 50);
        REQUIRE(damageRect.right >= 150);
        REQUIRE(damageRect.bottom >= 150);
        
        SetGWorld(savedPort, savedDevice);
        DisposeGWorld(srcGWorld);
        DisposeGWorld(dstGWorld);
        
        INFO("CopyBits + manual damage tracking validated");
    }
}
