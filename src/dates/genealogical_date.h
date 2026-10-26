/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "date_point.h"
#include "genealogical_calendar.h"

#include <QDate>
#include <expected>
#include <optional>

/**
 * Represents dates in Opa.
 *
 * Opa supports dates in various calendars and with various levels of precision.
 *
 * Users enter the kind of the date: a moment or a period. Then they also enter one
 * or two points, depending on the kind. The points are the "timestamps": the record
 * the day, the month, and the year in the calendar in which the point was found.
 * These are stored numerically, but they can be optional from the smallest one.
 * For example:
 *
 * - "1850": start and end are the same point.
 * - "between 1850 and 1860", "after 1850 but before 1860": start 1850, end 1860.
 * - "before 1850": no start, end 1850.
 * - "after 1850": start 1850, no end.
 *
 * Internally, every date is a range with two computed boundaries: the earliest and latest date.
 * These are calculated from the input of the user, and converted into the proleptic Georgian
 * calendar (a QDate) and stored as the Julian day in the database.
 *
 * Calculation (at the moment) use the earliest date. The latest date is currently ignored.
 * Time is another can of worms that we do not support, and probably won't. Every point can
 * have a time, but that is display only.
 *
 * Calculations are always done with the earliest date. For example, a date of 2020-01 will
 * have a "range" of [2020-01-01, 2020-01-31]. The first date is used for calculations, including
 * sorting.
 *
 * The user can optionally also indicate for a point when the new year occurs, allowing for a correct
 * conversion of dates with e.g. new style and old style.
 *
 * A date also has a notion of quality, but that is for displaying/recording only. Calculations
 * do not take it into account.
 *
 * A default-constructed date is null (isNull() == true).
 */
class GenealogicalDate {
    Q_GADGET

public:
    enum DateType { MOMENT, RANGE };

    Q_ENUM(DateType);

    [[nodiscard]] static std::expected<GenealogicalDate, QString> create(
        DateType type,
        const std::optional<DatePoint>& start,
        const std::optional<DatePoint>& end,
        const QString& text = {}
    );

    [[nodiscard]] static GenealogicalDate fromDatabase(const QString& text);

    GenealogicalDate() = default;

    bool operator==(const GenealogicalDate&) const = default;

    // No points and no text.
    [[nodiscard]] bool isNull() const;

    [[nodiscard]] DateType type() const;
    [[nodiscard]] std::optional<DatePoint> start() const;
    [[nodiscard]] std::optional<DatePoint> end() const;
    [[nodiscard]] QString text() const;
    [[nodiscard]] std::optional<QDate> earliest() const;
    [[nodiscard]] std::optional<QDate> latest() const;

    [[nodiscard]] std::optional<qint64> sortKey() const;
    [[nodiscard]] QString toDatabaseFormat() const;

private:
    DateType dateType_ = MOMENT;
    std::optional<DatePoint> start_;
    std::optional<DatePoint> end_;
    QString text_;

    std::optional<QDate> earliest_;
    std::optional<QDate> latest_;
};

Q_DECLARE_METATYPE(GenealogicalDate);

QDebug operator<<(QDebug dbg, const GenealogicalDate& date);
