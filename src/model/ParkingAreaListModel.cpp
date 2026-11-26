/**
 * @file ParkingAreaListModel.cpp
 * @brief Implements the unfiltered parking-area list Model.
 */

#include "model/ParkingAreaListModel.h"

#include <QDateTime>
#include <QGeoCoordinate>
#include <QRegularExpression>
#include <QStringList>
#include <QVariantList>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <limits>
#include <optional>
#include <unordered_map>

namespace {

/**
 * @brief Stores the inclusive start and exclusive end of a daily time range.
 */
struct TimeRange {
    int startMinute;
    int endMinute;
};

/**
 * @brief Stores parsed schedule ranges and whether the source was understood.
 */
struct ParsedSchedule {
    bool known{true};
    std::vector<TimeRange> ranges;
};

/**
 * @brief Converts a domain point into a Qt coordinate.
 * @param point The longitude/latitude point.
 * @return The corresponding Qt coordinate.
 */
QGeoCoordinate toGeoCoordinate(const parkere::geo::GeoPoint& point)
{
    return QGeoCoordinate(point.lat, point.lon);
}

/**
 * @brief Checks whether an optional schedule contains non-whitespace text.
 * @param value The optional schedule.
 * @return True when it contains a nonempty value.
 */
bool hasScheduleValue(const std::optional<std::string>& value)
{
    return value && !QString::fromStdString(*value).trimmed().isEmpty();
}

/**
 * @brief Parses a clock time expressed with a dot separator.
 * @param value The clock-time text.
 * @return Minutes from midnight, or an empty optional if invalid.
 */
std::optional<int> parseClockTime(const QString& value)
{
    const QStringList parts = value.split('.');
    bool ok = false;
    const int hour = parts.front().toInt(&ok);
    if (!ok)
        return std::nullopt;

    int minute = 0;
    if (parts.size() == 2) {
        const int parsedMinute = parts[1].toInt(&ok);
        if (!ok || (parts[1].size() != 1 && parts[1].size() != 2))
            return std::nullopt;
        minute = parts[1].size() == 1 ? parsedMinute * 10 : parsedMinute;
    } else if (parts.size() != 1) {
        return std::nullopt;
    }

    if (minute < 0 || minute >= 60)
        return std::nullopt;
    if (hour == 24 && minute == 0)
        return 24 * 60;
    if (hour < 0 || hour >= 24)
        return std::nullopt;
    return hour * 60 + minute;
}

/**
 * @brief Parses one payment schedule value.
 * @param value The optional source schedule.
 * @return Its ranges and whether the source value was understood.
 */
ParsedSchedule parseSchedule(const std::optional<std::string>& value)
{
    ParsedSchedule parsed;
    if (!value || !hasScheduleValue(value))
        return parsed;

    const QString text = QString::fromStdString(*value).trimmed();
    if (text == QStringLiteral("-"))
        return parsed;
    if (text == QStringLiteral("24")) {
        parsed.ranges.push_back({0, 24 * 60});
        return parsed;
    }

    static const QRegularExpression timeRangePattern(
        QStringLiteral(R"((\d{1,2}(?:\.\d{1,2})?)\s*-\s*(\d{1,2}(?:\.\d{1,2})?))"));
    auto matches = timeRangePattern.globalMatch(text);
    bool foundRange = false;
    while (matches.hasNext()) {
        foundRange = true;
        const QRegularExpressionMatch match = matches.next();
        const std::optional<int> start = parseClockTime(match.captured(1));
        const std::optional<int> end = parseClockTime(match.captured(2));
        if (!start || !end || *start == *end) {
            parsed.known = false;
            continue;
        }
        parsed.ranges.push_back({*start, *end});
    }

    if (foundRange)
        return parsed;

    const QString lowerText = text.toLower();
    if (lowerText.contains(QStringLiteral("h")) || lowerText.contains(QStringLiteral("min"))) {
        parsed.ranges.push_back({0, 24 * 60});
        return parsed;
    }

    parsed.known = false;
    return parsed;
}

/**
 * @brief Selects a payment schedule for a weekday.
 * @param restrictions The area's payment restrictions.
 * @param paid True for the paid schedule, false for the parking-disc schedule.
 * @param dayOfWeek The local weekday from 1 to 7.
 * @return The corresponding optional schedule.
 */
const std::optional<std::string>& scheduleForDay(
    const parkere::parking::ParkingRestrictions& restrictions,
    bool paid,
    int dayOfWeek)
{
    if (paid) {
        if (dayOfWeek == 6)
            return restrictions.paidSaturday;
        if (dayOfWeek == 7)
            return restrictions.paidSunday;
        return restrictions.paidWeekdays;
    }
    if (dayOfWeek == 6)
        return restrictions.parkingDiscSaturday;
    if (dayOfWeek == 7)
        return restrictions.parkingDiscSunday;
    return restrictions.parkingDiscWeekdays;
}

/**
 * @brief Checks whether any schedule exists for one payment type.
 * @param restrictions The area's payment restrictions.
 * @param paid True for paid schedules, false for parking-disc schedules.
 * @return True when at least one schedule has a value.
 */
bool hasAnyScheduleFor(const parkere::parking::ParkingRestrictions& restrictions, bool paid)
{
    if (paid) {
        return hasScheduleValue(restrictions.paidWeekdays)
            || hasScheduleValue(restrictions.paidSaturday)
            || hasScheduleValue(restrictions.paidSunday);
    }
    return hasScheduleValue(restrictions.parkingDiscWeekdays)
        || hasScheduleValue(restrictions.parkingDiscSaturday)
        || hasScheduleValue(restrictions.parkingDiscSunday);
}

/**
 * @brief Represents whether a payment rule is active or could not be resolved.
 */
enum class RuleActivity {
    Inactive,
    Active,
    Unknown
};

/**
 * @brief Determines schedule activity, including ranges spanning midnight.
 * @param todayValue The current weekday's schedule.
 * @param yesterdayValue The previous weekday's schedule.
 * @param minuteOfDay The local minute from midnight.
 * @return The rule activity.
 */
RuleActivity scheduleActivity(const std::optional<std::string>& todayValue,
                              const std::optional<std::string>& yesterdayValue,
                              int minuteOfDay)
{
    const ParsedSchedule today = parseSchedule(todayValue);
    const ParsedSchedule yesterday = parseSchedule(yesterdayValue);
    bool active = false;

    for (const TimeRange& range : today.ranges) {
        active = active || (range.startMinute < range.endMinute
                                ? minuteOfDay >= range.startMinute
                                    && minuteOfDay < range.endMinute
                                : minuteOfDay >= range.startMinute);
    }
    for (const TimeRange& range : yesterday.ranges) {
        if (range.startMinute > range.endMinute)
            active = active || minuteOfDay < range.endMinute;
    }

    if (active)
        return RuleActivity::Active;
    if (!today.known || !yesterday.known)
        return RuleActivity::Unknown;
    return RuleActivity::Inactive;
}

/**
 * @brief Resolves whether one payment rule applies at a selected time.
 * @param restrictions The area's payment restrictions.
 * @param paid True for the paid rule, false for the parking-disc rule.
 * @param selectedTime The selected date and time.
 * @return The rule activity.
 */
RuleActivity paymentRuleActivity(const parkere::parking::ParkingRestrictions& restrictions,
                                 bool paid,
                                 const QDateTime& selectedTime)
{
    const QDateTime localTime = selectedTime.toLocalTime();
    const int day = localTime.date().dayOfWeek();
    const int previousDay = day == 1 ? 7 : day - 1;
    return scheduleActivity(scheduleForDay(restrictions, paid, day),
                            scheduleForDay(restrictions, paid, previousDay),
                            localTime.time().hour() * 60 + localTime.time().minute());
}

/**
 * @brief Formats the available payment schedules for display.
 * @param restrictions The area's payment restrictions.
 * @return A human-readable schedule summary.
 */
QString scheduleSummary(const parkere::parking::ParkingRestrictions& restrictions)
{
    QStringList lines;
    const auto appendRule = [&lines](const QString& name,
                                     const std::optional<std::string>& weekdays,
                                     const std::optional<std::string>& saturday,
                                     const std::optional<std::string>& sunday) {
        QStringList days;
        const auto addDay = [&days](const QString& day,
                                    const std::optional<std::string>& value) {
            if (!hasScheduleValue(value))
                return;
            const QString text = QString::fromStdString(*value).trimmed();
            if (text != QStringLiteral("-"))
                days.push_back(day + QStringLiteral(" ") + text);
        };
        addDay(QStringLiteral("weekdays"), weekdays);
        addDay(QStringLiteral("Saturday"), saturday);
        addDay(QStringLiteral("Sunday"), sunday);
        if (!days.isEmpty())
            lines.push_back(name + QStringLiteral(": ") + days.join(QStringLiteral(", ")));
    };

    appendRule(QStringLiteral("Paid"), restrictions.paidWeekdays,
               restrictions.paidSaturday, restrictions.paidSunday);
    appendRule(QStringLiteral("Parking disc"), restrictions.parkingDiscWeekdays,
               restrictions.parkingDiscSaturday, restrictions.parkingDiscSunday);

    const QString restrictionType =
        restrictions.type ? QString::fromStdString(*restrictions.type).toLower() : QString();
    if (!hasAnyScheduleFor(restrictions, true)
        && restrictionType.contains(QStringLiteral("maksullinen"))) {
        lines.push_back(QStringLiteral("Paid: all day"));
    }
    if (!hasAnyScheduleFor(restrictions, false)
        && restrictionType.contains(QStringLiteral("kiekko"))) {
        lines.push_back(QStringLiteral("Parking disc: all day"));
    }

    if (lines.isEmpty())
        return QStringLiteral("No payment schedule listed");
    return lines.join(QLatin1Char('\n'));
}

/**
 * @brief Resolves the payment type effective at a selected time.
 * @param restrictions The area's payment restrictions.
 * @param selectedTime The selected date and time.
 * @return The effective payment type.
 */
PaymentType paymentTypeAt(const parkere::parking::ParkingRestrictions& restrictions,
                          const QDateTime& selectedTime)
{
    if (!selectedTime.isValid())
        return PaymentType::Unknown;

    RuleActivity paid = paymentRuleActivity(restrictions, true, selectedTime);
    RuleActivity parkingDisc = paymentRuleActivity(restrictions, false, selectedTime);
    const QString restrictionType =
        restrictions.type ? QString::fromStdString(*restrictions.type).toLower() : QString();

    if (!hasAnyScheduleFor(restrictions, true)
        && restrictionType.contains(QStringLiteral("maksullinen"))) {
        paid = RuleActivity::Active;
    }
    if (!hasAnyScheduleFor(restrictions, false)
        && restrictionType.contains(QStringLiteral("kiekko"))) {
        parkingDisc = RuleActivity::Active;
    }

    if (paid == RuleActivity::Active)
        return PaymentType::Paid;
    if (paid == RuleActivity::Unknown)
        return PaymentType::Unknown;
    if (parkingDisc == RuleActivity::Active)
        return PaymentType::ParkingDisc;
    if (parkingDisc == RuleActivity::Unknown)
        return PaymentType::Unknown;
    return PaymentType::Free;
}

} // namespace

