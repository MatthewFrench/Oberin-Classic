#include <catch2/catch_test_macros.hpp>

extern "C" {
#include "CreatureRenderPlanner.h"
}

namespace
{
constexpr uint16_t kCreatureTypeHuman = 1;
constexpr uint16_t kCreatureTypeGiantRat = 22;

CreatureRenderRect MakeRect(int left, int top, int right, int bottom)
{
    CreatureRenderRect rect{};
    rect.left = left;
    rect.top = top;
    rect.right = right;
    rect.bottom = bottom;
    return rect;
}

CreatureRenderColour MakeColour(int red, int green, int blue)
{
    CreatureRenderColour colour{};
    colour.red = red;
    colour.green = green;
    colour.blue = blue;
    return colour;
}

CreatureRenderHealthbarSettings BuildSettings()
{
    CreatureRenderHealthbarSettings settings{};
    settings.healthTippingPoint = 5;

    settings.defaultHealthColour = MakeColour(1, 2, 3);
    settings.defaultDangerousHealthColour = MakeColour(4, 5, 6);
    settings.defaultFesteringHealthColour = MakeColour(7, 8, 9);
    settings.defaultPoisonedHealthColour = MakeColour(10, 11, 12);
    settings.defaultRegeneratingHealthColour = MakeColour(13, 14, 15);
    settings.defaultFesteringAndPoisonedHealthColour = MakeColour(16, 17, 18);
    settings.defaultStaminaColour = MakeColour(19, 20, 21);
    settings.defaultMagicPointsColour = MakeColour(22, 23, 24);

    settings.snowHealthColour = MakeColour(25, 26, 27);
    settings.snowDangerousHealthColour = MakeColour(28, 29, 30);
    settings.snowFesteringHealthColour = MakeColour(31, 32, 33);
    settings.snowPoisonedHealthColour = MakeColour(34, 35, 36);
    settings.snowRegeneratingHealthColour = MakeColour(37, 38, 39);
    settings.snowFesteringAndPoisonedHealthColour = MakeColour(40, 41, 42);
    settings.snowStaminaColour = MakeColour(43, 44, 45);
    settings.snowMagicPointsColour = MakeColour(46, 47, 48);

    settings.sandHealthColour = MakeColour(49, 50, 51);
    settings.sandDangerousHealthColour = MakeColour(52, 53, 54);
    settings.sandFesteringHealthColour = MakeColour(55, 56, 57);
    settings.sandPoisonedHealthColour = MakeColour(58, 59, 60);
    settings.sandRegeneratingHealthColour = MakeColour(61, 62, 63);
    settings.sandFesteringAndPoisonedHealthColour = MakeColour(64, 65, 66);
    settings.sandStaminaColour = MakeColour(67, 68, 69);
    settings.sandMagicPointsColour = MakeColour(70, 71, 72);

    return settings;
}
} // namespace

TEST_CASE("Nearby speech stacks within the viewport", "[unit][creature][render]")
{
    const auto view = MakeRect(0, 0, 512, 512);
    const auto first = MakeRect(136, 170, 260, 184);
    const auto second = MakeRect(152, 200, 276, 214);
    const auto third = MakeRect(216, 200, 340, 214);
    const CreatureRenderRect busy[] = {first, second};
    const auto placed = crp_PlaceSpeech(third, view, busy, 2);
    CHECK(placed.bottom < first.top);
    CHECK(placed.left == third.left);
    CHECK(placed.bottom - placed.top == third.bottom - third.top);
    CHECK(crp_PlaceSpeech(second, view, busy, 1).top == second.top);
    CHECK(crp_PlaceSpeech(MakeRect(300, 200, 420, 214), view, busy, 2).top == 200);

    const auto edge = MakeRect(30, 1, 95, 15);
    CHECK(crp_PlaceSpeech(edge, view, &edge, 1).top > edge.bottom);
    CHECK(crp_PlaceSpeech(edge, MakeRect(0, 0, 128, 16), &edge, 1).top == edge.top);
}

TEST_CASE("Healthbar colour resolution keeps legacy priority", "[unit][creature][render]")
{
    const CreatureRenderHealthbarSettings settings = BuildSettings();
    CreatureRenderColour colour{};

    REQUIRE(crp_ResolveHealthBarColour(
        3,
        1,
        1,
        1,
        kCreatureRenderTerrainDefault,
        &settings,
        &colour));
    CHECK(colour.red == settings.defaultDangerousHealthColour.red);

    REQUIRE(crp_ResolveHealthBarColour(
        8,
        1,
        1,
        0,
        kCreatureRenderTerrainDefault,
        &settings,
        &colour));
    CHECK(colour.red == settings.defaultFesteringAndPoisonedHealthColour.red);

    REQUIRE(crp_ResolveHealthBarColour(
        8,
        1,
        0,
        0,
        kCreatureRenderTerrainDefault,
        &settings,
        &colour));
    CHECK(colour.red == settings.defaultFesteringHealthColour.red);

    REQUIRE(crp_ResolveHealthBarColour(
        8,
        0,
        1,
        0,
        kCreatureRenderTerrainDefault,
        &settings,
        &colour));
    CHECK(colour.red == settings.defaultPoisonedHealthColour.red);

    REQUIRE(crp_ResolveHealthBarColour(
        8,
        0,
        0,
        1,
        kCreatureRenderTerrainDefault,
        &settings,
        &colour));
    CHECK(colour.red == settings.defaultRegeneratingHealthColour.red);
}

