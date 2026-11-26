#include "attribution/directional_kernel_mapper.hpp"

#include "geo/geodesy.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>
#include <vector>

namespace parkere::math::attribution {
    namespace {

        /**
         * @brief Returns the smallest signed difference between two degree angles.
         * @param a First angle in degrees.
         * @param b Second angle in degrees.
         * @return Difference in degrees in [-180, 180).
         */
        double angleDiffDeg(double a, double b) {
            //need to reduce each angle first so subtraction stays bounded for large finite inputs
            const double reducedA = std::fmod(a, 360.0);
            const double reducedB = std::fmod(b, 360.0);
            double difference = std::fmod(reducedA - reducedB + 180.0, 360.0);
            if (difference < 0.0) {
                difference += 360.0;
            }

            return difference - 180.0; //signed angular difference in degrees
        }

        /**
         * @brief Calculates the exponential distance influence.
         * @param r Sensor-to-centroid distance in meters.
         * @param config Kernel configuration.
         * @return Distance influence in [0, 1].
         */
        double distanceKernel(double r, const DirectionalKernelConfig& config) {
            return std::exp(-r / config.lengthScaleMeters);
        }

        /**
         * @brief Calculates the directional angular influence.
         * @param delta Signed bearing difference in degrees.
         * @param config Kernel configuration.
         * @return Angular influence in [0, 1].
         */
        double angularKernel(double delta, const DirectionalKernelConfig& config) {
            const double radians = delta * std::numbers::pi / 180.0;
            return std::exp(config.angularSharpness * (std::cos(radians) - 1.0));
        }

        /**
         * @brief Returns this directed sensor's resolved heading.
         * Direction 1 is assumed to follow the station bearing and direction 2 to
         * oppose it when deriving headings; DirectedSensor already carries a
         * per-direction heading, so that assumption is not applied here.
         * @param sensor Directed sensor with a resolved heading.
         * @param direction Direction identity retained by the sensor key.
         * @return Heading in degrees.
         */
        double headingOf(const traffic::DirectedSensor& sensor, int direction) {
            (void)direction;
            return sensor.headingDeg.value();
        }

        /**
         * @brief Combines distance, angular, capacity, and reachability influences.
         * @param sensor Directed measurement point.
         * @param direction Opaque direction identity retained by the sensor key.
         * @param polygon Parking polygon receiving the influence.
         * @param config Kernel configuration.
         * @param reverse Whether to evaluate the opposite travel heading.
         * @param reachability Per-sensor, per-polygon influence multiplier.
         * @return The raw influence or an error when reachability is outside [0, 1].
         */
        common::Result<double> rawWeight(
            const traffic::DirectedSensor& sensor,
            int direction,
            const parkere::parking::ParkingPolygon& polygon,
            const DirectionalKernelConfig& config,
            bool reverse,
            const DirectionalKernelMapper::Reachability& reachability) {
            const double heading = headingOf(sensor, direction);

            //need to drop sensors without a finite resolved bearing rather than create invalid angles
            if (!std::isfinite(heading)) {
                return 0.0;
            }

            const double distance = geo::distanceMeters(sensor.position, polygon.centroid).value();

            //need to reject invalid geometry and out-of-range polygons before calculating exponentials
            if (!std::isfinite(distance) || distance < 0.0 || distance > config.maxRangeMeters) {
                return 0.0;
            }

            //A zero-distance centroid has undefined bearing, so its angular influence stays at 1.
            double angularInfluence = 1.0;
            if (distance != 0.0) {
                const double bearing =
                    geo::bearingDegrees(sensor.position, polygon.centroid).value();

                //need to drop invalid bearings rather than let NaN propagate into weights
                if (!std::isfinite(bearing)) {
                    return 0.0;
                }

                const double targetHeading = heading + (reverse ? 180.0 : 0.0);
                const double delta = angleDiffDeg(bearing, targetHeading);
                angularInfluence = angularKernel(delta, config);
            }

            const double reachable = reachability(sensor, direction, polygon);

            //need to report invalid hook results explicitly instead of emitting bad weights
            if (!std::isfinite(reachable) || reachable < 0.0 || reachable > 1.0) {
                return common::Error{
                    common::Error::Code::InvalidArgument,
                    "reachability must return a finite value in [0, 1]"};
            }

            //Unknown, zero, negative, and non-finite capacities use the configured floor.
            const double capacity = polygon.capacity && std::isfinite(*polygon.capacity)
                    ? std::max(*polygon.capacity, config.capacityFloor)
                    : config.capacityFloor;
            const double raw = capacity
                * distanceKernel(distance, config)
                * angularInfluence
                * reachable;

            //raw influence below threshold is intentionally omitted from the table
            if (!std::isfinite(raw) || raw < config.minRawWeight) {
                return 0.0;
            }

            return raw;
        }

        /**
         * @brief Divides nonnegative finite values by their sum without overflowing the sum.
         * @param values Raw weights to normalize in place.
         * @return None.
         */
        void normalise(std::vector<double>& values) {
            //need to scale by the maximum first so large capacities cannot overflow the sum
            const double maximum = values.empty()
                ? 0.0
                : *std::max_element(values.begin(), values.end());
            if (!(maximum > 0.0) || !std::isfinite(maximum)) {
                std::fill(values.begin(), values.end(), 0.0);
                return;
            }

            double scaledSum = 0.0;
            for (double& value : values) {
                if (!std::isfinite(value) || value < 0.0) {
                    value = 0.0;
                }
                value /= maximum;
                scaledSum += value;
            }

            //need to leave a zero vector unchanged when no polygon has positive influence
            if (!(scaledSum > 0.0) || !std::isfinite(scaledSum)) {
                std::fill(values.begin(), values.end(), 0.0);
                return;
            }

            for (double& value : values) {
                value /= scaledSum;
            }
        }

