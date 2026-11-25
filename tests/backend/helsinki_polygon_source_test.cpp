#include "backend/adapters/helsinki_polygon_source.hpp"

#include <string>
#include <utility>

#include <gtest/gtest.h>

namespace parkere::backend {
namespace {

class TestHttpClient final : public IHttpClient {
public:
    explicit TestHttpClient(std::string response)
        : response_(std::move(response)) {}

    Result<std::string> get(const std::string&, const HeaderMap&) override {
        return response_;
    }

private:
    std::string response_;
};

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
}

TEST(HelsinkiPolygonSource, skipsCollinearMultiPolygonComponent) {
    const std::string response = R"({
        "type": "FeatureCollection",
        "features": [{
            "id": "mixed-ring",
            "properties": {"capacity_estimate": 12},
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
    TestHttpClient http{response};
    HelsinkiPolygonSource source{http};

    const Result<std::vector<ParkingPolygon>> result = source.fetchPolygons();

    ASSERT_TRUE(result.ok()) << result.error()->message;
    ASSERT_EQ(result.value()->size(), 1U);
    EXPECT_EQ(result.value()->front().id, "mixed-ring");
    EXPECT_EQ(result.value()->front().vertices.size(), 3U);
}

} // namespace
} // namespace parkere::backend