TEST_CASE("Terrain variants pick variant-specific colours", "[unit][creature][render]")
{
    const CreatureRenderHealthbarSettings settings = BuildSettings();
    CreatureRenderColour colour{};

    REQUIRE(crp_ResolveHealthBarColour(
        10,
        0,
        0,
        0,
        kCreatureRenderTerrainSand,
        &settings,
        &colour));
    CHECK(colour.red == settings.sandHealthColour.red);

    REQUIRE(crp_ResolveStaminaBarColour(kCreatureRenderTerrainSnow, &settings, &colour));
    CHECK(colour.red == settings.snowStaminaColour.red);

    REQUIRE(crp_ResolveMagicPointsBarColour(kCreatureRenderTerrainSand, &settings, &colour));
    CHECK(colour.red == settings.sandMagicPointsColour.red);
}

TEST_CASE("Secondary bar width selection follows class family", "[unit][creature][render]")
{
    int usesMagic = 0;
    CHECK(crp_ComputeSecondaryBarFillWidth(2, 15, 20, 0, 1, &usesMagic) == 22);
    CHECK(usesMagic == 1);

    CHECK(crp_ComputeSecondaryBarFillWidth(12, 20, 10, 0, 1, &usesMagic) == 30);
    CHECK(usesMagic == 1);

    CHECK(crp_ComputeSecondaryBarFillWidth(4, 0, 1, 8, 10, &usesMagic) == 24);
    CHECK(usesMagic == 0);

    CHECK(crp_ComputeSecondaryBarFillWidth(2, 10, 0, 0, 0, &usesMagic) == 0);
}

TEST_CASE("Health plan keeps giant-rat overlays anchored without cumulative drift", "[unit][creature][render]")
{
    const CreatureRenderHealthbarSettings settings = BuildSettings();
    CreatureRenderHealthBarPlanInput input{};
    input.creatureType = kCreatureTypeGiantRat;
    input.creatureHealth = 12;
    input.festering = 0;
    input.poisoned = 0;
    input.regenerating = 0;
    input.drawHealthBars = 1;
    input.localTarget = 90;
    input.screenIndex = 90;
    input.standingOnContainer = 1;
    input.localClass = 2;
    input.localMagicPoints = 10;
    input.localIntelligence = 20;
    input.localStamina = 0;
    input.localDexterity = 1;
    input.healthBarRect = MakeRect(100, 200, 130, 205);
    input.secondaryBarRect = MakeRect(150, 300, 180, 305);
    input.terrain = kCreatureRenderTerrainDefault;
    input.healthbarSettings = &settings;

    CreatureRenderHealthBarPlan plan{};
    REQUIRE(crp_BuildHealthBarPlan(&input, &plan));
    CHECK(plan.shouldDrawAny == 1);
    CHECK(plan.shouldDrawTargetMarker == 0);
    CHECK(plan.shouldDrawGetMarker == 1);
    CHECK(plan.shouldDrawPrimaryBar == 1);
    CHECK(plan.shouldDrawSecondaryBar == 1);
    CHECK(plan.secondaryBarUsesMagicPoints == 1);

    CHECK(plan.getMarkerAnchorRect.top == 210);
    CHECK(plan.primaryFrameRect.top == 210);
    CHECK(plan.primaryFillRect.right == 112);
    CHECK(plan.secondaryFillRect.right == 165);
}

TEST_CASE("Local player get marker takes precedence over self-target marker", "[unit][creature][render]")
{
    const CreatureRenderHealthbarSettings settings = BuildSettings();
    CreatureRenderHealthBarPlanInput input{};
    input.creatureType = kCreatureTypeHuman;
    input.creatureHealth = 18;
    input.drawHealthBars = 0;
    input.localTarget = 90;
    input.screenIndex = 90;
    input.standingOnContainer = 1;
    input.healthBarRect = MakeRect(200, 300, 230, 305);
    input.secondaryBarRect = MakeRect(0, 0, 30, 5);
    input.terrain = kCreatureRenderTerrainDefault;
    input.healthbarSettings = &settings;

    CreatureRenderHealthBarPlan plan{};
    REQUIRE(crp_BuildHealthBarPlan(&input, &plan));
    CHECK(plan.shouldDrawAny == 1);
    CHECK(plan.shouldDrawTargetMarker == 0);
    CHECK(plan.shouldDrawGetMarker == 1);
    CHECK(plan.shouldDrawPrimaryBar == 0);
    CHECK(plan.getMarkerAnchorRect.top == 300);
}

