#ifndef RECTQUANTUMWELLS_SPECTRUMRESULT_HPP
#define RECTQUANTUMWELLS_SPECTRUMRESULT_HPP

#include <functional>
#include <optional>
#include <string>
#include <vector>

enum class Parity { Even, Odd };

enum class WaveFunctionFailure {
    WaveNumbersOutOfRange,
    InvalidNormalization
};

struct SpectrumState {
    double energy;
    std::optional<Parity> parity;
    // Empty when the energy is available but the curve is unavailable.
    std::function<double(double)> psi;
    std::optional<WaveFunctionFailure> waveFunctionFailure = std::nullopt;
};

enum class RootFailureReason { RefinementFailed, EnergyOutOfRange };
enum class RootIntervalVariable { DimensionlessU, Energy };

struct RootSearchFailure {
    RootFailureReason reason;
    RootIntervalVariable variable;
    double left;
    double right;
    std::optional<Parity> parity;
};

enum class SpectrumStatus {
    Complete,
    CompletenessUnverified,
    Partial,
    InvalidOptions,
    UnsupportedProfile,
    NumericalLimit
};

struct SpectrumResult {
    SpectrumStatus status = SpectrumStatus::CompletenessUnverified;
    // Sorted by energy. Position in this vector is the order of output.
    std::vector<SpectrumState> states;
    std::string diagnostic;
    std::vector<RootSearchFailure> rootFailures = {};
};

#endif // RECTQUANTUMWELLS_SPECTRUMRESULT_HPP
