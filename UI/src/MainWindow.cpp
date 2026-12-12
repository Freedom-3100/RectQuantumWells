#include "MainWindow.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QLabel>
#include <QSignalBlocker>
#include <QSplitter>
#include <QStatusBar>
#include <QVBoxLayout>
#include <algorithm>
#include <stdexcept>

#include "LevelsTable.hpp"
#include "ParametersPanel.hpp"
#include "PlotData.hpp"
#include "UiConfig.hpp"
#include "WellPlot.hpp"

namespace {
    QString spectrumStatus(SpectrumStatus status) {
        switch (status) {
            case SpectrumStatus::Complete: return QStringLiteral("Расчёт завершён");
            case SpectrumStatus::CompletenessUnverified: return QStringLiteral("Полнота спектра не подтверждена");
            case SpectrumStatus::Partial: return QStringLiteral("Спектр рассчитан частично");
            case SpectrumStatus::InvalidOptions: return QStringLiteral("Некорректные настройки решателя");
            case SpectrumStatus::UnsupportedProfile: return QStringLiteral("Профиль не поддерживается решателем");
            case SpectrumStatus::NumericalLimit: return QStringLiteral("Достигнут численный предел");
        }
        return {};
    }

    ParameterValues defaultValues(const std::vector<ParameterSpec> &specs) {
        ParameterValues result;
        for (const auto &spec: specs) {
            if (spec.key.isEmpty() || result.contains(spec.key) ||
                !std::isfinite(spec.maximum - spec.minimum) || spec.minimum >= spec.maximum ||
                !std::isfinite(spec.defaultValue) || spec.defaultValue < spec.minimum ||
                spec.defaultValue > spec.maximum || !std::isfinite(spec.step) || spec.step <= 0.0) {
                throw std::invalid_argument("Invalid input specification: " + spec.key.toStdString());
            }
            result.insert(spec.key, spec.defaultValue);
        }
        return result;
    }
}

