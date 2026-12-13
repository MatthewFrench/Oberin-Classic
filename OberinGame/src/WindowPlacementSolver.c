#include "WindowPlacementSolver.h"

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef struct OberinWindowPlacementAxisDomain
{
    int minPosition;
    int maxPosition;
    bool fullyFits;
} OberinWindowPlacementAxisDomain;

typedef struct OberinWindowPlacementCandidate
{
    bool hasValue;
    int x;
    int y;
    uint64_t overlapArea;
    uint64_t distanceSquaredTimes4;
    uint8_t sideRank;
} OberinWindowPlacementCandidate;

static int oberin_MaxInt(int a, int b)
{
    return (a > b) ? a : b;
}

static int oberin_MinInt(int a, int b)
{
    return (a < b) ? a : b;
}

static bool oberin_IsRectValid(const OberinWindowPlacementRect *rect)
{
    return rect != NULL && rect->right > rect->left && rect->bottom > rect->top;
}

static OberinWindowPlacementRect oberin_ClipRectToBounds(
    const OberinWindowPlacementRect *rect,
    const OberinWindowPlacementRect *bounds)
{
    OberinWindowPlacementRect clipped;
    clipped.left = oberin_MaxInt(rect->left, bounds->left);
    clipped.top = oberin_MaxInt(rect->top, bounds->top);
    clipped.right = oberin_MinInt(rect->right, bounds->right);
    clipped.bottom = oberin_MinInt(rect->bottom, bounds->bottom);
    return clipped;
}

static OberinWindowPlacementAxisDomain oberin_BuildAxisDomain(int boundsMin, int boundsMax, int windowSize)
{
    OberinWindowPlacementAxisDomain domain;
    const int boundsSize = boundsMax - boundsMin;

    if (windowSize <= boundsSize)
    {
        domain.minPosition = boundsMin;
        domain.maxPosition = boundsMax - windowSize;
        domain.fullyFits = true;
    }
    else
    {
        // Any coordinate inside this interval exposes the maximum possible span
        // for an oversized window and therefore achieves the minimum offscreen
        // area for that axis.
        domain.minPosition = boundsMax - windowSize;
        domain.maxPosition = boundsMin;
        domain.fullyFits = false;
    }

    return domain;
}

static uint8_t oberin_ComputeSideRank(
    const OberinWindowPlacementRect *mainWindowRect,
    int candidateX,
    int candidateY,
    int candidateWidth,
    int candidateHeight)
{
    const int64_t mainCenterX2 = (int64_t)mainWindowRect->left + (int64_t)mainWindowRect->right;
    const int64_t mainCenterY2 = (int64_t)mainWindowRect->top + (int64_t)mainWindowRect->bottom;
    const int64_t candidateCenterX2 = (int64_t)(candidateX * 2) + (int64_t)candidateWidth;
    const int64_t candidateCenterY2 = (int64_t)(candidateY * 2) + (int64_t)candidateHeight;

    if (candidateCenterX2 < mainCenterX2)
    {
        return 0;
    }
    if (candidateCenterX2 > mainCenterX2)
    {
        return 1;
    }
    if (candidateCenterY2 > mainCenterY2)
    {
        return 2;
    }
    return 3;
}

static uint64_t oberin_ComputeDistanceSquaredTimes4(
    const OberinWindowPlacementRect *mainWindowRect,
    int candidateX,
    int candidateY,
    int candidateWidth,
    int candidateHeight)
{
    const int64_t mainCenterX2 = (int64_t)mainWindowRect->left + (int64_t)mainWindowRect->right;
    const int64_t mainCenterY2 = (int64_t)mainWindowRect->top + (int64_t)mainWindowRect->bottom;
    const int64_t candidateCenterX2 = (int64_t)(candidateX * 2) + (int64_t)candidateWidth;
    const int64_t candidateCenterY2 = (int64_t)(candidateY * 2) + (int64_t)candidateHeight;
    const int64_t deltaX2 = candidateCenterX2 - mainCenterX2;
    const int64_t deltaY2 = candidateCenterY2 - mainCenterY2;

    return (uint64_t)((deltaX2 * deltaX2) + (deltaY2 * deltaY2));
}

static uint64_t oberin_ComputeVisibleArea(
    const OberinWindowPlacementRect *bounds,
    int candidateX,
    int candidateY,
    int candidateWidth,
    int candidateHeight)
{
    OberinWindowPlacementRect candidateRect;
    OberinWindowPlacementRect clippedRect;

    candidateRect.left = candidateX;
    candidateRect.top = candidateY;
    candidateRect.right = candidateX + candidateWidth;
    candidateRect.bottom = candidateY + candidateHeight;
    clippedRect = oberin_ClipRectToBounds(&candidateRect, bounds);

    if (!oberin_IsRectValid(&clippedRect))
    {
        return 0;
    }

    return (uint64_t)(clippedRect.right - clippedRect.left) *
           (uint64_t)(clippedRect.bottom - clippedRect.top);
}

