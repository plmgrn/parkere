#include "backend/historical/helsinki_csv_traffic_source.hpp"

#include <charconv>
#include <iostream>
#include <string_view>

namespace {

bool parseInt(std::string_view text, int& value) {
    const auto parsed = std::from_chars(text.data(), text.data() + text.size(), value);
    return !text.empty() && parsed.ec == std::errc{} && parsed.ptr == text.data() + text.size();
}

} // namespace

int main(int argc, char* argv[]) {
    if (argc != 4 && argc != 5) {
        std::cerr << "Usage: parkere_historical_inspect <csv> <year> <HH:MM> [--nearest-year]\n";
        return 1;
    }
    int year = 0;
    int hour = 0;
    int minute = 0;
    const std::string_view time{argv[3]};
    if (!parseInt(argv[2], year) || time.size() != 5 || time[2] != ':'
        || !parseInt(time.substr(0, 2), hour) || !parseInt(time.substr(3, 2), minute)
        || hour > 23 || minute > 59 || hour < 0 || minute < 0
        || (argc == 5 && std::string_view{argv[4]} != "--nearest-year")) {
        std::cerr << "Invalid year, time or option\n";
        return 1;
    }

    const auto source = parkere::backend::HelsinkiCsvTrafficSource::load(argv[1]);
    if (!source.ok()) {
        std::cerr << source.error()->message << '\n';
        return 1;
    }
    const auto policy = argc == 5
        ? parkere::backend::HistoricalYearPolicy::NearestAvailable
        : parkere::backend::HistoricalYearPolicy::SameYear;
    const auto profiles = source.value()->lookup(year, hour * 60 + minute, policy);
    if (!profiles.ok()) {
        std::cerr << profiles.error()->message << '\n';
        return 1;
    }
    std::cout << "Representative autumn weekdays; values are not dated measurements.\n"
              << "station;direction;source_year;start_minute;interval_minutes;autot_per_hour\n";
    for (const auto& profile : *profiles.value()) {
        std::cout << profile.stationId << ';';
        if (profile.direction)
            std::cout << *profile.direction;
        std::cout << ';' << profile.year << ';' << profile.startMinute << ';'
                  << profile.durationMinutes << ';' << profile.vehiclesPerHour << '\n';
    }
    std::cout << profiles.value()->size() << " records\n";
    return 0;
}
