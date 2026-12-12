//
// Created by Mikhail on 06.11.2026.
//

#include "SingleWellSolver.hpp"

#include "RootBracketFinder.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>
#include <utility>

namespace {
    bool positiveFinite(double value) {
        return std::isfinite(value) && value > 0.0;
    }

    double validatedMassRatio(const double effectiveMassRatio) {
        if (!positiveFinite(effectiveMassRatio)) {
            throw std::invalid_argument("Effective mass ratio must be finite and positive");
        }
        return effectiveMassRatio;
    }
}

SingleWellSolver::SingleWellSolver(Constants::UnitSystem unitSystem,
                                   double effectiveMassRatio,
                                   std::shared_ptr<const EqSolver<double>> rootSolver,
                                   std::shared_ptr<IntegralCalculator<double> > integrator)
    : m_unitSystem(unitSystem),
      m_effectiveMassRatio(validatedMassRatio(effectiveMassRatio)),
      m_nmPerInputUnit(Constants::Convert::lengthToNano(1.0, unitSystem)),
      m_gammaEvNmSquared(Constants::getHbar2Div2M(Constants::UnitSystem::Nano, m_effectiveMassRatio)),
      m_rootSolver(std::move(rootSolver)),
      m_integrator(std::move(integrator)) {
    if (!m_rootSolver || !m_integrator) {
        throw std::invalid_argument("Solvers cannot be null");
    }
}

std::vector<EnergyLevel> SingleWellSolver::findLevels(double V0, double a, double scanStep, double iTolerance,
                                                      size_t maxStepsCount) const {
    if (!positiveFinite(V0) || !positiveFinite(a) || !positiveFinite(scanStep) || !positiveFinite(iTolerance)) {
        return {};
    }

    const double depthEv = Constants::Convert::energyToNano(V0, m_unitSystem);
    const double halfWidthNm = Constants::Convert::lengthToNano(a, m_unitSystem);
    if (!positiveFinite(depthEv) || !positiveFinite(halfWidthNm)) {
        return {};
    }
    auto options = legacyOptions;
    options.scanStep = scanStep;
    options.rootTolerance = iTolerance;
    options.maxRootIterations = maxStepsCount;
    const auto search = findRoots(depthEv, halfWidthNm, options);
    std::vector<EnergyLevel> levels;
    levels.reserve(search.roots.size());
    for (const auto &root: search.roots) {
        const double energy = Constants::Convert::energyFromNano(root.energy, m_unitSystem);
        if (energy > -V0 && energy < 0.0) {
            levels.push_back({static_cast<int>(levels.size()), energy, root.parity == Parity::Even});
        }
    }
    return levels;
}

SingleWellSolver::LevelSearchResult SingleWellSolver::findRoots(double depthEv, double halfWidthNm,
                                                                const SingleWellSolveOptions &options) const {
    const double squaredR = depthEv * halfWidthNm * halfWidthNm / m_gammaEvNmSquared;
    if (!std::isfinite(squaredR) || squaredR <= 0.0) {
        return {{}, {}, "The dimensionless well parameter R is outside the representable range"};
    }

    const double R = std::sqrt(squaredR);
    const double leftBound = options.scanBoundaryOffsetU;
    const double rightBound = R - options.scanBoundaryOffsetU;
    if (rightBound == R) {
        return {
            .roots = {},
            .rootFailures = {{
                .reason = RootFailureReason::ScanFailed,
                .variable = RootIntervalVariable::DimensionlessU,
                .left = leftBound,
                .right = rightBound,
                .parity = std::nullopt,
                .scanStatus = RootScanStatus::PrecisionLimit
            }},
            .limitDiagnostic = "scanBoundaryOffsetU is too small to move the right scan boundary below R"
        };
    }
    if (!(leftBound < rightBound)) {
        return {{}, {}, "scanBoundaryOffsetU leaves no interval to scan"};
    }

    // Scale both equations by R. Factoring the radical preserves the distance from u to R.
    const auto tailFraction = [R](double u) {
        return std::sqrt(((R - u) / R) * (1.0 + u / R));
    };
    const auto fEven = [R, tailFraction](double u) {
        return (u / R) * std::sin(u) - tailFraction(u) * std::cos(u);
    };
    const auto fOdd = [R, tailFraction](double u) {
        return (u / R) * std::cos(u) + tailFraction(u) * std::sin(u);
    };

    LevelSearchResult result;
    const auto collectRoots = [&](const std::function<double(double)> &equation, Parity parity) {
        const auto scan = RootBracketFinder<double>::findIntervals(equation, leftBound, rightBound,
                                                                   options.scanStep, options.maxScanIntervals);
        if (scan.status != RootScanStatus::Finished) {
            const auto [left, right] = scan.stoppedAt.value_or(RootInterval<double>{leftBound, rightBound});
            result.rootFailures.push_back({
                .reason = RootFailureReason::ScanFailed,
                .variable = RootIntervalVariable::DimensionlessU,
                .left = left,
                .right = right,
                .parity = parity,
                .scanStatus = scan.status
            });
            if (scan.status == RootScanStatus::BudgetExceeded) {
                result.limitDiagnostic = "The scan exceeds maxScanIntervals or the representable interval count";
            }
        }
        for (const auto &candidate : scan.intervals) {
            const auto refinement = m_rootSolver->refine(equation, candidate, options.rootTolerance,
                                                         options.maxRootIterations);
            const auto root = refinement.root();
            const auto [left, right] = refinement.interval.value_or(candidate);
            if (!root) {
                result.rootFailures.push_back({
                    .reason = RootFailureReason::RefinementFailed,
                    .variable = RootIntervalVariable::DimensionlessU,
                    .left = left,
                    .right = right,
                    .parity = parity,
                    .refinementStatus = refinement.status
                });
                continue;
            }
            const double u = *root;
            const double energyEv = -depthEv + m_gammaEvNmSquared * (u * u) / (halfWidthNm * halfWidthNm);
            if (energyEv > -depthEv && energyEv < 0.0) {
                result.roots.push_back({energyEv, parity});
            } else {
                result.rootFailures.push_back({
                    RootFailureReason::EnergyOutOfRange, RootIntervalVariable::DimensionlessU, left, right, parity
                });
            }
        }
    };
    collectRoots(fEven, Parity::Even);
    if (!result.limitDiagnostic) {
        collectRoots(fOdd, Parity::Odd);
    }

    std::ranges::sort(result.roots, {}, &RootState::energy);
    return result;
}

