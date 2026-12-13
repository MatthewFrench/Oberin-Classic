#include "CreatureRenderPlanner.h"

#include <stddef.h>

enum
{
    kCreatureTypeHuman = 1,
    kCreatureTypeGiantRat = 22,
    kLocalPlayerScreenIndex = 90
};

static void SetZeroRect(CreatureRenderRect *rect)
{
    if (rect == NULL)
    {
        return;
    }
    rect->left = 0;
    rect->top = 0;
    rect->right = 0;
    rect->bottom = 0;
}

static void OffsetRect(CreatureRenderRect *rect, int h, int v)
{
    if (rect == NULL)
    {
        return;
    }
    rect->left += h;
    rect->right += h;
    rect->top += v;
    rect->bottom += v;
}

CreatureRenderRect crp_PlaceSpeech(CreatureRenderRect preferred, CreatureRenderRect viewport,
                                   const CreatureRenderRect *occupied, int count)
{
    const int gap = 2;
    if (preferred.top < viewport.top)
        OffsetRect(&preferred, 0, viewport.top - preferred.top);
    if (preferred.bottom > viewport.bottom)
        OffsetRect(&preferred, 0, viewport.bottom - preferred.bottom);

    // Stack upward first. At the top edge use the space below instead.
    // Each move clears at least one more label in the chosen direction.
    for (int direction = -1; direction <= 1; direction += 2)
    {
        CreatureRenderRect candidate = preferred;
        while (candidate.top >= viewport.top && candidate.bottom <= viewport.bottom)
        {
            int i = 0;
            for (; i < count; ++i)
            {
                const CreatureRenderRect other = occupied[i];
                if (candidate.right <= other.left || candidate.left >= other.right ||
                    candidate.bottom + gap <= other.top || candidate.top >= other.bottom + gap)
                    continue;
                const int offset = direction < 0 ? other.top - gap - candidate.bottom
                                                 : other.bottom + gap - candidate.top;
                OffsetRect(&candidate, 0, offset);
                break;
            }
            if (i == count)
                return candidate;
        }
    }
    // In a full viewport, keep the original position rather than hiding speech.
    return preferred;
}

static int IsMagicSecondaryClass(uint8_t localClass)
{
    int tmpClass = localClass;
    if (tmpClass > 10)
    {
        tmpClass -= 10;
    }
    return (tmpClass == 1 || tmpClass == 2 || tmpClass == 6);
}

static CreatureRenderColour SelectTerrainColour(
    CreatureRenderTerrainType terrain,
    CreatureRenderColour defaultColour,
    CreatureRenderColour snowColour,
    CreatureRenderColour sandColour)
{
    if (terrain == kCreatureRenderTerrainSand)
    {
        return sandColour;
    }

    if (terrain == kCreatureRenderTerrainSnow)
    {
        return snowColour;
    }

    return defaultColour;
}

static void SetZeroColour(CreatureRenderColour *colour)
{
    if (colour == NULL)
    {
        return;
    }
    colour->red = 0;
    colour->green = 0;
    colour->blue = 0;
}

static void SetNameDefaultColour(CreatureRenderColour *colour)
{
    if (colour == NULL)
    {
        return;
    }
    colour->red = 65535;
    colour->green = 65535;
    colour->blue = 65535;
}

static void SetNamePetColour(CreatureRenderColour *colour)
{
    if (colour == NULL)
    {
        return;
    }
    colour->red = 0;
    colour->green = 39321;
    colour->blue = 65535;
}

static void SetNameQuestColour(CreatureRenderColour *colour)
{
    if (colour == NULL)
    {
        return;
    }
    colour->red = 0;
    colour->green = 65535;
    colour->blue = 0;
}

static void SetNameGMColour(CreatureRenderColour *colour)
{
    if (colour == NULL)
    {
        return;
    }
    colour->red = 52428;
    colour->green = 65535;
    colour->blue = 0;
}

static void SetOwnNameColour(CreatureRenderColour *colour)
{
    if (colour == NULL)
    {
        return;
    }
    colour->red = 15420;
    colour->green = 65535;
    colour->blue = 24415;
}

static void SetNameStealthColour(CreatureRenderColour *colour)
{
    if (colour == NULL)
    {
        return;
    }
    colour->red = 65535;
    colour->green = 0;
    colour->blue = 65535;
}

static void SetNameAttackingColour(CreatureRenderColour *colour)
{
    if (colour == NULL)
    {
        return;
    }
    colour->red = 65535;
    colour->green = 0;
    colour->blue = 0;
}

