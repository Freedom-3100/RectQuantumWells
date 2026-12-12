#include "BoundSpectrum.hpp"

#include "IntegralCalculator.hpp"

#include <array>
#include <numbers>
#include <utility>

namespace {
    constexpr double pi = std::numbers::pi;
    constexpr double smallPhase = 1.0; // Keep numerical quadrature within one radian or one decay length.

    struct Well {
        double width;
        double potential;
    };

    struct Geometry {
        Well left;
        Well right;
        double leftOuter;
        double leftInner;
        double rightInner;
        double rightOuter;
        double gap;
        double lengthScale;
    };

    struct Direction {
        double value;
        double scaledDerivative;
    };

    struct Phase {
        double halfTurns;
        double angle;
    };

    struct Integral {
        double value{};
        double error{};
    };

    enum class Regime { Oscillatory, Linear, Evanescent };

    struct WellSolution {
        Well well;
        double kappa;
        double waveNumber;
        double phaseAtOuter;
        Regime regime;

        [[nodiscard]] Direction at(double distance, double lengthScale) const {
            if (regime == Regime::Oscillatory) {
                const double phase = phaseAtOuter + waveNumber * distance;
                return {std::sin(phase), (waveNumber * lengthScale) * std::cos(phase)};
            }
            if (regime == Regime::Linear) {
                return {1.0 + kappa * distance, kappa * lengthScale};
            }
            const double denominator = waveNumber + kappa;
            const double reflected = (waveNumber - kappa) / denominator;
            const double change = std::expm1(-2.0 * waveNumber * distance);
            const double scale = std::exp(-waveNumber * (well.width - distance));
            return {scale * (2.0 * (waveNumber / denominator) + reflected * change),
                    scale * (waveNumber * lengthScale) * (2.0 * (kappa / denominator) - reflected * change)};
        }

        [[nodiscard]] Phase phase(double acrossGap, double lengthScale) const {
            double turns = 0.0;
            auto direction = at(well.width, lengthScale);
            if (regime == Regime::Oscillatory) {
                const double angle = phaseAtOuter + waveNumber * well.width;
                turns = std::floor(angle / pi);
                double remainder = std::fma(-turns, pi, angle);
                if (remainder < 0.0) {
                    turns -= 1.0;
                    remainder += pi;
                }
                direction = {std::sin(remainder), (waveNumber * lengthScale) * std::cos(remainder)};
            }
            const auto [y, z] = direction;
            if (acrossGap == 0.0) {
                return {turns, std::atan2(y, z)};
            }
            const double t = kappa * acrossGap;
            if (t == 0.0) {
                const double angle = std::atan2(std::fma(acrossGap / lengthScale, z, y), z);
                return {turns, angle < 0.0 ? angle + 2.0 * pi : angle};
            }
            // exp(-t) times the transfer matrix. The positive scale does not change the phase.
            const double decay = std::exp(-2.0 * t);
            const double diagonal = (1.0 + decay) / 2.0;
            const double offDiagonal = -std::expm1(-2.0 * t) / 2.0;
            const double scaledKappa = kappa * lengthScale;
            const double value = std::fma(offDiagonal / scaledKappa, z, diagonal * y);
            const double derivative = std::fma(offDiagonal * scaledKappa, y, diagonal * z);
            const double angle = std::atan2(value, derivative);
            return {turns, angle < 0.0 ? angle + 2.0 * pi : angle};
        }
    };

    [[nodiscard]] WellSolution localSolution(Well well, double energy, double inverseSqrtGamma, double kappa) {
        const double diff = energy - well.potential;
        const double waveNumber = std::sqrt(std::abs(diff)) * inverseSqrtGamma;
        const auto regime = diff > 0.0 ? Regime::Oscillatory : (diff < 0.0 ? Regime::Evanescent : Regime::Linear);
        return {well, kappa, waveNumber, std::atan2(waveNumber, kappa), regime};
    }

    [[nodiscard]] double gapWeight(double distance, double opposite, double gap, double kappa) {
        const double t = kappa * gap;
        if (t == 0.0) {
            return opposite / gap;
        }
        return std::exp(-kappa * distance) * (-std::expm1(-2.0 * kappa * opposite)) / (-std::expm1(-2.0 * t));
    }

