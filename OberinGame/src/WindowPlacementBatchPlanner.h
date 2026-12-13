#ifndef WINDOW_PLACEMENT_BATCH_PLANNER_H
#define WINDOW_PLACEMENT_BATCH_PLANNER_H

#include "WindowPlacementSolver.h"

#ifdef __cplusplus
extern "C" {
#endif

#define OBERIN_WINDOW_PLACEMENT_BATCH_MAX_WINDOWS 32

typedef struct OberinWindowPlacementBatchWindow
{
    int id;
    int width;
    int height;
} OberinWindowPlacementBatchWindow;

typedef struct OberinWindowPlacementBatchPlacement
{
    int id;
    int x;
    int y;
    bool fullyFits;
    uint64_t offscreenArea;
    uint64_t overlapArea;
    uint64_t distanceSquaredTimes4;
} OberinWindowPlacementBatchPlacement;

typedef struct OberinWindowPlacementBatchSummary
{
    uint64_t totalOffscreenArea;
    uint64_t totalOverlapArea;
    uint64_t totalDistanceSquaredTimes4;
    uint64_t totalSideRank;
    uint64_t totalY;
    uint64_t totalX;
    int freeRectCount;
    int largestFreeRectArea;
} OberinWindowPlacementBatchSummary;

typedef struct OberinWindowPlacementBatchInput
{
    OberinWindowPlacementRect placementBounds;
    OberinWindowPlacementRect mainWindowRect;
    const OberinWindowPlacementRect *occupiedRects;
    int occupiedRectCount;
    const OberinWindowPlacementBatchWindow *windows;
    int windowCount;
    int beamWidth;
    int candidateLimit;
} OberinWindowPlacementBatchInput;

bool oberin_SolveBatchWindowPlacement(
    const OberinWindowPlacementBatchInput *input,
    OberinWindowPlacementBatchPlacement *placementsOut,
    OberinWindowPlacementBatchSummary *summaryOut);

#ifdef __cplusplus
}
#endif

#endif
