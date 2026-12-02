#ifndef RECTQUANTUMWELLS_SINGLEWELLSOLVEOPTIONS_HPP
#define RECTQUANTUMWELLS_SINGLEWELLSOLVEOPTIONS_HPP

#include <cstddef>

struct SingleWellSolveOptions {
    double scanStep{}; // Step in the dimensionless variable u.
    double rootTolerance{}; // Tolerance used by the current dichotomy method.
    std::size_t maxRootIterations{}; // Per candidate interval.
    std::size_t maxScanIntervals{}; // Per parity branch.
};

#endif // RECTQUANTUMWELLS_SINGLEWELLSOLVEOPTIONS_HPP
