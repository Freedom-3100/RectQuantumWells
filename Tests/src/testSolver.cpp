//
// Created by Mikhail on 06.11.2026.
//
#include <gtest/gtest.h>
#include <EqSolver.hpp>
#include <cmath>
#include <limits>

// Тест 1: Простая линейная функция
TEST(DichotomySolverTest, SolvesLinearFunction) {
    DichotomySolver<double> solver;
    // f(x) = 2x - 4, корень в x = 2
    auto root = solver.solve([](double x) { return 2.0 * x - 4.0; }, 0.0, 5.0, 1e-6, 100);

    ASSERT_TRUE(root.has_value());
    EXPECT_NEAR(*root, 2.0, 1e-5);
}

// Тест 2: Отрицательный интервал
TEST(DichotomySolverTest, SolvesOnNegativeInterval) {
    DichotomySolver<double> solver;
    // f(x) = x + 2.5, корень в x = -2.5
    auto root = solver.solve([](double x) { return x + 2.5; }, -4.0, -1.0, 1e-6, 100);

    ASSERT_TRUE(root.has_value());
    EXPECT_NEAR(*root, -2.5, 1e-5);
}

// Тест 3: Нелинейная функция (парабола x^2 - 9 = 0)
TEST(DichotomySolverTest, SolvesQuadraticFunction) {
    DichotomySolver<double> solver;
    auto root = solver.solve([](double x) { return x * x - 9.0; }, 0.0, 5.0, 1e-6, 100);

    ASSERT_TRUE(root.has_value());
    EXPECT_NEAR(*root, 3.0, 1e-5);
}

// Тест 4: Функция без корней должна возвращать std::nullopt
TEST(DichotomySolverTest, ReturnsNulloptWhenNoRoots) {
    DichotomySolver<double> solver;
    // f(x) = x^2 + 1, значений 0 нет
    auto root = solver.solve([](double x) { return x * x + 1.0; }, 1.0, 5.0, 1e-6, 100);

    EXPECT_FALSE(root.has_value());
}

// Тест 5: Попадание точно в границу отрезка
TEST(DichotomySolverTest, RootIsExactlyOnBoundary) {
    DichotomySolver<double> solver;
    // Корень x = 1.0 лежит прямо на левой границе
    auto root = solver.solve([](double x) { return x - 1.0; }, 1.0, 5.0, 1e-6, 100);

    ASSERT_TRUE(root.has_value());
    EXPECT_NEAR(*root, 1.0, 1e-6);
}

// Тест 6: Перепутанные границы (left > right)
TEST(DichotomySolverTest, HandlesSwappedBoundaries) {
    DichotomySolver<double> solver;
    // Передали 5.0 и 0.0 вместо 0.0 и 5.0
    auto root = solver.solve([](double x) { return 2.0 * x - 4.0; }, 5.0, 0.0, 1e-6, 100);

    ASSERT_TRUE(root.has_value());
    EXPECT_NEAR(*root, 2.0, 1e-5);
}

TEST(DichotomySolverTest, RefinesTheSameIntervalAfterScalingTheFunction) {
    constexpr double expected = 0.12345;
    constexpr double coordinateTolerance = 1e-10;
    constexpr std::size_t maxIterations = 100;
    const DichotomySolver<double> solver;
    const auto reference = solver.refine([](double x) { return x - expected; }, {0.0, 1.0},
                                         coordinateTolerance, maxIterations);
    ASSERT_EQ(reference.status, RootSolveStatus::Converged);
    ASSERT_TRUE(reference.interval);
    for (const double scale : {1e-9, 1e-200, 1e200}) {
        const auto scaled = solver.refine([scale](double x) { return scale * (x - expected); }, {0.0, 1.0},
                                          coordinateTolerance, maxIterations);
        ASSERT_EQ(scaled.status, RootSolveStatus::Converged);
        ASSERT_TRUE(scaled.interval);
        EXPECT_DOUBLE_EQ(scaled.interval->left, reference.interval->left);
        EXPECT_DOUBLE_EQ(scaled.interval->right, reference.interval->right);
        EXPECT_LE(scaled.interval->left, expected);
        EXPECT_GE(scaled.interval->right, expected);
        ASSERT_TRUE(scaled.root());
        EXPECT_NEAR(*scaled.root(), expected, coordinateTolerance);
    }
}

TEST(DichotomySolverTest, DetectsBothEndpointsAndDistinctUnbracketedIntervals) {
    const DichotomySolver<double> solver;
    const auto function = [](double x) { return x - 1.0; };
    for (const RootInterval<double> interval : {RootInterval<double>{1.0, 5.0}, {0.0, 1.0}, {1.0, 1.0}}) {
        const auto result = solver.refine(function, interval, 1e-6, 10);
        ASSERT_EQ(result.status, RootSolveStatus::ExactRoot);
        ASSERT_TRUE(result.interval);
        EXPECT_DOUBLE_EQ(result.interval->left, 1.0);
        EXPECT_DOUBLE_EQ(result.interval->right, 1.0);
        EXPECT_EQ(result.iterations, 0u);
    }
    const auto result = solver.refine(function, {2.0, 3.0}, 1e-6, 10);
    EXPECT_EQ(result.status, RootSolveStatus::NotBracketed);
    EXPECT_FALSE(result.root());
}

