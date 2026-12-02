#ifndef RECTQUANTUMWELLS_SPECTRUMSOLVER_HPP
#define RECTQUANTUMWELLS_SPECTRUMSOLVER_HPP

#include <cstddef>

#include "QuantumProblem.hpp"
#include "SpectrumResult.hpp"

struct SolveOptions {
    double scanStep{}; // Step in the dimensionless variable u.
    double rootTolerance{}; // The tolerance used by the current dichotomy method.
    std::size_t maxRootIterations{}; // Per candidate interval.
    std::size_t maxScanIntervals{}; // Maximum number of grid intervals per parity.
};

/// Energies and the coordinate passed to psi use the units of problem.
[[nodiscard]] SpectrumResult solve(const QuantumProblem &problem, const SolveOptions &options);

#endif // RECTQUANTUMWELLS_SPECTRUMSOLVER_HPP