MainWindow::MainWindow(std::vector<std::shared_ptr<const SystemDescriptor>> systems, SolveOptions options,
                       QWidget *parent, Solver solver)
    : QMainWindow(parent),
      m_systems(std::move(systems)),
      m_options(options),
      m_solver(std::move(solver)),
      m_systemSelector(new QComboBox(this)),
      m_unitSystemSelector(new QComboBox(this)),
      m_linkParameters(new QCheckBox(QStringLiteral("Связать параметры ям"), this)),
      m_parametersPanel(new ParametersPanel(this)),
      m_levelsTable(new LevelsTable(this)),
      m_selectedCurveOnly(new QCheckBox(QStringLiteral("Показывать только выбранную ψ"), this)),
      m_plot(new WellPlot(this)) {
    if (m_systems.empty() || !m_solver) {
        throw std::invalid_argument("The window requires at least one system and a solver");
    }

    setWindowTitle(QStringLiteral("Прямоугольные квантовые ямы"));
    resize(UiConfig::WINDOW_WIDTH, UiConfig::WINDOW_HEIGHT);

    m_systemSelector->setObjectName(QStringLiteral("systemSelector"));
    m_unitSystemSelector->setObjectName(QStringLiteral("unitSelector"));
    m_linkParameters->setObjectName(QStringLiteral("linkWellParameters"));
    m_linkParameters->setToolTip(QStringLiteral("При включении глубина и ширина правой ямы принимают значения левой"));
    m_selectedCurveOnly->setObjectName(QStringLiteral("selectedCurveOnly"));
    for (const auto &system: m_systems) {
        if (!system) {
            throw std::invalid_argument("Null system descriptor");
        }
        m_systemSelector->addItem(system->displayName());
        auto specs = system->parameters();
        auto values = defaultValues(specs);
        m_systemStates.push_back({.specs = std::move(specs), .links = system->parameterLinks(),
                                  .canonicalValues = std::move(values)});
    }
    for (const auto &option: m_unitSystems) {
        m_unitSystemSelector->addItem(option.labels.displayName);
    }

    auto *sidePanel = new QWidget;
    auto *sideLayout = new QVBoxLayout(sidePanel);
    sideLayout->addWidget(new QLabel(QStringLiteral("Система")));
    sideLayout->addWidget(m_systemSelector);
    sideLayout->addWidget(new QLabel(QStringLiteral("Система единиц")));
    sideLayout->addWidget(m_unitSystemSelector);
    sideLayout->addWidget(m_linkParameters);
    sideLayout->addWidget(m_parametersPanel);
    sideLayout->addWidget(new QLabel(QStringLiteral("Уровни энергии")));
    sideLayout->addWidget(m_levelsTable, 1);
    sideLayout->addWidget(m_selectedCurveOnly);

    auto *splitter = new QSplitter(Qt::Horizontal);
    splitter->addWidget(sidePanel);
    splitter->addWidget(m_plot);
    splitter->setStretchFactor(1, 1);
    splitter->setSizes({UiConfig::SIDE_PANEL_WIDTH, UiConfig::WINDOW_WIDTH - UiConfig::SIDE_PANEL_WIDTH});
    setCentralWidget(splitter);

    connect(m_systemSelector, &QComboBox::currentIndexChanged, this, &MainWindow::selectSystem);
    connect(m_unitSystemSelector, &QComboBox::currentIndexChanged, this, &MainWindow::selectUnitSystem);
    connect(m_linkParameters, &QCheckBox::toggled, this, &MainWindow::setParametersLinked);
    connect(m_parametersPanel, &ParametersPanel::parameterPreviewed, this, &MainWindow::previewParameter);
    connect(m_parametersPanel, &ParametersPanel::parameterChanged, this, &MainWindow::updateParameter);
    connect(m_parametersPanel, &ParametersPanel::sliderDraggingChanged, this, &MainWindow::setSliderDragging);
    connect(m_selectedCurveOnly, &QCheckBox::toggled, this, &MainWindow::updateCurveVisibility);
    connect(m_levelsTable, &QTableWidget::currentCellChanged, this, [this](int row) {
        m_systemStates.at(static_cast<std::size_t>(m_activeSystem)).selectedRow = row;
        updateCurveVisibility();
    });

    m_requestTimer.setSingleShot(true);
    connect(&m_requestTimer, &QTimer::timeout, this, &MainWindow::processPendingCalculation);
    m_worker.setMaxThreadCount(1);
    selectSystem(m_systemSelector->currentIndex());
}

MainWindow::~MainWindow() {
    m_requestTimer.stop();
    // A worker can still post its completion to this QObject. Wait before destroying it.
    m_worker.waitForDone();
}

void MainWindow::selectSystem(int index) {
    if (index < 0 || static_cast<std::size_t>(index) >= m_systemStates.size()) {
        return;
    }
    m_activeSystem = index;
    m_sliderDragging = false;
    m_requestTimer.stop();
    const auto &state = m_systemStates[index];
    {
        const QSignalBlocker blocker(m_linkParameters);
        m_linkParameters->setVisible(!state.links.empty());
        m_linkParameters->setChecked(state.parametersLinked);
    }
    m_parametersPanel->setParameters(state.specs, state.canonicalValues, m_activeUnitSystem);
    render();
    if (state.completedRevision != state.revision) {
        m_requestTimer.start(0);
    }
}

void MainWindow::selectUnitSystem(int index) {
    if (index < 0 || static_cast<std::size_t>(index) >= m_unitSystems.size()) {
        return;
    }
    m_activeUnitSystem = m_unitSystems[index].system;
    if (m_sliderDragging) {
        setSliderDragging(false);
    }
    const auto &state = m_systemStates.at(static_cast<std::size_t>(m_activeSystem));
    m_parametersPanel->setParameters(state.specs, state.canonicalValues, m_activeUnitSystem);
    if (m_displayedRevision != state.completedRevision) {
        render();
    } else if (state.calculation.solved) {
        const QSignalBlocker tableBlocker(m_levelsTable);
        m_levelsTable->display(*state.calculation.solved, m_activeUnitSystem);
    }
    m_plot->setUnits(m_activeUnitSystem);
}

