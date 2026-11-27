/**
 * @file helsinki_traffic_source.cpp
 * @brief Implements Helsinki traffic metadata and flow retrieval.
 */

#include "backend/adapters/helsinki/helsinki_traffic_source.hpp"

#include "json.hpp"

#include <charconv>
#include <chrono>
#include <cmath>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace parkere::backend {
namespace {

constexpr std::string_view kBaseUrl = "https://lamapi.azurewebsites.net/api/Public";

/** @brief Direction identifier and compass heading from the Helsinki API. */
struct Direction {
    int id;
    double heading;
};

/**
 * @brief Maps a Helsinki direction label to its stable identifier and heading.
 * @param name Source direction label.
 * @return Direction metadata, or empty for an unrecognized label.
 */
std::optional<Direction> directionFor(std::string_view name) {
    if (name == "Pohjoiseen")
        return Direction{1, 0.0};
    if (name == "Etelään")
        return Direction{2, 180.0};
    if (name == "Itään")
        return Direction{3, 90.0};
    if (name == "Länteen")
        return Direction{4, 270.0};
    return std::nullopt;
}

/**
 * @brief Parses a finite coordinate encoded as a JSON number or string.
 * @param value JSON coordinate value.
 * @return Coordinate value, or empty when it is malformed or non-finite.
 */
std::optional<double> coordinate(const nlohmann::json& value) {
    if (!value.is_number() && !value.is_string())
        return std::nullopt;

    try {
        const double parsed = value.is_number()
            ? value.get<double>()
            : std::stod(value.get<std::string>());
        if (!std::isfinite(parsed))
            return std::nullopt;
        return parsed;
    } catch (const std::exception&) {
        return std::nullopt;
    }
}

/**
 * @brief Finds the day number of the final Sunday in a month.
 * @param year Calendar year.
 * @param month Calendar month.
 * @return Day number of the final Sunday.
 */
unsigned lastSunday(const std::chrono::year& year, const std::chrono::month& month) {
    const unsigned monthLength = month == std::chrono::March || month == std::chrono::October
        ? static_cast<unsigned>(std::chrono::day{31})
        : 0U;
    const std::chrono::year_month_day last{
        year, month, std::chrono::day{static_cast<unsigned>(monthLength)}};
    const std::chrono::weekday weekday{std::chrono::sys_days{last}};
    return monthLength - static_cast<unsigned>(weekday.iso_encoding() % 7);
}

/**
 * @brief Applies the Helsinki daylight-saving transition rule to a local time.
 * @param date Local calendar date.
 * @param hour Local hour.
 * @return Whether the local time is treated as daylight time.
 */
bool isHelsinkiDaylightTime(const std::chrono::year_month_day& date, int hour) {
    using namespace std::chrono;

    const auto monthValue = static_cast<unsigned>(date.month());
    if (monthValue < 3 || monthValue > 10)
        return false;
    if (monthValue > 3 && monthValue < 10)
        return true;

    const unsigned transitionDay = lastSunday(date.year(),
        monthValue == 3 ? March : October);
    const unsigned dayValue = static_cast<unsigned>(date.day());
    if (monthValue == 3)
        return dayValue > transitionDay || (dayValue == transitionDay && hour >= 3);
    return dayValue < transitionDay || (dayValue == transitionDay && hour < 4);
}

/**
 * @brief Converts a timezone-free Helsinki timestamp to system time.
 * @param text Timestamp in YYYY-MM-DDTHH:MM:SS form.
 * @return System time, or empty when the timestamp is invalid.
 * @unverified The source timestamp has no offset to distinguish the repeated autumn hour.
 */
std::optional<TimePoint> parseHelsinkiTime(std::string_view text) {
    using namespace std::chrono;

    if (text.size() < 19 || text[4] != '-' || text[7] != '-' || text[10] != 'T'
        || text[13] != ':' || text[16] != ':') {
        return std::nullopt;
    }

    /**
     * @brief Parses an exact-width integer field from the timestamp.
     * @param offset Start offset in the timestamp.
     * @param length Number of characters to parse.
     * @param value Receives the parsed integer.
     * @return Whether the complete field was parsed.
     */
    // All field ranges below fit within the minimum timestamp length checked above.
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
    const auto parsePart = [text](std::size_t offset, std::size_t length, int& value) {
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic)
        const char* first = text.data() + offset;
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic)
        const char* last = first + length;
        const auto parsed = std::from_chars(first, last, value);
        return parsed.ec == std::errc{} && parsed.ptr == last;
    };

    int yearValue = 0;
    int monthValue = 0;
    int dayValue = 0;
    int hourValue = 0;
    int minuteValue = 0;
    int secondValue = 0;
    if (!parsePart(0, 4, yearValue) || !parsePart(5, 2, monthValue)
        || !parsePart(8, 2, dayValue) || !parsePart(11, 2, hourValue)
        || !parsePart(14, 2, minuteValue) || !parsePart(17, 2, secondValue)) {
        return std::nullopt;
    }

    const year_month_day date{
        year{yearValue}, month{static_cast<unsigned>(monthValue)},
        day{static_cast<unsigned>(dayValue)}};
    if (!date.ok() || hourValue > 23 || minuteValue > 59 || secondValue > 59)
        return std::nullopt;
    if (text.size() != 19)
        return std::nullopt;

    const hours offset = hours{isHelsinkiDaylightTime(date, hourValue) ? 3 : 2};
    return sys_days{date} + hours{hourValue} + minutes{minuteValue}
        + seconds{secondValue} - offset;
}

} // namespace