static void ComputeDirectionOffset(
    int screenIndex,
    uint8_t creatureDirection,
    int xOffset,
    int yOffset,
    int *outXOffset,
    int *outYOffset)
{
    int txOff = 0;
    int tyOff = 0;

    if (screenIndex == kLocalPlayerScreenIndex)
    {
        txOff = xOffset;
        tyOff = yOffset;
    }
    else if (creatureDirection == 0)
    {
        txOff = 0;
        tyOff = -24;
    }
    else if (creatureDirection == 1)
    {
        txOff = -16;
        tyOff = -16;
    }
    else if (creatureDirection == 2)
    {
        txOff = -24;
        tyOff = 0;
    }
    else if (creatureDirection == 3)
    {
        txOff = 16;
        tyOff = -16;
    }
    else if (creatureDirection == 5)
    {
        txOff = -16;
        tyOff = 16;
    }
    else if (creatureDirection == 6)
    {
        txOff = 24;
        tyOff = 0;
    }
    else if (creatureDirection == 7)
    {
        txOff = 16;
        tyOff = 16;
    }
    else if (creatureDirection == 8)
    {
        txOff = 0;
        tyOff = 24;
    }

    if (outXOffset != NULL)
    {
        *outXOffset = txOff;
    }
    if (outYOffset != NULL)
    {
        *outYOffset = tyOff;
    }
}

static int NormalizeFacingDirection(uint8_t creatureFacing)
{
    int dir = creatureFacing;
    if (dir > 9 && dir < 18)
    {
        dir -= 10;
    }
    return dir;
}

static void BuildOverlayAnchorRects(const CreatureRenderRect *creatureRect, CreatureRenderBodyPlan *outPlan)
{
    int centerX;

    if (creatureRect == NULL || outPlan == NULL)
    {
        return;
    }

    centerX = creatureRect->left + ((creatureRect->right - creatureRect->left) / 2);

    outPlan->healthBarRect.left = centerX - 15;
    outPlan->healthBarRect.top = creatureRect->bottom - 15;
    outPlan->healthBarRect.right = centerX + 15;
    outPlan->healthBarRect.bottom = creatureRect->bottom - 10;

    outPlan->afkTagRect.left = centerX - 15;
    outPlan->afkTagRect.top = creatureRect->top - 15;
    outPlan->afkTagRect.right = centerX + 15;
    outPlan->afkTagRect.bottom = creatureRect->top + 6;

    outPlan->secondaryBarRect.left = centerX - 15;
    outPlan->secondaryBarRect.top = creatureRect->bottom - 11;
    outPlan->secondaryBarRect.right = centerX + 15;
    outPlan->secondaryBarRect.bottom = creatureRect->bottom - 6;
}

int crp_ResolveHealthBarColour(
    uint8_t creatureHealth,
    int festering,
    int poisoned,
    int regenerating,
    CreatureRenderTerrainType terrain,
    const CreatureRenderHealthbarSettings *settings,
    CreatureRenderColour *outColour)
{
    if (settings == NULL || outColour == NULL)
    {
        return 0;
    }

    if (creatureHealth < settings->healthTippingPoint)
    {
        *outColour = SelectTerrainColour(
            terrain,
            settings->defaultDangerousHealthColour,
            settings->snowDangerousHealthColour,
            settings->sandDangerousHealthColour);
        return 1;
    }

    if (festering && poisoned)
    {
        *outColour = SelectTerrainColour(
            terrain,
            settings->defaultFesteringAndPoisonedHealthColour,
            settings->snowFesteringAndPoisonedHealthColour,
            settings->sandFesteringAndPoisonedHealthColour);
        return 1;
    }

    if (festering)
    {
        *outColour = SelectTerrainColour(
            terrain,
            settings->defaultFesteringHealthColour,
            settings->snowFesteringHealthColour,
            settings->sandFesteringHealthColour);
        return 1;
    }

    if (poisoned)
    {
        *outColour = SelectTerrainColour(
            terrain,
            settings->defaultPoisonedHealthColour,
            settings->snowPoisonedHealthColour,
            settings->sandPoisonedHealthColour);
        return 1;
    }

    if (regenerating)
    {
        *outColour = SelectTerrainColour(
            terrain,
            settings->defaultRegeneratingHealthColour,
            settings->snowRegeneratingHealthColour,
            settings->sandRegeneratingHealthColour);
        return 1;
    }

    *outColour = SelectTerrainColour(
        terrain,
        settings->defaultHealthColour,
        settings->snowHealthColour,
        settings->sandHealthColour);
    return 1;
}