TEST_CASE("Dead human rows are skipped", "[unit][creature][render]")
{
    const CreatureRenderHealthbarSettings settings = BuildSettings();
    CreatureRenderHealthBarPlanInput input{};
    input.creatureType = kCreatureTypeHuman;
    input.creatureHealth = 0;
    input.drawHealthBars = 1;
    input.localTarget = 255;
    input.screenIndex = 0;
    input.standingOnContainer = 0;
    input.healthBarRect = MakeRect(0, 0, 30, 5);
    input.secondaryBarRect = MakeRect(0, 0, 30, 5);
    input.terrain = kCreatureRenderTerrainDefault;
    input.healthbarSettings = &settings;

    CreatureRenderHealthBarPlan plan{};
    REQUIRE(crp_BuildHealthBarPlan(&input, &plan));
    CHECK(plan.shouldDrawAny == 0);
    CHECK(plan.shouldDrawPrimaryBar == 0);
    CHECK(plan.shouldDrawSecondaryBar == 0);
}

TEST_CASE("Name planner keeps giant-rat vertical offset and colour priority", "[unit][creature][render]")
{
    CreatureRenderNamePlanInput input{};
    input.screenIndex = 15;
    input.creatureType = kCreatureTypeGiantRat;
    input.humanNameRules = 0;
    input.creatureDirection = 2;
    input.xOffset = 0;
    input.yOffset = 0;
    input.destRect = MakeRect(100, 100, 148, 148);
    input.clampRect = MakeRect(90, 0, 130, 200);
    input.textPixelWidth = 40;
    input.isPet = 1;
    input.questChar = 1;
    input.gmChar = 0;
    input.stealthChar = 0;
    input.creatureAttacking = 0;
    input.colorOwnName = 0;

    CreatureRenderNamePlan plan{};
    REQUIRE(crp_BuildCreatureNamePlan(&input, &plan));
    CHECK(plan.shouldDraw == 1);
    CHECK(plan.textX == 93);
    CHECK(plan.textY == 140);
    CHECK(plan.backdropRect.left == 91);
    CHECK(plan.backdropRect.top == 132);
    CHECK(plan.textColour.red == 0);
    CHECK(plan.textColour.green == 65535);
    CHECK(plan.textColour.blue == 0);
}

TEST_CASE("Human name planner keeps legacy precedence ordering", "[unit][creature][render]")
{
    CreatureRenderNamePlanInput input{};
    input.screenIndex = 90;
    input.creatureType = kCreatureTypeHuman;
    input.humanNameRules = 1;
    input.creatureDirection = 0;
    input.xOffset = 5;
    input.yOffset = -3;
    input.destRect = MakeRect(50, 50, 98, 98);
    input.clampRect = MakeRect(0, 0, 300, 300);
    input.textPixelWidth = 20;
    input.isPet = 0;
    input.questChar = 1;
    input.gmChar = 1;
    input.stealthChar = 1;
    input.creatureAttacking = 1;
    input.colorOwnName = 1;

    CreatureRenderNamePlan plan{};
    REQUIRE(crp_BuildCreatureNamePlan(&input, &plan));
    CHECK(plan.shouldDraw == 1);
    CHECK(plan.textX == 69);
    CHECK(plan.textY == 78);
    CHECK(plan.textColour.red == 65535);
    CHECK(plan.textColour.green == 0);
    CHECK(plan.textColour.blue == 0);
}

TEST_CASE("Body planner keeps generic layout, offsets, and overlay anchors", "[unit][creature][render]")
{
    CreatureRenderBodyPlanInput input{};
    input.screenIndex = 10;
    input.creatureDirection = 6;
    input.creatureFacing = 0;
    input.xOffset = 0;
    input.yOffset = 0;
    input.sourceRect = MakeRect(0, 0, 40, 50);
    input.destRect = MakeRect(100, 200, 148, 248);
    input.isDragonFamily = 0;
    input.isTusker = 0;
    input.isSpiderFamily = 1;
    input.isGiantFamily = 0;

    CreatureRenderBodyPlan plan{};
    REQUIRE(crp_BuildCreatureBodyPlan(&input, &plan));
    CHECK(plan.shouldDraw == 1);
    CHECK(plan.creatureRect.left == 128);
    CHECK(plan.creatureRect.top == 219);
    CHECK(plan.creatureRect.right == 168);
    CHECK(plan.creatureRect.bottom == 269);
    CHECK(plan.healthBarRect.left == 133);
    CHECK(plan.healthBarRect.top == 254);
    CHECK(plan.secondaryBarRect.left == 133);
    CHECK(plan.secondaryBarRect.top == 258);
    CHECK(plan.afkTagRect.top == 204);
}

