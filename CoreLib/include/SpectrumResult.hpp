#ifndef RECTQUANTUMWELLS_SPECTRUMRESULT_HPP
#define RECTQUANTUMWELLS_SPECTRUMRESULT_HPP

#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "RootSearchTypes.hpp"
#include "SingleWellSolveOptions.hpp"
#include "SolveOptions.hpp"

enum class Parity { Even, Odd };

enum class WaveFunctionFailure {
    WaveNumbersOutOfRange,
    InvalidNormalization,
    MatchingToleranceNotMet,
    NormalizationToleranceNotMet,
    OrthogonalityNotVerified
};

struct SpectrumState {
    double energy;
    std::optional<Parity> parity;
    // Empty when the energy is available but the curve is unavailable.
    std::function<double(double)> psi;
    std::optional<WaveFunctionFailure> waveFunctionFailure = std::nullopt;
    std::optional<RootInterval<double>> energyIntervalEv = std::nullopt;
    std::optional<double> matchingResidual = std::nullopt;
    std::optional<double> normalizationError = std::nullopt;
};

enum class RootFailureReason { RefinementFailed, EnergyOutOfRange, ScanFailed, EnergyToleranceNotMet, AmbiguousThreshold };
enum class RootIntervalVariable { DimensionlessU, Energy, PhaseAngle, DimensionlessR };

struct RootSearchFailure {
    RootFailureReason reason;
    RootIntervalVariable variable;
    double left;
    double right;
    std::optional<Parity> parity;
    std::optional<RootSolveStatus> refinementStatus = std::nullopt;
    std::optional<RootScanStatus> scanStatus = std::nullopt;
};

enum class SpectrumStatus {
    Complete,
    CompletenessUnverified,
    Partial,
    InvalidOptions,
    UnsupportedProfile,
    NumericalLimit
};

struct UnresolvedEnergyGroup {
    RootInterval<double> intervalEv;
    std::size_t stateCount;
};

struct SpectrumResult {
    SpectrumStatus status = SpectrumStatus::CompletenessUnverified;
    // Sorted by energy. Position in this vector is the order of output.
    std::vector<SpectrumState> states;
    std::string diagnostic;
    std::vector<RootSearchFailure> rootFailures = {};
    // Requested physical tolerances. solve() checks profile conversion before running the numerical method.
    std::optional<SolveAccuracy> requestedAccuracy = std::nullopt;
    // Configuration actually used by the current single-well method.
    std::optional<SingleWellSolveOptions> appliedSingleWellOptions = std::nullopt;
    std::optional<SpectrumSearchOptions> appliedSearchOptions = std::nullopt;
    std::vector<UnresolvedEnergyGroup> unresolvedEnergyGroups = {};
};

#endif // RECTQUANTUMWELLS_SPECTRUMRESULT_HPP