int crp_ResolveStaminaBarColour(
    CreatureRenderTerrainType terrain,
    const CreatureRenderHealthbarSettings *settings,
    CreatureRenderColour *outColour)
{
    if (settings == NULL || outColour == NULL)
    {
        return 0;
    }

    *outColour = SelectTerrainColour(
        terrain,
        settings->defaultStaminaColour,
        settings->snowStaminaColour,
        settings->sandStaminaColour);
    return 1;
}

int crp_ResolveMagicPointsBarColour(
    CreatureRenderTerrainType terrain,
    const CreatureRenderHealthbarSettings *settings,
    CreatureRenderColour *outColour)
{
    if (settings == NULL || outColour == NULL)
    {
        return 0;
    }

    *outColour = SelectTerrainColour(
        terrain,
        settings->defaultMagicPointsColour,
        settings->snowMagicPointsColour,
        settings->sandMagicPointsColour);
    return 1;
}

int crp_ComputeSecondaryBarFillWidth(
    uint8_t localClass,
    uint8_t localMagicPoints,
    uint8_t localIntelligence,
    uint8_t localStamina,
    uint8_t localDexterity,
    int *outUsesMagicPoints)
{
    const int usesMagicPoints = IsMagicSecondaryClass(localClass);
    if (outUsesMagicPoints != NULL)
    {
        *outUsesMagicPoints = usesMagicPoints;
    }

    const int numerator = usesMagicPoints ? localMagicPoints : localStamina;
    const int denominator = usesMagicPoints ? localIntelligence : localDexterity;
    if (denominator <= 0)
    {
        return 0;
    }

    const float scaledWidth = (((float)numerator / (float)denominator) * 30.0f);
    if (scaledWidth > 30.0f)
    {
        return 30;
    }
    if (scaledWidth < 0.0f)
    {
        return 0;
    }
    return (int)scaledWidth;
}

int crp_BuildCreatureNamePlan(
    const CreatureRenderNamePlanInput *input,
    CreatureRenderNamePlan *outPlan)
{
    int txOff;
    int tyOff;
    int stringPixelWidth;
    int stringHalfWidth;
    int stringLeft;
    int stringRight;

    if (input == NULL || outPlan == NULL)
    {
        return 0;
    }

    outPlan->shouldDraw = 0;
    outPlan->textX = 0;
    outPlan->textY = 0;
    SetZeroRect(&outPlan->backdropRect);
    SetZeroColour(&outPlan->textColour);

    if (input->creatureType == 0)
    {
        return 1;
    }

    ComputeDirectionOffset(
        input->screenIndex,
        input->creatureDirection,
        input->xOffset,
        input->yOffset,
        &txOff,
        &tyOff);

    stringPixelWidth = input->textPixelWidth;
    if (stringPixelWidth < 0)
    {
        stringPixelWidth = 0;
    }
    stringHalfWidth = stringPixelWidth / 2;

    outPlan->textX = (((input->destRect.right - input->destRect.left) / 2) + input->destRect.left) - stringHalfWidth + txOff;
    if (!input->humanNameRules && input->creatureType == kCreatureTypeGiantRat)
    {
        outPlan->textY = input->destRect.bottom - 8 + tyOff;
    }
    else
    {
        outPlan->textY = input->destRect.bottom - 17 + tyOff;
    }

    stringLeft = outPlan->textX;
    stringRight = outPlan->textX + stringPixelWidth;

    if (stringLeft < input->clampRect.left)
    {
        outPlan->textX = outPlan->textX + (input->clampRect.left - stringLeft) + 3;
    }

    if (stringRight > input->clampRect.right)
    {
        outPlan->textX = outPlan->textX - (stringRight - input->clampRect.right) - 3;
    }

    if (outPlan->textY < input->clampRect.top)
    {
        outPlan->textY = input->clampRect.top + 15;
    }

    if (outPlan->textY > input->clampRect.bottom)
    {
        outPlan->textY = input->clampRect.bottom - 15;
    }

    outPlan->backdropRect.left = outPlan->textX - 2;
    outPlan->backdropRect.top = outPlan->textY - 8;
    outPlan->backdropRect.right = outPlan->textX + stringPixelWidth + 1;
    outPlan->backdropRect.bottom = outPlan->textY + 1;

    SetNameDefaultColour(&outPlan->textColour);

    if (!input->humanNameRules)
    {
        if (input->isPet)
        {
            SetNamePetColour(&outPlan->textColour);
        }

        if (input->questChar)
        {
            SetNameQuestColour(&outPlan->textColour);
        }

        if (input->creatureAttacking)
        {
            SetNameAttackingColour(&outPlan->textColour);
        }
    }
    else
    {
        if (input->questChar)
        {
            SetNameQuestColour(&outPlan->textColour);
        }

        if (input->gmChar)
        {
            SetNameGMColour(&outPlan->textColour);
        }

        if (input->screenIndex == kLocalPlayerScreenIndex && input->colorOwnName)
        {
            SetOwnNameColour(&outPlan->textColour);
        }

        if (input->stealthChar)
        {
            SetNameStealthColour(&outPlan->textColour);
        }

        if (input->creatureAttacking)
        {
            SetNameAttackingColour(&outPlan->textColour);
        }
    }

    outPlan->shouldDraw = 1;
    return 1;
}

