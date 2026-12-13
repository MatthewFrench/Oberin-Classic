#include "WindowPlacementBatchPlanner.h"

#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define OBERIN_WINDOW_PLACEMENT_BATCH_DEFAULT_BEAM_WIDTH 64
#define OBERIN_WINDOW_PLACEMENT_BATCH_DEFAULT_CANDIDATE_LIMIT 16
#define OBERIN_WINDOW_PLACEMENT_BATCH_FALLBACK_CANDIDATE_LIMIT 4
#define OBERIN_WINDOW_PLACEMENT_BATCH_MAX_CANDIDATES 32

typedef struct OberinBatchOrderedWindow
{
    int originalIndex;
    int id;
    int width;
    int height;
    uint64_t area;
} OberinBatchOrderedWindow;

typedef struct OberinBatchCandidatePlacement
{
    bool used;
    int x;
    int y;
    bool fullyFits;
    uint64_t offscreenArea;
    uint64_t overlapArea;
    uint64_t distanceSquaredTimes4;
    uint8_t sideRank;
} OberinBatchCandidatePlacement;

typedef struct OberinBatchSearchState
{
    int placedCount;
    OberinWindowPlacementBatchPlacement placements[OBERIN_WINDOW_PLACEMENT_BATCH_MAX_WINDOWS];
    uint64_t totalOffscreenArea;
    uint64_t totalOverlapArea;
    uint64_t totalDistanceSquaredTimes4;
    uint64_t totalSideRank;
    uint64_t totalY;
    uint64_t totalX;
    int freeRectCount;
    int largestFreeRectArea;
} OberinBatchSearchState;

typedef struct OberinBatchFreeRectList
{
    OberinWindowPlacementRect *rects;
    int count;
    int capacity;
} OberinBatchFreeRectList;

static int oberin_BatchMaxInt(int a, int b)
{
    return (a > b) ? a : b;
}

static int oberin_BatchMinInt(int a, int b)
{
    return (a < b) ? a : b;
}

static bool oberin_BatchIsRectValid(const OberinWindowPlacementRect *rect)
{
    return rect != NULL && rect->right > rect->left && rect->bottom > rect->top;
}

static OberinWindowPlacementRect oberin_BatchClipRectToBounds(
    const OberinWindowPlacementRect *rect,
    const OberinWindowPlacementRect *bounds)
{
    OberinWindowPlacementRect clipped;
    clipped.left = oberin_BatchMaxInt(rect->left, bounds->left);
    clipped.top = oberin_BatchMaxInt(rect->top, bounds->top);
    clipped.right = oberin_BatchMinInt(rect->right, bounds->right);
    clipped.bottom = oberin_BatchMinInt(rect->bottom, bounds->bottom);
    return clipped;
}

static bool oberin_BatchEnsureFreeRectCapacity(OberinBatchFreeRectList *list, int minimumCapacity)
{
    OberinWindowPlacementRect *grownRects = NULL;
    int nextCapacity = 0;

    if (list == NULL)
    {
        return false;
    }

    if (minimumCapacity <= list->capacity)
    {
        return true;
    }

    nextCapacity = (list->capacity > 0) ? list->capacity : 8;
    while (nextCapacity < minimumCapacity)
    {
        if (nextCapacity > (INT32_MAX / 2))
        {
            nextCapacity = minimumCapacity;
            break;
        }
        nextCapacity *= 2;
    }

    grownRects = (OberinWindowPlacementRect *)realloc(list->rects, (size_t)nextCapacity * sizeof(*grownRects));
    if (grownRects == NULL)
    {
        return false;
    }

    list->rects = grownRects;
    list->capacity = nextCapacity;
    return true;
}

static bool oberin_BatchAppendFreeRect(OberinBatchFreeRectList *list, const OberinWindowPlacementRect *rect)
{
    if (list == NULL || !oberin_BatchIsRectValid(rect))
    {
        return false;
    }

    if (!oberin_BatchEnsureFreeRectCapacity(list, list->count + 1))
    {
        return false;
    }

    list->rects[list->count++] = *rect;
    return true;
}

static bool oberin_BatchRectContains(
    const OberinWindowPlacementRect *outerRect,
    const OberinWindowPlacementRect *innerRect)
{
    return outerRect->left <= innerRect->left &&
           outerRect->top <= innerRect->top &&
           outerRect->right >= innerRect->right &&
           outerRect->bottom >= innerRect->bottom;
}

static void oberin_BatchPruneContainedFreeRects(OberinBatchFreeRectList *list)
{
    if (list == NULL)
    {
        return;
    }

    for (int i = 0; i < list->count; ++i)
    {
        bool removeCurrent = false;
        for (int j = 0; j < list->count; ++j)
        {
            if (i == j)
            {
                continue;
            }
            if (oberin_BatchRectContains(&list->rects[j], &list->rects[i]))
            {
                removeCurrent = true;
                break;
            }
        }

        if (removeCurrent)
        {
            for (int moveIndex = i + 1; moveIndex < list->count; ++moveIndex)
            {
                list->rects[moveIndex - 1] = list->rects[moveIndex];
            }
            list->count--;
            i--;
        }
    }
}

