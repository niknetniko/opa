/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "date_formatter.h"

#include "date_vocabulary.h"

#include <KLocalizedString>
#include <QStringList>

using namespace Qt::Literals::StringLiterals;

QString formatDate(const GenealogicalDate& date, const QLocale& locale) {
    const auto start = date.start();
    const auto end = date.end();
    if (!start && !end) {
        return date.text();
    }

    const auto words = DateVocabulary::localized();
    const auto join = [](const QString& word, const QString& point) { return word + u' ' + point; };

    if (date.type() == GenealogicalDate::RANGE) {
        if (start && end) {
            return join(words.from.first(), formatDatePoint(*start, locale)) + u' ' +
                   join(words.to.first(), formatDatePoint(*end, locale));
        }
        return start ? join(words.from.first(), formatDatePoint(*start, locale))
                     : join(words.to.first(), formatDatePoint(*end, locale));
    }

    if (start && end) {
        if (*start == *end) {
            return formatDatePoint(*start, locale);
        }
        return join(words.between.first(), formatDatePoint(*start, locale)) + u' ' +
               join(words.betweenAnd.first(), formatDatePoint(*end, locale));
    }
    return start ? join(words.after.first(), formatDatePoint(*start, locale))
                 : join(words.before.first(), formatDatePoint(*end, locale));
}

QString formatDatePoint(const DatePoint& point, const QLocale& locale) {
    const auto words = DateVocabulary::localized();
    const auto& calendar = GenealogicalCalendar::get(point.calendar());

    QStringList parts;
    switch (point.quality()) {
        case DatePoint::EXACT:
            break;
        case DatePoint::ABOUT:
            parts.append(words.about.first());
            break;
        case DatePoint::ESTIMATED:
            parts.append(words.estimated.first());
            break;
        case DatePoint::CALCULATED:
            parts.append(words.calculated.first());
            break;
    }
    if (const auto day = point.day()) {
        parts.append(QString::number(*day));
    }
    if (const auto month = point.month()) {
        parts.append(calendar.monthName(locale, *month, point.year(), QLocale::LongFormat));
    }
    if (point.calendar() == GenealogicalCalendar::System::FRENCH_REPUBLICAN) {
        parts.append(words.frenchYear.first());
        parts.append(toRoman(point.year()));
    } else {
        parts.append(QString::number(point.year()));
    }
    if (const auto time = point.time()) {
        parts.append(time->toString(u"HH:mm"_s));
    }
    if (point.calendar() == GenealogicalCalendar::System::JULIAN) {
        parts.append(u'(' + words.julian.first() + u')');
    }
    if (const auto newYear = point.newYear()) {
        // Only calendars with the months of the Gregorian calendar can have another start of the year.
        parts.append(
            u'(' + words.newYear.first() + u' ' + QString::number(newYear->day) + u' ' +
            locale.monthName(newYear->month, QLocale::LongFormat) + u')'
        );
    }
    return parts.join(u' ');
}

QString formatLifeSpan(const GenealogicalDate& born, const GenealogicalDate& died) {
    const auto year = [](const GenealogicalDate& date) -> QString {
        const auto day = date.earliest() ? date.earliest() : date.latest();
        return day ? QString::number(day->year()) : QString();
    };

    const auto bornYear = year(born);
    const auto diedYear = year(died);
    if (bornYear.isEmpty() && diedYear.isEmpty()) {
        return {};
    }
    return i18nc(
        "@item the years a person lived, %1 the year of birth, %2 the year of death; either may be empty",
        "%1–%2",
        bornYear,
        diedYear
    );
}
