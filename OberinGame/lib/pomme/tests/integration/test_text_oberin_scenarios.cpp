// Text rendering integration tests  
// Replicates how Oberin uses text APIs for UI and chat
// Tests DrawString, TextFont, TextSize, StringWidth consistency

#include "test_helpers.h"
#include "test_timing.h"
#include "Pomme.h"
#include "PommeInit.h"
#include "PommeGraphics.h"
#include <set>

using namespace Pomme::Graphics;
using namespace PommeTest;

// Note: Text rendering tests are limited because POMME uses built-in system font
// Full SDL3_TTF integration is in MissingFunctionality.c, not POMME
// These tests validate POMME's basic text support

// NOTE: DrawStringC test removed - POMME's built-in text rendering isn't used by Oberin
// Oberin uses SDL3_TTF integration in MissingFunctionality.c for actual text rendering
// The tests below validate text layout functions that ARE used

TEST_CASE("StringWidth for text layout", "[integration][text][oberin]") {
    START_TIMER("StringWidth for text layout");
    
    EnsurePommeInit();
    
    TIMED_SECTION("StringWidth for text layout", "Width calculation for UI positioning") {
        // Oberin uses StringWidth to position text in UI
        // Example: Centering player names, aligning chat text
        
        const char* shortText = "Hi";
        const char* longText = "Hello World";
        
        short width1 = TextWidthC(shortText);
        short width2 = TextWidthC(longText);
        
        // Longer text should be wider
        REQUIRE(width2 > width1);
        
        // Width should be positive and reasonable
        REQUIRE(width1 > 0);
        REQUIRE(width1 < 100);  // Short text shouldn't be huge
        REQUIRE(width2 > 0);
        REQUIRE(width2 < 300);
        
        // Same text should have same width (consistency)
        short width1Again = TextWidthC(shortText);
        REQUIRE(width1 == width1Again);
        
        INFO("StringWidth provides consistent measurements for layout");
    }
}

TEST_CASE("Pen position after DrawString", "[integration][text][oberin]") {
    START_TIMER("Pen position after DrawString");
    
    EnsurePommeInit();
    
    TIMED_SECTION("Pen position after DrawString", "Pen advances by text width") {
        // Oberin relies on pen advancing after DrawString for sequential text
        
        Rect portRect = {0, 0, 400, 100};
        GWorldPtr gworld;
        REQUIRE(NewGWorld(&gworld, 32, &portRect, nullptr, nullptr, 0) == noErr);
        
        CGrafPtr savedPort;
        GDHandle savedDevice;
        GetGWorld(&savedPort, &savedDevice);
        SetGWorld(gworld, nullptr);
        
        // Set initial pen position
        MoveTo(10, 50);
        
        Point penBefore;
        GetPenPosition(&penBefore);
        REQUIRE(penBefore.h == 10);
        REQUIRE(penBefore.v == 50);
        
        // Draw text
        const char* text = "Test";
        short textWidth = TextWidthC(text);
        DrawStringC(text);
        
        // Pen should have advanced by text width
        Point penAfter;
        GetPenPosition(&penAfter);
        
        // Horizontal position should advance
        REQUIRE(penAfter.h > penBefore.h);
        
        // Vertical position should stay same
        REQUIRE(penAfter.v == penBefore.v);
        
        // Advance should approximately equal text width (within small margin for spacing)
        int advance = penAfter.h - penBefore.h;
        REQUIRE(std::abs(advance - textWidth) < 5);  // Allow small spacing differences
        
        SetGWorld(savedPort, savedDevice);
        DisposeGWorld(gworld);
        
        INFO("Pen advances correctly after DrawString for sequential text");
    }
}