static bool oberin_BatchBuildFreeRects(
    const OberinWindowPlacementRect *bounds,
    const OberinWindowPlacementRect *occupiedRects,
    int occupiedRectCount,
    OberinBatchFreeRectList *freeRectList)
{
    OberinBatchFreeRectList workingList = {NULL, 0, 0};
    OberinBatchFreeRectList nextList = {NULL, 0, 0};

    if (bounds == NULL || freeRectList == NULL || !oberin_BatchIsRectValid(bounds))
    {
        return false;
    }

    if (!oberin_BatchAppendFreeRect(&workingList, bounds))
    {
        return false;
    }

    for (int occupiedIndex = 0; occupiedIndex < occupiedRectCount; ++occupiedIndex)
    {
        const OberinWindowPlacementRect clippedOccupied =
            oberin_BatchClipRectToBounds(&occupiedRects[occupiedIndex], bounds);

        if (!oberin_BatchIsRectValid(&clippedOccupied))
        {
            continue;
        }

        nextList.count = 0;
        for (int freeRectIndex = 0; freeRectIndex < workingList.count; ++freeRectIndex)
        {
            const OberinWindowPlacementRect currentFreeRect = workingList.rects[freeRectIndex];
            const int intersectLeft = oberin_BatchMaxInt(currentFreeRect.left, clippedOccupied.left);
            const int intersectTop = oberin_BatchMaxInt(currentFreeRect.top, clippedOccupied.top);
            const int intersectRight = oberin_BatchMinInt(currentFreeRect.right, clippedOccupied.right);
            const int intersectBottom = oberin_BatchMinInt(currentFreeRect.bottom, clippedOccupied.bottom);

            if (intersectRight <= intersectLeft || intersectBottom <= intersectTop)
            {
                if (!oberin_BatchAppendFreeRect(&nextList, &currentFreeRect))
                {
                    free(workingList.rects);
                    free(nextList.rects);
                    return false;
                }
                continue;
            }

            OberinWindowPlacementRect splitRect;

            splitRect.left = currentFreeRect.left;
            splitRect.top = currentFreeRect.top;
            splitRect.right = currentFreeRect.right;
            splitRect.bottom = clippedOccupied.top;
            if (oberin_BatchIsRectValid(&splitRect) && !oberin_BatchAppendFreeRect(&nextList, &splitRect))
            {
                free(workingList.rects);
                free(nextList.rects);
                return false;
            }

            splitRect.left = currentFreeRect.left;
            splitRect.top = clippedOccupied.bottom;
            splitRect.right = currentFreeRect.right;
            splitRect.bottom = currentFreeRect.bottom;
            if (oberin_BatchIsRectValid(&splitRect) && !oberin_BatchAppendFreeRect(&nextList, &splitRect))
            {
                free(workingList.rects);
                free(nextList.rects);
                return false;
            }

            splitRect.left = currentFreeRect.left;
            splitRect.top = intersectTop;
            splitRect.right = clippedOccupied.left;
            splitRect.bottom = intersectBottom;
            if (oberin_BatchIsRectValid(&splitRect) && !oberin_BatchAppendFreeRect(&nextList, &splitRect))
            {
                free(workingList.rects);
                free(nextList.rects);
                return false;
            }

            splitRect.left = clippedOccupied.right;
            splitRect.top = intersectTop;
            splitRect.right = currentFreeRect.right;
            splitRect.bottom = intersectBottom;
            if (oberin_BatchIsRectValid(&splitRect) && !oberin_BatchAppendFreeRect(&nextList, &splitRect))
            {
                free(workingList.rects);
                free(nextList.rects);
                return false;
            }
        }

        free(workingList.rects);
        workingList = nextList;
        nextList.rects = NULL;
        nextList.count = 0;
        nextList.capacity = 0;
        oberin_BatchPruneContainedFreeRects(&workingList);
    }

    *freeRectList = workingList;
    return true;
}

static uint64_t oberin_BatchComputeDistanceSquaredTimes4(
    const OberinWindowPlacementRect *mainWindowRect,
    int x,
    int y,
    int width,
    int height)
{
    const int64_t mainCenterX2 = (int64_t)mainWindowRect->left + (int64_t)mainWindowRect->right;
    const int64_t mainCenterY2 = (int64_t)mainWindowRect->top + (int64_t)mainWindowRect->bottom;
    const int64_t candidateCenterX2 = (int64_t)(x * 2) + (int64_t)width;
    const int64_t candidateCenterY2 = (int64_t)(y * 2) + (int64_t)height;
    const int64_t deltaX2 = candidateCenterX2 - mainCenterX2;
    const int64_t deltaY2 = candidateCenterY2 - mainCenterY2;

    return (uint64_t)((deltaX2 * deltaX2) + (deltaY2 * deltaY2));
}