int crp_BuildCreatureBodyPlan(
    const CreatureRenderBodyPlanInput *input,
    CreatureRenderBodyPlan *outPlan)
{
    CreatureRenderRect d;
    int sH;
    int sW;
    int dH;
    int dW;
    int txOff;
    int tyOff;

    if (input == NULL || outPlan == NULL)
    {
        return 0;
    }

    outPlan->shouldDraw = 0;
    SetZeroRect(&outPlan->creatureRect);
    SetZeroRect(&outPlan->healthBarRect);
    SetZeroRect(&outPlan->afkTagRect);
    SetZeroRect(&outPlan->secondaryBarRect);

    sH = input->sourceRect.bottom - input->sourceRect.top;
    sW = input->sourceRect.right - input->sourceRect.left;

    d = input->destRect;
    dH = d.bottom - d.top;
    dW = d.right - d.left;

    if (input->isDragonFamily)
    {
        const int dir = NormalizeFacingDirection(input->creatureFacing);
        d.bottom = d.top + sH;
        d.right = d.left + sW;

        if (dir == 0)
        {
            OffsetRect(&d, -63, -80);
        }
        else if (dir == 1)
        {
            OffsetRect(&d, -78, -78);
        }
        else if (dir == 2)
        {
            OffsetRect(&d, -75, -58);
        }
        else if (dir == 3)
        {
            OffsetRect(&d, -86, -56);
        }
        else if (dir == 4)
        {
            OffsetRect(&d, -60, -58);
        }
        else if (dir == 5)
        {
            OffsetRect(&d, -42, -60);
        }
        else if (dir == 6)
        {
            OffsetRect(&d, -38, -75);
        }
        else if (dir == 7)
        {
            OffsetRect(&d, -45, -99);
        }
    }
    else if (input->isTusker)
    {
        const int dir = NormalizeFacingDirection(input->creatureFacing);
        d.bottom = d.top + sH;
        d.right = d.left + sW;

        if (dir == 0)
        {
            OffsetRect(&d, -48, -80);
        }
        else if (dir == 1)
        {
            OffsetRect(&d, -63, -78);
        }
        else if (dir == 2)
        {
            OffsetRect(&d, -50, -70);
        }
        else if (dir == 3)
        {
            OffsetRect(&d, -65, -65);
        }
        else if (dir == 4)
        {
            OffsetRect(&d, -53, -60);
        }
        else if (dir == 5)
        {
            OffsetRect(&d, -40, -70);
        }
        else if (dir == 6)
        {
            OffsetRect(&d, -50, -82);
        }
        else if (dir == 7)
        {
            OffsetRect(&d, -55, -82);
        }
    }
    else
    {
        if (sH != dH)
        {
            d.top = d.bottom - sH;
        }

        d.right = d.left + sW;
        d.left = d.left - ((sW - dW) / 2);
        d.right = d.right - ((sW - dW) / 2);

        if (input->isSpiderFamily)
        {
            OffsetRect(&d, 0, 21);
        }

        if (input->isGiantFamily)
        {
            OffsetRect(&d, 0, 5);
        }
    }

    ComputeDirectionOffset(
        input->screenIndex,
        input->creatureDirection,
        input->xOffset,
        input->yOffset,
        &txOff,
        &tyOff);
    OffsetRect(&d, txOff, tyOff);

    outPlan->creatureRect = d;
    BuildOverlayAnchorRects(&d, outPlan);
    outPlan->shouldDraw = 1;
    return 1;
}

