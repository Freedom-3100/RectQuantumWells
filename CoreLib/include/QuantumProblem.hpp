#ifndef RECTQUANTUMWELLS_QUANTUMPROBLEM_HPP
#define RECTQUANTUMWELLS_QUANTUMPROBLEM_HPP

#include "Entity/PotentialProfile.hpp"
#include "Tools.hpp"

/// One-dimensional potential with a constant effective mass.
class QuantumProblem {
public:
    /// The profile uses unitSystem. The mass is a ratio to the electron mass.
    QuantumProblem(PotentialProfile profile, Constants::UnitSystem unitSystem, double effectiveMassRatio);

    [[nodiscard]] const PotentialProfile &profile() const { return m_profile; }
    [[nodiscard]] Constants::UnitSystem unitSystem() const { return m_unitSystem; }
    [[nodiscard]] double effectiveMassRatio() const { return m_effectiveMassRatio; }

private:
    PotentialProfile m_profile;
    Constants::UnitSystem m_unitSystem;
    double m_effectiveMassRatio;
};

#endif // RECTQUANTUMWELLS_QUANTUMPROBLEM_HPP