static uint8_t oberin_BatchComputeSideRank(
    const OberinWindowPlacementRect *mainWindowRect,
    int x,
    int y,
    int width,
    int height)
{
    const int64_t mainCenterX2 = (int64_t)mainWindowRect->left + (int64_t)mainWindowRect->right;
    const int64_t mainCenterY2 = (int64_t)mainWindowRect->top + (int64_t)mainWindowRect->bottom;
    const int64_t candidateCenterX2 = (int64_t)(x * 2) + (int64_t)width;
    const int64_t candidateCenterY2 = (int64_t)(y * 2) + (int64_t)height;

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

static uint64_t oberin_BatchComputeVisibleArea(
    const OberinWindowPlacementRect *bounds,
    int x,
    int y,
    int width,
    int height)
{
    OberinWindowPlacementRect candidateRect;
    OberinWindowPlacementRect clippedRect;

    candidateRect.left = x;
    candidateRect.top = y;
    candidateRect.right = x + width;
    candidateRect.bottom = y + height;
    clippedRect = oberin_BatchClipRectToBounds(&candidateRect, bounds);

    if (!oberin_BatchIsRectValid(&clippedRect))
    {
        return 0;
    }

    return (uint64_t)(clippedRect.right - clippedRect.left) *
           (uint64_t)(clippedRect.bottom - clippedRect.top);
}

static bool oberin_BatchBuildIntegralImage(
    const OberinWindowPlacementRect *bounds,
    const OberinWindowPlacementRect *occupiedRects,
    int occupiedRectCount,
    uint32_t **integralImageOut,
    size_t *strideOut)
{
    const int boundsWidth = bounds->right - bounds->left;
    const int boundsHeight = bounds->bottom - bounds->top;
    const size_t stride = (size_t)boundsWidth + 1u;
    const size_t rowCount = (size_t)boundsHeight + 1u;
    const size_t cellCount = stride * rowCount;
    int32_t *differenceGrid = NULL;
    uint32_t *integralImage = NULL;

    if (integralImageOut == NULL || strideOut == NULL)
    {
        return false;
    }

    *integralImageOut = NULL;
    *strideOut = 0;

    if (occupiedRects == NULL || occupiedRectCount <= 0)
    {
        return true;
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
            oberin_BatchClipRectToBounds(&occupiedRects[rectIndex], bounds);

        if (!oberin_BatchIsRectValid(&clippedRect))
        {
            continue;
        }

        const size_t left = (size_t)(clippedRect.left - bounds->left);
        const size_t top = (size_t)(clippedRect.top - bounds->top);
        const size_t right = (size_t)(clippedRect.right - bounds->left);
        const size_t bottom = (size_t)(clippedRect.bottom - bounds->top);

        differenceGrid[top * stride + left] += 1;
        differenceGrid[top * stride + right] -= 1;
        differenceGrid[bottom * stride + left] -= 1;
        differenceGrid[bottom * stride + right] += 1;
    }

    for (int y = 0; y < boundsHeight; ++y)
    {
        for (int x = 0; x < boundsWidth; ++x)
        {
            const size_t diffIndex = (size_t)y * stride + (size_t)x;
            int32_t activeCoverage = differenceGrid[diffIndex];
            const size_t integralIndex = (size_t)(y + 1) * stride + (size_t)(x + 1);

            if (x > 0)
            {
                activeCoverage += differenceGrid[diffIndex - 1u];
            }
            if (y > 0)
            {
                activeCoverage += differenceGrid[diffIndex - stride];
            }
            if (x > 0 && y > 0)
            {
                activeCoverage -= differenceGrid[diffIndex - stride - 1u];
            }
            differenceGrid[diffIndex] = activeCoverage;

            integralImage[integralIndex] =
                (uint32_t)(activeCoverage > 0 ? 1u : 0u) +
                integralImage[integralIndex - 1u] +
                integralImage[integralIndex - stride] -
                integralImage[integralIndex - stride - 1u];
        }
    }

    free(differenceGrid);
    *integralImageOut = integralImage;
    *strideOut = stride;
    return true;
}

static uint64_t oberin_BatchQueryOverlapArea(
    const uint32_t *integralImage,
    size_t stride,
    const OberinWindowPlacementRect *bounds,
    int x,
    int y,
    int width,
    int height)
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

    candidateRect.left = x;
    candidateRect.top = y;
    candidateRect.right = x + width;
    candidateRect.bottom = y + height;
    clippedRect = oberin_BatchClipRectToBounds(&candidateRect, bounds);
    if (!oberin_BatchIsRectValid(&clippedRect))
    {
        return 0;
    }

    left = (size_t)(clippedRect.left - bounds->left);
    top = (size_t)(clippedRect.top - bounds->top);
    right = (size_t)(clippedRect.right - bounds->left);
    bottom = (size_t)(clippedRect.bottom - bounds->top);

    return (uint64_t)integralImage[bottom * stride + right]
         - (uint64_t)integralImage[top * stride + right]
         - (uint64_t)integralImage[bottom * stride + left]
         + (uint64_t)integralImage[top * stride + left];
}

static int oberin_BatchCompareCandidatePlacement(
    const OberinBatchCandidatePlacement *candidateA,
    const OberinBatchCandidatePlacement *candidateB)
{
    if (candidateA->offscreenArea != candidateB->offscreenArea)
    {
        return (candidateA->offscreenArea < candidateB->offscreenArea) ? -1 : 1;
    }
    if (candidateA->overlapArea != candidateB->overlapArea)
    {
        return (candidateA->overlapArea < candidateB->overlapArea) ? -1 : 1;
    }
    if (candidateA->distanceSquaredTimes4 != candidateB->distanceSquaredTimes4)
    {
        return (candidateA->distanceSquaredTimes4 < candidateB->distanceSquaredTimes4) ? -1 : 1;
    }
    if (candidateA->sideRank != candidateB->sideRank)
    {
        return (candidateA->sideRank < candidateB->sideRank) ? -1 : 1;
    }
    if (candidateA->y != candidateB->y)
    {
        return (candidateA->y < candidateB->y) ? -1 : 1;
    }
    if (candidateA->x != candidateB->x)
    {
        return (candidateA->x < candidateB->x) ? -1 : 1;
    }
    return 0;
}