int crp_BuildHealthBarPlan(
    const CreatureRenderHealthBarPlanInput *input,
    CreatureRenderHealthBarPlan *outPlan)
{
    if (input == NULL || outPlan == NULL)
    {
        return 0;
    }

    outPlan->shouldDrawAny = 0;
    outPlan->shouldDrawTargetMarker = 0;
    outPlan->shouldDrawGetMarker = 0;
    outPlan->shouldDrawPrimaryBar = 0;
    outPlan->shouldDrawSecondaryBar = 0;
    outPlan->secondaryBarUsesMagicPoints = 0;
    outPlan->primaryBarColour.red = 0;
    outPlan->primaryBarColour.green = 0;
    outPlan->primaryBarColour.blue = 0;
    outPlan->secondaryBarColour.red = 0;
    outPlan->secondaryBarColour.green = 0;
    outPlan->secondaryBarColour.blue = 0;
    SetZeroRect(&outPlan->targetMarkerAnchorRect);
    SetZeroRect(&outPlan->getMarkerAnchorRect);
    SetZeroRect(&outPlan->primaryFillRect);
    SetZeroRect(&outPlan->primaryFrameRect);
    SetZeroRect(&outPlan->secondaryFillRect);
    SetZeroRect(&outPlan->secondaryFrameRect);

    if (!(input->drawHealthBars || input->localTarget < 255 || input->standingOnContainer))
    {
        return 1;
    }

    if (input->creatureType == 0)
    {
        return 1;
    }

    if (input->creatureHealth == 0 && input->creatureType == kCreatureTypeHuman)
    {
        return 1;
    }

    if (input->healthbarSettings == NULL)
    {
        return 0;
    }

    outPlan->shouldDrawAny = 1;

    CreatureRenderRect anchoredHealthBar = input->healthBarRect;
    const int isGiantRat = (input->creatureType == kCreatureTypeGiantRat);
    const int shouldDrawGetMarker = (input->screenIndex == 90 && input->standingOnContainer);
    int shouldDrawTargetMarker = (input->localTarget == input->screenIndex);

    if (isGiantRat)
    {
        OffsetRect(&anchoredHealthBar, 0, 10);
    }

    // Keep local-player overlays readable: when "target self" and "can get item"
    // are both true, prefer the get marker to avoid full icon overlap.
    if (shouldDrawGetMarker && input->screenIndex == 90)
    {
        shouldDrawTargetMarker = 0;
    }

    if (shouldDrawTargetMarker)
    {
        outPlan->shouldDrawTargetMarker = 1;
        outPlan->targetMarkerAnchorRect = anchoredHealthBar;
    }

    if (shouldDrawGetMarker)
    {
        outPlan->shouldDrawGetMarker = 1;
        outPlan->getMarkerAnchorRect = anchoredHealthBar;
    }

    if (!input->drawHealthBars || input->creatureHealth == 0)
    {
        return 1;
    }

    outPlan->shouldDrawPrimaryBar = 1;
    outPlan->primaryFillRect = anchoredHealthBar;
    outPlan->primaryFillRect.right = outPlan->primaryFillRect.left + input->creatureHealth;
    outPlan->primaryFillRect.bottom = outPlan->primaryFillRect.bottom - 1;
    outPlan->primaryFrameRect = anchoredHealthBar;
    outPlan->primaryFrameRect.bottom = outPlan->primaryFrameRect.bottom - 1;

    if (!crp_ResolveHealthBarColour(
            input->creatureHealth,
            input->festering,
            input->poisoned,
            input->regenerating,
            input->terrain,
            input->healthbarSettings,
            &outPlan->primaryBarColour))
    {
        return 0;
    }

    if (input->screenIndex != 90)
    {
        return 1;
    }

    outPlan->shouldDrawSecondaryBar = 1;
    outPlan->secondaryFrameRect = input->secondaryBarRect;
    outPlan->secondaryFrameRect.bottom = outPlan->secondaryFrameRect.bottom - 1;
    outPlan->secondaryFillRect = outPlan->secondaryFrameRect;
    outPlan->secondaryFillRect.right =
        outPlan->secondaryFillRect.left +
        crp_ComputeSecondaryBarFillWidth(
            input->localClass,
            input->localMagicPoints,
            input->localIntelligence,
            input->localStamina,
            input->localDexterity,
            &outPlan->secondaryBarUsesMagicPoints);

    if (outPlan->secondaryBarUsesMagicPoints)
    {
        return crp_ResolveMagicPointsBarColour(
            input->terrain,
            input->healthbarSettings,
            &outPlan->secondaryBarColour);
    }

    return crp_ResolveStaminaBarColour(
        input->terrain,
        input->healthbarSettings,
        &outPlan->secondaryBarColour);
}
