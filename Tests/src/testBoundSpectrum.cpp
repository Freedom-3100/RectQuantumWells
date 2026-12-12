#include <DoubleWellParameters.hpp>
#include <IntegralCalculator.hpp>
#include <SingleWellParameters.hpp>
#include <SingleWellSystem.hpp>
#include <SpectrumSolver.hpp>
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace {
    constexpr auto units = Constants::UnitSystem::Nano;
    constexpr double electronMass = 1.0;
    constexpr double gamma = Constants::getHbar2Div2M(units, electronMass);
    constexpr SolveOptions options{
        .accuracy = {.lengthAbsNm = 1e-9, .potentialAbsEv = 1e-9, .energyAbsEv = 1e-9, .energyRel = 0.0,
                     .matchingResidualAbs = 1e-8, .normalizationErrorAbs = 1e-8},
        .search = {.maxRootIterations = 120, .maxStates = 1000, .maxNormalizationPartitions = 4096}
    };

    // Independent Simpson quadrature over the finite pieces and exact integrals of the exterior tails.
    double overlap(const QuantumProblem &problem, const SpectrumState &first, const SpectrumState &second,
                   std::size_t partitions) {
        const auto [left, right] = *problem.profile().GetMPotentialBoards();
        const auto product = [&](double x) { return first.psi(x) * second.psi(x); };
        double integral = 0.0;
        const Simpson<double> simpson;
        for (const auto &piece : problem.profile().GetSegments(left, right - left)) {
            integral += simpson.calc(piece.GetLeftBoard(), piece.GetRightBoard(), partitions, product);
        }
        const double decay = std::sqrt(-first.energy / gamma) + std::sqrt(-second.energy / gamma);
        return integral + (product(left) + product(right)) / decay;
    }
}

TEST(AnalyticWellTest, FindsShallowStateAndStateJustAboveThreshold) {
    const auto shallow = solve(makeSingleWellProblem({.depth = 0.01, .halfWidth = 0.01}, units, electronMass), options);
    constexpr double shallowReferenceEv = -2.6245923896577934492e-7;
    constexpr double nearThresholdEnergyErrorEv = 1e-16;
    EXPECT_EQ(shallow.status, SpectrumStatus::Complete);
    ASSERT_EQ(shallow.states.size(), 1u);
    EXPECT_NEAR(shallow.states.front().energy, shallowReferenceEv, nearThresholdEnergyErrorEv);
    EXPECT_TRUE(shallow.states.front().psi);
    const auto qtStates = SingleWellSystem({.depth = 0.01, .halfWidth = 0.01}, units, options).boundStates();
    ASSERT_EQ(qtStates.size(), 1u);
    EXPECT_NEAR(qtStates.front().level.energy, shallowReferenceEv, nearThresholdEnergyErrorEv);

    constexpr double halfPi = std::numbers::pi / 2.0;
    constexpr double branchOffset = 1e-4;
    const auto depth = [](double R) { return gamma * R * R; };
    const auto below = solve(makeSingleWellProblem({depth(halfPi - branchOffset), 1.0}, units, electronMass), options);
    const auto above = solve(makeSingleWellProblem({depth(halfPi + branchOffset), 1.0}, units, electronMass), options);
    const auto threshold = solve(makeSingleWellProblem({depth(halfPi), 1.0}, units, electronMass), options);
    EXPECT_EQ(below.status, SpectrumStatus::Complete);
    ASSERT_EQ(below.states.size(), 1u);
    EXPECT_EQ(above.status, SpectrumStatus::Complete);
    ASSERT_EQ(above.states.size(), 2u);
    constexpr double excitedReferenceEv = -9.4004743443172458635e-10;
    EXPECT_NEAR(above.states.back().energy, excitedReferenceEv, nearThresholdEnergyErrorEv);
    ASSERT_EQ(threshold.rootFailures.size(), 1u);
    EXPECT_EQ(threshold.rootFailures.front().reason, RootFailureReason::AmbiguousThreshold);
}

