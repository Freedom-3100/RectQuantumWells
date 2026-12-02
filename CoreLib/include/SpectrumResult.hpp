#ifndef RECTQUANTUMWELLS_SPECTRUMRESULT_HPP
#define RECTQUANTUMWELLS_SPECTRUMRESULT_HPP

#include <functional>
#include <optional>
#include <string>
#include <vector>

enum class Parity { Even, Odd };

struct SpectrumState {
    double energy;
    std::optional<Parity> parity;
    std::function<double(double)> psi;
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
};

#endif // RECTQUANTUMWELLS_SPECTRUMRESULT_HPP
