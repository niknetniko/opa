/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// ReSharper disable CppMemberFunctionMayBeStatic
#include "event_repository.h"

#include "database/data_event_broker.h"
#include "database/database.h"
#include "dates/genealogical_date.h"
#include "event_types.h"

using namespace Qt::StringLiterals;

std::optional<EventEntity> EventRepository::findEventById(IntegerPrimaryKey id) const {
    // language=sqlite
    const auto sql = u"SELECT id, type, date, name, note, location_id, family_id FROM events WHERE id = :id"_s;
    return fetchOne<EventEntity>(sql, {{u":id"_s, id}});
}

QList<EventDisplayEntity> EventRepository::findAllEvents() const {
    const auto sql =
        u"SELECT id, type, date, name FROM events ORDER BY %1, id"_s.arg(QueryHelper::dateOrderBy(u"date"_s));
    return fetchAll<EventDisplayEntity>(sql);
}

std::optional<IntegerPrimaryKey> EventRepository::insertEvent(const EventEntity& event) const {
    // language=sqlite
    const auto sql =
        u"INSERT INTO events (type, date, name, note, location_id, family_id) VALUES (:type, :date, :name, :note, :location_id, :family_id)"_s;
    auto newId = QueryHelper::insert(
        sql,
        {
            {u":type"_s, event.type},
            {u":date"_s, event.date},
            {u":name"_s, event.name},
            {u":note"_s, event.note},
            {u":location_id"_s, event.locationId ? QVariant(*event.locationId) : QVariant {}},
            {u":family_id"_s, event.familyId ? QVariant(*event.familyId) : QVariant {}},
        }
    );
    if (newId) {
        DataEventBroker::instance().notifyChanged<Schema::Events>(newId);
    }
    return newId;
}

bool EventRepository::updateEvent(const EventEntity& event) const {
    // language=sqlite
    const auto sql =
        u"UPDATE events SET type = :type, date = :date, name = :name, note = :note, location_id = :location_id, family_id = :family_id WHERE id = :id"_s;
    const QVariantMap bindings = {
        {u":type"_s, event.type},
        {u":date"_s, event.date},
        {u":name"_s, event.name},
        {u":note"_s, event.note},
        {u":location_id"_s, event.locationId ? QVariant(*event.locationId) : QVariant {}},
        {u":family_id"_s, event.familyId ? QVariant(*event.familyId) : QVariant {}},
        {u":id"_s, event.id},
    };
    const bool ok = QueryHelper::execute(sql, bindings);
    if (ok) {
        DataEventBroker::instance().notifyChanged<Schema::Events>(event.id);
    }
    return ok;
}

bool EventRepository::deleteEvent(IntegerPrimaryKey id) const {
    // language=sqlite
    const auto sql = u"DELETE FROM events WHERE id = :id"_s;
    return QueryHelper::executeAndNotify<Schema::Events>(id, sql, {{u":id"_s, id}});
}

QList<EventParticipantEntity> EventRepository::findRelationsForEvent(IntegerPrimaryKey eventId) const {
    // language=sqlite
    const auto sql = u"SELECT er.id, er.event_id, er.person_id, er.role, n.titles, n.given_names, n.prefix, n.surname "
                     u"FROM event_relations er "
                     u"LEFT JOIN names n ON er.person_id = n.person_id "
                     u"AND n.sort = (SELECT MIN(n2.sort) FROM names n2 WHERE n2.person_id = er.person_id)"
                     u"WHERE er.event_id = :event_id "
                     u"ORDER BY er.id"_s;
    return fetchAll<EventParticipantEntity>(sql, {{u":event_id"_s, eventId}});
}

QList<EventRelationEntity> EventRepository::findRelationsForPerson(IntegerPrimaryKey personId) const {
    // language=sqlite
    const auto sql = u"SELECT id, event_id, person_id, role FROM event_relations WHERE person_id = :person_id"_s;
    return fetchAll<EventRelationEntity>(sql, {{u":person_id"_s, personId}});
}

