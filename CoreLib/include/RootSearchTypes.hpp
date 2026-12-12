#ifndef RECTQUANTUMWELLS_ROOTSEARCHTYPES_HPP
#define RECTQUANTUMWELLS_ROOTSEARCHTYPES_HPP

#include <concepts>

template<std::floating_point T>
struct RootInterval {
    T left;
    T right;
};

enum class RootSolveStatus {
    ExactRoot,
    Converged,
    InvalidInput,
    NotBracketed,
    NonFiniteValue,
    IterationLimit,
    PrecisionLimit
};

enum class RootScanStatus {
    Finished,
    InvalidInput,
    NonFiniteValue,
    BudgetExceeded,
    PrecisionLimit
};

#endif // RECTQUANTUMWELLS_ROOTSEARCHTYPES_HPP
