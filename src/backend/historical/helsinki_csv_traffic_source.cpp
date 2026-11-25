#include "backend/historical/helsinki_csv_traffic_source.hpp"

#include <charconv>
#include <cstdlib>
#include <fstream>
#include <map>
#include <optional>
#include <string_view>
#include <utility>

namespace parkere::backend {
namespace {

constexpr std::string_view kHeader =
    "piste;nimi;x_gk25;y_gk25;suunta;aika;vuosi;ha;pa;ka;ra;la;mp;rv;autot";
constexpr std::string_view kSource =
    "https://hri.fi/data/fi/dataset/liikennemaarat-helsingissa/"
    "resource/a652b375-548a-4ebe-a396-18500595244f";

std::vector<std::string_view> split(std::string_view line) {
    std::vector<std::string_view> fields;
    while (true) {
        const auto separator = line.find(';');
        fields.push_back(line.substr(0, separator));
        if (separator == std::string_view::npos)
            return fields;
        line.remove_prefix(separator + 1);
    }
}

std::optional<int> integer(std::string_view text) {
    int value = 0;
    const auto parsed = std::from_chars(text.data(), text.data() + text.size(), value);
    if (text.empty() || parsed.ec != std::errc{} || parsed.ptr != text.data() + text.size())
        return std::nullopt;
    return value;
}

Result<HistoricalTrafficProfile> parseRow(std::string_view line, std::size_t lineNumber) {
    const auto fields = split(line);
    const auto invalid = [lineNumber](std::string_view reason) {
        return Error{Error::Code::InvalidArgument,
            "Helsinki CSV line " + std::to_string(lineNumber) + ": " + std::string{reason}};
    };
    if (fields.size() != 15 || fields[0].empty() || fields[1].empty())
        return invalid("invalid field count or station");

    const auto x = integer(fields[2]);
    const auto y = integer(fields[3]);
    const auto direction = integer(fields[4]);
    const auto time = integer(fields[5]);
    const auto year = integer(fields[6]);
    const auto count = integer(fields[14]);
    if (!x || !y || (!fields[4].empty() && !direction) || !time || !year || !count)
        return invalid("invalid numeric field");
    if (*year < 1 || *year > 9999 || *count < 0 || (direction && *direction < 0))
        return invalid("year, direction or vehicle count is out of range");

    const int hour = *time / 100;
    const int minute = *time % 100;
    const bool peak = (hour >= 6 && hour < 9) || (hour >= 15 && hour < 18);
    const int duration = peak ? 15 : 60;
    if (*time < 0 || hour > 23 || minute > 59 || minute % duration != 0)
        return invalid("invalid start time for the documented interval");

    return HistoricalTrafficProfile{
        std::string{kSource},
        "Representative Monday-Thursday autumn traffic; source autot column, not a dated observation",
        std::string{fields[0]},
        std::string{fields[1]},
        direction,
        *year,
        hour * 60 + minute,
        duration,
        static_cast<double>(*count) * 60.0 / duration,
        HistoricalPosition{static_cast<double>(*x), static_cast<double>(*y), "EPSG:3879"}};
}

} // namespace

HelsinkiCsvTrafficSource::HelsinkiCsvTrafficSource(
    std::vector<HistoricalTrafficProfile> profiles)
    : profiles_(std::move(profiles)) {
    for (std::size_t i = 0; i < profiles_.size(); ++i) {
        const auto& profile = profiles_[i];
        const int end = profile.startMinute + profile.durationMinutes;
        for (int minute = profile.startMinute; minute < end; minute += 15)
            profilesByQuarterHour_[static_cast<std::size_t>(minute / 15)].push_back(i);
    }
}

std::string_view HelsinkiCsvTrafficSource::timeZone() const {
    return "Europe/Helsinki";
}

Result<HelsinkiCsvTrafficSource> HelsinkiCsvTrafficSource::load(
    const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input)
        return Error{Error::Code::MissingData, "Cannot open Helsinki traffic CSV: " + path.string()};