    [[nodiscard]] double gapValue(double fromLeft, double fromRight, double gap, double kappa,
                                  double valueLeft, double valueRight) {
        return valueLeft * gapWeight(fromLeft, fromRight, gap, kappa) +
               valueRight * gapWeight(fromRight, fromLeft, gap, kappa);
    }

    // c-d = kappa*tanh(t/2) avoids cancellation at short gaps.
    struct GapSlopes {
        double evenSlope;
        double coupling;
    };

    [[nodiscard]] GapSlopes gapSlopes(double kappa, double width, double lengthScale) {
        const double t = kappa * width;
        const double scaledKappa = kappa * lengthScale;
        if (t == 0.0) {
            return {0.0, lengthScale / width};
        }
        return {scaledKappa * std::tanh(t / 2.0),
                scaledKappa * (2.0 * std::exp(-t)) / (-std::expm1(-2.0 * t))};
    }

    [[nodiscard]] Direction propagateShortGap(Direction edge, double distance, double kappa, double lengthScale) {
        const double t = kappa * distance;
        const double diagonal = std::cosh(t);
        const double sinhc = t == 0.0 ? 1.0 : std::sinh(t) / t;
        return {std::fma((distance / lengthScale) * sinhc, edge.scaledDerivative, diagonal * edge.value),
                std::fma((kappa * lengthScale) * std::sinh(t), edge.value, diagonal * edge.scaledDerivative)};
    }

    [[nodiscard]] double symmetricTarget(std::optional<Parity> parity, double kappa, double gap, double lengthScale) {
        const auto slopes = gapSlopes(kappa, gap, lengthScale);
        const double slope = parity == Parity::Even ? slopes.evenSlope : slopes.evenSlope + 2.0 * slopes.coupling;
        return std::atan2(1.0, -slope);
    }

    [[nodiscard]] std::pair<double, double> scalesFor(Direction left, Direction right, const Geometry &geometry,
                                                      double kappa, bool shortGap, std::optional<Parity> parity) {
        if (parity) {
            return {1.0, *parity == Parity::Even ? 1.0 : -1.0};
        }
        Direction firstRow;
        Direction secondRow;
        if (shortGap) {
            const auto propagated = propagateShortGap(left, geometry.gap, kappa, geometry.lengthScale);
            firstRow = {propagated.value, -right.value};
            secondRow = {propagated.scaledDerivative, right.scaledDerivative};
        } else {
            const auto [evenSlope, coupling] = gapSlopes(kappa, geometry.gap, geometry.lengthScale);
            const double slope = evenSlope + coupling;
            const double scale = std::max(1.0, slope);
            firstRow = {left.scaledDerivative / scale + (slope / scale) * left.value,
                        -(coupling / scale) * right.value};
            secondRow = {-(coupling / scale) * left.value,
                         right.scaledDerivative / scale + (slope / scale) * right.value};
        }
        const double firstNorm = std::hypot(firstRow.value, firstRow.scaledDerivative);
        const double secondNorm = std::hypot(secondRow.value, secondRow.scaledDerivative);
        const auto row = firstNorm >= secondNorm ? firstRow : secondRow;
        const double norm = std::max(firstNorm, secondNorm);
        return {-row.scaledDerivative / norm, row.value / norm};
    }

    [[nodiscard]] double matchingResidual(Direction left, Direction right, const Geometry &geometry, double kappa,
                                           bool shortGap) {
        if (shortGap) {
            const auto propagated = propagateShortGap(left, geometry.gap, kappa, geometry.lengthScale);
            const double difference = std::hypot(propagated.value - right.value,
                                                 propagated.scaledDerivative + right.scaledDerivative);
            return difference / std::max(std::hypot(propagated.value, propagated.scaledDerivative),
                                         std::hypot(right.value, right.scaledDerivative));
        }
        const double scale = std::max(std::hypot(left.value, left.scaledDerivative),
                                      std::hypot(right.value, right.scaledDerivative));
        const auto [evenSlope, coupling] = gapSlopes(kappa, geometry.gap, geometry.lengthScale);
        const double couplingTerm = coupling * (right.value - left.value);
        const double lhs = left.scaledDerivative + evenSlope * left.value - couplingTerm;
        const double rhs = right.scaledDerivative + evenSlope * right.value + couplingTerm;
        return std::hypot(lhs, rhs) / scale;
    }

