#include <gtest/gtest.h>

#include <cmath>
#include <limits>
#include <stdexcept>
#include <vector>

#include "Entity/PotentialProfile.hpp"

namespace {
    void expectSegment(const Segment &segment, double left, double right, double potential) {
        EXPECT_EQ(segment.GetLeftBoard(), left);
        EXPECT_EQ(segment.GetRightBoard(), right);
        EXPECT_EQ(segment.GetPotentialValue(), potential);
    }
}

TEST(PotentialProfileTest, OrdersWellsAndFillsGap) {
    const PotentialProfile profile({Segment(2.0, 3.0, -1.0), Segment(-3.0, -2.0, -5.0)});

    EXPECT_EQ(profile.GetJumpBoards(), (std::vector<double>{-3.0, -2.0, 2.0, 3.0}));
    EXPECT_EQ(profile.GetPotentialValue(0.0), 0.0);
    EXPECT_EQ(profile.GetMinPotential(), -5.0);

    const auto bounds = profile.GetMPotentialBoards();
    ASSERT_TRUE(bounds.has_value());
    EXPECT_EQ(bounds->first, -3.0);
    EXPECT_EQ(bounds->second, 3.0);
}

TEST(PotentialProfileTest, SharedWallBelongsToTheSegmentOnTheRight) {
    const PotentialProfile profile({Segment(-2.0, 1.0, -5.0), Segment(1.0, 2.0, -1.0)});

    EXPECT_EQ(profile.GetJumpBoards(), (std::vector<double>{-2.0, 1.0, 2.0}));
    EXPECT_EQ(profile.GetPotentialValue(-2.0), -5.0);
    EXPECT_EQ(profile.GetPotentialValue(std::nextafter(1.0, 0.0)), -5.0);
    EXPECT_EQ(profile.GetPotentialValue(1.0), -1.0);
    EXPECT_EQ(profile.GetPotentialValue(std::nextafter(2.0, 0.0)), -1.0);
    EXPECT_EQ(profile.GetPotentialValue(2.0), 0.0);
}

TEST(PotentialProfileTest, MergesTouchingAndNestedSegmentsWithTheSamePotential) {
    const PotentialProfile profile({
        Segment(4.0, 5.0, -5.0), Segment(1.0, 2.0, -5.0), Segment(0.0, 4.0, -5.0)
    });

    const auto segments = profile.GetSegments(0.0, 5.0);
    ASSERT_EQ(segments.size(), 1u);
    expectSegment(segments.front(), 0.0, 5.0, -5.0);
    EXPECT_EQ(profile.GetJumpBoards(), (std::vector<double>{0.0, 5.0}));
}

TEST(PotentialProfileTest, RejectsOverlappingSegmentsWithDifferentPotentials) {
    const double potential = -5.0;
    const double differentPotential = std::nextafter(potential, -4.0);

    EXPECT_THROW(PotentialProfile({Segment(0.0, 3.0, potential), Segment(1.0, 2.0, differentPotential)}),
                 std::runtime_error);
}

TEST(PotentialProfileTest, PreservesGapOneRepresentableStepWide) {
    const double leftWall = 1.0;
    const double rightWall = std::nextafter(leftWall, 2.0);
    const PotentialProfile profile({Segment(0.0, leftWall, -5.0), Segment(rightWall, 2.0, -5.0)});

    EXPECT_EQ(profile.GetJumpBoards(), (std::vector<double>{0.0, leftWall, rightWall, 2.0}));
    EXPECT_EQ(profile.GetPotentialValue(leftWall), 0.0);
    EXPECT_EQ(profile.GetPotentialValue(rightWall), -5.0);
}

TEST(PotentialProfileTest, ClipsStoredSegmentsToTheRequestedWindow) {
    const PotentialProfile profile({Segment(0.0, 2.0, -5.0), Segment(4.0, 6.0, -1.0)});

    const auto slice = profile.GetSegments(1.0, 4.0);
    ASSERT_EQ(slice.size(), 3u);
    expectSegment(slice[0], 1.0, 2.0, -5.0);
    expectSegment(slice[1], 2.0, 4.0, 0.0);
    expectSegment(slice[2], 4.0, 5.0, -1.0);

    const auto partiallyOutside = profile.GetSegments(-1.0, 2.0);
    ASSERT_EQ(partiallyOutside.size(), 1u);
    expectSegment(partiallyOutside.front(), 0.0, 1.0, -5.0);

    EXPECT_TRUE(profile.GetSegments(-2.0, 1.0).empty());
    EXPECT_TRUE(profile.GetSegments(6.0, 1.0).empty());
    EXPECT_TRUE(profile.GetSegments(1.0, 0.0).empty());
}

TEST(PotentialProfileTest, ExcludesZeroEdgesFromTheSupport) {
    const PotentialProfile profile({
        Segment(-3.0, -2.0, 0.0), Segment(-2.0, 2.0, -1.0), Segment(2.0, 3.0, 0.0)
    });

    const auto bounds = profile.GetMPotentialBoards();
    ASSERT_TRUE(bounds.has_value());
    EXPECT_EQ(bounds->first, -2.0);
    EXPECT_EQ(bounds->second, 2.0);
    EXPECT_EQ(profile.GetJumpBoards(), (std::vector<double>{-2.0, 2.0}));
}

TEST(PotentialProfileTest, EmptyAndZeroProfilesHaveNoSupport) {
    const PotentialProfile profiles[] = {PotentialProfile({}), PotentialProfile({Segment(-1.0, 1.0, 0.0)})};
    for (const auto &profile : profiles) {
        EXPECT_FALSE(profile.GetMPotentialBoards().has_value());
        EXPECT_TRUE(profile.GetJumpBoards().empty());
        EXPECT_EQ(profile.GetMinPotential(), 0.0);
        EXPECT_EQ(profile.GetPotentialValue(0.0), 0.0);
    }
}

TEST(PotentialProfileTest, MinimumIncludesTheOnlySegmentAndTheBackground) {
    const PotentialProfile well({Segment(-1.0, 1.0, -10.0)});
    const PotentialProfile barrier({Segment(-1.0, 1.0, 10.0)});

    EXPECT_EQ(well.GetMinPotential(), -10.0);
    EXPECT_EQ(barrier.GetMinPotential(), 0.0);
}

TEST(PotentialProfileTest, RejectsInvalidSegments) {
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double infinity = std::numeric_limits<double>::infinity();

    EXPECT_THROW(PotentialProfile({Segment(1.0, 0.0, -1.0)}), std::invalid_argument);
    EXPECT_THROW(PotentialProfile({Segment(1.0, 1.0, -1.0)}), std::invalid_argument);
    EXPECT_THROW(PotentialProfile({Segment(nan, 1.0, -1.0)}), std::invalid_argument);
    EXPECT_THROW(PotentialProfile({Segment(0.0, infinity, -1.0)}), std::invalid_argument);
    EXPECT_THROW(PotentialProfile({Segment(0.0, 1.0, nan)}), std::invalid_argument);
    EXPECT_THROW(PotentialProfile({Segment(0.0, 1.0, infinity)}), std::invalid_argument);
}
