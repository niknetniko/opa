/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// ReSharper disable CppMemberFunctionMayBeStatic
// ReSharper disable CppMemberFunctionMayBeConst
// ReSharper disable CppDFAUnreachableFunctionCall
#include "database/family/family_repository.h"

#include "database/database.h"
#include "database/event/event_roles.h"
#include "database/event/event_types.h"
#include "database/schema.h"
#include "test_utils.h"
#include "utils/enum_utils.h"

#include <QDate>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTest>

using namespace Qt::Literals::StringLiterals;

class TestFamilyRepository : public QObject {
    Q_OBJECT

    IntegerPrimaryKey addPerson(const QString& firstName, const QString& lastName, const QString& sex) {
        auto personId = insertQuery(u"INSERT INTO people (root, sex) VALUES (false, '%1')"_s.arg(sex));
        QSqlQuery query;
        VERIFY_OR_THROW2(
            query.exec(u"INSERT INTO names (person_id, sort, given_names, surname) VALUES (%1, 1, '%2', '%3')"_s
                           .arg(personId)
                           .arg(firstName, lastName)),
            query
        );
        return personId;
    }

    struct FamilySetup {
        IntegerPrimaryKey fatherId;
        IntegerPrimaryKey motherId;
        IntegerPrimaryKey childId;
    };

    FamilySetup addParentAndChild() {
        QSqlQuery query;

        auto fatherId = addPerson(u"Bob"_s, u"Bober"_s, u"Male"_s);
        auto motherId = addPerson(u"Alice"_s, u"English"_s, u"Female"_s);

        auto marriageEvent = insertQuery(u"INSERT INTO events (type) VALUES ('Marriage')"_s);
        VERIFY_OR_THROW2(
            query.exec(u"INSERT INTO event_relations (event_id, person_id, role) VALUES (%1, %2, 'Primary')"_s
                           .arg(marriageEvent)
                           .arg(fatherId)),
            query
        );
        VERIFY_OR_THROW2(
            query.exec(u"INSERT INTO event_relations (event_id, person_id, role) VALUES (%1, %2, 'Partner')"_s
                           .arg(marriageEvent)
                           .arg(motherId)),
            query
        );

        auto childId = addPerson(u"Child"_s, u"Bober"_s, u"Female"_s);
        auto birthEvent = insertQuery(u"INSERT INTO events (type) VALUES ('Birth')"_s);
        VERIFY_OR_THROW2(
            query.exec(u"INSERT INTO event_relations (event_id, person_id, role) VALUES (%1, %2, 'Primary')"_s
                           .arg(birthEvent)
                           .arg(childId)),
            query
        );
        VERIFY_OR_THROW2(
            query.exec(u"INSERT INTO event_relations (event_id, person_id, role) VALUES (%1, %2, 'Father')"_s
                           .arg(birthEvent)
                           .arg(fatherId)),
            query
        );
        VERIFY_OR_THROW2(
            query.exec(u"INSERT INTO event_relations (event_id, person_id, role) VALUES (%1, %2, 'Mother')"_s
                           .arg(birthEvent)
                           .arg(motherId)),
            query
        );

        auto familyId = insertQuery(u"INSERT INTO families DEFAULT VALUES"_s);
        VERIFY_OR_THROW2(
            query.exec(u"UPDATE events SET family_id = %1 WHERE id IN (%2, %3)"_s.arg(familyId)
                           .arg(marriageEvent)
                           .arg(birthEvent)),
            query
        );

        return {fatherId, motherId, childId};
    }

    /**
     * A date in the stored format: the first of January of the year.
     */
    static QString yearDate(const int year) {
        const auto day = QDate(year, 1, 1).toJulianDay();
        return uR"({"end":{"calendar":"GREGORIAN","day":1,"month":1,"quality":"EXACT","year":%1},)"
               uR"("start":{"calendar":"GREGORIAN","day":1,"month":1,"quality":"EXACT","year":%1},)"
               uR"("type":"MOMENT","earliest":%2,"latest":%2})"_s.arg(year)
                   .arg(day);
    }

