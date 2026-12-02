#include <SingleWellParameters.hpp>
#include <SingleWellSystem.hpp>
#include <SpectrumSolver.hpp>
#include <gtest/gtest.h>

#include <cmath>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>

namespace {
    constexpr SingleWellParameters testWell{.depth = 10.0, .halfWidth = 1.0};
    constexpr double electronMassRatio = 1.0;
    constexpr std::size_t expectedStateCount = 11;
    constexpr SingleWellSolveOptions scanOptions{
        .scanStep = 0.05,
        .rootTolerance = 1e-7,
        .maxRootIterations = 100,
        .maxScanIntervals = 1000
    };
    constexpr SolveOptions testOptions{.singleWell = scanOptions};

    class FailFirstTwoRefinements final : public EqSolver<double> {
    public:
        std::vector<std::pair<double, double>> failedIntervals;

        std::optional<double> solve(const std::function<double(double)> &equation, double left, double right,
                                    double tolerance, std::size_t maxIterations) override {
            if (failedIntervals.empty()) {
                failedIntervals.emplace_back(left, right);
                return std::nullopt;
            }
            if (failedIntervals.size() == 1) {
                failedIntervals.emplace_back(left, right);
                return std::numeric_limits<double>::quiet_NaN();
            }
            return m_solver.solve(equation, left, right, tolerance, maxIterations);
        }

    private:
        DichotomySolver<double> m_solver;
    };

    class NonFiniteIntegrator final : public IntegralCalculator<double> {
    public:
        double calc(double, double, std::size_t, const std::function<double(double)> &) const override {
            return std::numeric_limits<double>::quiet_NaN();
        }

        int getOrder() const override { return Simpson<double>{}.getOrder(); }
    };
}

