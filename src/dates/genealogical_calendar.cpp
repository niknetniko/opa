/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "genealogical_calendar.h"

#include "french_republican_calendar.h"
#include "qt_calendar_wrapper.h"

#include <QDate>

const GenealogicalCalendar& GenealogicalCalendar::get(const System system) {
    static const QtCalendarWrapper gregorian(QCalendar::System::Gregorian);
    static const QtCalendarWrapper julian(QCalendar::System::Julian);
    static const FrenchRepublicanCalendar french;

    switch (system) {
        case System::GREGORIAN:
            return gregorian;
        case System::JULIAN:
            return julian;
        case System::FRENCH_REPUBLICAN:
            return french;
    }
    Q_UNREACHABLE();
}

int GenealogicalCalendar::NewYear::calendarYear(const int writtenYear, const int month, const int day) const {
    // Days before the new-year day belong to the next year counted from 1 January.
    return std::pair(month, day) < std::pair(this->month, this->day) ? writtenYear + 1 : writtenYear;
}

QDate GenealogicalCalendar::dateFromParts(int year, int month, int day, std::optional<NewYear> newYear) const {
    Q_ASSERT(!(newYear && hasFixedNewYear()));

    if (newYear) {
        year = newYear->calendarYear(year, month, day);
    }
    return fromParts(year, month, day);
}
