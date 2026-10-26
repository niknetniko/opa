/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "genealogical_date.h"

#include <QString>
#include <QTime>
#include <expected>
#include <optional>

/**
 * A date as entered, field by field, before it is checked: by the date editor dialog, or by the parser from typed
 * text.
 *
 * The dialog copies its widgets into this struct and back; the mapping to and from a GenealogicalDate and the checks
 * live here, so they can be tested without widgets.
 */
struct DateFields {
    // The kind list of the dialog. Kinds with one point keep it in start.
    enum class Kind {
        // "1850"
        Single,
        // Happened once, before a point: "before 1850".
        Before,
        // Happened once, after a point: "after 1850".
        After,
        // Happened once, between two points: "between 1850 and 1860".
        Between,
        // Lasted from a point, end unknown: "from 1850".
        From,
        // Lasted until a point, start unknown: "to 1860".
        To,
        // Lasted from one point to another: "from 1850 to 1860".
        FromTo,
    };

    [[nodiscard]] static bool hasTwoPoints(Kind kind);

    struct Point {
        // 0 means unknown.
        int day = 0;
        int month = 0;
        int year = 0;
        GenealogicalCalendar::System calendar = GenealogicalCalendar::System::GREGORIAN;
        DatePoint::Quality quality = DatePoint::EXACT;
        // The day the year starts on in the source, when it is not 1 January.
        std::optional<GenealogicalCalendar::NewYear> newYear {};
        std::optional<QTime> time {};

        [[nodiscard]] bool isEmpty() const;

        // The number of months in the year, also when the year is unknown.
        [[nodiscard]] int monthsInYear() const;

        // The number of days in the month, or the most a month of this calendar can have when the month or year is
        // unknown.
        [[nodiscard]] int maximumDay() const;

        bool operator==(const Point&) const = default;
    };

    Kind kind = Kind::Single;
    // The only point for kinds with one point, such as the point of "before 1850".
    Point start;
    // Only used for kinds with two points; ignored otherwise, so the dialog can keep it while switching kinds.
    Point end;
    // The wording of the source, kept with the points (see GenealogicalDate::text()). The parser leaves it empty.
    QString text {};

    bool operator==(const DateFields&) const = default;

    /**
     * The fields of a date. Null and text-only dates give empty fields: the text of a text-only date is not the
     * wording of points.
     */
    static DateFields fromDate(const GenealogicalDate& date);

    /**
     * The date for these fields, or a message saying what is wrong. Empty fields give a null date, which clears it.
     */
    [[nodiscard]] std::expected<GenealogicalDate, QString> toDate() const;
};

/**
 * How a typed date was read, for the hint line under a date field.
 */
struct DateInput {
    enum class Status {
        // No text: the date is cleared.
        Empty,
        // A date that makes sense.
        Recognised,
        // Not a date the parser knows; kept as text.
        NotRecognised,
        // Read as a date that doesn't make sense, such as a range that ends before it starts; kept as text.
        Invalid,
    };

    Status status = Status::Empty;
    // Null for Empty, the date for Recognised, and a text-only date otherwise.
    GenealogicalDate date;
    // The fields of the date as read, for Recognised and Invalid.
    DateFields fields;
    // For Invalid: what is wrong.
    QString problem;
    // The text that was read, without surrounding whitespace.
    QString text;

    static DateInput read(const QString& text);

    /**
     * For Recognised: "Read as: …", or nothing when the text already is how Opa shows the date.
     */
    [[nodiscard]] QString readAsHint() const;
};

/**
 * A date that only has text.
 */
[[nodiscard]] GenealogicalDate textOnlyDate(const QString& text);
