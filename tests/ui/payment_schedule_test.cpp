#include "model/ParkingAreaListModel.h"

#include <QDate>
#include <QDateTime>
#include <QTime>

#include <gtest/gtest.h>

namespace {

ParkingArea areaWithRestrictions(const parkere::parking::ParkingRestrictions& restrictions)
{
    ParkingArea area;
    area.data.name = "Test area";
    area.paymentType = PaymentType::Unknown;
    area.data.polygon.id = "test-area";
    area.data.restrictions = restrictions;
    return area;
}

QDateTime localDateTime(const QDate& date, const QTime& time)
{
    QDateTime result;
    result.setDate(date);
    result.setTime(time);
    return result;
}

int paymentTypeAt(const ParkingArea& area, const QDate& date, const QTime& time)
{
    ParkingAreaListModel model;
    model.setAreas({area});
    model.setSelectedTime(localDateTime(date, time));
    return model.data(model.index(0, 0), ParkingAreaListModel::PaymentTypeRole).toInt();
}

} // namespace

TEST(ParkingAreaPayment, WeekdayDiscRuleExpiresAtItsEndTime)
{
    parkere::parking::ParkingRestrictions restrictions;
    restrictions.parkingDiscWeekdays = "8-16";
    const ParkingArea area = areaWithRestrictions(restrictions);
    const QDate friday(2026, 11, 20);

    EXPECT_EQ(paymentTypeAt(area, friday, QTime(15, 59)),
              static_cast<int>(PaymentType::ParkingDisc));
    EXPECT_EQ(paymentTypeAt(area, friday, QTime(16, 0)),
              static_cast<int>(PaymentType::Free));
    EXPECT_EQ(paymentTypeAt(area, friday, QTime(17, 0)),
              static_cast<int>(PaymentType::Free));
}

TEST(ParkingAreaPayment, SaturdayIsFreeAndCardKeepsTheWeekdayRule)
{
    parkere::parking::ParkingRestrictions restrictions;
    restrictions.parkingDiscWeekdays = "8-16";
    restrictions.maximumStay = "2";
    const ParkingArea area = areaWithRestrictions(restrictions);

    ParkingAreaListModel model;
    model.setAreas({area});
    model.setSelectedTime(localDateTime(QDate(2026, 11, 21), QTime(10, 0)));

    EXPECT_EQ(model.data(model.index(0, 0), ParkingAreaListModel::PaymentTypeRole).toInt(),
              static_cast<int>(PaymentType::Free));
    const QString schedule =
        model.data(model.index(0, 0), ParkingAreaListModel::PaymentScheduleRole).toString();
    EXPECT_TRUE(schedule.contains("weekdays 8-16"));
    EXPECT_TRUE(schedule.contains("Maximum stay: 2 h"));
}

TEST(ParkingAreaPayment, OvernightRuleCarriesIntoTheFollowingDay)
{
    parkere::parking::ParkingRestrictions restrictions;
    restrictions.parkingDiscWeekdays = "17-6";
    const ParkingArea area = areaWithRestrictions(restrictions);
    const QDate saturday(2026, 11, 21);

    EXPECT_EQ(paymentTypeAt(area, saturday, QTime(1, 0)),
              static_cast<int>(PaymentType::ParkingDisc));
    EXPECT_EQ(paymentTypeAt(area, saturday, QTime(6, 0)),
              static_cast<int>(PaymentType::Free));
}

TEST(ParkingAreaPayment, PaidRuleWinsAndNoRulesAreFree)
{
    parkere::parking::ParkingRestrictions restrictions;
    restrictions.paidWeekdays = "8-18";
    restrictions.parkingDiscWeekdays = "8-16";
    const ParkingArea area = areaWithRestrictions(restrictions);
    const QDate friday(2026, 11, 20);

    EXPECT_EQ(paymentTypeAt(area, friday, QTime(10, 0)),
              static_cast<int>(PaymentType::Paid));
    EXPECT_EQ(paymentTypeAt(areaWithRestrictions({}), friday, QTime(10, 0)),
              static_cast<int>(PaymentType::Free));
}

TEST(ParkingAreaPayment, FilterUsesPaymentTypeAtSelectedTime)
{
    parkere::parking::ParkingRestrictions restrictions;
    restrictions.parkingDiscWeekdays = "8-16";
    const ParkingArea area = areaWithRestrictions(restrictions);

    ParkingAreaListModel model;
    model.setAreas({area});
    model.setSelectedTime(localDateTime(QDate(2026, 11, 20), QTime(10, 0)));
    model.setPaymentTypeFilter(static_cast<int>(PaymentType::ParkingDisc));

    ASSERT_EQ(model.rowCount(), 1);

    model.setSelectedTime(localDateTime(QDate(2026, 11, 20), QTime(16, 0)));
    EXPECT_EQ(model.rowCount(), 0);

    model.setPaymentTypeFilter(-1);
    EXPECT_EQ(model.rowCount(), 1);
}

TEST(ParkingAreaValues, InvalidCapacityAndOccupancyAreReportedAsUnknown)
{
    ParkingArea area;
    area.data.name = "Invalid data";
    area.data.polygon.id = "invalid-data";
    area.data.polygon.capacity = -5.0;
    ParkingAreaListModel model;
    model.setAreas({area});
    model.setEstimates({{"invalid-data", -1, OccupancyLevel::Unknown, {}}});

    EXPECT_EQ(model.data(model.index(0, 0), ParkingAreaListModel::CapacityRole).toInt(), -1);
    EXPECT_EQ(model.data(model.index(0, 0), ParkingAreaListModel::ScoreRole).toInt(), -1);
}

TEST(ParkingAreaValues, OccupancyScoreIsBoundedToContractRange)
{
    ParkingArea area;
    area.data.name = "Out of range";
    area.data.polygon.id = "out-of-range";
    area.data.polygon.capacity = 25.0;
    ParkingAreaListModel model;
    model.setAreas({area});
    model.setEstimates({{"out-of-range", 150, OccupancyLevel::LikelyFull, {}}});

    EXPECT_EQ(model.data(model.index(0, 0), ParkingAreaListModel::ScoreRole).toInt(), 100);
}
