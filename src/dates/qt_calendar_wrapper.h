/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */


#pragma once
#include "genealogical_calendar.h"

#include <QCalendar>

class QtCalendarWrapper : public GenealogicalCalendar {
public:
    explicit QtCalendarWrapper(const QCalendar::System system) : calendar(QCalendar(system)) {
    }

    ~QtCalendarWrapper() override = default;

    int monthsInYear(int year) const override;

    int daysInMonth(int month, int year) const override;

    QString monthName(const QLocale& locale, int month, int year, QLocale::FormatType format) const override;

    bool hasFixedNewYear() const override;

protected:
    QDate fromParts(int year, int month, int day) const override;

private:
    QCalendar calendar;
};