TEST(DichotomySolverTest, RejectsInvalidArgumentsBeforeEvaluating) {
    const DichotomySolver<double> solver;
    const auto function = [](double) {
        ADD_FAILURE() << "Invalid arguments must be rejected before evaluation";
        return 0.0;
    };
    const auto infinity = std::numeric_limits<double>::infinity();
    EXPECT_EQ(solver.refine(function, {0.0, infinity}, 1e-6, 10).status, RootSolveStatus::InvalidInput);
    EXPECT_EQ(solver.refine(function, {0.0, 1.0}, infinity, 10).status, RootSolveStatus::InvalidInput);
    EXPECT_EQ(solver.refine(function, {0.0, 1.0}, 0.0, 10).status, RootSolveStatus::InvalidInput);
    EXPECT_EQ(solver.refine(function, {0.0, 1.0}, 1e-6, 0).status, RootSolveStatus::InvalidInput);
    EXPECT_EQ(solver.refine({}, {0.0, 1.0}, 1e-6, 10).status, RootSolveStatus::InvalidInput);
}

TEST(DichotomySolverTest, ReportsNonFiniteValuesAtEndpointsAndMidpoint) {
    const DichotomySolver<double> solver;
    const auto infinity = std::numeric_limits<double>::infinity();
    const auto nan = std::numeric_limits<double>::quiet_NaN();
    const auto nonFiniteMidpoint = [nan](double x) { return x == 0.5 ? nan : x - 0.6; };
    const auto result = solver.refine(nonFiniteMidpoint, {0.0, 1.0}, 1e-6, 10);
    EXPECT_EQ(result.status, RootSolveStatus::NonFiniteValue);
    EXPECT_EQ(result.iterations, 1u);
    ASSERT_TRUE(result.interval);
    EXPECT_DOUBLE_EQ(result.interval->left, 0.0);
    EXPECT_DOUBLE_EQ(result.interval->right, 1.0);
    for (const auto end : {0.0, 1.0}) {
        const auto function = [end, infinity](double x) { return x == end ? infinity : x - 0.6; };
        const auto endpoint = solver.refine(function, {0.0, 1.0}, 1e-6, 10);
        EXPECT_EQ(endpoint.status, RootSolveStatus::NonFiniteValue);
        EXPECT_EQ(endpoint.iterations, 0u);
    }
}

TEST(DichotomySolverTest, ChecksTheFinalAllowedIterationBeforeDeclaringBudgetExhausted) {
    const DichotomySolver<double> solver;
    const auto function = [](double x) { return x - 0.6; };
    const auto converged = solver.refine(function, {0.0, 1.0}, 0.25, 1);
    const auto exhausted = solver.refine(function, {0.0, 1.0}, 0.1, 1);
    EXPECT_EQ(converged.status, RootSolveStatus::Converged);
    EXPECT_EQ(converged.iterations, 1u);
    EXPECT_EQ(exhausted.status, RootSolveStatus::IterationLimit);
    EXPECT_EQ(exhausted.iterations, 1u);
    EXPECT_FALSE(exhausted.root());
    ASSERT_TRUE(exhausted.interval);
    EXPECT_DOUBLE_EQ(exhausted.interval->left, 0.5);
    EXPECT_DOUBLE_EQ(exhausted.interval->right, 1.0);
}

TEST(DichotomySolverTest, DoesNotRoundAnOutOfToleranceDistanceDownToTheLimit) {
    const DichotomySolver<double> solver;
    constexpr double tolerance = 0.5;
    // The initial midpoint has an exact error of 0.5 + 2^-55 for either sign.
    for (const double sign : {-1.0, 1.0}) {
        const auto function = [sign](double x) { return sign * x + 0x1p-55; };
        const auto result = solver.refine(function, {-sign * 0x1p-54, sign}, tolerance, 1);
        EXPECT_EQ(result.status, RootSolveStatus::Converged);
        EXPECT_EQ(result.iterations, 1u);
        ASSERT_TRUE(result.root());
        EXPECT_LT(std::abs(*result.root()), tolerance);
    }
}

TEST(DichotomySolverTest, ReportsAdjacentBoundsAndHandlesLargeFiniteIntervals) {
    const DichotomySolver<double> solver;
    const double adjacent = std::nextafter(1.0, 2.0);
    const auto sampledSigns = [](double x) { return x == 1.0 ? -1.0 : 1.0; };
    const auto limited = solver.refine(sampledSigns, {1.0, adjacent}, std::numeric_limits<double>::epsilon() / 2.0, 10);
    EXPECT_EQ(limited.status, RootSolveStatus::PrecisionLimit);
    ASSERT_TRUE(limited.interval);
    EXPECT_FALSE(limited.root());
    EXPECT_DOUBLE_EQ(limited.interval->left, 1.0);
    EXPECT_DOUBLE_EQ(limited.interval->right, adjacent);

    const auto largest = std::numeric_limits<double>::max();
    const auto wide = solver.refine([](double x) { return x; }, {-largest, largest}, 1e-6, 1);
    EXPECT_EQ(wide.status, RootSolveStatus::ExactRoot);
    EXPECT_EQ(wide.root(), 0.0);
}
