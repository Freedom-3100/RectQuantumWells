#ifndef RECTQUANTUMWELLS_WELLPLOT_HPP
#define RECTQUANTUMWELLS_WELLPLOT_HPP

#include <QWidget>
#include <optional>
#include <vector>

#include "Tools.hpp"

class QCPGraph;
class QCustomPlot;
struct PlotData;

class WellPlot final : public QWidget {
public:
    explicit WellPlot(QWidget *parent = nullptr);

    void display(const PlotData &data, Constants::UnitSystem units,
                 bool selectedOnly = false, int selectedRow = -1);
    void setUnits(Constants::UnitSystem units);
    void showCurves(bool selectedOnly, int selectedRow);
    void clear();

private:
    void setAxisUnits(Constants::UnitSystem units);
    void applyCurveVisibility();

    QCustomPlot *m_plot;
    std::vector<QCPGraph *> m_curves;
    QCPGraph *m_curveLegend = nullptr;
    Constants::UnitSystem m_units = Constants::UnitSystem::Nano;
    std::optional<int> m_selectedCurve;
};

#endif
