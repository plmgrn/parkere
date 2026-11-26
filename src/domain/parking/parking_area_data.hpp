#pragma once

#include "domain/parking/parking_polygon.hpp"

#include <optional>
#include <string>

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

/** Source metadata associated with a parking polygon; kept separate from math geometry. */
struct ParkingAreaData {
    std::string name;
    ParkingPolygon polygon;
    std::optional<ParkingRestrictions> restrictions;
    std::optional<HelsinkiParkingInfo> helsinkiParkingInfo;
};

}  // namespace parkere::parking
