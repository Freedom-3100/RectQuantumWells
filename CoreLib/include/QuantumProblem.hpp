#ifndef RECTQUANTUMWELLS_QUANTUMPROBLEM_HPP
#define RECTQUANTUMWELLS_QUANTUMPROBLEM_HPP

#include "Entity/PotentialProfile.hpp"
#include "Tools.hpp"

struct DoubleWellParameters;

/// One-dimensional potential with a constant effective mass.
class QuantumProblem {
public:
    /// Maximum estimated rounding errors in constructing and converting the supplied profile to nm and eV.
    struct ProfileConversionError {
        double lengthAbsNm{};
        double potentialAbsEv{};
    };

    /// The profile has coordinates in nm and potentials in eV.
    QuantumProblem(PotentialProfile profileEvNm, double effectiveMassRatio);
    /// Imports a profile in inputUnits. The mass is a ratio to the electron mass.
    QuantumProblem(PotentialProfile profile, Constants::UnitSystem inputUnits, double effectiveMassRatio);

    /// Coordinates are in nm and potentials in eV.
    [[nodiscard]] const PotentialProfile &profile() const { return m_profile; }
    [[nodiscard]] double effectiveMassRatio() const { return m_effectiveMassRatio; }
    [[nodiscard]] ProfileConversionError profileConversionError() const { return m_profileConversionError; }

private:
    friend QuantumProblem makeDoubleWellProblem(const DoubleWellParameters &, Constants::UnitSystem, double);

    PotentialProfile m_profile;
    double m_effectiveMassRatio;
    ProfileConversionError m_profileConversionError;
};

#endif // RECTQUANTUMWELLS_QUANTUMPROBLEM_HPP
