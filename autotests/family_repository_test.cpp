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
#include <QMetaEnum>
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
        const auto fatherId = addPerson(u"Bob"_s, u"Bober"_s, u"Male"_s);
        const auto motherId = addPerson(u"Alice"_s, u"English"_s, u"Female"_s);
        const auto marriage = addEvent(u"Marriage"_s);
        link(marriage, fatherId, u"Primary"_s);
        link(marriage, motherId, u"Partner"_s);

        const auto childId = addPerson(u"Child"_s, u"Bober"_s, u"Female"_s);
        const auto birth = addEvent(u"Birth"_s);
        link(birth, childId, u"Primary"_s);
        link(birth, fatherId, u"Father"_s);
        link(birth, motherId, u"Mother"_s);

        return {fatherId, motherId, childId};
    }

    /**
     * A person for the tests of the views, where only the ID matters.
     */
    IntegerPrimaryKey addPerson(const QString& firstName) {
        return addPerson(firstName, u"Test"_s, u"Unknown"_s);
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

    IntegerPrimaryKey addEvent(
        const QString& type,
        const std::optional<int> year = std::nullopt,
        const std::optional<IntegerPrimaryKey> locationId = std::nullopt
    ) {
        QSqlQuery query;
        query.prepare(u"INSERT INTO events (type, date, location_id) VALUES (:type, :date, :location)"_s);
        query.bindValue(u":type"_s, type);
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

    /**
     * An event of the type with the person as primary and the others in their role.
     */
    IntegerPrimaryKey addEventOf(
        const QString& type,
        const IntegerPrimaryKey primary,
        const QList<std::pair<IntegerPrimaryKey, QString>>& others = {}
    ) {
        const auto event = addEvent(type);
        link(event, primary, u"Primary"_s);
        for (const auto& [person, role]: others) {
            link(event, person, role);
        }
        return event;
    }

    IntegerPrimaryKey addLocation(const QString& name) {
        return insertQuery(u"INSERT INTO locations (name, type) VALUES ('%1', 'City')"_s.arg(name));
    }

    /**
     * The first column of every row of a query, as sorted text. Text columns of a row are joined in SQL.
     */
    static QStringList rows(const QString& sql) {
        QSqlQuery query;
        VERIFY_OR_THROW2(query.exec(sql), query);
        QStringList result;
        while (query.next()) {
            result.append(query.value(0).toString());
        }
        result.sort();
        return result;
    }

    static QStringList sorted(QStringList list) {
        list.sort();
        return list;
    }

    static QString key(const IntegerPrimaryKey person, const std::optional<IntegerPrimaryKey> other = std::nullopt) {
        return FamilyKey::of(person, other).toString();
    }

    /**
     * The keys of all couples.
     */
    static QStringList couples() {
        return rows(u"SELECT a || '+' || b FROM couples"_s);
    }

    /**
     * The keys of all families: the couples and the single-parent families.
     */
    static QStringList families() {
        return rows(u"SELECT IIF(b IS NULL, a, a || '+' || b) FROM families"_s);
    }

    /**
     * The children of a couple, or of the single-parent family of a person.
     */
    static QList<IntegerPrimaryKey>
    childrenOf(const IntegerPrimaryKey person, const std::optional<IntegerPrimaryKey> other = std::nullopt) {
        const auto family = FamilyKey::of(person, other);
        QList<IntegerPrimaryKey> children;
        for (const auto& child:
             rows(u"SELECT child_id FROM family_children WHERE a = %1 AND b IS %2"_s.arg(family.first)
                      .arg(family.second ? QString::number(*family.second) : u"NULL"_s))) {
            children.append(child.toLongLong());
        }
        std::ranges::sort(children);
        return children;
    }

    static QList<IntegerPrimaryKey> ids(QList<IntegerPrimaryKey> list) {
        std::ranges::sort(list);
        return list;
    }

    static QString position(const FamilyPosition position) {
        return position == FamilyPosition::Child ? u"Child"_s : u"Partner"_s;
    }

    /**
     * The repository reads the families of one person from the views in a way that stays fast on a large tree (no OR
     * over a and b, a fixed join order). It must give the same families, members and relationship events as the
     * plain query below, for everyone.
     */
    void verifyRepositoryMatchesViews() {
        static const auto mine = uR"-(
            WITH mine AS (
                SELECT a, b, 'Partner' AS person_position FROM families WHERE %1 IN (a, b)
                UNION
                SELECT a, b, 'Child' FROM family_children WHERE child_id = %1
            )
        )-"_s;
        static const auto members = uR"-(
            SELECT IIF(b IS NULL, a, a || '+' || b) || ' ' || person_id || ' ' || position || ' in ' ||
                   person_position || ' ' || IFNULL(role_a, '') || ' ' || IFNULL(role_b, '')
            FROM (
                SELECT a, b, person_position, a AS person_id, 'Partner' AS position, NULL AS role_a, NULL AS role_b
                FROM mine
                UNION ALL
                SELECT a, b, person_position, b, 'Partner', NULL, NULL FROM mine WHERE b IS NOT NULL
                UNION ALL
                SELECT m.a, m.b, m.person_position, fc.child_id, 'Child', fc.role_a, fc.role_b
                FROM mine AS m
                JOIN family_children AS fc ON fc.a = m.a AND fc.b IS m.b
            )
        )-"_s;
        static const auto events = uR"-(
            SELECT DISTINCT IIF(fe.b IS NULL, fe.a, fe.a || '+' || fe.b) || ' ' || fe.event_id
            FROM family_relationship_events AS fe
            JOIN mine AS m ON m.a = fe.a AND m.b IS fe.b
        )-"_s;

        const FamilyRepository repository;
        for (const auto& person: rows(u"SELECT id FROM people"_s)) {
            QStringList actualMembers;
            for (const auto& member: repository.findFamiliesOfPerson(person.toLongLong())) {
                actualMembers.append(u"%1 %2 %3 in %4 %5 %6"_s.arg(member.family.toString())
                                         .arg(member.personId)
                                         .arg(position(member.position), position(member.personPosition))
                                         .arg(member.roleOfFirst, member.roleOfSecond));
            }
            QCOMPARE(sorted(actualMembers), rows(mine.arg(person) + members));

            QStringList actualEvents;
            for (const auto& event: repository.findRelationshipEventsOfPerson(person.toLongLong())) {
                actualEvents.append(u"%1 %2"_s.arg(event.family.toString()).arg(event.eventId));
            }
            QCOMPARE(sorted(actualEvents), rows(mine.arg(person) + events));
        }
    }

