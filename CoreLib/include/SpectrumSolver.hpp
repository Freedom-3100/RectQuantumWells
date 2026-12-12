#ifndef RECTQUANTUMWELLS_SPECTRUMSOLVER_HPP
#define RECTQUANTUMWELLS_SPECTRUMSOLVER_HPP

#include "QuantumProblem.hpp"
#include "SolveOptions.hpp"
#include "SpectrumResult.hpp"

/// Returns energies in eV and psi in nm^(-1/2), evaluated at coordinates in nm.
[[nodiscard]] SpectrumResult solve(const QuantumProblem &problem, const SolveOptions &options);

#endif // RECTQUANTUMWELLS_SPECTRUMSOLVER_HPP