TEST(AnalyticWellTest, DeepStatesHaveUnitNormAndAreOrthogonal) {
    constexpr SingleWellParameters well{.depth = 15197.4629, .halfWidth = 1.0};
    constexpr std::size_t deepIndex = 400;
    constexpr std::size_t quadraturePartitions = 65536; // Resolve the oscillations of state 400 independently.
    constexpr double quadratureTolerance = 1e-8;
    const auto problem = makeSingleWellProblem(well, units, electronMass);
    const auto result = solve(problem, options);
    EXPECT_EQ(result.status, SpectrumStatus::Complete);
    ASSERT_GT(result.states.size(), deepIndex + 2);
    const auto &state = result.states[deepIndex];
    const auto &nextSameParity = result.states[deepIndex + 2];
    ASSERT_TRUE(state.psi);
    ASSERT_TRUE(nextSameParity.psi);
    EXPECT_NEAR(overlap(problem, state, state, quadraturePartitions), 1.0, quadratureTolerance);
    EXPECT_NEAR(overlap(problem, state, nextSameParity, quadraturePartitions), 0.0, quadratureTolerance);
}

TEST(AnalyticWellTest, EnergyIntervalIncludesRoundingInTheRootEquation) {
    const auto problem = makeSingleWellProblem({1.0, 0.11038093730931309}, units, electronMass);
    // High-precision root of theta = R*cos(theta) for the stored double inputs.
    constexpr double referenceEv = -0.22738480376540796241871981403423111;
    const auto regular = solve(problem, options);
    ASSERT_EQ(regular.status, SpectrumStatus::Complete);
    ASSERT_EQ(regular.states.size(), 1u);
    ASSERT_TRUE(regular.states.front().energyIntervalEv);
    EXPECT_LE(regular.states.front().energyIntervalEv->left, referenceEv);
    EXPECT_GE(regular.states.front().energyIntervalEv->right, referenceEv);

    auto strict = options;
    strict.accuracy.energyAbsEv = 0x1p-55;
    const auto limited = solve(problem, strict);
    EXPECT_EQ(limited.status, SpectrumStatus::NumericalLimit);
    EXPECT_TRUE(limited.states.empty());
    ASSERT_EQ(limited.rootFailures.size(), 1u);
    EXPECT_EQ(limited.rootFailures.front().reason, RootFailureReason::EnergyToleranceNotMet);
}

TEST(AnalyticWellTest, DoesNotClaimExactNormalizationFromARoundedReciprocal) {
    const auto problem = makeSingleWellProblem({1.0, 0.11038093730931309}, units, electronMass);
    auto strict = options;
    strict.accuracy.normalizationErrorAbs = 1e-20;
    const auto result = solve(problem, strict);
    EXPECT_EQ(result.status, SpectrumStatus::Partial);
    ASSERT_EQ(result.states.size(), 1u);
    const auto &state = result.states.front();
    EXPECT_FALSE(state.psi);
    EXPECT_EQ(state.waveFunctionFailure, WaveFunctionFailure::NormalizationToleranceNotMet);
    ASSERT_TRUE(state.normalizationError);
    EXPECT_GT(*state.normalizationError, strict.accuracy.normalizationErrorAbs);
}

TEST(PiecewiseWellTest, TouchingEqualWellsMatchTheMergedProfile) {
    const auto touching = makeDoubleWellProblem({3.0, 0.75, 3.0, 1.25, 0.0}, units, electronMass);
    const auto merged = makeSingleWellProblem({3.0, 1.0}, units, electronMass);
    ASSERT_EQ(touching.profile().GetJumpBoards().size(), 2u);
    const auto result = solve(touching, options);
    const auto reference = solve(merged, options);
    EXPECT_EQ(result.status, SpectrumStatus::Complete);
    ASSERT_EQ(result.states.size(), reference.states.size());
    for (std::size_t i = 0; i < result.states.size(); ++i) {
        EXPECT_NEAR(result.states[i].energy, reference.states[i].energy, options.accuracy.energyAbsEv);
    }
}

TEST(PiecewiseWellTest, KeepsFiniteMatchingAcrossAVeryShortGap) {
    constexpr double narrowGapNm = 1e-12;
    const auto problem = makeDoubleWellProblem({1.0, 1.0, 1.0, 1.0, narrowGapNm}, units, electronMass);
    ASSERT_EQ(problem.profile().GetJumpBoards().size(), 4u);
    const auto result = solve(problem, options);
    EXPECT_EQ(result.status, SpectrumStatus::Complete);
    ASSERT_EQ(result.states.size(), 4u);
    for (const auto &state : result.states) {
        ASSERT_TRUE(state.psi);
        ASSERT_TRUE(state.matchingResidual);
        EXPECT_LE(*state.matchingResidual, options.accuracy.matchingResidualAbs);
    }
}

