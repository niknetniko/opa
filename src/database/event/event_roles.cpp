/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "event_roles.h"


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
        Values::AdoptiveParent,
        Values::Stepparent,
        Values::FosterParent,
        Values::RecognizedParent,
    };
}
