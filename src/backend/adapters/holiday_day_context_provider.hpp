#pragma once

/**
 * @file holiday_day_context_provider.hpp
 * @brief Declares the Finnish public-holiday day-context provider.
 */

#include <map>
#include <string>
#include <vector>

#include "backend/ports/i_day_context_provider.hpp"
#include "backend/ports/i_http_client.hpp"

namespace parkere::backend {

/**
 * @brief IDayContextProvider using Nager.Date public holidays and Europe/Helsinki local time.
 *
 * Verified in the feasibility run:
 *   GET https://date.nager.at/api/v3/PublicHolidays/{year}/FI
 *   list of {date "YYYY-MM-DD", name, localName, types}
 *
 * Local date comes from std::chrono::zoned_time with the "Europe/Helsinki" tzdb zone,
 * so DST is handled by the library, not by hand.
 */
class HolidayDayContextProvider final : public IDayContextProvider {
public:
    /**
     * @brief Creates a provider using the supplied HTTP transport.
     * @param http Transport that must outlive this provider.
     */
    explicit HolidayDayContextProvider(IHttpClient& http);

    /**
     * @brief Classifies the local Helsinki calendar day containing a bin.
     * @param bin Time bin to classify.
     * @return Weekday, Saturday, or Sunday/holiday classification.
     */
    Result<DayType> dayTypeFor(const TimeBin& bin) override;

private:
    IHttpClient& http_;
    std::map<int, std::vector<std::string>> holidaysByYear_;   //cache of ISO dates, one fetch per year
};

} // namespace parkere::backend