const char *SingleWellSolveOptions::validationError() const {
    if (!positiveFinite(scanStep)) {
        return "scanStep must be finite and positive";
    }
    if (!positiveFinite(rootTolerance)) {
        return "rootTolerance must be finite and positive";
    }
    if (!positiveFinite(scanBoundaryOffsetU)) {
        return "scanBoundaryOffsetU must be finite and positive";
    }
    if (maxRootIterations == 0) {
        return "maxRootIterations must be positive";
    }
    if (maxScanIntervals == 0) {
        return "maxScanIntervals must be positive";
    }
    if (normalizationPartitions == 0 || normalizationPartitions % 2 != 0) {
        return "normalizationPartitions must be positive and even";
    }
    return nullptr;
}

SpectrumResult SingleWellSolver::calculateSpectrum(const SingleWellParameters &parameters,
                                                    const SingleWellSolveOptions &options) const {
    const auto [depth, halfWidth] = parameters;
    if (!positiveFinite(depth) || !positiveFinite(halfWidth)) {
        throw std::invalid_argument("Well depth and half-width must be finite and positive");
    }
    if (const char *error = options.validationError()) {
        return {SpectrumStatus::InvalidOptions, {}, error};
    }

    SpectrumResult result{SpectrumStatus::CompletenessUnverified, {}, "The scan does not establish completeness"};
    result.appliedSingleWellOptions = options;
    const double depthEv = Constants::Convert::energyToNano(depth, m_unitSystem);
    const double halfWidthNm = Constants::Convert::lengthToNano(halfWidth, m_unitSystem);
    if (!positiveFinite(depthEv) || !positiveFinite(halfWidthNm)) {
        result.status = SpectrumStatus::NumericalLimit;
        result.diagnostic = "Well parameters cannot be represented in eV and nm";
        return result;
    }
    auto search = findRoots(depthEv, halfWidthNm, options);
    result.rootFailures = std::move(search.rootFailures);
    if (search.limitDiagnostic) {
        result.status = SpectrumStatus::NumericalLimit;
        result.diagnostic = search.limitDiagnostic;
        return result;
    }

    result.states.reserve(search.roots.size());
    std::size_t failedWaveFunctions = 0;
    std::size_t unrepresentableEnergies = 0;
    for (const auto &root: search.roots) {
        const double energy = Constants::Convert::energyFromNano(root.energy, m_unitSystem);
        if (!(energy > -depth && energy < 0.0)) {
            ++unrepresentableEnergies;
            continue;
        }
        auto state = buildState(root.energy, root.parity, depthEv, halfWidthNm, options.normalizationPartitions);
        state.energy = energy;
        state.psi = psiInInputUnits(std::move(state.psi));
        if (state.waveFunctionFailure) {
            ++failedWaveFunctions;
        }
        result.states.push_back(std::move(state));
    }

    if (!result.rootFailures.empty() || failedWaveFunctions != 0 || unrepresentableEnergies != 0) {
        result.status = SpectrumStatus::Partial;
        result.diagnostic = "Root scan or refinement failures: " + std::to_string(result.rootFailures.size()) +
                            ". Unavailable wave functions: " + std::to_string(failedWaveFunctions);
        if (unrepresentableEnergies != 0) {
            result.diagnostic += ". Energies outside the output unit range: " + std::to_string(unrepresentableEnergies);
        }
    }
    return result;
}

