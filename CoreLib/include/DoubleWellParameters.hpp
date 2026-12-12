#ifndef RECTQUANTUMWELLS_DOUBLEWELLPARAMETERS_HPP
#define RECTQUANTUMWELLS_DOUBLEWELLPARAMETERS_HPP

#include "QuantumProblem.hpp"

/// Depths are positive. The widths are full widths and gap is the distance between inner walls.
struct DoubleWellParameters {
    double leftDepth;
    double leftWidth;
    double rightDepth;
    double rightWidth;
    double gap;
};

[[nodiscard]] QuantumProblem makeDoubleWellProblem(const DoubleWellParameters &parameters,
                                                   Constants::UnitSystem inputUnits, double effectiveMassRatio);

#endif // RECTQUANTUMWELLS_DOUBLEWELLPARAMETERS_HPP
