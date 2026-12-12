#ifndef RECTQUANTUMWELLS_SINGLEWELLDESCRIPTOR_HPP
#define RECTQUANTUMWELLS_SINGLEWELLDESCRIPTOR_HPP

#include "SystemDescriptor.hpp"

class SingleWellDescriptor final : public SystemDescriptor {
public:
    [[nodiscard]] QString displayName() const override;
    [[nodiscard]] std::vector<ParameterSpec> parameters() const override;
    [[nodiscard]] QuantumProblem makeProblem(const ParameterValues &canonicalValues) const override;
};

#endif
