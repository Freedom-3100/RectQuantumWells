//
// Created by Mikhail on 06.11.2026.
//

#ifndef RECTQUANTUMWELLS_UICONFIG_HPP
#define RECTQUANTUMWELLS_UICONFIG_HPP

#include <QColor>
#include <limits>

/// Все визуальные настройки интерфейса собраны здесь — в остальном коде UI нет «магических чисел».
namespace UiConfig {
    // --- Окно ---
    inline constexpr int WINDOW_WIDTH = 1280;
    inline constexpr int WINDOW_HEIGHT = 800;
    inline constexpr int SIDE_PANEL_WIDTH = 380;

    // --- Ввод параметров ---
    inline constexpr double ELECTRON_MASS_RATIO = 1.0;
    inline constexpr double MIN_DEPTH_EV = 0.01;
    inline constexpr double MAX_DEPTH_EV = 50.0;
    inline constexpr double DEPTH_STEP_EV = 0.1;
    inline constexpr double LENGTH_STEP_NM = 0.01;
    inline constexpr int MAX_SLIDER_STEPS = 100000;
    // Let repeated wheel, key and click edits settle before solving the latest request.
    inline constexpr int INPUT_SETTLE_MS = 80;
    // Qt допускает до 323 знаков. Запас нужен для сохранения цифр при пересчёте в СИ.
    inline constexpr int SPINBOX_INTERNAL_DECIMALS = 64;

    // --- Дискретизация графиков ---
    inline constexpr int PLOT_SAMPLES_COUNT = 2000;
    inline constexpr int SAMPLES_PER_HALF_WAVE = 12;
    inline constexpr int TAIL_SAMPLES_PER_SIDE = 24;

    // --- Область графика ---
    // Запас по x с каждой стороны, в долях ширины области потенциала
    inline constexpr double X_MARGIN_FRACTION = 0.75;
    inline constexpr double VISIBLE_TAIL_FRACTION = 0.01;
    inline constexpr double EMPTY_PROFILE_HALF_WIDTH_NM = 1.0;
    inline constexpr double FLAT_PROFILE_ENERGY_SPAN_EV = 1.0;
    // Запас по энергии сверху и снизу, в долях глубины ямы
    inline constexpr double ENERGY_MARGIN_FRACTION = 0.15;

    // --- Волновые функции ---
    // psi_n(x) рисуется со смещением на свой уровень E_n.
    // Максимальная амплитуда — доля от среднего расстояния между соседними уровнями.
    inline constexpr double PSI_AMPLITUDE_FRACTION = 0.45;

    // --- Таблица уровней и оси ---
    inline constexpr int ENERGY_SIGNIFICANT_DIGITS = 6;
    inline constexpr int MAX_ENERGY_DIGITS = std::numeric_limits<double>::max_digits10;
    inline constexpr int AXIS_NUMBER_PRECISION = 4;

    // --- Стиль линий ---
    inline constexpr int POTENTIAL_LINE_WIDTH = 3;
    inline constexpr int PSI_LINE_WIDTH = 1; // Thin strokes keep large spectra responsive in Qt.
    inline constexpr int LEVEL_LINE_WIDTH = 1;

    // --- Цвета ---
    inline const QColor POTENTIAL_COLOR{Qt::black};
    inline const QColor EVEN_STATE_COLOR{31, 119, 180}; // синий — чётные (симметричные)
    inline const QColor ODD_STATE_COLOR{214, 39, 40}; // красный — нечётные (антисимметричные)
    inline const QColor UNKNOWN_PARITY_COLOR{90, 90, 90};
    inline const QColor ERROR_TEXT_COLOR{200, 0, 0};
}

#endif //RECTQUANTUMWELLS_UICONFIG_HPP
