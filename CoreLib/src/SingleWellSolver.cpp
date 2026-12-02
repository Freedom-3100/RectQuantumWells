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
    constexpr std::size_t normalizationPartitions = 400;

    double validatedMassRatio(const double effectiveMassRatio) {
        if (!std::isfinite(effectiveMassRatio) || effectiveMassRatio <= 0.0) {
            throw std::invalid_argument("Effective mass ratio must be finite and positive");
        }
        return effectiveMassRatio;
    }
}

SingleWellSolver::SingleWellSolver(Constants::UnitSystem unitSystem,
                                   double effectiveMassRatio,
                                   std::shared_ptr<EqSolver<double> > rootSolver,
                                   std::shared_ptr<IntegralCalculator<double> > integrator)
    : m_unitSystem(unitSystem),
      m_effectiveMassRatio(validatedMassRatio(effectiveMassRatio)),
      m_gamma(Constants::getHbar2Div2M(unitSystem, m_effectiveMassRatio)),
      m_rootSolver(std::move(rootSolver)),
      m_integrator(std::move(integrator)) {
    if (!m_rootSolver || !m_integrator) {
        throw std::invalid_argument("Solvers cannot be null");
    }
}

std::vector<EnergyLevel> SingleWellSolver::findLevels(double V0, double a, double scanStep, double iTolerance,
                                                      size_t maxStepsCount) const {
    if (!std::isfinite(V0) || V0 <= 0.0 || !std::isfinite(a) || a <= 0.0 ||
        !std::isfinite(scanStep) || scanStep <= 0.0 || !std::isfinite(iTolerance) || iTolerance <= 0.0) {
        return {};
    }

    const auto search = findRoots(V0, a, {scanStep, iTolerance, maxStepsCount, legacyOptions.maxScanIntervals});
    std::vector<EnergyLevel> levels;
    levels.reserve(search.roots.size());
    for (const auto &root: search.roots) {
        levels.push_back({static_cast<int>(levels.size()), root.energy, root.parity == Parity::Even});
    }
    return levels;
}

SingleWellSolver::LevelSearchResult SingleWellSolver::findRoots(double depth, double halfWidth,
                                                                const SingleWellSolveOptions &options) const {
    const double squaredR = depth * halfWidth * halfWidth / m_gamma;
    if (!std::isfinite(squaredR) || squaredR <= 0.0) {
        return {{}, {}, "The dimensionless well parameter R is outside the representable range"};
    }

    const double R = std::sqrt(squaredR);
    const double leftBound = options.rootTolerance;
    const double rightBound = R - options.rootTolerance;
    if (!(leftBound < rightBound)) {
        return {{}, {}, "The current root tolerance leaves no interval to scan"};
    }

    const double intervalCount = std::ceil((rightBound - leftBound) / options.scanStep);
    // The scanner converts this count to size_t and increments past its last interval.
    if (intervalCount >= static_cast<double>(std::numeric_limits<std::size_t>::max()) ||
        static_cast<std::size_t>(intervalCount) > options.maxScanIntervals) {
        return {{}, {}, "The scan exceeds maxScanIntervals or the representable interval count"};
    }

    auto fEven = [R](const double u) {
        return u * std::sin(u) - std::sqrt(R * R - u * u) * std::cos(u);
    };

    auto fOdd = [R](const double u) {
        return u * std::cos(u) + std::sqrt(R * R - u * u) * std::sin(u);
    };

    LevelSearchResult result;
    const auto collectRoots = [&](const std::function<double(double)> &equation, Parity parity) {
        const auto intervals = RootBracketFinder<double>::findIntervals(equation, leftBound, rightBound,
                                                                        options.scanStep);
        for (const auto &[left, right]: intervals) {
            const auto root = m_rootSolver->solve(equation, left, right, options.rootTolerance,
                                                  options.maxRootIterations);
            if (!root) {
                result.rootFailures.push_back({
                    RootFailureReason::RefinementFailed, RootIntervalVariable::DimensionlessU, left, right, parity
                });
                continue;
            }
            const double u = *root;
            const double energy = -depth + m_gamma * (u * u) / (halfWidth * halfWidth);
            if (energy > -depth && energy < 0.0) {
                result.roots.push_back({energy, parity});
            } else {
                result.rootFailures.push_back({
                    RootFailureReason::EnergyOutOfRange, RootIntervalVariable::DimensionlessU, left, right, parity
                });
            }
        }
    };
    collectRoots(fEven, Parity::Even);
    collectRoots(fOdd, Parity::Odd);

    std::ranges::sort(result.roots, {}, &RootState::energy);
    return result;
}

SpectrumResult SingleWellSolver::calculateSpectrum(const SingleWellParameters &parameters,
                                                    const SingleWellSolveOptions &options) const {
    const auto [depth, halfWidth] = parameters;
    if (!std::isfinite(depth) || depth <= 0.0 || !std::isfinite(halfWidth) || halfWidth <= 0.0) {
        throw std::invalid_argument("Well depth and half-width must be finite and positive");
    }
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

    auto search = findRoots(depth, halfWidth, options);
    if (search.limitDiagnostic) {
        return {SpectrumStatus::NumericalLimit, {}, search.limitDiagnostic};
    }

    SpectrumResult result{SpectrumStatus::CompletenessUnverified, {}, "The scan does not establish completeness",
                          std::move(search.rootFailures)};
    result.states.reserve(search.roots.size());
    std::size_t failedWaveFunctions = 0;
    for (const auto &root: search.roots) {
        auto state = buildState(root.energy, root.parity, depth, halfWidth);
        if (state.waveFunctionFailure) {
            ++failedWaveFunctions;
        }
        result.states.push_back(std::move(state));
    }

    if (!result.rootFailures.empty() || failedWaveFunctions != 0) {
        result.status = SpectrumStatus::Partial;
        result.diagnostic = "Candidate intervals without a usable root: " + std::to_string(result.rootFailures.size()) +
                            ". Unavailable wave functions: " + std::to_string(failedWaveFunctions);
    }
    return result;
}

std::function<double(double)> SingleWellSolver::getWaveFunction(const EnergyLevel &level, double V0, double a) const {
    return buildState(level.energy, level.isEven ? Parity::Even : Parity::Odd, V0, a).psi;
}

SpectrumState SingleWellSolver::buildState(double energy, Parity parity, double V0, double a) const {
    SpectrumState state{energy, parity, {}};
    const double gamma = m_gamma;

    // Волновые числа: k внутри ямы, kappa снаружи
    const double k = std::sqrt((energy + V0) / gamma);
    const double kappa = std::sqrt(-energy / gamma);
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
