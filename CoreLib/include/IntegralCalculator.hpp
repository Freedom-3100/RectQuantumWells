//
// Created by Mikhail on 06.11.2026.
//

#ifndef RECTQUANTUMWELLS_INTEGRALCALCULATOR_HPP
#define RECTQUANTUMWELLS_INTEGRALCALCULATOR_HPP
#include <cmath>
#include <functional>
#include <limits>
#include <stdexcept>

template<typename T>
class IntegralCalculator {
public:
    virtual ~IntegralCalculator() = default;

    virtual T calc(T left, T right, size_t numberOfPartitions,
                   const std::function<T(T)> &function) const = 0;

    [[nodiscard]] virtual int getOrder() const = 0;
};


template<typename T>
class Simpson final : public IntegralCalculator<T> {
public:
    T calc(T left, T right, size_t numberOfPartitions,
           const std::function<T(T)> &function) const override {
        if (numberOfPartitions == 0 || numberOfPartitions == std::numeric_limits<size_t>::max()) {
            throw std::invalid_argument("Invalid Simpson partition count");
        }
        if (numberOfPartitions % 2 != 0)
            numberOfPartitions++;

        const T simpleStep = (right - left) / numberOfPartitions;
        T result = 0.0;
        result += function(left) + function(right);
        for (size_t i = 1; i < numberOfPartitions; i++) {
            result += i % 2 == 0
                          ? 2.0 * function(left + i * simpleStep)
                          : 4.0 * function(left + i * simpleStep);
        }
        return result * simpleStep / 3.0;
    }

    [[nodiscard]] int getOrder() const override { return 4; }
};


template<typename T>
class RungeMethod final {
public:
    enum class Status { Converged, InvalidInput, NonFiniteValue, PartitionLimit };

    struct RungeInfo {
        size_t stepsCount;
        T integralValue;
        T rungeError;
        Status status;
    };

    static RungeInfo integrate(T left, T right, T eps, const std::function<T(T)> &function,
                               const IntegralCalculator<T> &calculator, size_t maxSteps,
                               size_t initialPartitions = 2) {
        constexpr size_t refinementFactor = 2;
        const T unknown = std::numeric_limits<T>::quiet_NaN();
        if (!std::isfinite(left) || !std::isfinite(right) || !std::isfinite(eps) || eps <= T{0} ||
            !function || calculator.getOrder() <= 0 || initialPartitions < 2 || initialPartitions % 2 != 0 ||
            maxSteps < initialPartitions) {
            return {0, unknown, unknown, Status::InvalidInput};
        }
        const T denominator = std::pow(static_cast<T>(refinementFactor), calculator.getOrder()) - T{1};
        if (!std::isfinite(denominator)) {
            return {0, unknown, unknown, Status::InvalidInput};
        }
        size_t steps = initialPartitions;
        T current = calculator.calc(left, right, steps, function);
        RungeInfo result{steps, current, unknown, Status::PartitionLimit};
        if (!std::isfinite(current)) {
            return {steps, unknown, unknown, Status::NonFiniteValue};
        }
        while (steps <= maxSteps / refinementFactor) {
            steps *= refinementFactor;
            const T previous = current;
            current = calculator.calc(left, right, steps, function);
            const T correction = (current - previous) / denominator;
            if (!std::isfinite(current + correction)) {
                return {steps, unknown, unknown, Status::NonFiniteValue};
            }
            const T error = std::abs(correction);
            result = {steps, current + correction, error, error <= eps ? Status::Converged : Status::PartitionLimit};
            if (result.status == Status::Converged) {
                break;
            }
        }
        return result;
    }

    static T calc(T left, T right, T eps, const std::function<T(T)> &function,
                  const IntegralCalculator<T> &calculator, size_t maxSteps = 1048576) {
        return integrate(left, right, eps, function, calculator, maxSteps).integralValue;
    }
};

#endif //RECTQUANTUMWELLS_INTEGRALCALCULATOR_HPP