    std::string line;
    if (!std::getline(input, line))
        return Error{Error::Code::InvalidArgument, "Helsinki traffic CSV is empty"};
    if (!line.empty() && line.back() == '\r')
        line.pop_back();
    if (line.starts_with("\xEF\xBB\xBF"))
        line.erase(0, 3);
    if (line != kHeader)
        return Error{Error::Code::InvalidArgument, "Unexpected Helsinki traffic CSV header"};

    std::vector<HistoricalTrafficProfile> profiles;
    std::size_t lineNumber = 1;
    while (std::getline(input, line)) {
        ++lineNumber;
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (line.empty())
            continue;
        const auto profile = parseRow(line, lineNumber);
        if (!profile.ok())
            return *profile.error();
        profiles.push_back(*profile.value());
    }
    if (input.bad())
        return Error{Error::Code::MissingData, "Error reading Helsinki traffic CSV: " + path.string()};
    if (profiles.empty())
        return Error{Error::Code::MissingData, "Helsinki traffic CSV contains no records"};
    return HelsinkiCsvTrafficSource{std::move(profiles)};
}

Result<std::vector<HistoricalTrafficProfile>> HelsinkiCsvTrafficSource::lookup(
    int year, int localMinute, HistoricalYearPolicy policy) const {
    if (year < 1 || year > 9999 || localMinute < 0 || localMinute >= 24 * 60)
        return Error{Error::Code::InvalidArgument, "Invalid profile year or local time"};
    if (policy != HistoricalYearPolicy::SameYear
        && policy != HistoricalYearPolicy::NearestAvailable)
        return Error{Error::Code::InvalidArgument, "Invalid historical year policy"};

    using Key = std::pair<std::string, std::optional<int>>;
    std::map<Key, int> chosenYears;
    const auto& matchingTimes = profilesByQuarterHour_[static_cast<std::size_t>(localMinute / 15)];
    for (const auto index : matchingTimes) {
        const auto& profile = profiles_[index];
        if (localMinute < profile.startMinute
            || localMinute >= profile.startMinute + profile.durationMinutes)
            continue;
        if (policy == HistoricalYearPolicy::SameYear && profile.year != year)
            continue;

        const Key key{profile.stationId, profile.direction};
        const auto found = chosenYears.find(key);
        if (found == chosenYears.end()
            || std::make_pair(std::abs(profile.year - year), profile.year)
                < std::make_pair(std::abs(found->second - year), found->second)) {
            chosenYears[key] = profile.year;
        }
    }

    std::vector<HistoricalTrafficProfile> result;
    for (const auto index : matchingTimes) {
        const auto& profile = profiles_[index];
        if (localMinute < profile.startMinute
            || localMinute >= profile.startMinute + profile.durationMinutes)
            continue;
        const auto found = chosenYears.find({profile.stationId, profile.direction});
        if (found != chosenYears.end() && found->second == profile.year)
            result.push_back(profile);
    }
    return result;
}

LazyHelsinkiCsvTrafficSource::LazyHelsinkiCsvTrafficSource(std::filesystem::path path)
    : path_(std::move(path)) {}

std::string_view LazyHelsinkiCsvTrafficSource::timeZone() const {
    return "Europe/Helsinki";
}

Result<std::vector<HistoricalTrafficProfile>> LazyHelsinkiCsvTrafficSource::lookup(
    int year, int localMinute, HistoricalYearPolicy policy) const {
    std::lock_guard<std::mutex> lock{mutex_};
    if (!source_) {
        const auto loaded = HelsinkiCsvTrafficSource::load(path_);
        if (!loaded.ok())
            return *loaded.error();
        source_ = *loaded.value();
    }
    return source_->lookup(year, localMinute, policy);
}

} // namespace parkere::backend
