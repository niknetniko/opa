/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "event_types.h"

QList<EventTypes::Values> EventTypes::relationshipEventsInOrder() {
    return {Values::Marriage, Values::Divorce};
}

QList<EventTypes::Values> EventTypes::birthEventsInOrder() {
    return {Values::Birth, Values::Baptism};
}

QList<EventTypes::Values> EventTypes::childEventsInOrder() {
    return birthEventsInOrder() + QList {Values::Adoption, Values::Recognition};
}

QList<EventTypes::Values> EventTypes::deathEventsInOrder() {
    return {Values::Death, Values::Funeral};
}

QList<EventTypes::Values> EventTypes::familyEvents() {
    return relationshipEventsInOrder() + childEventsInOrder();
}

bool EventTypes::isFamilyEvent(const QString& eventType) {
    if (!isValidEnum<Values>(eventType)) {
        return false;
    }
    auto asEnum = enumFromString<Values>(eventType);

    return familyEvents().contains(asEnum);
}
