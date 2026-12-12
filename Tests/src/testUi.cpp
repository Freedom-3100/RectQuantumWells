#include <gtest/gtest.h>

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QElapsedTimer>
#include <QKeyEvent>
#include <QLineEdit>
#include <QSemaphore>
#include <QSlider>
#include <QStatusBar>
#include <QTableWidget>
#include <QThread>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <limits>
#include <numeric>

#include "DoubleWellParameters.hpp"
#include "MainWindow.hpp"
#include "PlotData.hpp"
#include "PlotSampling.hpp"
#include "SingleWellParameters.hpp"
#include "SystemRegistry.hpp"
#include "UiConfig.hpp"
#include "WellPlot.hpp"
#include "qcustomplot.h"

namespace {
    constexpr auto NANO = Constants::UnitSystem::Nano;
    constexpr auto SI = Constants::UnitSystem::SI;
    constexpr double ELECTRON_MASS = 1.0;
    constexpr int ENERGY_COLUMN = 1;
    constexpr int SPLITTING_COLUMN = 2;
    constexpr int PARITY_COLUMN = 3;
    constexpr SolveOptions OPTIONS{
        .accuracy = {1e-9, 1e-9, 1e-9, 0.0, 1e-8, 1e-8},
        .search = {.maxRootIterations = 120, .maxStates = 256, .maxNormalizationPartitions = 4096}
    };

    constexpr double NOT_A_NUMBER = std::numeric_limits<double>::quiet_NaN();

    constexpr int WAIT_TIMEOUT_MS = 4000;

    bool waitUntil(auto predicate) {
        QElapsedTimer timer;
        timer.start();
        while (!predicate()) {
            if (timer.hasExpired(WAIT_TIMEOUT_MS)) {
                return false;
            }
            QApplication::processEvents();
            QThread::msleep(1);
        }
        return true;
    }

    bool waitForCalculation(MainWindow &window) {
        return waitUntil([&] {
            return !window.statusBar()->currentMessage().startsWith(QStringLiteral("Расчёт…"));
        });
    }

    int visibleGraphs(QCustomPlot &plot) {
        int count = 0;
        for (int i = 0; i < plot.graphCount(); ++i) {
            count += plot.graph(i)->visible();
        }
        return count;
    }

