/**
 * @file fintraffic_facility_source.cpp
 * @brief Implements the Fintraffic parking-facility source.
 */

#include "backend/adapters/fintraffic_facility_source.hpp"

#include "json.hpp"

#include <cmath>
#include <set>
#include <string>
#include <unordered_map>

namespace parkere::backend {
namespace {

using Json = nlohmann::json;
using parkere::parking::ParkingFacilityData;
constexpr const char* baseUrl = "https://parking.fintraffic.fi/api/v1/";
constexpr int pageSize = 200;

/**
 * @brief Fetches and parses a JSON response.
 * @param http HTTP transport.
 * @param url Absolute request URL.
 * @return Parsed JSON or the transport/parse error.
 */
Result<Json> fetchJson(IHttpClient& http, const std::string& url) {
    static const HeaderMap headers{{"Accept", "application/json"}, {"User-Agent", "parkere/0.1"}};
    const auto response = http.get(url, headers);
    if (!response.ok())
        return *response.error();
    try {
        return Json::parse(*response.value());
    } catch (const Json::parse_error&) {
        return Error{Error::Code::InvalidArgument, "Fintraffic returned malformed JSON"};
    }
}

/**
 * @brief Fetches every page in a Fintraffic collection.
 * @param http HTTP transport.
 * @param name Collection endpoint name.
 * @return Combined collection entries or an error.
 */
Result<Json> fetchCollection(IHttpClient& http, const std::string& name) {
    Json all = Json::array();
    for (int offset = 0; offset < 100000; offset += pageSize) {
        const auto page = fetchJson(http, std::string(baseUrl) + name + "?limit="
            + std::to_string(pageSize) + "&offset=" + std::to_string(offset));
        if (!page.ok())
            return *page.error();
        const Json& value = *page.value();
        if (!value.is_object() || !value.contains("results") || !value["results"].is_array()
            || !value.contains("hasMore") || !value["hasMore"].is_boolean()) {
            return Error{Error::Code::InvalidArgument, "Fintraffic " + name + " page is invalid"};
        }
        const auto& results = value["results"];
        if (value["hasMore"].get<bool>() && results.empty())
            return Error{Error::Code::InvalidArgument, "Fintraffic " + name + " pagination stalled"};
        for (const auto& item : results)
            all.push_back(item);
        if (!value["hasMore"].get<bool>())
            return all;
    }
    return Error{Error::Code::InvalidArgument, "Fintraffic " + name + " pagination limit exceeded"};
}

} // namespace

/** @brief Fetches facilities for the configured city. */
Result<std::vector<ParkingFacilityData>> FintrafficFacilitySource::fetchFacilities() {
    return fetchFacilities(city_);
}

/**
 * @brief Fetches facilities selected for one city.
 * @param selectedCity City whose hubs and facilities are returned.
 * @return Facilities with utilization data when available, or an error.
 */
Result<std::vector<ParkingFacilityData>> FintrafficFacilitySource::fetchFacilities(City selectedCity) {
    const auto hubs = fetchCollection(http_, "hubs");
    if (!hubs.ok())
        return *hubs.error();
    const auto facilities = fetchCollection(http_, "facilities");
    if (!facilities.ok())
        return *facilities.error();
    const auto utilizations = fetchJson(http_, std::string(baseUrl) + "utilizations");
    if (!utilizations.ok())
        return *utilizations.error();

    try {
        std::set<int> selectedIds;
        for (const auto& hub : *hubs.value()) {
            if (!hub.is_object())
                return Error{Error::Code::InvalidArgument, "Fintraffic hub is invalid"};
            std::string cityName;
            const auto address = hub.find("address");
            if (address != hub.end() && !address->is_null()) {
                if (!address->is_object())
                    return Error{Error::Code::InvalidArgument, "Fintraffic hub address is invalid"};
                const auto city = address->find("city");
                if (city != address->end() && !city->is_null()) {
                    if (!city->is_object())
                        return Error{Error::Code::InvalidArgument, "Fintraffic hub city is invalid"};
                    cityName = city->value("fi", std::string{});
                }
            }

            bool matchesCity = cityName == (selectedCity == City::Helsinki ? "Helsinki" : "Tampere");
            if (selectedCity == City::Tampere && cityName.empty()) {
                const auto name = hub.find("name");
                if (name != hub.end() && name->is_object()) {
                    const std::string finnishName = name->value("fi", std::string{});
                    matchesCity = finnishName == "Tampere" || finnishName.starts_with("Tampere, ");
                }
            }
            if (!matchesCity)
                continue;
            if (!hub.contains("facilityIds") || !hub["facilityIds"].is_array())
                return Error{Error::Code::InvalidArgument, "Fintraffic hub facility IDs are invalid"};
            for (const auto& id : hub["facilityIds"])
                selectedIds.insert(id.get<int>());
        }

        std::vector<ParkingFacilityData> result;
        std::unordered_map<int, std::size_t> indexes;
        for (const auto& item : *facilities.value()) {
            if (!item.is_object() || !item.contains("id") || !item["id"].is_number_integer())
                return Error{Error::Code::InvalidArgument, "Fintraffic facility ID is invalid"};
            const int id = item["id"].get<int>();
            if (!selectedIds.contains(id) || item.value("type", std::string{}) != "CAR")
                continue;
            const auto& geometry = item.at("location");
            const auto& box = geometry.at("bbox");
            if (!box.is_array() || box.size() != 4)
                return Error{Error::Code::InvalidArgument, "Fintraffic facility bounding box is invalid"};
            const double lon = (box.at(0).get<double>() + box.at(2).get<double>()) / 2;
            const double lat = (box.at(1).get<double>() + box.at(3).get<double>()) / 2;
            if (!std::isfinite(lon) || !std::isfinite(lat)
                || lon < -180 || lon > 180 || lat < -90 || lat > 90)
                return Error{Error::Code::InvalidArgument, "Fintraffic facility coordinates are invalid"};

            ParkingFacilityData facility;
            facility.id = parkere::parking::ParkingFacilityId{
                "fintraffic:" + std::to_string(id)};
            facility.name = item.at("name").value("fi", std::string{});
            if (facility.name.empty())
                return Error{Error::Code::InvalidArgument, "Fintraffic facility name is missing"};
            facility.position = {lon, lat};
            facility.status = item.value("status", std::string{});
            const auto capacity = item.find("builtCapacity");
            if (capacity != item.end() && capacity->is_object() && capacity->contains("CAR")) {
                const int value = capacity->at("CAR").get<int>();
                if (value < 0)
                    return Error{Error::Code::InvalidArgument, "Fintraffic facility capacity is invalid"};
                facility.capacity = value;
            }
            if (!indexes.emplace(id, result.size()).second)
                return Error{Error::Code::InvalidArgument, "Fintraffic facility ID is duplicated"};
            result.push_back(std::move(facility));
        }
        if (!utilizations.value()->is_array())
            return Error{Error::Code::InvalidArgument, "Fintraffic utilization response is invalid"};
        for (const auto& item : *utilizations.value()) {
            if (!item.is_object() || !item.contains("facilityId")
                || !item["facilityId"].is_number_integer())
                return Error{Error::Code::InvalidArgument, "Fintraffic utilization facility ID is invalid"};
            const auto found = indexes.find(item["facilityId"].get<int>());
            if (found == indexes.end() || item.value("capacityType", std::string{}) != "CAR"
                || item.value("usage", std::string{}) != "PARK_AND_RIDE")
                continue;
            auto& facility = result[found->second];
            if (facility.spacesAvailable)
                return Error{Error::Code::InvalidArgument, "Fintraffic utilization is duplicated"};
            const int available = item.at("spacesAvailable").get<int>();
            const int capacity = item.at("capacity").get<int>();
            if (available < 0 || capacity < 0 || available > capacity)
                return Error{Error::Code::InvalidArgument, "Fintraffic utilization counts are invalid"};
            facility.spacesAvailable = available;
            facility.reportedCapacity = capacity;
            facility.utilizationTime = item.at("timestamp").get<std::string>();
            facility.openNow = item.at("openNow").get<bool>();
            facility.usage = "Park and ride";
        }
        return result;
    } catch (const Json::exception& error) {
        return Error{Error::Code::InvalidArgument,
                     std::string("Fintraffic response has invalid fields: ") + error.what()};
    }
}

} // namespace parkere::backend
