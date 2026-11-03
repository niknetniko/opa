/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// ReSharper disable CppMemberFunctionMayBeStatic
// ReSharper disable CppMemberFunctionMayBeConst
// ReSharper disable CppDFAUnreachableFunctionCall
#include "ui/person/detail/person_family_tab_members_model.h"

#include "database/database.h"
#include "database/schema.h"
#include "test_utils.h"

#include <QAbstractItemModelTester>
#include <QSqlDatabase>
#include <QSqlDriver>
#include <QSqlQuery>
#include <QTest>

using namespace Qt::Literals::StringLiterals;

class TestPersonFamilyTabMembersModel : public QObject {
    Q_OBJECT

    IntegerPrimaryKey addPerson(const QString& firstName, const QString& lastName, const QString& sex) {
        QSqlQuery query;
        auto personId = insertQuery(u"INSERT INTO people (root, sex) VALUES (true, '%1')"_s.arg(sex));
        VERIFY_OR_THROW2(
            query.exec(u"INSERT INTO names (person_id, sort, given_names, surname) VALUES (%1, 1, '%2', '%3')"_s
                           .arg(personId)
                           .arg(firstName, lastName)),
            query
        );
        return personId;
    }

    void addParentAndChild() {
        QSqlQuery query;

        // Add two people.
        auto fatherId = addPerson(u"Bob"_s, u"Bober"_s, u"Male"_s);
        auto motherId = addPerson(u"Alice"_s, u"English"_s, u"Female"_s);

        // Marry them.
        auto marriageEvent = insertQuery(u"INSERT INTO events (type) VALUES ('Marriage')"_s);
        QVERIFY(query.exec(u"INSERT INTO event_relations (event_id, person_id, role) VALUES (%1, %2, 'Primary')"_s
                               .arg(marriageEvent)
                               .arg(fatherId)));
        QVERIFY(query.exec(u"INSERT INTO event_relations (event_id, person_id, role) VALUES (%1, %2, 'Partner')"_s
                               .arg(marriageEvent)
                               .arg(motherId)));

        // Add a child.
        auto childId = addPerson(u"Child"_s, u"Bober"_s, u"Female"_s);
        auto birthEvent = insertQuery(u"INSERT INTO events (type) VALUES ('Birth')"_s);

        qDebug() << "Father has ID" << fatherId;

        // Link the child.
        QVERIFY(query.exec(u"INSERT INTO event_relations (event_id, person_id, role) VALUES (%1, %2, 'Primary')"_s
                               .arg(birthEvent)
                               .arg(childId)));
        QVERIFY(query.exec(u"INSERT INTO event_relations (event_id, person_id, role) VALUES (%1, %2, 'Father')"_s
                               .arg(birthEvent)
                               .arg(fatherId)));
        QVERIFY(query.exec(u"INSERT INTO event_relations (event_id, person_id, role) VALUES (%1, %2, 'Mother')"_s
                               .arg(birthEvent)
                               .arg(motherId)));

        // Create a family and link both events to it.
        auto familyId = insertQuery(u"INSERT INTO families DEFAULT VALUES"_s);
        QVERIFY(query.exec(
            u"UPDATE events SET family_id = %1 WHERE id IN (%2, %3)"_s.arg(familyId).arg(marriageEvent).arg(birthEvent)
        ));
    }

