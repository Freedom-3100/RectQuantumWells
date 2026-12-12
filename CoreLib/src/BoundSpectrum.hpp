#ifndef RECTQUANTUMWELLS_BOUNDSPECTRUM_HPP
#define RECTQUANTUMWELLS_BOUNDSPECTRUM_HPP

#include "EqSolver.hpp"
#include "QuantumProblem.hpp"
#include "SpectrumResult.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

namespace BoundSpectrum {
    [[nodiscard]] SpectrumResult solveSingle(double depthEv, double halfWidthNm, double gamma,
                                             const SolveOptions &options);
    [[nodiscard]] SpectrumResult solvePiecewise(const PotentialProfile &profile, double gamma,
                                                const SolveOptions &options);

    inline constexpr double finestCoordinateTolerance = std::numeric_limits<double>::denorm_min();

    [[nodiscard]] inline double ulp(double value) {
        return std::max(finestCoordinateTolerance, std::abs(value - std::nextafter(value, 0.0)));
    }

    [[nodiscard]] inline bool usableBracket(RootSolveStatus status) {
        return status == RootSolveStatus::ExactRoot || status == RootSolveStatus::Converged ||
               status == RootSolveStatus::PrecisionLimit || status == RootSolveStatus::IterationLimit;
    }

    [[nodiscard]] inline RootInterval<double> outwardEnergyInterval(double a, double b, double roundoffEv) {
        const auto [left, right] = std::minmax(a, b);
        constexpr double infinity = std::numeric_limits<double>::infinity();
        return {std::nextafter(left - roundoffEv, -infinity),
                std::min(0.0, std::nextafter(right + roundoffEv, infinity))};
    }

    [[nodiscard]] inline double energyRadius(double energy, RootInterval<double> interval) {
        return std::max(energy - interval.left, interval.right - energy);
    }

    [[nodiscard]] inline bool meetsEnergyTolerance(double energy, RootInterval<double> interval,
                                                    const SolveAccuracy &accuracy) {
        const double tolerance = std::max(accuracy.energyAbsEv, accuracy.energyRel * std::abs(energy));
        return std::isfinite(interval.left) && std::isfinite(interval.right) && interval.left <= energy &&
               energy <= interval.right && energyRadius(energy, interval) <= tolerance;
    }

    [[nodiscard]] inline SpectrumResult startResult(const SolveOptions &options) {
        return {.status = SpectrumStatus::Complete, .states = {}, .diagnostic = {},
                .requestedAccuracy = options.accuracy, .appliedSearchOptions = options.search};
    }

    inline void finish(SpectrumResult &result) {
        std::ranges::stable_sort(result.states, {}, &SpectrumState::energy);
        bool missingWave = false;
        std::vector<RootInterval<double>> bounds;
        bounds.reserve(result.states.size());
        for (const auto &state : result.states) {
            missingWave |= !state.psi;
            bounds.push_back(*state.energyIntervalEv);
        }
        std::ranges::sort(bounds, {}, &RootInterval<double>::left);
        std::size_t first = 0;
        while (first < bounds.size()) {
            const auto interval = bounds[first];
            double right = interval.right;
            std::size_t next = first + 1;
            while (next < bounds.size() && bounds[next].left <= right) {
                right = std::max(right, bounds[next].right);
                ++next;
            }
            if (next - first > 1) {
                result.unresolvedEnergyGroups.push_back({{interval.left, right}, next - first});
            }
            first = next;
        }
        if (!result.unresolvedEnergyGroups.empty()) {
            result.status = SpectrumStatus::NumericalLimit;
            result.diagnostic = "Energy intervals overlap at the achieved resolution";
        } else if (result.status == SpectrumStatus::Complete && (!result.rootFailures.empty() || missingWave)) {
            result.status = result.states.empty() ? SpectrumStatus::NumericalLimit : SpectrumStatus::Partial;
            result.diagnostic = "Some energies or wave functions could not be verified";
        }
    }

    [[nodiscard]] inline double sinc(double x) {
        return x == 0.0 ? 1.0 : std::sin(x) / x;
    }
}

#endif // RECTQUANTUMWELLS_BOUNDSPECTRUM_HPP
