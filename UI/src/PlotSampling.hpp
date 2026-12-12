#ifndef RECTQUANTUMWELLS_PLOTSAMPLING_HPP
#define RECTQUANTUMWELLS_PLOTSAMPLING_HPP

#include <algorithm>
#include <cmath>
#include <functional>
#include <numeric>
#include <stdexcept>
#include <vector>

namespace PlotSampling {
    struct Range {
        double left;
        double right;
        [[nodiscard]] double width() const { return right - left; }
    };

    inline std::vector<double> partition(Range view, const std::vector<double> &walls) {
        if (!std::isfinite(view.width()) || view.width() <= 0.0) {
            throw std::invalid_argument("Недопустимый диапазон графика");
        }
        std::vector<double> edges{view.left, view.right};
        for (const double wall: walls) {
            if (wall > view.left && wall < view.right) {
                edges.push_back(wall);
            }
        }
        std::ranges::sort(edges);
        edges.erase(std::unique(edges.begin(), edges.end()), edges.end());
        return edges;
    }

    /// samplesCount includes both endpoints. Wall samples and mandatory midpoints in
    /// excess of this budget are added independently.
    inline std::vector<double> makeGrid(Range view, int samplesCount, const std::vector<double> &walls,
                                        const std::function<double(Range)> &preferredSamples = {}) {
        constexpr int ENDPOINT_COUNT = 2;
        if (samplesCount < ENDPOINT_COUNT) {
            throw std::invalid_argument("Недостаточно точек сетки");
        }
        const auto edges = partition(view, walls);
        struct Interval {
            Range range;
            double midpoint;
            int extraSamples = 0;
            double demand = 0.0;
        };

        std::vector<Interval> intervals;
        std::vector<double> grid = edges;
        const int interiorBudget = samplesCount - ENDPOINT_COUNT;
        for (std::size_t i = 1; i < edges.size(); ++i) {
            const Range range{edges[i - 1], edges[i]};
            const double midpoint = std::midpoint(range.left, range.right);
            if (!(range.left < midpoint && midpoint < range.right)) {
                continue; // Adjacent representable coordinates have no interior.
            }

            intervals.push_back({range, midpoint});
            if (preferredSamples) {
                intervals.back().demand = std::clamp(
                    std::ceil(preferredSamples(range)) - 1.0, 0.0, static_cast<double>(interiorBudget));
            }

            if (i > 1) {
                grid.push_back(std::nextafter(range.left, range.right));
            }
            if (i + 1 < edges.size()) {
                grid.push_back(std::nextafter(range.right, range.left));
            }
        }

        const auto distribute = [&intervals](int count, auto weight) {
            if (count == 0) {
                return;
            }
            long double total = 0.0;
            for (const auto &interval: intervals) {
                total += weight(interval);
            }
            if (total == 0.0) {
                return;
            }
            long double cumulative = 0.0;
            int assigned = 0;
            for (auto &interval: intervals) {
                cumulative += weight(interval);
                const int next = static_cast<int>(count * (cumulative / total));
                interval.extraSamples += next - assigned;
                assigned = next;
            }
        };

        const int remaining = std::max(0, interiorBudget - static_cast<int>(intervals.size()));
        const double demand = std::accumulate(intervals.begin(), intervals.end(), 0.0,
                                              [](double sum, const Interval &interval) {
                                                  return sum + interval.demand;
                                              });
        const int targeted = static_cast<int>(std::min(demand, static_cast<double>(remaining)));
        distribute(targeted, [](const Interval &interval) { return interval.demand; });
        distribute(remaining - targeted, [](const Interval &interval) { return interval.range.width(); });

        for (const auto &interval: intervals) {
            grid.push_back(interval.midpoint);
            const int leftCount = interval.extraSamples / 2;
            const int rightCount = interval.extraSamples - leftCount;
            for (int i = 1; i <= leftCount; ++i) {
                grid.push_back(std::lerp(interval.range.left, interval.midpoint,
                                         static_cast<double>(i) / (leftCount + 1)));
            }
            for (int i = 1; i <= rightCount; ++i) {
                grid.push_back(std::lerp(interval.midpoint, interval.range.right,
                                         static_cast<double>(i) / (rightCount + 1)));
            }
        }
        std::ranges::sort(grid);
        grid.erase(std::unique(grid.begin(), grid.end()), grid.end());
        return grid;
    }
}

#endif
