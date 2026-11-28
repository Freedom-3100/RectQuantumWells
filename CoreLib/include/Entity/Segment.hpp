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
                     double iPotentialValue = 0.0,
                     double iValTol = 1e-6,
                     double iLinTol = 1e-6);

    [[nodiscard]] double GetLeftBoard() const;

    [[nodiscard]] double GetRightBoard() const;

    [[nodiscard]] double GetPotentialValue() const;

    [[nodiscard]] double GetValTol() const;

    [[nodiscard]] double GetLinTol() const;

    void SetLeftBoard(double iLeftBoard);

    void SetRightBoard(double iRightBoard);

    void SetPotentialValue(double iPotentialValue);

private:
    double _leftBoard;
    double _rightBoard;
    double _potentialValue;

    double _valTol;
    double _linTol;
};


#endif //RECTQUANTUMWELLS_SEGMENT_HPP