static bool oberin_BatchInsertCandidate(
    OberinBatchCandidatePlacement *candidateBuffer,
    int *candidateCount,
    int candidateCapacity,
    const OberinBatchCandidatePlacement *candidate)
{
    if (candidateBuffer == NULL || candidateCount == NULL || candidate == NULL)
    {
        return false;
    }

    for (int index = 0; index < *candidateCount; ++index)
    {
        if (candidateBuffer[index].used &&
            candidateBuffer[index].x == candidate->x &&
            candidateBuffer[index].y == candidate->y)
        {
            if (oberin_BatchCompareCandidatePlacement(candidate, &candidateBuffer[index]) < 0)
            {
                candidateBuffer[index] = *candidate;
                candidateBuffer[index].used = true;
            }
            return true;
        }
    }

    if (*candidateCount < candidateCapacity)
    {
        candidateBuffer[*candidateCount] = *candidate;
        candidateBuffer[*candidateCount].used = true;
        (*candidateCount)++;
    }
    else
    {
        int worstIndex = 0;
        for (int index = 1; index < *candidateCount; ++index)
        {
            if (oberin_BatchCompareCandidatePlacement(&candidateBuffer[worstIndex], &candidateBuffer[index]) < 0)
            {
                worstIndex = index;
            }
        }

        if (oberin_BatchCompareCandidatePlacement(candidate, &candidateBuffer[worstIndex]) < 0)
        {
            candidateBuffer[worstIndex] = *candidate;
            candidateBuffer[worstIndex].used = true;
        }
    }

    for (int outerIndex = 0; outerIndex < *candidateCount; ++outerIndex)
    {
        for (int innerIndex = outerIndex + 1; innerIndex < *candidateCount; ++innerIndex)
        {
            if (oberin_BatchCompareCandidatePlacement(&candidateBuffer[innerIndex], &candidateBuffer[outerIndex]) < 0)
            {
                const OberinBatchCandidatePlacement tempCandidate = candidateBuffer[outerIndex];
                candidateBuffer[outerIndex] = candidateBuffer[innerIndex];
                candidateBuffer[innerIndex] = tempCandidate;
            }
        }
    }

    return true;
}

static void oberin_BatchBuildAxisDomain(
    int boundsMin,
    int boundsMax,
    int windowSize,
    int *minPositionOut,
    int *maxPositionOut)
{
    if (windowSize <= (boundsMax - boundsMin))
    {
        *minPositionOut = boundsMin;
        *maxPositionOut = boundsMax - windowSize;
    }
    else
    {
        *minPositionOut = boundsMax - windowSize;
        *maxPositionOut = boundsMin;
    }
}

static int oberin_BatchClampPosition(int value, int minimumValue, int maximumValue)
{
    if (value < minimumValue)
    {
        return minimumValue;
    }
    if (value > maximumValue)
    {
        return maximumValue;
    }
    return value;
}

static bool oberin_BatchCollectOccupiedRectsForState(
    const OberinWindowPlacementBatchInput *input,
    const OberinBatchOrderedWindow *orderedWindows,
    const OberinBatchSearchState *state,
    OberinWindowPlacementRect *occupiedBuffer,
    int *occupiedCountOut)
{
    int occupiedCount = 0;

    if (input == NULL || orderedWindows == NULL || state == NULL || occupiedBuffer == NULL || occupiedCountOut == NULL)
    {
        return false;
    }

    for (int rectIndex = 0; rectIndex < input->occupiedRectCount; ++rectIndex)
    {
        const OberinWindowPlacementRect clippedRect =
            oberin_BatchClipRectToBounds(&input->occupiedRects[rectIndex], &input->placementBounds);
        if (!oberin_BatchIsRectValid(&clippedRect))
        {
            continue;
        }

        occupiedBuffer[occupiedCount++] = clippedRect;
    }

    for (int placementIndex = 0; placementIndex < state->placedCount; ++placementIndex)
    {
        OberinWindowPlacementRect placedRect;
        const OberinWindowPlacementBatchPlacement *placedPlacement = &state->placements[placementIndex];
        const OberinBatchOrderedWindow *orderedWindow = &orderedWindows[placementIndex];

        placedRect.left = placedPlacement->x;
        placedRect.top = placedPlacement->y;
        placedRect.right = placedPlacement->x + orderedWindow->width;
        placedRect.bottom = placedPlacement->y + orderedWindow->height;
        placedRect = oberin_BatchClipRectToBounds(&placedRect, &input->placementBounds);
        if (!oberin_BatchIsRectValid(&placedRect))
        {
            continue;
        }

        occupiedBuffer[occupiedCount++] = placedRect;
    }

    *occupiedCountOut = occupiedCount;
    return true;
}

