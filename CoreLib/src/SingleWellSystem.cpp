//
// Created by Mikhail on 06.11.2026.
//

#include "SingleWellSystem.hpp"
#include "SpectrumSolver.hpp"

#include <stdexcept>
#include <utility>

SingleWellSystem::SingleWellSystem(SingleWellParameters parameters,
                                   std::shared_ptr<const SingleWellSolver> solver)
    : m_parameters(parameters),
      m_solver(std::move(solver)),
      m_profile(m_solver ? makeSingleWellProfile(parameters)
                         : throw std::invalid_argument("Solver cannot be null")) {}

SingleWellSystem::SingleWellSystem(SingleWellParameters parameters, Constants::UnitSystem unitSystem,
                                   SolveOptions options)
    : SingleWellSystem(parameters, std::make_shared<const SingleWellSolver>(unitSystem)) {
    m_spectrumOptions = std::move(options);
}

double SingleWellSystem::potential(const double x) const {
    // По контракту одиночной ямы правая стенка включена.
    if (x == potentialSupport().right) {
        return potentialMinimum();
    }
    return m_profile.GetPotentialValue(x);
}

std::vector<double> SingleWellSystem::potentialDiscontinuities() const {
    return m_profile.GetJumpBoards();
}

SpatialRange SingleWellSystem::potentialSupport() const {
    const auto [left, right] = m_profile.GetMPotentialBoards().value();
    return {left, right};
}

double SingleWellSystem::potentialMinimum() const {
    return m_profile.GetMinPotential();
}

std::vector<BoundState> SingleWellSystem::boundStates() const {
    const auto units = m_solver->getUnitSystem();
    auto result = m_spectrumOptions
        ? solve(QuantumProblem(m_profile, units, m_solver->getEffectiveMassRatio()), *m_spectrumOptions)
        : m_solver->calculateSpectrum(m_parameters, SingleWellSolver::legacyOptions);

    std::vector<BoundState> states;
    states.reserve(result.states.size());
    for (auto &state: result.states) {
        if (m_spectrumOptions) {
            state.energy = Constants::Convert::energyFromNano(state.energy, units);
            state.psi = m_solver->psiInInputUnits(std::move(state.psi));
        }
        const EnergyLevel level{static_cast<int>(states.size()), state.energy, state.parity == Parity::Even};
        states.push_back({level, std::move(state.psi)});
    }
    return states;
}

