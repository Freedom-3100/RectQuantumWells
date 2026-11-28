//
// Created by Mikhail on 28.11.2026.
//

#include "../../include/Entity/Segment.hpp"

Segment::Segment(
    const double iLeftBoard,
    const double iRightBoard,
    const double iPotentialValue,
    const double iValTol,
    const double iLinTol) : _leftBoard(iLeftBoard),
                            _rightBoard(iRightBoard),
                            _potentialValue(iPotentialValue),
                            _valTol(iValTol),
                            _linTol(iLinTol) {
}

double Segment::GetLeftBoard() const {
    return _leftBoard;
}

double Segment::GetRightBoard() const {
    return _rightBoard;
}

double Segment::GetPotentialValue() const {
    return _potentialValue;
}

double Segment::GetValTol() const {
    return _valTol;
}

double Segment::GetLinTol() const {
    return _linTol;
}

void Segment::SetPotentialValue(const double iPotentialValue) {
    _potentialValue = iPotentialValue;
}

void Segment::SetLeftBoard(const double iLeftBoard) {
    _leftBoard = iLeftBoard;
}

void Segment::SetRightBoard(const double iRightBoard) {
    _rightBoard = iRightBoard;
}