static uint64_t oberin_QueryOccupiedUnionArea(
    const uint32_t *integralImage,
    size_t integralStride,
    const OberinWindowPlacementRect *bounds,
    int candidateX,
    int candidateY,
    int candidateWidth,
    int candidateHeight)
{
    OberinWindowPlacementRect candidateRect;
    OberinWindowPlacementRect clippedRect;
    size_t left;
    size_t top;
    size_t right;
    size_t bottom;

    if (integralImage == NULL)
    {
        return 0;
    }

    candidateRect.left = candidateX;
    candidateRect.top = candidateY;
    candidateRect.right = candidateX + candidateWidth;
    candidateRect.bottom = candidateY + candidateHeight;
    clippedRect = oberin_ClipRectToBounds(&candidateRect, bounds);

    if (!oberin_IsRectValid(&clippedRect))
    {
        return 0;
    }

    left = (size_t)(clippedRect.left - bounds->left);
    top = (size_t)(clippedRect.top - bounds->top);
    right = (size_t)(clippedRect.right - bounds->left);
    bottom = (size_t)(clippedRect.bottom - bounds->top);

    return (uint64_t)integralImage[bottom * integralStride + right]
         - (uint64_t)integralImage[top * integralStride + right]
         - (uint64_t)integralImage[bottom * integralStride + left]
         + (uint64_t)integralImage[top * integralStride + left];
}

static bool oberin_ShouldReplaceBestCandidate(
    const OberinWindowPlacementCandidate *bestCandidate,
    const OberinWindowPlacementCandidate *candidate)
{
    if (!bestCandidate->hasValue)
    {
        return true;
    }
    if (candidate->overlapArea != bestCandidate->overlapArea)
    {
        return candidate->overlapArea < bestCandidate->overlapArea;
    }
    if (candidate->distanceSquaredTimes4 != bestCandidate->distanceSquaredTimes4)
    {
        return candidate->distanceSquaredTimes4 < bestCandidate->distanceSquaredTimes4;
    }
    if (candidate->sideRank != bestCandidate->sideRank)
    {
        return candidate->sideRank < bestCandidate->sideRank;
    }
    if (candidate->y != bestCandidate->y)
    {
        return candidate->y < bestCandidate->y;
    }
    return candidate->x < bestCandidate->x;
}

static bool oberin_BuildOccupiedUnionIntegralImage(
    const OberinWindowPlacementRect *bounds,
    const OberinWindowPlacementRect *occupiedRects,
    int occupiedRectCount,
    uint32_t **integralImageOut,
    size_t *integralStrideOut)
{
    const int boundsWidth = bounds->right - bounds->left;
    const int boundsHeight = bounds->bottom - bounds->top;
    const size_t integralStride = (size_t)boundsWidth + 1u;
    const size_t rowCount = (size_t)boundsHeight + 1u;
    const size_t cellCount = integralStride * rowCount;
    int32_t *differenceGrid = NULL;
    uint32_t *integralImage = NULL;

    if (integralImageOut == NULL || integralStrideOut == NULL)
    {
        return false;
    }

    *integralImageOut = NULL;
    *integralStrideOut = 0;

    if (occupiedRects == NULL || occupiedRectCount <= 0)
    {
        return true;
    }

    if (boundsWidth <= 0 || boundsHeight <= 0)
    {
        return false;
    }

    if (integralStride == 0u || rowCount == 0u ||
        integralStride > (SIZE_MAX / rowCount) ||
        cellCount > (SIZE_MAX / sizeof(int32_t)) ||
        cellCount > (SIZE_MAX / sizeof(uint32_t)))
    {
        return false;
    }

    differenceGrid = (int32_t *)calloc(cellCount, sizeof(int32_t));
    integralImage = (uint32_t *)calloc(cellCount, sizeof(uint32_t));
    if (differenceGrid == NULL || integralImage == NULL)
    {
        free(differenceGrid);
        free(integralImage);
        return false;
    }

    for (int rectIndex = 0; rectIndex < occupiedRectCount; ++rectIndex)
    {
        const OberinWindowPlacementRect clippedRect =
            oberin_ClipRectToBounds(&occupiedRects[rectIndex], bounds);

        if (!oberin_IsRectValid(&clippedRect))
        {
            continue;
        }

        const size_t left = (size_t)(clippedRect.left - bounds->left);
        const size_t top = (size_t)(clippedRect.top - bounds->top);
        const size_t right = (size_t)(clippedRect.right - bounds->left);
        const size_t bottom = (size_t)(clippedRect.bottom - bounds->top);

        differenceGrid[top * integralStride + left] += 1;
        differenceGrid[top * integralStride + right] -= 1;
        differenceGrid[bottom * integralStride + left] -= 1;
        differenceGrid[bottom * integralStride + right] += 1;
    }

    for (int y = 0; y < boundsHeight; ++y)
    {
        for (int x = 0; x < boundsWidth; ++x)
        {
            const size_t diffIndex = (size_t)y * integralStride + (size_t)x;
            int32_t activeCoverage = differenceGrid[diffIndex];
            const size_t integralIndex = (size_t)(y + 1) * integralStride + (size_t)(x + 1);

            if (x > 0)
            {
                activeCoverage += differenceGrid[diffIndex - 1u];
            }
            if (y > 0)
            {
                activeCoverage += differenceGrid[diffIndex - integralStride];
            }
            if (x > 0 && y > 0)
            {
                activeCoverage -= differenceGrid[diffIndex - integralStride - 1u];
            }
            differenceGrid[diffIndex] = activeCoverage;

            integralImage[integralIndex] =
                (uint32_t)(activeCoverage > 0 ? 1u : 0u) +
                integralImage[integralIndex - 1u] +
                integralImage[integralIndex - integralStride] -
                integralImage[integralIndex - integralStride - 1u];
        }
    }

    free(differenceGrid);
    *integralImageOut = integralImage;
    *integralStrideOut = integralStride;
    return true;
}

