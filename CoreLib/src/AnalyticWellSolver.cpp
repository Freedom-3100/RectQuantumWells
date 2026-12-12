#include "BoundSpectrum.hpp"

#include <numbers>

namespace {
    constexpr double halfPi = std::numbers::pi / 2.0;

    SpectrumState makeState(double energyEv, RootInterval<double> interval, std::size_t branch,
                            double theta, double ka, double kappaA, double a, const SolveAccuracy &accuracy) {
        const bool even = branch % 2 == 0;
        SpectrumState state{.energy = energyEv, .parity = even ? Parity::Even : Parity::Odd, .psi = {},
                            .energyIntervalEv = interval};
        if (!(kappaA > 0.0) || !std::isfinite(ka)) {
            state.waveFunctionFailure = WaveFunctionFailure::WaveNumbersOutOfRange;
            return state;
        }
        const double wallSign = (branch / 2) % 2 == 0 ? 1.0 : -1.0;
        const double wall = wallSign * std::cos(theta);
        const double derivativeInside = -wallSign * ka * std::sin(theta);
        const double derivativeOutside = -kappaA * wall;
        const double insideLength = std::hypot(wall, derivativeInside);
        const double outsideLength = std::hypot(wall, derivativeOutside);
        const double residual = std::abs((wall / insideLength) * (derivativeOutside / outsideLength) -
                                         (derivativeInside / insideLength) * (wall / outsideLength));
        state.matchingResidual = residual;
        if (!std::isfinite(residual) || residual > accuracy.matchingResidualAbs) {
            state.waveFunctionFailure = WaveFunctionFailure::MatchingToleranceNotMet;
            return state;
        }

        // The two tails contribute wall^2 / kappa. Divide lengths by a before summing.
        const double inner = 1.0 + (even ? 1.0 : -1.0) * BoundSpectrum::sinc(2.0 * ka);
        const double sqrtWidth = std::sqrt(a);
        const double sqrtDecay = std::sqrt(kappaA);
        const double norm = sqrtWidth * std::hypot(std::sqrt(inner), wall / sqrtDecay);
        const double amplitude = 1.0 / norm;
        if (!(amplitude > 0.0) || !std::isfinite(amplitude)) {
            state.waveFunctionFailure = WaveFunctionFailure::InvalidNormalization;
            return state;
        }
        // Integrate using the actual amplitudes stored for the inside and tail.
        const double tailAmplitude = amplitude * wall;
        const double insideNorm = (amplitude * sqrtWidth) * std::sqrt(inner);
        const double tailNorm = (tailAmplitude * sqrtWidth) / sqrtDecay;
        const double normResidual = std::fma(insideNorm, insideNorm, std::fma(tailNorm, tailNorm, -1.0));
        // Allow for the rounding of the analytic integrals and their amplitude products.
        constexpr double normRoundoff = 16.0 * std::numeric_limits<double>::epsilon();
        const double normError = std::abs(normResidual) + normRoundoff;
        state.normalizationError = normError;
        if (!std::isfinite(normError) || normError > accuracy.normalizationErrorAbs) {
            state.waveFunctionFailure = WaveFunctionFailure::NormalizationToleranceNotMet;
            return state;
        }
        state.psi = [even, a, ka, kappaA, tailAmplitude, amplitude](double x) {
            const double absoluteX = std::abs(x);
            if (absoluteX < a) {
                const double phase = ka * (x / a);
                return amplitude * (even ? std::cos(phase) : std::sin(phase));
            }
            const double sign = !even && x < 0.0 ? -1.0 : 1.0;
            const double distance = (absoluteX - a) / a;
            return sign * tailAmplitude * std::exp(-kappaA * distance);
        };
        return state;
    }
}

