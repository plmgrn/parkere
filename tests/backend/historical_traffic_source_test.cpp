#include "backend/historical/helsinki_csv_traffic_source.hpp"
#include "backend/historical/historical_traffic_bin.hpp"
#include "backend/historical/historical_estimator.hpp"
#include "backend/historical/historical_replay.hpp"

#include <algorithm>
#include <chrono>
#include <filesystem>

#include <gtest/gtest.h>

namespace parkere::backend {
namespace {

using namespace std::chrono;

const std::filesystem::path fixture =
    std::filesystem::path{PARKERE_TEST_SOURCE_DIR} / "backend" / "fixtures" / "historical_traffic.csv";

class TestHistoricalMapper final : public ISensorPolygonMapper {
public:
    Result<SensorPolygonWeights> build(
        std::span<const DirectedSensor> sensors,
        std::span<const ParkingPolygon>) const override {
        SensorPolygonWeights::WeightMap arrivals;
        for (const auto& sensor : sensors)
            arrivals.emplace(SensorPolygonWeights::SensorKey{sensor.id, sensor.direction},
                             std::vector<parkere::math::attribution::WeightEntry>{{0U, 1.0}});
        return SensorPolygonWeights{std::move(arrivals), {}};
    }
};

class TestHistoricalDayContext final : public IDayContextProvider {
public:
    Result<DayType> dayTypeFor(const TimeBin&) override {
        if (fail)
            return Error{Error::Code::MissingData, "Day context unavailable"};
        return DayType::Weekday;
    }