    void enter(QDoubleSpinBox &field, const QString &text) {
        field.findChild<QLineEdit *>()->setText(text + field.suffix());
        QKeyEvent key(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
        QApplication::sendEvent(&field, &key);
    }

    auto doubleWell(double gap = 1.0) {
        return makeDoubleWellProblem({1.0, 1.0, 1.0, 1.0, gap}, NANO, ELECTRON_MASS);
    }

    class RejectedInput final : public SystemDescriptor {
    public:
        QString displayName() const override { return QStringLiteral("Тест ввода"); }
        std::vector<ParameterSpec> parameters() const override { return {}; }
        QuantumProblem makeProblem(const ParameterValues &) const override {
            throw std::invalid_argument("test geometry");
        }
    };
}

TEST(PlotSamplingTest, KeepsNarrowMidpointsAndStrictWallNeighbors) {
    const PlotSampling::Range view{-10.0, 10.0};
    const std::vector<double> walls{-1.001, -1.0, 1.0, 1.001};
    auto unsortedWalls = walls;
    std::ranges::reverse(unsortedWalls);
    unsortedWalls.push_back(walls.front());
    const auto grid = PlotSampling::makeGrid(view, UiConfig::PLOT_SAMPLES_COUNT, unsortedWalls);

    EXPECT_TRUE(std::ranges::is_sorted(grid));
    EXPECT_EQ(std::adjacent_find(grid.begin(), grid.end()), grid.end());
    EXPECT_EQ(grid.front(), view.left);
    EXPECT_EQ(grid.back(), view.right);
    EXPECT_TRUE(std::ranges::binary_search(grid, std::midpoint(walls[0], walls[1])));
    EXPECT_TRUE(std::ranges::binary_search(grid, std::midpoint(walls[2], walls[3])));
    for (double wall: walls) {
        EXPECT_TRUE(std::ranges::binary_search(grid, std::nextafter(wall, view.left)));
        EXPECT_TRUE(std::ranges::binary_search(grid, std::nextafter(wall, view.right)));
    }
}

TEST(PlotSamplingTest, HandlesAdjacentWallsAndPrioritizesLocalVariation) {
    constexpr int ENDPOINTS_ONLY = 2;
    const double wall = 1.0;
    const double adjacentWall = std::nextafter(wall, 2.0);
    const auto grid = PlotSampling::makeGrid({0.0, 2.0}, ENDPOINTS_ONLY, {wall, adjacentWall});
    EXPECT_TRUE(std::ranges::binary_search(grid, wall));
    EXPECT_TRUE(std::ranges::binary_search(grid, adjacentWall));
    EXPECT_EQ(std::adjacent_find(grid.begin(), grid.end()), grid.end());

    constexpr double LEFT = 40.0;
    constexpr double RIGHT = 40.01;
    constexpr double TARGET = 30.0;
    const auto targeted = PlotSampling::makeGrid({0.0, 200.0}, 100, {LEFT, RIGHT}, [](PlotSampling::Range piece) {
        return piece.left == LEFT ? TARGET : 0.0;
    });
    EXPECT_GE(std::ranges::count_if(targeted, [](double x) { return LEFT < x && x < RIGHT; }), TARGET);
}

TEST(WellPlotTest, RetainsEveryFiniteLevelAndSamplesEachValidCurveOnce) {
    int evaluations = 0;
    SpectrumResult result{
        .status = SpectrumStatus::Partial,
        .states = {
            {-0.8, Parity::Even, [&evaluations](double x) { ++evaluations; return std::exp(-x * x); }},
            {-0.6, Parity::Odd, [](double) { return 0.0; }},
            {-0.4, std::nullopt, [](double) { return NOT_A_NUMBER; }},
            {-0.2, std::nullopt, {}},
            {-0.1, std::nullopt, [](double) -> double { throw std::domain_error("test sample failure"); }},
            {NOT_A_NUMBER, std::nullopt, {}}
        }
    };
    WellPlot plot;
    auto *graph = plot.findChild<QCustomPlot *>();
    ASSERT_NE(graph, nullptr);
    const auto prepared = preparePlot({doubleWell(), std::move(result)});
    EXPECT_EQ(prepared.unavailableCurves, 4u);
    plot.display(prepared, NANO);
    ASSERT_EQ(graph->graphCount(), 7);
    EXPECT_EQ(graph->legend->itemCount(), 5);
    EXPECT_EQ(graph->graph(1)->pen().color(), UiConfig::EVEN_STATE_COLOR);
    EXPECT_EQ(graph->graph(2)->pen().color(), UiConfig::ODD_STATE_COLOR);
    EXPECT_EQ(graph->graph(3)->pen().color(), UiConfig::UNKNOWN_PARITY_COLOR);
    EXPECT_EQ(evaluations, graph->graph(6)->data()->size());
    const int sampledPoints = evaluations;
    plot.setUnits(SI);
    EXPECT_EQ(evaluations, sampledPoints);
    for (int i = 1; i <= 5; ++i) {
        const auto data = graph->graph(i)->data();
        ASSERT_EQ(data->size(), 2);
        EXPECT_DOUBLE_EQ(data->constBegin()->value, (data->constEnd() - 1)->value);
    }

    const auto empty = preparePlot({doubleWell(), {}});
    EXPECT_EQ(empty.unavailableCurves, 0u);
    plot.display(empty, NANO);
    EXPECT_EQ(graph->graphCount(), 1);
    EXPECT_EQ(graph->legend->itemCount(), 1);
}

TEST(MainWindowTest, DisplaysPartialSpectrumAndDistinguishesInputAndSolverErrors) {
    MainWindow partial(availableSystems(), OPTIONS, nullptr, [](const auto &, const auto &) {
        return SpectrumResult{
            .status = SpectrumStatus::Partial,
            .states = {{-0.5, std::nullopt, {}, WaveFunctionFailure::InvalidNormalization}},
            .diagnostic = "test solver diagnostic"
        };
    });
    ASSERT_TRUE(waitForCalculation(partial));
    auto *table = partial.findChild<QTableWidget *>();
    ASSERT_EQ(table->rowCount(), 1);
    EXPECT_EQ(table->item(0, PARITY_COLUMN)->text(), QStringLiteral("—"));
    EXPECT_EQ(partial.findChild<QCustomPlot *>()->graphCount(), 2);
    EXPECT_TRUE(partial.statusBar()->currentMessage().contains(QStringLiteral("частично")));
    EXPECT_TRUE(partial.statusBar()->toolTip().contains(QStringLiteral("test solver diagnostic")));

    std::atomic_int calls = 0;
    MainWindow invalidInput({std::make_shared<const RejectedInput>()}, OPTIONS, nullptr,
                            [&calls](const auto &, const auto &) { ++calls; return SpectrumResult{}; });
    ASSERT_TRUE(waitForCalculation(invalidInput));
    EXPECT_EQ(calls.load(), 0);
    EXPECT_TRUE(invalidInput.statusBar()->currentMessage().contains(QStringLiteral("Ошибка ввода")));

    auto invalid = OPTIONS;
    invalid.search.maxStates = 0;
    MainWindow invalidOptions(availableSystems(), invalid);
    ASSERT_TRUE(waitForCalculation(invalidOptions));
    EXPECT_TRUE(invalidOptions.statusBar()->currentMessage().contains(QStringLiteral("настройки решателя")));
    EXPECT_EQ(invalidOptions.findChild<QCustomPlot *>()->graphCount(), 1);
}

TEST(MainWindowTest, KeepsCanonicalValuesAndResultsAcrossUnitAndSystemChanges) {
    std::atomic_int calls = 0;
    std::vector<double> solvedDepths;
    const auto problemSolver = [&](const QuantumProblem &problem, const SolveOptions &options) {
        ++calls;
        EXPECT_EQ(options.search.maxStates, OPTIONS.search.maxStates);
        EXPECT_DOUBLE_EQ(options.accuracy.energyAbsEv, OPTIONS.accuracy.energyAbsEv);
        solvedDepths.push_back(-problem.profile().GetMinPotential());
        return solve(problem, options);
    };
    MainWindow window(availableSystems(), OPTIONS, nullptr, problemSolver);
    auto *system = window.findChild<QComboBox *>(QStringLiteral("systemSelector"));
    auto *units = window.findChild<QComboBox *>(QStringLiteral("unitSelector"));
    auto *table = window.findChild<QTableWidget *>();
    auto *graph = window.findChild<QCustomPlot *>();
    ASSERT_TRUE(waitForCalculation(window));
    ASSERT_EQ(calls.load(), 1);

    constexpr double DEPTH = 22.66;
    constexpr double HALF_WIDTH = 1.492;
    enter(*window.findChild<QDoubleSpinBox *>(QStringLiteral("depth")), QStringLiteral("22.66"));
    enter(*window.findChild<QDoubleSpinBox *>(QStringLiteral("halfWidth")), QStringLiteral("1.492"));
    ASSERT_TRUE(waitForCalculation(window));
    ASSERT_EQ(calls.load(), 2);
    EXPECT_DOUBLE_EQ(solvedDepths.back(), DEPTH);
    const QString energyNano = table->item(0, ENERGY_COLUMN)->text();
    graph->xAxis->scaleRange(0.8);
    const auto zoomRange = graph->xAxis->range();
    auto *potential = graph->graph(0);
    const auto potentialData = potential->data();

    units->setCurrentIndex(3);
    EXPECT_EQ(calls.load(), 2);
    EXPECT_DOUBLE_EQ(graph->xAxis->range().lower, zoomRange.lower);
    EXPECT_DOUBLE_EQ(graph->xAxis->range().upper, zoomRange.upper);
    EXPECT_EQ(graph->graph(0), potential);
    EXPECT_EQ(graph->graph(0)->data().get(), potentialData.get());
    EXPECT_EQ(graph->xAxis->label(), QStringLiteral("x, м"));
    EXPECT_EQ(graph->yAxis->label(), QStringLiteral("V(x), E, Дж"));
    const auto tickPositions = graph->xAxis->tickVector();
    const auto tickLabels = graph->xAxis->tickVectorLabels();
    ASSERT_FALSE(tickPositions.isEmpty());
    ASSERT_EQ(tickPositions.size(), tickLabels.size());
    for (qsizetype i = 0; i < tickPositions.size(); ++i) {
        const double shownMetres = graph->locale().toDouble(tickLabels[i]);
        EXPECT_DOUBLE_EQ(shownMetres, Constants::Convert::lengthFromNano(tickPositions[i], SI));
    }
    EXPECT_NE(table->item(0, ENERGY_COLUMN)->text(), energyNano);
    EXPECT_DOUBLE_EQ(window.findChild<QDoubleSpinBox *>(QStringLiteral("depth"))->value(),
                     Constants::Convert::energyFromNano(DEPTH, SI));
    enter(*window.findChild<QDoubleSpinBox *>(QStringLiteral("halfWidth")), QStringLiteral("1.5e-9"));
    ASSERT_TRUE(waitForCalculation(window));
    ASSERT_EQ(calls.load(), 3);
    EXPECT_DOUBLE_EQ(solvedDepths.back(), DEPTH);

    units->setCurrentIndex(0);
    enter(*window.findChild<QDoubleSpinBox *>(QStringLiteral("halfWidth")), QStringLiteral("1.492"));
    ASSERT_TRUE(waitForCalculation(window));
    EXPECT_EQ(calls.load(), 4);
    for (int i = 0; i < units->count(); ++i) {
        units->setCurrentIndex(i);
    }
    units->setCurrentIndex(0);
    EXPECT_EQ(calls.load(), 4);
    EXPECT_EQ(table->item(0, ENERGY_COLUMN)->text(), energyNano);
    EXPECT_DOUBLE_EQ(window.findChild<QDoubleSpinBox *>(QStringLiteral("halfWidth"))->value(), HALF_WIDTH);

    system->setCurrentIndex(1);
    ASSERT_TRUE(waitForCalculation(window));
    EXPECT_EQ(calls.load(), 5);
    window.findChild<QDoubleSpinBox *>(QStringLiteral("gap"))->setValue(4.0);
    system->setCurrentIndex(0);
    EXPECT_DOUBLE_EQ(window.findChild<QDoubleSpinBox *>(QStringLiteral("depth"))->value(), DEPTH);
    system->setCurrentIndex(1);
    EXPECT_DOUBLE_EQ(window.findChild<QDoubleSpinBox *>(QStringLiteral("gap"))->value(), 4.0);
    ASSERT_TRUE(waitForCalculation(window));
    EXPECT_EQ(calls.load(), 6);
}

TEST(MainWindowTest, SolvesOnceAfterSliderDrag) {
    std::atomic_int calls = 0;
    MainWindow window(availableSystems(), OPTIONS, nullptr, [&calls](const auto &, const auto &) {
        ++calls;
        return SpectrumResult{.status = SpectrumStatus::Complete};
    });
    ASSERT_TRUE(waitForCalculation(window));
    auto *slider = window.findChild<QSlider *>(QStringLiteral("depthSlider"));
    ASSERT_NE(slider, nullptr);
    auto *spinBox = window.findChild<QDoubleSpinBox *>(QStringLiteral("depth"));
    const double previousDepth = spinBox->value();
    slider->setSliderDown(true);
    for (int i = 1; i <= 5; ++i) {
        slider->setSliderPosition(i);
        EXPECT_EQ(calls.load(), 1);
    }
    EXPECT_NE(spinBox->value(), previousDepth);
    slider->setSliderDown(false);
    EXPECT_EQ(calls.load(), 1);
    ASSERT_TRUE(waitForCalculation(window));
    EXPECT_EQ(calls.load(), 2);
}

TEST(MainWindowTest, KeepsUiResponsiveDuringGraphPrepAndDropsSupersededResults) {
    QSemaphore samplingStarted;
    QSemaphore resumeSampling;
    std::atomic_int calls = 0;
    std::atomic_bool samplingOffGuiThread = false;
    const auto *guiThread = QThread::currentThread();
    constexpr double slowDepth = 15.0;
    constexpr double latestDepth = 17.0;
    std::vector<double> paintedEnergies;
    MainWindow window(availableSystems(), OPTIONS, nullptr, [&](const auto &problem, const auto &) {
        ++calls;
        const double depth = -problem.profile().GetMinPotential();
        return SpectrumResult{
            .status = SpectrumStatus::Complete,
            .states = {{-depth / 2.0, std::nullopt, [&, depth, firstSample = true](double x) mutable {
                if (firstSample && depth == slowDepth) {
                    firstSample = false;
                    samplingOffGuiThread = QThread::currentThread() != guiThread;
                    samplingStarted.release();
                    resumeSampling.tryAcquire(1, WAIT_TIMEOUT_MS);
                }
                return std::exp(-x * x);
            }}}
        };
    });
    ASSERT_TRUE(waitForCalculation(window));
    window.findChild<QComboBox *>(QStringLiteral("systemSelector"))->setCurrentIndex(1);
    ASSERT_TRUE(waitForCalculation(window));
    auto *leftDepth = window.findChild<QDoubleSpinBox *>(QStringLiteral("leftDepth"));
    auto *table = window.findChild<QTableWidget *>();
    auto *graph = window.findChild<QCustomPlot *>();
    ASSERT_EQ(table->rowCount(), 1);
    const auto initialEnergy = table->item(0, ENERGY_COLUMN)->text();
    QObject::connect(graph, &QCustomPlot::beforeReplot, graph, [&] {
        if (table->rowCount() > 0) {
            paintedEnergies.push_back(table->item(0, ENERGY_COLUMN)->text().toDouble());
        }
    });

    leftDepth->setValue(slowDepth);
    ASSERT_TRUE(waitUntil([&] { return samplingStarted.tryAcquire(); }));
    EXPECT_TRUE(samplingOffGuiThread.load());
    leftDepth->setValue(16.0);
    leftDepth->setValue(latestDepth);
    bool guiEventDispatched = false;
    QTimer::singleShot(0, &window, [&] { guiEventDispatched = true; });
    EXPECT_TRUE(waitUntil([&] { return guiEventDispatched; }));
    EXPECT_EQ(calls.load(), 3);
    EXPECT_EQ(table->item(0, ENERGY_COLUMN)->text(), initialEnergy);

    resumeSampling.release();
    ASSERT_TRUE(waitForCalculation(window));
    EXPECT_EQ(calls.load(), 4);
    EXPECT_DOUBLE_EQ(table->item(0, ENERGY_COLUMN)->text().toDouble(), -latestDepth / 2.0);
    EXPECT_EQ(std::ranges::find(paintedEnergies, -slowDepth / 2.0), paintedEnergies.end());
}

TEST(MainWindowTest, ShowsRealDoubleWellSplittingGroupsAndAsymmetricCurves) {
    std::atomic_int calls = 0;
    MainWindow window(availableSystems(), OPTIONS, nullptr, [&calls](const auto &problem, const auto &options) {
        ++calls;
        return solve(problem, options);
    });
    auto *system = window.findChild<QComboBox *>(QStringLiteral("systemSelector"));
    ASSERT_TRUE(waitForCalculation(window));
    system->setCurrentIndex(1);
    ASSERT_TRUE(waitForCalculation(window));
    auto *gap = window.findChild<QDoubleSpinBox *>(QStringLiteral("gap"));
    auto *table = window.findChild<QTableWidget *>();
    auto *graph = window.findChild<QCustomPlot *>();

    ASSERT_NE(gap, nullptr);
    gap->setValue(4.0);
    ASSERT_TRUE(waitForCalculation(window));
    ASSERT_EQ(table->rowCount(), 4);
    EXPECT_NE(table->item(0, ENERGY_COLUMN)->text(), table->item(1, ENERGY_COLUMN)->text());
    EXPECT_NEAR(table->item(1, SPLITTING_COLUMN)->text().toDouble(), 1.8426128511308155e-9, 1e-14);
    EXPECT_EQ(graph->graphCount(), 9);
    EXPECT_EQ(graph->graph(1)->pen().color(), UiConfig::EVEN_STATE_COLOR);
    EXPECT_EQ(graph->graph(2)->pen().color(), UiConfig::ODD_STATE_COLOR);
    EXPECT_EQ(calls.load(), 3);
    int replots = 0;
    QObject::connect(graph, &QCustomPlot::beforeReplot, graph, [&replots] { ++replots; });
    table->setCurrentCell(2, 0);
    EXPECT_EQ(replots, 0);
    window.findChild<QCheckBox *>(QStringLiteral("selectedCurveOnly"))->setChecked(true);
    EXPECT_EQ(replots, 1);
    table->setCurrentCell(1, 0);
    EXPECT_EQ(replots, 2);
    EXPECT_EQ(visibleGraphs(*graph), 6);
    EXPECT_EQ(calls.load(), 3);

    gap->setValue(8.0);
    ASSERT_TRUE(waitForCalculation(window));
    EXPECT_TRUE(window.statusBar()->currentMessage().contains(QStringLiteral("Неразрешённые группы")));
    EXPECT_EQ(table->item(1, SPLITTING_COLUMN)->text(), QStringLiteral("группа"));
    EXPECT_GT(table->rowCount(), 0);

    window.findChild<QDoubleSpinBox *>(QStringLiteral("rightDepth"))->setValue(2.0);
    ASSERT_TRUE(waitForCalculation(window));
    EXPECT_EQ(table->item(0, PARITY_COLUMN)->text(), QStringLiteral("—"));
    EXPECT_EQ(graph->graph(1)->pen().color(), UiConfig::UNKNOWN_PARITY_COLOR);
    EXPECT_TRUE(window.statusBar()->currentMessage().contains(QStringLiteral("Расчёт завершён")));

    gap->setValue(0.0);
    ASSERT_TRUE(waitForCalculation(window));
    EXPECT_TRUE(window.statusBar()->currentMessage().contains(QStringLiteral("Расчёт завершён")));
}

TEST(MainWindowTest, LinksWellParametersInBothDirectionsWithoutExtraSolves) {
    std::atomic_int calls = 0;
    MainWindow window(availableSystems(), OPTIONS, nullptr, [&](const auto &problem, const auto &options) {
        ++calls;
        return solve(problem, options);
    });
    auto *systems = window.findChild<QComboBox *>(QStringLiteral("systemSelector"));
    auto *units = window.findChild<QComboBox *>(QStringLiteral("unitSelector"));
    auto *link = window.findChild<QCheckBox *>(QStringLiteral("linkWellParameters"));
    auto *table = window.findChild<QTableWidget *>();
    const auto field = [&window](const char *key) {
        return window.findChild<QDoubleSpinBox *>(QString::fromLatin1(key));
    };
    ASSERT_TRUE(waitForCalculation(window));
    ASSERT_NE(link, nullptr);
    EXPECT_TRUE(link->isHidden());

    systems->setCurrentIndex(1);
    ASSERT_TRUE(waitForCalculation(window));
    EXPECT_FALSE(link->isHidden());
    EXPECT_FALSE(link->isChecked());
    field("rightDepth")->setValue(2.0);
    field("rightWidth")->setValue(1.2);
    field("gap")->setValue(1.5);
    ASSERT_TRUE(waitForCalculation(window));
    ASSERT_EQ(calls.load(), 3);
    EXPECT_DOUBLE_EQ(field("leftDepth")->value(), 1.0);
    EXPECT_DOUBLE_EQ(field("leftWidth")->value(), 1.0);
    ASSERT_GT(table->rowCount(), 0);
    EXPECT_EQ(table->item(0, PARITY_COLUMN)->text(), QStringLiteral("—"));

    link->setChecked(true);
    EXPECT_DOUBLE_EQ(field("rightDepth")->value(), 1.0);
    EXPECT_DOUBLE_EQ(field("rightWidth")->value(), 1.0);
    EXPECT_DOUBLE_EQ(field("gap")->value(), 1.5);
    ASSERT_TRUE(waitForCalculation(window));
    EXPECT_EQ(calls.load(), 4);
    ASSERT_GT(table->rowCount(), 0);
    EXPECT_EQ(table->item(0, PARITY_COLUMN)->text(), QStringLiteral("чётное"));

    field("rightDepth")->setValue(2.0);
    EXPECT_DOUBLE_EQ(field("leftDepth")->value(), 2.0);
    ASSERT_TRUE(waitForCalculation(window));
    EXPECT_EQ(calls.load(), 5);

    constexpr double offGridWidth = 1.2345;
    field("leftWidth")->setValue(offGridWidth);
    EXPECT_DOUBLE_EQ(field("rightWidth")->value(), offGridWidth);
    ASSERT_TRUE(waitForCalculation(window));
    EXPECT_EQ(calls.load(), 6);

    auto *leftSlider = window.findChild<QSlider *>(QStringLiteral("leftWidthSlider"));
    auto *rightSlider = window.findChild<QSlider *>(QStringLiteral("rightWidthSlider"));
    const int initialPosition = rightSlider->value();
    rightSlider->setSliderDown(true);
    rightSlider->setSliderPosition(initialPosition + 3);
    EXPECT_EQ(leftSlider->value(), rightSlider->sliderPosition());
    EXPECT_DOUBLE_EQ(field("leftWidth")->value(), field("rightWidth")->value());
    EXPECT_NE(field("rightWidth")->value(), offGridWidth);
    rightSlider->setSliderPosition(initialPosition);
    rightSlider->setSliderDown(false);
    QApplication::processEvents();
    EXPECT_DOUBLE_EQ(field("leftWidth")->value(), offGridWidth);
    EXPECT_DOUBLE_EQ(field("rightWidth")->value(), offGridWidth);
    EXPECT_EQ(calls.load(), 6);

    rightSlider->setSliderDown(true);
    rightSlider->setSliderPosition(initialPosition + 5);
    QApplication::processEvents();
    EXPECT_EQ(calls.load(), 6);
    rightSlider->setSliderDown(false);
    ASSERT_TRUE(waitForCalculation(window));
    EXPECT_EQ(calls.load(), 7);
    EXPECT_DOUBLE_EQ(field("leftWidth")->value(), field("rightWidth")->value());

    units->setCurrentIndex(3);
    EXPECT_TRUE(link->isChecked());
    EXPECT_DOUBLE_EQ(field("leftWidth")->value(), field("rightWidth")->value());
    units->setCurrentIndex(0);
    systems->setCurrentIndex(0);
    EXPECT_TRUE(link->isHidden());
    systems->setCurrentIndex(1);
    EXPECT_TRUE(link->isChecked());
    EXPECT_EQ(calls.load(), 7);

    link->setChecked(false);
    field("rightDepth")->setValue(3.0);
    EXPECT_DOUBLE_EQ(field("leftDepth")->value(), 2.0);
    ASSERT_TRUE(waitForCalculation(window));
    EXPECT_EQ(calls.load(), 8);
    ASSERT_GT(table->rowCount(), 0);
    EXPECT_EQ(table->item(0, PARITY_COLUMN)->text(), QStringLiteral("—"));
}

TEST(MainWindowTest, ShowsLongTailAndSamplesNarrowWellsAcrossWideGap) {
    MainWindow window(availableSystems(), OPTIONS);
    auto *graph = window.findChild<QCustomPlot *>();
    window.findChild<QDoubleSpinBox *>(QStringLiteral("depth"))->setValue(UiConfig::MIN_DEPTH_EV);
    window.findChild<QDoubleSpinBox *>(QStringLiteral("halfWidth"))->setValue(0.01);
    ASSERT_TRUE(waitForCalculation(window));
    EXPECT_GT(graph->xAxis->range().upper, 100.0);
    EXPECT_GT(graph->graphCount(), 2);

    WellPlot wide;
    const auto problem = makeDoubleWellProblem({50.0, 0.03, 50.0, 0.03, 1000.0}, NANO, ELECTRON_MASS);
    const auto spectrum = solve(problem, OPTIONS);
    ASSERT_FALSE(spectrum.states.empty());
    wide.display(preparePlot({problem, spectrum}), NANO);
    const auto *widelySpaced = wide.findChild<QCustomPlot *>();
    const auto points = widelySpaced->graph(0)->data();
    const auto walls = problem.profile().GetJumpBoards();
    ASSERT_EQ(walls.size(), 4u);
    EXPECT_GT(std::count_if(points->constBegin(), points->constEnd(), [&](const auto &point) {
        return walls[0] < point.key && point.key < walls[1];
    }), 3);
    EXPECT_GT(std::count_if(points->constBegin(), points->constEnd(), [&](const auto &point) {
        return walls[2] < point.key && point.key < walls[3];
    }), 3);
}

int main(int argc, char **argv) {
    testing::InitGoogleTest(&argc, argv);
    QApplication app(argc, argv);
    return RUN_ALL_TESTS();
}
