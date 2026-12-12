#include "WellPlot.hpp"

#include <QVBoxLayout>
#include <numeric>
#include <set>

#include "PlotData.hpp"
#include "UiConfig.hpp"
#include "UnitLabels.hpp"
#include "qcustomplot.h"

namespace {
    // Keep coordinates in nm/eV. Choose readable ticks in the display units,
    // then map their positions to the same coordinates as the graph data.
    class DisplayUnitTicker final : public QCPAxisTicker {
    public:
        explicit DisplayUnitTicker(double scale) : m_scale(scale) {}

        void generate(const QCPRange &range, const QLocale &locale, QChar format, int precision,
                      QVector<double> &ticks, QVector<double> *subTicks, QVector<QString> *labels) override {
            const QCPRange displayRange{range.lower * m_scale, range.upper * m_scale};
            QCPAxisTicker::generate(displayRange, locale, format, precision, ticks, subTicks, labels);
            for (double &tick: ticks) {
                tick /= m_scale;
            }
            if (subTicks) {
                for (double &tick: *subTicks) {
                    tick /= m_scale;
                }
            }
        }

    private:
        const double m_scale;
    };

    QColor stateColor(std::optional<Parity> parity) {
        if (!parity) {
            return UiConfig::UNKNOWN_PARITY_COLOR;
        }
        return *parity == Parity::Even ? UiConfig::EVEN_STATE_COLOR : UiConfig::ODD_STATE_COLOR;
    }

    QString levelLabel(std::optional<Parity> parity) {
        if (!parity) {
            return QStringLiteral("Уровни без чётности");
        }
        return *parity == Parity::Even ? QStringLiteral("Чётные уровни") : QStringLiteral("Нечётные уровни");
    }

    QPen levelPen(std::optional<Parity> parity) {
        QPen pen(stateColor(parity), UiConfig::LEVEL_LINE_WIDTH, Qt::DashLine);
        if (parity == Parity::Odd) {
            // Offset the dashes so coincident levels can show both colors.
            const auto pattern = pen.dashPattern();
            const double period = std::accumulate(pattern.cbegin(), pattern.cend(), 0.0);
            pen.setDashOffset(period / 2.0);
        }
        return pen;
    }

    QCPGraph *addGraph(QCustomPlot &plot, const QSharedPointer<QCPGraphDataContainer> &data,
                       const QString &name, const QPen &pen, bool showInLegend) {
        auto *graph = plot.addGraph();
        graph->setData(data);
        graph->setPen(pen);
        graph->setName(name);
        if (showInLegend) {
            graph->addToLegend();
        }
        return graph;
    }
}

WellPlot::WellPlot(QWidget *parent)
    : QWidget(parent), m_plot(new QCustomPlot(this)) {
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_plot);

    m_plot->setInteractions(QCP::iRangeDrag | QCP::iRangeZoom);
    m_plot->setNoAntialiasingOnDrag(true);
    m_plot->setAutoAddPlottableToLegend(false);
    m_plot->legend->setVisible(true);
    for (auto *axis: {m_plot->xAxis, m_plot->yAxis}) {
        axis->setNumberFormat(QStringLiteral("gb"));
        axis->setNumberPrecision(UiConfig::AXIS_NUMBER_PRECISION);
    }
    setAxisUnits(m_units);
}

void WellPlot::clear() {
    m_curves.clear();
    m_curveLegend = nullptr;
    m_plot->clearGraphs();
    m_plot->replot();
}

void WellPlot::display(const PlotData &data, Constants::UnitSystem units,
                       bool selectedOnly, int selectedRow) {
    m_curveLegend = nullptr;
    m_plot->clearGraphs();

    addGraph(*m_plot, data.potential, QStringLiteral("Потенциал V(x)"),
             QPen(UiConfig::POTENTIAL_COLOR, UiConfig::POTENTIAL_LINE_WIDTH), true);

    std::set<std::optional<Parity>> legendParities;
    for (const auto &level: data.levels) {
        if (level.energy) {
            const bool showInLegend = legendParities.insert(level.parity).second;
            addGraph(*m_plot, level.energy, levelLabel(level.parity), levelPen(level.parity), showInLegend);
        }
    }

    m_curves.assign(data.levels.size(), nullptr);
    for (std::size_t i = 0; i < data.levels.size(); ++i) {
        const auto &level = data.levels[i];
        if (level.curve) {
            m_curves[i] = addGraph(*m_plot, level.curve, QStringLiteral("Масштабированная ψ(x)"),
                                   QPen(stateColor(level.parity), UiConfig::PSI_LINE_WIDTH), false);
        }
    }

    if (m_units != units) {
        setAxisUnits(units);
    }
    m_plot->xAxis->setRange(data.xRange);
    m_plot->yAxis->setRange(data.yRange);
    m_selectedCurve = selectedOnly ? std::optional{selectedRow} : std::nullopt;
    applyCurveVisibility();
    m_plot->replot(QCustomPlot::rpQueuedRefresh);
}

void WellPlot::setUnits(Constants::UnitSystem units) {
    if (m_units != units) {
        setAxisUnits(units);
        m_plot->replot();
    }
}

void WellPlot::setAxisUnits(Constants::UnitSystem units) {
    m_units = units;
    const auto labels = unitLabels(units);
    m_plot->xAxis->setLabel(QStringLiteral("x, ") + labels.length);
    m_plot->yAxis->setLabel(QStringLiteral("V(x), E, ") + labels.energy);
    m_plot->xAxis->setTicker(QSharedPointer<DisplayUnitTicker>::create(Constants::Convert::lengthFromNano(1.0, units)));
    m_plot->yAxis->setTicker(QSharedPointer<DisplayUnitTicker>::create(Constants::Convert::energyFromNano(1.0, units)));
}

void WellPlot::showCurves(bool selectedOnly, int selectedRow) {
    const std::optional<int> requested = selectedOnly ? std::optional{selectedRow} : std::nullopt;
    if (m_selectedCurve == requested) {
        return;
    }
    m_selectedCurve = requested;
    applyCurveVisibility();
    m_plot->replot();
}

void WellPlot::applyCurveVisibility() {
    if (m_curveLegend) {
        m_curveLegend->removeFromLegend();
        m_curveLegend = nullptr;
    }
    for (std::size_t i = 0; i < m_curves.size(); ++i) {
        if (auto *curve = m_curves[i]) {
            const bool visible = !m_selectedCurve ||
                                 (*m_selectedCurve >= 0 && i == static_cast<std::size_t>(*m_selectedCurve));
            curve->setVisible(visible);
            if (visible && !m_curveLegend) {
                curve->addToLegend();
                m_curveLegend = curve;
            }
        }
    }
}
