/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "qt_calendar_wrapper.h"

#include <QDate>

int QtCalendarWrapper::monthsInYear(const int year) const {
    return this->calendar.monthsInYear(year);
}

int QtCalendarWrapper::daysInMonth(const int month, const int year) const {
    return this->calendar.daysInMonth(month, year);
}

QString QtCalendarWrapper::monthName(
    const QLocale& locale,
    const int month,
    const int year,
    const QLocale::FormatType format
) const {
    return this->calendar.monthName(locale, month, year, format);
}

bool QtCalendarWrapper::hasFixedNewYear() const {
    return false;
}

QDate QtCalendarWrapper::fromParts(const int year, const int month, const int day) const {
    return this->calendar.dateFromParts(year, month, day);
}