SpectrumResult BoundSpectrum::solveSingle(double depthEv, double a, double gamma, const SolveOptions &options) {
    auto result = startResult(options);
    const double R = a * (std::sqrt(depthEv) / std::sqrt(gamma));
    if (!(R > 0.0) || !std::isfinite(R)) {
        result.status = SpectrumStatus::NumericalLimit;
        result.diagnostic = "The dimensionless depth R is outside double range";
        return result;
    }

    const auto energyAt = [depthEv](double theta) {
        const double sine = std::sin(theta);
        return -(depthEv * sine) * sine;
    };
    const DichotomySolver<double> solver;
    for (std::size_t branch = 0;; ++branch) {
        const double threshold = static_cast<double>(branch) * halfPi;
        const double margin = R - threshold;
        const auto parity = branch % 2 == 0 ? Parity::Even : Parity::Odd;
        // R uses two square roots, division and multiplication. The threshold uses pi and multiplication.
        constexpr double depthRoundingOperations = 4.0;
        constexpr double thresholdRoundingOperations = 2.0;
        const double thresholdError = depthRoundingOperations * ulp(R) + thresholdRoundingOperations * ulp(threshold);
        if (branch != 0 && std::abs(margin) <= thresholdError) {
            result.rootFailures.push_back({RootFailureReason::AmbiguousThreshold, RootIntervalVariable::DimensionlessR,
                                           R - thresholdError, R + thresholdError, parity});
            break;
        }
        if (margin <= 0.0) {
            break;
        }
        if (branch == options.search.maxStates) {
            result.status = SpectrumStatus::NumericalLimit;
            result.diagnostic = "The number of single-well branches exceeds search.maxStates";
            break;
        }

        const RootInterval<double> initial{0.0, std::min(halfPi, margin)};
        const auto phaseTerm = [R](double theta) {
            const double halfSine = std::sin(theta / 2.0);
            return R * (2.0 * halfSine * halfSine);
        };
        const auto equation = [margin, &phaseTerm](double theta) { return margin - theta - phaseTerm(theta); };
        const auto refined = solver.refine(equation, initial, finestCoordinateTolerance,
                                            options.search.maxRootIterations);
        if (!refined.interval || !usableBracket(refined.status)) {
            const auto bounds = refined.interval.value_or(initial);
            result.rootFailures.push_back({RootFailureReason::RefinementFailed, RootIntervalVariable::PhaseAngle,
                                           bounds.left, bounds.right, parity, refined.status});
            continue;
        }

        const auto [left, right] = *refined.interval;
        const double theta = std::midpoint(left, right);
        const double energyEv = energyAt(theta);
        // The residual is decreasing with slope magnitude 1 + R*sin(theta).
        // Convert the evaluation roundoff into phase uncertainty before mapping to energy.
        const double equationRoundoff = thresholdError + 2.0 * ulp(margin) + 2.0 * ulp(right) +
                                        6.0 * ulp(phaseTerm(right));
        const double slope = 1.0 + std::max(0.0, R - thresholdError) *
                                      std::sin(std::max(0.0, left - equationRoundoff));
        const double phaseRoundoff = equationRoundoff / slope;
        const double lowerPhase = std::max(0.0, std::nextafter(left - phaseRoundoff, 0.0));
        const double upperPhase = std::min(halfPi, std::nextafter(right + phaseRoundoff, halfPi));
        const double lowerEnergy = energyAt(upperPhase);
        const double upperEnergy = energyAt(lowerPhase);
        // The energy map uses a sine and two products.
        const auto interval = outwardEnergyInterval(lowerEnergy, upperEnergy, 6.0 * ulp(lowerEnergy));
        if (!(energyEv > -depthEv && energyEv < 0.0) || !meetsEnergyTolerance(energyEv, interval, options.accuracy)) {
            const auto reason = energyEv > -depthEv && energyEv < 0.0
                ? RootFailureReason::EnergyToleranceNotMet : RootFailureReason::EnergyOutOfRange;
            result.rootFailures.push_back({reason, RootIntervalVariable::Energy, interval.left, interval.right,
                                           parity, refined.status});
            continue;
        }
        result.states.push_back(makeState(energyEv, interval, branch, theta, threshold + theta, R * std::sin(theta),
                                          a, options.accuracy));
    }
    finish(result);
    return result;
}
