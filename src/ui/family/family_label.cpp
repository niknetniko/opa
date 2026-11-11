/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "family_label.h"

#include "database/event/event_roles.h"
#include "database/name/names.h"
#include "database/person/person_sex.h"
#include "ui/person/person_label.h"

#include <KLocalizedString>

namespace {
QString partnerLabel(const FamilyPartnerEntity& partner) {
    return personLabel(
        partner.id,
        construct_display_name(partner.titles, partner.givenNames, partner.prefix, partner.surname)
    );
}
}

bool showSecondPartnerFirst(const QString& sexOfFirst, const QString& sexOfSecond) {
    return sexOfFirst == enumToString(Sex::Values::Female) && sexOfSecond == enumToString(Sex::Values::Male);
}

QString familyLabel(const FamilyPartnerEntity& first, const std::optional<FamilyPartnerEntity>& second) {
    if (!second) {
        return partnerLabel(first);
    }
    const bool swap = showSecondPartnerFirst(first.sex, second->sex);
    return i18nc(
        "@item a family, named after its two parents",
        "%1 & %2",
        partnerLabel(swap ? *second : first),
        partnerLabel(swap ? first : *second)
    );
}

QString childLinkDescription(
    const QString& roleOfFirst,
    const QString& nameOfFirst,
    const QString& roleOfSecond,
    const std::optional<QString>& nameOfSecond
) {
    if (!nameOfSecond) {
        return EventRoles::childDescription(roleOfFirst);
    }
    // The same for both parents: no need to name them.
    if (EventRoles::childDescription(roleOfFirst) == EventRoles::childDescription(roleOfSecond)) {
        return EventRoles::childDescription(roleOfFirst);
    }
    QStringList parts;
    if (const auto text = EventRoles::childDescription(roleOfFirst, nameOfFirst); !text.isEmpty()) {
        parts.append(text);
    }
    if (const auto text = EventRoles::childDescription(roleOfSecond, *nameOfSecond); !text.isEmpty()) {
        parts.append(text);
    }
    return parts.join(i18nc("@item separator between the ways a child is linked to their parents", ", "));
}
