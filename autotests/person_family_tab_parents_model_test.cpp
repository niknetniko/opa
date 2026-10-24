/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// ReSharper disable CppMemberFunctionMayBeStatic
// ReSharper disable CppMemberFunctionMayBeConst
#include "ui/person/detail/person_family_tab_parents_model.h"

#include "database/database.h"
#include "test_utils.h"

#include <QAbstractItemModelTester>
#include <QSqlDatabase>
#include <QSqlDriver>
#include <QSqlQuery>
#include <QTest>

using namespace Qt::Literals::StringLiterals;

class TestPersonFamilyTabParentsModel : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void init() {
        QVERIFY(QSqlDatabase::isDriverAvailable(u"QSQLITE"_s));

        openDatabase(u":memory:"_s, true);

        QSqlQuery query;
        QVERIFY(query.exec(u"SELECT COUNT(*) FROM people"_s));
        QVERIFY(query.next());
        QCOMPARE(query.value(0).toInt(), 9);
    }

    void cleanup() {
        auto db = QSqlDatabase::database();
        db.close();
    }

    void testRootHasParents() {
        PersonFamilyTabParentsModel model {1};

        QCOMPARE(model.rowCount(), 2);

        QCOMPARE(model.index(0, PersonFamilyTabParentsModel::PERSON_ID).data(), 3);
        QCOMPARE(model.index(0, PersonFamilyTabParentsModel::ROLE).data(), u"Father"_s);

        QCOMPARE(model.index(1, PersonFamilyTabParentsModel::PERSON_ID).data(), 4);
        QCOMPARE(model.index(1, PersonFamilyTabParentsModel::ROLE).data(), u"Mother"_s);
    }

    void testSiblingHasSameParents() {
        PersonFamilyTabParentsModel model {2};

        QCOMPARE(model.rowCount(), 2);

        QCOMPARE(model.index(0, PersonFamilyTabParentsModel::PERSON_ID).data(), 3);
        QCOMPARE(model.index(0, PersonFamilyTabParentsModel::ROLE).data(), u"Father"_s);

        QCOMPARE(model.index(1, PersonFamilyTabParentsModel::PERSON_ID).data(), 4);
        QCOMPARE(model.index(1, PersonFamilyTabParentsModel::ROLE).data(), u"Mother"_s);
    }

    void testParentHasParents() {
        PersonFamilyTabParentsModel model {3};

        QCOMPARE(model.rowCount(), 2);

        QCOMPARE(model.index(0, PersonFamilyTabParentsModel::PERSON_ID).data(), 5);
        QCOMPARE(model.index(0, PersonFamilyTabParentsModel::ROLE).data(), u"Father"_s);

        QCOMPARE(model.index(1, PersonFamilyTabParentsModel::PERSON_ID).data(), 6);
        QCOMPARE(model.index(1, PersonFamilyTabParentsModel::ROLE).data(), u"Mother"_s);
    }

    void testGrandParentsHaveParents() {
        PersonFamilyTabParentsModel model {6};

        QCOMPARE(model.rowCount(), 1);

        QCOMPARE(model.index(0, PersonFamilyTabParentsModel::PERSON_ID).data(), 9);
        QCOMPARE(model.index(0, PersonFamilyTabParentsModel::ROLE).data(), u"Father"_s);
    }
};

QTEST_MAIN(TestPersonFamilyTabParentsModel)

#include "person_family_tab_parents_model_test.moc"