    [[nodiscard]] Integral integrateSlow(double width, const std::function<double(double)> &wave,
                                          const SolveOptions &options) {
        const double peak = std::max({std::abs(wave(0.0)), std::abs(wave(width / 2.0)), std::abs(wave(width))});
        if (peak == 0.0) {
            return {};
        }
        const auto squared = [width, peak, &wave](double fraction) {
            const double value = wave(fraction * width) / peak;
            return value * value;
        };
        // Error is first estimated in local amplitude units, then checked against the total norm.
        const auto integral = RungeMethod<double>::integrate(
            0.0, 1.0, options.accuracy.normalizationErrorAbs, squared, Simpson<double>{},
            options.search.maxNormalizationPartitions);
        const double scale = (width * peak) * peak;
        return {scale * integral.integralValue, scale * integral.rungeError};
    }

    [[nodiscard]] Integral wellNorm(const WellSolution &solution, const SolveOptions &options) {
        const double w = solution.well.width;
        const double k = solution.waveNumber;
        const double t = k * w;
        if (t <= smallPhase) {
            return integrateSlow(w, [&solution](double s) { return solution.at(s, 1.0).value; }, options);
        }
        if (solution.regime == Regime::Oscillatory) {
            const double value = (w / 2.0) *
                (1.0 - std::cos(2.0 * solution.phaseAtOuter + t) * BoundSpectrum::sinc(t));
            return {value, 0.0};
        }
        const double reflected = (k - solution.kappa) / (k + solution.kappa);
        const double decay = std::exp(-2.0 * t);
        const double first = (-std::expm1(-2.0 * t) / 2.0) / k;
        return {first * (1.0 + reflected * reflected * decay) + 2.0 * reflected * decay * w, 0.0};
    }

    [[nodiscard]] Integral longGapNorm(double gap, double kappa, double left, double right) {
        const double t = kappa * gap;
        const double coth = 1.0 / std::tanh(t);
        const double csch = 2.0 * std::exp(-t) / (-std::expm1(-2.0 * t));
        const double tCsch = std::isfinite(t) ? t * csch : 0.0;
        const double diagonal = ((coth - tCsch * csch) / 2.0) / kappa;
        const double cross = ((tCsch * coth - csch) / 2.0) / kappa;
        return {diagonal * (left * left + right * right) + 2.0 * cross * left * right, 0.0};
    }

