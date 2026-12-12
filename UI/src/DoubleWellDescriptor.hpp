#ifndef RECTQUANTUMWELLS_DOUBLEWELLDESCRIPTOR_HPP
#define RECTQUANTUMWELLS_DOUBLEWELLDESCRIPTOR_HPP

#include "SystemDescriptor.hpp"

class DoubleWellDescriptor final : public SystemDescriptor {
public:
    [[nodiscard]] QString displayName() const override;
    [[nodiscard]] std::vector<ParameterSpec> parameters() const override;
    [[nodiscard]] std::vector<ParameterLink> parameterLinks() const override;
    [[nodiscard]] QuantumProblem makeProblem(const ParameterValues &canonicalValues) const override;
};

#endif
