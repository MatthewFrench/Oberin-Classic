#ifndef WINDOW_PLACEMENT_SOLVER_H
#define WINDOW_PLACEMENT_SOLVER_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Exact pixel-space placement solver for floating windows.
// The solver evaluates every legal integer top-left position inside the
// best-possible search domain and applies the agreed lexicographic rules:
// full fit when possible, otherwise minimal offscreen area, then minimal
// overlap against the occupied union, then minimal center distance, then
// side preference, then stable coordinate fallback.

typedef struct OberinWindowPlacementRect
{
    int left;
    int top;
    int right;
    int bottom;
} OberinWindowPlacementRect;

typedef struct OberinWindowPlacementInput
{
    OberinWindowPlacementRect placementBounds;
    OberinWindowPlacementRect mainWindowRect;
    const OberinWindowPlacementRect *occupiedRects;
    int occupiedRectCount;
    int newWindowWidth;
    int newWindowHeight;
} OberinWindowPlacementInput;

typedef struct OberinWindowPlacementResult
{
    int x;
    int y;
    bool fullyFits;
    uint64_t offscreenArea;
    uint64_t overlapArea;
    uint64_t distanceSquaredTimes4;
} OberinWindowPlacementResult;

bool oberin_SolveWindowPlacement(
    const OberinWindowPlacementInput *input,
    OberinWindowPlacementResult *output);

#ifdef __cplusplus
}
#endif

#endif
