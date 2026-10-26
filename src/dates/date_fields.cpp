/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "date_fields.h"

#include "date_formatter.h"
#include "date_parser.h"

#include <KLocalizedString>

namespace {
// A year that exists in the calendar and has the longest months, for limits when the year is unknown.
int representativeYear(const GenealogicalCalendar::System calendar) {
    // Year III of the French Republican calendar has six complementary days; 2000 has a 29 February.
    return calendar == GenealogicalCalendar::System::FRENCH_REPUBLICAN ? 3 : 2000;
}

DateFields::Point fieldsFromPoint(const DatePoint& point) {
    return {
        .day = point.day().value_or(0),
        .month = point.month().value_or(0),
        .year = point.year(),
        .calendar = point.calendar(),
        .quality = point.quality(),
        .newYear = point.newYear(),
        .time = point.time(),
    };
}

std::expected<DatePoint, QString> pointFromFields(const DateFields::Point& point, const bool isEnd) {
    if (point.year == 0) {
        return std::unexpected(isEnd ? i18n("Enter a year for the end.") : i18n("Enter a year."));
    }
    return DatePoint::fromParts(
        point.quality,
        point.calendar,
        point.year,
        point.month > 0 ? std::optional(point.month) : std::nullopt,
        point.day > 0 ? std::optional(point.day) : std::nullopt,
        point.newYear,
        point.time
    );
}

}

bool DateFields::hasTwoPoints(const Kind kind) {
    return kind == Kind::Between || kind == Kind::FromTo;
}

bool DateFields::Point::isEmpty() const {
    return day == 0 && month == 0 && year == 0 && !time.has_value();
}

int DateFields::Point::monthsInYear() const {
    const auto& system = GenealogicalCalendar::get(calendar);
    if (const auto months = year > 0 ? system.monthsInYear(year) : 0; months > 0) {
        return months;
    }
    return system.monthsInYear(representativeYear(calendar));
}

int DateFields::Point::maximumDay() const {
    const auto& system = GenealogicalCalendar::get(calendar);
    const int knownYear = year > 0 && system.monthsInYear(year) > 0 ? year : representativeYear(calendar);
    if (month >= 1 && month <= system.monthsInYear(knownYear)) {
        return system.daysInMonth(month, knownYear);
    }
    int maximum = 0;
    for (int candidate = 1; candidate <= system.monthsInYear(knownYear); ++candidate) {
        maximum = std::max(maximum, system.daysInMonth(candidate, knownYear));
    }
    return maximum;
}

static DateFields fieldsOfPoints(const GenealogicalDate& date) {
    using Kind = DateFields::Kind;
    const auto start = date.start();
    const auto end = date.end();
    if (!start && !end) {
        return {};
    }

    const bool lasted = date.type() == GenealogicalDate::RANGE;
    if (!start) {
        return {.kind = lasted ? Kind::To : Kind::Before, .start = fieldsFromPoint(*end), .end = {}};
    }
    if (!end) {
        return {.kind = lasted ? Kind::From : Kind::After, .start = fieldsFromPoint(*start), .end = {}};
    }
    if (!lasted && *start == *end) {
        return {.kind = Kind::Single, .start = fieldsFromPoint(*start), .end = {}};
    }
    return {
        .kind = lasted ? Kind::FromTo : Kind::Between,
        .start = fieldsFromPoint(*start),
        .end = fieldsFromPoint(*end),
    };
}

DateFields DateFields::fromDate(const GenealogicalDate& date) {
    auto fields = fieldsOfPoints(date);
    if (date.start() || date.end()) {
        fields.text = date.text();
    }
    return fields;
}

std::expected<GenealogicalDate, QString> DateFields::toDate() const {
    using enum GenealogicalDate::DateType;

    if (hasTwoPoints(kind)) {
        if (start.isEmpty() && end.isEmpty()) {
            return GenealogicalDate();
        }
        const auto first = pointFromFields(start, false);
        if (!first) {
            return std::unexpected(first.error());
        }
        const auto second = pointFromFields(end, true);
        if (!second) {
            return std::unexpected(second.error());
        }
        return GenealogicalDate::create(kind == Kind::FromTo ? RANGE : MOMENT, *first, *second, text);
    }

    if (start.isEmpty()) {
        return GenealogicalDate();
    }
    const auto point = pointFromFields(start, false);
    if (!point) {
        return std::unexpected(point.error());
    }
    switch (kind) {
        case Kind::Single:
            return GenealogicalDate::create(MOMENT, *point, *point, text);
        case Kind::Before:
            return GenealogicalDate::create(MOMENT, std::nullopt, *point, text);
        case Kind::After:
            return GenealogicalDate::create(MOMENT, *point, std::nullopt, text);
        case Kind::From:
            return GenealogicalDate::create(RANGE, *point, std::nullopt, text);
        case Kind::To:
            return GenealogicalDate::create(RANGE, std::nullopt, *point, text);
        case Kind::Between:
        case Kind::FromTo:
            break;
    }
    Q_UNREACHABLE();
}

GenealogicalDate textOnlyDate(const QString& text) {
    // Without points, creating a date cannot fail.
    return *GenealogicalDate::create(GenealogicalDate::MOMENT, std::nullopt, std::nullopt, text);
}

DateInput DateInput::read(const QString& text) {
    const auto trimmed = text.trimmed();
    if (trimmed.isEmpty()) {
        return {};
    }

    const auto fields = parseDate(trimmed);
    if (!fields) {
        return {
            .status = Status::NotRecognised,
            .date = textOnlyDate(trimmed),
            .fields = {},
            .problem = {},
            .text = trimmed,
        };
    }
    const auto date = fields->toDate();
    if (!date) {
        return {
            .status = Status::Invalid,
            .date = textOnlyDate(trimmed),
            .fields = *fields,
            .problem = date.error(),
            .text = trimmed,
        };
    }
    return {.status = Status::Recognised, .date = *date, .fields = *fields, .problem = {}, .text = trimmed};
}

QString DateInput::readAsHint() const {
    const auto shown = formatDate(date);
    if (status != Status::Recognised || shown == text) {
        return {};
    }
    return i18n("Read as: %1", shown);
}