    [[nodiscard]] SpectrumState makeState(double energy, RootInterval<double> interval, std::optional<Parity> parity,
                                          const Geometry &geometry, double inverseSqrtGamma, const SolveOptions &options) {
        SpectrumState state{.energy = energy, .parity = parity, .psi = {}, .energyIntervalEv = interval};
        const double kappa = std::sqrt(-energy) * inverseSqrtGamma;
        const auto left = localSolution(geometry.left, energy, inverseSqrtGamma, kappa);
        const auto right = localSolution(geometry.right, energy, inverseSqrtGamma, kappa);
        const auto l = left.at(left.well.width, geometry.lengthScale);
        const auto r = right.at(right.well.width, geometry.lengthScale);
        const bool shortGap = kappa * geometry.gap <= smallPhase;
        const auto [leftScale, rightScale] = scalesFor(l, r, geometry, kappa, shortGap, parity);
        const Direction scaledLeft{leftScale * l.value, leftScale * l.scaledDerivative};
        const Direction scaledRight{rightScale * r.value, rightScale * r.scaledDerivative};
        const double residual = matchingResidual(scaledLeft, scaledRight, geometry, kappa, shortGap);
        state.matchingResidual = residual;
        if (!std::isfinite(residual) || residual > options.accuracy.matchingResidualAbs) {
            state.waveFunctionFailure = WaveFunctionFailure::MatchingToleranceNotMet;
            return state;
        }

        const double outerLeft = leftScale * left.at(0.0, geometry.lengthScale).value;
        const double outerRight = rightScale * right.at(0.0, geometry.lengthScale).value;
        const auto leftNorm = leftScale == 0.0 ? Integral{} : wellNorm(left, options);
        const auto rightNorm = rightScale == 0.0 ? Integral{} : wellNorm(right, options);
        Integral barrierNorm;
        if (geometry.gap > 0.0) {
            if (shortGap) {
                barrierNorm = integrateSlow(geometry.gap, [&](double s) {
                    return propagateShortGap(scaledLeft, s, kappa, geometry.lengthScale).value;
                }, options);
            } else {
                barrierNorm = longGapNorm(geometry.gap, kappa, scaledLeft.value, scaledRight.value);
            }
        }
        const double tailNorm = ((outerLeft * outerLeft + outerRight * outerRight) / 2.0) / kappa;
        const double leftWeight = leftScale * leftScale;
        const double rightWeight = rightScale * rightScale;
        const double normSquared = leftWeight * leftNorm.value + rightWeight * rightNorm.value +
                                   barrierNorm.value + tailNorm;
        if (!(normSquared > 0.0) || !std::isfinite(normSquared)) {
            state.waveFunctionFailure = WaveFunctionFailure::InvalidNormalization;
            return state;
        }
        const double norm = std::sqrt(normSquared);
        const double amplitude = 1.0 / norm;
        // Include rounding of the analytic contributions and the final normalization.
        constexpr double normRoundoff = 16.0 * std::numeric_limits<double>::epsilon();
        const double normError = (leftWeight * leftNorm.error + rightWeight * rightNorm.error + barrierNorm.error) /
                                 normSquared + std::abs(std::fma(amplitude * norm, amplitude * norm, -1.0)) +
                                 normRoundoff;
        state.normalizationError = normError;
        if (!std::isfinite(normError) || normError > options.accuracy.normalizationErrorAbs) {
            state.waveFunctionFailure = WaveFunctionFailure::NormalizationToleranceNotMet;
            return state;
        }

        state.psi = [=](double x) {
            if (x <= geometry.leftOuter) {
                return (amplitude * outerLeft) * std::exp(-kappa * (geometry.leftOuter - x));
            }
            if (x < geometry.leftInner) {
                return (amplitude * leftScale) * left.at(x - geometry.leftOuter, geometry.lengthScale).value;
            }
            if (x < geometry.rightInner) {
                if (shortGap) {
                    return amplitude * propagateShortGap(scaledLeft, x - geometry.leftInner, kappa,
                                                         geometry.lengthScale).value;
                }
                return amplitude * gapValue(x - geometry.leftInner, geometry.rightInner - x, geometry.gap,
                                            kappa, scaledLeft.value, scaledRight.value);
            }
            if (x < geometry.rightOuter) {
                return (amplitude * rightScale) * right.at(geometry.rightOuter - x, geometry.lengthScale).value;
            }
            return (amplitude * outerRight) * std::exp(-kappa * (x - geometry.rightOuter));
        };
        return state;
    }

    [[nodiscard]] bool verifiesOrthogonality(const SpectrumState &first, const SpectrumState &second,
                                             const PotentialProfile &profile, double inverseSqrtGamma,
                                             const SolveOptions &options) {
        const auto [left, right] = *profile.GetMPotentialBoards();
        const auto product = [&](double x) { return first.psi(x) * second.psi(x); };
        const double decay = (std::sqrt(-first.energy) + std::sqrt(-second.energy)) * inverseSqrtGamma;
        double overlap = (product(left) + product(right)) / decay;
        double error = 0.0;
        const auto pieces = profile.segments();
        const double pieceTolerance = options.accuracy.normalizationErrorAbs / (2.0 * pieces.size());
        const auto maxPartitions = options.search.maxNormalizationPartitions;
        const double sizeLimit = std::ldexp(1.0, std::numeric_limits<std::size_t>::digits);
        for (const auto &piece : pieces) {
            const double begin = std::max(left, piece.GetLeftBoard());
            const double end = std::min(right, piece.GetRightBoard());
            if (begin >= end) {
                continue;
            }
            const double potential = piece.GetPotentialValue();
            const double phase = (std::sqrt(std::abs(first.energy - potential)) +
                                  std::sqrt(std::abs(second.energy - potential))) *
                                 inverseSqrtGamma * (end - begin);
            // Resolve oscillations and decay on the first grid before estimating a quadrature error.
            const double coarseCount = 2.0 * std::max(1.0, std::ceil(phase));
            if (!std::isfinite(phase) || coarseCount >= sizeLimit ||
                static_cast<std::size_t>(coarseCount) > maxPartitions / 2) {
                return false;
            }
            const auto integral = RungeMethod<double>::integrate(begin, end, pieceTolerance, product, Simpson<double>{},
                                                                maxPartitions, static_cast<std::size_t>(coarseCount));
            overlap += integral.integralValue;
            error += integral.rungeError;
        }
        return std::abs(overlap) + error <= options.accuracy.normalizationErrorAbs;
    }

