//
// Created by Mikhail on 06.11.2026.
//
#include <gtest/gtest.h>
#include <RootBracketFinder.hpp>
#include <EqSolver.hpp>
#include <cmath>
#include <limits>
#include <vector>

namespace {
    using Finder = RootBracketFinder<double>;
    constexpr std::size_t gridBudget = 1000;
}

// Тест 1: Поиск нескольких корней (полином 3-й степени с корнями 1.0, 2.0, 3.0)
TEST(RootBracketFinderTest, FindsMultipleRoots) {
    auto poly = [](double x) { return (x - 1.0) * (x - 2.0) * (x - 3.0); };

    // Шагаем по [0.0, 4.0] с шагом 0.35
    const auto scan = Finder::findIntervals(poly, 0.0, 4.0, 0.35, gridBudget);
    ASSERT_EQ(scan.status, RootScanStatus::Finished);
    const auto &intervals = scan.intervals;

    ASSERT_EQ(intervals.size(), 3);

    // Корень 1.0 лежит в первом интервале
    EXPECT_LE(intervals[0].left, 1.0);
    EXPECT_GE(intervals[0].right, 1.0);

    // Корень 2.0 лежит во втором интервале
    EXPECT_LE(intervals[1].left, 2.0);
    EXPECT_GE(intervals[1].right, 2.0);

    // Корень 3.0 лежит в третьем интервале
    EXPECT_LE(intervals[2].left, 3.0);
    EXPECT_GE(intervals[2].right, 3.0);
}

// Тест 2: Гарантия строгого включения границы right (даже если шаг не делит отрезок нацело)
TEST(RootBracketFinderTest, GuaranteesRightBoundaryIncluded) {
    // Отрезок [0.0, 5.0], шаг 1.3 (5.0 / 1.3 ≈ 3.84 -> будет 4 шага)
    // Функция меняет знак только у самого правого края (корень в 4.9)
    auto func = [](double x) { return x - 4.9; };
    const auto intervals = Finder::findIntervals(func, 0.0, 5.0, 1.3, gridBudget).intervals;

    ASSERT_FALSE(intervals.empty());
    // Правая граница последнего интервала должна строго равняться 5.0
    EXPECT_DOUBLE_EQ(intervals.back().right, 5.0);
}

// Тест 3: Функция без корней (всегда положительна)
TEST(RootBracketFinderTest, ReturnsEmptyWhenNoRoots) {
    auto func = [](double x) { return x * x + 10.0; };
    const auto scan = Finder::findIntervals(func, -5.0, 5.0, 0.5, gridBudget);

    EXPECT_EQ(scan.status, RootScanStatus::Finished);
    EXPECT_TRUE(scan.intervals.empty());
}

// Тест 4: Некорректный шаг (шаг <= 0 или пустой интервал)
TEST(RootBracketFinderTest, HandlesInvalidInputs) {
    auto func = [](double x) { return x; };

    const double infinity = std::numeric_limits<double>::infinity();
    const double nan = std::numeric_limits<double>::quiet_NaN();
    for (const double step : {0.0, -1.0, infinity, nan}) {
        EXPECT_EQ(Finder::findIntervals(func, 0.0, 5.0, step, gridBudget).status, RootScanStatus::InvalidInput);
    }
    EXPECT_EQ(Finder::findIntervals(func, 2.0, 2.0, 0.5, gridBudget).status, RootScanStatus::InvalidInput);
    EXPECT_EQ(Finder::findIntervals(func, 0.0, infinity, 0.5, gridBudget).status, RootScanStatus::InvalidInput);
    EXPECT_EQ(Finder::findIntervals(func, 0.0, 5.0, 0.5, 0).status, RootScanStatus::InvalidInput);
}

// Тест 5: Перепутанные границы (left > right)
TEST(RootBracketFinderTest, HandlesSwappedBoundaries) {
    auto func = [](double x) { return x - 2.5; };
    // Передаем 5.0 и 0.0 вместо 0.0 и 5.0
    const auto intervals = Finder::findIntervals(func, 5.0, 0.0, 0.5, gridBudget).intervals;

    ASSERT_EQ(intervals.size(), 1);
    EXPECT_LE(intervals[0].left, 2.5);
    EXPECT_GE(intervals[0].right, 2.5);
}

// Тест связки на полиноме, корни которого лежат в разных ячейках.
TEST(RootBracketFinderTest, EndToEndWithDichotomySolver) {
    auto poly = [](double x) { return (x - 1.0) * (x - 2.0) * (x - 3.0); };

    // 1. Находим интервалы
    const auto intervals = Finder::findIntervals(poly, 0.0, 4.0, 0.4, gridBudget).intervals;
    ASSERT_EQ(intervals.size(), 3);

    // 2. Уточняем корни через дихотомию
    DichotomySolver<double> solver;
    std::vector<double> calculatedRoots;

    for (const auto &interval: intervals) {
        auto root = solver.solve(poly, interval.left, interval.right, 1e-6, 100);
        ASSERT_TRUE(root.has_value());
        calculatedRoots.push_back(*root);
    }

    // Проверяем точность каждого найденного корня
    EXPECT_NEAR(calculatedRoots[0], 1.0, 1e-5);
    EXPECT_NEAR(calculatedRoots[1], 2.0, 1e-5);
    EXPECT_NEAR(calculatedRoots[2], 3.0, 1e-5);
}