HelsinkiTrafficSource::HelsinkiTrafficSource(IHttpClient& http)
    : http_(http) {}

/**
 * @brief Fetches Helsinki counter locations and expands their cardinal directions.
 * @return Directed sensors, or an error for an invalid response.
 */
Result<std::vector<DirectedSensor>> HelsinkiTrafficSource::fetchSensors() {
    const Result<std::string> response =
        http_.get(std::string{kBaseUrl} + "/getAllPoints?api-version=1.0");
    if (!response.ok())
        return *response.error();

    nlohmann::json payload;
    try {
        payload = nlohmann::json::parse(*response.value());
    } catch (const nlohmann::json::parse_error&) {
        return Error{Error::Code::InvalidArgument, "Helsinki returned malformed point JSON"};
    }
    if (!payload.is_array())
        return Error{Error::Code::InvalidArgument, "Helsinki point response is not an array"};

    std::vector<Point> points;
    for (const nlohmann::json& item : payload) {
        if (!item.is_object() || !item.contains("id") || !item["id"].is_number_integer()
            || !item.contains("longitude") || !item.contains("latitude")) {
            return Error{Error::Code::InvalidArgument, "Helsinki point record is malformed"};
        }
        const auto lon = coordinate(item["longitude"]);
        const auto lat = coordinate(item["latitude"]);
        if (!lon || !lat || *lon < -180.0 || *lon > 180.0
            || *lat < -90.0 || *lat > 90.0) {
            return Error{Error::Code::InvalidArgument, "Helsinki point is outside WGS84"};
        }
        points.push_back({item["id"].get<int>(), {*lon, *lat}});
    }
    if (points.empty())
        return Error{Error::Code::MissingData, "Helsinki point catalog is empty"};

    std::vector<DirectedSensor> sensors;
    sensors.reserve(points.size() * 4);
    for (const Point& point : points) {
        const std::string id = std::to_string(point.id);
        sensors.push_back({id, 1, point.position,
            parkere::common::Degrees{0.0}});
        sensors.push_back({id, 2, point.position,
            parkere::common::Degrees{180.0}});
        sensors.push_back({id, 3, point.position,
            parkere::common::Degrees{90.0}});
        sensors.push_back({id, 4, point.position,
            parkere::common::Degrees{270.0}});
    }
    points_ = std::move(points);
    return sensors;
}

/**
 * @brief Fetches hourly traffic observations matching a bin's start time.
 * @param bin Requested time bin.
 * @return Matching observations, or an error for an invalid response.
 */
Result<std::vector<RawFlowObservation>> HelsinkiTrafficSource::fetchBin(const TimeBin& bin) {
    using parkere::common::RateVehPerHour;
    using parkere::traffic::DataQuality;

    if (bin.length <= std::chrono::seconds::zero())
        return Error{Error::Code::InvalidArgument, "Traffic bin length must be positive"};
    if (points_.empty()) {
        const Result<std::vector<DirectedSensor>> sensors = fetchSensors();
        if (!sensors.ok())
            return *sensors.error();
    }

    std::vector<RawFlowObservation> observations;
    for (const Point& point : points_) {
        const Result<std::string> response = http_.get(
            std::string{kBaseUrl} + "/getHourById/" + std::to_string(point.id)
            + "?api-version=1.0");
        if (!response.ok())
            return *response.error();

        nlohmann::json payload;
        try {
            payload = nlohmann::json::parse(*response.value());
        } catch (const nlohmann::json::parse_error&) {
            return Error{Error::Code::InvalidArgument,
                "Helsinki returned malformed hourly traffic JSON"};
        }
        if (!payload.is_array())
            return Error{Error::Code::InvalidArgument,
                "Helsinki hourly response is not an array"};

        for (const nlohmann::json& directionalData : payload) {
            if (!directionalData.is_object()
                || !directionalData.contains("direction")
                || !directionalData["direction"].is_string()
                || !directionalData.contains("data")
                || !directionalData["data"].is_array()) {
                return Error{Error::Code::InvalidArgument,
                    "Helsinki directional traffic data is malformed"};
            }

            const auto direction =
                directionFor(directionalData["direction"].get<std::string>());
            if (!direction)
                continue;

            for (const nlohmann::json& observation : directionalData["data"]) {
                if (!observation.is_object()
                    || !observation.contains("time") || !observation["time"].is_string()
                    || !observation.contains("count") || !observation["count"].is_number_integer()) {
                    return Error{Error::Code::InvalidArgument,
                        "Helsinki hourly observation is malformed"};
                }
                const auto time = parseHelsinkiTime(
                    observation["time"].get<std::string>());
                if (!time)
                    return Error{Error::Code::InvalidArgument,
                        "Helsinki hourly observation has an invalid timestamp"};
                if (*time != bin.start)
                    continue;

                const long long count = observation["count"].get<long long>();
                if (count < 0 || count > std::numeric_limits<int>::max())
                    return Error{Error::Code::InvalidArgument,
                        "Helsinki hourly observation has an invalid count"};
                const double binsPerHour =
                    std::chrono::duration<double, std::ratio<3600>>(bin.length).count();
                const double rate = static_cast<double>(count) / binsPerHour;
                observations.push_back({
                    std::to_string(point.id),
                    direction->id,
                    bin,
                    RateVehPerHour{rate},
                    DataQuality::Ok});
            }
        }
    }
    return observations;
}

} // namespace parkere::backend