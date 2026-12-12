#include "DoubleWellDescriptor.hpp"

#include "DoubleWellParameters.hpp"
#include "UiConfig.hpp"

namespace {
    const QString LEFT_DEPTH = QStringLiteral("leftDepth");
    const QString LEFT_WIDTH = QStringLiteral("leftWidth");
    const QString RIGHT_DEPTH = QStringLiteral("rightDepth");
    const QString RIGHT_WIDTH = QStringLiteral("rightWidth");
    const QString GAP = QStringLiteral("gap");

    constexpr double DEFAULT_DEPTH_EV = 1.0;
    constexpr double MIN_WIDTH_NM = 0.01;
    constexpr double MAX_WIDTH_NM = 10.0;
    constexpr double DEFAULT_WIDTH_NM = 1.0;
    constexpr double MIN_GAP_NM = 0.0;
    constexpr double MAX_GAP_NM = 1000.0;
    constexpr double DEFAULT_GAP_NM = 1.0;
}

QString DoubleWellDescriptor::displayName() const {
    return QStringLiteral("Две ямы");
}

std::vector<ParameterSpec> DoubleWellDescriptor::parameters() const {
    return {
        {LEFT_DEPTH, QStringLiteral("Глубина слева"), ParameterDimension::Energy,
         UiConfig::MIN_DEPTH_EV, UiConfig::MAX_DEPTH_EV, DEFAULT_DEPTH_EV, UiConfig::DEPTH_STEP_EV},
        {LEFT_WIDTH, QStringLiteral("Полная ширина слева"), ParameterDimension::Length,
         MIN_WIDTH_NM, MAX_WIDTH_NM, DEFAULT_WIDTH_NM, UiConfig::LENGTH_STEP_NM},
        {RIGHT_DEPTH, QStringLiteral("Глубина справа"), ParameterDimension::Energy,
         UiConfig::MIN_DEPTH_EV, UiConfig::MAX_DEPTH_EV, DEFAULT_DEPTH_EV, UiConfig::DEPTH_STEP_EV},
        {RIGHT_WIDTH, QStringLiteral("Полная ширина справа"), ParameterDimension::Length,
         MIN_WIDTH_NM, MAX_WIDTH_NM, DEFAULT_WIDTH_NM, UiConfig::LENGTH_STEP_NM},
        {GAP, QStringLiteral("Зазор между ямами"), ParameterDimension::Length,
         MIN_GAP_NM, MAX_GAP_NM, DEFAULT_GAP_NM, UiConfig::LENGTH_STEP_NM}
    };
}

std::vector<ParameterLink> DoubleWellDescriptor::parameterLinks() const {
    return {{LEFT_DEPTH, RIGHT_DEPTH}, {LEFT_WIDTH, RIGHT_WIDTH}};
}

QuantumProblem DoubleWellDescriptor::makeProblem(const ParameterValues &canonicalValues) const {
    const DoubleWellParameters parameters{
        .leftDepth = requireParameter(canonicalValues, LEFT_DEPTH),
        .leftWidth = requireParameter(canonicalValues, LEFT_WIDTH),
        .rightDepth = requireParameter(canonicalValues, RIGHT_DEPTH),
        .rightWidth = requireParameter(canonicalValues, RIGHT_WIDTH),
        .gap = requireParameter(canonicalValues, GAP)
    };
    return makeDoubleWellProblem(parameters, Constants::UnitSystem::Nano, UiConfig::ELECTRON_MASS_RATIO);
}
