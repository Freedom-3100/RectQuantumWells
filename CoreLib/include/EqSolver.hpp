//
// Created by Mikhail on 06.11.2026.
//

#ifndef RECTQUANTUMWELLS_EQSOLVER_HPP
#define RECTQUANTUMWELLS_EQSOLVER_HPP

#include <cmath>
#include <cstddef>
#include <functional>
#include <numeric>
#include <optional>
#include <utility>

#include "RootSearchTypes.hpp"

template<std::floating_point T>
struct RootSolveResult {
    RootSolveStatus status;
    // Last bounds reached. A failed result may report the input interval for diagnostics.
    std::optional<RootInterval<T>> interval;
    std::size_t iterations = 0;

    [[nodiscard]] std::optional<T> root() const {
        if (interval && (status == RootSolveStatus::ExactRoot || status == RootSolveStatus::Converged)) {
            return std::midpoint(interval->left, interval->right);
        }
        return std::nullopt;
    }
};

template<std::floating_point T>
class EqSolver {
public:
    virtual ~EqSolver() = default;

    /// Refines a candidate for a continuous function. maxIterations counts midpoint evaluations.
    [[nodiscard]] virtual RootSolveResult<T> refine(const std::function<T(T)> &function,
                                                    RootInterval<T> interval, T coordinateTolerance,
                                                    std::size_t maxIterations) const = 0;

    [[nodiscard]] std::optional<T> solve(const std::function<T(T)> &function, T left, T right,
                                         T coordinateTolerance, std::size_t maxIterations) const {
        return refine(function, {left, right}, coordinateTolerance, maxIterations).root();
    }
};

template<std::floating_point T>
class DichotomySolver final : public EqSolver<T> {
public:
    [[nodiscard]] RootSolveResult<T> refine(const std::function<T(T)> &function, RootInterval<T> interval,
                                            T coordinateTolerance, std::size_t maxIterations) const override {
        auto &[left, right] = interval;
        if (!function || !std::isfinite(left) || !std::isfinite(right) ||
            !std::isfinite(coordinateTolerance) || coordinateTolerance <= T{0} || maxIterations == 0) {
            return {RootSolveStatus::InvalidInput, std::nullopt};
        }
        if (left > right) {
            std::swap(left, right);
        }

        const T leftValue = function(left);
        if (!std::isfinite(leftValue)) {
            return {RootSolveStatus::NonFiniteValue, interval};
        }
        if (leftValue == T{0}) {
            return {RootSolveStatus::ExactRoot, RootInterval<T>{left, left}};
        }
        if (left == right) {
            return {RootSolveStatus::NotBracketed, interval};
        }

        const T rightValue = function(right);
        if (!std::isfinite(rightValue)) {
            return {RootSolveStatus::NonFiniteValue, interval};
        }
        if (rightValue == T{0}) {
            return {RootSolveStatus::ExactRoot, RootInterval<T>{right, right}};
        }

        const bool leftIsNegative = std::signbit(leftValue);
        if (leftIsNegative == std::signbit(rightValue)) {
            return {RootSolveStatus::NotBracketed, interval};
        }

        std::size_t iterations = 0;
        for (;;) {
            const T middle = std::midpoint(left, right);
            if (distanceWithinTolerance(left, middle, coordinateTolerance) &&
                distanceWithinTolerance(middle, right, coordinateTolerance)) {
                return {RootSolveStatus::Converged, interval, iterations};
            }
            if (middle == left || middle == right) {
                return {RootSolveStatus::PrecisionLimit, interval, iterations};
            }
            if (iterations == maxIterations) {
                return {RootSolveStatus::IterationLimit, interval, iterations};
            }

            const T value = function(middle);
            ++iterations;
            if (!std::isfinite(value)) {
                return {RootSolveStatus::NonFiniteValue, interval, iterations};
            }
            if (value == T{0}) {
                return {RootSolveStatus::ExactRoot, RootInterval<T>{middle, middle}, iterations};
            }
            if (std::signbit(value) == leftIsNegative) {
                left = middle;
            } else {
                right = middle;
            }
        }
    }

private:
    static bool distanceWithinTolerance(T lower, T upper, T tolerance) {
        const T distance = upper - lower;
        if (distance != tolerance) {
            return distance < tolerance;
        }

        // At equality, subtract the larger summand from the rounded sum (FastTwoSum).
        // The subtraction is exact, so compare its result with the smaller summand.
        if (std::abs(upper) >= std::abs(lower)) {
            return distance - upper >= -lower;
        }
        return distance + lower >= upper;
    }
};

#endif // RECTQUANTUMWELLS_EQSOLVER_HPP
