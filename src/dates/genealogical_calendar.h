/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include <QLocale>
#include <QMetaEnum>

class GenealogicalCalendar {
    Q_GADGET

public:
    enum class System { GREGORIAN, JULIAN, FRENCH_REPUBLICAN };
    Q_ENUM(System);

    struct NewYear {
        int month;
        int day;

        // The year counted from 1 January of a day written in a year that starts on this day.
        [[nodiscard]] int calendarYear(int writtenYear, int month, int day) const;

        bool operator==(const NewYear&) const = default;
    };

    virtual ~GenealogicalCalendar() = default;

    static const GenealogicalCalendar& get(System system);

    QDate dateFromParts(int year, int month, int day, std::optional<NewYear> newYear = {}) const;

    virtual int monthsInYear(int year) const = 0;
    virtual int daysInMonth(int month, int year) const = 0;
    virtual QString monthName(const QLocale& locale, int month, int year, QLocale::FormatType format) const = 0;
    virtual bool hasFixedNewYear() const = 0;

protected:
    virtual QDate fromParts(int year, int month, int day) const = 0;
};
