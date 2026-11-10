/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "utils/enum_utils.h"

#include <QString>

namespace EventTypes {
Q_NAMESPACE

enum class Values { Birth, Death, Marriage, Divorce, Baptism, Funeral, Adoption, Recognition };

Q_ENUM_NS(Values);

const QHash<Values, KLazyLocalizedString> typeToString {
    {Values::Birth, kli18n("Birth")},
    {Values::Death, kli18n("Death")},
    {Values::Marriage, kli18n("Marriage")},
    {Values::Divorce, kli18n("Divorce")},
    {Values::Baptism, kli18n("Baptism")},
    {Values::Funeral, kli18n("Funeral")},
    {Values::Adoption, kli18n("Adoption")},
    {Values::Recognition, kli18n("Recognition")},
};

const auto toDisplayString = [](const QString& databaseValue) -> QString {
    if (!isValidEnum<Values>(databaseValue)) {
        return databaseValue;
    }
    return genericToDisplayString<Values>(databaseValue, typeToString);
};

/**
 * The event types of a relationship between partners, in the order they should be considered.
 * Their primary and partner are the partners of the family of the event.
 * Must match the `family_members` view in schema.sql.
 */
QList<Values> relationshipEventsInOrder();

/**
 * Get the "birth" events type in the order they should be considered.
 * For example, if there is no birth event, a baptism event may be considered.
 */
QList<Values> birthEventsInOrder();

/**
 * Events that support a parent-child relationship.
 */
QList<Values> childEventsInOrder();

/**
 * Get the "death" events type in the order they should be considered.
 * For example, if there is no death event, a burial event may be considered.
 */
QList<Values> deathEventsInOrder();

/**
 * The event types that must belong to a family.
 */
QList<Values> familyEvents();

bool isFamilyEvent(const QString& eventType);
}
