/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// ReSharper disable CppMemberFunctionMayBeStatic
// ReSharper disable CppMemberFunctionMayBeConst
// ReSharper disable CppDFAUnreachableFunctionCall
#include "database/database.h"
#include "database/family/family_repository.h"
#include "test_utils.h"

#include <QSqlDatabase>
#include <QTest>

using namespace Qt::Literals::StringLiterals;

class TestFamilyOverview : public QObject {
    Q_OBJECT

    static QList<FamilyOverviewRow> rowsOf(const QList<FamilyOverviewRow>& rows, const FamilyKey& family) {
        QList<FamilyOverviewRow> result;
        for (const auto& row: rows) {
            if (row.family == family) {
                result.append(row);
            }
        }
        return result;
    }

    static IntegerPrimaryKey addPerson() {
        return insertQuery(u"INSERT INTO people (root, sex) VALUES (false, 'Unknown')"_s);
    }

    static IntegerPrimaryKey addEvent(const QString& type) {
        return insertQuery(u"INSERT INTO events (type) VALUES ('%1')"_s.arg(type));
    }

    static void link(const IntegerPrimaryKey event, const IntegerPrimaryKey person, const QString& role) {
        insertQuery(u"INSERT INTO event_relations (event_id, person_id, role) VALUES (%1, %2, '%3')"_s.arg(event)
                        .arg(person)
                        .arg(role));
    }

private Q_SLOTS:
    void init() {
        QVERIFY(QSqlDatabase::isDriverAvailable(u"QSQLITE"_s));
        openDatabase(u":memory:"_s, true);
    }

    void cleanup() {
        QSqlDatabase::database().close();
    }

    void testReturnsRowsForAllFamilies() {
        // The seed has three couples (each married, with children) and one father whose two children have no known
        // mother.
        const auto rows = FamilyRepository().findAllFamiliesOverview();

        QStringList families;
        for (const auto& row: rows) {
            if (!families.contains(row.family.toString())) {
                families.append(row.family.toString());
            }
        }
        QCOMPARE(families, (QStringList {u"3+4"_s, u"5+6"_s, u"7+8"_s, u"9"_s}));
    }

    void testPartnersOfACouple() {
        const auto rows = rowsOf(FamilyRepository().findAllFamiliesOverview(), FamilyKey::of(3, 4));

        // Michael Doe (person 3) and Emily Smith (person 4), on every row of the family.
        QVERIFY(!rows.isEmpty());
        for (const auto& row: rows) {
            QCOMPARE(row.first.id, 3);
            QCOMPARE(row.first.givenNames, u"Michael"_s);
            QCOMPARE(row.first.surname, u"Doe"_s);
            QCOMPARE(row.first.sex, u"Male"_s);
            QVERIFY(row.second.has_value());
            QCOMPARE(row.second->id, 4);
            QCOMPARE(row.second->surname, u"Smith"_s);
        }
    }

    void testPartnerOfASingleParentFamily() {
        const auto rows = rowsOf(FamilyRepository().findAllFamiliesOverview(), FamilyKey::of(9));

        // Ebenezer (person 9) is the father of Elizabeth and George; their mother is not known.
        QCOMPARE(rows.size(), 2);
        for (const auto& row: rows) {
            QCOMPARE(row.first.id, 9);
            QVERIFY(!row.second.has_value());
            QCOMPARE(row.position, FamilyPosition::Child);
            QCOMPARE(row.roleOfFirst, u"Father"_s);
            QVERIFY(row.roleOfSecond.isEmpty());
        }
    }

