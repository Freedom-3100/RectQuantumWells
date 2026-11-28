//
// Created by Mikhail on 28.11.2026.
//

#include "../../include/Entity/PotentialProfile.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace {
    constexpr double backgroundPotential = 0.0;
}

PotentialProfile::PotentialProfile(std::vector<Segment> iSegments)
    : _minPotential(backgroundPotential) {
    for (const Segment &segment: iSegments) {
        const double left = segment.GetLeftBoard();
        const double right = segment.GetRightBoard();
        const double potential = segment.GetPotentialValue();
        if (!std::isfinite(left) || !std::isfinite(right) || left >= right || !std::isfinite(potential)) {
            throw std::invalid_argument("Potential segment requires finite values and left < right");
        }
        _minPotential = std::min(_minPotential, potential);
    }

    std::ranges::sort(iSegments, {}, &Segment::GetLeftBoard);
    _segments.reserve(iSegments.size());
    for (const Segment &segment: iSegments) {
        if (_segments.empty()) {
            _segments.push_back(segment);
            continue;
        }

        const double left = segment.GetLeftBoard();
        const double previousRight = _segments.back().GetRightBoard();
        if (left > previousRight) {
            if (_segments.back().GetPotentialValue() == backgroundPotential) {
                _segments.back().SetRightBoard(left);
            } else {
                _segments.emplace_back(previousRight, left, backgroundPotential);
            }
        }

        Segment &last = _segments.back();
        if (last.GetPotentialValue() == segment.GetPotentialValue()) {
            last.SetRightBoard(std::max(last.GetRightBoard(), segment.GetRightBoard()));
            continue;
        }
        if (left < last.GetRightBoard()) {
            throw std::runtime_error("Overlapping segments have different potentials");
        }
        _segments.push_back(segment);
    }
}

std::vector<Segment> PotentialProfile::GetSegments(const double iStart, const double iLength) const {
    const double end = iStart + iLength;
    if (!(iStart < end)) {
        return {};
    }

    std::vector<Segment> segments;
    for (const Segment &segment: _segments) {
        const double segmentLeft = segment.GetLeftBoard();
        if (segmentLeft >= end) {
            break;
        }

        const double left = std::max(iStart, segmentLeft);
        const double right = std::min(end, segment.GetRightBoard());
        if (left < right) {
            Segment &clipped = segments.emplace_back(segment);
            clipped.SetLeftBoard(left);
            clipped.SetRightBoard(right);
        }
    }
    return segments;
}

double PotentialProfile::GetPotentialValue(const double iPoint) const {
    for (const Segment &segment: _segments) {
        if (segment.GetLeftBoard() <= iPoint && iPoint < segment.GetRightBoard()) {
            return segment.GetPotentialValue();
        }
    }
    return backgroundPotential;
}

std::vector<double> PotentialProfile::GetJumpBoards() const {
    std::vector<double> jumpBoards;
    double previousPotential = backgroundPotential;
    for (const Segment &segment: _segments) {
        const double potential = segment.GetPotentialValue();
        if (potential != previousPotential) {
            jumpBoards.push_back(segment.GetLeftBoard());
        }
        previousPotential = potential;
    }
    if (previousPotential != backgroundPotential) {
        jumpBoards.push_back(_segments.back().GetRightBoard());
    }
    return jumpBoards;
}

std::optional<std::pair<double, double>> PotentialProfile::GetMPotentialBoards() const {
    const auto hasNonzeroPotential = [](const Segment &segment) {
        return segment.GetPotentialValue() != backgroundPotential;
    };
    const auto first = std::find_if(_segments.cbegin(), _segments.cend(), hasNonzeroPotential);
    if (first == _segments.cend()) {
        return std::nullopt;
    }

    const auto last = std::find_if(_segments.crbegin(), _segments.crend(), hasNonzeroPotential);
    return std::pair{first->GetLeftBoard(), last->GetRightBoard()};
}

double PotentialProfile::GetMinPotential() const {
    return _minPotential;
}
