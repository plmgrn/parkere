#include "model/ParkingFacilityListModel.h"
#include "model/ParkingAreaListModel.h"
#include "model/SelectionModel.h"
#include "logger.hpp"

#include <QDateTime>
#include <gtest/gtest.h>

namespace {

class TestLogger final : public parkere::common::ILogger {
public:
    void log(parkere::common::LogLevel, std::string_view) override {}
};

} // namespace

TEST(ParkingFacilityListModel, exposesFacilityReadingAndTimestamp) {
    TestLogger logger;
    ParkingFacility facility;
    facility.id = parkere::parking::ParkingFacilityId{"fintraffic:1"};
    facility.name = "Station";
    facility.position = {24.9, 60.2};
    facility.spacesAvailable = 12;
    facility.reportedCapacity = 50;
    facility.utilizationTime = "2026-11-25T13:00:00+02:00";
    facility.openNow = false;
    ParkingFacilityListModel model{logger};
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
    TestLogger logger;
    ParkingFacility facility;
    facility.id = parkere::parking::ParkingFacilityId{"fintraffic:1"};
    facility.spacesAvailable = 12;
    facility.reportedCapacity = 50;
    facility.utilizationTime = "not-a-timestamp";
    ParkingFacilityListModel model{logger};
    model.setFacilities({facility});

    const QVariantMap data = model.facilityData("fintraffic:1");
    EXPECT_EQ(data.value("spacesAvailable").toInt(), -1);
    EXPECT_EQ(data.value("reportedCapacity").toInt(), -1);
}

TEST(ParkingFacilityListModel, searchesFacilityNamesAndIdsCaseInsensitively) {
    TestLogger logger;
    ParkingFacility central;
    central.id = parkere::parking::ParkingFacilityId{"fintraffic:central"};
    central.name = "Central parking";

    ParkingFacility station;
    station.id = parkere::parking::ParkingFacilityId{"fintraffic:station"};
    station.name = "Railway station";

    ParkingFacilityListModel model{logger};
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

TEST(SelectionModel, selectsAreaAndFacilityWithoutExposingRolesToController) {
    TestLogger logger;
    ParkingArea area;
    area.data.polygon.id = ParkingAreaId{"area"};
    area.data.name = "Street";
    ParkingAreaListModel areas;
    areas.setAreas({area});

    ParkingFacility facility;
    facility.id = parkere::parking::ParkingFacilityId{"facility"};
    facility.name = "Garage";
    ParkingFacilityListModel facilities{logger};
    facilities.setFacilities({facility});
    facilities.setSearchText("other");

    SelectionModel selection;
    selection.selectArea("area", areas);
    EXPECT_TRUE(selection.hasSelection());
    EXPECT_FALSE(selection.isFacility());
    EXPECT_EQ(selection.selectedArea().value("name").toString(), "Street");

    selection.selectFacility("facility", facilities);
    EXPECT_TRUE(selection.isFacility());
    EXPECT_TRUE(selection.selectedArea().value("isFacility").toBool());
    EXPECT_EQ(selection.selectedArea().value("name").toString(), "Garage");

    facility.name = "Updated garage";
    facilities.setFacilities({facility});
    selection.selectFacility("facility", facilities);
    EXPECT_EQ(selection.selectedArea().value("name").toString(), "Updated garage");

    selection.selectFacility("missing", facilities);
    EXPECT_FALSE(selection.hasSelection());
    EXPECT_FALSE(selection.isFacility());

    selection.selectArea("area", areas);
    selection.selectArea("missing", areas);
    EXPECT_FALSE(selection.hasSelection());
    EXPECT_FALSE(selection.isFacility());
    EXPECT_TRUE(selection.selectedArea().isEmpty());
}
