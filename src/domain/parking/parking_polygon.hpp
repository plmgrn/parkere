#pragma once

#include "domain/geo/geo_point.hpp"
#include "domain/parking/facility_ref.hpp"

#include <optional>
#include <string>
#include <vector>

namespace parkere::parking {

struct ParkingRestrictions {
    std::optional<std::string> type;
    std::optional<std::string> maximumStay;
    std::optional<std::string> paidWeekdays;
    std::optional<std::string> paidSaturday;
    std::optional<std::string> paidSunday;
    std::optional<std::string> parkingDiscWeekdays;
    std::optional<std::string> parkingDiscSaturday;
    std::optional<std::string> parkingDiscSunday;
};

enum class HelsinkiParkingClass {
    Unknown = 0,
    FreeShortTerm = 1,
    FreeLongTerm = 2,
    SinglePaymentOneHour = 3,
    SinglePaymentTwoHours = 4,
    SinglePaymentFourHours = 5,
    PaidWithoutResidentOrBusinessPermit = 6,
    SinglePaymentOneHourWithoutResidentOrBusinessPermit = 7,
    ParkingDiscWithoutResidentOrBusinessPermit = 8,
    OutsideProhibitionHours = 9,
    PaidZone = 10,
    PickupDropoffPermit = 11
};

struct HelsinkiParkingInfo {
    HelsinkiParkingClass classification{HelsinkiParkingClass::Unknown};
    std::optional<std::string> classDescription;
    std::optional<std::string> type;
    std::optional<std::string> validHours;
    std::optional<std::string> duration;
    std::optional<std::string> residentPermit;
};

/** Shared parking geometry and math inputs for a parking area. */
struct ParkingPolygon {
    std::string id;
    geo::GeoPoint centroid;
    std::optional<double> capacity;
    std::vector<FacilityRef> facilities; //parking halls in the polygon
    std::vector<geo::GeoPoint> vertices;
    std::string displayName; // WFS address for display; id remains the operational identity.
    std::optional<ParkingRestrictions> restrictions;
    std::optional<HelsinkiParkingInfo> helsinkiParkingInfo;
};

}  // namespace parkere::parking
