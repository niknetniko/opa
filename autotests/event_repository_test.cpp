/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// ReSharper disable CppMemberFunctionMayBeStatic
// ReSharper disable CppMemberFunctionMayBeConst
// ReSharper disable CppDFAUnreachableFunctionCall
#include "database/event/event_repository.h"

#include "database/database.h"
#include "database/schema.h"
#include "test_utils.h"

#include <QSqlDatabase>
#include <QTest>

using namespace Qt::Literals::StringLiterals;

class TestEventRepository : public QObject {
    Q_OBJECT

    IntegerPrimaryKey insertPerson() {
        return insertQuery(u"INSERT INTO people (root, sex) VALUES (false, 'Unknown')"_s);
    }

    IntegerPrimaryKey
    insertName(const IntegerPrimaryKey personId, const int sort, const QString& givenNames, const QString& surname) {
        return insertQuery(
            u"INSERT INTO names (person_id, sort, titles, given_names, prefix, surname) "
            u"VALUES (%1, %2, 'Dr.', '%3', 'van', '%4')"_s.arg(personId)
                .arg(sort)
                .arg(givenNames, surname)
        );
    }

private Q_SLOTS:
    void init() {
        QVERIFY(QSqlDatabase::isDriverAvailable(u"QSQLITE"_s));
        openDatabase(u":memory:"_s, false);
    }

    void cleanup() {
        auto db = QSqlDatabase::database();
        db.close();
    }

    // Event tests

    void testInsertAndFindEventById() {
        EventRepository repo;
        auto id = repo.insertEvent({.type = u"Birth"_s});
        QVERIFY(id.has_value());

        auto result = repo.findEventById(*id);
        QVERIFY(result.has_value());
        QCOMPARE(result->id, *id);
        QCOMPARE(result->type, u"Birth"_s);
        QVERIFY(result->date.isEmpty());
        QVERIFY(result->name.isEmpty());
        QVERIFY(result->note.isEmpty());
    }

    void testUpdateEvent() {
        EventRepository repo;
        auto id = repo.insertEvent({.type = u"Birth"_s});
        QVERIFY(id.has_value());

        auto event = repo.findEventById(*id);
        QVERIFY(event.has_value());
        event->date = u"1900-01-01"_s;
        event->name = u"Test event"_s;
        event->note = u"A note"_s;
        QVERIFY(repo.updateEvent(*event));

        auto result = repo.findEventById(*id);
        QVERIFY(result.has_value());
        QCOMPARE(result->date, u"1900-01-01"_s);
        QCOMPARE(result->name, u"Test event"_s);
        QCOMPARE(result->note, u"A note"_s);
    }

    void testInsertAndUpdateKeepAllColumns() {
        EventRepository repo;
        const auto locationId = insertQuery(u"INSERT INTO locations (name, type) VALUES ('Gent', 'City')"_s);
        const auto familyId = insertQuery(u"INSERT INTO families DEFAULT VALUES"_s);

        auto id = repo.insertEvent({
            .type = u"Marriage"_s,
            .date = u"1880-05-14"_s,
            .name = u"Wedding"_s,
            .note = u"A note"_s,
            .locationId = locationId,
            .familyId = familyId,
        });
        QVERIFY(id.has_value());

        auto event = repo.findEventById(*id);
        QVERIFY(event.has_value());
        QCOMPARE(event->type, u"Marriage"_s);
        QCOMPARE(event->date, u"1880-05-14"_s);
        QCOMPARE(event->name, u"Wedding"_s);
        QCOMPARE(event->note, u"A note"_s);
        QCOMPARE(event->locationId, std::optional(locationId));
        QCOMPARE(event->familyId, std::optional(familyId));

        // Writing back what was read changes nothing, the family included.
        event->name = u"Church wedding"_s;
        QVERIFY(repo.updateEvent(*event));
        const auto updated = repo.findEventById(*id);
        QVERIFY(updated.has_value());
        QCOMPARE(updated->name, u"Church wedding"_s);
        QCOMPARE(updated->locationId, std::optional(locationId));
        QCOMPARE(updated->familyId, std::optional(familyId));
    }

    void testUpdateMovesEventToOtherFamily() {
        EventRepository repo;
        const auto first = insertQuery(u"INSERT INTO families DEFAULT VALUES"_s);
        const auto second = insertQuery(u"INSERT INTO families DEFAULT VALUES"_s);
        auto id = repo.insertEvent({.type = u"Birth"_s, .familyId = first});
        QVERIFY(id.has_value());

        auto event = repo.findEventById(*id);
        QVERIFY(event.has_value());
        event->familyId = second;
        QVERIFY(repo.updateEvent(*event));

        QCOMPARE(repo.findEventById(*id)->familyId, std::optional(second));
    }

