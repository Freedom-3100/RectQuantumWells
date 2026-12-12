#include "SpectrumSolver.hpp"

#include "BoundSpectrum.hpp"

#include <cmath>

namespace {
    const char *invalidAccuracy(const SolveAccuracy &accuracy) {
        const auto positive = [](double value) { return std::isfinite(value) && value > 0.0; };
        if (!positive(accuracy.lengthAbsNm)) {
            return "accuracy.lengthAbsNm must be finite and positive";
        }
        if (!positive(accuracy.potentialAbsEv)) {
            return "accuracy.potentialAbsEv must be finite and positive";
        }
        if (!positive(accuracy.energyAbsEv)) {
            return "accuracy.energyAbsEv must be finite and positive";
        }
        if (!std::isfinite(accuracy.energyRel) || accuracy.energyRel < 0.0) {
            return "accuracy.energyRel must be finite and non-negative";
        }
        if (!positive(accuracy.matchingResidualAbs)) {
            return "accuracy.matchingResidualAbs must be finite and positive";
        }
        if (!positive(accuracy.normalizationErrorAbs)) {
            return "accuracy.normalizationErrorAbs must be finite and positive";
        }
        return nullptr;
    }
}

SpectrumResult solve(const QuantumProblem &problem, const SolveOptions &options) {
    const auto &profile = problem.profile();
    const auto walls = profile.GetJumpBoards();
    constexpr std::size_t rectangularWellWallCount = 2;
    std::size_t wells = 0;
    for (const auto &segment : profile.segments()) {
        if (segment.GetPotentialValue() > 0.0) {
            return {SpectrumStatus::UnsupportedProfile, {}, "The current solvers require a non-positive profile"};
        }
        if (segment.GetPotentialValue() < 0.0) {
            ++wells;
        }
    }
    constexpr std::size_t maxWells = 2;
    if (wells == 0 || wells > maxWells) {
        return {SpectrumStatus::UnsupportedProfile, {},
                "The current solvers support one or two rectangular wells"};
    }
    if (const char *error = invalidAccuracy(options.accuracy)) {
        return {SpectrumStatus::InvalidOptions, {}, error};
    }
    if (options.search.maxRootIterations == 0 || options.search.maxStates == 0) {
        return {.status = SpectrumStatus::InvalidOptions, .states = {},
                .diagnostic = "search.maxRootIterations and search.maxStates must be positive",
                .requestedAccuracy = options.accuracy};
    }

    const auto conversionError = problem.profileConversionError();
    const bool lengthExceedsTolerance = conversionError.lengthAbsNm > options.accuracy.lengthAbsNm;
    if (lengthExceedsTolerance || conversionError.potentialAbsEv > options.accuracy.potentialAbsEv) {
        return {
            .status = SpectrumStatus::NumericalLimit,
            .states = {},
            .diagnostic = lengthExceedsTolerance
                ? "Wall construction or import rounding exceeds accuracy.lengthAbsNm"
                : "Imported potential rounding exceeds accuracy.potentialAbsEv",
            .requestedAccuracy = options.accuracy
        };
    }

    const double gamma = Constants::getHbar2Div2M(Constants::UnitSystem::Nano, problem.effectiveMassRatio());
    if (wells == maxWells) {
        constexpr std::size_t minimumQuadraturePartitions = 4; // Two Simpson grids for a Runge estimate.
        if (options.search.maxNormalizationPartitions < minimumQuadraturePartitions) {
            return {.status = SpectrumStatus::InvalidOptions, .states = {},
                    .diagnostic = "search.maxNormalizationPartitions must allow at least two Simpson grids",
                    .requestedAccuracy = options.accuracy};
        }
        return BoundSpectrum::solvePiecewise(profile, gamma, options);
    }

    if (walls.size() != rectangularWellWallCount) {
        return {SpectrumStatus::UnsupportedProfile, {}, "Expected two boundaries for a single well"};
    }
    const double center = std::midpoint(walls.front(), walls.back());
    const double halfWidth = std::midpoint(-walls.front(), walls.back());
    const auto reconstructionError = std::max(std::abs((center - halfWidth) - walls.front()),
                                              std::abs((center + halfWidth) - walls.back()));
    if (reconstructionError > options.accuracy.lengthAbsNm) {
        return {.status = SpectrumStatus::NumericalLimit, .states = {},
                .diagnostic = "Centering the profile exceeds accuracy.lengthAbsNm",
                .requestedAccuracy = options.accuracy};
    }
    auto result = BoundSpectrum::solveSingle(-profile.GetMinPotential(), halfWidth, gamma, options);
    if (center != 0.0) {
        for (auto &state : result.states) {
            if (state.psi) {
                state.psi = [psi = std::move(state.psi), center](double x) { return psi(x - center); };
            }
        }
    }
    return result;
}
