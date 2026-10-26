/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "life_event_formatter.h"

#include "database/event/event_entities.h"
#include "database/event/event_types.h"
#include "dates/date_formatter.h"
#include "dates/genealogical_date.h"
#include "utils/enum_utils.h"

#include <KLocalizedString>

std::optional<LifeEventDescription> constructBirthInformation(const std::optional<PersonEventEntity>& event) {
    if (!event) {
        return std::nullopt;
    }

    const auto date = formatDate(GenealogicalDate::fromDatabase(event->date));
    const auto type = enumFromString<EventTypes::Values>(event->type);

    QString symbol = {};
    if (type == EventTypes::Values::Birth) {
        symbol = QStringLiteral("*");
    } else if (type == EventTypes::Values::Baptism) {
        symbol = QStringLiteral("~");
    } else {
        qFatal() << "Unknown birth event type encountered" << type;
        Q_UNREACHABLE();
    }

    return LifeEventDescription {.symbol = symbol, .date = date};
}

std::optional<LifeEventDescription> constructDeathInformation(
    const std::optional<PersonEventEntity>& birthEvent,
    const std::optional<PersonEventEntity>& deathEvent
) {
    if (!birthEvent && !deathEvent) {
        return std::nullopt;
    }

    QString symbol;
    QString string;
    // The day to count the age to: the death, or today for someone alive.
    QDate deathDay;

    if (deathEvent) {
        const auto deathDate = GenealogicalDate::fromDatabase(deathEvent->date);
        const auto deathSortKey = deathDate.sortKey();
        if (!deathSortKey) {
            const auto text = deathDate.isNull() ? i18n("unknown date") : formatDate(deathDate);
            return LifeEventDescription {.symbol = QStringLiteral("✝︎"), .date = text};
        }
        string = formatDate(deathDate);
        deathDay = QDate::fromJulianDay(*deathSortKey);
        const auto type = enumFromString<EventTypes::Values>(deathEvent->type);

        if (type == EventTypes::Values::Death) {
            symbol = QStringLiteral("✝︎");
        } else if (type == EventTypes::Values::Funeral) {
            symbol = QStringLiteral("⚰︎");
        } else {
            qFatal() << "Unknown death event type encountered" << type;
            Q_UNREACHABLE();
        }
    } else {
        deathDay = QDate::currentDate();
    }

    QString ageText;
    if (birthEvent) {
        if (string.isEmpty()) {
            symbol = QStringLiteral("✝︎");
            string = i18n("alive");
        }

        // Without a birth day that can be sorted, there is no age.
        const auto birthSortKey = GenealogicalDate::fromDatabase(birthEvent->date).sortKey();
        if (!birthSortKey) {
            return LifeEventDescription {.symbol = symbol, .date = string};
        }
        const auto ageInDays = QDate::fromJulianDay(*birthSortKey).daysTo(deathDay);
        // We intentionally use 365 for age calculations, since that is how most people determine the age.
        // Leap years are typically not accounted for.
        if (const auto ageInYears = ageInDays / 365; ageInYears != 0) {
            ageText = i18np("%1 year", "%1 years", ageInYears);
        }
        // See if we can calculate if there are a few months.
        // For simplicity, use 30 as the number of days in a month.
        else if (const auto ageInMonths = ageInDays / 30; ageInMonths != 0) {
            ageText = i18np("%1 month", "%1 months", ageInMonths);
        } else if (const auto ageInWeeks = ageInDays / 7; ageInWeeks != 0) {
            ageText = i18np("%1 week", "%1 weeks", ageInWeeks);
        } else {
            // Display the number of days.
            ageText = i18np("%1 day", "%1 days", ageInDays);
        }
    }

    if (!ageText.isEmpty()) {
        if (!string.isEmpty()) {
            string += QStringLiteral(" ");
        }
        string += QStringLiteral("(%1)").arg(ageText);
    }

    return LifeEventDescription {.symbol = symbol, .date = string};
}