ParkingAreaListModel::ParkingAreaListModel(QObject* parent)
    : QAbstractListModel(parent)
{
}

int ParkingAreaListModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(rows_.size());
}

QVariant ParkingAreaListModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= rowCount())
        return {};
    return roleValue(rows_[static_cast<std::size_t>(index.row())], role);
}

QHash<int, QByteArray> ParkingAreaListModel::roleNames() const
{
    return {
        {AreaIdRole, "areaId"},
        {NameRole, "name"},
        {ZoneRole, "zone"},
        {PaymentTypeRole, "paymentType"},
        {PaymentScheduleRole, "paymentSchedule"},
        {CapacityRole, "capacity"},
        {MaximumStayRole, "maximumStay"},
        {ScoreRole, "score"},
        {LevelRole, "level"},
        {ConfidenceRole, "confidence"},
        {SourceTimeRole, "sourceTime"},
        {PathRole, "polygonPath"},
        {CenterRole, "center"},
        {HelsinkiParkingClassRole, "helsinkiParkingClass"},
        {HelsinkiClassDescriptionRole, "helsinkiClassDescription"},
        {HelsinkiTypeRole, "helsinkiParkingType"},
        {HelsinkiValidHoursRole, "helsinkiValidHours"},
        {HelsinkiDurationRole, "helsinkiDuration"},
        {HelsinkiResidentPermitRole, "helsinkiResidentPermit"},
    };
}