QString MainWindow::SystemState::linkedKey(const QString &key) const {
    if (parametersLinked) {
        for (const auto &link: links) {
            if (link.primaryKey == key) {
                return link.secondaryKey;
            }
            if (link.secondaryKey == key) {
                return link.primaryKey;
            }
        }
    }
    return {};
}

void MainWindow::setParametersLinked(bool linked) {
    auto &state = m_systemStates.at(static_cast<std::size_t>(m_activeSystem));
    state.parametersLinked = linked && !state.links.empty();
    if (!state.parametersLinked) {
        return;
    }

    bool changed = false;
    for (const auto &link: state.links) {
        const double primary = state.canonicalValues.value(link.primaryKey);
        double &secondary = state.canonicalValues[link.secondaryKey];
        if (secondary != primary) {
            secondary = primary;
            changed = true;
        }
        m_parametersPanel->setParameterValue(link.primaryKey, primary);
        m_parametersPanel->setParameterValue(link.secondaryKey, primary);
    }
    if (changed) {
        requestCalculation();
    }
}

void MainWindow::previewParameter(const QString &key, double canonicalValue) {
    const auto &state = m_systemStates.at(static_cast<std::size_t>(m_activeSystem));
    const QString linkedKey = state.linkedKey(key);
    if (!linkedKey.isEmpty()) {
        m_parametersPanel->setParameterValue(linkedKey, canonicalValue);
    }
}

void MainWindow::updateParameter(const QString &key, double canonicalValue) {
    auto &state = m_systemStates.at(static_cast<std::size_t>(m_activeSystem));
    auto it = state.canonicalValues.find(key);
    if (it == state.canonicalValues.end() || it.value() == canonicalValue) {
        return;
    }
    it.value() = canonicalValue;
    const QString linkedKey = state.linkedKey(key);
    if (!linkedKey.isEmpty()) {
        state.canonicalValues[linkedKey] = canonicalValue;
        m_parametersPanel->setParameterValue(key, canonicalValue);
        m_parametersPanel->setParameterValue(linkedKey, canonicalValue);
    }
    requestCalculation();
}

void MainWindow::requestCalculation() {
    auto &state = m_systemStates.at(static_cast<std::size_t>(m_activeSystem));
    ++state.revision;
    showPendingStatus();
    if (!m_sliderDragging) {
        m_requestTimer.start(UiConfig::INPUT_SETTLE_MS);
    }
}

void MainWindow::setSliderDragging(bool dragging) {
    m_sliderDragging = dragging;
    if (dragging) {
        m_requestTimer.stop();
    } else {
        // A drag can return to its starting slider position without committing.
        const auto &values = m_systemStates.at(static_cast<std::size_t>(m_activeSystem)).canonicalValues;
        for (auto it = values.cbegin(); it != values.cend(); ++it) {
            m_parametersPanel->setParameterValue(it.key(), it.value());
        }
        m_requestTimer.start(0);
    }
}

void MainWindow::processPendingCalculation() {
    if (m_sliderDragging) {
        return;
    }
    const auto &state = m_systemStates.at(static_cast<std::size_t>(m_activeSystem));
    if (state.completedRevision == state.revision) {
        if (m_displayedRevision != state.completedRevision) {
            render();
        }
        return;
    }
    if (m_workerBusy) {
        return;
    }
    m_workerBusy = true;
    m_worker.start([this, index = m_activeSystem, revision = state.revision, values = state.canonicalValues,
                    descriptor = m_systems[m_activeSystem], options = m_options] {
        Calculation calculation;
        std::optional<QuantumProblem> problem;
        try {
            problem = descriptor->makeProblem(values);
        } catch (const std::exception &error) {
            calculation.error = QStringLiteral("Ошибка ввода. ") + QString::fromUtf8(error.what());
        }
        if (problem) {
            try {
                auto result = m_solver(*problem, options);
                calculation.solved.emplace(SolvedProblem{std::move(*problem), std::move(result)});
            } catch (const std::exception &error) {
                calculation.error = QStringLiteral("Ошибка расчёта. ") + QString::fromUtf8(error.what());
            }
        }
        if (calculation.solved) {
            try {
                calculation.plot = std::make_shared<const PlotData>(preparePlot(*calculation.solved));
            } catch (const std::exception &error) {
                calculation.plotError = QString::fromUtf8(error.what());
            }
        }
        QMetaObject::invokeMethod(this, [this, index, revision, calculation = std::move(calculation)]() mutable {
            acceptCalculation(index, revision, std::move(calculation));
        }, Qt::QueuedConnection);
    });
}