TEST(SpectrumSolverTest, OwnsWaveFunctionsAndPreservesTheSingleWellSpectrum) {
    const auto result = solve(makeSingleWellProblem(testWell, Constants::UnitSystem::Nano, electronMassRatio),
                              testOptions);

    EXPECT_EQ(result.status, SpectrumStatus::CompletenessUnverified);
    ASSERT_EQ(result.states.size(), expectedStateCount);
    EXPECT_EQ(result.states.front().parity, Parity::Even);
    EXPECT_EQ(result.states[1].parity, Parity::Odd);
    EXPECT_TRUE(result.rootFailures.empty());
    constexpr double parityTolerance = 1e-12;
    // The reference integrates the analytic shape exactly. The solver uses Simpson's rule.
    constexpr double amplitudeTolerance = 1e-6;
    constexpr double a = testWell.halfWidth;
    constexpr double gamma = Constants::getHbar2Div2M(Constants::UnitSystem::Nano, electronMassRatio);

    for (std::size_t i = 0; i < result.states.size(); ++i) {
        SCOPED_TRACE(i);
        const auto &state = result.states[i];
        EXPECT_GT(state.energy, -testWell.depth);
        EXPECT_LT(state.energy, 0.0);
        if (i > 0) {
            EXPECT_LT(result.states[i - 1].energy, state.energy);
        }
        ASSERT_TRUE(state.parity.has_value());
        ASSERT_TRUE(state.psi);
        EXPECT_FALSE(state.waveFunctionFailure.has_value());

        const bool even = state.parity == Parity::Even;
        const double sign = even ? 1.0 : -1.0;
        const double k = std::sqrt((state.energy + testWell.depth) / gamma);
        const double kappa = std::sqrt(-state.energy / gamma);
        const auto shape = [even, k](double x) { return even ? std::cos(k * x) : std::sin(k * x); };
        const double wallValue = shape(a);
        const double normSquared = a + sign * std::sin(2.0 * k * a) / (2.0 * k) + wallValue * wallValue / kappa;
        for (const double x : {0.23 * a, 0.61 * a, 1.05 * a}) {
            EXPECT_NEAR(state.psi(-x), sign * state.psi(x), parityTolerance);
            const double expected = x < a ? shape(x) : wallValue * std::exp(-kappa * (x - a));
            EXPECT_NEAR(std::abs(state.psi(x)), std::abs(expected) / std::sqrt(normSquared), amplitudeTolerance);
        }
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

    const auto result = solve(problem, {});
    EXPECT_EQ(result.status, SpectrumStatus::UnsupportedProfile);
    EXPECT_TRUE(result.states.empty());
    EXPECT_FALSE(result.diagnostic.empty());
}

TEST(SpectrumSolverTest, RejectsInvalidOptionsAndReportsScanBudget) {
    const auto problem = makeSingleWellProblem(testWell, Constants::UnitSystem::Nano, electronMassRatio);
    const auto missingOptions = solve(problem, {});
    EXPECT_EQ(missingOptions.status, SpectrumStatus::InvalidOptions);
    EXPECT_FALSE(missingOptions.diagnostic.empty());

    auto options = testOptions;
    options.singleWell->rootTolerance = std::numeric_limits<double>::quiet_NaN();
    const auto invalid = solve(problem, options);
    EXPECT_EQ(invalid.status, SpectrumStatus::InvalidOptions);
    EXPECT_NE(invalid.diagnostic.find("rootTolerance"), std::string::npos);

    options = testOptions;
    options.singleWell->maxScanIntervals = 1;
    const auto limited = solve(problem, options);
    EXPECT_EQ(limited.status, SpectrumStatus::NumericalLimit);
    EXPECT_TRUE(limited.states.empty());
    EXPECT_NE(limited.diagnostic.find("maxScanIntervals"), std::string::npos);

    options = testOptions;
    options.singleWell->scanStep = std::numeric_limits<double>::min();
    EXPECT_EQ(solve(problem, options).status, SpectrumStatus::NumericalLimit);
}

TEST(SpectrumSolverTest, PreservesStatesWhenSomeRootsCannotBeRefined) {
    const auto rootSolver = std::make_shared<FailFirstTwoRefinements>();
    const SingleWellSolver solver(Constants::UnitSystem::Nano, electronMassRatio, rootSolver);
    const auto result = solver.calculateSpectrum(testWell, scanOptions);

    EXPECT_EQ(result.status, SpectrumStatus::Partial);
    ASSERT_EQ(result.rootFailures.size(), 2u);
    EXPECT_EQ(result.states.size(), expectedStateCount - result.rootFailures.size());
    EXPECT_EQ(result.rootFailures[0].reason, RootFailureReason::RefinementFailed);
    EXPECT_EQ(result.rootFailures[1].reason, RootFailureReason::EnergyOutOfRange);
    for (std::size_t i = 0; i < result.rootFailures.size(); ++i) {
        const auto &failure = result.rootFailures[i];
        EXPECT_EQ(failure.variable, RootIntervalVariable::DimensionlessU);
        EXPECT_EQ(failure.parity, Parity::Even);
        EXPECT_DOUBLE_EQ(failure.left, rootSolver->failedIntervals[i].first);
        EXPECT_DOUBLE_EQ(failure.right, rootSolver->failedIntervals[i].second);
    }
}

TEST(SpectrumSolverTest, PreservesEnergiesWhenWaveNumbersExceedDoubleRange) {
    // R stays in range, but kappa squared overflows for some bound energies.
    constexpr SingleWellParameters limitingWell{.depth = 1e307, .halfWidth = 1e-153};
    const auto result = solve(makeSingleWellProblem(limitingWell, Constants::UnitSystem::Nano, electronMassRatio),
                              testOptions);

    EXPECT_EQ(result.status, SpectrumStatus::Partial);
    EXPECT_TRUE(result.rootFailures.empty());
    ASSERT_EQ(result.states.size(), expectedStateCount);
    std::size_t unavailable = 0;
    for (const auto &state : result.states) {
        EXPECT_GT(state.energy, -limitingWell.depth);
        EXPECT_LT(state.energy, 0.0);
        EXPECT_TRUE(state.parity.has_value());
        if (!state.psi) {
            EXPECT_EQ(state.waveFunctionFailure, WaveFunctionFailure::WaveNumbersOutOfRange);
            ++unavailable;
        } else {
            EXPECT_FALSE(state.waveFunctionFailure.has_value());
            EXPECT_TRUE(std::isfinite(state.psi(0.0)));
        }
    }
    EXPECT_GT(unavailable, 0u);
    EXPECT_LT(unavailable, result.states.size());
}

TEST(SpectrumSolverTest, PreservesEnergiesWhenNormalizationFails) {
    const auto solver = std::make_shared<SingleWellSolver>(Constants::UnitSystem::Nano, electronMassRatio,
                    std::make_shared<DichotomySolver<double>>(), std::make_shared<NonFiniteIntegrator>());
    const auto result = solver->calculateSpectrum(testWell, scanOptions);
    const auto legacyStates = SingleWellSystem(testWell, solver).boundStates();

    EXPECT_EQ(result.status, SpectrumStatus::Partial);
    EXPECT_TRUE(result.rootFailures.empty());
    ASSERT_EQ(result.states.size(), expectedStateCount);
    ASSERT_EQ(legacyStates.size(), expectedStateCount);
    for (std::size_t i = 0; i < result.states.size(); ++i) {
        EXPECT_FALSE(result.states[i].psi);
        EXPECT_EQ(result.states[i].waveFunctionFailure, WaveFunctionFailure::InvalidNormalization);
        EXPECT_FALSE(legacyStates[i].psi);
        EXPECT_EQ(legacyStates[i].level.index, static_cast<int>(i));
        EXPECT_DOUBLE_EQ(result.states[i].energy, legacyStates[i].level.energy);
    }
}

TEST(QuantumProblemTest, RejectsNonFinitePhysicalParameters) {
    const double infinity = std::numeric_limits<double>::infinity();
    EXPECT_THROW((void)makeSingleWellProblem(testWell, Constants::UnitSystem::Nano, infinity),
                 std::invalid_argument);
    EXPECT_THROW((void)makeSingleWellProblem({.depth = infinity, .halfWidth = testWell.halfWidth},
                                            Constants::UnitSystem::Nano, electronMassRatio),
                 std::invalid_argument);
}
