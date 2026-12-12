#include "PlotData.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <numeric>

#include "PlotSampling.hpp"
#include "UiConfig.hpp"

namespace {
    using PlotSampling::Range;

    double waveNumber(double energyDifference, double sqrtKinetic) {
        return std::sqrt(energyDifference) / sqrtKinetic;
    }

    double visibleDecayWidth(double kappa) {
        return -std::log(UiConfig::VISIBLE_TAIL_FRACTION) / kappa;
    }

    Range plotRange(const PotentialProfile &profile, std::optional<Range> curveEnergies, double sqrtKinetic) {
        const auto support = profile.GetMPotentialBoards();
        if (!support) {
            return {-UiConfig::EMPTY_PROFILE_HALF_WIDTH_NM, UiConfig::EMPTY_PROFILE_HALF_WIDTH_NM};
        }
        const auto [left, right] = *support;
        double margin = (right - left) * UiConfig::X_MARGIN_FRACTION;
        if (curveEnergies && curveEnergies->right < 0.0) {
            margin = std::max(margin, visibleDecayWidth(waveNumber(-curveEnergies->right, sqrtKinetic)));
        }
        return {left - margin, right + margin};
    }

    std::vector<double> sampleGrid(Range view, const PotentialProfile &profile, std::optional<Range> energies,
                                   double sqrtKinetic) {
        const auto walls = profile.GetJumpBoards();
        if (!energies) {
            return PlotSampling::makeGrid(view, UiConfig::PLOT_SAMPLES_COUNT, walls);
        }

        auto grid = PlotSampling::makeGrid(view, UiConfig::PLOT_SAMPLES_COUNT, walls, [&](Range interval) {
            const double potential = profile.GetPotentialValue(std::midpoint(interval.left, interval.right));
            if (energies->right <= potential) {
                return 0.0;
            }
            return UiConfig::SAMPLES_PER_HALF_WAVE * (waveNumber(energies->right - potential, sqrtKinetic)
                                                       * interval.width() / std::numbers::pi);
        });

        // Resolve steep exponential components next to a wall even when the surrounding
        // plateau is much longer than their decay length.
        const auto edges = PlotSampling::partition(view, walls);
        for (std::size_t i = 1; i < edges.size(); ++i) {
            const Range piece{edges[i - 1], edges[i]};
            const double potential = profile.GetPotentialValue(std::midpoint(piece.left, piece.right));
            for (const double energy: {energies->left, energies->right}) {
                if (energy >= potential) {
                    continue;
                }
                const double width = std::min(piece.width(),
                                              visibleDecayWidth(waveNumber(potential - energy, sqrtKinetic)));
                for (int j = 1; j <= UiConfig::TAIL_SAMPLES_PER_SIDE; ++j) {
                    const double distance = width * (static_cast<double>(j) / UiConfig::TAIL_SAMPLES_PER_SIDE);
                    const double fromLeft = piece.left + distance;
                    const double fromRight = piece.right - distance;
                    if (piece.left < fromLeft && fromLeft < piece.right) {
                        grid.push_back(fromLeft);
                    }
                    if (piece.left < fromRight && fromRight < piece.right) {
                        grid.push_back(fromRight);
                    }
                }
            }
        }
        std::ranges::sort(grid);
        grid.erase(std::unique(grid.begin(), grid.end()), grid.end());
        return grid;
    }

    struct SampledCurve {
        QVector<QCPGraphData> points;
        double maxAbs = 0.0;
    };

    std::optional<SampledCurve> sampleCurve(const SpectrumState &state, const std::vector<double> &grid) {
        if (!state.psi) {
            return std::nullopt;
        }
        SampledCurve curve;
        curve.points.reserve(static_cast<qsizetype>(grid.size()));
        try {
            for (const double x: grid) {
                const double psi = state.psi(x);
                if (!std::isfinite(psi)) {
                    return std::nullopt;
                }
                curve.maxAbs = std::max(curve.maxAbs, std::abs(psi));
                curve.points.push_back({x, psi});
            }
        } catch (const std::exception &) {
            return std::nullopt;
        }
        if (curve.maxAbs == 0.0) {
            return std::nullopt;
        }
        return curve;
    }