void ParkingAreaListModel::setAreas(const std::vector<ParkingArea>& areas)
{
    const int oldCount = rowCount();

    beginResetModel();
    rows_.clear();
    for (const ParkingArea& area : areas)
        rows_.push_back({area, std::nullopt});
    endResetModel();

    if (rowCount() != oldCount)
        emit countChanged();
}

void ParkingAreaListModel::setEstimates(const std::vector<OccupancyEstimate>& estimates)
{
    if (rows_.empty())
        return;

    std::unordered_map<std::string, const OccupancyEstimate*> byId;
    for (const OccupancyEstimate& estimate : estimates)
        byId[estimate.areaId] = &estimate;

    // Areas without an estimate become Unknown
    for (Row& row : rows_) {
        const auto it = byId.find(row.area.data.polygon.id);
        row.estimate = it != byId.end() ? std::optional<OccupancyEstimate>(*it->second)
                                        : std::nullopt;
    }

    if (rowCount() > 0) {
        emit dataChanged(index(0), index(rowCount() - 1),
                         {ScoreRole, LevelRole, ConfidenceRole, SourceTimeRole});
    }
}

void ParkingAreaListModel::setSelectedTime(const QDateTime& time)
{
    if (selectedTime_ == time)
        return;
    selectedTime_ = time;

    beginResetModel();
    endResetModel();
}

