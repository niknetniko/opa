/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "event_roles.h"

#include <KLocalizedString>


QList<EventRoles::Values> EventRoles::ownRoles() {
    return {Values::Primary, Values::Partner};
}

bool EventRoles::isOwnRole(const QString& databaseValue) {
    return isValidEnum<Values>(databaseValue) && ownRoles().contains(enumFromString<Values>(databaseValue));
}

QList<EventRoles::Values> EventRoles::parentRoles() {
    return {
        Values::Mother,
        Values::Father,
        Values::AdoptiveParent,
        Values::Stepparent,
        Values::FosterParent,
        Values::SurrogateMother,
        Values::GeneticDonor,
        Values::RecognizedParent,
    };
}

QList<EventRoles::Values> EventRoles::familyParentRoles() {
    return {
        Values::Mother,
        Values::Father,
        Values::RecognizedParent,
        Values::AdoptiveParent,
        Values::FosterParent,
        Values::Stepparent,
    };
}

bool EventRoles::isParentRole(const QString& databaseValue) {
    return isValidEnum<Values>(databaseValue) && familyParentRoles().contains(enumFromString<Values>(databaseValue));
}

QString EventRoles::childDescription(const QString& databaseValue, const QString& parentName) {
    if (!isValidEnum<Values>(databaseValue)) {
        return {};
    }
    const bool named = !parentName.isEmpty();
    switch (enumFromString<Values>(databaseValue)) {
        case Values::RecognizedParent:
            return named ? i18nc("@item a child, %1 the parent who recognized them", "recognized by %1", parentName)
                         : i18nc("@item a child recognized by their parent", "recognized");
        case Values::AdoptiveParent:
            return named ? i18nc("@item a child, %1 the parent who adopted them", "adopted by %1", parentName)
                         : i18nc("@item a child adopted by their parents", "adopted");
        case Values::FosterParent:
            return named ? i18nc("@item a child, %1 their foster parent", "foster child of %1", parentName)
                         : i18nc("@item a child of foster parents", "foster child");
        case Values::Stepparent:
            return named ? i18nc("@item a child, %1 their stepparent", "stepchild of %1", parentName)
                         : i18nc("@item a child of a stepparent", "stepchild");
        default:
            return {};
    }
}
