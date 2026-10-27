/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "genealogical_date.h"

#include "logging.h"
#include "utils/enum_utils.h"
#include <qloggingcategory.h>

#include <KLocalizedString>
#include <QJsonDocument>
#include <QJsonObject>

using namespace Qt::Literals::StringLiterals;

std::expected<GenealogicalDate, QString> GenealogicalDate::create(
    const DateType type,
    const std::optional<DatePoint>& start,
    const std::optional<DatePoint>& end,
    const QString& text
) {
    GenealogicalDate date;
    date.text_ = text;

    if (!start && !end) {
        return date;
    }

    date.dateType_ = type;
    date.start_ = start;
    date.end_ = end;
    if (start) {
        date.earliest_ = start->earliestDate();
    }
    if (end) {
        date.latest_ = end->latestDate();
    }

    if (date.earliest_ && date.latest_ && *date.earliest_ > *date.latest_) {
        return std::unexpected(i18n("The date ends before it starts."));
    }
    if (const bool singlePoint = start && end && *start == *end;
        !singlePoint &&
        ((start && start->quality() == DatePoint::ABOUT) || (end && end->quality() == DatePoint::ABOUT))) {
        return std::unexpected(i18n("Only a single date can be approximate."));
    }

    return date;
}

bool GenealogicalDate::isNull() const {
    return !start_ && !end_ && text_.isEmpty();
}

GenealogicalDate::DateType GenealogicalDate::type() const {
    return this->dateType_;
}

std::optional<DatePoint> GenealogicalDate::start() const {
    return this->start_;
}

std::optional<DatePoint> GenealogicalDate::end() const {
    return this->end_;
}

QString GenealogicalDate::text() const {
    return this->text_;
}

std::optional<QDate> GenealogicalDate::earliest() const {
    return this->earliest_;
}

std::optional<QDate> GenealogicalDate::latest() const {
    return this->latest_;
}

std::optional<qint64> GenealogicalDate::sortKey() const {
    if (!this->earliest_ && !this->latest_) {
        return std::nullopt;
    }

    if (this->earliest_) {
        return this->earliest_->toJulianDay();
    }

    return this->latest_->toJulianDay();
}

namespace {
QJsonObject pointToJson(const DatePoint& point) {
    QJsonObject object;
    object[u"year"_s] = point.year();
    object[u"calendar"_s] = enumToString(point.calendar());
    if (auto month = point.month()) {
        object[u"month"_s] = *month;
    }
    if (auto day = point.day()) {
        object[u"day"_s] = *day;
    }
    if (auto newYear = point.newYear()) {
        QJsonObject newYearObject;
        newYearObject[u"day"_s] = newYear->day;
        newYearObject[u"month"_s] = newYear->month;
        object[u"newYear"_s] = newYearObject;
    }
    if (const auto time = point.time()) {
        object[u"time"_s] = time->toString(u"HH:mm"_s);
    }

    object[u"quality"_s] = enumToString(point.quality());

    return object;
}
std::expected<DatePoint, QString> pointFromJson(const QJsonObject& json) {
    const auto calendarName = json[u"calendar"_s].toString();
    if (!json[u"year"_s].isDouble() || !isValidEnum<GenealogicalCalendar::System>(calendarName)) {
        return std::unexpected(u"Missing year or unknown calendar"_s);
    }
    const auto optionalInt = [&json](const QString& key) -> std::optional<int> {
        return json.contains(key) ? std::optional(json[key].toInt()) : std::nullopt;
    };

    std::optional<GenealogicalCalendar::NewYear> newYear;
    if (const auto object = json[u"newYear"_s].toObject(); !object.isEmpty()) {
        newYear = GenealogicalCalendar::NewYear {.month = object[u"month"_s].toInt(), .day = object[u"day"_s].toInt()};
    }
    std::optional<QTime> time;
    if (json.contains(u"time"_s)) {
        time = QTime::fromString(json[u"time"_s].toString(), u"HH:mm"_s);
        if (!time->isValid()) {
            return std::unexpected(u"Invalid time"_s);
        }
    }
    const auto qualityName = json[u"quality"_s].toString();
    const auto quality = isValidEnum<DatePoint::Quality>(qualityName) ? enumFromString<DatePoint::Quality>(qualityName)
                                                                      : DatePoint::EXACT;

    return DatePoint::fromParts(
        quality,
        enumFromString<GenealogicalCalendar::System>(calendarName),
        json[u"year"_s].toInt(),
        optionalInt(u"month"_s),
        optionalInt(u"day"_s),
        newYear,
        time
    );
}
}

GenealogicalDate GenealogicalDate::fromDatabase(const QString& text) {
    if (text.isEmpty()) {
        return {};
    }
    const auto object = QJsonDocument::fromJson(text.toUtf8()).object();
    const auto storedText = object[u"text"_s].toString();

    // A stored date that cannot be read is kept as text, so nothing is lost silently.
    const auto fallback = [&](const QString& reason) {
        qCWarning(OPA) << "Cannot read stored date" << text << reason;
        return storedText.isEmpty() ? GenealogicalDate() : *create(MOMENT, {}, {}, storedText);
    };

    std::optional<DatePoint> start;
    std::optional<DatePoint> end;
    for (auto [key, point]: {std::pair(u"start"_s, &start), std::pair(u"end"_s, &end)}) {
        if (!object.contains(key)) {
            continue;
        }
        auto result = pointFromJson(object[key].toObject());
        if (!result) {
            return fallback(result.error());
        }
        *point = *result;
    }

    const auto typeName = object[u"type"_s].toString();
    const auto type = isValidEnum<DateType>(typeName) ? enumFromString<DateType>(typeName) : MOMENT;
    auto date = create(type, start, end, storedText);
    return date ? *date : fallback(date.error());
}

QString GenealogicalDate::toDatabaseFormat() const {
    if (this->isNull()) {
        return {};
    }

    QJsonObject object;

    object[u"type"_s] = enumToString(this->dateType_);
    if (!this->text_.isEmpty()) {
        object[u"text"_s] = this->text_;
    }

    if (this->start_) {
        object[u"start"_s] = pointToJson(*this->start_);
    }
    if (this->end_) {
        object[u"end"_s] = pointToJson(*this->end_);
    }

    return QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Compact));
}


QDebug operator<<(QDebug dbg, const GenealogicalDate& date) {
    const QDebugStateSaver saver(dbg);
    dbg.nospace() << date.toDatabaseFormat();
    return dbg;
}
