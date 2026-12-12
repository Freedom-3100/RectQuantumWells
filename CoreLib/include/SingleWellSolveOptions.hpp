#ifndef RECTQUANTUMWELLS_SINGLEWELLSOLVEOPTIONS_HPP
#define RECTQUANTUMWELLS_SINGLEWELLSOLVEOPTIONS_HPP

#include <cstddef>

struct SingleWellSolveOptions {
    double scanStep{}; // Step in the dimensionless variable u.
    double rootTolerance{}; // Maximum distance in u from the estimate to either interval endpoint.
    std::size_t maxRootIterations{}; // Per candidate interval.
    std::size_t maxScanIntervals{}; // Per parity branch.
    std::size_t normalizationPartitions{}; // Even, fixed number for the current Simpson quadrature.
    double scanBoundaryOffsetU{}; // Excludes the endpoints of the current scan domain.

    [[nodiscard]] const char *validationError() const;
};

#endif // RECTQUANTUMWELLS_SINGLEWELLSOLVEOPTIONS_HPP