    void verifyNearbyWaveFunctions(SpectrumResult &result, const PotentialProfile &profile,
                                   double inverseSqrtGamma, const SolveOptions &options) {
        const auto radius = [](const SpectrumState &state) {
            return BoundSpectrum::energyRadius(state.energy, *state.energyIntervalEv);
        };
        double maxRadius = 0.0;
        for (const auto &state : result.states) {
            maxRadius = std::max(maxRadius, radius(state));
        }

        const double tolerance = options.accuracy.normalizationErrorAbs;
        std::vector<bool> unverified(result.states.size(), false);
        for (std::size_t i = 0; i < result.states.size(); ++i) {
            const auto &first = result.states[i];
            if (!first.psi) {
                continue;
            }
            const double firstRadius = radius(first);
            for (std::size_t j = i + 1; j < result.states.size(); ++j) {
                const auto &second = result.states[j];
                // Small spectral separations can amplify the energy uncertainty in the eigenvectors.
                const double scaledSeparation = (second.energy - first.energy) * tolerance;
                if (scaledSeparation > firstRadius + maxRadius) {
                    break;
                }
                const bool oppositeParity = first.parity && second.parity && first.parity != second.parity;
                if (second.psi && !oppositeParity && scaledSeparation <= firstRadius + radius(second) &&
                    !verifiesOrthogonality(first, second, profile, inverseSqrtGamma, options)) {
                    unverified[i] = true;
                    unverified[j] = true;
                }
            }
        }

        bool rejectedWave = false;
        for (std::size_t i = 0; i < result.states.size(); ++i) {
            if (unverified[i]) {
                result.states[i].psi = {};
                result.states[i].waveFunctionFailure = WaveFunctionFailure::OrthogonalityNotVerified;
                rejectedWave = true;
            }
        }
        if (rejectedWave) {
            if (result.status == SpectrumStatus::Complete) {
                result.status = SpectrumStatus::Partial;
            }
            if (!result.diagnostic.empty()) {
                result.diagnostic += ". ";
            }
            result.diagnostic += "Could not verify orthogonality of nearby wave functions";
        }
    }
}

