#ifndef RECTQUANTUMWELLS_SOLVEOPTIONS_HPP
#define RECTQUANTUMWELLS_SOLVEOPTIONS_HPP

#include <cstddef>

/// Accuracy requested by the caller for the physical results.
struct SolveAccuracy {
    double lengthAbsNm{}; // Absolute deviation of a coordinate, including rounding during import.
    double potentialAbsEv{}; // Absolute deviation of a potential, including rounding during import.
    double energyAbsEv{}; // Absolute part of the energy uncertainty.
    double energyRel{}; // Relative part of the energy uncertainty. Zero disables it.
    double matchingResidualAbs{}; // Dimensionless residual after scaling the matching equations.
    double normalizationErrorAbs{}; // Absolute error of the squared norm relative to one.
};

struct SpectrumSearchOptions {
    std::size_t maxRootIterations{}; // Per isolated state.
    std::size_t maxStates{}; // Total number of branches that may be refined.
    std::size_t maxNormalizationPartitions{}; // Per piecewise quadrature, when required.
};

struct SolveOptions {
    SolveAccuracy accuracy;
    SpectrumSearchOptions search;
};

#endif // RECTQUANTUMWELLS_SOLVEOPTIONS_HPP
