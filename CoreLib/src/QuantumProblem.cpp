#include "QuantumProblem.hpp"

#include "SingleWellParameters.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace {
    bool isRepresentable(double source, double converted) {
        return std::isfinite(converted) && (source == 0.0 || converted != 0.0);
    }

    double roundingError(double source, double converted, Constants::Convert::detail::ScaleToNano scale) {
        if (converted == 0.0) {
            return 0.0;
        }
        // Scale the operands before recovering the residual with FMA, including for subnormal values.
        const int exponent = std::ilogb(converted);
        const double scaledSource = std::scalbn(source, -exponent);
        const double scaledConverted = std::scalbn(converted, -exponent);
        const double residual = scale.divide
            ? std::fma(-scaledConverted, scale.factor, scaledSource) / scale.factor
            : std::fma(scaledSource, scale.factor, -scaledConverted);
        return std::scalbn(std::abs(residual), exponent);
    }
}

QuantumProblem::QuantumProblem(PotentialProfile profileEvNm, double effectiveMassRatio)
    : m_profile(std::move(profileEvNm)), m_effectiveMassRatio(effectiveMassRatio) {
    if (!std::isfinite(effectiveMassRatio) || effectiveMassRatio <= 0.0) {
        throw std::invalid_argument("Effective mass ratio must be finite and positive");
    }
}

QuantumProblem::QuantumProblem(PotentialProfile profile, Constants::UnitSystem inputUnits, double effectiveMassRatio)
    : QuantumProblem(std::move(profile), effectiveMassRatio) {
    if (inputUnits == Constants::UnitSystem::Nano) {
        return;
    }

    const auto lengthScale = Constants::Convert::detail::lengthScaleToNano(inputUnits);
    const auto energyScale = Constants::Convert::detail::energyScaleToNano(inputUnits);
    std::vector<Segment> canonicalSegments;
    canonicalSegments.reserve(m_profile.segments().size());
    for (const auto &segment : m_profile.segments()) {
        const double sourceLeft = segment.GetLeftBoard();
        const double sourceRight = segment.GetRightBoard();
        const double sourcePotential = segment.GetPotentialValue();
        const double leftNm = lengthScale.apply(sourceLeft);
        const double rightNm = lengthScale.apply(sourceRight);
        const double potentialEv = energyScale.apply(sourcePotential);
        if (!isRepresentable(sourceLeft, leftNm) || !isRepresentable(sourceRight, rightNm) || !(leftNm < rightNm)) {
            throw std::invalid_argument("A profile interval cannot be represented in nm");
        }
        if (!isRepresentable(sourcePotential, potentialEv) ||
            (!canonicalSegments.empty() && potentialEv == canonicalSegments.back().GetPotentialValue())) {
            throw std::invalid_argument("A potential step cannot be represented in eV");
        }
        m_profileConversionError.lengthAbsNm = std::max({m_profileConversionError.lengthAbsNm,
            roundingError(sourceLeft, leftNm, lengthScale), roundingError(sourceRight, rightNm, lengthScale)});
        m_profileConversionError.potentialAbsEv = std::max(m_profileConversionError.potentialAbsEv,
                                                           roundingError(sourcePotential, potentialEv, energyScale));
        canonicalSegments.emplace_back(leftNm, rightNm, potentialEv);
    }
    m_profile = PotentialProfile(std::move(canonicalSegments));
}

PotentialProfile makeSingleWellProfile(const SingleWellParameters &parameters) {
    if (!std::isfinite(parameters.depth) || parameters.depth <= 0.0) {
        throw std::invalid_argument("Well depth must be finite and positive");
    }
    if (!std::isfinite(parameters.halfWidth) || parameters.halfWidth <= 0.0) {
        throw std::invalid_argument("Well half-width must be finite and positive");
    }

    return PotentialProfile({Segment(-parameters.halfWidth, parameters.halfWidth, -parameters.depth)});
}

QuantumProblem makeSingleWellProblem(const SingleWellParameters &parameters,
                                    Constants::UnitSystem inputUnits, double effectiveMassRatio) {
    return QuantumProblem(makeSingleWellProfile(parameters), inputUnits, effectiveMassRatio);
}
