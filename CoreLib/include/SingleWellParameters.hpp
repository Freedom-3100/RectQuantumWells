#ifndef RECTQUANTUMWELLS_SINGLEWELLPARAMETERS_HPP
#define RECTQUANTUMWELLS_SINGLEWELLPARAMETERS_HPP

#include "QuantumProblem.hpp"

/// Depth below zero and half the width of a rectangular well centered at zero.
struct SingleWellParameters {
    double depth;
    double halfWidth;
};

/// Builds the profile in the units supplied by the caller.
[[nodiscard]] PotentialProfile makeSingleWellProfile(const SingleWellParameters &parameters);

[[nodiscard]] QuantumProblem makeSingleWellProblem(const SingleWellParameters &parameters,
                                                   Constants::UnitSystem unitSystem,
                                                   double effectiveMassRatio);

#endif // RECTQUANTUMWELLS_SINGLEWELLPARAMETERS_HPP
