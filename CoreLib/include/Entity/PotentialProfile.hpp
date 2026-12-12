//
// Created by Mikhail on 28.11.2026.
//

#ifndef RECTQUANTUMWELLS_POTENTIALPROFILE_HPP
#define RECTQUANTUMWELLS_POTENTIALPROFILE_HPP
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "Segment.hpp"

//Class implemented numbers of segments which describes full system
class PotentialProfile {
public:
    explicit PotentialProfile(std::vector<Segment> iSegments);

    [[nodiscard]] std::span<const Segment> segments() const { return _segments; }

    [[nodiscard]] std::vector<Segment> GetSegments(double iStart, double iLength) const;

    [[nodiscard]] double GetPotentialValue(double iPoint) const;

    [[nodiscard]] std::vector<double> GetJumpBoards() const;

    [[nodiscard]] double GetMinPotential() const;

    [[nodiscard]] std::optional<std::pair<double, double> > GetMPotentialBoards() const;

private:
    std::vector<Segment> _segments;
    double _minPotential;
};


#endif //RECTQUANTUMWELLS_POTENTIALPROFILE_HPP
