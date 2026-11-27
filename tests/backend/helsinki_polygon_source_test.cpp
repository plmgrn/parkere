#include "backend/adapters/helsinki/helsinki_polygon_source.hpp"
#include "third_party/json.hpp"
#include "logger.hpp"

#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

namespace parkere::backend {
namespace {

class TestHttpClient final : public IHttpClient {
public:
    explicit TestHttpClient(std::vector<std::string> responses)
        : responses_(std::move(responses)) {}

    Result<std::string> get(const std::string& url, const HeaderMap&) override {
        urls.push_back(url);
        if (urls.size() > responses_.size())
            return Error{Error::Code::InvalidArgument, "Unexpected HTTP request"};
        return responses_[urls.size() - 1];
    }

    std::vector<std::string> urls;

private:
    std::vector<std::string> responses_;
};

class TestLogger final : public parkere::common::ILogger {
public:
    void log(parkere::common::LogLevel, std::string_view) override {}
};

using json = nlohmann::json;

json feature(int id, int parkingClass, const json& type, const json& capacity) {
    return {
        {"type", "Feature"},
        {"id", "Pysakointipaikat_alue." + std::to_string(id)},
        {"properties", {{"id", id}, {"luokka", parkingClass}, {"tyyppi", type},
                        {"paikat_ala", capacity}}},
        {"geometry", {{"type", "MultiPolygon"},
                      {"coordinates", json::parse(R"([[[[24.9,60.1],[24.91,60.1],[24.91,60.11],[24.9,60.1]]]])")}}}
    };
}

#ifdef FALSE
const std::string kSingleAreaResponse = R"({
    "type": "FeatureCollection",
    "features": [{
        "id": "mixed-ring",
        "properties": {"capacity_estimate": 12},
        "geometry": {
            "type": "MultiPolygon",
            "coordinates": [[[
                [24.8910, 60.1600],
                [24.8920, 60.1600],
                [24.8920, 60.1610],
                [24.8910, 60.1600]
            ]]]
        }
    }]
})";

TEST(HelsinkiPolygonSource, usesNameFromTable) {
    TestHttpClient http{kSingleAreaResponse};
    const AreaNameTable names{{"mixed-ring", "Testikatu 1"}};
    HelsinkiPolygonSource source{http, names};

    const Result<std::vector<ParkingPolygon>> result = source.fetchPolygons();

    ASSERT_TRUE(result.ok()) << result.error()->message;
    ASSERT_EQ(result.value()->size(), 1U);
    EXPECT_EQ(result.value()->front().id, "mixed-ring");
    EXPECT_EQ(result.value()->front().displayName, "Testikatu 1");
}


TEST(HelsinkiPolygonSource, fallsBackToShortIdWhenNameMissing) {
    TestHttpClient http{kSingleAreaResponse};
    const AreaNameTable names;
    HelsinkiPolygonSource source{http, names};

    const Result<std::vector<ParkingPolygon>> result = source.fetchPolygons();

    ASSERT_TRUE(result.ok()) << result.error()->message;
    ASSERT_EQ(result.value()->size(), 1U);
    EXPECT_EQ(result.value()->front().displayName, "Parking area mixed-ri");
#endif

std::string page(std::size_t matched, const json& features) {
    return json{{"type", "FeatureCollection"}, {"numberMatched", matched},
                {"numberReturned", features.size()}, {"features", features}}.dump();
}

TEST(HelsinkiPolygonSource, skipsCollinearMultiPolygonComponent) {
    const std::string response = R"({
        "type": "FeatureCollection",
        "numberMatched": 1,
        "numberReturned": 1,
        "features": [{
            "id": "mixed-ring",
            "properties": {"id": 1, "luokka": 1, "tyyppi": null, "paikat_ala": 12},
            "geometry": {
                "type": "MultiPolygon",
                "coordinates": [
                    [[
                        [24.89009041385311, 60.1593037672762],
                        [24.890004384494983, 60.1592822470341],
                        [24.890047399492836, 60.15929300724766],
                        [24.89009041385311, 60.1593037672762]
                    ]],
                    [[
                        [24.8910, 60.1600],
                        [24.8920, 60.1600],
                        [24.8920, 60.1610],
                        [24.8910, 60.1600]
                    ]]
                ]
            }
        }]
    })";
    TestHttpClient http{{response}};
    TestLogger logger;
    HelsinkiPolygonSource source{http, logger};

    const Result<std::vector<ParkingAreaData>> result = source.fetchAreas();

    ASSERT_TRUE(result.ok()) << result.error()->message;
    ASSERT_EQ(result.value()->size(), 1U);
    EXPECT_EQ(result.value()->front().polygon.id.value(), "mixed-ring");
    EXPECT_EQ(result.value()->front().polygon.vertices.size(), 3U);
}