static bool oberin_BatchGenerateFitCandidates(
    const OberinWindowPlacementBatchInput *input,
    const OberinBatchOrderedWindow *window,
    const OberinWindowPlacementRect *occupiedRects,
    int occupiedRectCount,
    OberinBatchCandidatePlacement *candidateBuffer,
    int *candidateCount,
    int candidateCapacity)
{
    OberinBatchFreeRectList freeRectList = {NULL, 0, 0};

    if (!oberin_BatchBuildFreeRects(&input->placementBounds, occupiedRects, occupiedRectCount, &freeRectList))
    {
        return false;
    }

    for (int freeRectIndex = 0; freeRectIndex < freeRectList.count; ++freeRectIndex)
    {
        const OberinWindowPlacementRect freeRect = freeRectList.rects[freeRectIndex];
        const int freeRectWidth = freeRect.right - freeRect.left;
        const int freeRectHeight = freeRect.bottom - freeRect.top;
        if (freeRectWidth < window->width || freeRectHeight < window->height)
        {
            continue;
        }

        const int cornerX[4] = {
            freeRect.left,
            freeRect.right - window->width,
            freeRect.left,
            freeRect.right - window->width
        };
        const int cornerY[4] = {
            freeRect.top,
            freeRect.top,
            freeRect.bottom - window->height,
            freeRect.bottom - window->height
        };

        for (int cornerIndex = 0; cornerIndex < 4; ++cornerIndex)
        {
            OberinBatchCandidatePlacement candidate;
            candidate.used = true;
            candidate.x = cornerX[cornerIndex];
            candidate.y = cornerY[cornerIndex];
            candidate.fullyFits = true;
            candidate.offscreenArea = 0;
            candidate.overlapArea = 0;
            candidate.distanceSquaredTimes4 = oberin_BatchComputeDistanceSquaredTimes4(
                &input->mainWindowRect,
                candidate.x,
                candidate.y,
                window->width,
                window->height);
            candidate.sideRank = oberin_BatchComputeSideRank(
                &input->mainWindowRect,
                candidate.x,
                candidate.y,
                window->width,
                window->height);

            if (!oberin_BatchInsertCandidate(candidateBuffer, candidateCount, candidateCapacity, &candidate))
            {
                free(freeRectList.rects);
                return false;
            }
        }
    }

    free(freeRectList.rects);
    return true;
}

static bool oberin_BatchGenerateFallbackCandidates(
    const OberinWindowPlacementBatchInput *input,
    const OberinBatchOrderedWindow *window,
    const OberinWindowPlacementRect *occupiedRects,
    int occupiedRectCount,
    OberinBatchCandidatePlacement *candidateBuffer,
    int *candidateCount,
    int candidateCapacity)
{
    const int anchorCapacity = ((occupiedRectCount + 2) * 2) + 4;
    int *xAnchors = NULL;
    int *yAnchors = NULL;
    int xAnchorCount = 0;
    int yAnchorCount = 0;
    uint32_t *integralImage = NULL;
    size_t integralStride = 0;
    int minX = 0;
    int maxX = 0;
    int minY = 0;
    int maxY = 0;

    xAnchors = (int *)calloc((size_t)anchorCapacity, sizeof(int));
    yAnchors = (int *)calloc((size_t)anchorCapacity, sizeof(int));
    if (xAnchors == NULL || yAnchors == NULL)
    {
        free(xAnchors);
        free(yAnchors);
        return false;
    }

    oberin_BatchBuildAxisDomain(
        input->placementBounds.left,
        input->placementBounds.right,
        window->width,
        &minX,
        &maxX);
    oberin_BatchBuildAxisDomain(
        input->placementBounds.top,
        input->placementBounds.bottom,
        window->height,
        &minY,
        &maxY);

    xAnchors[xAnchorCount++] = minX;
    xAnchors[xAnchorCount++] = maxX;
    xAnchors[xAnchorCount++] = oberin_BatchClampPosition(input->mainWindowRect.left - window->width, minX, maxX);
    xAnchors[xAnchorCount++] = oberin_BatchClampPosition(input->mainWindowRect.right, minX, maxX);

    yAnchors[yAnchorCount++] = minY;
    yAnchors[yAnchorCount++] = maxY;
    yAnchors[yAnchorCount++] = oberin_BatchClampPosition(input->mainWindowRect.top - window->height, minY, maxY);
    yAnchors[yAnchorCount++] = oberin_BatchClampPosition(input->mainWindowRect.bottom, minY, maxY);

    for (int rectIndex = 0; rectIndex < occupiedRectCount; ++rectIndex)
    {
        xAnchors[xAnchorCount++] = oberin_BatchClampPosition(occupiedRects[rectIndex].left - window->width, minX, maxX);
        xAnchors[xAnchorCount++] = oberin_BatchClampPosition(occupiedRects[rectIndex].right, minX, maxX);
        yAnchors[yAnchorCount++] = oberin_BatchClampPosition(occupiedRects[rectIndex].top - window->height, minY, maxY);
        yAnchors[yAnchorCount++] = oberin_BatchClampPosition(occupiedRects[rectIndex].bottom, minY, maxY);
    }

    if (!oberin_BatchBuildIntegralImage(&input->placementBounds, occupiedRects, occupiedRectCount, &integralImage, &integralStride))
    {
        free(xAnchors);
        free(yAnchors);
        return false;
    }

    for (int xIndex = 0; xIndex < xAnchorCount; ++xIndex)
    {
        for (int yIndex = 0; yIndex < yAnchorCount; ++yIndex)
        {
            OberinBatchCandidatePlacement candidate;
            const uint64_t visibleArea = oberin_BatchComputeVisibleArea(
                &input->placementBounds,
                xAnchors[xIndex],
                yAnchors[yIndex],
                window->width,
                window->height);
            const uint64_t totalArea = (uint64_t)window->width * (uint64_t)window->height;

            candidate.used = true;
            candidate.x = xAnchors[xIndex];
            candidate.y = yAnchors[yIndex];
            candidate.fullyFits = (visibleArea == totalArea);
            candidate.offscreenArea = (visibleArea < totalArea) ? (totalArea - visibleArea) : 0;
            candidate.overlapArea = oberin_BatchQueryOverlapArea(
                integralImage,
                integralStride,
                &input->placementBounds,
                candidate.x,
                candidate.y,
                window->width,
                window->height);
            candidate.distanceSquaredTimes4 = oberin_BatchComputeDistanceSquaredTimes4(
                &input->mainWindowRect,
                candidate.x,
                candidate.y,
                window->width,
                window->height);
            candidate.sideRank = oberin_BatchComputeSideRank(
                &input->mainWindowRect,
                candidate.x,
                candidate.y,
                window->width,
                window->height);

            if (!oberin_BatchInsertCandidate(candidateBuffer, candidateCount, candidateCapacity, &candidate))
            {
                free(xAnchors);
                free(yAnchors);
                free(integralImage);
                return false;
            }
        }
    }

    {
        OberinWindowPlacementInput singleInput;
        OberinWindowPlacementResult singleResult;
        OberinBatchCandidatePlacement candidate;

        singleInput.placementBounds = input->placementBounds;
        singleInput.mainWindowRect = input->mainWindowRect;
        singleInput.occupiedRects = occupiedRects;
        singleInput.occupiedRectCount = occupiedRectCount;
        singleInput.newWindowWidth = window->width;
        singleInput.newWindowHeight = window->height;

        if (oberin_SolveWindowPlacement(&singleInput, &singleResult))
        {
            candidate.used = true;
            candidate.x = singleResult.x;
            candidate.y = singleResult.y;
            candidate.fullyFits = singleResult.fullyFits;
            candidate.offscreenArea = singleResult.offscreenArea;
            candidate.overlapArea = singleResult.overlapArea;
            candidate.distanceSquaredTimes4 = singleResult.distanceSquaredTimes4;
            candidate.sideRank = oberin_BatchComputeSideRank(
                &input->mainWindowRect,
                candidate.x,
                candidate.y,
                window->width,
                window->height);
            if (!oberin_BatchInsertCandidate(candidateBuffer, candidateCount, candidateCapacity, &candidate))
            {
                free(xAnchors);
                free(yAnchors);
                free(integralImage);
                return false;
            }
        }
    }

    free(xAnchors);
    free(yAnchors);
    free(integralImage);
    return true;
}

