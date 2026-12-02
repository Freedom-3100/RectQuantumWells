#include <SingleWellParameters.hpp>
#include <SpectrumSolver.hpp>
#include <gtest/gtest.h>

#include <cmath>
#include <limits>
#include <stdexcept>
#include <string>

namespace {
    constexpr SingleWellParameters testWell{.depth = 10.0, .halfWidth = 1.0};
    constexpr double electronMassRatio = 1.0;
    constexpr std::size_t expectedStateCount = 11;
    constexpr SolveOptions testOptions{
        .scanStep = 0.05,
        .rootTolerance = 1e-7,
        .maxRootIterations = 100,
        .maxScanIntervals = 1000
    };
}

TEST(SpectrumSolverTest, OwnsWaveFunctionsAndPreservesTheSingleWellSpectrum) {
    const auto result = solve(makeSingleWellProblem(testWell, Constants::UnitSystem::Nano, electronMassRatio),
                              testOptions);

    EXPECT_EQ(result.status, SpectrumStatus::CompletenessUnverified);
    ASSERT_EQ(result.states.size(), expectedStateCount);
    EXPECT_EQ(result.states.front().parity, Parity::Even);
    EXPECT_EQ(result.states[1].parity, Parity::Odd);
    EXPECT_GT(result.states.front().psi(0.0), 0.0);

    for (std::size_t i = 0; i < result.states.size(); ++i) {
        const auto &state = result.states[i];
        EXPECT_GT(state.energy, -testWell.depth);
        EXPECT_LT(state.energy, 0.0);
        if (i > 0) {
            EXPECT_LT(result.states[i - 1].energy, state.energy);
        }
        EXPECT_TRUE(std::isfinite(state.psi(testWell.halfWidth)));
    }
}

TEST(SpectrumSolverTest, UsesUnitsAndEffectiveMassFromTheProblem) {
    constexpr double effectiveMassRatio = 0.5;
    constexpr double comparisonToleranceEV = 1e-4;
    const auto nano = makeSingleWellProblem(testWell, Constants::UnitSystem::Nano, effectiveMassRatio);
    const auto si = makeSingleWellProblem({.depth = Constants::Convert::eV_to_J(testWell.depth),
                                           .halfWidth = Constants::Convert::nm_to_m(testWell.halfWidth)},
                                          Constants::UnitSystem::SI, effectiveMassRatio);

    const auto nanoResult = solve(nano, testOptions);
    const auto siResult = solve(si, testOptions);
    ASSERT_FALSE(nanoResult.states.empty());
    ASSERT_EQ(nanoResult.states.size(), siResult.states.size());
    EXPECT_LT(nanoResult.states.size(), expectedStateCount);
    for (std::size_t i = 0; i < nanoResult.states.size(); ++i) {
        EXPECT_NEAR(nanoResult.states[i].energy, Constants::Convert::J_to_eV(siResult.states[i].energy),
                    comparisonToleranceEV);
    }
}

TEST(SpectrumSolverTest, RejectsTwoWellsEvenWithSymmetricOuterWalls) {
    const QuantumProblem problem(PotentialProfile({Segment(-2.0, -1.0, -testWell.depth),
                                                   Segment(1.0, 2.0, -testWell.depth)}),
                                 Constants::UnitSystem::Nano, electronMassRatio);

    const auto result = solve(problem, testOptions);
    EXPECT_EQ(result.status, SpectrumStatus::UnsupportedProfile);
    EXPECT_TRUE(result.states.empty());
    EXPECT_FALSE(result.diagnostic.empty());
}

TEST(SpectrumSolverTest, RejectsInvalidOptionsAndReportsScanBudget) {
    const auto problem = makeSingleWellProblem(testWell, Constants::UnitSystem::Nano, electronMassRatio);
    auto options = testOptions;
    options.rootTolerance = std::numeric_limits<double>::quiet_NaN();
    const auto invalid = solve(problem, options);
    EXPECT_EQ(invalid.status, SpectrumStatus::InvalidOptions);
    EXPECT_NE(invalid.diagnostic.find("rootTolerance"), std::string::npos);

    options = testOptions;
    options.maxScanIntervals = 1;
    const auto limited = solve(problem, options);
    EXPECT_EQ(limited.status, SpectrumStatus::NumericalLimit);
    EXPECT_TRUE(limited.states.empty());
    EXPECT_NE(limited.diagnostic.find("maxScanIntervals"), std::string::npos);

    options = testOptions;
    options.scanStep = std::numeric_limits<double>::min();
    EXPECT_EQ(solve(problem, options).status, SpectrumStatus::NumericalLimit);
}

TEST(SpectrumSolverTest, PreservesStatesWhenSomeRootsCannotBeRefined) {
    const auto problem = makeSingleWellProblem(testWell, Constants::UnitSystem::Nano, electronMassRatio);
    auto options = testOptions;
    // This budget lets only some of the current dichotomy calls converge.
    options.rootTolerance = 1e-4;
    options.maxRootIterations = 8;

    const auto result = solve(problem, options);
    EXPECT_EQ(result.status, SpectrumStatus::Partial);
    ASSERT_FALSE(result.states.empty());
    EXPECT_LT(result.states.size(), expectedStateCount);
    EXPECT_FALSE(result.diagnostic.empty());
    EXPECT_TRUE(std::isfinite(result.states.front().psi(0.0)));
}

TEST(QuantumProblemTest, RejectsNonFinitePhysicalParameters) {
    const double infinity = std::numeric_limits<double>::infinity();
    EXPECT_THROW((void)makeSingleWellProblem(testWell, Constants::UnitSystem::Nano, infinity),
                 std::invalid_argument);
    EXPECT_THROW((void)makeSingleWellProblem({.depth = infinity, .halfWidth = testWell.halfWidth},
                                            Constants::UnitSystem::Nano, electronMassRatio),
                 std::invalid_argument);
}
