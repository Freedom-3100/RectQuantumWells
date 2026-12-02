#ifndef RECTQUANTUMWELLS_SPECTRUMSOLVER_HPP
#define RECTQUANTUMWELLS_SPECTRUMSOLVER_HPP

#include <optional>

#include "QuantumProblem.hpp"
#include "SingleWellSolveOptions.hpp"
#include "SpectrumResult.hpp"

struct SolveOptions {
    std::optional<SingleWellSolveOptions> singleWell;
};

/// Energies and the coordinate passed to psi use the units of problem.
[[nodiscard]] SpectrumResult solve(const QuantumProblem &problem, const SolveOptions &options);

#endif // RECTQUANTUMWELLS_SPECTRUMSOLVER_HPP
