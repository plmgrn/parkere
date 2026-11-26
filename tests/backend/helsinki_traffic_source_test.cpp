#include "backend/adapters/helsinki/helsinki_traffic_source.hpp"

#include <chrono>
#include <map>
#include <string>
#include <string_view>
#include <utility>

#include <gtest/gtest.h>

namespace parkere::backend {
namespace {

using Responses = std::map<std::string, std::string>;

class TestHttpClient final : public IHttpClient {
public:
    explicit TestHttpClient(Responses responses)
        : responses_(std::move(responses)) {}

    Result<std::string> get(const std::string& url, const HeaderMap&) override {
        const auto response = responses_.find(url);
        if (response == responses_.end())
            return Error{Error::Code::MissingData, "Unexpected test URL: " + url};
        return response->second;
    }

private:
    Responses responses_;
};

constexpr std::string_view kPointUrl =
    "https://lamapi.azurewebsites.net/api/Public/getAllPoints?api-version=1.0";
constexpr std::string_view kHourUrl =
    "https://lamapi.azurewebsites.net/api/Public/getHourById/62?api-version=1.0";

TEST(HelsinkiTrafficSource, buildsOneSensorForEachCardinalDirection) {
    TestHttpClient http{Responses{{std::string{kPointUrl}, R"([
        {
            "id": 62,
            "name": "HEL508 - Hakaniemen silta",
            "classifying": false,
            "longitude": "24.958575",
            "latitude": "60.178834"
        }
    ])"}}};
    HelsinkiTrafficSource source{http};

    const Result<std::vector<DirectedSensor>> result = source.fetchSensors();

    ASSERT_TRUE(result.ok()) << result.error()->message;
    ASSERT_EQ(result.value()->size(), 4U);
    EXPECT_EQ((*result.value())[0].id, "62");
    EXPECT_EQ((*result.value())[0].direction, 1);
    EXPECT_DOUBLE_EQ((*result.value())[0].headingDeg.value(), 0.0);
    EXPECT_EQ((*result.value())[1].direction, 2);
    EXPECT_DOUBLE_EQ((*result.value())[1].headingDeg.value(), 180.0);
    EXPECT_EQ((*result.value())[2].direction, 3);
    EXPECT_DOUBLE_EQ((*result.value())[2].headingDeg.value(), 90.0);
    EXPECT_EQ((*result.value())[3].direction, 4);
    EXPECT_DOUBLE_EQ((*result.value())[3].headingDeg.value(), 270.0);
}

TEST(HelsinkiTrafficSource, convertsFiveMinuteCountAndSummerLocalTime) {
    TestHttpClient http{Responses{
        {std::string{kPointUrl}, R"([
            {
                "id": 62,
                "name": "HEL508 - Hakaniemen silta",
                "classifying": false,
                "longitude": "24.958575",
                "latitude": "60.178834"
            }
        ])"},
        {std::string{kHourUrl}, R"([
            {
                "direction": "Etelään",
                "data": [
                    {"count": 12, "speed": 31, "time": "2026-07-15T14:05:00"}
                ]
            }
        ])"}}};
    HelsinkiTrafficSource source{http};
    const TimePoint binStart =
        std::chrono::sys_days{std::chrono::July / 15 / 2026}
        + std::chrono::hours{11} + std::chrono::minutes{5};
    const TimeBin bin{binStart, std::chrono::minutes{5}};

    const Result<std::vector<RawFlowObservation>> result = source.fetchBin(bin);

    ASSERT_TRUE(result.ok()) << result.error()->message;
    ASSERT_EQ(result.value()->size(), 1U);
    EXPECT_EQ(result.value()->front().sensorId, "62");
    EXPECT_EQ(result.value()->front().direction, 2);
    EXPECT_DOUBLE_EQ(result.value()->front().rate.value(), 144.0);
    EXPECT_EQ(result.value()->front().bin.start, binStart);
}

TEST(HelsinkiTrafficSource, skipsObservationsOutsideRequestedBin) {
    TestHttpClient http{Responses{
        {std::string{kPointUrl}, R"([
            {
                "id": 62,
                "longitude": 24.95,
                "latitude": 60.17
            }
        ])"},
        {std::string{kHourUrl}, R"([
            {
                "direction": "Pohjoiseen",
                "data": [
                    {"count": 8, "speed": 0, "time": "2026-01-15T14:00:00"}
                ]
            }
        ])"}}};
    HelsinkiTrafficSource source{http};
    const TimeBin bin{
        std::chrono::sys_days{std::chrono::January / 15 / 2026}
            + std::chrono::hours{12} + std::chrono::minutes{5},
        std::chrono::minutes{5}};

    const Result<std::vector<RawFlowObservation>> result = source.fetchBin(bin);

    ASSERT_TRUE(result.ok()) << result.error()->message;
    EXPECT_TRUE(result.value()->empty());
}

} // namespace
} // namespace parkere::backend
