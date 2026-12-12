#include <SingleWellParameters.hpp>
#include <SingleWellSystem.hpp>
#include <SpectrumSolver.hpp>
#include <gtest/gtest.h>

#include <cmath>
#include <limits>
#include <numeric>
#include <stdexcept>
#include <string>
#include <utility>

namespace {
    constexpr SingleWellParameters testWell{.depth = 10.0, .halfWidth = 1.0};
    constexpr double electronMassRatio = 1.0;
    constexpr std::size_t expectedStateCount = 11;
    // Test targets for the 10 eV, 1 nm reference problem.
    constexpr SolveAccuracy testAccuracy{
        .lengthAbsNm = 1e-9,
        .potentialAbsEv = 1e-9,
        .energyAbsEv = 1e-6,
        .energyRel = 0.0,
        .matchingResidualAbs = 1e-6,
        .normalizationErrorAbs = 1e-6
    };
    constexpr SingleWellSolveOptions scanOptions{
        .scanStep = 0.05,
        .rootTolerance = 1e-7,
        .maxRootIterations = 100,
        .maxScanIntervals = 1000,
        .normalizationPartitions = 400,
        .scanBoundaryOffsetU = 1e-7
    };
    constexpr SolveOptions testOptions{.accuracy = testAccuracy, .search = {100, 1000, 4096}};

    class FailFirstTwoRefinements final : public EqSolver<double> {
    public:
        mutable std::vector<RootInterval<double>> failedIntervals;

