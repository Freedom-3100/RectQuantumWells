//
// Created by Mikhail on 06.11.2026.
//

#ifndef RECTQUANTUMWELLS_SINGLEWELLSOLVER_HPP
#define RECTQUANTUMWELLS_SINGLEWELLSOLVER_HPP
#include <functional>
#include <limits>
#include <memory>
#include <vector>

#include "EnergyLevel.hpp"
#include "EqSolver.hpp"
#include "IntegralCalculator.hpp"
#include "SingleWellParameters.hpp"
#include "SingleWellSolveOptions.hpp"
#include "SpectrumResult.hpp"

class SingleWellSolver {
    static constexpr SingleWellSolveOptions legacyOptions{
        .scanStep = 0.05,
        .rootTolerance = 1e-7,
        .maxRootIterations = 100,
        .maxScanIntervals = std::numeric_limits<std::size_t>::max(),
        .normalizationPartitions = 400,
        .scanBoundaryOffsetU = 1e-7
    };

public:
    explicit SingleWellSolver(
        Constants::UnitSystem unitSystem = Constants::UnitSystem::Nano,
        double effectiveMassRatio = 1.0,
        std::shared_ptr<const EqSolver<double>> rootSolver = std::make_shared<DichotomySolver<double>>(),
        std::shared_ptr<IntegralCalculator<double> > integrator = std::make_shared<Simpson<double> >()
    );

    /// Uses this solver's unit system and effective mass. Invalid geometry throws std::invalid_argument.
    [[nodiscard]] SpectrumResult calculateSpectrum(const SingleWellParameters &parameters,
                                                   const SingleWellSolveOptions &options) const;

    /**
     * @brief Ищет связанные состояния в яме (E < 0) сканированием.
     * @param V0 Глубина ямы (в единицах выбранной UnitSystem: эВ, Дж, эрг)
     * @param a Полуширина ямы (в единицах выбранной UnitSystem: нм, м, см)
     * @param scanStep Шаг сканирования по безразмерной переменной u (по умолчанию 0.05)
     * @param iTolerance Максимальное расстояние от оценки корня до границ интервала по u
     * @param maxStepsCount Максимальное число шагов дихотомии
     * @return Список уровней, отсортированный по возрастанию энергии
     */
    [[nodiscard]] std::vector<EnergyLevel> findLevels(double V0,
                                                      double a,
                                                      double scanStep = legacyOptions.scanStep,
                                                      double iTolerance = legacyOptions.rootTolerance,
                                                      size_t maxStepsCount = legacyOptions.maxRootIterations) const;

    /**
     * @brief Возвращает волновую функцию psi(x), нормированную на 1.
     * @param level Уровень энергии
     * @param V0 Глубина ямы
     * @param a Полуширина ямы
     * @return Аналитическая функция psi(x), где x в единицах длины выбранной UnitSystem
     *         или пустая функция, если параметры не позволяют построить нормировку.
     */
    [[nodiscard]] std::function<double(double)> getWaveFunction(const EnergyLevel &level,
                                                                double V0,
                                                                double a) const;

    [[nodiscard]] Constants::UnitSystem getUnitSystem() const { return m_unitSystem; }
    [[nodiscard]] double getEffectiveMassRatio() const { return m_effectiveMassRatio; }
    [[nodiscard]] double getGamma() const { return Constants::getHbar2Div2M(m_unitSystem, m_effectiveMassRatio); }

private:
    friend class SingleWellSystem;

    struct RootState {
        double energy;
        Parity parity;
    };

    struct LevelSearchResult {
        std::vector<RootState> roots;
        std::vector<RootSearchFailure> rootFailures;
        const char *limitDiagnostic = nullptr;
    };

    [[nodiscard]] LevelSearchResult findRoots(double depthEv, double halfWidthNm,
                                              const SingleWellSolveOptions &options) const;
    [[nodiscard]] SpectrumState buildState(double energyEv, Parity parity, double depthEv, double halfWidthNm,
                                           std::size_t normalizationPartitions) const;
    [[nodiscard]] std::function<double(double)> psiInInputUnits(std::function<double(double)> psi) const;

    Constants::UnitSystem m_unitSystem;
    double m_effectiveMassRatio;
    double m_nmPerInputUnit;
    double m_gammaEvNmSquared;
    std::shared_ptr<const EqSolver<double>> m_rootSolver;
    std::shared_ptr<IntegralCalculator<double> > m_integrator;
};

#endif //RECTQUANTUMWELLS_SINGLEWELLSOLVER_HPP
