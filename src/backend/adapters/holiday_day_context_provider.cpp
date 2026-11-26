/**
 * @file holiday_day_context_provider.cpp
 * @brief Implements Finnish public-holiday day classification.
 */

#include "backend/adapters/holiday_day_context_provider.hpp"

#include "api/json.hpp"

#include <algorithm>
#include <chrono>
#include <iomanip>
#include <sstream>
#include <string>
#include <utility>

namespace parkere::backend {

HolidayDayContextProvider::HolidayDayContextProvider(IHttpClient& http)
    : http_(http) {}

/**
 * @brief Resolves local day type, fetching and caching that year's Finnish holidays.
 * @param bin Time bin whose local date is classified.
 * @return Day type or an error if holiday data cannot be fetched or parsed.
 */
Result<DayType> HolidayDayContextProvider::dayTypeFor(const TimeBin& bin) {
    using namespace std::chrono;

    // Let the timezone database apply Helsinki's UTC offset and daylight-saving rules.
    const zoned_time localTime{"Europe/Helsinki", bin.start};
    const year_month_day localDate{floor<days>(localTime.get_local_time())};
    const int yearValue = static_cast<int>(localDate.year());

    auto holidays = holidaysByYear_.find(yearValue);
    if (holidays == holidaysByYear_.end()) {
        const std::string url =
            "https://date.nager.at/api/v3/PublicHolidays/" + std::to_string(yearValue) + "/FI";
        const Result<std::string> response = http_.get(url);
        if (!response.ok())
            return *response.error();

        nlohmann::json payload;
        try {
            payload = nlohmann::json::parse(*response.value());
        } catch (const nlohmann::json::parse_error&) {
            return Error{Error::Code::InvalidArgument, "Invalid public holiday JSON response"};
        }
        if (!payload.is_array())
            return Error{Error::Code::InvalidArgument, "Public holiday response is not an array"};

        std::vector<std::string> dates;
        dates.reserve(payload.size());
        for (const nlohmann::json& item : payload) {
            if (!item.is_object() || !item.contains("date") || !item["date"].is_string())
                return Error{Error::Code::InvalidArgument, "Public holiday entry has no date"};
            dates.push_back(item["date"].get<std::string>());
        }
        holidays = holidaysByYear_.emplace(yearValue, std::move(dates)).first;
    }

    std::ostringstream dateKey;
    dateKey << yearValue << '-' << std::setfill('0') << std::setw(2)
            << static_cast<unsigned>(localDate.month()) << '-' << std::setw(2)
            << static_cast<unsigned>(localDate.day());
    if (std::find(holidays->second.begin(), holidays->second.end(), dateKey.str())
        != holidays->second.end()) {
        return DayType::SundayOrHoliday;
    }

    const weekday localWeekday{sys_days{localDate}};
    if (localWeekday == Saturday)
        return DayType::Saturday;
    if (localWeekday == Sunday)
        return DayType::SundayOrHoliday;
    return DayType::Weekday;
}

} // namespace parkere::backend