std::optional<IntegerPrimaryKey>
EventRepository::insertEventRelation(IntegerPrimaryKey eventId, IntegerPrimaryKey personId, const QString& role) const {
    // language=sqlite
    const auto sql = u"INSERT INTO event_relations (event_id, person_id, role) VALUES (:event_id, :person_id, :role)"_s;
    const QVariantMap bindings = {
        {u":event_id"_s, eventId},
        {u":person_id"_s, personId},
        {u":role"_s, role},
    };
    const auto newId = QueryHelper::insert(sql, bindings);
    if (newId) {
        DataEventBroker::instance().notifyChanged<Schema::EventRelations>(newId);
    }
    return newId;
}

bool EventRepository::deleteEventRelation(IntegerPrimaryKey relationId) const {
    // language=sqlite
    const auto sql = u"DELETE FROM event_relations WHERE id = :id"_s;
    return QueryHelper::executeAndNotify<Schema::EventRelations>(relationId, sql, {{u":id"_s, relationId}});
}

bool EventRepository::updateEventRelationRole(IntegerPrimaryKey relationId, const QString& role) const {
    // language=sqlite
    const auto sql = u"UPDATE event_relations SET role = :role WHERE id = :id"_s;
    const QVariantMap bindings = {
        {u":role"_s, role},
        {u":id"_s, relationId},
    };
    return QueryHelper::executeAndNotify<Schema::EventRelations>(relationId, sql, bindings);
}

QList<PersonEventEntity> EventRepository::findEventsForPerson(IntegerPrimaryKey personId) const {
    const auto sql = u"SELECT events.id, erel.id AS relation_id, erel.role, events.type, events.date, events.name, "
                     u"locations.name AS place FROM events "
                     u"JOIN event_relations AS erel ON events.id = erel.event_id "
                     u"LEFT JOIN locations ON events.location_id = locations.id "
                     u"WHERE erel.person_id = :person_id "
                     u"ORDER BY %1, erel.id"_s.arg(QueryHelper::dateOrderBy(u"events.date"_s));
    return fetchAll<PersonEventEntity>(sql, {{u":person_id"_s, personId}});
}

std::optional<PersonEventEntity>
EventRepository::findPrimaryBirthEventForPerson(const IntegerPrimaryKey personId) const {
    return this->findPrimaryEventForPerson(personId, EventTypes::birthEventsInOrder(), Qt::AscendingOrder);
}

std::optional<PersonEventEntity>
EventRepository::findPrimaryDeathEventForPerson(const IntegerPrimaryKey personId) const {
    return this->findPrimaryEventForPerson(personId, EventTypes::deathEventsInOrder(), Qt::DescendingOrder);
}

std::optional<IntegerPrimaryKey> EventRepository::insertEventWithRelation(
    const QString& type,
    const IntegerPrimaryKey personId,
    const QString& role
) const {
    return executeInTransaction([&] -> std::optional<IntegerPrimaryKey> {
        auto eventId = insertEvent({.type = type});
        if (!eventId) {
            return std::nullopt;
        }

        if (!insertEventRelation(*eventId, personId, role).has_value()) {
            return std::nullopt;
        }

        return eventId;
    });
}

std::optional<IntegerPrimaryKey> EventRepository::insertFullEvent(
    const EventEntity& event,
    const IntegerPrimaryKey personId,
    const QString& role
) const {
    return executeInTransaction([&] -> std::optional<IntegerPrimaryKey> {
        auto eventId = insertEvent(event);
        if (!eventId) {
            return std::nullopt;
        }

        if (!insertEventRelation(*eventId, personId, role)) {
            return std::nullopt;
        }

        return eventId;
    });
}

QList<SourceEntity> EventRepository::findCitationsForEvent(IntegerPrimaryKey eventId) const {
    const auto sql = u"SELECT s.* FROM citations c "
                     u"JOIN sources s ON c.source_id = s.id "
                     u"WHERE c.event_id = :event_id "
                     u"ORDER BY s.title ASC"_s;
    return fetchAll<SourceEntity>(sql, {{u":event_id"_s, eventId}});
}

