//
// Created by Mikhail on 06.11.2026.
//

#include "SingleWellSystem.hpp"

#include <stdexcept>
#include <utility>

SingleWellSystem::SingleWellSystem(SingleWellParameters parameters,
                                   std::shared_ptr<const SingleWellSolver> solver)
    : m_parameters(parameters),
      m_solver(std::move(solver)),
      m_problem(m_solver ? makeSingleWellProblem(parameters, m_solver->getUnitSystem(),
                                                 m_solver->getEffectiveMassRatio())
                         : throw std::invalid_argument("Solver cannot be null")) {}

double SingleWellSystem::potential(const double x) const {
    // По контракту одиночной ямы правая стенка включена.
    if (x == potentialSupport().right) {
        return potentialMinimum();
    }
    return m_problem.profile().GetPotentialValue(x);
}

std::vector<double> SingleWellSystem::potentialDiscontinuities() const {
    return m_problem.profile().GetJumpBoards();
}

SpatialRange SingleWellSystem::potentialSupport() const {
    const auto [left, right] = m_problem.profile().GetMPotentialBoards().value();
    return {left, right};
}

double SingleWellSystem::potentialMinimum() const {
    return m_problem.profile().GetMinPotential();
}

std::vector<BoundState> SingleWellSystem::boundStates() const {
    auto result = m_solver->calculateSpectrum({.depth = -potentialMinimum(), .halfWidth = potentialSupport().right},
                                               SingleWellSolver::legacyOptions);

    std::vector<BoundState> states;
    states.reserve(result.states.size());
    for (auto &state: result.states) {
        const EnergyLevel level{static_cast<int>(states.size()), state.energy, state.parity == Parity::Even};
        states.push_back({level, std::move(state.psi)});
    }
    return states;
}

