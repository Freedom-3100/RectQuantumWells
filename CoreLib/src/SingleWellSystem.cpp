//
// Created by Mikhail on 06.11.2026.
//

#include "SingleWellSystem.hpp"

#include <stdexcept>
#include <utility>

namespace {
    PotentialProfile makeSingleWellProfile(const SingleWellParameters &parameters) {
        if (!(parameters.depth > 0.0)) {
            throw std::invalid_argument("Well depth V0 must be positive");
        }
        if (!(parameters.halfWidth > 0.0)) {
            throw std::invalid_argument("Well half-width a must be positive");
        }
        return PotentialProfile({Segment(-parameters.halfWidth, parameters.halfWidth, -parameters.depth)});
    }
}

SingleWellSystem::SingleWellSystem(SingleWellParameters parameters,
                                   std::shared_ptr<const SingleWellSolver> solver)
    : m_parameters(parameters),
      m_solver(std::move(solver)),
      m_profile(makeSingleWellProfile(parameters)) {
    if (!m_solver) {
        throw std::invalid_argument("Solver cannot be null");
    }
}

double SingleWellSystem::potential(const double x) const {
    // По контракту одиночной ямы правая стенка включена.
    if (x == potentialSupport().right) {
        return m_profile.GetMinPotential();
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
    const double depth = -potentialMinimum();
    const double halfWidth = potentialSupport().right;
    const auto levels = m_solver->findLevels(depth, halfWidth);

    std::vector<BoundState> states;
    states.reserve(levels.size());
    for (const auto &level: levels) {
        states.push_back({level, m_solver->getWaveFunction(level, depth, halfWidth)});
    }
    return states;
}

