#include "QuantumProblem.hpp"

#include "SingleWellParameters.hpp"

#include <cmath>
#include <stdexcept>
#include <utility>

QuantumProblem::QuantumProblem(PotentialProfile profile, Constants::UnitSystem unitSystem,
                               double effectiveMassRatio)
    : m_profile(std::move(profile)), m_unitSystem(unitSystem), m_effectiveMassRatio(effectiveMassRatio) {
    if (!std::isfinite(effectiveMassRatio) || effectiveMassRatio <= 0.0) {
        throw std::invalid_argument("Effective mass ratio must be finite and positive");
    }
    if (Constants::getHbar2Div2M(unitSystem) <= 0.0) {
        throw std::invalid_argument("Unknown unit system");
    }
}

QuantumProblem makeSingleWellProblem(const SingleWellParameters &parameters,
                                   Constants::UnitSystem unitSystem, double effectiveMassRatio) {
    if (!std::isfinite(parameters.depth) || parameters.depth <= 0.0) {
        throw std::invalid_argument("Well depth must be finite and positive");
    }
    if (!std::isfinite(parameters.halfWidth) || parameters.halfWidth <= 0.0) {
        throw std::invalid_argument("Well half-width must be finite and positive");
    }

    PotentialProfile profile({Segment(-parameters.halfWidth, parameters.halfWidth, -parameters.depth)});
    return QuantumProblem(std::move(profile), unitSystem, effectiveMassRatio);
}
