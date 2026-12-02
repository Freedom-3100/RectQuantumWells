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
        levels.push_back({static_cast<int>(levels.size()), root.energy, root.isEven});
    }
    return levels;
}

SingleWellSolver::LevelSearchResult SingleWellSolver::findRoots(double depth, double halfWidth,
                                                                const SolveOptions &options) const {
    const double squaredR = depth * halfWidth * halfWidth / m_gamma;
    if (!std::isfinite(squaredR) || squaredR <= 0.0) {
        return {{}, 0, "The dimensionless well parameter R is outside the representable range"};
    }

    const double R = std::sqrt(squaredR);
    const double leftBound = options.rootTolerance;
    const double rightBound = R - options.rootTolerance;
    if (!(leftBound < rightBound)) {
        return {{}, 0, "The current root tolerance leaves no interval to scan"};
    }

    const double intervalCount = std::ceil((rightBound - leftBound) / options.scanStep);
    // The scanner converts this count to size_t and increments past its last interval.
    if (intervalCount >= static_cast<double>(std::numeric_limits<std::size_t>::max()) ||
        static_cast<std::size_t>(intervalCount) > options.maxScanIntervals) {
        return {{}, 0, "The scan exceeds maxScanIntervals or the representable interval count"};
    }

    auto fEven = [R](const double u) {
        return u * std::sin(u) - std::sqrt(R * R - u * u) * std::cos(u);
    };

    auto fOdd = [R](const double u) {
        return u * std::cos(u) + std::sqrt(R * R - u * u) * std::sin(u);
    };

    LevelSearchResult result;
    const auto collectRoots = [&](const std::function<double(double)> &equation, bool isEven) {
        const auto intervals = RootBracketFinder<double>::findIntervals(equation, leftBound, rightBound,
                                                                        options.scanStep);
        for (const auto &[left, right]: intervals) {
            const auto root = m_rootSolver->solve(equation, left, right, options.rootTolerance,
                                                  options.maxRootIterations);
            if (root) {
                const double u = *root;
                const double energy = -depth + m_gamma * (u * u) / (halfWidth * halfWidth);
                if (energy > -depth && energy < 0.0) {
                    result.roots.push_back({energy, isEven});
                    continue;
                }
            }
            ++result.failedIntervals;
        }
    };
    collectRoots(fEven, true);
    collectRoots(fOdd, false);

    std::ranges::sort(result.roots, {}, &RootState::energy);
    return result;
}

SpectrumResult SingleWellSolver::calculateSpectrum(double depth, double halfWidth, const SolveOptions &options) const {
    const auto search = findRoots(depth, halfWidth, options);
    if (search.limitDiagnostic) {
        return {SpectrumStatus::NumericalLimit, {}, search.limitDiagnostic};
    }

    SpectrumResult result{SpectrumStatus::CompletenessUnverified, {}, "The scan does not establish completeness"};
    result.states.reserve(search.roots.size());
    std::size_t failedWaveFunctions = 0;
    for (const auto &root: search.roots) {
        auto psi = buildWaveFunction(root.energy, root.isEven, depth, halfWidth);
        if (psi) {
            result.states.push_back({root.energy, root.isEven ? Parity::Even : Parity::Odd, std::move(psi)});
        } else {
            ++failedWaveFunctions;
        }
    }

    if (search.failedIntervals != 0 || failedWaveFunctions != 0) {
        result.status = SpectrumStatus::Partial;
        result.diagnostic = "Candidate intervals without a usable root: " + std::to_string(search.failedIntervals) +
                            ". Wave functions that could not be normalized: " + std::to_string(failedWaveFunctions);
    }
    return result;
}

std::function<double(double)> SingleWellSolver::getWaveFunction(const EnergyLevel &level, double V0, double a) const {
    return buildWaveFunction(level.energy, level.isEven, V0, a);
}

std::function<double(double)> SingleWellSolver::buildWaveFunction(double energy, bool isEven, double V0, double a) const {
    const double gamma = m_gamma;

    // Волновые числа: k внутри ямы, kappa снаружи
    const double k = std::sqrt((energy + V0) / gamma);
    const double kappa = std::sqrt(-energy / gamma);
    if (!std::isfinite(k * a) || !std::isfinite(kappa) || kappa <= 0.0) {
        return {};
    }

    // Задаем ненормированную кусочную функцию psi_raw(x)
    std::function<double(double)> rawPsi;
    if (isEven) {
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
        return {};
    }

    const double normFactor = 1.0 / std::sqrt(normSquare);

    // Коэффициенты хранятся по значению и переживают решатель.
    return [=](const double x) {
        return normFactor * rawPsi(x);
    };
}
