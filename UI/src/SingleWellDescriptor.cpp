#include "SingleWellDescriptor.hpp"

#include "SingleWellParameters.hpp"
#include "UiConfig.hpp"

namespace {
    const QString DEPTH = QStringLiteral("depth");
    const QString HALF_WIDTH = QStringLiteral("halfWidth");

    constexpr double DEFAULT_DEPTH_EV = 10.0;
    constexpr double MIN_HALF_WIDTH_NM = 0.01;
    constexpr double MAX_HALF_WIDTH_NM = 5.0;
    constexpr double DEFAULT_HALF_WIDTH_NM = 1.0;
}

QString SingleWellDescriptor::displayName() const {
    return QStringLiteral("Одиночная яма");
}

std::vector<ParameterSpec> SingleWellDescriptor::parameters() const {
    return {
        {DEPTH, QStringLiteral("Глубина V₀"), ParameterDimension::Energy,
         UiConfig::MIN_DEPTH_EV, UiConfig::MAX_DEPTH_EV, DEFAULT_DEPTH_EV, UiConfig::DEPTH_STEP_EV},
        {HALF_WIDTH, QStringLiteral("Полуширина a"), ParameterDimension::Length,
         MIN_HALF_WIDTH_NM, MAX_HALF_WIDTH_NM, DEFAULT_HALF_WIDTH_NM, UiConfig::LENGTH_STEP_NM}
    };
}

QuantumProblem SingleWellDescriptor::makeProblem(const ParameterValues &canonicalValues) const {
    const SingleWellParameters parameters{
        .depth = requireParameter(canonicalValues, DEPTH),
        .halfWidth = requireParameter(canonicalValues, HALF_WIDTH)
    };
    return makeSingleWellProblem(parameters, Constants::UnitSystem::Nano, UiConfig::ELECTRON_MASS_RATIO);
}
