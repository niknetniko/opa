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
#include <stdexcept>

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

[[noreturn]] void failToRead(const QString& reason) {
    throw std::runtime_error(reason.toStdString());
}

template<typename E>
E enumFromJson(const QJsonObject& json, const QString& key) {
    const auto name = json[key].toString();
    if (!isValidEnum<E>(name)) {
        failToRead(u"Unknown %1 \"%2\""_s.arg(key, name));
    }
    return enumFromString<E>(name);
}

DatePoint pointFromJson(const QJsonObject& json) {
    if (!json[u"year"_s].isDouble()) {
        failToRead(u"Missing year"_s);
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
            failToRead(u"Invalid time"_s);
        }
    }

    auto point = DatePoint::fromParts(
        enumFromJson<DatePoint::Quality>(json, u"quality"_s),
        enumFromJson<GenealogicalCalendar::System>(json, u"calendar"_s),
        json[u"year"_s].toInt(),
        optionalInt(u"month"_s),
        optionalInt(u"day"_s),
        newYear,
        time
    );
    if (!point) {
        failToRead(point.error());
    }
    return *point;
}

std::optional<QDate> boundFromJson(const QJsonObject& json, const QString& key) {
    const auto value = json[key];
    if (value.isUndefined()) {
        return std::nullopt;
    }
    const auto date = value.isDouble() ? QDate::fromJulianDay(value.toInteger()) : QDate();
    if (!date.isValid()) {
        failToRead(u"Invalid %1"_s.arg(key));
    }
    return date;
}
}

GenealogicalDate GenealogicalDate::fromDatabase(const QString& text) {
    if (text.isEmpty()) {
        return {};
    }

    QJsonParseError parseError;
    const auto document = QJsonDocument::fromJson(text.toUtf8(), &parseError);
    const auto object = document.object();
    const auto storedText = object[u"text"_s].toString();

    // The database is written by toDatabaseFormat, so anything else means the data was changed outside Opa.
    // The bounds are trusted as stored: they are not calculated again from the points.
    try {
        if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
            failToRead(u"Not a JSON object"_s);
        }

        GenealogicalDate date;
        date.text_ = storedText;
        date.dateType_ = enumFromJson<DateType>(object, u"type"_s);
        if (object.contains(u"start"_s)) {
            date.start_ = pointFromJson(object[u"start"_s].toObject());
        }
        if (object.contains(u"end"_s)) {
            date.end_ = pointFromJson(object[u"end"_s].toObject());
        }
        date.earliest_ = boundFromJson(object, u"earliest"_s);
        date.latest_ = boundFromJson(object, u"latest"_s);

        // create() calculates the earliest day from the start and the latest from the end, so they come in pairs.
        if (date.start_.has_value() != date.earliest_.has_value() ||
            date.end_.has_value() != date.latest_.has_value()) {
            failToRead(u"The earliest and latest day do not match the points"_s);
        }
        if (date.earliest_ && date.latest_ && *date.earliest_ > *date.latest_) {
            failToRead(u"The date ends before it starts"_s);
        }

        return date;
    } catch (const std::exception& error) {
        // Keep the text, so the user still sees what was entered, and log loudly instead of failing silently.
        qCCritical(OPA) << "Cannot read stored date" << text << error.what();
        return storedText.isEmpty() ? GenealogicalDate() : *create(MOMENT, {}, {}, storedText);
    }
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

    if (this->earliest_) {
        object[u"earliest"_s] = this->earliest_->toJulianDay();
    }
    if (this->latest_) {
        object[u"latest"_s] = this->latest_->toJulianDay();
    }

    return QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Compact));
}


QDebug operator<<(QDebug dbg, const GenealogicalDate& date) {
    const QDebugStateSaver saver(dbg);
    dbg.nospace() << date.toDatabaseFormat();
    return dbg;
}