bool EventRepository::addEventCitation(IntegerPrimaryKey eventId, IntegerPrimaryKey sourceId) const {
    const auto sql = u"INSERT INTO citations (event_id, source_id) VALUES (:event_id, :source_id)"_s;
    const QVariantMap bindings = {{u":event_id"_s, eventId}, {u":source_id"_s, sourceId}};
    const bool ok = QueryHelper::execute(sql, bindings);
    if (ok) {
        // TODO: pass citation type
        DataEventBroker::instance().notifyChanged<Schema::Citations>(std::nullopt);
    }
    return ok;
}

bool EventRepository::removeEventCitation(IntegerPrimaryKey eventId, IntegerPrimaryKey sourceId) const {
    const auto sql = u"DELETE FROM citations WHERE event_id = :event_id AND source_id = :source_id"_s;
    const QVariantMap bindings = {{u":event_id"_s, eventId}, {u":source_id"_s, sourceId}};
    const bool ok = QueryHelper::execute(sql, bindings);
    if (ok) {
        // TODO: pass citation type
        DataEventBroker::instance().notifyChanged<Schema::Citations>(std::nullopt);
    }
    return ok;
}

QList<SourceEntity> EventRepository::findCitationsForEventRelation(IntegerPrimaryKey relationId) const {
    const auto sql = u"SELECT s.* FROM citations c "
                     u"JOIN sources s ON c.source_id = s.id "
                     u"WHERE c.event_relation_id = :relation_id "
                     u"ORDER BY s.title ASC"_s;
    return fetchAll<SourceEntity>(sql, {{u":relation_id"_s, relationId}});
}

bool EventRepository::addEventRelationCitation(IntegerPrimaryKey relationId, IntegerPrimaryKey sourceId) const {
    const auto sql = u"INSERT INTO citations (event_relation_id, source_id) "
                     u"VALUES (:relation_id, :source_id)"_s;
    const QVariantMap bindings = {
        {u":relation_id"_s, relationId},
        {u":source_id"_s, sourceId},
    };
    const bool ok = QueryHelper::execute(sql, bindings);
    if (ok) {
        // TODO: pass citation type
        DataEventBroker::instance().notifyChanged<Schema::Citations>(std::nullopt);
    }
    return ok;
}

bool EventRepository::removeEventRelationCitation(IntegerPrimaryKey relationId, IntegerPrimaryKey sourceId) const {
    const auto sql = u"DELETE FROM citations "
                     u"WHERE event_relation_id = :relation_id AND source_id = :source_id"_s;
    const QVariantMap bindings = {
        {u":relation_id"_s, relationId},
        {u":source_id"_s, sourceId},
    };
    const bool ok = QueryHelper::execute(sql, bindings);
    if (ok) {
        // TODO: pass citation type
        DataEventBroker::instance().notifyChanged<Schema::Citations>(std::nullopt);
    }
    return ok;
}

std::optional<PersonEventEntity> EventRepository::findPrimaryEventForPerson(
    const IntegerPrimaryKey personId,
    const QList<EventTypes::Values>& types,
    const Qt::SortOrder sort
) const {
    const auto sql = u"SELECT events.id, erel.id AS relation_id, erel.role, events.type, events.date, events.name, "
                     u"locations.name AS place FROM events "
                     u"JOIN event_relations AS erel ON events.id = erel.event_id "
                     u"LEFT JOIN locations ON events.location_id = locations.id "
                     u"JOIN json_each(:types) AS preferred ON preferred.value = events.type "
                     u"WHERE erel.person_id = :person_id AND erel.role = 'Primary' "
                     u"ORDER BY %1 IS NULL, preferred.key, %2, erel.id "
                     u"LIMIT 1"_s.arg(
                         QueryHelper::dateSortFragment(u"events.date"_s),
                         QueryHelper::dateOrderBy(u"events.date"_s, sort)
                     );

    return fetchOne<PersonEventEntity>(
        sql,
        {
            {u":person_id"_s, personId},
            {u":types"_s, enumsToJsonString(types)},
        }
    );
}