static int oberin_BatchComputeFreeRectMetrics(
    const OberinWindowPlacementRect *bounds,
    const OberinWindowPlacementRect *occupiedRects,
    int occupiedRectCount,
    int *largestFreeRectAreaOut)
{
    OberinBatchFreeRectList freeRectList = {NULL, 0, 0};
    int largestFreeRectArea = 0;

    if (largestFreeRectAreaOut == NULL)
    {
        return -1;
    }

    if (!oberin_BatchBuildFreeRects(bounds, occupiedRects, occupiedRectCount, &freeRectList))
    {
        return -1;
    }

    for (int freeRectIndex = 0; freeRectIndex < freeRectList.count; ++freeRectIndex)
    {
        const int freeRectArea =
            (freeRectList.rects[freeRectIndex].right - freeRectList.rects[freeRectIndex].left) *
            (freeRectList.rects[freeRectIndex].bottom - freeRectList.rects[freeRectIndex].top);
        if (freeRectArea > largestFreeRectArea)
        {
            largestFreeRectArea = freeRectArea;
        }
    }

    *largestFreeRectAreaOut = largestFreeRectArea;
    free(freeRectList.rects);
    return freeRectList.count;
}

static int oberin_BatchCompareStates(
    const OberinBatchSearchState *stateA,
    const OberinBatchSearchState *stateB)
{
    if (stateA->totalOffscreenArea != stateB->totalOffscreenArea)
    {
        return (stateA->totalOffscreenArea < stateB->totalOffscreenArea) ? -1 : 1;
    }
    if (stateA->totalOverlapArea != stateB->totalOverlapArea)
    {
        return (stateA->totalOverlapArea < stateB->totalOverlapArea) ? -1 : 1;
    }
    if (stateA->freeRectCount != stateB->freeRectCount)
    {
        return (stateA->freeRectCount < stateB->freeRectCount) ? -1 : 1;
    }
    if (stateA->largestFreeRectArea != stateB->largestFreeRectArea)
    {
        return (stateA->largestFreeRectArea > stateB->largestFreeRectArea) ? -1 : 1;
    }
    if (stateA->totalDistanceSquaredTimes4 != stateB->totalDistanceSquaredTimes4)
    {
        return (stateA->totalDistanceSquaredTimes4 < stateB->totalDistanceSquaredTimes4) ? -1 : 1;
    }
    if (stateA->totalSideRank != stateB->totalSideRank)
    {
        return (stateA->totalSideRank < stateB->totalSideRank) ? -1 : 1;
    }
    if (stateA->totalY != stateB->totalY)
    {
        return (stateA->totalY < stateB->totalY) ? -1 : 1;
    }
    if (stateA->totalX != stateB->totalX)
    {
        return (stateA->totalX < stateB->totalX) ? -1 : 1;
    }
    return 0;
}

