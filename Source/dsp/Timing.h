#pragma once
#include <algorithm>
#include <cmath>

// ============================================================================
//  Tempo divisions. Suite convention (SynchroComp 5000 / SynchroDoppler 5050):
//  a grid parameter plus a separate STR / T / D "feel" parameter.
//
//  "1/N" is always a whole note divided by N, whatever the time signature:
//      1/28 = 4/28 quarter notes = a septuplet 16th = 71.43 ms at 120 BPM.
//  Only the "bars" entries depend on the time signature.
//
//  THE LIST IS FROZEN. Hosts store choice automation as index / (count - 1), so
//  adding or reordering entries would shift every recorded automation lane.
// ============================================================================
namespace Doppel::timing
{
inline constexpr int kBars[] = { 8, 4, 2, 1 };
inline constexpr int kDens[] = { 2, 3, 4, 5, 6, 7, 8, 9, 10, 12, 14, 16, 18, 20, 24, 28, 32, 40, 48, 56, 64, 96, 128 };
inline constexpr int kNumBars = 4, kNumDens = 23, kNumGrid = kNumBars + kNumDens;

enum Feel { Straight = 0, Triplet = 1, Dotted = 2 };

/** Grid index for 1/den, or -1 when it isn't in the list. */
constexpr int gridForDenominator (int den) noexcept
{
    for (int i = 0; i < kNumDens; ++i) if (kDens[i] == den) return kNumBars + i;
    return -1;
}
constexpr int gridForBars (int bars) noexcept
{
    for (int i = 0; i < kNumBars; ++i) if (kBars[i] == bars) return i;
    return -1;
}

/** Length in quarter notes. */
inline double quarterNotes (int grid, int feel, double quartersPerBar) noexcept
{
    grid = std::clamp (grid, 0, kNumGrid - 1);
    double qn = grid < kNumBars ? kBars[grid] * std::max (0.25, quartersPerBar)
                                : 4.0 / (double) kDens[grid - kNumBars];
    if (feel == Triplet) qn *= 2.0 / 3.0;
    if (feel == Dotted)  qn *= 1.5;
    return qn;
}

inline double seconds (int grid, int feel, double quartersPerBar, double bpm) noexcept
{
    return quarterNotes (grid, feel, quartersPerBar) * 60.0 / std::clamp (bpm, 20.0, 999.0);
}
} // namespace Doppel::timing
