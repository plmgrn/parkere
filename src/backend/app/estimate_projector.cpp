/**
 * @file estimate_projector.cpp
 * @brief Implements conversion from math estimates to backend snapshots.
 */

#include "backend/app/estimate_projector.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <optional>
#include <string>
#include <unordered_map>

namespace parkere::backend {

/**
 * @brief Projects estimates into a UI-neutral snapshot.
 * @param estimates Per-polygon engine output of one step.
 * @param polygons Polygons providing the capacity used for the score.
 * @return Snapshot with projected occupancy and traffic values.
 */
BinSnapshot EstimateProjector::project(
    const std::vector<::parkere::math::estimation::PolygonEstimate>& estimates,
    const std::vector<ParkingPolygon>& polygons) const {
    std::unordered_map<std::string, const ParkingPolygon*> polygonsById;
    polygonsById.reserve(polygons.size());
    for (const ParkingPolygon& polygon : polygons)
        polygonsById.emplace(polygon.id, &polygon);

    BinSnapshot snapshot;
    if (!estimates.empty())
        snapshot.bin = estimates.front().bin;
    snapshot.polygons.reserve(estimates.size());

    for (const ::parkere::math::estimation::PolygonEstimate& estimate : estimates) {
        std::optional<double> score;
        double trafficVolume = 0.0;
        const double binHours =
            std::chrono::duration<double, std::ratio<3600>>(estimate.bin.length).count();
        const double trafficCount = estimate.arrivals.mean + estimate.departures.mean;
        if (std::isfinite(binHours) && binHours > 0.0
            && std::isfinite(trafficCount) && trafficCount >= 0.0) {
            const double estimatedTrafficVolume = trafficCount / binHours;
            if (std::isfinite(estimatedTrafficVolume))
                trafficVolume = estimatedTrafficVolume;
        }

        const auto polygon = polygonsById.find(estimate.polygonId);
        if (polygon != polygonsById.end()) {
            const auto& polygonCapacity = polygon->second->capacity;
            if (polygonCapacity) {
                const double capacity = *polygonCapacity;
                const double demandMean = estimate.parkedDemand.mean;
                const double demandVariance = estimate.parkedDemand.variance;
                if (std::isfinite(capacity) && capacity > 0.0
                    && std::isfinite(demandMean) && std::isfinite(demandVariance)) {
                    const double rawScore = demandMean / capacity * 100.0;
                    if (std::isfinite(rawScore)) {
                        // The score definition is the agreed default: mean demand as a share of capacity.
                        score = std::clamp(rawScore, 0.0, 100.0);
                    }
                }
            }
        }

        snapshot.polygons.push_back({
            estimate.polygonId,
            score,
            estimate.provenance.imputedShare > 0.0,
            trafficVolume});
    }

    return snapshot;
}

} // namespace parkere::backend
