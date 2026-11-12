/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "family_editing.h"

#include "database/event/event_repository.h"
#include "database/event/event_roles.h"
#include "database/event/event_types.h"
#include "database/family/family_repository.h"
#include "database/person/person_repository.h"
#include "database/person/person_sex.h"
#include "utils/enum_utils.h"

#include <QSet>
#include <algorithm>

namespace {
QString role(const EventRoles::Values value) {
    return enumToString(value);
}

EventEntity
newEvent(const QString& type, const GenealogicalDate& date, const std::optional<IntegerPrimaryKey> locationId) {
    EventEntity event;
    event.type = type;
    event.date = date.isNull() ? QString() : date.toDatabaseFormat();
    event.locationId = locationId;
    return event;
}
}

QString FamilyEditing::biologicalParentRole(const QString& sex, const QString& otherParentRole) {
    if (sex == enumToString(Sex::Values::Male)) {
        return role(EventRoles::Values::Father);
    }
    if (sex == enumToString(Sex::Values::Female)) {
        return role(EventRoles::Values::Mother);
    }
    return otherParentRole == role(EventRoles::Values::Father) ? role(EventRoles::Values::Mother)
                                                               : role(EventRoles::Values::Father);
}

std::optional<IntegerPrimaryKey> FamilyEditing::findOrAddBirth(const IntegerPrimaryKey childId) {
    const EventRepository events;
    if (const auto birth = events.findPrimaryBirthEventForPerson(childId)) {
        return birth->id;
    }
    const auto birthId = events.insertEvent(newEvent(enumToString(EventTypes::Values::Birth), {}, std::nullopt));
    if (!birthId || !events.insertEventRelation(*birthId, childId, role(EventRoles::Values::Primary))) {
        return std::nullopt;
    }
    return birthId;
}

bool FamilyEditing::setParentsOnEvent(
    const IntegerPrimaryKey eventId,
    const QList<ParentChoice>& parents,
    const bool replace
) {
    const EventRepository events;
    const auto participants = events.findRelationsForEvent(eventId);
    for (const auto& parent: parents) {
        if (replace) {
            for (const auto& other: participants) {
                if (other.role == parent.role && other.personId != parent.personId &&
                    !events.deleteEventRelation(other.id)) {
                    return false;
                }
            }
        }
        const bool known = std::ranges::any_of(participants, [&](const EventParticipantEntity& p) {
            return p.personId == parent.personId && p.role == parent.role;
        });
        if (!known && !events.insertEventRelation(eventId, parent.personId, parent.role)) {
            return false;
        }
    }
    return true;
}

QList<FamilyEditing::ParentChoice> FamilyEditing::biologicalParentsOf(const FamilyKey& family) {
    QList<IntegerPrimaryKey> ids {family.first};
    if (family.second) {
        ids.append(*family.second);
    }
    QList<ParentChoice> result;
    QString previousRole;
    for (const auto id: ids) {
        const auto person = PersonRepository().findDisplayById(id);
        const auto parentRole = biologicalParentRole(person ? person->sex : QString(), previousRole);
        result.append({.personId = id, .role = parentRole});
        previousRole = parentRole;
    }
    return result;
}

std::optional<IntegerPrimaryKey> FamilyEditing::addRelationshipEvent(
    const QString& type,
    const IntegerPrimaryKey person,
    const IntegerPrimaryKey partner,
    const GenealogicalDate& date,
    const std::optional<IntegerPrimaryKey> locationId
) {
    const EventRepository events;
    const auto eventId = events.insertEvent(newEvent(type, date, locationId));
    const auto [primary, other] = std::minmax(person, partner);
    if (!eventId || !events.insertEventRelation(*eventId, primary, role(EventRoles::Values::Primary)) ||
        !events.insertEventRelation(*eventId, other, role(EventRoles::Values::Partner))) {
        return std::nullopt;
    }
    return eventId;
}

bool FamilyEditing::addOtherParent(
    const IntegerPrimaryKey childId,
    const IntegerPrimaryKey parentId,
    const IntegerPrimaryKey newParentId,
    const QString& sex
) {
    const auto father = role(EventRoles::Values::Father);
    const auto mother = role(EventRoles::Values::Mother);
    const auto links = FamilyRepository().findChildLinks(childId, FamilyKey::of(parentId));
    QSet<IntegerPrimaryKey> done;
    for (const auto& link: links) {
        if (done.contains(link.eventId)) {
            continue;
        }
        done.insert(link.eventId);
        const auto newRole = link.role == father || link.role == mother ? biologicalParentRole(sex, link.role)
                                                                        : link.role;
        if (!setParentsOnEvent(link.eventId, {{.personId = newParentId, .role = newRole}}, false)) {
            return false;
        }
    }
    return !links.isEmpty();
}

bool FamilyEditing::removeChildFromFamily(const IntegerPrimaryKey childId, const FamilyKey& family) {
    const EventRepository events;
    const auto links = FamilyRepository().findChildLinks(childId, family);
    QSet<IntegerPrimaryKey> removed;
    for (const auto& link: links) {
        if (removed.contains(link.relationId)) {
            continue;
        }
        removed.insert(link.relationId);
        if (!events.deleteEventRelation(link.relationId)) {
            return false;
        }
    }
    return true;
}

QList<IntegerPrimaryKey>
FamilyEditing::eventsLeftWithOnlyTheChild(const IntegerPrimaryKey childId, const FamilyKey& family) {
    const EventRepository events;
    const auto births = EventTypes::birthEventsInOrder();
    const auto links = FamilyRepository().findChildLinks(childId, family);

    QList<IntegerPrimaryKey> result;
    for (const auto& link: links) {
        if (result.contains(link.eventId) || (isValidEnum<EventTypes::Values>(link.eventType) &&
                                              births.contains(enumFromString<EventTypes::Values>(link.eventType)))) {
            continue;
        }
        const auto participants = events.findRelationsForEvent(link.eventId);
        const bool onlyTheChildStays = std::ranges::all_of(participants, [&](const EventParticipantEntity& p) {
            return p.personId == childId ||
                   std::ranges::any_of(links, [&](const ChildLinkEntity& l) { return l.relationId == p.id; });
        });
        if (onlyTheChildStays) {
            result.append(link.eventId);
        }
    }
    return result;
}

bool FamilyEditing::unlinkPartner(const FamilyKey& couple, const IntegerPrimaryKey partnerId) {
    const EventRepository events;
    const auto partnerRoles = {role(EventRoles::Values::Primary), role(EventRoles::Values::Partner)};
    for (const auto& event: FamilyRepository().findRelationshipEventsOfPerson(partnerId)) {
        if (event.family != couple) {
            continue;
        }
        for (const auto& participant: events.findRelationsForEvent(event.eventId)) {
            if (participant.personId == partnerId && std::ranges::contains(partnerRoles, participant.role) &&
                !events.deleteEventRelation(participant.id)) {
                return false;
            }
        }
    }
    return true;
}