    void testPartnersOnTheRelationshipEventThenChildrenWithTheirBirth() {
        const auto rows = rowsOf(FamilyRepository().findAllFamiliesOverview(), FamilyKey::of(3, 4));

        // The marriage of Michael and Emily (event 3), then the births of John and Jane.
        QCOMPARE(rows.size(), 4);
        for (const auto& row: {rows[0], rows[1]}) {
            QCOMPARE(row.position, FamilyPosition::Partner);
            QCOMPARE(row.eventType, u"Marriage"_s);
            QCOMPARE(row.eventId, std::optional<IntegerPrimaryKey>(3));
        }
        QCOMPARE(QSet({rows[0].personId, rows[1].personId}), QSet<IntegerPrimaryKey>({3, 4}));
        for (const auto& row: {rows[2], rows[3]}) {
            QCOMPARE(row.position, FamilyPosition::Child);
            QCOMPARE(row.eventType, u"Birth"_s);
            QVERIFY(row.eventId.has_value());
            QCOMPARE(row.roleOfFirst, u"Father"_s);
            QCOMPARE(row.roleOfSecond, u"Mother"_s);
        }
        QCOMPARE(QSet({rows[2].personId, rows[3].personId}), QSet<IntegerPrimaryKey>({1, 2}));
        QCOMPARE(rows[2].surname, u"Doe"_s);
    }

    void testOtherEventsNotReturned() {
        // The seed has deaths as well.
        for (const auto& row: FamilyRepository().findAllFamiliesOverview()) {
            QVERIFY(row.eventType == u"Birth"_s || row.eventType == u"Marriage"_s);
            QVERIFY(row.personId > 0);
        }
    }

    void testChildWithoutBirthHasNoEvent() {
        QSqlDatabase::database().close();
        openDatabase(u":memory:"_s, false);
        const auto parent = addPerson();
        const auto child = addPerson();
        const auto adoption = addEvent(u"Adoption"_s);
        link(adoption, child, u"Primary"_s);
        link(adoption, parent, u"AdoptiveParent"_s);

        const auto rows = FamilyRepository().findAllFamiliesOverview();

        QCOMPARE(rows.size(), 1);
        QCOMPARE(rows[0].family, FamilyKey::of(parent));
        QCOMPARE(rows[0].personId, child);
        QCOMPARE(rows[0].roleOfFirst, u"AdoptiveParent"_s);
        QVERIFY(!rows[0].eventId.has_value());
        QVERIFY(rows[0].eventType.isEmpty());
    }

    void testChildOfTwoFamiliesHasARowInBoth() {
        QSqlDatabase::database().close();
        openDatabase(u":memory:"_s, false);
        const auto mother = addPerson();
        const auto father = addPerson();
        const auto adopter = addPerson();
        const auto child = addPerson();
        const auto birth = addEvent(u"Birth"_s);
        link(birth, child, u"Primary"_s);
        link(birth, mother, u"Mother"_s);
        link(birth, father, u"Father"_s);
        const auto marriage = addEvent(u"Marriage"_s);
        link(marriage, mother, u"Primary"_s);
        link(marriage, adopter, u"Partner"_s);
        const auto adoption = addEvent(u"Adoption"_s);
        link(adoption, child, u"Primary"_s);
        link(adoption, adopter, u"AdoptiveParent"_s);

        const auto rows = FamilyRepository().findAllFamiliesOverview();

        const auto byBirth = rowsOf(rows, FamilyKey::of(mother, father));
        QCOMPARE(byBirth.size(), 1);
        QCOMPARE(byBirth[0].personId, child);
        const auto byAdoption = rowsOf(rows, FamilyKey::of(mother, adopter));
        QCOMPARE(byAdoption.size(), 3);
        QCOMPARE(byAdoption[2].personId, child);
        QCOMPARE(byAdoption[2].roleOfFirst, u"Mother"_s);
        QCOMPARE(byAdoption[2].roleOfSecond, u"AdoptiveParent"_s);
        QCOMPARE(byAdoption[2].eventId, std::optional(birth));
    }

    void testEmptyDatabaseReturnsNoRows() {
        QSqlDatabase::database().close();
        openDatabase(u":memory:"_s, false);

        FamilyRepository repo;
        auto rows = repo.findAllFamiliesOverview();
        QVERIFY(rows.isEmpty());
    }
};

QTEST_MAIN(TestFamilyOverview)

#include "family_overview_test.moc"
