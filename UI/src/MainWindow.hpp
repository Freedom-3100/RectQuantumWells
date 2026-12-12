#ifndef RECTQUANTUMWELLS_MAINWINDOW_HPP
#define RECTQUANTUMWELLS_MAINWINDOW_HPP

#include <QMainWindow>
#include <QThreadPool>
#include <QTimer>
#include <functional>
#include <memory>
#include <optional>

#include "SolvedProblem.hpp"
#include "SpectrumSolver.hpp"
#include "SystemDescriptor.hpp"
#include "UnitLabels.hpp"

class QCheckBox;
class QComboBox;
class LevelsTable;
class ParametersPanel;
class WellPlot;
struct PlotData;

class MainWindow final : public QMainWindow {
    Q_OBJECT

public:
    using Solver = std::function<SpectrumResult(const QuantumProblem &, const SolveOptions &)>;

    explicit MainWindow(std::vector<std::shared_ptr<const SystemDescriptor>> systems, SolveOptions options,
                        QWidget *parent = nullptr, Solver solver = solve);
    ~MainWindow() override;

private:
    struct Calculation {
        std::optional<SolvedProblem> solved;
        std::shared_ptr<const PlotData> plot;
        QString error;
        QString plotError;
    };

    struct SystemState {
        std::vector<ParameterSpec> specs;
        std::vector<ParameterLink> links;
        ParameterValues canonicalValues;
        Calculation calculation;
        std::size_t revision = 0;
        std::optional<std::size_t> completedRevision;
        int selectedRow = 0;
        bool parametersLinked = false;

        [[nodiscard]] QString linkedKey(const QString &key) const;
    };

    void selectSystem(int index);
    void selectUnitSystem(int index);
    void setParametersLinked(bool linked);
    void previewParameter(const QString &key, double canonicalValue);
    void updateParameter(const QString &key, double canonicalValue);
    void requestCalculation();
    void setSliderDragging(bool dragging);
    void processPendingCalculation();
    void acceptCalculation(int systemIndex, std::size_t revision, Calculation calculation);
    void render();
    void showPendingStatus();
    void updateCurveVisibility();
    void showStatus(const QString &message, bool warning = false, const QString &details = {});

    std::vector<std::shared_ptr<const SystemDescriptor>> m_systems;
    std::vector<SystemState> m_systemStates;
    const SolveOptions m_options;
    const Solver m_solver;
    const std::vector<UnitSystemOption> m_unitSystems = availableUnitSystems();
    Constants::UnitSystem m_activeUnitSystem = Constants::UnitSystem::Nano;
    int m_activeSystem = -1;
    std::optional<std::size_t> m_displayedRevision;
    bool m_sliderDragging = false;
    bool m_workerBusy = false;
    QTimer m_requestTimer;
    QThreadPool m_worker;

    QComboBox *m_systemSelector;
    QComboBox *m_unitSystemSelector;
    QCheckBox *m_linkParameters;
    ParametersPanel *m_parametersPanel;
    LevelsTable *m_levelsTable;
    QCheckBox *m_selectedCurveOnly;
    WellPlot *m_plot;
};

#endif
