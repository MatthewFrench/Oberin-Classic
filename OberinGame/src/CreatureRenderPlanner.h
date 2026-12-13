#ifndef CREATURE_RENDER_PLANNER_H
#define CREATURE_RENDER_PLANNER_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum CreatureRenderTerrainType
{
    kCreatureRenderTerrainDefault = 0,
    kCreatureRenderTerrainSnow = 1,
    kCreatureRenderTerrainSand = 2
} CreatureRenderTerrainType;

typedef struct CreatureRenderRect
{
    int left;
    int top;
    int right;
    int bottom;
} CreatureRenderRect;

// Keep nearby speakers legible without moving the label sideways.
CreatureRenderRect crp_PlaceSpeech(CreatureRenderRect preferred, CreatureRenderRect viewport,
                                   const CreatureRenderRect *occupied, int count);

typedef struct CreatureRenderColour
{
    int red;
    int green;
    int blue;
} CreatureRenderColour;

typedef struct CreatureRenderHealthbarSettings
{
    int healthTippingPoint;
    CreatureRenderColour defaultHealthColour;
    CreatureRenderColour defaultDangerousHealthColour;
    CreatureRenderColour defaultFesteringHealthColour;
    CreatureRenderColour defaultPoisonedHealthColour;
    CreatureRenderColour defaultRegeneratingHealthColour;
    CreatureRenderColour defaultFesteringAndPoisonedHealthColour;
    CreatureRenderColour defaultStaminaColour;
    CreatureRenderColour defaultMagicPointsColour;

    CreatureRenderColour snowHealthColour;
    CreatureRenderColour snowDangerousHealthColour;
    CreatureRenderColour snowFesteringHealthColour;
    CreatureRenderColour snowPoisonedHealthColour;
    CreatureRenderColour snowRegeneratingHealthColour;
    CreatureRenderColour snowFesteringAndPoisonedHealthColour;
    CreatureRenderColour snowStaminaColour;
    CreatureRenderColour snowMagicPointsColour;

    CreatureRenderColour sandHealthColour;
    CreatureRenderColour sandDangerousHealthColour;
    CreatureRenderColour sandFesteringHealthColour;
    CreatureRenderColour sandPoisonedHealthColour;
    CreatureRenderColour sandRegeneratingHealthColour;
    CreatureRenderColour sandFesteringAndPoisonedHealthColour;
    CreatureRenderColour sandStaminaColour;
    CreatureRenderColour sandMagicPointsColour;
} CreatureRenderHealthbarSettings;

typedef struct CreatureRenderHealthBarPlanInput
{
    uint16_t creatureType;
    uint8_t creatureHealth;
    int festering;
    int poisoned;
    int regenerating;

    int drawHealthBars;
    int localTarget;
    int screenIndex;
    int standingOnContainer;

    uint8_t localClass;
    uint8_t localMagicPoints;
    uint8_t localIntelligence;
    uint8_t localStamina;
    uint8_t localDexterity;

    CreatureRenderRect healthBarRect;
    CreatureRenderRect secondaryBarRect;

    CreatureRenderTerrainType terrain;
    const CreatureRenderHealthbarSettings *healthbarSettings;
} CreatureRenderHealthBarPlanInput;

typedef struct CreatureRenderHealthBarPlan
{
    int shouldDrawAny;
    int shouldDrawTargetMarker;
    int shouldDrawGetMarker;
    int shouldDrawPrimaryBar;
    int shouldDrawSecondaryBar;
    int secondaryBarUsesMagicPoints;

    CreatureRenderColour primaryBarColour;
    CreatureRenderColour secondaryBarColour;

    CreatureRenderRect targetMarkerAnchorRect;
    CreatureRenderRect getMarkerAnchorRect;
    CreatureRenderRect primaryFillRect;
    CreatureRenderRect primaryFrameRect;
    CreatureRenderRect secondaryFillRect;
    CreatureRenderRect secondaryFrameRect;
} CreatureRenderHealthBarPlan;

typedef struct CreatureRenderNamePlanInput
{
    int screenIndex;
    uint16_t creatureType;
    int humanNameRules;

    uint8_t creatureDirection;
    int xOffset;
    int yOffset;
    CreatureRenderRect destRect;
    CreatureRenderRect clampRect;
    int textPixelWidth;

    int isPet;
    int questChar;
    int gmChar;
    int stealthChar;
    int creatureAttacking;
    int colorOwnName;
} CreatureRenderNamePlanInput;

typedef struct CreatureRenderNamePlan
{
    int shouldDraw;
    int textX;
    int textY;
    CreatureRenderRect backdropRect;
    CreatureRenderColour textColour;
} CreatureRenderNamePlan;

typedef struct CreatureRenderBodyPlanInput
{
    int screenIndex;
    uint8_t creatureDirection;
    uint8_t creatureFacing;
    int xOffset;
    int yOffset;

    CreatureRenderRect sourceRect;
    CreatureRenderRect destRect;

    int isDragonFamily;
    int isTusker;
    int isSpiderFamily;
    int isGiantFamily;
} CreatureRenderBodyPlanInput;

typedef struct CreatureRenderBodyPlan
{
    int shouldDraw;
    CreatureRenderRect creatureRect;
    CreatureRenderRect healthBarRect;
    CreatureRenderRect afkTagRect;
    CreatureRenderRect secondaryBarRect;
} CreatureRenderBodyPlan;

int crp_BuildHealthBarPlan(
    const CreatureRenderHealthBarPlanInput *input,
    CreatureRenderHealthBarPlan *outPlan);

int crp_ResolveHealthBarColour(
    uint8_t creatureHealth,
    int festering,
    int poisoned,
    int regenerating,
    CreatureRenderTerrainType terrain,
    const CreatureRenderHealthbarSettings *settings,
    CreatureRenderColour *outColour);

int crp_ResolveStaminaBarColour(
    CreatureRenderTerrainType terrain,
    const CreatureRenderHealthbarSettings *settings,
    CreatureRenderColour *outColour);

int crp_ResolveMagicPointsBarColour(
    CreatureRenderTerrainType terrain,
    const CreatureRenderHealthbarSettings *settings,
    CreatureRenderColour *outColour);

int crp_ComputeSecondaryBarFillWidth(
    uint8_t localClass,
    uint8_t localMagicPoints,
    uint8_t localIntelligence,
    uint8_t localStamina,
    uint8_t localDexterity,
    int *outUsesMagicPoints);

int crp_BuildCreatureNamePlan(
    const CreatureRenderNamePlanInput *input,
    CreatureRenderNamePlan *outPlan);

int crp_BuildCreatureBodyPlan(
    const CreatureRenderBodyPlanInput *input,
    CreatureRenderBodyPlan *outPlan);

#ifdef __cplusplus
}
#endif

#endif