    void testDeleteEvent() {
        EventRepository repo;
        auto id = repo.insertEvent({.type = u"Birth"_s});
        QVERIFY(id.has_value());

        bool ok = repo.deleteEvent(*id);
        QVERIFY(ok);

        auto result = repo.findEventById(*id);
        QVERIFY(!result.has_value());
    }

    void testFindEventByIdNotFound() {
        EventRepository repo;
        auto result = repo.findEventById(9999);
        QVERIFY(!result.has_value());
    }

    // EventRelation tests

    void testInsertAndFindRelationsForEvent() {
        auto personId = insertPerson();
        EventRepository repo;
        auto eventId = repo.insertEvent({.type = u"Birth"_s});
        QVERIFY(eventId.has_value());

        auto relationId = repo.insertEventRelation(*eventId, personId, u"Primary"_s);
        QVERIFY(relationId.has_value());

        auto relations = repo.findRelationsForEvent(*eventId);
        QCOMPARE(relations.size(), 1);
        QCOMPARE(relations.first().id, *relationId);
        QCOMPARE(relations.first().eventId, *eventId);
        QCOMPARE(relations.first().personId, personId);
        QCOMPARE(relations.first().role, u"Primary"_s);
    }

    void testFindRelationsForPerson() {
        auto personId = insertPerson();
        EventRepository repo;
        auto eventId1 = repo.insertEvent({.type = u"Birth"_s});
        auto eventId2 = repo.insertEvent({.type = u"Death"_s});
        QVERIFY(eventId1.has_value());
        QVERIFY(eventId2.has_value());

        QVERIFY(repo.insertEventRelation(*eventId1, personId, u"Primary"_s));
        QVERIFY(repo.insertEventRelation(*eventId2, personId, u"Primary"_s));

        auto relations = repo.findRelationsForPerson(personId);
        QCOMPARE(relations.size(), 2);
    }

    void testDeleteEventRelation() {
        auto personId = insertPerson();
        EventRepository repo;
        auto eventId = repo.insertEvent({.type = u"Birth"_s});
        QVERIFY(eventId.has_value());

        auto relationId = repo.insertEventRelation(*eventId, personId, u"Primary"_s);
        QVERIFY(relationId.has_value());
        bool ok = repo.deleteEventRelation(*relationId);
        QVERIFY(ok);

        auto relations = repo.findRelationsForEvent(*eventId);
        QVERIFY(relations.isEmpty());
    }

    void testFindRelationsForEventEmpty() {
        EventRepository repo;
        auto eventId = repo.insertEvent({.type = u"Birth"_s});
        QVERIFY(eventId.has_value());

        auto relations = repo.findRelationsForEvent(*eventId);
        QVERIFY(relations.isEmpty());
    }

    void testFindRelationsForEventIncludesPrimaryName() {
        auto personId = insertPerson();
        // Inserted out of order: the name with the lowest sort is the primary one, not the first inserted.
        insertName(personId, 2, u"Johnny"_s, u"Dalen"_s);
        insertName(personId, 1, u"Jan"_s, u"Dam"_s);

        EventRepository repo;
        auto eventId = repo.insertEvent({.type = u"Birth"_s});
        QVERIFY(eventId.has_value());
        QVERIFY(repo.insertEventRelation(*eventId, personId, u"Primary"_s));

        auto relations = repo.findRelationsForEvent(*eventId);
        QCOMPARE(relations.size(), 1);
        QCOMPARE(relations.first().titles, u"Dr."_s);
        QCOMPARE(relations.first().givenNames, u"Jan"_s);
        QCOMPARE(relations.first().prefix, u"van"_s);
        QCOMPARE(relations.first().surname, u"Dam"_s);
    }

    void testFindRelationsForEventIncludesPeopleWithoutName() {
        auto personId = insertPerson();

        EventRepository repo;
        auto eventId = repo.insertEvent({.type = u"Birth"_s});
        QVERIFY(eventId.has_value());
        QVERIFY(repo.insertEventRelation(*eventId, personId, u"Primary"_s));

        auto relations = repo.findRelationsForEvent(*eventId);
        QCOMPARE(relations.size(), 1);
        QCOMPARE(relations.first().personId, personId);
        QVERIFY(relations.first().givenNames.isEmpty());
        QVERIFY(relations.first().surname.isEmpty());
    }