        RootSolveResult<double> refine(const std::function<double(double)> &equation, RootInterval<double> interval,
                                       double tolerance, std::size_t maxIterations) const override {
            if (failedIntervals.empty()) {
                interval.right = std::midpoint(interval.left, interval.right);
                failedIntervals.push_back(interval);
                return {RootSolveStatus::IterationLimit, interval, maxIterations};
            }
            if (failedIntervals.size() == 1) {
                const RootInterval<double> wellBottom{0.0, 0.0};
                failedIntervals.push_back(wellBottom);
                return {RootSolveStatus::ExactRoot, wellBottom};
            }
            return m_solver.refine(equation, interval, tolerance, maxIterations);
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

    EXPECT_EQ(result.status, SpectrumStatus::Complete);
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

TEST(SpectrumSolverTest, ReturnsCanonicalResultsForAllSupportedInputUnits) {
    using Constants::UnitSystem;
    using namespace Constants::Convert;
    constexpr double effectiveMassRatio = 0.5;
    constexpr double sampleCoordinateNm = 0.3;
    constexpr double amplitudeTolerance = 1e-10;
    const auto nano = makeSingleWellProblem(testWell, UnitSystem::Nano, effectiveMassRatio);
    const auto nanoResult = solve(nano, testOptions);
    ASSERT_FALSE(nanoResult.states.empty());
    EXPECT_LT(nanoResult.states.size(), expectedStateCount);

    for (const auto units : {UnitSystem::SI, UnitSystem::CGS, UnitSystem::AtomicUnits}) {
        SCOPED_TRACE(static_cast<int>(units));
        const auto imported = makeSingleWellProblem({.depth = energyFromNano(testWell.depth, units),
                                                      .halfWidth = lengthFromNano(testWell.halfWidth, units)},
                                                     units, effectiveMassRatio);
        const auto walls = imported.profile().GetJumpBoards();
        ASSERT_EQ(walls.size(), 2u);
        EXPECT_NEAR(walls.front(), -testWell.halfWidth, testAccuracy.lengthAbsNm);
        EXPECT_NEAR(walls.back(), testWell.halfWidth, testAccuracy.lengthAbsNm);
        EXPECT_NEAR(imported.profile().GetMinPotential(), -testWell.depth, testAccuracy.potentialAbsEv);

        const auto result = solve(imported, testOptions);
        EXPECT_EQ(result.status, nanoResult.status);
        ASSERT_EQ(result.states.size(), nanoResult.states.size());
        for (std::size_t i = 0; i < result.states.size(); ++i) {
            EXPECT_NEAR(result.states[i].energy, nanoResult.states[i].energy, testAccuracy.energyAbsEv);
            EXPECT_EQ(result.states[i].parity, nanoResult.states[i].parity);
            ASSERT_TRUE(result.states[i].psi);
            EXPECT_NEAR(result.states[i].psi(sampleCoordinateNm), nanoResult.states[i].psi(sampleCoordinateNm),
                        amplitudeTolerance);
        }
    }
}

TEST(SpectrumSolverTest, LegacyFacadeReturnsEnergiesAndNormalizedAmplitudesInItsInputUnits) {
    using Constants::UnitSystem;
    using namespace Constants::Convert;
    constexpr double xNm = 0.3;
    constexpr double amplitudeTolerance = 1e-10;
    const auto nanoStates = SingleWellSystem(testWell).boundStates();
    for (const auto units : {UnitSystem::SI, UnitSystem::CGS, UnitSystem::AtomicUnits}) {
        const SingleWellSystem system({.depth = energyFromNano(testWell.depth, units),
                                        .halfWidth = lengthFromNano(testWell.halfWidth, units)},
                                       std::make_shared<SingleWellSolver>(units));
        const auto states = system.boundStates();
        ASSERT_EQ(states.size(), nanoStates.size());
        const double toNanoAmplitude = std::sqrt(lengthFromNano(1.0, units));
        for (std::size_t i = 0; i < states.size(); ++i) {
            EXPECT_NEAR(energyToNano(states[i].level.energy, units), nanoStates[i].level.energy, testAccuracy.energyAbsEv);
            ASSERT_TRUE(states[i].psi);
            EXPECT_NEAR(toNanoAmplitude * states[i].psi(lengthFromNano(xNm, units)), nanoStates[i].psi(xNm),
                        amplitudeTolerance);
        }
    }
}

TEST(SpectrumSolverTest, RejectsThreeWells) {
    const QuantumProblem problem(PotentialProfile({Segment(-2.0, -1.0, -testWell.depth),
                                                   Segment(-0.5, 0.5, -testWell.depth),
                                                   Segment(1.0, 2.0, -testWell.depth)}),
                                 Constants::UnitSystem::Nano, electronMassRatio);

    const auto result = solve(problem, {});
    EXPECT_EQ(result.status, SpectrumStatus::UnsupportedProfile);
    EXPECT_TRUE(result.states.empty());
    EXPECT_FALSE(result.diagnostic.empty());
}


TEST(SpectrumSolverTest, ValidatesAccuracyAndPreservesStatesAtTheBranchBudget) {
    const auto problem = makeSingleWellProblem(testWell, Constants::UnitSystem::Nano, electronMassRatio);
    EXPECT_EQ(solve(problem, {}).status, SpectrumStatus::InvalidOptions);

    auto options = testOptions;
    options.accuracy.normalizationErrorAbs = 0.0;
    const auto invalidAccuracy = solve(problem, options);
    EXPECT_EQ(invalidAccuracy.status, SpectrumStatus::InvalidOptions);
    EXPECT_NE(invalidAccuracy.diagnostic.find("accuracy.normalizationErrorAbs"), std::string::npos);
    EXPECT_FALSE(invalidAccuracy.appliedSearchOptions);

    options = testOptions;
    options.search.maxStates = 1;
    const auto limited = solve(problem, options);
    EXPECT_EQ(limited.status, SpectrumStatus::NumericalLimit);
    EXPECT_NE(limited.diagnostic.find("search.maxStates"), std::string::npos);
    ASSERT_EQ(limited.states.size(), 1u);
    EXPECT_TRUE(limited.states.front().psi);
}

TEST(SpectrumSolverTest, LegacySolverStillReportsScanAndCoordinateLimits) {
    const SingleWellSolver solver;
    auto options = scanOptions;
    options.rootTolerance = std::numeric_limits<double>::quiet_NaN();
    EXPECT_EQ(solver.calculateSpectrum(testWell, options).status, SpectrumStatus::InvalidOptions);
    options = scanOptions;
    options.maxScanIntervals = 1;
    const auto limited = solver.calculateSpectrum(testWell, options);
    EXPECT_EQ(limited.status, SpectrumStatus::NumericalLimit);
    ASSERT_EQ(limited.rootFailures.size(), 1u);
    EXPECT_EQ(limited.rootFailures.front().scanStatus, RootScanStatus::BudgetExceeded);

    const SingleWellParameters unitR{.depth = solver.getGamma(), .halfWidth = 1.0};
    options = scanOptions;
    options.scanBoundaryOffsetU = 0x1p-55;
    const auto rounded = solver.calculateSpectrum(unitR, options);
    EXPECT_EQ(rounded.status, SpectrumStatus::NumericalLimit);
    ASSERT_EQ(rounded.rootFailures.size(), 1u);
    EXPECT_EQ(rounded.rootFailures.front().scanStatus, RootScanStatus::PrecisionLimit);

    options.scanBoundaryOffsetU = 1.0 - std::nextafter(1.0, 0.0);
    const auto representable = solver.calculateSpectrum(unitR, options);
    EXPECT_EQ(representable.status, SpectrumStatus::CompletenessUnverified);
    EXPECT_EQ(representable.states.size(), 1u);
}

TEST(SpectrumSolverTest, ReportsWhenImportedWallsExceedLengthTolerance) {
    using Constants::UnitSystem;
    using Constants::Convert::eV_to_J;
    // 1.1e-9 m / METRES_PER_NANOMETRE rounds with an error of about 1.15e-17 nm.
    const auto si = makeSingleWellProblem({.depth = eV_to_J(8.0), .halfWidth = 1.1e-9},
                                         UnitSystem::SI, electronMassRatio);
    // 19 Bohr * BOHR_IN_NM rounds with an error of about 4.86e-17 nm.
    const auto atomic = makeSingleWellProblem({.depth = 0.25, .halfWidth = 19.0},
                                             UnitSystem::AtomicUnits, electronMassRatio);
    for (const auto *problem : {&si, &atomic}) {
        SCOPED_TRACE(problem->profile().GetJumpBoards().back());
        auto options = testOptions;
        options.accuracy.lengthAbsNm = 1e-18;
        const auto limited = solve(*problem, options);
        EXPECT_EQ(limited.status, SpectrumStatus::NumericalLimit);
        EXPECT_TRUE(limited.states.empty());
        EXPECT_NE(limited.diagnostic.find("accuracy.lengthAbsNm"), std::string::npos);
        ASSERT_TRUE(limited.requestedAccuracy.has_value());
        EXPECT_DOUBLE_EQ(limited.requestedAccuracy->lengthAbsNm, options.accuracy.lengthAbsNm);
        EXPECT_FALSE(limited.appliedSearchOptions.has_value());

        options.accuracy.lengthAbsNm = 6e-17;
        EXPECT_EQ(solve(*problem, options).status, SpectrumStatus::Complete);
    }

    auto invalidOptions = testOptions;
    invalidOptions.accuracy.lengthAbsNm = 1e-18;
    invalidOptions.search.maxRootIterations = 0;
    EXPECT_EQ(solve(si, invalidOptions).status, SpectrumStatus::InvalidOptions);
}

TEST(SpectrumSolverTest, ReportsWhenImportedPotentialExceedsPotentialTolerance) {
    using Constants::UnitSystem;
    using Constants::Convert::eV_to_J;
    using Constants::Convert::nm_to_m;
    // The stored depth rounds to 10 eV with an error of about 3.01e-16 eV.
    const auto problem = makeSingleWellProblem({.depth = eV_to_J(10.0), .halfWidth = nm_to_m(1.0)},
                                               UnitSystem::SI, electronMassRatio);
    auto options = testOptions;
    options.accuracy.potentialAbsEv = 1e-16;
    const auto limited = solve(problem, options);
    EXPECT_EQ(limited.status, SpectrumStatus::NumericalLimit);
    EXPECT_TRUE(limited.states.empty());
    EXPECT_NE(limited.diagnostic.find("accuracy.potentialAbsEv"), std::string::npos);
    ASSERT_TRUE(limited.requestedAccuracy.has_value());
    EXPECT_DOUBLE_EQ(limited.requestedAccuracy->potentialAbsEv, options.accuracy.potentialAbsEv);
    EXPECT_FALSE(limited.appliedSearchOptions.has_value());

    options.accuracy.potentialAbsEv = 4e-16;
    EXPECT_EQ(solve(problem, options).status, SpectrumStatus::Complete);
}

TEST(SpectrumSolverTest, AcceptsExactImportWithStrictGeometryTolerances) {
    using Constants::UnitSystem;
    using Constants::Convert::eV_to_J;
    using Constants::Convert::nm_to_m;
    const auto problem = makeSingleWellProblem({.depth = eV_to_J(8.0), .halfWidth = nm_to_m(1.0)},
                                               UnitSystem::SI, electronMassRatio);
    auto options = testOptions;
    options.accuracy.lengthAbsNm = 1e-20;
    options.accuracy.potentialAbsEv = 1e-20;
    EXPECT_EQ(solve(problem, options).status, SpectrumStatus::Complete);
}

TEST(SpectrumSolverTest, ReportsRequestedAccuracyAndAchievedIntervals) {
    const auto problem = makeSingleWellProblem(testWell, Constants::UnitSystem::Nano, electronMassRatio);
    const auto result = solve(problem, testOptions);
    EXPECT_EQ(result.status, SpectrumStatus::Complete);
    ASSERT_TRUE(result.requestedAccuracy);
    EXPECT_DOUBLE_EQ(result.requestedAccuracy->energyAbsEv, testAccuracy.energyAbsEv);
    ASSERT_TRUE(result.appliedSearchOptions);
    EXPECT_EQ(result.appliedSearchOptions->maxRootIterations, testOptions.search.maxRootIterations);
    for (const auto &state : result.states) {
        ASSERT_TRUE(state.energyIntervalEv);
        EXPECT_GE(state.energy, state.energyIntervalEv->left);
        EXPECT_LE(state.energy, state.energyIntervalEv->right);
        EXPECT_LE(state.energyIntervalEv->right - state.energyIntervalEv->left, 2.0 * testAccuracy.energyAbsEv);
        ASSERT_TRUE(state.matchingResidual);
        EXPECT_LE(*state.matchingResidual, testAccuracy.matchingResidualAbs);
    }
}

TEST(SpectrumSolverTest, PreservesStatesWhenSomeRootsCannotBeRefined) {
    const auto rootSolver = std::make_shared<FailFirstTwoRefinements>();
    const SingleWellSolver solver(Constants::UnitSystem::Nano, electronMassRatio, rootSolver);
    const auto result = solver.calculateSpectrum(testWell, scanOptions);

    EXPECT_EQ(result.status, SpectrumStatus::Partial);
    ASSERT_EQ(result.rootFailures.size(), 2u);
    EXPECT_EQ(result.states.size(), expectedStateCount - result.rootFailures.size());
    EXPECT_EQ(result.rootFailures[0].reason, RootFailureReason::RefinementFailed);
    EXPECT_EQ(result.rootFailures[0].refinementStatus, RootSolveStatus::IterationLimit);
    EXPECT_EQ(result.rootFailures[1].reason, RootFailureReason::EnergyOutOfRange);
    for (std::size_t i = 0; i < result.rootFailures.size(); ++i) {
        const auto &failure = result.rootFailures[i];
        EXPECT_EQ(failure.variable, RootIntervalVariable::DimensionlessU);
        EXPECT_EQ(failure.parity, Parity::Even);
        EXPECT_DOUBLE_EQ(failure.left, rootSolver->failedIntervals[i].left);
        EXPECT_DOUBLE_EQ(failure.right, rootSolver->failedIntervals[i].right);
    }
}

TEST(SpectrumSolverTest, ReportsRootIterationLimitThroughPublicSolve) {
    const auto problem = makeSingleWellProblem(testWell, Constants::UnitSystem::Nano, electronMassRatio);
    auto options = testOptions;
    options.search.maxRootIterations = 1;

    const auto result = solve(problem, options);
    EXPECT_EQ(result.status, SpectrumStatus::NumericalLimit);
    ASSERT_FALSE(result.rootFailures.empty());
    for (const auto &failure : result.rootFailures) {
        EXPECT_EQ(failure.reason, RootFailureReason::EnergyToleranceNotMet);
        EXPECT_EQ(failure.refinementStatus, RootSolveStatus::IterationLimit);
    }
}

TEST(SpectrumSolverTest, PreservesEnergiesWhenWaveNumbersExceedDoubleRange) {
    // R stays in range, but kappa squared overflows for some bound energies.
    constexpr SingleWellParameters limitingWell{.depth = 1e307, .halfWidth = 1e-153};
    const auto result = SingleWellSolver{}.calculateSpectrum(limitingWell, scanOptions);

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

TEST(QuantumProblemTest, PreservesRepresentableGapDuringSiConversion) {
    using Constants::UnitSystem;
    using Constants::Convert::length;
    using Constants::Convert::lengthToNano;
    // Division preserves this gap. Multiplication by the pre-rounded reciprocal loses it.
    constexpr double leftWallMetres = 1.3009027081243732e-11;
    const double rightWallMetres = std::nextafter(leftWallMetres, std::numeric_limits<double>::infinity());
    const double leftWallNm = lengthToNano(leftWallMetres, UnitSystem::SI);
    const double rightWallNm = lengthToNano(rightWallMetres, UnitSystem::SI);
    ASSERT_LT(leftWallNm, rightWallNm);
    EXPECT_EQ(length(rightWallMetres, UnitSystem::SI, UnitSystem::Nano), rightWallNm);

    const PotentialProfile twoWells({Segment(0.0, leftWallMetres, -1e-19),
                                     Segment(rightWallMetres, 1e-10, -1e-19)});
    const QuantumProblem problem(twoWells, UnitSystem::SI, electronMassRatio);
    const auto walls = problem.profile().GetJumpBoards();
    ASSERT_EQ(walls.size(), 4u);
    EXPECT_EQ(walls[1], leftWallNm);
    EXPECT_EQ(walls[2], rightWallNm);
}

TEST(QuantumProblemTest, RejectsGapLostDuringUnitConversion) {
    using Constants::UnitSystem;
    // Adjacent doubles in Bohr whose products with BOHR_IN_NM round to the same value.
    constexpr double leftWallBohr = 0.051094890510948905;
    const double rightWallBohr = std::nextafter(leftWallBohr, std::numeric_limits<double>::infinity());
    const PotentialProfile twoWells({Segment(0.0, leftWallBohr, -1.0), Segment(rightWallBohr, 1.0, -1.0)});
    ASSERT_EQ(twoWells.GetJumpBoards().size(), 4u);
    EXPECT_THROW(QuantumProblem(twoWells, UnitSystem::AtomicUnits, electronMassRatio), std::invalid_argument);
}

TEST(QuantumProblemTest, RejectsPotentialStepLostDuringSiConversion) {
    using Constants::UnitSystem;
    using Constants::Convert::energy;
    using Constants::Convert::energyToNano;
    constexpr double shallowPotentialJ = -5.619670701201604e-21;
    const double deepPotentialJ = std::nextafter(shallowPotentialJ, -std::numeric_limits<double>::infinity());
    const double potentialEv = energyToNano(shallowPotentialJ, UnitSystem::SI);
    ASSERT_EQ(potentialEv, energyToNano(deepPotentialJ, UnitSystem::SI));
    EXPECT_EQ(energy(deepPotentialJ, UnitSystem::SI, UnitSystem::Nano), potentialEv);
    const PotentialProfile profile({Segment(0.0, 1e-9, shallowPotentialJ), Segment(1e-9, 2e-9, deepPotentialJ)});
    ASSERT_EQ(profile.GetJumpBoards().size(), 3u);
    EXPECT_THROW(QuantumProblem(profile, UnitSystem::SI, electronMassRatio), std::invalid_argument);
}

TEST(QuantumProblemTest, RejectsNonzeroWallRoundedToZero) {
    const auto nonzeroWallBohr = -std::numeric_limits<double>::denorm_min();
    const PotentialProfile profile({Segment(nonzeroWallBohr, 1.0, -1.0)});
    EXPECT_THROW(QuantumProblem(profile, Constants::UnitSystem::AtomicUnits, electronMassRatio),
                 std::invalid_argument);
}

TEST(QuantumProblemTest, RejectsUnknownUnitSystem) {
    const auto unknown = static_cast<Constants::UnitSystem>(-1);
    EXPECT_THROW(QuantumProblem(PotentialProfile({}), unknown, electronMassRatio), std::invalid_argument);
    EXPECT_THROW(Constants::Convert::energy(1.0, unknown, unknown), std::invalid_argument);
    EXPECT_THROW(Constants::Convert::length(1.0, unknown, unknown), std::invalid_argument);
    EXPECT_THROW(Constants::getHbar2Div2M(unknown), std::invalid_argument);
}

TEST(QuantumProblemTest, KineticCoefficientConvertsAsEnergyTimesLengthSquared) {
    using Constants::UnitSystem;
    using namespace Constants::Convert;
    constexpr double coefficientToleranceEvNmSquared = 1e-15;
    constexpr double gammaEvNmSquared = Constants::getHbar2Div2M(UnitSystem::Nano, electronMassRatio);
    for (const auto units : {UnitSystem::SI, UnitSystem::CGS, UnitSystem::AtomicUnits}) {
        const double lengthScale = lengthToNano(1.0, units);
        const double gamma = Constants::getHbar2Div2M(units, electronMassRatio);
        EXPECT_NEAR(energyToNano(gamma, units) * lengthScale * lengthScale, gammaEvNmSquared,
                    coefficientToleranceEvNmSquared);
    }
}