TEST(PiecewiseWellTest, ReportsLossOfWallAccuracyWhenBuildingTheProfile) {
    // At half the gap, the representable spacing is 2 nm. Adding a width of 3 nm rounds the outer wall.
    constexpr double largeGapNm = 0x1p54;
    const auto problem = makeDoubleWellProblem({1.0, 3.0, 1.0, 3.0, largeGapNm}, units, electronMass);
    const auto result = solve(problem, options);
    EXPECT_EQ(result.status, SpectrumStatus::NumericalLimit);
    EXPECT_TRUE(result.states.empty());
    EXPECT_NE(result.diagnostic.find("accuracy.lengthAbsNm"), std::string::npos);
}

TEST(PiecewiseWellTest, MatchesAsymmetricReferenceAndMirrorsWaveFunctions) {
    const auto problem = makeDoubleWellProblem({5.0, 1.0, 1.0, 1.2, 0.4}, units, electronMass);
    const auto mirrored = makeDoubleWellProblem({1.0, 1.2, 5.0, 1.0, 0.4}, units, electronMass);
    // Independent high-precision transfer across the complete support.
    constexpr std::array energies{-4.728196851821930, -3.922610183984502, -2.620870532703781,
                                  -0.948860668333285, -0.8459843849557902, -0.4274633823397278};
    constexpr std::size_t quadraturePartitions = 2048;
    constexpr double waveTolerance = 1e-8;
    const auto result = solve(problem, options);
    const auto reflection = solve(mirrored, options);
    EXPECT_EQ(result.status, SpectrumStatus::Complete);
    EXPECT_EQ(reflection.status, SpectrumStatus::Complete);
    ASSERT_EQ(result.states.size(), energies.size());
    ASSERT_EQ(reflection.states.size(), energies.size());
    for (std::size_t i = 0; i < energies.size(); ++i) {
        SCOPED_TRACE(i);
        const auto &state = result.states[i];
        EXPECT_FALSE(state.parity);
        EXPECT_NEAR(state.energy, energies[i], options.accuracy.energyAbsEv);
        EXPECT_NEAR(reflection.states[i].energy, energies[i], options.accuracy.energyAbsEv);
        ASSERT_TRUE(state.psi);
        ASSERT_TRUE(reflection.states[i].psi);
        ASSERT_TRUE(state.matchingResidual);
        EXPECT_LE(*state.matchingResidual, options.accuracy.matchingResidualAbs);
        EXPECT_NEAR(overlap(problem, state, state, quadraturePartitions), 1.0, waveTolerance);
        for (const double x : {-1.3, -0.5, 0.0, 0.7, 1.5}) {
            EXPECT_NEAR(std::abs(state.psi(x)), std::abs(reflection.states[i].psi(-x)), waveTolerance);
        }
    }
    EXPECT_NEAR(overlap(problem, result.states[2], result.states[3], quadraturePartitions), 0.0, waveTolerance);
}

TEST(PiecewiseWellTest, HandlesBothSidesOfTheLinearLimitInTheShallowWell) {
    constexpr double shallowDepth = 1.0;
    constexpr double deepDepth = 5.0;
    constexpr double shallowWidth = 1.2;
    const double kappa = std::sqrt(shallowDepth / gamma);
    const double k = std::sqrt((deepDepth - shallowDepth) / gamma);
    const double innerSlope = kappa / (1.0 + kappa * shallowWidth);
    const double deepWidth = (std::atan2(k, -innerSlope) - std::atan2(k, kappa)) / k;
    constexpr double shiftEv = 1e-7;
    const auto spectrumAtDepth = [&](double depth) {
        return solve(makeDoubleWellProblem({deepDepth, deepWidth, depth, shallowWidth, 0.0}, units, electronMass),
                     options);
    };
    const auto linear = spectrumAtDepth(shallowDepth);
    EXPECT_EQ(linear.status, SpectrumStatus::Complete);
    ASSERT_FALSE(linear.states.empty());
    EXPECT_NEAR(linear.states.front().energy, -shallowDepth, options.accuracy.energyAbsEv);
    for (const double depth : {shallowDepth - shiftEv, shallowDepth + shiftEv}) {
        const auto result = spectrumAtDepth(depth);
        EXPECT_EQ(result.status, SpectrumStatus::Complete);
        ASSERT_FALSE(result.states.empty());
        const auto &state = result.states.front();
        ASSERT_TRUE(state.psi);
        EXPECT_TRUE(std::isfinite(state.psi(shallowWidth / 2.0)));
        EXPECT_EQ(state.energy > -depth, depth > shallowDepth);
    }
}

