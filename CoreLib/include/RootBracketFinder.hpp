//
// Created by Mikhail on 06.11.2026.
//

#ifndef RECTQUANTUMWELLS_ROOTBRACKETFINDER_HPP
#define RECTQUANTUMWELLS_ROOTBRACKETFINDER_HPP

#include <cmath>
#include <cstddef>
#include <functional>
#include <limits>
#include <optional>
#include <utility>
#include <vector>

#include "RootSearchTypes.hpp"

template<std::floating_point T>
struct RootScanResult {
    RootScanStatus status = RootScanStatus::Finished;
    std::vector<RootInterval<T>> intervals;
    std::optional<RootInterval<T>> stoppedAt;
};

template<std::floating_point T>
class RootBracketFinder {
public:
    /// Reports grid candidates. A cell can hide multiple roots or a root without a sign change.
    /// maxSteps limits the number of grid cells. A completed scan evaluates maxSteps + 1 points at most.
    [[nodiscard]] static RootScanResult<T> findIntervals(const std::function<T(T)> &function, T left, T right,
                                                         T requestedStep, std::size_t maxSteps) {
        if (!function || !std::isfinite(left) || !std::isfinite(right) || left == right ||
            !std::isfinite(requestedStep) || requestedStep <= T{0} || maxSteps == 0) {
            return {RootScanStatus::InvalidInput, {}, std::nullopt};
        }
        if (left > right) {
            std::swap(left, right);
        }

        // Halve the endpoints only when their difference could overflow.
        const bool widthMayOverflow = left < T{0} && right >= std::numeric_limits<T>::max() + left;
        const T widthInSteps = widthMayOverflow
            ? ((right / T{2} - left / T{2}) / requestedStep) * T{2}
            : (right - left) / requestedStep;
        const T requestedCount = std::ceil(widthInSteps);
        const T sizeLimit = std::ldexp(T{1}, std::numeric_limits<std::size_t>::digits);
        if (requestedCount >= sizeLimit) {
            return {RootScanStatus::BudgetExceeded, {}, RootInterval<T>{left, right}};
        }
        const auto steps = requestedCount > T{0} ? static_cast<std::size_t>(requestedCount) : std::size_t{1};
        if (steps > maxSteps) {
            return {RootScanStatus::BudgetExceeded, {}, RootInterval<T>{left, right}};
        }

        RootScanResult<T> result;
        T previous = left;
        T previousValue = function(previous);
        if (!std::isfinite(previousValue)) {
            return {RootScanStatus::NonFiniteValue, {}, RootInterval<T>{previous, previous}};
        }
        if (previousValue == T{0}) {
            result.intervals.push_back({previous, previous});
        }

        for (std::size_t i = 0; i < steps; ++i) {
            const T fraction = static_cast<T>(i + 1) / static_cast<T>(steps);
            const T current = std::lerp(left, right, fraction);
            if (!(current > previous) || (current == right && i + 1 < steps)) {
                result.status = RootScanStatus::PrecisionLimit;
                result.stoppedAt = RootInterval<T>{previous, current};
                return result;
            }
            const T value = function(current);
            if (!std::isfinite(value)) {
                result.status = RootScanStatus::NonFiniteValue;
                result.stoppedAt = RootInterval<T>{previous, current};
                return result;
            }
            if (value == T{0}) {
                result.intervals.push_back({current, current});
            } else if (previousValue != T{0} && std::signbit(previousValue) != std::signbit(value)) {
                result.intervals.push_back({previous, current});
            }

            previous = current;
            previousValue = value;
        }
        return result;
    }
};

#endif // RECTQUANTUMWELLS_ROOTBRACKETFINDER_HPP