std::vector<std::string> ParkingAreaListModel::areaIds() const
{
    std::vector<std::string> ids;
    ids.reserve(rows_.size());
    for (const Row& row : rows_)
        ids.push_back(row.area.data.polygon.id);
    return ids;
}

bool ParkingAreaListModel::contains(const QString& areaId) const
{
    return indexOf(areaId) >= 0;
}

QVariantMap ParkingAreaListModel::areaData(const QString& areaId) const
{
    const int i = indexOf(areaId);
    if (i < 0)
        return {};

    const Row& row = rows_[static_cast<std::size_t>(i)];
    QVariantMap result;
    const QHash<int, QByteArray> roles = roleNames();
    for (auto it = roles.cbegin(); it != roles.cend(); ++it)
        result.insert(QString::fromUtf8(it.value()), roleValue(row, it.key()));
    return result;
}

int ParkingAreaListModel::indexOf(const QString& areaId) const
{
    const std::string id = areaId.toStdString();
    for (std::size_t i = 0; i < rows_.size(); ++i) {
        if (rows_[i].area.data.polygon.id == id)
            return static_cast<int>(i);
    }
    return -1;
}

QVariant ParkingAreaListModel::roleValue(const Row& row, int role) const
{
    const ParkingArea& area = row.area;

    switch (role) {
    case AreaIdRole:
        return QString::fromStdString(area.data.polygon.id);
    case NameRole:
        return QString::fromStdString(area.data.name);
    case ZoneRole:
        return QString::fromStdString(area.zone);
    case PaymentTypeRole:
        return static_cast<int>(paymentTypeFor(row));
    case PaymentScheduleRole:
        return area.data.restrictions
            ? scheduleSummary(*area.data.restrictions)
            : QStringLiteral("No schedule provided");
    case CapacityRole: {
        if (!area.data.polygon.capacity || !std::isfinite(*area.data.polygon.capacity)
            || *area.data.polygon.capacity < 0.0) {
            return -1;
        }
        return static_cast<int>(std::min(
            *area.data.polygon.capacity,
            static_cast<double>(std::numeric_limits<int>::max())));
    }
    case MaximumStayRole: {
        if (area.polygon.restrictions) {
            const auto& maximumStay = area.polygon.restrictions->maximumStay;
            if (hasScheduleValue(maximumStay)) {
                const QString value = QString::fromStdString(*maximumStay).trimmed();
                if (value != QStringLiteral("-"))
                    return value + QStringLiteral(" h");
            }
        }
        if (area.polygon.helsinkiParkingInfo) {
            const auto& duration = area.polygon.helsinkiParkingInfo->duration;
            if (hasScheduleValue(duration)) {
                const QString value = QString::fromStdString(*duration).trimmed();
                if (value != QStringLiteral("-"))
                    return value;
            }
        }
        return QString();
    }
    case ScoreRole:
        return row.estimate
            ? (row.estimate->score < 0
                   ? -1
                   : std::clamp(row.estimate->score, 0, 100))
            : -1;
    case LevelRole:
        return static_cast<int>(row.estimate ? row.estimate->level : OccupancyLevel::Unknown);
    case ConfidenceRole:
        return row.estimate && row.estimate->confidence
            ? *row.estimate->confidence
            : -1.0;
    case SourceTimeRole:
        if (!row.estimate || !row.estimate->sourceTime)
            return -1;
        return static_cast<qlonglong>(
            std::chrono::duration_cast<std::chrono::milliseconds>(
                row.estimate->sourceTime->time_since_epoch()).count());
    case PathRole: {
        QVariantList path;
        for (const parkere::geo::GeoPoint& point : area.data.polygon.vertices)
            path.append(QVariant::fromValue(toGeoCoordinate(point)));
        return path;
    }
    case CenterRole:
        return QVariant::fromValue(toGeoCoordinate(area.data.polygon.centroid));
    case HelsinkiParkingClassRole:
        return area.data.helsinkiParkingInfo
            ? static_cast<int>(area.data.helsinkiParkingInfo->classification)
            : -1;
    case HelsinkiClassDescriptionRole:
    case HelsinkiTypeRole:
    case HelsinkiValidHoursRole:
    case HelsinkiDurationRole:
    case HelsinkiResidentPermitRole: {
        if (!area.data.helsinkiParkingInfo)
            return QString();
        const auto& info = *area.data.helsinkiParkingInfo;
        const std::optional<std::string>* value = nullptr;
        switch (role) {
        case HelsinkiClassDescriptionRole: value = &info.classDescription; break;
        case HelsinkiTypeRole: value = &info.type; break;
        case HelsinkiValidHoursRole: value = &info.validHours; break;
        case HelsinkiDurationRole: value = &info.duration; break;
        case HelsinkiResidentPermitRole: value = &info.residentPermit; break;
        default: break;
        }
        return value != nullptr && *value ? QString::fromStdString(**value) : QString();
    }
    default:
        return {};
    }
}

PaymentType ParkingAreaListModel::paymentTypeFor(const Row& row) const
{
    return row.area.data.restrictions
        ? paymentTypeAt(*row.area.data.restrictions, selectedTime_)
        : row.area.paymentType;
}