    bool fail{false};
};

TEST(HistoricalTrafficSource, loadsProfilesAndAppliesExplicitYearPolicy) {
    LazyHelsinkiCsvTrafficSource source{fixture};

    const auto exact = source.lookup(2024, 14 * 60, HistoricalYearPolicy::SameYear);
    ASSERT_TRUE(exact.ok());
    ASSERT_EQ(exact.value()->size(), 1U);
    EXPECT_EQ(exact.value()->front().year, 2024);
    EXPECT_DOUBLE_EQ(exact.value()->front().vehiclesPerHour, 120.0);

    const auto peak = source.lookup(2024, 15 * 60 + 10, HistoricalYearPolicy::SameYear);
    ASSERT_TRUE(peak.ok());
    ASSERT_EQ(peak.value()->size(), 1U);
    EXPECT_EQ(peak.value()->front().durationMinutes, 15);
    EXPECT_DOUBLE_EQ(peak.value()->front().vehiclesPerHour, 160.0);

    const auto hourEnd = source.lookup(2024, 14 * 60 + 59, HistoricalYearPolicy::SameYear);
    ASSERT_TRUE(hourEnd.ok());
    ASSERT_EQ(hourEnd.value()->size(), 1U);
    EXPECT_DOUBLE_EQ(hourEnd.value()->front().vehiclesPerHour, 120.0);
    const auto missingQuarter = source.lookup(2024, 15 * 60 + 15, HistoricalYearPolicy::SameYear);
    ASSERT_TRUE(missingQuarter.ok());
    EXPECT_TRUE(missingQuarter.value()->empty());

    const auto nearest = source.lookup(2024, 14 * 60, HistoricalYearPolicy::NearestAvailable);
    ASSERT_TRUE(nearest.ok());
    ASSERT_EQ(nearest.value()->size(), 2U);
    EXPECT_EQ(nearest.value()->at(0).year, 2024);
    EXPECT_EQ(nearest.value()->at(1).year, 2022);
    EXPECT_FALSE(nearest.value()->at(1).direction.has_value());
}

TEST(HistoricalTrafficSource, reportsMissingFile) {
    LazyHelsinkiCsvTrafficSource source{fixture / "missing.csv"};
    const auto result = source.lookup(2024, 0, HistoricalYearPolicy::SameYear);
    ASSERT_FALSE(result.ok());
    EXPECT_EQ(result.error()->code, Error::Code::MissingData);
}

TEST(HistoricalTrafficSource, resolvesUtcBinsInSourceLocalTimeAndPreservesProfiles) {
    LazyHelsinkiCsvTrafficSource source{fixture};
    for (const auto start : {
             sys_seconds{sys_days{year{2024} / June / 15} + hours{11}},
             sys_seconds{sys_days{year{2024} / January / 15} + hours{12}}}) {
        const TimeBin bin{start, minutes{5}};
        const auto result = lookupHistoricalTrafficBin(source, bin, HistoricalYearPolicy::SameYear);
        ASSERT_TRUE(result.ok()) << result.error()->message;
        ASSERT_EQ(result.value()->profiles.size(), 1U);
        EXPECT_EQ(result.value()->bin.start, start);
        EXPECT_EQ(result.value()->profiles.front().year, 2024);
        EXPECT_EQ(result.value()->profiles.front().source,
                  "https://hri.fi/data/fi/dataset/liikennemaarat-helsingissa/"
                  "resource/a652b375-548a-4ebe-a396-18500595244f");
        EXPECT_DOUBLE_EQ(result.value()->profiles.front().vehiclesPerHour, 120.0);
    }

    const TimeBin newYear{
        sys_days{year{2023} / December / 31} + hours{22}, minutes{5}};
    const auto result = lookupHistoricalTrafficBin(source, newYear, HistoricalYearPolicy::SameYear);
    ASSERT_TRUE(result.ok()) << result.error()->message;
    ASSERT_EQ(result.value()->profiles.size(), 1U);
    EXPECT_EQ(result.value()->profiles.front().year, 2024);
}

TEST(HistoricalTrafficSource, rejectsBinsNotFullyCoveredByProfile) {
    LazyHelsinkiCsvTrafficSource source{fixture};
    const TimeBin spanning{
        sys_days{year{2024} / June / 15} + hours{11} + minutes{59}, minutes{5}};
    const auto result = lookupHistoricalTrafficBin(source, spanning, HistoricalYearPolicy::SameYear);
    ASSERT_FALSE(result.ok());
    EXPECT_EQ(result.error()->code, Error::Code::MissingData);

    const TimeBin absent{
        sys_days{year{2023} / June / 15} + hours{11}, minutes{5}};
    const auto missing = lookupHistoricalTrafficBin(source, absent, HistoricalYearPolicy::SameYear);
    ASSERT_TRUE(missing.ok());
    EXPECT_TRUE(missing.value()->profiles.empty());

    const TimeBin clockChange{
        sys_days{year{2024} / March / 31} + minutes{58}, minutes{5}};
    const auto discontinuous = lookupHistoricalTrafficBin(
        source, clockChange, HistoricalYearPolicy::SameYear);
    ASSERT_FALSE(discontinuous.ok());
    EXPECT_EQ(discontinuous.error()->code, Error::Code::MissingData);
}

TEST(HistoricalTrafficSource, adaptsOnlyProfilesWithMatchingSourceYearAndResolvedDirection) {
    LazyHelsinkiCsvTrafficSource source{fixture};
    const TimeBin bin{sys_days{year{2024} / June / 15} + hours{11}, minutes{5}};
    const auto lookup = lookupHistoricalTrafficBin(source, bin, HistoricalYearPolicy::NearestAvailable);
    ASSERT_TRUE(lookup.ok());
    ASSERT_EQ(lookup.value()->profiles.size(), 2U);
    const auto& profile = lookup.value()->profiles.front();

    const std::vector<HistoricalSensorMetadata> metadata{
        {profile.source, profile.stationId, 1, 2024, {24.94, 60.17}, 90.0}};
    const auto adapted = adaptHistoricalTrafficBin(*lookup.value(), metadata);
    ASSERT_TRUE(adapted.ok());
    ASSERT_EQ(adapted.value()->flows.size(), 1U);
    ASSERT_EQ(adapted.value()->sensors.size(), 1U);
    ASSERT_EQ(adapted.value()->profiles.size(), 1U);
    ASSERT_EQ(adapted.value()->limitations.size(), 1U);
    EXPECT_EQ(adapted.value()->flows.front().sensorId, adapted.value()->sensors.front().id);
    EXPECT_EQ(adapted.value()->flows.front().quality, parkere::math::traffic::DataQuality::Profile);
    EXPECT_DOUBLE_EQ(adapted.value()->flows.front().rate.value(), 120.0);
    EXPECT_DOUBLE_EQ(adapted.value()->sensors.front().headingDeg.value(), 90.0);
    EXPECT_EQ(adapted.value()->profiles.front().year, 2024);

    const std::vector<HistoricalSensorMetadata> wrongSource{
        {"another source", profile.stationId, 1, 2024, {24.94, 60.17}, 90.0}};
    const auto unavailable = adaptHistoricalTrafficBin(*lookup.value(), wrongSource);
    ASSERT_TRUE(unavailable.ok());
    EXPECT_TRUE(unavailable.value()->flows.empty());
    EXPECT_FALSE(unavailable.value()->limitations.empty());
}

TEST(HistoricalTrafficSource, rejectsDuplicateOrInvalidSensorMetadata) {
    LazyHelsinkiCsvTrafficSource source{fixture};
    const TimeBin bin{sys_days{year{2024} / June / 15} + hours{11}, minutes{5}};
    const auto lookup = lookupHistoricalTrafficBin(source, bin, HistoricalYearPolicy::SameYear);
    ASSERT_TRUE(lookup.ok());
    const auto& profile = lookup.value()->profiles.front();
    const HistoricalSensorMetadata sensor{
        profile.source, profile.stationId, 1, 2024, {24.94, 60.17}, 90.0};
    const auto duplicate = adaptHistoricalTrafficBin(*lookup.value(), {sensor, sensor});
    ASSERT_FALSE(duplicate.ok());
    EXPECT_EQ(duplicate.error()->code, Error::Code::InvalidArgument);

    auto invalidSensor = sensor;
    invalidSensor.headingDegrees = 360.0;
    const auto invalid = adaptHistoricalTrafficBin(*lookup.value(), {invalidSensor});
    ASSERT_FALSE(invalid.ok());
    EXPECT_EQ(invalid.error()->code, Error::Code::InvalidArgument);
}

TEST(HistoricalReplay, runsAdaptedProfilesInOrderWithIsolatedState) {
    LazyHelsinkiCsvTrafficSource source{fixture};
    const auto start = sys_seconds{sys_days{year{2024} / June / 15} + hours{4}};
    std::vector<StepInput> steps;
    std::vector<DirectedSensor> sensors;
    for (const auto offset : {minutes{0}, minutes{5}}) {
        const TimeBin bin{start + offset, minutes{5}};
        const auto lookup = lookupHistoricalTrafficBin(source, bin, HistoricalYearPolicy::SameYear);
        ASSERT_TRUE(lookup.ok());
        const auto& profile = lookup.value()->profiles.front();
        const auto adapted = adaptHistoricalTrafficBin(
            *lookup.value(), {{profile.source, profile.stationId, 1, 2024, {24.94, 60.17}, 90.0}});
        ASSERT_TRUE(adapted.ok());
        sensors = adapted.value()->sensors;
        steps.push_back({bin, DayType::Weekday, adapted.value()->flows});
    }

    const ParkingPolygon polygon{"area", {24.94, 60.17}, 100.0, {}, {}};
    const SensorPolygonWeights weights{
        {{{sensors.front().id, 1}, {{0U, 1.0}}}}, {}};
    const auto replay = replayHistorical(steps, {polygon}, weights, EngineConfig{});
    ASSERT_TRUE(replay.ok()) << replay.error()->message;
    ASSERT_EQ(replay.value()->lastStep.estimates.size(), 1U);
    EXPECT_DOUBLE_EQ(replay.value()->lastStep.estimates.front().cumulativeNet.mean, 20.0);
    EXPECT_DOUBLE_EQ(replay.value()->lastStep.estimates.front().provenance.profileShare, 1.0);
    EXPECT_TRUE(replay.value()->usedProfiles);
    EXPECT_EQ(replay.value()->binsWithMissingInputs, 0U);
    const auto again = replayHistorical(steps, {polygon}, weights, EngineConfig{});
    ASSERT_TRUE(again.ok());
    EXPECT_DOUBLE_EQ(again.value()->lastStep.estimates.front().cumulativeNet.mean, 20.0);

    auto missingSteps = steps;
    missingSteps[1].flows.clear();
    const auto missing = replayHistorical(missingSteps, {polygon}, weights, EngineConfig{});
    ASSERT_TRUE(missing.ok());
    EXPECT_EQ(missing.value()->binsWithMissingInputs, 1U);
    EXPECT_TRUE(missing.value()->usedProfiles);
    EXPECT_DOUBLE_EQ(missing.value()->lastStep.estimates.front().cumulativeNet.mean, 10.0);

    steps[1].bin.start += minutes{5};
    const auto gap = replayHistorical(steps, {polygon}, weights, EngineConfig{});
    ASSERT_FALSE(gap.ok());
    EXPECT_EQ(gap.error()->code, Error::Code::InvalidArgument);
}

TEST(HistoricalEstimator, joinsSourceMapperReplayAndProjectionWithCoverage) {
    LazyHelsinkiCsvTrafficSource source{fixture};
    TestHistoricalMapper mapper;
    TestHistoricalDayContext dayContext;
    HistoricalEstimator estimator{source, mapper, dayContext, EngineConfig{}};
    const auto start = sys_seconds{sys_days{year{2024} / June / 15} + hours{4}};
    const auto profile = lookupHistoricalTrafficBin(
        source, {start, minutes{5}}, HistoricalYearPolicy::SameYear);
    ASSERT_TRUE(profile.ok());
    ASSERT_EQ(profile.value()->profiles.size(), 1U);
    const auto& record = profile.value()->profiles.front();
    const std::vector<HistoricalSensorMetadata> metadata{
        {record.source, record.stationId, 1, 2024, {24.94, 60.17}, 90.0}};
    const std::vector<ParkingPolygon> polygons{
        {"covered", {24.94, 60.17}, 100.0, {}, {}},
        {"uncovered", {24.95, 60.17}, 100.0, {}, {}}};

    const auto result = estimator.calculate(
        start + minutes{5}, polygons, metadata, HistoricalYearPolicy::SameYear);
    ASSERT_TRUE(result.ok()) << result.error()->message;
    EXPECT_EQ(result.value()->snapshot.bin.start, start + minutes{5});
    ASSERT_EQ(result.value()->snapshot.polygons.size(), 2U);
    ASSERT_TRUE(result.value()->snapshot.polygons[0].score.has_value());
    EXPECT_DOUBLE_EQ(*result.value()->snapshot.polygons[0].score, 20.0);
    EXPECT_DOUBLE_EQ(result.value()->snapshot.polygons[0].profileShare, 1.0);
    EXPECT_FALSE(result.value()->snapshot.polygons[1].score.has_value());
    ASSERT_EQ(result.value()->profileSources.size(), 1U);
    EXPECT_EQ(result.value()->profileSources.front(), std::make_pair(record.source, 2024));
    EXPECT_EQ(result.value()->binsWithMissingInputs, 0U);
    EXPECT_FALSE(result.value()->limitations.empty());

    const auto limited = estimator.calculate(
        start + minutes{15}, polygons, metadata, HistoricalYearPolicy::SameYear);
    ASSERT_TRUE(limited.ok()) << limited.error()->message;
    EXPECT_EQ(limited.value()->binsWithMissingInputs, 1U);
    ASSERT_TRUE(limited.value()->snapshot.polygons[0].score.has_value());
    EXPECT_DOUBLE_EQ(*limited.value()->snapshot.polygons[0].score, 30.0);
    EXPECT_NE(std::find(limited.value()->limitations.begin(), limited.value()->limitations.end(),
                        "Some historical engine bins have missing inputs."),
              limited.value()->limitations.end());
}

TEST(HistoricalEstimator, reportsMissingMetadataAndDayContextErrors) {
    LazyHelsinkiCsvTrafficSource source{fixture};
    TestHistoricalMapper mapper;
    TestHistoricalDayContext dayContext;
    HistoricalEstimator estimator{source, mapper, dayContext, EngineConfig{}};
    const auto start = sys_seconds{sys_days{year{2024} / June / 15} + hours{4}};
    const std::vector<ParkingPolygon> polygons{{"area", {24.94, 60.17}, 100.0, {}, {}}};

    const auto unavailable = estimator.calculate(
        start, polygons, {}, HistoricalYearPolicy::SameYear);
    ASSERT_FALSE(unavailable.ok());
    EXPECT_EQ(unavailable.error()->code, Error::Code::MissingData);

    dayContext.fail = true;
    const auto dayError = estimator.calculate(start, polygons, {}, HistoricalYearPolicy::SameYear);
    ASSERT_FALSE(dayError.ok());
    EXPECT_EQ(dayError.error()->message, "Day context unavailable");
}

TEST(HistoricalEstimator, requiresExplicitCrossYearFallbackAndRetainsSourceYears) {
    LazyHelsinkiCsvTrafficSource source{fixture};
    TestHistoricalMapper mapper;
    TestHistoricalDayContext dayContext;
    HistoricalEstimator estimator{source, mapper, dayContext, EngineConfig{}};
    const auto sourceProfiles = source.lookup(2024, 7 * 60, HistoricalYearPolicy::SameYear);
    ASSERT_TRUE(sourceProfiles.ok());
    ASSERT_EQ(sourceProfiles.value()->size(), 1U);
    const auto& profile = sourceProfiles.value()->front();
    const std::vector<HistoricalSensorMetadata> metadata{
        {profile.source, profile.stationId, 1, 2024, {24.94, 60.17}, 90.0},
        {profile.source, profile.stationId, 1, 2022, {24.94, 60.17}, 90.0}};
    const std::vector<ParkingPolygon> polygons{{"area", {24.94, 60.17}, 100.0, {}, {}}};
    const auto requested = sys_seconds{sys_days{year{2023} / June / 15} + hours{11}};

    const auto exact = estimator.calculate(requested, polygons, metadata, HistoricalYearPolicy::SameYear);
    ASSERT_FALSE(exact.ok());
    EXPECT_EQ(exact.error()->code, Error::Code::MissingData);
    const auto fallback = estimator.calculate(
        requested, polygons, metadata, HistoricalYearPolicy::NearestAvailable);
    ASSERT_TRUE(fallback.ok()) << fallback.error()->message;
    ASSERT_EQ(fallback.value()->profileSources.size(), 2U);
    EXPECT_EQ(fallback.value()->profileSources[0], std::make_pair(profile.source, 2022));
    EXPECT_EQ(fallback.value()->profileSources[1], std::make_pair(profile.source, 2024));
    EXPECT_GT(fallback.value()->binsWithMissingInputs, 0U);
    EXPECT_NE(std::find(fallback.value()->limitations.begin(), fallback.value()->limitations.end(),
                        "Some profiles come from a different year than the requested bin."),
              fallback.value()->limitations.end());
}

} // namespace
} // namespace parkere::backend
