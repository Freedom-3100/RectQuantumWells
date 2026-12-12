#include "DoubleWellParameters.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

QuantumProblem makeDoubleWellProblem(const DoubleWellParameters &parameters,
                                    Constants::UnitSystem inputUnits, double effectiveMassRatio) {
    const auto [leftDepth, leftWidth, rightDepth, rightWidth, gap] = parameters;
    const auto positive = [](double value) { return std::isfinite(value) && value > 0.0; };
    if (!positive(leftDepth) || !positive(rightDepth) || !positive(leftWidth) || !positive(rightWidth) ||
        !std::isfinite(gap) || gap < 0.0) {
        throw std::invalid_argument("Double well requires finite positive depths and widths and a non-negative gap");
    }
    const double halfGap = gap / 2.0;
    if (gap > 0.0 && halfGap == 0.0) {
        throw std::invalid_argument("The gap cannot be represented around the origin");
    }
    const double leftOuterMagnitude = halfGap + leftWidth;
    const double rightOuter = halfGap + rightWidth;
    QuantumProblem problem(PotentialProfile({Segment(-leftOuterMagnitude, -halfGap, -leftDepth),
                                             Segment(halfGap, rightOuter, -rightDepth)}),
                           inputUnits, effectiveMassRatio);
    // Recover the residual of adding each width to halfGap (TwoSum).
    const auto additionError = [halfGap](double width, double sum) {
        const double roundedPart = sum - halfGap;
        return std::abs((halfGap - (sum - roundedPart)) + (width - roundedPart));
    };
    const double halfGapError = std::abs(gap - 2.0 * halfGap);
    const double wallError = halfGapError + std::max(additionError(leftWidth, leftOuterMagnitude),
                                                     additionError(rightWidth, rightOuter));
    problem.m_profileConversionError.lengthAbsNm += Constants::Convert::lengthToNano(wallError, inputUnits);
    return problem;
}