    void addBastardChild() {
        QSqlQuery query;
        // Add a child with only one known parent.
        auto bastardChildId = addPerson(u"Bastard"_s, u"Bober"_s, u"Female"_s);
        auto birthEvent = insertQuery(u"INSERT INTO events (type) VALUES ('Birth')"_s);
        // Link the child to person 1 as sole parent.
        QVERIFY(query.exec(u"INSERT INTO event_relations (event_id, person_id, role) VALUES (%1, %2, 'Father')"_s
                               .arg(birthEvent)
                               .arg(1)));
        QVERIFY(query.exec(u"INSERT INTO event_relations (event_id, person_id, role) VALUES (%1, %2, 'Primary')"_s
                               .arg(birthEvent)
                               .arg(bastardChildId)));
        // Assign to a single-parent family (no marriage event), so PersonFamilyTabMembersModel
        // groups this child under BASTARD_PARENT_KEY.
        auto familyId = insertQuery(u"INSERT INTO families DEFAULT VALUES"_s);
        QVERIFY(query.exec(u"UPDATE events SET family_id = %1 WHERE id = %2"_s.arg(familyId).arg(birthEvent)));
    }

private Q_SLOTS:
    void init() {
        QVERIFY(QSqlDatabase::isDriverAvailable(u"QSQLITE"_s));

        openDatabase(u":memory:"_s, false);
        addParentAndChild();
    }

    void cleanup() {
        auto db = QSqlDatabase::database();
        db.close();
    }

    void testDefaultCaseBasics() {
        PersonFamilyTabMembersModel model(1);
        QCOMPARE(model.rowCount(), 1);

        auto firstParentIndex = model.index(0, PersonFamilyTabMembersModel::PERSON_ID);
        QCOMPARE(firstParentIndex.data(), 2);

        // Only the first column has parents.
        QCOMPARE(model.rowCount(model.index(0, 3)), 0);
        QCOMPARE(model.rowCount(model.index(0, 0)), 1);
    }

    void testDefaultCaseWithModelTester() {
        PersonFamilyTabMembersModel model(1);
        new QAbstractItemModelTester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
    }

    void testBastardCaseBasics() {
        addBastardChild();

        PersonFamilyTabMembersModel model(1);
        QCOMPARE(model.rowCount(), 2);

        // The ID of the first parent.
        QCOMPARE(model.index(0, PersonFamilyTabMembersModel::PERSON_ID).data(), 2);
        // The group of children without a partner row has no item, so no data outside the first column.
        QCOMPARE(model.index(1, PersonFamilyTabMembersModel::PERSON_ID).data(), QVariant());
        QVERIFY(!model.itemAt(model.index(1, 0)));

        QCOMPARE(model.rowCount(model.index(0, 0)), 1);
        QCOMPARE(model.rowCount(model.index(1, 0)), 1);
    }

    void testBastardCaseWithModelTester() {
        addBastardChild();
        PersonFamilyTabMembersModel model(1);
        new QAbstractItemModelTester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
    }

    void testIdentifierIsEventAndPerson() {
        addBastardChild();
        PersonFamilyTabMembersModel model(1);

        const auto partner = model.index(0, 0);
        const auto child = model.index(0, 0, partner);
        for (const auto& index: {partner, child}) {
            const auto eventId = index.siblingAtColumn(PersonFamilyTabMembersModel::EVENT_ID).data().toLongLong();
            const auto personId = index.siblingAtColumn(PersonFamilyTabMembersModel::PERSON_ID).data().toLongLong();
            QCOMPARE(index.data(IDENTIFIER_ROLE).toString(), u"i:%1:%2"_s.arg(eventId).arg(personId));
        }
    }

    void testBastardGroupHasIdentifier() {
        addBastardChild();
        PersonFamilyTabMembersModel model(1);
        QCOMPARE(model.index(1, 0).data(IDENTIFIER_ROLE).toString(), u"g:bastards"_s);
    }

    void testIdentifiersAreUnique() {
        addBastardChild();
        PersonFamilyTabMembersModel model(1);

        const auto identifiers = collectFirstColumnData(model, IDENTIFIER_ROLE);
        QCOMPARE(identifiers.size(), 4);
        QVERIFY(!identifiers.contains(QString()));
        QCOMPARE(QSet(identifiers.begin(), identifiers.end()).size(), identifiers.size());
    }
};

QTEST_MAIN(TestPersonFamilyTabMembersModel)

#include "person_family_tab_members_model_test.moc"