TEST(PiecewiseWellTest, ResolvesFourNmSplittingAndReportsEightNmDoubleLimit) {
    const auto four = solve(makeDoubleWellProblem({1.0, 1.0, 1.0, 1.0, 4.0}, units, electronMass), options);
    EXPECT_EQ(four.status, SpectrumStatus::Complete);
    ASSERT_EQ(four.states.size(), 4u);
    EXPECT_EQ(four.states[0].parity, Parity::Even);
    EXPECT_EQ(four.states[1].parity, Parity::Odd);
    constexpr double splittingReferenceEv = 1.8426128511308155385e-9;
    constexpr double splittingErrorEv = 5e-15;
    EXPECT_NEAR(four.states[1].energy - four.states[0].energy, splittingReferenceEv, splittingErrorEv);

    for (const double gap : {8.0, 1000.0}) {
        const auto result = solve(makeDoubleWellProblem({1.0, 1.0, 1.0, 1.0, gap}, units, electronMass), options);
        EXPECT_EQ(result.status, SpectrumStatus::NumericalLimit);
        ASSERT_EQ(result.states.size(), four.states.size());
        ASSERT_FALSE(result.unresolvedEnergyGroups.empty());
        EXPECT_EQ(result.unresolvedEnergyGroups.front().stateCount, 2u);
        for (const auto &state : result.states) {
            ASSERT_TRUE(state.psi);
            EXPECT_TRUE(std::isfinite(state.psi(0.0)));
        }
    }
}

TEST(PiecewiseWellTest, KeepsNearResonantEnergiesAndRejectsNonOrthogonalCurves) {
    const auto problem = makeDoubleWellProblem({1.0, 0.43360705841686592, 2.0, 0.16689543459966624, 8.0},
                                               units, electronMass);
    // Independent high-precision matching at the inner walls of the stored profile.
    constexpr std::array referenceEv{-0.5000000000001034923005666463, -0.4999999999998952589753219503};
    const auto result = solve(problem, options);
    EXPECT_EQ(result.status, SpectrumStatus::Partial);
    ASSERT_EQ(result.states.size(), referenceEv.size());
    for (std::size_t i = 0; i < result.states.size(); ++i) {
        SCOPED_TRACE(i);
        const auto &state = result.states[i];
        ASSERT_TRUE(state.energyIntervalEv);
        EXPECT_LE(state.energyIntervalEv->left, referenceEv[i]);
        EXPECT_GE(state.energyIntervalEv->right, referenceEv[i]);
        EXPECT_FALSE(state.psi);
        EXPECT_EQ(state.waveFunctionFailure, WaveFunctionFailure::OrthogonalityNotVerified);
    }
    EXPECT_NE(result.diagnostic.find("orthogonality"), std::string::npos);
}

TEST(PiecewiseWellTest, KeepsOrthogonalCurvesInAResolvedAsymmetricPair) {
    const auto problem = makeDoubleWellProblem({1.0, 0.43360705841686592, 2.0, 0.16689543459966624, 4.0},
                                               units, electronMass);
    const auto result = solve(problem, options);
    ASSERT_EQ(result.status, SpectrumStatus::Complete);
    ASSERT_EQ(result.states.size(), 2u);
    ASSERT_TRUE(result.states[0].psi);
    ASSERT_TRUE(result.states[1].psi);
    constexpr std::size_t finePartitions = 16384;
    EXPECT_NEAR(overlap(problem, result.states[0], result.states[1], finePartitions),
                0.0, options.accuracy.normalizationErrorAbs);
}

TEST(PiecewiseWellTest, KeepsFractionalPhaseWhenUnwrappedPhasesAreLarge) {
    const auto problem = makeDoubleWellProblem(
        {9.971164032111453, 0.17834473680709867, 52.695677759899802, 7.2439291263078704, 0.0},
        units, electronMass);
    // Independent high-precision matching at the shared wall.
    constexpr double referenceEv = -3.842244229523175943974612;
    const auto result = solve(problem, options);
    ASSERT_EQ(result.status, SpectrumStatus::Complete);
    const auto closest = std::ranges::min_element(result.states, {}, [](const SpectrumState &state) {
        return std::abs(state.energy - referenceEv);
    });
    ASSERT_NE(closest, result.states.end());
    ASSERT_TRUE(closest->energyIntervalEv);
    EXPECT_LE(closest->energyIntervalEv->left, referenceEv);
    EXPECT_GE(closest->energyIntervalEv->right, referenceEv);
}