TEST(RootBracketFinderTest, RecordsEachSampledZeroOnce) {
    const auto polynomial = [](double x) { return x * (x - 0.5) * (x - 1.0); };
    const auto result = Finder::findIntervals(polynomial, 0.0, 1.0, 0.5, gridBudget);
    ASSERT_EQ(result.status, RootScanStatus::Finished);
    ASSERT_EQ(result.intervals.size(), 3u);
    const double zeros[] = {0.0, 0.5, 1.0};
    for (std::size_t i = 0; i < result.intervals.size(); ++i) {
        EXPECT_DOUBLE_EQ(result.intervals[i].left, zeros[i]);
        EXPECT_DOUBLE_EQ(result.intervals[i].right, zeros[i]);
    }
}

TEST(RootBracketFinderTest, FindsSignChangeWhenTheProductWouldUnderflow) {
    constexpr double expected = 0.3;
    const auto function = [](double x) { return 1e-200 * (x - expected); };
    const auto result = Finder::findIntervals(function, 0.0, 1.0, 0.5, gridBudget);
    ASSERT_EQ(result.status, RootScanStatus::Finished);
    ASSERT_EQ(result.intervals.size(), 1u);
    EXPECT_LT(result.intervals.front().left, expected);
    EXPECT_GT(result.intervals.front().right, expected);
}

TEST(RootBracketFinderTest, AFinishedScanCanMissTwoRootsInOneCell) {
    const auto function = [](double x) { return (x - 0.201) * (x - 0.209); };
    const auto coarse = Finder::findIntervals(function, 0.0, 0.5, 0.05, gridBudget);
    const auto fine = Finder::findIntervals(function, 0.0, 0.5, 0.002, gridBudget);
    EXPECT_EQ(coarse.status, RootScanStatus::Finished);
    EXPECT_TRUE(coarse.intervals.empty());
    EXPECT_EQ(fine.status, RootScanStatus::Finished);
    EXPECT_EQ(fine.intervals.size(), 2u);
}

TEST(RootBracketFinderTest, RejectsOverBudgetGridBeforeEvaluatingFunction) {
    const auto function = [](double) {
        ADD_FAILURE() << "The budget must be checked before evaluation";
        return 0.0;
    };
    EXPECT_EQ(Finder::findIntervals(function, 0.0, 1.0, 0.1, 2).status, RootScanStatus::BudgetExceeded);
    const double tinyStep = std::numeric_limits<double>::min();
    EXPECT_EQ(Finder::findIntervals(function, 0.0, 1.0, tinyStep, gridBudget).status, RootScanStatus::BudgetExceeded);
}

TEST(RootBracketFinderTest, ScansRepresentableGridAcrossAnIntervalWiderThanDouble) {
    const double largest = std::numeric_limits<double>::max();
    std::vector<double> evaluatedPoints;
    const auto function = [&](double x) {
        evaluatedPoints.push_back(x);
        return x;
    };
    const auto result = Finder::findIntervals(function, -largest, largest, largest, 2);
    EXPECT_EQ(result.status, RootScanStatus::Finished);
    EXPECT_FALSE(result.stoppedAt);
    EXPECT_EQ(evaluatedPoints, (std::vector<double>{-largest, 0.0, largest}));
    ASSERT_EQ(result.intervals.size(), 1u);
    EXPECT_EQ(result.intervals.front().left, 0.0);
    EXPECT_EQ(result.intervals.front().right, 0.0);

    evaluatedPoints.clear();
    const auto overBudget = Finder::findIntervals(function, -largest, largest, largest, 1);
    EXPECT_EQ(overBudget.status, RootScanStatus::BudgetExceeded);
    EXPECT_TRUE(evaluatedPoints.empty());
}

TEST(RootBracketFinderTest, ReportsWhenAdjacentCoordinatesPreventGridProgress) {
    const double right = std::nextafter(1.0, 2.0);
    const double step = (right - 1.0) / 2.0;
    std::size_t evaluations = 0;
    const auto function = [&](double) { ++evaluations; return 1.0; };
    const auto result = Finder::findIntervals(function, 1.0, right, step, gridBudget);
    EXPECT_EQ(result.status, RootScanStatus::PrecisionLimit);
    EXPECT_EQ(evaluations, 1u);
    ASSERT_TRUE(result.stoppedAt);
    EXPECT_DOUBLE_EQ(result.stoppedAt->left, 1.0);
}

TEST(RootBracketFinderTest, PreservesCandidatesFoundBeforeNonFiniteEvaluation) {
    const auto function = [](double x) {
        return x == 1.0 ? std::numeric_limits<double>::quiet_NaN() : x - 0.25;
    };
    const auto result = Finder::findIntervals(function, 0.0, 1.0, 0.5, gridBudget);
    EXPECT_EQ(result.status, RootScanStatus::NonFiniteValue);
    ASSERT_EQ(result.intervals.size(), 1u);
    EXPECT_DOUBLE_EQ(result.intervals.front().right, 0.5);
    ASSERT_TRUE(result.stoppedAt);
    EXPECT_DOUBLE_EQ(result.stoppedAt->left, 0.5);
    EXPECT_DOUBLE_EQ(result.stoppedAt->right, 1.0);
}
