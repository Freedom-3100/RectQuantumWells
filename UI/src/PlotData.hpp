#ifndef RECTQUANTUMWELLS_PLOTDATA_HPP
#define RECTQUANTUMWELLS_PLOTDATA_HPP

#include "SolvedProblem.hpp"
#include "qcustomplot.h"

struct PlotLevel {
    QSharedPointer<QCPGraphDataContainer> energy;
    QSharedPointer<QCPGraphDataContainer> curve;
    std::optional<Parity> parity;
};

struct PlotData {
    QCPRange xRange;
    QCPRange yRange;
    QSharedPointer<QCPGraphDataContainer> potential;
    std::vector<PlotLevel> levels;
    std::size_t unavailableCurves = 0;
};

/// Builds canonical coordinates and data containers without touching any widgets.
[[nodiscard]] PlotData preparePlot(const SolvedProblem &solved);

#endif