    IntegerPrimaryKey addFamily() {
        return insertQuery(u"INSERT INTO families DEFAULT VALUES"_s);
    }

    IntegerPrimaryKey addEvent(
        const QString& type,
        const std::optional<IntegerPrimaryKey> familyId,
        const std::optional<int> year = std::nullopt,
        const std::optional<IntegerPrimaryKey> locationId = std::nullopt
    ) {
        QSqlQuery query;
        query.prepare(
            u"INSERT INTO events (type, family_id, date, location_id) VALUES (:type, :family, :date, :location)"_s
        );
        query.bindValue(u":type"_s, type);
        query.bindValue(u":family"_s, familyId ? QVariant(*familyId) : QVariant());
        query.bindValue(u":date"_s, year ? QVariant(yearDate(*year)) : QVariant());
        query.bindValue(u":location"_s, locationId ? QVariant(*locationId) : QVariant());
        VERIFY_OR_THROW2(query.exec(), query);
        return query.lastInsertId().toLongLong();
    }

    void link(const IntegerPrimaryKey eventId, const IntegerPrimaryKey personId, const QString& role) {
        QSqlQuery query;
        VERIFY_OR_THROW2(
            query.exec(u"INSERT INTO event_relations (event_id, person_id, role) VALUES (%1, %2, '%3')"_s.arg(eventId)
                           .arg(personId)
                           .arg(role)),
            query
        );
    }

    IntegerPrimaryKey addLocation(const QString& name) {
        return insertQuery(u"INSERT INTO locations (name, type) VALUES ('%1', 'City')"_s.arg(name));
    }

    /**
     * The rows of the family_members view for a family, as "person:position", sorted.
     */
    static QStringList viewRows(const IntegerPrimaryKey familyId) {
        QSqlQuery query;
        VERIFY_OR_THROW2(
            query.exec(u"SELECT person_id, position FROM family_members WHERE family_id = %1"_s.arg(familyId)),
            query
        );
        QStringList rows;
        while (query.next()) {
            rows.append(u"%1:%2"_s.arg(query.value(0).toLongLong()).arg(query.value(1).toString()));
        }
        rows.sort();
        return rows;
    }

    static QString row(const IntegerPrimaryKey personId, const QString& position) {
        return u"%1:%2"_s.arg(personId).arg(position);
    }

