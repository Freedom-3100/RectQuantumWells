#include "SpectrumSolver.hpp"

#include "SingleWellSolver.hpp"

#include <cmath>

SpectrumResult solve(const QuantumProblem &problem, const SolveOptions &options) {
    if (!std::isfinite(options.scanStep) || options.scanStep <= 0.0) {
        return {SpectrumStatus::InvalidOptions, {}, "scanStep must be finite and positive"};
    }
    if (!std::isfinite(options.rootTolerance) || options.rootTolerance <= 0.0) {
        return {SpectrumStatus::InvalidOptions, {}, "rootTolerance must be finite and positive"};
    }
    if (options.maxRootIterations == 0) {
        return {SpectrumStatus::InvalidOptions, {}, "maxRootIterations must be positive"};
    }
    if (options.maxScanIntervals == 0) {
        return {SpectrumStatus::InvalidOptions, {}, "maxScanIntervals must be positive"};
    }

    const auto &profile = problem.profile();
    const auto walls = profile.GetJumpBoards();
    constexpr std::size_t rectangularWellWallCount = 2;
    // These comparisons define the supported shape of the stored profile.
    if (walls.size() != rectangularWellWallCount || walls.front() != -walls.back() ||
        profile.GetMinPotential() >= 0.0) {
        return {SpectrumStatus::UnsupportedProfile, {},
                "The current solver supports one rectangular well centered at zero"};
    }

    const SingleWellSolver solver(problem.unitSystem(), problem.effectiveMassRatio());
    return solver.calculateSpectrum(-profile.GetMinPotential(), walls.back(), options);
}
