/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "date_point.h"

#include <KLocalizedString>

std::expected<DatePoint, QString> DatePoint::fromParts(
    const Quality quality,
    const GenealogicalCalendar::System system,
    const int year,
    const std::optional<int> month,
    const std::optional<int> day,
    const std::optional<GenealogicalCalendar::NewYear> newYear,
    const std::optional<QTime> time
) {
    if (day && !month) {
        return std::unexpected(i18n("A day needs a month"));
    }

    if (time && !day) {
        return std::unexpected(i18n("A time needs a day"));
    }

    const auto& calendar = GenealogicalCalendar::get(system);

    if (calendar.monthsInYear(year) == 0) {
        return std::unexpected(i18n("Year %1 does not exist in this calendar.", QString::number(year)));
    }

    if (month && (*month < 1 || *month > calendar.monthsInYear(year))) {
        return std::unexpected(i18n("Month %1 does not exist in this calendar", *month));
    }

    if (day && (*day < 1 || *day > calendar.daysInMonth(*month, year))) {
        const QLocale locale;
        return std::unexpected(i18n(
            "%1 %2 has %3 days.",
            calendar.monthName(locale, *month, year, QLocale::LongFormat),
            QString::number(year),
            calendar.daysInMonth(*month, year)
        ));
    }

    if (newYear) {
        if (calendar.hasFixedNewYear()) {
            return std::unexpected(i18n("The start of the year cannot be changed in this calendar."));
        }
        if (newYear->month < 1 || newYear->month > calendar.monthsInYear(year) || newYear->day < 1 ||
            newYear->day > calendar.daysInMonth(newYear->month, year)) {
            return std::unexpected(i18n("The start of the year is not a valid day."));
        }
    }

    return DatePoint(quality, system, year, month, day, newYear, time);
}

DatePoint::Quality DatePoint::quality() const {
    return quality_;
}

int DatePoint::year() const {
    return year_;
}

std::optional<int> DatePoint::month() const {
    return month_;
}

std::optional<int> DatePoint::day() const {
    return day_;
}

GenealogicalCalendar::System DatePoint::calendar() const {
    return calendar_;
}

std::optional<GenealogicalCalendar::NewYear> DatePoint::newYear() const {
    return newYear_;
}

std::optional<QTime> DatePoint::time() const {
    return time_;
}

static bool spansNewYear(const std::optional<int> month, const std::optional<GenealogicalCalendar::NewYear> newYear) {
    if (!newYear || (newYear->month == 1 && newYear->day == 1)) {
        return false;
    }
    return !month || (*month == newYear->month && newYear->day > 1);
}

QDate DatePoint::earliestDate() const {
    const auto& calendar = GenealogicalCalendar::get(this->calendar_);

    if (!day_ && spansNewYear(month_, newYear_)) {
        return calendar.dateFromParts(year_, newYear_->month, newYear_->day);
    }

    return calendar.dateFromParts(year_, month_.value_or(1), day_.value_or(1), newYear_);
}

QDate DatePoint::latestDate() const {
    const auto& calendar = GenealogicalCalendar::get(this->calendar_);
    if (!day_ && spansNewYear(month_, newYear_)) {
        return calendar.dateFromParts(year_ + 1, newYear_->month, newYear_->day).addDays(-1);
    }

    const int month = month_.value_or(calendar.monthsInYear(year_));
    // The length of the month depends on the year it falls in, which the new year can move ("February 1700" with the
    // year starting on 25 March is February 1701, which has no 29th).
    const int calendarYear = newYear_ ? newYear_->calendarYear(year_, month, 1) : year_;
    const int day = day_.value_or(calendar.daysInMonth(month, calendarYear));
    return calendar.dateFromParts(year_, month, day, newYear_);
}

DatePoint::DatePoint(
    const Quality quality,
    const GenealogicalCalendar::System system,
    const int year,
    const std::optional<int> month,
    const std::optional<int> day,
    const std::optional<GenealogicalCalendar::NewYear> newYear,
    const std::optional<QTime> time
) :
    quality_(quality),
    year_(year),
    month_(month),
    day_(day),
    calendar_(system),
    newYear_(newYear),
    time_(time) {
}
