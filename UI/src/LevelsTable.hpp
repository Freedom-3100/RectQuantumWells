#ifndef RECTQUANTUMWELLS_LEVELSTABLE_HPP
#define RECTQUANTUMWELLS_LEVELSTABLE_HPP

#include <QTableWidget>

#include "SolvedProblem.hpp"

class LevelsTable final : public QTableWidget {
public:
    explicit LevelsTable(QWidget *parent = nullptr);

    void display(const SolvedProblem &solved, Constants::UnitSystem units);
};

#endif
