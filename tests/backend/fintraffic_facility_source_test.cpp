#include "backend/adapters/fintraffic_facility_source.hpp"

#include <gtest/gtest.h>
#include <string>

namespace parkere::backend {
namespace {

class FixtureHttp final : public IHttpClient {
public:
    bool failUtilizations = false;
    bool invalidCounts = false;
    Result<std::string> get(const std::string& url, const HeaderMap& headers) override {
        EXPECT_EQ(headers.at("Accept"), "application/json");
        if (url.find("hubs?") != std::string::npos) {
            if (url.find("offset=200") != std::string::npos)
                return std::string(R"({"results":[{"address":{"city":{"fi":"Espoo"}},"facilityIds":[3]}],"hasMore":false})");
            return std::string(R"({"results":[{"address":{"city":{"fi":"Helsinki"}},"facilityIds":[1,2,4]},
                {"address":null,"facilityIds":[3]}],"hasMore":true})");
        }
        if (url.find("facilities?") != std::string::npos)
            return std::string(R"({"results":[
                {"id":1,"type":"CAR","name":{"fi":"Station"},"status":"IN_OPERATION",
                 "location":{"bbox":[24.8,60.1,24.9,60.2]},"builtCapacity":{"CAR":100}},
                {"id":2,"type":"CAR","name":{"fi":"Other"},"status":"TEMPORARILY_CLOSED",
                 "location":{"bbox":[24.9,60.1,24.9,60.1]},"builtCapacity":{"CAR":10}},
                {"id":3,"type":"CAR","name":{"fi":"Espoo"},"location":{"bbox":[24,60,24,60]}},
                {"id":4,"type":"BICYCLE","name":{"fi":"Bikes"},"location":{"bbox":[24,60,24,60]}}
                ],"hasMore":false})");
        if (failUtilizations)
            return Error{Error::Code::MissingData, "offline"};
        if (invalidCounts)
            return std::string(R"([{"facilityId":1,"capacityType":"CAR","usage":"PARK_AND_RIDE",
                "timestamp":"2026-11-25T13:00:00+02:00","spacesAvailable":81,"capacity":80,"openNow":true}])");
        return std::string(R"([
            {"facilityId":1,"capacityType":"CAR","usage":"PARK_AND_RIDE",
             "timestamp":"2026-11-25T13:00:00+02:00","spacesAvailable":20,"capacity":80,"openNow":true},
            {"facilityId":1,"capacityType":"CAR","usage":"COMMERCIAL",
             "timestamp":"2026-11-25T13:00:00+02:00","spacesAvailable":5,"capacity":10,"openNow":true}
        ])");
    }
};

TEST(FintrafficFacilitySource, joinsHelsinkiHubsAndKeepsFacilitiesWithoutReadings) {
    FixtureHttp http;
    FintrafficFacilitySource source(http);
    const auto result = source.fetchHelsinkiFacilities();
    ASSERT_TRUE(result.ok()) << result.error()->message;
    ASSERT_EQ(result.value()->size(), 2U);
    const auto& reported = result.value()->at(0);
    EXPECT_EQ(reported.id.value(), "fintraffic:1");
    EXPECT_NEAR(reported.position.lon, 24.85, 0.00001);
    EXPECT_NEAR(reported.position.lat, 60.15, 0.00001);
    EXPECT_EQ(reported.capacity, 100);
    EXPECT_EQ(reported.spacesAvailable, 20);
    EXPECT_EQ(reported.reportedCapacity, 80);
    EXPECT_TRUE(reported.openNow.value());
    EXPECT_FALSE(result.value()->at(1).spacesAvailable.has_value());
    EXPECT_EQ(result.value()->at(1).status, "TEMPORARILY_CLOSED");
}

TEST(FintrafficFacilitySource, propagatesUtilizationFailures) {
    FixtureHttp http;
    http.failUtilizations = true;
    FintrafficFacilitySource source(http);
    const auto result = source.fetchHelsinkiFacilities();
    ASSERT_FALSE(result.ok());
    EXPECT_EQ(result.error()->message, "offline");
}

TEST(FintrafficFacilitySource, rejectsInvalidAvailabilityCounts) {
    FixtureHttp http;
    http.invalidCounts = true;
    FintrafficFacilitySource source(http);
    const auto result = source.fetchHelsinkiFacilities();
    ASSERT_FALSE(result.ok());
    EXPECT_NE(result.error()->message.find("counts"), std::string::npos);
}

} // namespace
} // namespace parkere::backend