SpectrumResult BoundSpectrum::solvePiecewise(const PotentialProfile &profile, double gamma, const SolveOptions &options) {
    auto result = startResult(options);
    std::array<const Segment *, 2> wells{};
    std::size_t count = 0;
    for (const auto &segment : profile.segments()) {
        if (segment.GetPotentialValue() < 0.0) {
            wells[count++] = &segment;
        }
    }
    const auto &l = *wells[0];
    const auto &r = *wells[1];
    const double leftWidth = l.GetRightBoard() - l.GetLeftBoard();
    const double rightWidth = r.GetRightBoard() - r.GetLeftBoard();
    const Geometry geometry{{leftWidth, l.GetPotentialValue()}, {rightWidth, r.GetPotentialValue()},
                            l.GetLeftBoard(), l.GetRightBoard(), r.GetLeftBoard(), r.GetRightBoard(),
                            r.GetLeftBoard() - l.GetRightBoard(), std::max(leftWidth, rightWidth)};
    if (!std::isfinite(geometry.lengthScale) || !std::isfinite(geometry.gap) || !(gamma > 0.0) ||
        !std::isfinite(gamma)) {
        result.status = SpectrumStatus::NumericalLimit;
        result.diagnostic = "Piecewise geometry or the kinetic coefficient is outside double range";
        return result;
    }
    const double inverseSqrtGamma = 1.0 / std::sqrt(gamma);
    const double floor = profile.GetMinPotential();
    // Keep the phase coordinates balanced on a wavelength scale even for very wide wells.
    const double phaseScale = std::min(geometry.lengthScale, std::sqrt(gamma) / std::sqrt(-floor));
    if (!(phaseScale > 0.0)) {
        result.status = SpectrumStatus::NumericalLimit;
        result.diagnostic = "The phase length scale is outside double range";
        return result;
    }
    // The phase evaluation uses energy differences, square roots and scaled propagation.
    // Allow for rounding on the potential scale even when the numerical bracket collapses to one point.
    constexpr double phaseRoundingOperations = 16.0;
    const double energyRoundoff = phaseRoundingOperations * ulp(floor);
    const bool symmetric = geometry.left.potential == geometry.right.potential &&
                           geometry.left.width == geometry.right.width;

    const DichotomySolver<double> solver;
    std::size_t branches = 0;
    const auto findBranch = [&](std::optional<Parity> parity) {
        const auto phaseDifference = [&](double energy, double index) {
            const double kappa = std::sqrt(-energy) * inverseSqrtGamma;
            const auto left = localSolution(geometry.left, energy, inverseSqrtGamma, kappa);
            if (parity) {
                const auto [turns, angle] = left.phase(0.0, phaseScale);
                return std::fma(turns - index, pi, angle - symmetricTarget(parity, kappa, geometry.gap, phaseScale));
            }
            const auto right = localSolution(geometry.right, energy, inverseSqrtGamma, kappa);
            const double halfGap = geometry.gap / 2.0;
            const auto [leftTurns, leftAngle] = left.phase(halfGap, phaseScale);
            const auto [rightTurns, rightAngle] = right.phase(halfGap, phaseScale);
            // Cancel full half-turns separately so large phase totals do not erase the fractional residual.
            return std::fma((leftTurns + rightTurns) - (index + 1.0), pi, leftAngle + rightAngle);
        };
        const double top = phaseDifference(0.0, 0.0);
        const double bottom = phaseDifference(floor, 0.0);
        if (!std::isfinite(top) || !std::isfinite(bottom)) {
            result.rootFailures.push_back({RootFailureReason::RefinementFailed, RootIntervalVariable::Energy,
                                           floor, 0.0, parity, RootSolveStatus::NonFiniteValue});
            return;
        }
        if (bottom >= 0.0) {
            result.rootFailures.push_back({RootFailureReason::AmbiguousThreshold, RootIntervalVariable::Energy,
                                           floor, floor, parity});
            return;
        }
        for (std::size_t index = 0;; ++index) {
            const double target = static_cast<double>(index) * pi;
            const double margin = phaseDifference(0.0, static_cast<double>(index));
            // The phase at the threshold combines two phase evaluations and angle arithmetic.
            constexpr double thresholdRoundingOperations = 4.0;
            const double resolution = thresholdRoundingOperations *
                (ulp(top + pi) + ulp(target) + ulp(pi));
            if (std::abs(margin) <= resolution) {
                result.rootFailures.push_back({RootFailureReason::AmbiguousThreshold, RootIntervalVariable::Energy,
                                               0.0, 0.0, parity});
                break;
            }
            if (margin < 0.0) {
                break;
            }
            if (branches == options.search.maxStates) {
                result.status = SpectrumStatus::NumericalLimit;
                result.diagnostic = "The number of piecewise branches exceeds search.maxStates";
                break;
            }
            ++branches;
            const auto equation = [&](double energy) { return phaseDifference(energy, static_cast<double>(index)); };
            const auto refined = solver.refine(equation, {floor, 0.0}, finestCoordinateTolerance,
                                                options.search.maxRootIterations);
            const auto bounds = refined.interval.value_or(RootInterval<double>{floor, 0.0});
            if (!usableBracket(refined.status) || !refined.interval) {
                result.rootFailures.push_back({RootFailureReason::RefinementFailed, RootIntervalVariable::Energy,
                                               bounds.left, bounds.right, parity, refined.status});
                continue;
            }
            const double energy = std::midpoint(bounds.left, bounds.right);
            const auto interval = outwardEnergyInterval(bounds.left, bounds.right, energyRoundoff);
            if (!(energy > floor && energy < 0.0) || !meetsEnergyTolerance(energy, interval, options.accuracy)) {
                const auto reason = energy > floor && energy < 0.0
                    ? RootFailureReason::EnergyToleranceNotMet : RootFailureReason::EnergyOutOfRange;
                result.rootFailures.push_back({reason, RootIntervalVariable::Energy, interval.left, interval.right,
                                               parity, refined.status});
                continue;
            }
            result.states.push_back(makeState(energy, interval, parity, geometry, inverseSqrtGamma, options));
        }
    };

    if (symmetric) {
        findBranch(Parity::Even);
        findBranch(Parity::Odd);
    } else {
        findBranch(std::nullopt);
    }
    finish(result);
    verifyNearbyWaveFunctions(result, profile, inverseSqrtGamma, options);
    return result;
}
