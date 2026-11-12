/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "person_label.h"

#include "database/event/event_repository.h"
#include "database/name/names.h"
#include "database/person/person_repository.h"
#include "dates/date_formatter.h"
#include "widgets/formatted_identifier_delegate.h"

#include <KLocalizedString>

QString personLabel(IntegerPrimaryKey personId, const QString& name) {
    const auto id = format_id(FormattedIdentifierDelegate::PERSON, personId);
    if (name.isEmpty()) {
        return id;
    }
    return i18nc("@item %1 is the name of a person, %2 their ID", "%1 [%2]", name, id);
}

QString personName(const IntegerPrimaryKey personId) {
    const auto person = PersonRepository().findDisplayById(personId);
    return person ? construct_display_name(person->titles, person->givenNames, person->prefix, person->surname)
                  : QString();
}

QString personSummary(const IntegerPrimaryKey personId) {
    QStringList parts {personLabel(personId, personName(personId))};

    const EventRepository events;
    const auto born = events.findPrimaryBirthEventForPerson(personId);
    const auto died = events.findPrimaryDeathEventForPerson(personId);
    if (const auto span =
            formatLifeSpan(born ? born->date : GenealogicalDate(), died ? died->date : GenealogicalDate());
        !span.isEmpty()) {
        parts.append(span);
    }
    if (born && !born->place.isEmpty()) {
        parts.append(born->place);
    }
    return parts.join(i18nc("@item separator between the parts of a person summary", " · "));
}
