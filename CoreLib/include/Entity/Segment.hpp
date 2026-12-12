//
// Created by Mikhail on 28.11.2026.
//

#ifndef RECTQUANTUMWELLS_SEGMENT_HPP
#define RECTQUANTUMWELLS_SEGMENT_HPP


//Class implement two board and potential value between this boards
class Segment {
public:
    explicit Segment(double iLeftBoard = 0.0,
                     double iRightBoard = 0.0,
                     double iPotentialValue = 0.0);

    [[nodiscard]] double GetLeftBoard() const;

    [[nodiscard]] double GetRightBoard() const;

    [[nodiscard]] double GetPotentialValue() const;

    void SetLeftBoard(double iLeftBoard);

    void SetRightBoard(double iRightBoard);

    void SetPotentialValue(double iPotentialValue);

private:
    double _leftBoard;
    double _rightBoard;
    double _potentialValue;
};


#endif //RECTQUANTUMWELLS_SEGMENT_HPP
