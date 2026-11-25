#pragma once

#include "backend/historical/historical_traffic_source.hpp"

#include <array>
#include <cstddef>
#include <filesystem>
#include <mutex>
#include <optional>
#include <vector>

namespace parkere::backend {

class HelsinkiCsvTrafficSource final : public IHistoricalTrafficSource {
public:
    static Result<HelsinkiCsvTrafficSource> load(const std::filesystem::path& path);

    std::string_view timeZone() const override;

    Result<std::vector<HistoricalTrafficProfile>> lookup(
        int year, int localMinute, HistoricalYearPolicy policy) const override;

private:
    explicit HelsinkiCsvTrafficSource(std::vector<HistoricalTrafficProfile> profiles);

    std::vector<HistoricalTrafficProfile> profiles_;
    std::array<std::vector<std::size_t>, 96> profilesByQuarterHour_;
};

class LazyHelsinkiCsvTrafficSource final : public IHistoricalTrafficSource {
public:
    explicit LazyHelsinkiCsvTrafficSource(std::filesystem::path path);

    std::string_view timeZone() const override;

    Result<std::vector<HistoricalTrafficProfile>> lookup(
        int year, int localMinute, HistoricalYearPolicy policy) const override;

private:
    std::filesystem::path path_;
    mutable std::mutex mutex_;
    mutable std::optional<HelsinkiCsvTrafficSource> source_;
};

} // namespace parkere::backend