private Q_SLOTS:
    void init() {
        QVERIFY(QSqlDatabase::isDriverAvailable(u"QSQLITE"_s));
        openDatabase(u":memory:"_s, false);
    }

    void cleanup() {
        // Every test doubles as a scenario for the queries of the repository.
        verifyRepositoryMatchesViews();
        auto db = QSqlDatabase::database();
        db.close();
    }

    /**
     * The ancestors as "person child role", with "-" for the person themselves.
     */
    static QStringList ancestorRows(
        const IntegerPrimaryKey person,
        const QList<ParentKinds::Values>& kinds = {ParentKinds::Values::Biological}
    ) {
        QStringList result;
        for (const auto& ancestor: FamilyRepository().findAncestorsOfPerson(person, kinds)) {
            result.append(
                ancestor.childId ? u"%1 %2 %3"_s.arg(ancestor.personId).arg(*ancestor.childId).arg(ancestor.role)
                                 : u"%1 -"_s.arg(ancestor.personId)
            );
        }
        return result;
    }

    static QString ancestorRow(const IntegerPrimaryKey person, const IntegerPrimaryKey child, const QString& role) {
        return u"%1 %2 %3"_s.arg(person).arg(child).arg(role);
    }

    void testFindAncestorsOfPersonWithoutParents() {
        const auto person = addPerson(u"Root"_s);

        QCOMPARE(ancestorRows(person), QStringList {u"%1 -"_s.arg(person)});
    }

    void testFindAncestorsOfPersonStartsWithThePerson() {
        auto [fatherId, motherId, childId] = addParentAndChild();

        const auto rows = ancestorRows(childId);

        QCOMPARE(rows.first(), u"%1 -"_s.arg(childId));
        QCOMPARE(
            sorted(rows.mid(1)),
            sorted({ancestorRow(fatherId, childId, u"Father"_s), ancestorRow(motherId, childId, u"Mother"_s)})
        );
    }

    void testFindAncestorsOfPersonFollowsGenerations() {
        auto [fatherId, motherId, childId] = addParentAndChild();
        const auto grandmother = addPerson(u"Grandmother"_s);
        addEventOf(u"Baptism"_s, fatherId, {{grandmother, u"Mother"_s}});

        const auto rows = ancestorRows(childId);

        QCOMPARE(rows.size(), 4);
        QVERIFY(rows.contains(ancestorRow(grandmother, fatherId, u"Mother"_s)));
    }

    void testFindAncestorsOfPersonOnlyUsesChildEvents() {
        const auto father = addPerson(u"Pieter"_s);
        const auto priest = addPerson(u"Priest"_s);
        const auto child = addPerson(u"Jan"_s);
        addEventOf(u"Birth"_s, child, {{father, u"Father"_s}});
        // A role typed on another event does not make someone a parent.
        addEventOf(u"Funeral"_s, child, {{priest, u"Father"_s}});

        QCOMPARE(ancestorRows(child), QStringList({u"%1 -"_s.arg(child), ancestorRow(father, child, u"Father"_s)}));
    }

    void testFindAncestorsOfPersonOnlyFollowsTheGivenKinds() {
        const auto mother = addPerson(u"Mother"_s);
        const auto adoptive = addPerson(u"Adoptive"_s);
        const auto child = addPerson(u"Child"_s);
        addEventOf(u"Birth"_s, child, {{mother, u"Mother"_s}});
        addEventOf(u"Adoption"_s, child, {{adoptive, u"AdoptiveParent"_s}});

        QCOMPARE(ancestorRows(child), QStringList({u"%1 -"_s.arg(child), ancestorRow(mother, child, u"Mother"_s)}));
        QCOMPARE(
            ancestorRows(child, {ParentKinds::Values::Biological, ParentKinds::Values::Adoptive}),
            QStringList({
                u"%1 -"_s.arg(child),
                ancestorRow(mother, child, u"Mother"_s),
                ancestorRow(adoptive, child, u"AdoptiveParent"_s),
            })
        );
    }

    void testFindAncestorsOfPersonUsesTheFirstRoleOfAParent() {
        const auto father = addPerson(u"Father"_s);
        const auto child = addPerson(u"Child"_s);
        addEventOf(u"Birth"_s, child, {{father, u"Father"_s}});
        addEventOf(u"Recognition"_s, child, {{father, u"RecognizedParent"_s}});

        QCOMPARE(ancestorRows(child), QStringList({u"%1 -"_s.arg(child), ancestorRow(father, child, u"Father"_s)}));
    }

    void testFindAncestorsOfPersonThroughTwoChildren() {
        // The parents of the child are cousins: their grandfather is reached through both.
        const auto grandfather = addPerson(u"Grandfather"_s);
        const auto uncle = addPerson(u"Uncle"_s);
        const auto aunt = addPerson(u"Aunt"_s);
        addEventOf(u"Birth"_s, uncle, {{grandfather, u"Father"_s}});
        addEventOf(u"Birth"_s, aunt, {{grandfather, u"Father"_s}});
        const auto father = addPerson(u"Father"_s);
        const auto mother = addPerson(u"Mother"_s);
        addEventOf(u"Birth"_s, father, {{uncle, u"Father"_s}});
        addEventOf(u"Birth"_s, mother, {{aunt, u"Mother"_s}});
        const auto child = addPerson(u"Child"_s);
        addEventOf(u"Birth"_s, child, {{father, u"Father"_s}, {mother, u"Mother"_s}});

        const auto rows = ancestorRows(child);

        QCOMPARE(rows.size(), 7);
        QVERIFY(rows.contains(ancestorRow(grandfather, uncle, u"Father"_s)));
        QVERIFY(rows.contains(ancestorRow(grandfather, aunt, u"Father"_s)));
    }

    void testFindAncestorsOfPersonStopsAtACycle() {
        // Wrong data: two people who are each other's parent.
        const auto first = addPerson(u"First"_s);
        const auto second = addPerson(u"Second"_s);
        addEventOf(u"Birth"_s, first, {{second, u"Father"_s}});
        addEventOf(u"Birth"_s, second, {{first, u"Father"_s}});

        QCOMPARE(
            ancestorRows(first),
            QStringList({
                u"%1 -"_s.arg(first),
                ancestorRow(second, first, u"Father"_s),
                ancestorRow(first, second, u"Father"_s),
            })
        );
    }

    void testViewsMatchTypeAndRoleLists() {
        QStringList childTypes;
        for (const auto type: EventTypes::childEventsInOrder()) {
            childTypes.append(enumToString(type));
        }
        QCOMPARE(rows(u"SELECT type FROM family_child_event_types"_s), sorted(childTypes));

        QStringList relationshipTypes;
        for (const auto type: EventTypes::relationshipEventsInOrder()) {
            relationshipTypes.append(enumToString(type));
        }
        QCOMPARE(rows(u"SELECT type FROM family_relationship_event_types"_s), sorted(relationshipTypes));

        QStringList partnerRoles;
        for (const auto role: EventRoles::ownRoles()) {
            partnerRoles.append(enumToString(role));
        }
        QCOMPARE(rows(u"SELECT role FROM family_partner_roles"_s), sorted(partnerRoles));

        QStringList parentRoles;
        const auto roles = EventRoles::familyParentRoles();
        for (qsizetype i = 0; i < roles.size(); ++i) {
            parentRoles.append(u"%1 %2"_s.arg(enumToString(roles[i])).arg(i));
        }
        QCOMPARE(rows(u"SELECT role || ' ' || sort FROM family_parent_roles"_s), sorted(parentRoles));

        QStringList kinds;
        const auto kindEnum = QMetaEnum::fromType<ParentKinds::Values>();
        for (int i = 0; i < kindEnum.keyCount(); ++i) {
            kinds.append(QString::fromLatin1(kindEnum.key(i)));
        }
        QCOMPARE(rows(u"SELECT DISTINCT kind FROM family_parent_roles"_s), sorted(kinds));

        const auto inOrder = [](const QList<EventTypes::Values>& types) {
            QStringList result;
            for (qsizetype i = 0; i < types.size(); ++i) {
                result.append(u"%1 %2"_s.arg(enumToString(types[i])).arg(i));
            }
            result.sort();
            return result;
        };
        QCOMPARE(
            rows(u"SELECT type || ' ' || sort FROM birth_event_types"_s),
            inOrder(EventTypes::birthEventsInOrder())
        );
        QCOMPARE(
            rows(u"SELECT type || ' ' || sort FROM death_event_types"_s),
            inOrder(EventTypes::deathEventsInOrder())
        );
    }

    // The worked cases of ai/family_model.md.

    void testCoupleWithAChild() {
        const auto pieter = addPerson(u"Pieter"_s);
        const auto maria = addPerson(u"Maria"_s);
        const auto jan = addPerson(u"Jan"_s);
        addEventOf(u"Birth"_s, jan, {{pieter, u"Father"_s}, {maria, u"Mother"_s}});

        QCOMPARE(couples(), QStringList {key(pieter, maria)});
        QCOMPARE(families(), QStringList {key(pieter, maria)});
        QCOMPARE(childrenOf(pieter, maria), QList {jan});
    }

    void testOneRecordedParent() {
        const auto pieter = addPerson(u"Pieter"_s);
        const auto maria = addPerson(u"Maria"_s);
        const auto jan = addPerson(u"Jan"_s);
        const auto rosalie = addPerson(u"Rosalie"_s);
        addEventOf(u"Birth"_s, jan, {{pieter, u"Father"_s}, {maria, u"Mother"_s}});
        const auto birth = addEventOf(u"Birth"_s, rosalie, {{pieter, u"Father"_s}});

        // Nothing is implied about the mother of Rosalie.
        QCOMPARE(childrenOf(pieter, maria), QList {jan});
        QCOMPARE(childrenOf(pieter), QList {rosalie});
        QCOMPARE(families(), sorted({key(pieter), key(pieter, maria)}));
        verifyRepositoryMatchesViews();

        // Adding Maria to her birth moves her to the couple, with no other write.
        link(birth, maria, u"Mother"_s);

        QCOMPARE(childrenOf(pieter, maria), ids({jan, rosalie}));
        QCOMPARE(families(), QStringList {key(pieter, maria)});
    }

    void testStepParentAdoption_data() {
        QTest::addColumn<bool>("married");

        QTest::newRow("couple through a marriage") << true;
        QTest::newRow("couple through a shared child") << false;
    }

    void testStepParentAdoption() {
        QFETCH(bool, married);
        const auto a = addPerson(u"A"_s);
        const auto c = addPerson(u"C"_s);
        const auto e = addPerson(u"E"_s);
        const auto b = addPerson(u"B"_s);
        const auto f = addPerson(u"F"_s);
        addEventOf(u"Birth"_s, b, {{a, u"Mother"_s}, {c, u"Father"_s}});
        if (married) {
            addEventOf(u"Marriage"_s, a, {{e, u"Partner"_s}});
        }
        addEventOf(u"Adoption"_s, b, {{e, u"AdoptiveParent"_s}});
        addEventOf(u"Birth"_s, f, {{a, u"Mother"_s}, {e, u"Father"_s}});

        QCOMPARE(couples(), sorted({key(a, c), key(a, e)}));
        QCOMPARE(childrenOf(a, c), QList {b});
        QCOMPARE(childrenOf(a, e), ids({b, f}));
        // B is in no single-parent family.
        QCOMPARE(families(), sorted({key(a, c), key(a, e)}));
        // B is the child of A by birth, and of E by adoption.
        QCOMPARE(
            rows(u"SELECT role_a || ' ' || role_b FROM family_children WHERE a = %1 AND b = %2 AND child_id = %3"_s
                     .arg(a)
                     .arg(e)
                     .arg(b)),
            QStringList {u"Mother AdoptiveParent"_s}
        );
    }

    void testStepParentAdoptionWithoutCoupleRecord() {
        const auto a = addPerson(u"A"_s);
        const auto c = addPerson(u"C"_s);
        const auto e = addPerson(u"E"_s);
        const auto b = addPerson(u"B"_s);
        addEventOf(u"Birth"_s, b, {{a, u"Mother"_s}, {c, u"Father"_s}});
        addEventOf(u"Adoption"_s, b, {{e, u"AdoptiveParent"_s}});

        // A and E are no couple, so B shows in the single-parent family of E.
        QCOMPARE(couples(), QStringList {key(a, c)});
        QCOMPARE(childrenOf(e), QList {b});
        verifyRepositoryMatchesViews();

        // An undated relationship event fixes it.
        addEventOf(u"Marriage"_s, a, {{e, u"Partner"_s}});

        QCOMPARE(childrenOf(a, e), QList {b});
        QCOMPARE(families(), sorted({key(a, c), key(a, e)}));
    }

    void testRecognition() {
        const auto a = addPerson(u"A"_s);
        const auto c = addPerson(u"C"_s);
        const auto b = addPerson(u"B"_s);
        addEventOf(u"Birth"_s, b, {{a, u"Mother"_s}});
        const auto recognition = addEventOf(u"Recognition"_s, b, {{c, u"RecognizedParent"_s}});

        // Without the mother on the recognition, no event names both.
        QVERIFY(couples().isEmpty());
        QCOMPARE(childrenOf(a), QList {b});
        QCOMPARE(childrenOf(c), QList {b});
        verifyRepositoryMatchesViews();

        link(recognition, a, u"Mother"_s);

        QCOMPARE(couples(), QStringList {key(a, c)});
        QCOMPARE(childrenOf(a, c), QList {b});
        QCOMPARE(families(), QStringList {key(a, c)});
    }

    void testUnknownParents() {
        const auto unknownMother = addPerson(u"Unknown mother"_s);
        const auto first = addPerson(u"First"_s);
        const auto second = addPerson(u"Second"_s);
        addEventOf(u"Birth"_s, first, {{unknownMother, u"Mother"_s}});
        addEventOf(u"Birth"_s, second, {{unknownMother, u"Mother"_s}});

        QCOMPARE(families(), QStringList {key(unknownMother)});
        QCOMPARE(childrenOf(unknownMother), ids({first, second}));
    }

    void testCorrectingARole() {
        const auto pieter = addPerson(u"Pieter"_s);
        const auto maria = addPerson(u"Maria"_s);
        const auto jan = addPerson(u"Jan"_s);
        const auto birth = addEventOf(u"Birth"_s, jan, {{pieter, u"Father"_s}, {maria, u"Mother"_s}});
        QCOMPARE(childrenOf(pieter, maria), QList {jan});

        // Pieter was a witness, not the father.
        QSqlQuery query;
        QVERIFY(query.exec(u"UPDATE event_relations SET role = 'Witness' WHERE event_id = %1 AND person_id = %2"_s
                               .arg(birth)
                               .arg(pieter)));

        // Jan leaves the couple without any other write.
        QVERIFY(couples().isEmpty());
        QCOMPARE(families(), QStringList {key(maria)});
        QCOMPARE(childrenOf(maria), QList {jan});
    }

    void testConflictingRecords() {
        const auto a = addPerson(u"A"_s);
        const auto c = addPerson(u"C"_s);
        const auto d = addPerson(u"D"_s);
        const auto b = addPerson(u"B"_s);
        addEventOf(u"Birth"_s, b, {{a, u"Mother"_s}, {c, u"Father"_s}});
        addEventOf(u"Baptism"_s, b, {{a, u"Mother"_s}, {d, u"Father"_s}});

        // The evidence conflicts, so B shows under both couples; the two fathers are no couple.
        QCOMPARE(families(), sorted({key(a, c), key(a, d)}));
        QCOMPARE(childrenOf(a, c), QList {b});
        QCOMPARE(childrenOf(a, d), QList {b});
    }

    void testMarriageWithAnUnknownSpouse() {
        const auto person = addPerson(u"P"_s);
        const auto marriage = addEventOf(u"Marriage"_s, person);

        // No couple; the marriage belongs to the single-parent family of the person.
        QVERIFY(couples().isEmpty());
        QCOMPARE(families(), QStringList {key(person)});
        QCOMPARE(
            rows(u"SELECT event_id || ' ' || a || ' ' || IFNULL(b, 'none') FROM family_relationship_events"_s),
            QStringList {u"%1 %2 none"_s.arg(marriage).arg(person)}
        );
    }

    void testRemarriage() {
        const auto a = addPerson(u"A"_s);
        const auto b = addPerson(u"B"_s);
        const auto first = addEventOf(u"Marriage"_s, a, {{b, u"Partner"_s}});
        // Who is the primary and who the partner makes no difference.
        const auto divorce = addEventOf(u"Divorce"_s, b, {{a, u"Partner"_s}});
        const auto second = addEventOf(u"Marriage"_s, a, {{b, u"Partner"_s}});

        // One family with three relationship events.
        QCOMPARE(families(), QStringList {key(a, b)});
        QCOMPARE(
            rows(u"SELECT event_id FROM family_relationship_events WHERE a = %1 AND b = %2"_s.arg(std::min(a, b))
                     .arg(std::max(a, b))),
            sorted({QString::number(first), QString::number(divorce), QString::number(second)})
        );
    }

    void testGrandparentsAdopt() {
        const auto grandfather = addPerson(u"G1"_s);
        const auto grandmother = addPerson(u"G2"_s);
        const auto mother = addPerson(u"M"_s);
        const auto b = addPerson(u"B"_s);
        addEventOf(u"Birth"_s, mother, {{grandfather, u"Father"_s}, {grandmother, u"Mother"_s}});
        addEventOf(u"Birth"_s, b, {{mother, u"Mother"_s}});
        addEventOf(u"Adoption"_s, b, {{grandfather, u"AdoptiveParent"_s}, {grandmother, u"AdoptiveParent"_s}});

        // B is a child of the grandparents next to its own mother, and still a child of that mother.
        QCOMPARE(childrenOf(grandfather, grandmother), ids({mother, b}));
        QCOMPARE(childrenOf(mother), QList {b});
        QCOMPARE(
            rows(u"SELECT role_a || ' ' || role_b FROM family_children WHERE child_id = %1 AND b IS NOT NULL"_s.arg(b)),
            QStringList {u"AdoptiveParent AdoptiveParent"_s}
        );
    }

    // More rules of the views.

    void testBirthAndAdoptiveParentsOnOneEventAreNoCouple() {
        const auto birthMother = addPerson(u"Birth mother"_s);
        const auto adoptiveFather = addPerson(u"Adoptive father"_s);
        const auto adoptiveMother = addPerson(u"Adoptive mother"_s);
        const auto child = addPerson(u"Child"_s);
        addEventOf(
            u"Adoption"_s,
            child,
            {{birthMother, u"Mother"_s}, {adoptiveFather, u"AdoptiveParent"_s}, {adoptiveMother, u"AdoptiveParent"_s}}
        );

        // An adoption record naming the birth mother and the adoptive parents gives one couple.
        QCOMPARE(couples(), QStringList {key(adoptiveFather, adoptiveMother)});
        QCOMPARE(childrenOf(adoptiveFather, adoptiveMother), QList {child});
        QCOMPARE(childrenOf(birthMother), QList {child});
    }

    void testParentsOnDifferentEventsAreNoCouple() {
        const auto mother = addPerson(u"Mother"_s);
        const auto presumedFather = addPerson(u"Presumed father"_s);
        const auto otherMan = addPerson(u"Other man"_s);
        const auto child = addPerson(u"Child"_s);
        addEventOf(u"Birth"_s, child, {{mother, u"Mother"_s}, {presumedFather, u"Father"_s}});
        addEventOf(u"Recognition"_s, child, {{otherMan, u"RecognizedParent"_s}});

        QCOMPARE(couples(), QStringList {key(mother, presumedFather)});
        QCOMPARE(childrenOf(otherMan), QList {child});
    }

    void testOtherRolesAndEventsAreIgnored() {
        const auto child = addPerson(u"Jan"_s);
        const auto witness = addPerson(u"Karel"_s);
        const auto donor = addPerson(u"Donor"_s);
        const auto surrogate = addPerson(u"Surrogate"_s);
        addEventOf(
            u"Birth"_s,
            child,
            {{witness, u"Witness"_s}, {donor, u"GeneticDonor"_s}, {surrogate, u"SurrogateMother"_s}}
        );
        // Parent roles only count on child events, partner roles only on relationship events.
        addEventOf(u"Death"_s, child, {{witness, u"Father"_s}, {donor, u"Mother"_s}});
        addEventOf(u"Funeral"_s, witness, {{donor, u"Partner"_s}});

        QVERIFY(families().isEmpty());
        QVERIFY(rows(u"SELECT child_id FROM parentage"_s).isEmpty());
    }

    void testAParentWithSeveralRolesCountsOnce() {
        const auto father = addPerson(u"Pieter"_s);
        const auto mother = addPerson(u"Maria"_s);
        const auto child = addPerson(u"Jan"_s);
        // The recognition is added first, to show the role comes from the order of preference.
        addEventOf(u"Recognition"_s, child, {{father, u"RecognizedParent"_s}, {mother, u"Mother"_s}});
        addEventOf(u"Birth"_s, child, {{father, u"Father"_s}, {mother, u"Mother"_s}});
        addEventOf(u"Baptism"_s, child, {{father, u"Father"_s}, {mother, u"Mother"_s}});

        QCOMPARE(
            rows(u"SELECT parent_id || ' ' || role FROM parentage WHERE child_id = %1"_s.arg(child)),
            sorted({u"%1 Father"_s.arg(father), u"%1 Mother"_s.arg(mother)})
        );
        QCOMPARE(childrenOf(father, mother), QList {child});
        QCOMPARE(rows(u"SELECT child_id FROM family_children"_s).size(), 1);
    }

    // The queries of the repository.

    void testFindFamiliesOfPersonWithoutFamily() {
        const auto person = addPerson(u"Lone"_s, u"Wolf"_s, u"Unknown"_s);

        QVERIFY(FamilyRepository().findFamiliesOfPerson(person).isEmpty());
        QVERIFY(FamilyRepository().findRelationshipEventsOfPerson(person).isEmpty());
    }

    void testFindFamiliesOfPersonAsChild() {
        const auto father = addPerson(u"Pieter"_s, u"Peeters"_s, u"Male"_s);
        const auto mother = addPerson(u"Maria"_s, u"De Smet"_s, u"Female"_s);
        const auto sister = addPerson(u"Sophie"_s, u"Peeters"_s, u"Female"_s);
        const auto person = addPerson(u"Jan"_s, u"Peeters"_s, u"Male"_s);
        for (const auto& [child, year]: {std::pair {person, 1854}, std::pair {sister, 1851}}) {
            const auto birth = addEvent(u"Birth"_s, year);
            link(birth, child, u"Primary"_s);
            link(birth, father, u"Father"_s);
            link(birth, mother, u"Mother"_s);
        }

        const auto members = FamilyRepository().findFamiliesOfPerson(person);

        QCOMPARE(members.size(), 4);
        for (const auto& member: members) {
            QCOMPARE(member.family, FamilyKey::of(father, mother));
            QCOMPARE(member.personPosition, FamilyPosition::Child);
        }
        // Partners by ID, then the children by birth: the sister was born first.
        QCOMPARE(members[0].personId, father);
        QCOMPARE(members[0].position, FamilyPosition::Partner);
        QVERIFY(members[0].roleOfFirst.isEmpty());
        QCOMPARE(members[1].personId, mother);
        QCOMPARE(members[1].position, FamilyPosition::Partner);
        QCOMPARE(members[2].personId, sister);
        QCOMPARE(members[2].position, FamilyPosition::Child);
        QCOMPARE(members[3].personId, person);
        QCOMPARE(members[3].position, FamilyPosition::Child);
        QCOMPARE(members[3].roleOfFirst, u"Father"_s);
        QCOMPARE(members[3].roleOfSecond, u"Mother"_s);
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
        const auto secondMarriage = addEvent(u"Marriage"_s, 1895);
        link(secondMarriage, person, u"Primary"_s);
        link(secondMarriage, secondWife, u"Partner"_s);

        const auto firstMarriage = addEvent(u"Marriage"_s, 1880);
        link(firstMarriage, person, u"Primary"_s);
        link(firstMarriage, firstWife, u"Partner"_s);
        const auto childBirth = addEvent(u"Birth"_s, 1881);
        link(childBirth, child, u"Primary"_s);
        link(childBirth, person, u"Father"_s);
        link(childBirth, firstWife, u"Mother"_s);

        const auto birth = addEvent(u"Birth"_s, 1854);
        link(birth, person, u"Primary"_s);
        link(birth, father, u"Father"_s);

        const auto members = FamilyRepository().findFamiliesOfPerson(person);

        QList<FamilyKey> families;
        for (const auto& member: members) {
            if (families.isEmpty() || families.last() != member.family) {
                families.append(member.family);
            }
        }
        QCOMPARE(
            families,
            (QList {FamilyKey::of(father), FamilyKey::of(person, firstWife), FamilyKey::of(person, secondWife)})
        );

        QCOMPARE(members.size(), 2 + 3 + 2);
        QCOMPARE(members[2].family, FamilyKey::of(person, firstWife));
        QCOMPARE(members[2].personPosition, FamilyPosition::Partner);
        QCOMPARE(members.last().personId, std::max(person, secondWife));
    }

    void testFindFamiliesOfPersonVitals() {
        const auto gent = addLocation(u"Gent"_s);
        const auto lochristi = addLocation(u"Lochristi"_s);
        const auto person = addPerson(u"Jan"_s, u"Peeters"_s, u"Male"_s);
        const auto wife = addPerson(u"Anna"_s, u"Claeys"_s, u"Female"_s);
        const auto marriage = addEvent(u"Marriage"_s, 1880, gent);
        link(marriage, person, u"Primary"_s);
        link(marriage, wife, u"Partner"_s);

        // The wife only has a baptism, which then counts as her birth.
        link(addEvent(u"Baptism"_s, 1858, lochristi), wife, u"Primary"_s);
        link(addEvent(u"Death"_s, 1930, gent), wife, u"Primary"_s);

        const auto members = FamilyRepository().findFamiliesOfPerson(person);

        QCOMPARE(members.size(), 2);
        const auto& wifeRow = members[0].personId == wife ? members[0] : members[1];
        QCOMPARE(wifeRow.bornPlace, u"Lochristi"_s);
        QVERIFY(wifeRow.bornDate.earliest() == QDate(1858, 1, 1));
        QCOMPARE(wifeRow.diedPlace, u"Gent"_s);
        QVERIFY(wifeRow.diedDate.earliest() == QDate(1930, 1, 1));
    }

    void testFindRelationshipEventsOfPerson() {
        const auto gent = addLocation(u"Gent"_s);
        const auto person = addPerson(u"Jan"_s, u"Peeters"_s, u"Male"_s);
        const auto wife = addPerson(u"Anna"_s, u"Claeys"_s, u"Female"_s);
        const auto father = addPerson(u"Pieter"_s, u"Peeters"_s, u"Male"_s);
        const auto mother = addPerson(u"Maria"_s, u"De Smet"_s, u"Female"_s);
        const auto stepmother = addPerson(u"Els"_s, u"Maes"_s, u"Female"_s);
        const auto birth = addEvent(u"Birth"_s, 1854);
        link(birth, person, u"Primary"_s);
        link(birth, father, u"Father"_s);
        link(birth, mother, u"Mother"_s);
        // Added out of order, to show the order comes from the dates.
        const auto divorce = addEvent(u"Divorce"_s, 1890);
        link(divorce, person, u"Primary"_s);
        link(divorce, wife, u"Partner"_s);
        const auto marriage = addEvent(u"Marriage"_s, 1880, gent);
        link(marriage, wife, u"Primary"_s);
        link(marriage, person, u"Partner"_s);
        const auto parentsMarriage = addEvent(u"Marriage"_s, 1850);
        link(parentsMarriage, father, u"Primary"_s);
        link(parentsMarriage, mother, u"Partner"_s);
        // Not a family of the person: the father remarried.
        const auto otherMarriage = addEvent(u"Marriage"_s, 1870);
        link(otherMarriage, father, u"Primary"_s);
        link(otherMarriage, stepmother, u"Partner"_s);

        const auto events = FamilyRepository().findRelationshipEventsOfPerson(person);

        QCOMPARE(events.size(), 3);
        QCOMPARE(events[0].eventId, parentsMarriage);
        QCOMPARE(events[0].family, FamilyKey::of(father, mother));
        QCOMPARE(events[1].eventId, marriage);
        QCOMPARE(events[1].family, FamilyKey::of(person, wife));
        QCOMPARE(events[1].type, u"Marriage"_s);
        QCOMPARE(events[1].place, u"Gent"_s);
        QVERIFY(events[1].date.earliest() == QDate(1880, 1, 1));
        QCOMPARE(events[2].eventId, divorce);
        QCOMPARE(events[2].family, FamilyKey::of(person, wife));
    }

    void testFindRelationshipEventsOfPersonCountsSourcesAndNote() {
        const auto person = addPerson(u"Jan"_s, u"Peeters"_s, u"Male"_s);
        const auto wife = addPerson(u"Anna"_s, u"Claeys"_s, u"Female"_s);
        const auto marriage = addEventOf(u"Marriage"_s, person, {{wife, u"Partner"_s}});
        const auto divorce = addEventOf(u"Divorce"_s, person, {{wife, u"Partner"_s}});
        insertQuery(u"UPDATE events SET note = 'Witnesses were brothers' WHERE id = %1"_s.arg(marriage));
        for (const auto& title: {u"Marriage record"_s, u"Population register"_s}) {
            const auto source =
                insertQuery(u"INSERT INTO sources (title, type) VALUES ('%1', 'Document')"_s.arg(title));
            insertQuery(u"INSERT INTO citations (source_id, event_id) VALUES (%1, %2)"_s.arg(source).arg(marriage));
        }

        const auto events = FamilyRepository().findRelationshipEventsOfPerson(person);

        QCOMPARE(events.size(), 2);
        const auto& married = events[0].eventId == marriage ? events[0] : events[1];
        const auto& divorced = events[0].eventId == divorce ? events[0] : events[1];
        QCOMPARE(married.sourceCount, 2);
        QVERIFY(married.hasNote);
        QCOMPARE(divorced.sourceCount, 0);
        QVERIFY(!divorced.hasNote);
    }

    void testFindChildLinks() {
        const auto father = addPerson(u"Pieter"_s, u"Peeters"_s, u"Male"_s);
        const auto mother = addPerson(u"Maria"_s, u"De Smet"_s, u"Female"_s);
        const auto other = addPerson(u"Els"_s, u"Maes"_s, u"Female"_s);
        const auto child = addPerson(u"Jan"_s, u"Peeters"_s, u"Male"_s);
        const auto birth = addEvent(u"Birth"_s, 1854);
        link(birth, child, u"Primary"_s);
        link(birth, father, u"Father"_s);
        link(birth, mother, u"Mother"_s);
        const auto baptism = addEvent(u"Baptism"_s, 1855);
        link(baptism, child, u"Primary"_s);
        link(baptism, father, u"Father"_s);
        // Not a parent of this family, and not a child event.
        const auto adoption = addEventOf(u"Adoption"_s, child, {{other, u"AdoptiveParent"_s}});
        const auto residence = addEventOf(u"Residence"_s, child, {{father, u"Father"_s}});
        Q_UNUSED(adoption);
        Q_UNUSED(residence);

        const auto links = FamilyRepository().findChildLinks(child, FamilyKey::of(father, mother));

        QCOMPARE(links.size(), 3);
        QCOMPARE(links[0].eventId, birth);
        QCOMPARE(links[0].eventType, u"Birth"_s);
        QCOMPARE(links[2].eventId, baptism);
        QCOMPARE(links[2].parentId, father);
        QCOMPARE(links[2].role, u"Father"_s);
        QSqlQuery query;
        VERIFY_OR_THROW2(
            query.exec(
                u"SELECT id FROM event_relations WHERE event_id = %1 AND person_id = %2"_s.arg(baptism).arg(child)
            ),
            query
        );
        QVERIFY(query.next());
        QCOMPARE(links[2].childRelationId, query.value(0).toLongLong());

        const auto single = FamilyRepository().findChildLinks(child, FamilyKey::of(other));
        QCOMPARE(single.size(), 1);
        QCOMPARE(single[0].eventType, u"Adoption"_s);
        QCOMPARE(single[0].role, u"AdoptiveParent"_s);
    }

    void testFindHalfSiblingsOfPerson() {
        const auto father = addPerson(u"Pieter"_s, u"Peeters"_s, u"Male"_s);
        const auto mother = addPerson(u"Maria"_s, u"De Smet"_s, u"Female"_s);
        const auto person = addPerson(u"Jan"_s, u"Peeters"_s, u"Male"_s);
        const auto sister = addPerson(u"Sophie"_s, u"Peeters"_s, u"Female"_s);
        for (const auto child: {person, sister}) {
            const auto birth = addEvent(u"Birth"_s);
            link(birth, child, u"Primary"_s);
            link(birth, father, u"Father"_s);
            link(birth, mother, u"Mother"_s);
        }

        // The father remarried and had two more children; the mother had a child before.
        const auto stepmother = addPerson(u"Els"_s, u"Maes"_s, u"Female"_s);
        QList<IntegerPrimaryKey> fathersChildren;
        for (const auto& [name, year]: {std::pair {u"Karel"_s, 1873}, std::pair {u"Anna"_s, 1871}}) {
            const auto child = addPerson(name, u"Peeters"_s, u"Unknown"_s);
            const auto birth = addEvent(u"Birth"_s, year);
            link(birth, child, u"Primary"_s);
            link(birth, father, u"Father"_s);
            link(birth, stepmother, u"Mother"_s);
            fathersChildren.append(child);
        }
        const auto mothersChild = addPerson(u"Rosa"_s, u"De Smet"_s, u"Female"_s);
        const auto mothersBirth = addEvent(u"Birth"_s, 1849);
        link(mothersBirth, mothersChild, u"Primary"_s);
        link(mothersBirth, mother, u"Mother"_s);

        const auto halfSiblings = FamilyRepository().findHalfSiblingsOfPerson(person);

        // Grouped by the shared parent (father first, by ID), then by birth: Anna (1871) before Karel (1873).
        QCOMPARE(halfSiblings.size(), 3);
        for (const auto& halfSibling: halfSiblings) {
            QCOMPARE(halfSibling.parentsFamily, FamilyKey::of(father, mother));
        }
        QCOMPARE(halfSiblings[0].member.personId, fathersChildren[1]);
        QCOMPARE(halfSiblings[0].sharedParentId, father);
        QCOMPARE(halfSiblings[0].member.family, FamilyKey::of(father, stepmother));
        QCOMPARE(halfSiblings[0].member.givenNames, u"Anna"_s);
        QCOMPARE(halfSiblings[1].member.personId, fathersChildren[0]);
        QCOMPARE(halfSiblings[2].member.personId, mothersChild);
        QCOMPARE(halfSiblings[2].sharedParentId, mother);
        QCOMPARE(halfSiblings[2].member.family, FamilyKey::of(mother));
    }

    void testFindHalfSiblingsOfPersonInASingleParentFamily() {
        const auto father = addPerson(u"Pieter"_s, u"Peeters"_s, u"Male"_s);
        const auto mother = addPerson(u"Maria"_s, u"De Smet"_s, u"Female"_s);
        const auto jan = addPerson(u"Jan"_s, u"Peeters"_s, u"Male"_s);
        const auto rosalie = addPerson(u"Rosalie"_s, u"Peeters"_s, u"Female"_s);
        const auto leonie = addPerson(u"Leonie"_s, u"Peeters"_s, u"Female"_s);
        addEventOf(u"Birth"_s, jan, {{father, u"Father"_s}, {mother, u"Mother"_s}});
        addEventOf(u"Birth"_s, rosalie, {{father, u"Father"_s}});
        addEventOf(u"Birth"_s, leonie, {{father, u"Father"_s}});

        // Rosalie and Leonie are together in the single-parent family of the father; Jan is in another family.
        const auto halfSiblings = FamilyRepository().findHalfSiblingsOfPerson(rosalie);

        QCOMPARE(halfSiblings.size(), 1);
        QCOMPARE(halfSiblings[0].parentsFamily, FamilyKey::of(father));
        QCOMPARE(halfSiblings[0].sharedParentId, father);
        QCOMPARE(halfSiblings[0].member.personId, jan);
        QCOMPARE(halfSiblings[0].member.family, FamilyKey::of(father, mother));
    }

    void testFindHalfSiblingsOfPersonLeavesOutFullSiblings() {
        const auto a = addPerson(u"A"_s);
        const auto c = addPerson(u"C"_s);
        const auto e = addPerson(u"E"_s);
        const auto b = addPerson(u"B"_s);
        const auto f = addPerson(u"F"_s);
        addEventOf(u"Birth"_s, b, {{a, u"Mother"_s}, {c, u"Father"_s}});
        addEventOf(u"Adoption"_s, b, {{e, u"AdoptiveParent"_s}});
        addEventOf(u"Birth"_s, f, {{a, u"Mother"_s}, {e, u"Father"_s}});

        // B is in both families of A. For F, B is a sibling in the family of A and E, not a half-sibling as well.
        QVERIFY(FamilyRepository().findHalfSiblingsOfPerson(f).isEmpty());

        // For B, F is a half-sibling in the card of A and C, and a sibling in the card of A and E.
        const auto halfSiblings = FamilyRepository().findHalfSiblingsOfPerson(b);
        QCOMPARE(halfSiblings.size(), 1);
        QCOMPARE(halfSiblings[0].parentsFamily, FamilyKey::of(a, c));
        QCOMPARE(halfSiblings[0].sharedParentId, a);
        QCOMPARE(halfSiblings[0].member.personId, f);
    }

    void testFindHalfSiblingsOfPersonWithoutParents() {
        const auto person = addPerson(u"Lone"_s, u"Wolf"_s, u"Unknown"_s);

        QVERIFY(FamilyRepository().findHalfSiblingsOfPerson(person).isEmpty());
    }

    void testFamilyKeyAsText() {
        QCOMPARE(FamilyKey::of(8, 7).toString(), u"7+8"_s);
        QCOMPARE(FamilyKey::of(7).toString(), u"7"_s);
        QCOMPARE(FamilyKey::fromString(u"7+8"_s), std::optional(FamilyKey::of(7, 8)));
        QCOMPARE(FamilyKey::fromString(u"7"_s), std::optional(FamilyKey::of(7)));
        QVERIFY(!FamilyKey::fromString(u"seven"_s).has_value());
        QVERIFY(!FamilyKey::fromString(u"7+8+9"_s).has_value());
        QVERIFY(FamilyKey::of(7, 8).contains(8));
        QVERIFY(!FamilyKey::of(7).contains(8));
    }
};

QTEST_MAIN(TestFamilyRepository)

#include "family_repository_test.moc"
