#include "baseline/profile_baseline_model.hpp"

#include <chrono>
#include <string>
#include <type_traits>
#include <vector>

#include <gtest/gtest.h>

#include "test_helpers.hpp"

namespace parkere::math::baseline {
namespace {

using namespace std::chrono;

static_assert(!std::is_invocable_v<decltype(&ProfileBaselineModel::create),
    BaselineTable, ProfileBinLength, ProfileSlotWidth, Interpolation, DayTypeResolver>);
static_assert(!std::is_convertible_v<seconds, ProfileSlotWidth>);
static_assert(!std::is_convertible_v<seconds, ProfileBinLength>);

/** Builds an entry for one polygon, day type, and profile slot. */
ResidentChange entry(
    timebase::DayType dayType,
    std::size_t slot,
    stats::Gaussian value) {
    return {parkere::parking::ParkingAreaId{"p"}, dayType, slot, value};
}

/** Creates a model with a fixed one-hour profile slot and requested replay cadence. */
common::Result<std::shared_ptr<const ProfileBaselineModel>> model(
    std::vector<ResidentChange> entries,
    seconds cadence,
    Interpolation interpolation = Interpolation::Linear,
    DayTypeResolver resolver = {}) {
    return ProfileBaselineModel::create(
        BaselineTable{std::move(entries)}, ProfileSlotWidth{hours{1}},
        ProfileBinLength{cadence}, interpolation, std::move(resolver));
}

const parkere::parking::ParkingPolygon polygon{
    parkere::parking::ParkingAreaId{"p"}, {0.0, 0.0}, 100.0, {}, {}};

}  // namespace

TEST(ProfileBaselineModelTest, MissingEntryReturnsZeroAndCanBeDetected) {
    const auto created = model({}, minutes{30});
    ASSERT_TRUE(created.ok());
    const auto baseline = *created.value();
    const timebase::TimeBin bin{
        sys_seconds{sys_days{year{2024} / January / 8} + hours{0} + minutes{30}},
        minutes{30}};
    const auto value = baseline->residentChange(polygon, bin, timebase::DayType::Weekday);

    ASSERT_TRUE(value.ok());
    //An absent table value follows the existing zero fallback; hasEntry keeps absence distinguishable.
    expectNear(value.value()->mean, 0.0, 0.0, 0.0);
    expectNear(value.value()->variance, 0.0, 0.0, 0.0);
    EXPECT_FALSE(baseline->hasEntry(
        parkere::parking::ParkingAreaId{"p"}, timebase::DayType::Weekday, 0));
}

TEST(ProfileBaselineModelTest, ExactSlotCentreReturnsStoredLevel) {
    const auto created = model(
        {entry(timebase::DayType::Weekday, 0, {8.0, 12.0}),
         entry(timebase::DayType::Weekday, 1, {20.0, 28.0})},
        minutes{30});
    ASSERT_TRUE(created.ok());
    const timebase::TimeBin bin{
        sys_seconds{sys_days{year{2024} / January / 8} + minutes{30}}, minutes{30}};
    const auto value = created.value()->get()->residentChange(
        polygon, bin, timebase::DayType::Weekday);

    ASSERT_TRUE(value.ok());
    //At the first slot center, position=0, so interpolation fraction is 0 and returns slot 0 unchanged.
    expectNear(value.value()->mean, 8.0, 0.0, 0.0);
    expectNear(value.value()->variance, 12.0, 0.0, 0.0);
}

TEST(ProfileBaselineModelTest, HalfwayBetweenSlotCentresInterpolatesLevel) {
    const auto created = model(
        {entry(timebase::DayType::Weekday, 0, {2.0, 4.0}),
         entry(timebase::DayType::Weekday, 1, {6.0, 12.0})},
        minutes{30});
    ASSERT_TRUE(created.ok());
    const timebase::TimeBin bin{
        sys_seconds{sys_days{year{2024} / January / 8} + hours{1}}, minutes{30}};
    const auto value = created.value()->get()->residentChange(
        polygon, bin, timebase::DayType::Weekday);

    ASSERT_TRUE(value.ok());
    //At 01:00 the position is 0.5; level mean=(2+6)/2=4 and variance=(4+12)/2=8.
    expectNear(value.value()->mean, 4.0, 0.0, 0.0);
    expectNear(value.value()->variance, 8.0, 0.0, 0.0);
}

TEST(ProfileBaselineModelTest, InterpolationWrapsFromSundayToMonday) {
    const auto created = model(
        {entry(timebase::DayType::SundayOrHoliday, 23, {8.0, 0.0}),
         entry(timebase::DayType::Weekday, 0, {4.0, 0.0})},
        minutes{15});
    ASSERT_TRUE(created.ok());
    const timebase::TimeBin bin{
        sys_seconds{sys_days{year{2024} / January / 7} + hours{23} + minutes{45}},
        minutes{15}};
    const auto value = created.value()->get()->residentChange(
        polygon, bin, timebase::DayType::SundayOrHoliday);

    ASSERT_TRUE(value.ok());
    //23:45 is one quarter from Sunday's 23:30 center to Monday's 00:30 center: 0.75*8 + 0.25*4 = 7.
    expectNear(value.value()->mean, 7.0, 0.0, 0.0);
}

TEST(ProfileBaselineModelTest, ResolvesNeighborDayTypeAtWeekdayToWeekendBoundary) {
    const auto created = model(
        {entry(timebase::DayType::Weekday, 23, {8.0, 0.0}),
         entry(timebase::DayType::Saturday, 0, {4.0, 0.0})},
        minutes{15},
        Interpolation::Linear,
        [](sys_seconds instant) {
            const weekday day{floor<days>(instant)};
            return day.iso_encoding() == 6
                ? timebase::DayType::Saturday
                : timebase::DayType::Weekday;
        });
    ASSERT_TRUE(created.ok());
    const timebase::TimeBin bin{
        sys_seconds{sys_days{year{2024} / January / 5} + hours{23} + minutes{45}},
        minutes{15}};
    const auto value = created.value()->get()->residentChange(
        polygon, bin, timebase::DayType::Weekday);

    ASSERT_TRUE(value.ok());
    //Friday 23:45 is one quarter between slot centers: 0.75*8 + 0.25*4 = 7 using Saturday's own day type.
    expectNear(value.value()->mean, 7.0, 0.0, 0.0);
}

TEST(ProfileBaselineModelTest, RejectsSlotWidthNotMultipleOfCadenceWithBothValues) {
    const auto created = ProfileBaselineModel::create(
        BaselineTable{{}}, ProfileSlotWidth{hours{1}}, ProfileBinLength{minutes{40}});

    ASSERT_FALSE(created.ok());
    ASSERT_NE(created.error(), nullptr);
    EXPECT_EQ(created.error()->code, common::Error::Code::InvalidArgument);
    EXPECT_NE(created.error()->message.find("3600"), std::string::npos);
    EXPECT_NE(created.error()->message.find("2400"), std::string::npos);
}

TEST(ProfileBaselineModelTest, StepModeIsConstantWithinSlotAndJumpsAtEdge) {
    const auto created = model(
        {entry(timebase::DayType::Weekday, 0, {3.0, 0.0}),
         entry(timebase::DayType::Weekday, 1, {9.0, 0.0})},
        minutes{30},
        Interpolation::Step);
    ASSERT_TRUE(created.ok());
    const sys_seconds monday{sys_days{year{2024} / January / 8}};
    const auto first = created.value()->get()->residentChange(
        polygon, {monday + minutes{30}, minutes{30}}, timebase::DayType::Weekday);
    const auto stillFirst = created.value()->get()->residentChange(
        polygon, {monday + minutes{45}, minutes{30}}, timebase::DayType::Weekday);
    const auto second = created.value()->get()->residentChange(
        polygon, {monday + hours{1}, minutes{30}}, timebase::DayType::Weekday);

    ASSERT_TRUE(first.ok());
    ASSERT_TRUE(stillFirst.ok());
    ASSERT_TRUE(second.ok());
    //Slot 0 remains 3 inside its hour; at the 01:00 boundary slot 1 becomes 9.
    expectNear(first.value()->mean, 3.0, 0.0, 0.0);
    expectNear(stillFirst.value()->mean, 3.0, 0.0, 0.0);
    expectNear(second.value()->mean, 9.0, 0.0, 0.0);
}

}  // namespace parkere::math::baseline
