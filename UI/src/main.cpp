//
// Created by Mikhail on 06.11.2026.
//

#include <QApplication>

#include "MainWindow.hpp"
#include "SystemRegistry.hpp"

namespace {
    constexpr SolveOptions APP_SOLVE_OPTIONS{
        .accuracy = {
            .lengthAbsNm = 1e-9,
            .potentialAbsEv = 1e-9,
            .energyAbsEv = 1e-9,
            .energyRel = 0.0,
            .matchingResidualAbs = 1e-8,
            .normalizationErrorAbs = 1e-8
        },
        // Each 50 eV, 10 nm well holds at most 116 states at the electron mass.
        // Allow both wells plus headroom and bound the numerical work per state.
        .search = {.maxRootIterations = 120, .maxStates = 256, .maxNormalizationPartitions = 4096}
    };
}

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);

    MainWindow window(availableSystems(), APP_SOLVE_OPTIONS);
    window.show();

    return QApplication::exec();
}