bool oberin_SolveWindowPlacement(
    const OberinWindowPlacementInput *input,
    OberinWindowPlacementResult *output)
{
    OberinWindowPlacementRect resolvedMainWindowRect;
    OberinWindowPlacementAxisDomain xDomain;
    OberinWindowPlacementAxisDomain yDomain;
    OberinWindowPlacementCandidate bestCandidate;
    uint32_t *integralImage = NULL;
    size_t integralStride = 0;
    bool buildOk;

    if (input == NULL || output == NULL || !oberin_IsRectValid(&input->placementBounds))
    {
        return false;
    }

    if (input->newWindowWidth <= 0 || input->newWindowHeight <= 0)
    {
        return false;
    }

    resolvedMainWindowRect = oberin_IsRectValid(&input->mainWindowRect)
        ? input->mainWindowRect
        : input->placementBounds;

    xDomain = oberin_BuildAxisDomain(
        input->placementBounds.left,
        input->placementBounds.right,
        input->newWindowWidth);
    yDomain = oberin_BuildAxisDomain(
        input->placementBounds.top,
        input->placementBounds.bottom,
        input->newWindowHeight);

    buildOk = oberin_BuildOccupiedUnionIntegralImage(
        &input->placementBounds,
        input->occupiedRects,
        input->occupiedRectCount,
        &integralImage,
        &integralStride);
    if (!buildOk)
    {
        return false;
    }

    memset(&bestCandidate, 0, sizeof(bestCandidate));
    for (int candidateY = yDomain.minPosition; candidateY <= yDomain.maxPosition; ++candidateY)
    {
        for (int candidateX = xDomain.minPosition; candidateX <= xDomain.maxPosition; ++candidateX)
        {
            OberinWindowPlacementCandidate candidate;
            candidate.hasValue = true;
            candidate.x = candidateX;
            candidate.y = candidateY;
            candidate.overlapArea = oberin_QueryOccupiedUnionArea(
                integralImage,
                integralStride,
                &input->placementBounds,
                candidateX,
                candidateY,
                input->newWindowWidth,
                input->newWindowHeight);
            candidate.distanceSquaredTimes4 = oberin_ComputeDistanceSquaredTimes4(
                &resolvedMainWindowRect,
                candidateX,
                candidateY,
                input->newWindowWidth,
                input->newWindowHeight);
            candidate.sideRank = oberin_ComputeSideRank(
                &resolvedMainWindowRect,
                candidateX,
                candidateY,
                input->newWindowWidth,
                input->newWindowHeight);

            if (oberin_ShouldReplaceBestCandidate(&bestCandidate, &candidate))
            {
                bestCandidate = candidate;
            }
        }
    }

    free(integralImage);

    if (!bestCandidate.hasValue)
    {
        return false;
    }

    output->x = bestCandidate.x;
    output->y = bestCandidate.y;
    output->fullyFits = xDomain.fullyFits && yDomain.fullyFits;
    output->overlapArea = bestCandidate.overlapArea;
    output->distanceSquaredTimes4 = bestCandidate.distanceSquaredTimes4;

    if (output->fullyFits)
    {
        output->offscreenArea = 0;
    }
    else
    {
        const uint64_t totalArea = (uint64_t)input->newWindowWidth * (uint64_t)input->newWindowHeight;
        const uint64_t visibleArea = oberin_ComputeVisibleArea(
            &input->placementBounds,
            bestCandidate.x,
            bestCandidate.y,
            input->newWindowWidth,
            input->newWindowHeight);
        output->offscreenArea = (visibleArea < totalArea) ? (totalArea - visibleArea) : 0;
    }

    return true;
}