    static QStringList sorted(QStringList list) {
        list.sort();
        return list;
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

    void testFindAncestorsForPersonReturnsAll() {
        auto [fatherId, motherId, childId] = addParentAndChild();

        FamilyRepository repo;
        auto ancestors = repo.findAncestorsForPerson(childId);

        // Child itself plus father and mother.
        QCOMPARE(ancestors.size(), 3);
    }

    void testFindAncestorsForPersonWithNoParents() {
        auto personId = addPerson(u"Root"_s, u"Person"_s, u"Unknown"_s);

        FamilyRepository repo;
        auto ancestors = repo.findAncestorsForPerson(personId);

        QCOMPARE(ancestors.size(), 1);
        QCOMPARE(ancestors.first().childId, personId);
        QVERIFY(!ancestors.first().fatherId.has_value());
        QVERIFY(!ancestors.first().motherId.has_value());
    }

    void testFindAncestorsForPersonChildHasCorrectParents() {
        auto [fatherId, motherId, childId] = addParentAndChild();

        FamilyRepository repo;
        auto ancestors = repo.findAncestorsForPerson(childId);

        // First result should be the child itself.
        QCOMPARE(ancestors.first().childId, childId);
        QVERIFY(ancestors.first().fatherId.has_value());
        QCOMPARE(*ancestors.first().fatherId, fatherId);
        QVERIFY(ancestors.first().motherId.has_value());
        QCOMPARE(*ancestors.first().motherId, motherId);
    }

    void testViewParentsOnBirthArePartners() {
        const auto father = addPerson(u"Pieter"_s, u"Peeters"_s, u"Male"_s);
        const auto mother = addPerson(u"Maria"_s, u"De Smet"_s, u"Female"_s);
        const auto child = addPerson(u"Jan"_s, u"Peeters"_s, u"Male"_s);
        const auto family = addFamily();
        const auto birth = addEvent(u"Birth"_s, family);
        link(birth, child, u"Primary"_s);
        link(birth, father, u"Father"_s);
        link(birth, mother, u"Mother"_s);

        QCOMPARE(
            viewRows(family),
            sorted({row(father, u"Partner"_s), row(mother, u"Partner"_s), row(child, u"Child"_s)})
        );
    }

    void testViewAdoptedChildIsInBothFamilies() {
        const auto father = addPerson(u"Pieter"_s, u"Peeters"_s, u"Male"_s);
        const auto adopter = addPerson(u"Anna"_s, u"Claeys"_s, u"Female"_s);
        const auto child = addPerson(u"Jan"_s, u"Peeters"_s, u"Male"_s);
        const auto birthFamily = addFamily();
        const auto birth = addEvent(u"Birth"_s, birthFamily);
        link(birth, child, u"Primary"_s);
        link(birth, father, u"Father"_s);
        const auto adoptiveFamily = addFamily();
        const auto adoption = addEvent(u"Adoption"_s, adoptiveFamily);
        link(adoption, child, u"Primary"_s);
        link(adoption, adopter, u"AdoptiveParent"_s);

        QCOMPARE(viewRows(birthFamily), sorted({row(father, u"Partner"_s), row(child, u"Child"_s)}));
        QCOMPARE(viewRows(adoptiveFamily), sorted({row(adopter, u"Partner"_s), row(child, u"Child"_s)}));
    }

    void testViewCollapsesRepeatedMembership() {
        const auto father = addPerson(u"Pieter"_s, u"Peeters"_s, u"Male"_s);
        const auto mother = addPerson(u"Maria"_s, u"De Smet"_s, u"Female"_s);
        const auto child = addPerson(u"Jan"_s, u"Peeters"_s, u"Male"_s);
        const auto family = addFamily();
        const auto marriage = addEvent(u"Marriage"_s, family);
        link(marriage, father, u"Primary"_s);
        link(marriage, mother, u"Partner"_s);
        for (const auto& type: {u"Birth"_s, u"Baptism"_s}) {
            const auto event = addEvent(type, family);
            link(event, child, u"Primary"_s);
            link(event, father, u"Father"_s);
            link(event, mother, u"Mother"_s);
        }

        QCOMPARE(
            viewRows(family),
            sorted({row(father, u"Partner"_s), row(mother, u"Partner"_s), row(child, u"Child"_s)})
        );
    }

    void testViewIgnoresOtherRolesAndEventsWithoutFamily() {
        const auto child = addPerson(u"Jan"_s, u"Peeters"_s, u"Male"_s);
        const auto witness = addPerson(u"Karel"_s, u"Bauwens"_s, u"Male"_s);
        const auto donor = addPerson(u"Donor"_s, u"Unknown"_s, u"Male"_s);
        const auto family = addFamily();
        const auto birth = addEvent(u"Birth"_s, family);
        link(birth, child, u"Primary"_s);
        link(birth, witness, u"Witness"_s);
        link(birth, donor, u"GeneticDonor"_s);
        const auto death = addEvent(u"Death"_s, family);
        link(death, witness, u"Primary"_s);

        const auto other = addPerson(u"Lone"_s, u"Wolf"_s, u"Male"_s);
        const auto birthWithoutFamily = addEvent(u"Birth"_s, std::nullopt);
        link(birthWithoutFamily, other, u"Primary"_s);

        QCOMPARE(viewRows(family), QStringList {row(child, u"Child"_s)});
        QSqlQuery query;
        QVERIFY(query.exec(u"SELECT COUNT(*) FROM family_members WHERE person_id = %1"_s.arg(other)));
        QVERIFY(query.next());
        QCOMPARE(query.value(0).toInt(), 0);
    }

    /**
     * The view has the lists of types and roles in SQL; they must match the lists in C++.
     */
    void testViewMatchesTypeAndRoleLists() {
        const auto person = addPerson(u"Some"_s, u"One"_s, u"Unknown"_s);

        for (const auto type: EventTypes::childEventsInOrder()) {
            const auto family = addFamily();
            link(addEvent(enumToString(type), family), person, u"Primary"_s);
            QCOMPARE(viewRows(family), QStringList {row(person, u"Child"_s)});
        }

        for (const auto type: EventTypes::relationshipEventsInOrder()) {
            for (const auto& role: {u"Primary"_s, u"Partner"_s}) {
                const auto family = addFamily();
                link(addEvent(enumToString(type), family), person, role);
                QCOMPARE(viewRows(family), QStringList {row(person, u"Partner"_s)});
            }
        }

        for (const auto role: EventRoles::parentRoles()) {
            const auto family = addFamily();
            link(addEvent(u"Birth"_s, family), person, enumToString(role));
            const auto expected = EventRoles::familyParentRoles().contains(role)
                                      ? QStringList {row(person, u"Partner"_s)}
                                      : QStringList {};
            QCOMPARE(viewRows(family), expected);
        }
    }

    void testFindFamiliesOfPersonWithoutFamily() {
        const auto person = addPerson(u"Lone"_s, u"Wolf"_s, u"Unknown"_s);

        QVERIFY(FamilyRepository().findFamiliesOfPerson(person).isEmpty());
    }

    void testFindFamiliesOfPersonAsChild() {
        const auto father = addPerson(u"Pieter"_s, u"Peeters"_s, u"Male"_s);
        const auto mother = addPerson(u"Maria"_s, u"De Smet"_s, u"Female"_s);
        const auto sister = addPerson(u"Sophie"_s, u"Peeters"_s, u"Female"_s);
        const auto person = addPerson(u"Jan"_s, u"Peeters"_s, u"Male"_s);
        const auto family = addFamily();
        for (const auto& [child, year]: {std::pair {person, 1854}, std::pair {sister, 1851}}) {
            const auto birth = addEvent(u"Birth"_s, family, year);
            link(birth, child, u"Primary"_s);
            link(birth, father, u"Father"_s);
            link(birth, mother, u"Mother"_s);
        }

        const auto members = FamilyRepository().findFamiliesOfPerson(person);

        QCOMPARE(members.size(), 4);
        for (const auto& member: members) {
            QCOMPARE(member.familyId, family);
            QCOMPARE(member.personPosition, FamilyPosition::Child);
        }
        // Partners by ID, then the children by birth: the sister was born first.
        QCOMPARE(members[0].personId, father);
        QCOMPARE(members[0].position, FamilyPosition::Partner);
        QCOMPARE(members[1].personId, mother);
        QCOMPARE(members[1].position, FamilyPosition::Partner);
        QCOMPARE(members[2].personId, sister);
        QCOMPARE(members[2].position, FamilyPosition::Child);
        QCOMPARE(members[3].personId, person);
        QCOMPARE(members[3].position, FamilyPosition::Child);
        QCOMPARE(members[3].givenNames, u"Jan"_s);
        QCOMPARE(members[3].sex, u"Male"_s);
    }

    void testFindFamiliesOfPersonOrdersFamilies() {
        const auto person = addPerson(u"Jan"_s, u"Peeters"_s, u"Male"_s);
        const auto father = addPerson(u"Pieter"_s, u"Peeters"_s, u"Male"_s);
        const auto secondWife = addPerson(u"Els"_s, u"Maes"_s, u"Female"_s);
        const auto firstWife = addPerson(u"Anna"_s, u"Claeys"_s, u"Female"_s);
        const auto child = addPerson(u"Karel"_s, u"Peeters"_s, u"Male"_s);

        // The second marriage is added first, to show the order comes from the dates.
        const auto secondFamily = addFamily();
        const auto secondMarriage = addEvent(u"Marriage"_s, secondFamily, 1895);
        link(secondMarriage, person, u"Primary"_s);
        link(secondMarriage, secondWife, u"Partner"_s);

        const auto firstFamily = addFamily();
        const auto firstMarriage = addEvent(u"Marriage"_s, firstFamily, 1880);
        link(firstMarriage, person, u"Primary"_s);
        link(firstMarriage, firstWife, u"Partner"_s);
        const auto childBirth = addEvent(u"Birth"_s, firstFamily, 1881);
        link(childBirth, child, u"Primary"_s);
        link(childBirth, person, u"Father"_s);
        link(childBirth, firstWife, u"Mother"_s);

        const auto parentsFamily = addFamily();
        const auto birth = addEvent(u"Birth"_s, parentsFamily, 1854);
        link(birth, person, u"Primary"_s);
        link(birth, father, u"Father"_s);

        const auto members = FamilyRepository().findFamiliesOfPerson(person);

        QList<IntegerPrimaryKey> families;
        for (const auto& member: members) {
            if (families.isEmpty() || families.last() != member.familyId) {
                families.append(member.familyId);
            }
        }
        QCOMPARE(families, (QList {parentsFamily, firstFamily, secondFamily}));

        QCOMPARE(members.size(), 2 + 3 + 2);
        QCOMPARE(members[2].familyId, firstFamily);
        QCOMPARE(members[2].personPosition, FamilyPosition::Partner);
        QCOMPARE(members.last().personId, secondWife);
    }

    void testFindFamiliesOfPersonVitalsAndRelationship() {
        const auto gent = addLocation(u"Gent"_s);
        const auto lochristi = addLocation(u"Lochristi"_s);
        const auto person = addPerson(u"Jan"_s, u"Peeters"_s, u"Male"_s);
        const auto wife = addPerson(u"Anna"_s, u"Claeys"_s, u"Female"_s);
        const auto family = addFamily();
        const auto marriage = addEvent(u"Marriage"_s, family, 1880, gent);
        link(marriage, person, u"Primary"_s);
        link(marriage, wife, u"Partner"_s);

        // The wife only has a baptism, which then counts as her birth.
        link(addEvent(u"Baptism"_s, std::nullopt, 1858, lochristi), wife, u"Primary"_s);
        link(addEvent(u"Death"_s, std::nullopt, 1930, gent), wife, u"Primary"_s);

        const auto members = FamilyRepository().findFamiliesOfPerson(person);

        QCOMPARE(members.size(), 2);
        const auto& wifeRow = members[0].personId == wife ? members[0] : members[1];
        QCOMPARE(wifeRow.bornPlace, u"Lochristi"_s);
        QVERIFY(wifeRow.bornDate.earliest() == QDate(1858, 1, 1));
        QCOMPARE(wifeRow.diedPlace, u"Gent"_s);
        QVERIFY(wifeRow.diedDate.earliest() == QDate(1930, 1, 1));
        for (const auto& member: members) {
            QVERIFY(member.relationshipEventId == marriage);
            QCOMPARE(member.relationshipType, u"Marriage"_s);
            QCOMPARE(member.relationshipPlace, u"Gent"_s);
            QVERIFY(member.relationshipDate.earliest() == QDate(1880, 1, 1));
        }
    }

    void testFindHalfSiblingsOfPerson() {
        const auto father = addPerson(u"Pieter"_s, u"Peeters"_s, u"Male"_s);
        const auto mother = addPerson(u"Maria"_s, u"De Smet"_s, u"Female"_s);
        const auto person = addPerson(u"Jan"_s, u"Peeters"_s, u"Male"_s);
        const auto sister = addPerson(u"Sophie"_s, u"Peeters"_s, u"Female"_s);
        const auto parents = addFamily();
        for (const auto child: {person, sister}) {
            const auto birth = addEvent(u"Birth"_s, parents);
            link(birth, child, u"Primary"_s);
            link(birth, father, u"Father"_s);
            link(birth, mother, u"Mother"_s);
        }

        // The father remarried and had two more children; the mother had a child before.
        const auto stepmother = addPerson(u"Els"_s, u"Maes"_s, u"Female"_s);
        const auto fathersFamily = addFamily();
        const auto marriage = addEvent(u"Marriage"_s, fathersFamily, 1870);
        link(marriage, father, u"Primary"_s);
        link(marriage, stepmother, u"Partner"_s);
        QList<IntegerPrimaryKey> fathersChildren;
        for (const auto& [name, year]: {std::pair {u"Karel"_s, 1873}, std::pair {u"Anna"_s, 1871}}) {
            const auto child = addPerson(name, u"Peeters"_s, u"Unknown"_s);
            const auto birth = addEvent(u"Birth"_s, fathersFamily, year);
            link(birth, child, u"Primary"_s);
            link(birth, father, u"Father"_s);
            fathersChildren.append(child);
        }
        const auto mothersChild = addPerson(u"Rosa"_s, u"De Smet"_s, u"Female"_s);
        const auto mothersBirth = addEvent(u"Birth"_s, addFamily(), 1849);
        link(mothersBirth, mothersChild, u"Primary"_s);
        link(mothersBirth, mother, u"Mother"_s);

        const auto halfSiblings = FamilyRepository().findHalfSiblingsOfPerson(person);

        // Grouped by the shared parent (father first, by ID), then by birth: Anna (1871) before Karel (1873).
        QCOMPARE(halfSiblings.size(), 3);
        for (const auto& halfSibling: halfSiblings) {
            QCOMPARE(halfSibling.parentsFamilyId, parents);
        }
        QCOMPARE(halfSiblings[0].member.personId, fathersChildren[1]);
        QCOMPARE(halfSiblings[0].sharedParentId, father);
        QCOMPARE(halfSiblings[0].member.familyId, fathersFamily);
        QCOMPARE(halfSiblings[0].member.givenNames, u"Anna"_s);
        QCOMPARE(halfSiblings[1].member.personId, fathersChildren[0]);
        QCOMPARE(halfSiblings[2].member.personId, mothersChild);
        QCOMPARE(halfSiblings[2].sharedParentId, mother);
    }

    void testFindHalfSiblingsOfPersonWithoutParents() {
        const auto person = addPerson(u"Lone"_s, u"Wolf"_s, u"Unknown"_s);

        QVERIFY(FamilyRepository().findHalfSiblingsOfPerson(person).isEmpty());
    }

    void testCreateFamilyReturnsId() {
        FamilyRepository repo;
        auto id = repo.createFamily();
        QVERIFY(id.has_value());
        QVERIFY(*id > 0);
    }

    void testCreateFamilyCreatesRecord() {
        FamilyRepository repo;
        auto id = repo.createFamily();
        QVERIFY(id.has_value());

        QSqlQuery q;
        QVERIFY(q.exec(u"SELECT COUNT(*) FROM families WHERE id = %1"_s.arg(*id)));
        QVERIFY(q.next());
        QCOMPARE(q.value(0).toInt(), 1);
    }

    void testCreateFamilyIdsAreUnique() {
        FamilyRepository repo;
        auto id1 = repo.createFamily();
        auto id2 = repo.createFamily();
        QVERIFY(id1.has_value());
        QVERIFY(id2.has_value());
        QVERIFY(*id1 != *id2);
    }
};

QTEST_MAIN(TestFamilyRepository)

#include "family_repository_test.moc"
