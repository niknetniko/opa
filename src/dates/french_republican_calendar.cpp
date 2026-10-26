/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "french_republican_calendar.h"

#include <KLazyLocalizedString>
#include <KLocalizedString>
#include <QDate>

namespace {
// Years I to XIV; the calendar was abolished after 10 Nivôse XIV (31 December 1805).
constexpr int firstYear = 1;
constexpr int lastYear = 14;

bool isSextile(const int year) {
    return year % 4 == 3;
}
}

int FrenchRepublicanCalendar::monthsInYear(const int year) const {
    return year >= firstYear && year <= lastYear ? 13 : 0;
}

int FrenchRepublicanCalendar::daysInMonth(const int month, const int year) const {
    if (month < 1 || month > monthsInYear(year)) {
        return 0;
    }
    // The 13th month is the 5 or 6 complementary days.
    if (month == 13) {
        return isSextile(year) ? 6 : 5;
    }
    return 30;
}

namespace {
constexpr KLazyLocalizedString monthNames[] = {
    kli18nc("French Republican Calendar", "Vendémiaire"),
    kli18nc("French Republican Calendar", "Brumaire"),
    kli18nc("French Republican Calendar", "Frimaire"),
    kli18nc("French Republican Calendar", "Nivôse"),
    kli18nc("French Republican Calendar", "Pluviôse"),
    kli18nc("French Republican Calendar", "Ventôse"),
    kli18nc("French Republican Calendar", "Germinal"),
    kli18nc("French Republican Calendar", "Floréal"),
    kli18nc("French Republican Calendar", "Prairial"),
    kli18nc("French Republican Calendar", "Messidor"),
    kli18nc("French Republican Calendar", "Thermidor"),
    kli18nc("French Republican Calendar", "Fructidor"),
    kli18nc("French Republican Calendar", "complimentary days"),
};
}


QString FrenchRepublicanCalendar::monthName(
    const QLocale& locale,
    const int month,
    const int year,
    const QLocale::FormatType format
) const {
    Q_UNUSED(format);
    Q_UNUSED(year);

    if (month < 1 || month > std::ssize(monthNames)) {
        return {};
    }
    return monthNames[month - 1].toString(locale.uiLanguages(QLocale::TagSeparator::Underscore));
}

bool FrenchRepublicanCalendar::hasFixedNewYear() const {
    return true;
}

QDate FrenchRepublicanCalendar::fromParts(const int year, const int month, const int day) const {
    if (day < 1 || day > daysInMonth(month, year)) {
        return {};
    }

    // From Gramps (gramps/gen/lib/gcalendar.py, french_sdn): a fixed four-year cycle, which gives the
    // historical leap years III, VII and XI.
    return QDate::fromJulianDay(year * 1461 / 4 + (month - 1) * 30 + day + 2375474);
}