TEST(HelsinkiPolygonSource, loadsCarAreasAcrossPagesAndKeepsUnknownCapacity) {
    TestHttpClient http{{
        page(7, json::array({feature(1, 6, nullptr, 25), feature(2, 0, "Inva", nullptr),
                             feature(3, 0, "Pysäköintikielto", 0)})),
        page(7, json::array({feature(4, 8, "Sähköpotkulauta", 4),
                             feature(5, 1, "", 0), feature(6, 0, "Taxi, lataus", 2),
                             feature(7, 0, "Sähköauto", 1)}))
    }};
    TestLogger logger;
    HelsinkiPolygonSource source{http, logger};

    const auto result = source.fetchAreas();

    ASSERT_TRUE(result.ok()) << result.error()->message;
    ASSERT_EQ(result.value()->size(), 5U);
    ASSERT_TRUE(result.value()->at(0).helsinkiParkingInfo);
    EXPECT_EQ(result.value()->at(0).helsinkiParkingInfo->classification,
              parkere::parking::HelsinkiParkingClass::PaidWithoutResidentOrBusinessPermit);
    EXPECT_EQ(result.value()->at(0).polygon.capacity, 25.0);
    EXPECT_FALSE(result.value()->at(1).polygon.capacity);
    EXPECT_NE(result.value()->at(1).name.find("Inva"), std::string::npos);
    EXPECT_FALSE(result.value()->at(2).polygon.capacity);
    EXPECT_EQ(result.value()->at(3).polygon.capacity, 2.0);
    EXPECT_NE(result.value()->at(3).name.find("Taxi"), std::string::npos);
    EXPECT_NE(result.value()->at(4).name.find("Sähköauto"), std::string::npos);
    ASSERT_EQ(http.urls.size(), 2U);
    EXPECT_NE(http.urls[0].find("srsName=EPSG%3A4326"), std::string::npos);
    EXPECT_NE(http.urls[1].find("startIndex=3"), std::string::npos);
}

TEST(HelsinkiPolygonSource, excludesUnknownAndProhibitedTypesEvenWithCarClass) {
    TestHttpClient http{{page(4, json::array({feature(1, 8, "Pysäköintikielto", 2),
                                              feature(2, 0, "", nullptr),
                                              feature(3, 6, "unrecognized", 5),
                                              feature(4, 11, "", 3)}))}};
    TestLogger logger;
    HelsinkiPolygonSource source{http, logger};

    const auto result = source.fetchAreas();

    ASSERT_TRUE(result.ok()) << result.error()->message;
    ASSERT_EQ(result.value()->size(), 1U);
    EXPECT_EQ(result.value()->front().polygon.id.value(), "Pysakointipaikat_alue.4");
}

TEST(HelsinkiPolygonSource, rejectsInconsistentOrUnorderedPages) {
    TestHttpClient inconsistent{{
        page(2, json::array({feature(1, 1, nullptr, 1)})),
        page(3, json::array({feature(2, 1, nullptr, 1)}))
    }};
    TestLogger logger;
    HelsinkiPolygonSource source{inconsistent, logger};
    EXPECT_FALSE(source.fetchAreas().ok());

    TestHttpClient unordered{{page(2, json::array({feature(2, 1, nullptr, 1),
                                                    feature(1, 1, nullptr, 1)}))}};
    HelsinkiPolygonSource unorderedSource{unordered, logger};
    EXPECT_FALSE(unorderedSource.fetchAreas().ok());
}

TEST(HelsinkiPolygonSource, rejectsInvalidCapacityAndMalformedJson) {
    TestHttpClient invalid{{page(1, json::array({feature(1, 1, nullptr, -1)}))}};
    TestLogger logger;
    HelsinkiPolygonSource source{invalid, logger};
    EXPECT_FALSE(source.fetchAreas().ok());

    TestHttpClient malformed{{"not json"}};
    HelsinkiPolygonSource malformedSource{malformed, logger};
    EXPECT_FALSE(malformedSource.fetchAreas().ok());
}

} // namespace
} // namespace parkere::backend