    void testFindRelationsForEventInOrderOfAdding() {
        auto child = insertPerson();
        auto father = insertPerson();
        auto mother = insertPerson();
        insertName(child, 1, u"Jan"_s, u"Peeters"_s);
        insertName(father, 1, u"Pieter"_s, u"Peeters"_s);
        insertName(mother, 1, u"Maria"_s, u"De Smet"_s);

        EventRepository repo;
        auto eventId = repo.insertEvent({.type = u"Birth"_s});
        QVERIFY(eventId.has_value());
        QVERIFY(repo.insertEventRelation(*eventId, child, u"Primary"_s));
        QVERIFY(repo.insertEventRelation(*eventId, mother, u"Mother"_s));
        QVERIFY(repo.insertEventRelation(*eventId, father, u"Father"_s));

        auto relations = repo.findRelationsForEvent(*eventId);
        QCOMPARE(relations.size(), 3);
        QCOMPARE(relations[0].givenNames, u"Jan"_s);
        QCOMPARE(relations[1].givenNames, u"Maria"_s);
        QCOMPARE(relations[1].role, u"Mother"_s);
        QCOMPARE(relations[2].givenNames, u"Pieter"_s);
        QCOMPARE(relations[2].role, u"Father"_s);
    }

    void testFindRelationsForEventOnlyThatEvent() {
        auto personId = insertPerson();
        auto otherId = insertPerson();

        EventRepository repo;
        auto eventId = repo.insertEvent({.type = u"Birth"_s});
        auto otherEventId = repo.insertEvent({.type = u"Death"_s});
        QVERIFY(eventId.has_value());
        QVERIFY(otherEventId.has_value());
        QVERIFY(repo.insertEventRelation(*eventId, personId, u"Primary"_s));
        QVERIFY(repo.insertEventRelation(*otherEventId, otherId, u"Primary"_s));

        auto relations = repo.findRelationsForEvent(*eventId);
        QCOMPARE(relations.size(), 1);
        QCOMPARE(relations.first().personId, personId);
    }

    void testFindRelationsForEventSamePersonInTwoRoles() {
        auto personId = insertPerson();
        insertName(personId, 1, u"Karel"_s, u"Bauwens"_s);

        EventRepository repo;
        auto eventId = repo.insertEvent({.type = u"Baptism"_s});
        QVERIFY(eventId.has_value());
        QVERIFY(repo.insertEventRelation(*eventId, personId, u"Witness"_s));
        QVERIFY(repo.insertEventRelation(*eventId, personId, u"Godparent"_s));

        auto relations = repo.findRelationsForEvent(*eventId);
        QCOMPARE(relations.size(), 2);
        QCOMPARE(relations[0].role, u"Witness"_s);
        QCOMPARE(relations[1].role, u"Godparent"_s);
        QCOMPARE(relations[1].givenNames, u"Karel"_s);
    }

    void testUpdateEventRelationRole() {
        auto personId = insertPerson();
        EventRepository repo;
        auto eventId = repo.insertEvent({.type = u"Birth"_s});
        QVERIFY(eventId.has_value());

        auto relationId = repo.insertEventRelation(*eventId, personId, u"Primary"_s);
        QVERIFY(relationId.has_value());

        bool ok = repo.updateEventRelationRole(*relationId, u"Witness"_s);
        QVERIFY(ok);

        auto relations = repo.findRelationsForEvent(*eventId);
        QCOMPARE(relations.size(), 1);
        QCOMPARE(relations.first().role, u"Witness"_s);
        QCOMPARE(relations.first().id, *relationId);
    }

    void testCitationsSurviveRoleChange() {
        auto personId = insertPerson();
        auto sourceId = insertQuery(u"INSERT INTO sources (title, type, confidence) VALUES ('Test', '', 3)"_s);

        EventRepository repo;
        auto eventId = repo.insertEvent({.type = u"Birth"_s});
        QVERIFY(eventId.has_value());

        auto relationId = repo.insertEventRelation(*eventId, personId, u"Primary"_s);
        QVERIFY(relationId.has_value());

        QVERIFY(repo.addEventRelationCitation(*relationId, sourceId));

        // Change role.
        QVERIFY(repo.updateEventRelationRole(*relationId, u"Witness"_s));

        // Citations should still be there.
        auto citations = repo.findCitationsForEventRelation(*relationId);
        QCOMPARE(citations.size(), 1);
        QCOMPARE(citations.first().id, sourceId);
    }
};

QTEST_MAIN(TestEventRepository)

#include "event_repository_test.moc"