std::function<double(double)> SingleWellSolver::getWaveFunction(const EnergyLevel &level, double V0, double a) const {
    const auto parity = level.isEven ? Parity::Even : Parity::Odd;
    const double energyEv = Constants::Convert::energyToNano(level.energy, m_unitSystem);
    const double depthEv = Constants::Convert::energyToNano(V0, m_unitSystem);
    const double halfWidthNm = Constants::Convert::lengthToNano(a, m_unitSystem);
    return psiInInputUnits(buildState(energyEv, parity, depthEv, halfWidthNm,
                                      legacyOptions.normalizationPartitions).psi);
}

std::function<double(double)> SingleWellSolver::psiInInputUnits(std::function<double(double)> psi) const {
    if (!psi || m_unitSystem == Constants::UnitSystem::Nano) {
        return psi;
    }
    const double amplitudeScale = std::sqrt(m_nmPerInputUnit);
    return [psi = std::move(psi), units = m_unitSystem, amplitudeScale](double x) {
        return amplitudeScale * psi(Constants::Convert::lengthToNano(x, units));
    };
}

SpectrumState SingleWellSolver::buildState(double energyEv, Parity parity, double depthEv, double a,
                                         std::size_t normalizationPartitions) const {
    SpectrumState state{energyEv, parity, {}};
    const double gamma = m_gammaEvNmSquared;

    // Волновые числа: k внутри ямы, kappa снаружи
    const double k = std::sqrt((energyEv + depthEv) / gamma);
    const double kappa = std::sqrt(-energyEv / gamma);
    if (!std::isfinite(k * a) || k <= 0.0 || !std::isfinite(kappa) || kappa <= 0.0) {
        state.waveFunctionFailure = WaveFunctionFailure::WaveNumbersOutOfRange;
        return state;
    }

    // Задаем ненормированную кусочную функцию psi_raw(x)
    std::function<double(double)> rawPsi;
    if (parity == Parity::Even) {
        // Чётная: cos(kx) внутри, cos(ka) * exp(-kappa * (|x| - a)) снаружи
        rawPsi = [=](const double x) {
            const double absX = std::abs(x);
            if (absX <= a) {
                return std::cos(k * x);
            }
            return std::cos(k * a) * std::exp(-kappa * (absX - a));
        };
    } else {
        // Нечётная: sin(kx) внутри, sgn(x) * sin(ka) * exp(-kappa * (|x| - a)) снаружи
        rawPsi = [=](const double x) {
            const double absX = std::abs(x);
            if (absX <= a) {
                return std::sin(k * x);
            }
            const double sign = (x >= 0.0) ? 1.0 : -1.0;
            return sign * std::sin(k * a) * std::exp(-kappa * (absX - a));
        };
    }

    // Нормировка: int_{-inf}^{+inf} |psi_raw(x)|^2 dx = inner + tails.
    // 1) Внутри ямы [-a, a] используем формулу Симпсона.
    auto psiSquared = [=](const double x) {
        const double p = rawPsi(x);
        return p * p;
    };
    const double inner = m_integrator->calc(-a, a, normalizationPartitions, psiSquared);

    // 2) Хвосты |x| > a — точно и аналитически, без обрезки бесконечного интервала:
    //    |psi|^2 = C^2 * e^{-2*kappa*(|x| - a)},  C = psi_raw(a)
    //    int_a^inf C^2 e^{-2*kappa*(x - a)} dx = C^2 / (2*kappa),
    //    два симметричных хвоста дают C^2 / kappa.
    const double C = rawPsi(a);
    const double tails = C * C / kappa;

    const double normSquare = inner + tails;
    if (!std::isfinite(normSquare) || normSquare <= 0.0) {
        state.waveFunctionFailure = WaveFunctionFailure::InvalidNormalization;
        return state;
    }

    const double normFactor = 1.0 / std::sqrt(normSquare);

    // Коэффициенты хранятся по значению и переживают решатель.
    state.psi = [normFactor, rawPsi = std::move(rawPsi)](const double x) {
        return normFactor * rawPsi(x);
    };
    return state;
}
