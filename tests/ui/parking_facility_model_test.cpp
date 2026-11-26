#include "model/ParkingFacilityListModel.h"

#include <QDateTime>
#include <gtest/gtest.h>

TEST(ParkingFacilityListModel, exposesFacilityReadingAndTimestamp) {
    ParkingFacility facility;
    facility.id = "fintraffic:1";
    facility.name = "Station";
    facility.position = {24.9, 60.2};
    facility.spacesAvailable = 12;
    facility.reportedCapacity = 50;
    facility.utilizationTime = "2026-11-25T13:00:00+02:00";
    facility.openNow = false;
    ParkingFacilityListModel model;
    model.setFacilities({facility});

    const QVariantMap data = model.facilityData("fintraffic:1");
    EXPECT_TRUE(data.value("isFacility").toBool());
    EXPECT_EQ(data.value("spacesAvailable").toInt(), 12);
    EXPECT_EQ(data.value("reportedCapacity").toInt(), 50);
    EXPECT_TRUE(data.value("utilizationTime").toDateTime().isValid());
    EXPECT_FALSE(data.value("openNow").toBool());
    EXPECT_TRUE(model.facilityData("unknown").isEmpty());
}

TEST(ParkingFacilityListModel, hidesCountsWithInvalidTimestamp) {
    ParkingFacility facility;
    facility.id = "fintraffic:1";
    facility.spacesAvailable = 12;
    facility.reportedCapacity = 50;
    facility.utilizationTime = "not-a-timestamp";
    ParkingFacilityListModel model;
    model.setFacilities({facility});

    const QVariantMap data = model.facilityData("fintraffic:1");
    EXPECT_EQ(data.value("spacesAvailable").toInt(), -1);
    EXPECT_EQ(data.value("reportedCapacity").toInt(), -1);
}

TEST(ParkingFacilityListModel, searchesFacilityNamesAndIdsCaseInsensitively) {
    ParkingFacility central;
    central.id = "fintraffic:central";
    central.name = "Central parking";

    ParkingFacility station;
    station.id = "fintraffic:station";
    station.name = "Railway station";

    ParkingFacilityListModel model;
    model.setFacilities({central, station});

    model.setSearchText("CENTRAL");
    ASSERT_EQ(model.rowCount(), 1);
    EXPECT_EQ(model.data(model.index(0), ParkingFacilityListModel::FacilityIdRole).toString(),
              "fintraffic:central");

    model.setSearchText("fintraffic:station");
    ASSERT_EQ(model.rowCount(), 1);
    EXPECT_EQ(model.data(model.index(0), ParkingFacilityListModel::FacilityIdRole).toString(),
              "fintraffic:station");

    EXPECT_FALSE(model.facilityData("fintraffic:central").isEmpty());
}
