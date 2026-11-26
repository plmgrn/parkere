/**
 * @file digitraffic_flow_source.cpp
 * @brief Implements Digitraffic fixed-window flow retrieval.
 */

#include "backend/adapters/tampere/digitraffic_flow_source.hpp"

#include "api/json.hpp"

#include <charconv>
#include <chrono>
#include <cmath>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace parkere::backend {

DigitrafficFlowSource::DigitrafficFlowSource(IHttpClient& http)
    : http_(http) {}

/**
 * @brief Fetches fixed-window flows matching a bin and marks stale reports faulty.
 * @param bin Requested time bin.
 * @return Matching observations, or an error for invalid response data.
 */
Result<std::vector<RawFlowObservation>> DigitrafficFlowSource::fetchBin(const TimeBin& bin) {
    using namespace std::chrono;
    using parkere::math::common::RateVehPerHour;
    using parkere::math::traffic::DataQuality;

    if (bin.length <= seconds::zero())
        return Error{Error::Code::InvalidArgument, "Traffic bin length must be positive"};

    const Result<std::string> response = http_.get(
        "https://tie.digitraffic.fi/api/tms/v1/stations/data",
        {{"Digitraffic-User", "parkere/0.1"}});
    if (!response.ok())
        return *response.error();
    const sys_seconds fetchedAt = floor<seconds>(system_clock::now());

    nlohmann::json payload;
    try {
        payload = nlohmann::json::parse(*response.value());
    } catch (const nlohmann::json::parse_error&) {
        return Error{Error::Code::InvalidArgument, "Digitraffic returned malformed flow JSON"};
    }
    if (!payload.is_object() || !payload.contains("stations") || !payload["stations"].is_array())
        return Error{Error::Code::InvalidArgument, "Digitraffic flow response has no station list"};

    /**
     * @brief Parses an ISO-like timestamp with an explicit UTC offset.
     * @param text Timestamp to parse.
     * @return System time, or empty when the timestamp is invalid.
     */
    const auto parseTimestamp = [](std::string_view text) -> std::optional<TimePoint> {
        if (text.size() < 20 || text[4] != '-' || text[7] != '-' || text[10] != 'T'
            || text[13] != ':' || text[16] != ':') {
            return std::nullopt;
        }

        /**
         * @brief Parses an exact-width integer field from a timestamp.
         * @param offset Start offset in the timestamp.
         * @param length Number of characters to parse.
         * @param value Receives the parsed integer.
         * @return Whether the complete field was parsed.
         */
        // Fixed fields fit the minimum length above; offset fields require the full zone suffix.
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

        const year_month_day date{year{yearValue}, month{static_cast<unsigned>(monthValue)},
                                  day{static_cast<unsigned>(dayValue)}};
        if (!date.ok() || hourValue > 23 || minuteValue > 59 || secondValue > 59)
            return std::nullopt;

        std::size_t zoneOffset = 19;
        if (zoneOffset < text.size() && text[zoneOffset] == '.') {
            ++zoneOffset;
            const std::size_t fractionStart = zoneOffset;
            while (zoneOffset < text.size() && text[zoneOffset] >= '0' && text[zoneOffset] <= '9')
                ++zoneOffset;
            if (zoneOffset == fractionStart
                || text.substr(fractionStart, zoneOffset - fractionStart).find_first_not_of('0')
                    != std::string_view::npos) {
                return std::nullopt;
            }
        }

        int offsetMinutes = 0;
        if (zoneOffset + 1 == text.size() && (text[zoneOffset] == 'Z' || text[zoneOffset] == 'z')) {
            offsetMinutes = 0;
        } else if (zoneOffset + 6 == text.size()
                   && (text[zoneOffset] == '+' || text[zoneOffset] == '-')
                   && text[zoneOffset + 3] == ':') {
            int offsetHours = 0;
            int offsetMinutePart = 0;
            if (!parsePart(zoneOffset + 1, 2, offsetHours)
                || !parsePart(zoneOffset + 4, 2, offsetMinutePart)
                || offsetHours > 23 || offsetMinutePart > 59) {
                return std::nullopt;
            }
            offsetMinutes = offsetHours * 60 + offsetMinutePart;
            if (text[zoneOffset] == '-')
                offsetMinutes = -offsetMinutes;
        } else {
            return std::nullopt;
        }

        const sys_seconds localAsUtc =
            sys_days{date} + hours{hourValue} + minutes{minuteValue} + seconds{secondValue};
        return localAsUtc - minutes{offsetMinutes};
    };

    /**
     * @brief Normalizes a numeric or string station ID.
     * @param value JSON station identifier.
     * @return Non-empty representable station ID, or empty for other JSON types.
     */
    const auto stationId = [](const nlohmann::json& value) -> std::optional<std::string> {
        if (value.is_string())
            return value.get<std::string>();
        if (value.is_number_integer() || value.is_number_unsigned())
            return value.dump();
        return std::nullopt;
    };

    /**
     * @brief A selected flow and whether it came from an unsuffixed sensor name.
     */
    struct FlowCandidate {
        RawFlowObservation observation;
        bool unsuffixedName;
    };
    std::map<std::pair<std::string, int>, FlowCandidate> selectedFlows;
    for (const nlohmann::json& station : payload["stations"]) {
        if (!station.is_object() || !station.contains("id"))
            return Error{Error::Code::InvalidArgument, "Digitraffic flow station has no id"};
        const auto id = stationId(station["id"]);
        if (!id || id->empty())
            return Error{Error::Code::InvalidArgument, "Digitraffic flow station has an invalid id"};
        if (!station.contains("sensorValues") || !station["sensorValues"].is_array())
            continue;

        for (const nlohmann::json& sensor : station["sensorValues"]) {
            if (!sensor.is_object() || !sensor.contains("name") || !sensor["name"].is_string())
                return Error{Error::Code::InvalidArgument, "Digitraffic sensor value is malformed"};

            const std::string name = sensor["name"].get<std::string>();
            /**
             * @brief Tests whether a sensor name matches a flow base or suffix.
             * @param candidate Sensor name from the response.
             * @param base Unsuffixed flow sensor name.
             * @return Whether the candidate is supported.
             */
            const auto matchesFlowName = [](std::string_view candidate, std::string_view base) {
                return candidate == base
                    || (candidate.size() == base.size() + 4
                        && candidate.starts_with(base)
                        && (candidate.ends_with("_MS1") || candidate.ends_with("_MS2")));
            };
            int direction = 0;
            bool unsuffixedName = false;
            if (name == "OHITUKSET_5MIN_KIINTEA_SUUNTA1") {
                direction = 1;
                unsuffixedName = true;
            } else if (name == "OHITUKSET_5MIN_KIINTEA_SUUNTA2") {
                direction = 2;
                unsuffixedName = true;
            } else if (matchesFlowName(name, "OHITUKSET_5MIN_KIINTEA_SUUNTA1")) {
                direction = 1;
            } else if (matchesFlowName(name, "OHITUKSET_5MIN_KIINTEA_SUUNTA2")) {
                direction = 2;
            } else {
                continue;
            }

            if (!sensor.contains("timeWindowStart") || !sensor["timeWindowStart"].is_string()
                || !sensor.contains("timeWindowEnd") || !sensor["timeWindowEnd"].is_string()) {
                return Error{Error::Code::InvalidArgument, "Digitraffic fixed flow has invalid window timestamps"};
            }
            const auto windowStart = parseTimestamp(sensor["timeWindowStart"].get<std::string>());
            const auto windowEnd = parseTimestamp(sensor["timeWindowEnd"].get<std::string>());
            if (!windowStart || !windowEnd)
                return Error{Error::Code::InvalidArgument, "Digitraffic fixed flow has malformed window timestamps"};
            if (*windowStart != bin.start || *windowEnd != bin.end())
                continue;

            if (!sensor.contains("value") || !sensor["value"].is_number())
                return Error{Error::Code::InvalidArgument, "Digitraffic fixed flow has no numeric rate"};
            const double rate = sensor["value"].get<double>();
            if (!std::isfinite(rate) || rate < 0.0)
                return Error{Error::Code::InvalidArgument, "Digitraffic fixed flow rate is invalid"};

            bool fresh = false;
            if (sensor.contains("measuredTime") && sensor["measuredTime"].is_string()) {
                const auto measuredTime = parseTimestamp(sensor["measuredTime"].get<std::string>());
                fresh = measuredTime && *measuredTime >= bin.start && *measuredTime <= fetchedAt;
            }
            RawFlowObservation observation{
                *id,
                direction,
                bin,
                RateVehPerHour{rate},
                fresh ? DataQuality::Ok : DataQuality::Faulty};

            const auto key = std::pair{*id, direction};
            const auto existing = selectedFlows.find(key);
            if (existing == selectedFlows.end()) {
                selectedFlows.emplace(key, FlowCandidate{std::move(observation), unsuffixedName});
            } else if (unsuffixedName && !existing->second.unsuffixedName) {
                existing->second = {std::move(observation), true};
            } else if (unsuffixedName == existing->second.unsuffixedName) {
                return Error{Error::Code::InvalidArgument, "Digitraffic returned a duplicate fixed flow"};
            }
        }
    }

    std::vector<RawFlowObservation> observations;
    observations.reserve(selectedFlows.size());
    for (auto& entry : selectedFlows) {
        observations.push_back(std::move(entry.second.observation));
    }
    return observations;
}

} // namespace parkere::backend