static int oberin_BatchCompareOrderedWindows(
    const void *a,
    const void *b)
{
    const OberinBatchOrderedWindow *windowA = (const OberinBatchOrderedWindow *)a;
    const OberinBatchOrderedWindow *windowB = (const OberinBatchOrderedWindow *)b;

    if (windowA->area != windowB->area)
    {
        return (windowA->area > windowB->area) ? -1 : 1;
    }
    if (windowA->height != windowB->height)
    {
        return (windowA->height > windowB->height) ? -1 : 1;
    }
    if (windowA->width != windowB->width)
    {
        return (windowA->width > windowB->width) ? -1 : 1;
    }
    if (windowA->id != windowB->id)
    {
        return (windowA->id < windowB->id) ? -1 : 1;
    }
    return 0;
}

bool oberin_SolveBatchWindowPlacement(
    const OberinWindowPlacementBatchInput *input,
    OberinWindowPlacementBatchPlacement *placementsOut,
    OberinWindowPlacementBatchSummary *summaryOut)
{
    int beamWidth = 0;
    int candidateLimit = 0;
    OberinBatchOrderedWindow orderedWindows[OBERIN_WINDOW_PLACEMENT_BATCH_MAX_WINDOWS];
    OberinBatchSearchState *currentBeam = NULL;
    OberinBatchSearchState *nextBeam = NULL;
    int currentBeamCount = 0;

    if (input == NULL || placementsOut == NULL || !oberin_BatchIsRectValid(&input->placementBounds))
    {
        return false;
    }
    if (input->windowCount < 0 || input->windowCount > OBERIN_WINDOW_PLACEMENT_BATCH_MAX_WINDOWS)
    {
        return false;
    }

    beamWidth = (input->beamWidth > 0) ? input->beamWidth : OBERIN_WINDOW_PLACEMENT_BATCH_DEFAULT_BEAM_WIDTH;
    candidateLimit = (input->candidateLimit > 0) ? input->candidateLimit : OBERIN_WINDOW_PLACEMENT_BATCH_DEFAULT_CANDIDATE_LIMIT;
    if (candidateLimit > (OBERIN_WINDOW_PLACEMENT_BATCH_MAX_CANDIDATES - OBERIN_WINDOW_PLACEMENT_BATCH_FALLBACK_CANDIDATE_LIMIT))
    {
        candidateLimit = OBERIN_WINDOW_PLACEMENT_BATCH_MAX_CANDIDATES - OBERIN_WINDOW_PLACEMENT_BATCH_FALLBACK_CANDIDATE_LIMIT;
    }

    if (input->windowCount == 0)
    {
        if (summaryOut != NULL)
        {
            memset(summaryOut, 0, sizeof(*summaryOut));
        }
        return true;
    }

    for (int windowIndex = 0; windowIndex < input->windowCount; ++windowIndex)
    {
        orderedWindows[windowIndex].originalIndex = windowIndex;
        orderedWindows[windowIndex].id = input->windows[windowIndex].id;
        orderedWindows[windowIndex].width = input->windows[windowIndex].width;
        orderedWindows[windowIndex].height = input->windows[windowIndex].height;
        orderedWindows[windowIndex].area =
            (uint64_t)input->windows[windowIndex].width * (uint64_t)input->windows[windowIndex].height;
    }
    qsort(orderedWindows, (size_t)input->windowCount, sizeof(orderedWindows[0]), oberin_BatchCompareOrderedWindows);

    currentBeam = (OberinBatchSearchState *)calloc((size_t)beamWidth, sizeof(*currentBeam));
    nextBeam = (OberinBatchSearchState *)calloc((size_t)beamWidth * (size_t)OBERIN_WINDOW_PLACEMENT_BATCH_MAX_CANDIDATES, sizeof(*nextBeam));
    if (currentBeam == NULL || nextBeam == NULL)
    {
        free(currentBeam);
        free(nextBeam);
        return false;
    }

    memset(&currentBeam[0], 0, sizeof(currentBeam[0]));
    currentBeam[0].freeRectCount = oberin_BatchComputeFreeRectMetrics(
        &input->placementBounds,
        input->occupiedRects,
        input->occupiedRectCount,
        &currentBeam[0].largestFreeRectArea);
    currentBeamCount = 1;

    for (int depth = 0; depth < input->windowCount; ++depth)
    {
        int nextBeamCount = 0;

        for (int stateIndex = 0; stateIndex < currentBeamCount; ++stateIndex)
        {
            const OberinBatchSearchState *state = &currentBeam[stateIndex];
            OberinWindowPlacementRect occupiedRects[
                OBERIN_WINDOW_PLACEMENT_BATCH_MAX_WINDOWS + OBERIN_WINDOW_PLACEMENT_BATCH_MAX_WINDOWS];
            int occupiedRectCount = 0;
            OberinBatchCandidatePlacement candidates[OBERIN_WINDOW_PLACEMENT_BATCH_MAX_CANDIDATES];
            int candidateCount = 0;

            if (!oberin_BatchCollectOccupiedRectsForState(
                    input,
                    orderedWindows,
                    state,
                    occupiedRects,
                    &occupiedRectCount))
            {
                free(currentBeam);
                free(nextBeam);
                return false;
            }

            if (!oberin_BatchGenerateFitCandidates(
                    input,
                    &orderedWindows[depth],
                    occupiedRects,
                    occupiedRectCount,
                    candidates,
                    &candidateCount,
                    candidateLimit))
            {
                free(currentBeam);
                free(nextBeam);
                return false;
            }

            if (!oberin_BatchGenerateFallbackCandidates(
                    input,
                    &orderedWindows[depth],
                    occupiedRects,
                    occupiedRectCount,
                    candidates,
                    &candidateCount,
                    candidateLimit + OBERIN_WINDOW_PLACEMENT_BATCH_FALLBACK_CANDIDATE_LIMIT))
            {
                free(currentBeam);
                free(nextBeam);
                return false;
            }

            for (int candidateIndex = 0; candidateIndex < candidateCount; ++candidateIndex)
            {
                OberinBatchSearchState expandedState = *state;
                OberinWindowPlacementRect nextOccupiedRects[
                    OBERIN_WINDOW_PLACEMENT_BATCH_MAX_WINDOWS + OBERIN_WINDOW_PLACEMENT_BATCH_MAX_WINDOWS];
                int nextOccupiedCount = 0;
                int largestFreeRectArea = 0;

                expandedState.placements[depth].id = orderedWindows[depth].id;
                expandedState.placements[depth].x = candidates[candidateIndex].x;
                expandedState.placements[depth].y = candidates[candidateIndex].y;
                expandedState.placements[depth].fullyFits = candidates[candidateIndex].fullyFits;
                expandedState.placements[depth].offscreenArea = candidates[candidateIndex].offscreenArea;
                expandedState.placements[depth].overlapArea = candidates[candidateIndex].overlapArea;
                expandedState.placements[depth].distanceSquaredTimes4 = candidates[candidateIndex].distanceSquaredTimes4;
                expandedState.placedCount = depth + 1;
                expandedState.totalOffscreenArea += candidates[candidateIndex].offscreenArea;
                expandedState.totalOverlapArea += candidates[candidateIndex].overlapArea;
                expandedState.totalDistanceSquaredTimes4 += candidates[candidateIndex].distanceSquaredTimes4;
                expandedState.totalSideRank += candidates[candidateIndex].sideRank;
                expandedState.totalY += (uint64_t)candidates[candidateIndex].y;
                expandedState.totalX += (uint64_t)candidates[candidateIndex].x;

                if (!oberin_BatchCollectOccupiedRectsForState(
                        input,
                        orderedWindows,
                        &expandedState,
                        nextOccupiedRects,
                        &nextOccupiedCount))
                {
                    free(currentBeam);
                    free(nextBeam);
                    return false;
                }

                expandedState.freeRectCount = oberin_BatchComputeFreeRectMetrics(
                    &input->placementBounds,
                    nextOccupiedRects,
                    nextOccupiedCount,
                    &largestFreeRectArea);
                expandedState.largestFreeRectArea = largestFreeRectArea;

                if (nextBeamCount < (beamWidth * OBERIN_WINDOW_PLACEMENT_BATCH_MAX_CANDIDATES))
                {
                    nextBeam[nextBeamCount++] = expandedState;
                }
            }
        }

        if (nextBeamCount == 0)
        {
            free(currentBeam);
            free(nextBeam);
            return false;
        }

        for (int outerIndex = 0; outerIndex < nextBeamCount; ++outerIndex)
        {
            for (int innerIndex = outerIndex + 1; innerIndex < nextBeamCount; ++innerIndex)
            {
                if (oberin_BatchCompareStates(&nextBeam[innerIndex], &nextBeam[outerIndex]) < 0)
                {
                    const OberinBatchSearchState tempState = nextBeam[outerIndex];
                    nextBeam[outerIndex] = nextBeam[innerIndex];
                    nextBeam[innerIndex] = tempState;
                }
            }
        }

        currentBeamCount = oberin_BatchMinInt(nextBeamCount, beamWidth);
        for (int stateIndex = 0; stateIndex < currentBeamCount; ++stateIndex)
        {
            currentBeam[stateIndex] = nextBeam[stateIndex];
        }
    }

    {
        const OberinBatchSearchState *bestState = &currentBeam[0];
        for (int placementIndex = 0; placementIndex < input->windowCount; ++placementIndex)
        {
            const int originalIndex = orderedWindows[placementIndex].originalIndex;
            placementsOut[originalIndex] = bestState->placements[placementIndex];
        }
        if (summaryOut != NULL)
        {
            summaryOut->totalOffscreenArea = bestState->totalOffscreenArea;
            summaryOut->totalOverlapArea = bestState->totalOverlapArea;
            summaryOut->totalDistanceSquaredTimes4 = bestState->totalDistanceSquaredTimes4;
            summaryOut->totalSideRank = bestState->totalSideRank;
            summaryOut->totalY = bestState->totalY;
            summaryOut->totalX = bestState->totalX;
            summaryOut->freeRectCount = bestState->freeRectCount;
            summaryOut->largestFreeRectArea = bestState->largestFreeRectArea;
        }
    }

    free(currentBeam);
    free(nextBeam);
    return true;
}