    void includeEnergy(std::optional<Range> &range, double energy) {
        if (!range) {
            range = Range{energy, energy};
            return;
        }
        range->left = std::min(range->left, energy);
        range->right = std::max(range->right, energy);
    }

    QSharedPointer<QCPGraphDataContainer> graphData(const QVector<QCPGraphData> &points) {
        auto data = QSharedPointer<QCPGraphDataContainer>::create();
        data->set(points, true);
        return data;
    }
}

PlotData preparePlot(const SolvedProblem &solved) {
    const auto &profile = solved.problem.profile();
    const auto &states = solved.result.states;

    std::optional<Range> levelEnergies;
    std::optional<Range> curveEnergies;
    std::size_t finiteLevels = 0;
    for (const auto &state: states) {
        if (std::isfinite(state.energy)) {
            includeEnergy(levelEnergies, state.energy);
            ++finiteLevels;
            if (state.psi) {
                includeEnergy(curveEnergies, state.energy);
            }
        }
    }

    const double sqrtKinetic = std::sqrt(Constants::getHbar2Div2M(Constants::UnitSystem::Nano,
                                                                solved.problem.effectiveMassRatio()));
    if (curveEnergies && (!std::isfinite(sqrtKinetic) || sqrtKinetic <= 0.0)) {
        throw std::range_error("Невозможно вычислить масштаб координат волновой функции");
    }
    const Range view = plotRange(profile, curveEnergies, sqrtKinetic);
    const auto grid = sampleGrid(view, profile, curveEnergies, sqrtKinetic);

    PlotData plot;
    plot.xRange = {view.left, view.right};
    plot.levels.resize(states.size());
    plot.unavailableCurves = finiteLevels;

    QVector<QCPGraphData> potential;
    potential.reserve(static_cast<qsizetype>(grid.size()));
    double bottom = levelEnergies ? std::min(0.0, levelEnergies->left) : 0.0;
    double top = levelEnergies ? std::max(0.0, levelEnergies->right) : 0.0;
    for (const double x: grid) {
        const double value = profile.GetPotentialValue(x);
        potential.push_back({x, value});
        bottom = std::min(bottom, value);
        top = std::max(top, value);
    }
    plot.potential = graphData(potential);

    std::vector<std::optional<SampledCurve>> samples(states.size());
    double maxPsi = 0.0;
    for (std::size_t i = 0; i < states.size(); ++i) {
        const auto &state = states[i];
        if (std::isfinite(state.energy)) {
            auto &level = plot.levels[i];
            level.energy = graphData({{view.left, state.energy}, {view.right, state.energy}});
            level.parity = state.parity;
            samples[i] = sampleCurve(state, grid);
            if (samples[i]) {
                maxPsi = std::max(maxPsi, samples[i]->maxAbs);
            }
        }
    }

    const double spacing = finiteLevels > 1 && levelEnergies->width() > 0.0
                               ? levelEnergies->width() / static_cast<double>(finiteLevels - 1)
                               : top - bottom;
    const double displayAmplitudeEv = UiConfig::PSI_AMPLITUDE_FRACTION * spacing;

    for (std::size_t i = 0; i < states.size(); ++i) {
        if (!samples[i]) {
            continue;
        }
        auto &points = samples[i]->points;
        for (auto &point: points) {
            point.value = states[i].energy + displayAmplitudeEv * (point.value / maxPsi);
            bottom = std::min(bottom, point.value);
            top = std::max(top, point.value);
        }
        plot.levels[i].curve = graphData(points);
        --plot.unavailableCurves;
    }

    const double span = top > bottom ? top - bottom : UiConfig::FLAT_PROFILE_ENERGY_SPAN_EV;
    const double margin = UiConfig::ENERGY_MARGIN_FRACTION * span;
    plot.yRange = {bottom - margin, top + margin};
    return plot;
}
