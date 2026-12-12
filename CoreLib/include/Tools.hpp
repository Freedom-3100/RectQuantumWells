//
// Created by Mikhail on 06.11.2026.
//

#ifndef RECTQUANTUMWELLS_TOOLS_HPP
#define RECTQUANTUMWELLS_TOOLS_HPP

#include <stdexcept>

namespace Constants {
    enum class UnitSystem {
        Nano, // Энергия: эВ, Длина: нм (по умолчанию для задачи)
        SI, // Энергия: Дж, Длина: м
        CGS, // Энергия: эрг, Длина: см
        AtomicUnits // Энергия: Hartree, Длина: a_0 (Bohr radius)
    };

    namespace ConversionFactor {
        constexpr double ERGS_PER_JOULE = 1e7;
        constexpr double METRES_PER_NANOMETRE = 1e-9;
        constexpr double CENTIMETRES_PER_METRE = 1e2;
        constexpr double CENTIMETRES_PER_NANOMETRE = METRES_PER_NANOMETRE * CENTIMETRES_PER_METRE;
        constexpr double GRAMS_PER_KILOGRAM = 1e3;
    }

    // =========================================================================
    // 1. Система СИ (метры, килограммы, Джоули)
    // =========================================================================
    namespace SI {
        constexpr double HBAR = 1.054571817e-34; // Дж * с
        constexpr double ELECTRON_MASS = 9.1093837e-31; // кг
        constexpr double ELEMENTARY_CHARGE = 1.602176634e-19; // Кл (Дж/эВ)
        constexpr double HBAR2_DIV_2M = HBAR * HBAR / (2.0 * ELECTRON_MASS); // Дж * м^2
    }

    // =========================================================================
    // 2. Система СГС (сантиметры, граммы, эрги) — как в книге Абаренкова
    // =========================================================================
    namespace CGS {
        constexpr double HBAR = SI::HBAR * ConversionFactor::ERGS_PER_JOULE; // эрг * с
        constexpr double ELECTRON_MASS = SI::ELECTRON_MASS * ConversionFactor::GRAMS_PER_KILOGRAM; // г
        constexpr double ELEMENTARY_CHARGE = 4.8032047e-10; // ед. СГСЭ (statC)
        constexpr double EV_IN_ERG = SI::ELEMENTARY_CHARGE * ConversionFactor::ERGS_PER_JOULE;
        constexpr double HBAR2_DIV_2M = SI::HBAR2_DIV_2M * ConversionFactor::ERGS_PER_JOULE *
                                        ConversionFactor::CENTIMETRES_PER_METRE *
                                        ConversionFactor::CENTIMETRES_PER_METRE; // эрг * см^2
    }

    // =========================================================================
    // 3. Практическая система для наноструктур (нанометры, электронвольты)
    // =========================================================================
    namespace Nano {
        // hbar^2 / (2 * m_e) в [эВ * нм^2]
        constexpr double HBAR2_DIV_2M = SI::HBAR2_DIV_2M /
                                        (SI::ELEMENTARY_CHARGE * ConversionFactor::METRES_PER_NANOMETRE *
                                         ConversionFactor::METRES_PER_NANOMETRE);
    }

    // =========================================================================
    // 4. Атомная система единиц (Hartree, радиус Бора a_0)
    // =========================================================================
    namespace Atomic {
        constexpr double HARTREE_IN_EV = 27.211386245988; // 1 Ha в эВ
        constexpr double BOHR_IN_NM = 0.0529177210903; // 1 a_0 в нм
        constexpr double HBAR2_DIV_2M = Nano::HBAR2_DIV_2M / (HARTREE_IN_EV * BOHR_IN_NM * BOHR_IN_NM);
    }

    // =========================================================================
    // 5. Формулы взаимного перевода величин
    // =========================================================================
    namespace Convert {
        // --- Энергия ---
        constexpr double eV_to_erg(double eV) { return eV * CGS::EV_IN_ERG; }
        constexpr double erg_to_eV(double erg) { return erg / CGS::EV_IN_ERG; }

        constexpr double J_to_erg(double joules) { return joules * ConversionFactor::ERGS_PER_JOULE; }
        constexpr double erg_to_J(double erg) { return erg / ConversionFactor::ERGS_PER_JOULE; }
        constexpr double eV_to_J(double eV) { return eV * SI::ELEMENTARY_CHARGE; }
        constexpr double J_to_eV(double joules) { return joules / SI::ELEMENTARY_CHARGE; }

        constexpr double eV_to_Hartree(double eV) { return eV / Atomic::HARTREE_IN_EV; }
        constexpr double Hartree_to_eV(double hartree) { return hartree * Atomic::HARTREE_IN_EV; }

        // --- Длина ---
        constexpr double nm_to_cm(double nm) { return nm * ConversionFactor::CENTIMETRES_PER_NANOMETRE; }
        constexpr double cm_to_nm(double cm) { return cm / ConversionFactor::CENTIMETRES_PER_NANOMETRE; }
        constexpr double m_to_cm(double m) { return m * ConversionFactor::CENTIMETRES_PER_METRE; }
        constexpr double cm_to_m(double cm) { return cm / ConversionFactor::CENTIMETRES_PER_METRE; }
        constexpr double nm_to_m(double nm) { return nm * ConversionFactor::METRES_PER_NANOMETRE; }
        constexpr double m_to_nm(double m) { return m / ConversionFactor::METRES_PER_NANOMETRE; }

