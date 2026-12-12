#include "LevelsTable.hpp"

#include <QHeaderView>
#include <algorithm>
#include <cmath>

#include "UiConfig.hpp"
#include "UnitLabels.hpp"

namespace {
    enum Column { INDEX, ENERGY, DIFFERENCE, PARITY, COLUMN_COUNT };

    QTableWidgetItem *makeItem(const QString &text) {
        auto *item = new QTableWidgetItem(text);
        item->setFlags(item->flags() & ~Qt::ItemIsEditable);
        item->setTextAlignment(Qt::AlignCenter);
        return item;
    }

    bool isUnresolved(const SpectrumState &state, const SpectrumResult &result) {
        const auto interval = state.energyIntervalEv.value_or(RootInterval<double>{state.energy, state.energy});
        return std::ranges::any_of(result.unresolvedEnergyGroups, [interval](const UnresolvedEnergyGroup &group) {
            return interval.left <= group.intervalEv.right && group.intervalEv.left <= interval.right;
        });
    }

    bool hasResolvedDifference(const SpectrumState &left, const SpectrumState &right) {
        return std::isfinite(left.energy) && std::isfinite(right.energy) &&
               left.energyIntervalEv && right.energyIntervalEv &&
               left.energyIntervalEv->right < right.energyIntervalEv->left;
    }

    QString describeWaveFailure(WaveFunctionFailure failure) {
        switch (failure) {
            case WaveFunctionFailure::WaveNumbersOutOfRange:
                return QStringLiteral("Волновое число вне представимого диапазона");
            case WaveFunctionFailure::InvalidNormalization:
                return QStringLiteral("Некорректная нормировка");
            case WaveFunctionFailure::MatchingToleranceNotMet:
                return QStringLiteral("Превышен допуск сшивки");
            case WaveFunctionFailure::NormalizationToleranceNotMet:
                return QStringLiteral("Превышен допуск нормировки");
            case WaveFunctionFailure::OrthogonalityNotVerified:
                return QStringLiteral("Ортогональность не подтверждена");
        }
        return {};
    }
}

LevelsTable::LevelsTable(QWidget *parent)
    : QTableWidget(0, COLUMN_COUNT, parent) {
    verticalHeader()->setVisible(false);
    horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    horizontalHeader()->setStretchLastSection(true);
    setSelectionBehavior(QAbstractItemView::SelectRows);
    setSelectionMode(QAbstractItemView::SingleSelection);
}

void LevelsTable::display(const SolvedProblem &solved, Constants::UnitSystem units) {
    const auto &result = solved.result;
    const auto &states = result.states;
    const auto labels = unitLabels(units);
    const auto energyText = [units](double energy, int digits = UiConfig::MAX_ENERGY_DIGITS) {
        return QString::number(Constants::Convert::energyFromNano(energy, units), 'g', digits);
    };
    const QString noData = QStringLiteral("—");

    std::vector<bool> unresolved;
    unresolved.reserve(states.size());
    for (const auto &state: states) {
        unresolved.push_back(isUnresolved(state, result));
    }
    std::vector<int> energyDigits(states.size(), UiConfig::ENERGY_SIGNIFICANT_DIGITS);
    for (std::size_t i = 1; i < states.size(); ++i) {
        const auto &left = states[i - 1];
        const auto &right = states[i];
        if (unresolved[i - 1] || unresolved[i] || !hasResolvedDifference(left, right)) {
            continue;
        }
        int digits = UiConfig::ENERGY_SIGNIFICANT_DIGITS;
        while (digits < UiConfig::MAX_ENERGY_DIGITS && energyText(left.energy, digits) == energyText(right.energy, digits)) {
            ++digits;
        }
        energyDigits[i - 1] = std::max(energyDigits[i - 1], digits);
        energyDigits[i] = digits;
    }

    setHorizontalHeaderLabels({QStringLiteral("n"), QStringLiteral("E, ") + labels.energy,
                              QStringLiteral("ΔE, ") + labels.energy, QStringLiteral("Чётность")});
    setRowCount(static_cast<int>(states.size()));
    for (int row = 0; row < rowCount(); ++row) {
        const auto index = static_cast<std::size_t>(row);
        const auto &state = states[index];
        setItem(row, INDEX, makeItem(QString::number(row + 1)));

        auto *energyItem = makeItem(std::isfinite(state.energy) ? energyText(state.energy, energyDigits[index]) : noData);
        if (state.energyIntervalEv) {
            energyItem->setToolTip(QStringLiteral("Интервал энергии [%1, %2] %3")
                                       .arg(energyText(state.energyIntervalEv->left),
                                            energyText(state.energyIntervalEv->right), labels.energy));
        }

        auto *differenceItem = makeItem(noData);
        if (unresolved[index]) {
            energyItem->setToolTip(QStringLiteral("Уровень входит в неразрешённую группу\n") + energyItem->toolTip());
            differenceItem->setText(QStringLiteral("группа"));
            differenceItem->setToolTip(QStringLiteral("Расщепление в группе не разрешено"));
        } else if (row > 0 && !unresolved[index - 1]) {
            const auto &previous = states[index - 1];
            if (hasResolvedDifference(previous, state)) {
                differenceItem->setText(energyText(state.energy - previous.energy, UiConfig::ENERGY_SIGNIFICANT_DIGITS));
                differenceItem->setToolTip(QStringLiteral("Разность оценок соседних уровней с раздельными интервалами"));
            }
        }
        setItem(row, ENERGY, energyItem);
        setItem(row, DIFFERENCE, differenceItem);

        auto *parityItem = makeItem(noData);
        parityItem->setToolTip(QStringLiteral("Чётность не определена"));
        parityItem->setForeground(UiConfig::UNKNOWN_PARITY_COLOR);
        if (state.parity) {
            const bool even = *state.parity == Parity::Even;
            parityItem->setText(even ? QStringLiteral("чётное") : QStringLiteral("нечётное"));
            parityItem->setToolTip({});
            parityItem->setForeground(even ? UiConfig::EVEN_STATE_COLOR : UiConfig::ODD_STATE_COLOR);
        }
        setItem(row, PARITY, parityItem);

        if (state.waveFunctionFailure) {
            item(row, INDEX)->setToolTip(QStringLiteral("ψ недоступна. ") + describeWaveFailure(*state.waveFunctionFailure));
        } else if (!state.psi) {
            item(row, INDEX)->setToolTip(QStringLiteral("ψ недоступна"));
        }
    }
    // Measure the complete table once, after all cells have been replaced.
    resizeColumnsToContents();
}