TEST_CASE("Body planner keeps dragon family facing offsets", "[unit][creature][render]")
{
    CreatureRenderBodyPlanInput input{};
    input.screenIndex = 90;
    input.creatureDirection = 4;
    input.creatureFacing = 12;
    input.xOffset = 3;
    input.yOffset = 4;
    input.sourceRect = MakeRect(0, 0, 120, 140);
    input.destRect = MakeRect(200, 300, 248, 348);
    input.isDragonFamily = 1;
    input.isTusker = 0;
    input.isSpiderFamily = 0;
    input.isGiantFamily = 0;

    CreatureRenderBodyPlan plan{};
    REQUIRE(crp_BuildCreatureBodyPlan(&input, &plan));
    CHECK(plan.shouldDraw == 1);
    CHECK(plan.creatureRect.left == 128);
    CHECK(plan.creatureRect.top == 246);
    CHECK(plan.creatureRect.right == 248);
    CHECK(plan.creatureRect.bottom == 386);
}

TEST_CASE("Composed body-name-health plans stay coherent", "[unit][creature][render]")
{
    const CreatureRenderHealthbarSettings settings = BuildSettings();

    CreatureRenderBodyPlanInput bodyInput{};
    bodyInput.screenIndex = 5;
    bodyInput.creatureDirection = 1;
    bodyInput.creatureFacing = 0;
    bodyInput.xOffset = 0;
    bodyInput.yOffset = 0;
    bodyInput.sourceRect = MakeRect(0, 0, 30, 30);
    bodyInput.destRect = MakeRect(200, 300, 248, 348);
    bodyInput.isDragonFamily = 0;
    bodyInput.isTusker = 0;
    bodyInput.isSpiderFamily = 0;
    bodyInput.isGiantFamily = 0;

    CreatureRenderBodyPlan bodyPlan{};
    REQUIRE(crp_BuildCreatureBodyPlan(&bodyInput, &bodyPlan));

    CreatureRenderHealthBarPlanInput healthInput{};
    healthInput.creatureType = kCreatureTypeGiantRat;
    healthInput.creatureHealth = 10;
    healthInput.festering = 0;
    healthInput.poisoned = 0;
    healthInput.regenerating = 0;
    healthInput.drawHealthBars = 1;
    healthInput.localTarget = 255;
    healthInput.screenIndex = 5;
    healthInput.standingOnContainer = 0;
    healthInput.localClass = 4;
    healthInput.localMagicPoints = 0;
    healthInput.localIntelligence = 1;
    healthInput.localStamina = 5;
    healthInput.localDexterity = 10;
    healthInput.healthBarRect = bodyPlan.healthBarRect;
    healthInput.secondaryBarRect = bodyPlan.secondaryBarRect;
    healthInput.terrain = kCreatureRenderTerrainDefault;
    healthInput.healthbarSettings = &settings;

    CreatureRenderHealthBarPlan healthPlan{};
    REQUIRE(crp_BuildHealthBarPlan(&healthInput, &healthPlan));
    CHECK(healthPlan.shouldDrawPrimaryBar == 1);
    CHECK(healthPlan.primaryFrameRect.top == bodyPlan.healthBarRect.top + 10);
    CHECK(healthPlan.primaryFillRect.right == healthPlan.primaryFillRect.left + 10);

    CreatureRenderNamePlanInput nameInput{};
    nameInput.screenIndex = 5;
    nameInput.creatureType = kCreatureTypeGiantRat;
    nameInput.humanNameRules = 0;
    nameInput.creatureDirection = 1;
    nameInput.xOffset = 0;
    nameInput.yOffset = 0;
    nameInput.destRect = bodyInput.destRect;
    nameInput.clampRect = MakeRect(0, 0, 512, 512);
    nameInput.textPixelWidth = 30;
    nameInput.isPet = 0;
    nameInput.questChar = 0;
    nameInput.gmChar = 0;
    nameInput.stealthChar = 0;
    nameInput.creatureAttacking = 0;
    nameInput.colorOwnName = 0;

    CreatureRenderNamePlan namePlan{};
    REQUIRE(crp_BuildCreatureNamePlan(&nameInput, &namePlan));
    CHECK(namePlan.shouldDraw == 1);
    CHECK(namePlan.textY == 324);
    CHECK(namePlan.backdropRect.bottom == namePlan.textY + 1);
}