void MainWindow::acceptCalculation(int index, std::size_t revision, Calculation calculation) {
    m_workerBusy = false;
    auto &state = m_systemStates.at(static_cast<std::size_t>(index));
    if (revision == state.revision) {
        state.completedRevision = revision;
        state.calculation = std::move(calculation);
    }
    if (!m_requestTimer.isActive()) {
        processPendingCalculation();
    }
}

void MainWindow::render() {
    const auto &state = m_systemStates.at(static_cast<std::size_t>(m_activeSystem));
    const auto &calculation = state.calculation;
    m_displayedRevision = state.completedRevision;
    const QSignalBlocker tableBlocker(m_levelsTable);
    if (!calculation.solved) {
        m_levelsTable->setRowCount(0);
        m_plot->clear();
        if (state.completedRevision == state.revision) {
            showStatus(calculation.error, true);
        } else {
            showPendingStatus();
        }
        return;
    }

    const auto &solved = *calculation.solved;
    const auto &result = solved.result;
    m_levelsTable->display(solved, m_activeUnitSystem);
    if (m_levelsTable->rowCount() > 0) {
        m_levelsTable->setCurrentCell(std::clamp(state.selectedRow, 0, m_levelsTable->rowCount() - 1), 0);
    }

    QString message = spectrumStatus(result.status) + QStringLiteral(". Уровни %1").arg(result.states.size());
    if (!result.unresolvedEnergyGroups.empty()) {
        message += QStringLiteral(" · Неразрешённые группы %1").arg(result.unresolvedEnergyGroups.size());
    }
    if (!result.rootFailures.empty()) {
        message += QStringLiteral(" · Ошибки поиска %1").arg(result.rootFailures.size());
    }
    QString details = QString::fromStdString(result.diagnostic);
    bool warning = result.status != SpectrumStatus::Complete;
    if (calculation.plot) {
        m_plot->display(*calculation.plot, m_activeUnitSystem,
                        m_selectedCurveOnly->isChecked(), m_levelsTable->currentRow());
        const auto unavailable = calculation.plot->unavailableCurves;
        if (unavailable > 0) {
            message += QStringLiteral(" · Кривые недоступны %1").arg(unavailable);
            warning = true;
        }
    } else {
        m_plot->clear();
        message += QStringLiteral(" · Ошибка подготовки графика");
        details += QStringLiteral("\n") + calculation.plotError;
        warning = true;
    }
    if (state.completedRevision == state.revision) {
        showStatus(message, warning, details);
    } else {
        showPendingStatus();
    }
}

void MainWindow::showPendingStatus() {
    const auto &state = m_systemStates.at(static_cast<std::size_t>(m_activeSystem));
    showStatus(state.calculation.solved ? QStringLiteral("Расчёт… Показан предыдущий результат")
                                        : QStringLiteral("Расчёт…"));
}

void MainWindow::updateCurveVisibility() {
    m_plot->showCurves(m_selectedCurveOnly->isChecked(), m_levelsTable->currentRow());
}

void MainWindow::showStatus(const QString &message, bool warning, const QString &details) {
    const QString style = warning ? QStringLiteral("color: %1").arg(UiConfig::ERROR_TEXT_COLOR.name()) : QString{};
    if (statusBar()->styleSheet() != style) {
        statusBar()->setStyleSheet(style);
    }
    statusBar()->showMessage(message);
    statusBar()->setToolTip(details.isEmpty() ? message : message + QStringLiteral("\n") + details);
}
