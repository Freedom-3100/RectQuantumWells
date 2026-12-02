#include "SpectrumSolver.hpp"

#include "SingleWellSolver.hpp"

SpectrumResult solve(const QuantumProblem &problem, const SolveOptions &options) {
    const auto &profile = problem.profile();
    const auto walls = profile.GetJumpBoards();
    constexpr std::size_t rectangularWellWallCount = 2;
    // These comparisons define the supported shape of the stored profile.
    if (walls.size() != rectangularWellWallCount || walls.front() != -walls.back() ||
        profile.GetMinPotential() >= 0.0) {
        return {SpectrumStatus::UnsupportedProfile, {},
                "The current solver supports one rectangular well centered at zero"};
    }
    if (!options.singleWell) {
        return {SpectrumStatus::InvalidOptions, {}, "Single-well solver options are required"};
    }

    const SingleWellSolver solver(problem.unitSystem(), problem.effectiveMassRatio());
    return solver.calculateSpectrum({.depth = -profile.GetMinPotential(), .halfWidth = walls.back()},
                                    *options.singleWell);
}