        constexpr double nm_to_Bohr(double nm) { return nm / Atomic::BOHR_IN_NM; }
        constexpr double Bohr_to_nm(double bohr) { return bohr * Atomic::BOHR_IN_NM; }

        // --- Масса ---
        constexpr double kg_to_g(double kg) { return kg * ConversionFactor::GRAMS_PER_KILOGRAM; }
        constexpr double g_to_kg(double g) { return g / ConversionFactor::GRAMS_PER_KILOGRAM; }

        // --- Коэффициент hbar^2 / (2m) из СГС в нано-единицы (эВ * нм^2) ---
        constexpr double hbar2_div_2m_cgs_to_nano(double val_cgs) {
            // (эрг * см^2) -> (эВ * нм^2)
            return val_cgs / (CGS::EV_IN_ERG * ConversionFactor::CENTIMETRES_PER_NANOMETRE *
                              ConversionFactor::CENTIMETRES_PER_NANOMETRE);
        }

        namespace detail {
            struct ScaleToNano {
                double factor;
                bool divide = false;

                constexpr double apply(double value) const {
                    return divide ? value / factor : value * factor;
                }
            };

            constexpr ScaleToNano energyScaleToNano(UnitSystem from) {
                switch (from) {
                    case UnitSystem::Nano: return {1.0};
                    case UnitSystem::SI: return {SI::ELEMENTARY_CHARGE, true};
                    case UnitSystem::CGS: return {CGS::EV_IN_ERG, true};
                    case UnitSystem::AtomicUnits: return {Atomic::HARTREE_IN_EV};
                }
                throw std::invalid_argument("Unknown energy unit system");
            }

            constexpr ScaleToNano lengthScaleToNano(UnitSystem from) {
                switch (from) {
                    case UnitSystem::Nano: return {1.0};
                    case UnitSystem::SI: return {ConversionFactor::METRES_PER_NANOMETRE, true};
                    case UnitSystem::CGS: return {ConversionFactor::CENTIMETRES_PER_NANOMETRE, true};
                    case UnitSystem::AtomicUnits: return {Atomic::BOHR_IN_NM};
                }
                throw std::invalid_argument("Unknown length unit system");
            }
        }

        // --- Универсальный перевод энергии между любыми двумя UnitSystem ---
        constexpr double energyToNano(double value, UnitSystem from) {
            return detail::energyScaleToNano(from).apply(value);
        }

        constexpr double energyFromNano(double value_eV, UnitSystem to) {
            switch (to) {
                case UnitSystem::Nano: return value_eV;
                case UnitSystem::SI: return eV_to_J(value_eV);
                case UnitSystem::CGS: return eV_to_erg(value_eV);
                case UnitSystem::AtomicUnits: return eV_to_Hartree(value_eV);
            }
            throw std::invalid_argument("Unknown energy unit system");
        }

        constexpr double energy(double value, UnitSystem from, UnitSystem to) {
            if (to == UnitSystem::Nano) return energyToNano(value, from);
            if (from == UnitSystem::Nano) return energyFromNano(value, to);
            const double scale = energyFromNano(energyToNano(1.0, from), to);
            return from == to ? value : value * scale;
        }

        // --- Универсальный перевод длины между любыми двумя UnitSystem ---
        constexpr double lengthToNano(double value, UnitSystem from) {
            return detail::lengthScaleToNano(from).apply(value);
        }

        constexpr double lengthFromNano(double value_nm, UnitSystem to) {
            switch (to) {
                case UnitSystem::Nano: return value_nm;
                case UnitSystem::SI: return nm_to_m(value_nm);
                case UnitSystem::CGS: return nm_to_cm(value_nm);
                case UnitSystem::AtomicUnits: return nm_to_Bohr(value_nm);
            }
            throw std::invalid_argument("Unknown length unit system");
        }

        constexpr double length(double value, UnitSystem from, UnitSystem to) {
            if (to == UnitSystem::Nano) return lengthToNano(value, from);
            if (from == UnitSystem::Nano) return lengthFromNano(value, to);
            const double scale = lengthFromNano(lengthToNano(1.0, from), to);
            return from == to ? value : value * scale;
        }
    }

    // Функция, возвращающая gamma = hbar^2 / (2m) для выбранной системы
    constexpr double getHbar2Div2M(UnitSystem system = UnitSystem::Nano, double effectiveMassRatio = 1.0) {
        switch (system) {
            case UnitSystem::Nano: return Nano::HBAR2_DIV_2M / effectiveMassRatio;
            case UnitSystem::SI: return SI::HBAR2_DIV_2M / effectiveMassRatio;
            case UnitSystem::CGS: return CGS::HBAR2_DIV_2M / effectiveMassRatio;
            case UnitSystem::AtomicUnits: return Atomic::HBAR2_DIV_2M / effectiveMassRatio;
        }
        throw std::invalid_argument("Unknown unit system");
    }
} // namespace Constants

#endif //RECTQUANTUMWELLS_TOOLS_HPP
