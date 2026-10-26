/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */


#pragma once
#include "genealogical_calendar.h"


class FrenchRepublicanCalendar : public GenealogicalCalendar {
public:
    int monthsInYear(int year) const override;

    int daysInMonth(int month, int year) const override;

    QString monthName(const QLocale& locale, int month, int year, QLocale::FormatType format) const override;

    bool hasFixedNewYear() const override;

protected:
    QDate fromParts(int year, int month, int day) const override;
};