        /**
         * @brief Validates all configuration values required by the kernel.
         * @param config Candidate kernel configuration.
         * @return True when every value is finite and satisfies its constraint.
         */
        bool validConfig(const DirectionalKernelConfig& config) {
            return std::isfinite(config.lengthScaleMeters)
                && config.lengthScaleMeters > 0.0
                && std::isfinite(config.angularSharpness)
                && config.angularSharpness >= 0.0
                && std::isfinite(config.maxRangeMeters)
                && config.maxRangeMeters > 0.0
                && std::isfinite(config.minRawWeight)
                && config.minRawWeight >= 0.0
                && std::isfinite(config.capacityFloor)
                && config.capacityFloor > 0.0;
        }

        /**
         * @brief Returns the default reachability multiplier for every sensor and polygon.
         * @param sensor Directed measurement point, unused by the default function.
         * @param direction Opaque direction identity, unused by the default function.
         * @param polygon Parking area, unused by the default function.
         * @return Reachability multiplier 1.
         */
        double defaultReachability(
            const traffic::DirectedSensor& sensor,
            int direction,
            const parkere::parking::ParkingPolygon& polygon) {
            (void)sensor;
            (void)direction;
            (void)polygon;
            return 1.0;
        }

        }  // namespace

        /**
         * @brief Creates a mapper using the default reachability multiplier.
         * @param config Distance, angular, range, threshold, and capacity settings.
         */
        DirectionalKernelMapper::DirectionalKernelMapper(DirectionalKernelConfig config)
            : DirectionalKernelMapper(config, defaultReachability) {}

        /**
         * @brief Creates a mapper using the supplied reachability multiplier.
         * @param config Distance, angular, range, threshold, and capacity settings.
         * @param reachability Per-sensor, per-polygon multiplier in [0, 1].
         */
        DirectionalKernelMapper::DirectionalKernelMapper(
            DirectionalKernelConfig config,
            Reachability reachability)
            : config_(config),
            reachability_(reachability ? std::move(reachability) : Reachability{defaultReachability}) {}

        /**
         * @brief Builds normalized arrival and departure weights for each directed sensor.
         * @param sensors Directed measurement points with unique ID and direction pairs.
         * @param polygons Parking areas to receive weights.
         * @return The constructed weights or an InvalidArgument error for invalid values.
         */
        common::Result<SensorPolygonWeights> DirectionalKernelMapper::build(
            std::span<const traffic::DirectedSensor> sensors,
            std::span<const parkere::parking::ParkingPolygon> polygons) const {
            //need to reject invalid parameters before they can affect geometry or exponentials
            if (!validConfig(config_)) {
                return common::Error{
                    common::Error::Code::InvalidArgument,
                    "directional kernel configuration is invalid"};
            }

            //An empty input dimension has no sensor-to-polygon table to construct.
            if (sensors.empty() || polygons.empty()) {
                return SensorPolygonWeights{{}, {}};
            }

            SensorPolygonWeights::WeightMap arrivals;
            SensorPolygonWeights::WeightMap departures;

            for (const auto& sensor : sensors) {
                const SensorPolygonWeights::SensorKey key{sensor.id, sensor.direction};
                if (arrivals.contains(key)) {
                    return common::Error{
                        common::Error::Code::InvalidArgument,
                        "sensor ID and direction pairs must be unique"};
                }

                std::vector<double> arrivalRaw;
                std::vector<double> departureRaw;
                arrivalRaw.reserve(polygons.size());
                departureRaw.reserve(polygons.size());

                //Need to compute both roles with the same kernel and reverse only the departure heading.
                for (const auto& polygon : polygons) {
                    const auto arrival = rawWeight(
                        sensor, sensor.direction, polygon, config_, false, reachability_);
                    if (!arrival.ok()) {
                        return *arrival.error();
                    }
                    arrivalRaw.push_back(*arrival.value());

                    const auto departure = rawWeight(
                        sensor, sensor.direction, polygon, config_, true, reachability_);
                    if (!departure.ok()) {
                        return *departure.error();
                    }
                    departureRaw.push_back(*departure.value());
                }

                normalise(arrivalRaw);
                normalise(departureRaw);

                std::vector<WeightEntry> arrivalEntries;
                std::vector<WeightEntry> departureEntries;
                arrivalEntries.reserve(polygons.size());
                departureEntries.reserve(polygons.size());

                //need to retain input polygon order and omit zero entries so dropped flows stay dropped
                for (std::size_t polygonIndex = 0; polygonIndex < polygons.size(); ++polygonIndex) {
                    if (arrivalRaw[polygonIndex] > 0.0) {
                        arrivalEntries.push_back({polygonIndex, arrivalRaw[polygonIndex]});
                    }
                    if (departureRaw[polygonIndex] > 0.0) {
                        departureEntries.push_back({polygonIndex, departureRaw[polygonIndex]});
                    }
                }
                arrivals.insert_or_assign(key, std::move(arrivalEntries));
                departures.insert_or_assign(key, std::move(departureEntries));
            }
        return SensorPolygonWeights{std::move(arrivals), std::move(departures)};
    }

}  // namespace parkere::math::attribution
