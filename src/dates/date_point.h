/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */


#pragma once
#include "genealogical_calendar.h"

#include <QDate>
#include <QString>
#include <expected>
#include <optional>

class DatePoint {
    Q_GADGET

public:
    enum Quality { EXACT, ABOUT, ESTIMATED, CALCULATED };

    Q_ENUM(Quality);

    bool operator==(const DatePoint&) const = default;

    [[nodiscard]] static std::expected<DatePoint, QString> fromParts(
        Quality quality,
        GenealogicalCalendar::System system,
        int year,
        std::optional<int> month,
        std::optional<int> day,
        std::optional<GenealogicalCalendar::NewYear> newYear,
        std::optional<QTime> time
    );

    [[nodiscard]] Quality quality() const;

    [[nodiscard]] int year() const;

    [[nodiscard]] std::optional<int> month() const;

    [[nodiscard]] std::optional<int> day() const;

    [[nodiscard]] GenealogicalCalendar::System calendar() const;

    [[nodiscard]] std::optional<GenealogicalCalendar::NewYear> newYear() const;

    [[nodiscard]] std::optional<QTime> time() const;

    [[nodiscard]] QDate earliestDate() const;

    [[nodiscard]] QDate latestDate() const;

private:
    Quality quality_ = EXACT;

    int year_;
    std::optional<int> month_;
    std::optional<int> day_;
    GenealogicalCalendar::System calendar_ = GenealogicalCalendar::System::GREGORIAN;

    std::optional<GenealogicalCalendar::NewYear> newYear_;
    std::optional<QTime> time_;

    explicit DatePoint(
        Quality quality,
        GenealogicalCalendar::System system,
        int year,
        std::optional<int> month,
        std::optional<int> day,
        std::optional<GenealogicalCalendar::NewYear> newYear,
        std::optional<QTime> time
    );
};
