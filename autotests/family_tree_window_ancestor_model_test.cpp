/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// ReSharper disable CppMemberFunctionMayBeStatic
// ReSharper disable CppMemberFunctionMayBeConst
#include "ui/family/family_tree_window_ancestor_model.h"

#include "database/database.h"
#include "database/name/names.h"
#include "test_utils.h"

#include <QAbstractItemModelTester>
#include <QSqlDatabase>
#include <QSqlDriver>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QTest>

using namespace Qt::Literals::StringLiterals;

class TestFamilyTreeWindowAncestorModel : public QObject {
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

    void testRootPersonGetsAllAncestors() {
        FamilyTreeWindowAncestorModel model {1};

        QCOMPARE(model.rowCount(), 8);

        QCOMPARE(model.index(0, FamilyTreeWindowAncestorModel::CHILD_ID).data(), 1);
        QCOMPARE(model.index(0, FamilyTreeWindowAncestorModel::FATHER_ID).data(), 3);
        QCOMPARE(model.index(0, FamilyTreeWindowAncestorModel::MOTHER_ID).data(), 4);

        QCOMPARE(model.index(1, FamilyTreeWindowAncestorModel::CHILD_ID).data(), 3);
        QCOMPARE(model.index(1, FamilyTreeWindowAncestorModel::FATHER_ID).data(), 5);
        QCOMPARE(model.index(1, FamilyTreeWindowAncestorModel::MOTHER_ID).data(), 6);

        QCOMPARE(model.index(2, FamilyTreeWindowAncestorModel::CHILD_ID).data(), 4);
        QCOMPARE(model.index(2, FamilyTreeWindowAncestorModel::FATHER_ID).data(), 7);
        QCOMPARE(model.index(2, FamilyTreeWindowAncestorModel::MOTHER_ID).data(), 8);

        QCOMPARE(model.index(3, FamilyTreeWindowAncestorModel::CHILD_ID).data(), 5);
        QVERIFY(model.index(3, FamilyTreeWindowAncestorModel::FATHER_ID).data().isNull());
        QVERIFY(model.index(3, FamilyTreeWindowAncestorModel::MOTHER_ID).data().isNull());

        QCOMPARE(model.index(4, FamilyTreeWindowAncestorModel::CHILD_ID).data(), 6);
        QCOMPARE(model.index(4, FamilyTreeWindowAncestorModel::FATHER_ID).data(), 9);
        QVERIFY(model.index(4, FamilyTreeWindowAncestorModel::MOTHER_ID).data().isNull());

        QCOMPARE(model.index(5, FamilyTreeWindowAncestorModel::CHILD_ID).data(), 7);
        QCOMPARE(model.index(5, FamilyTreeWindowAncestorModel::FATHER_ID).data(), 9);
        QVERIFY(model.index(5, FamilyTreeWindowAncestorModel::MOTHER_ID).data().isNull());

        QCOMPARE(model.index(6, FamilyTreeWindowAncestorModel::CHILD_ID).data(), 8);
        QVERIFY(model.index(6, FamilyTreeWindowAncestorModel::FATHER_ID).data().isNull());
        QVERIFY(model.index(6, FamilyTreeWindowAncestorModel::MOTHER_ID).data().isNull());

        QCOMPARE(model.index(7, FamilyTreeWindowAncestorModel::CHILD_ID).data(), 9);
        QVERIFY(model.index(7, FamilyTreeWindowAncestorModel::FATHER_ID).data().isNull());
        QVERIFY(model.index(7, FamilyTreeWindowAncestorModel::MOTHER_ID).data().isNull());
    }

    void testSiblingGetsAllAncestors() {
        FamilyTreeWindowAncestorModel model {2};

        QCOMPARE(model.rowCount(), 8);

        QCOMPARE(model.index(0, FamilyTreeWindowAncestorModel::CHILD_ID).data(), 2);
        QCOMPARE(model.index(0, FamilyTreeWindowAncestorModel::FATHER_ID).data(), 3);
        QCOMPARE(model.index(0, FamilyTreeWindowAncestorModel::MOTHER_ID).data(), 4);

        QCOMPARE(model.index(1, FamilyTreeWindowAncestorModel::CHILD_ID).data(), 3);
        QCOMPARE(model.index(1, FamilyTreeWindowAncestorModel::FATHER_ID).data(), 5);
        QCOMPARE(model.index(1, FamilyTreeWindowAncestorModel::MOTHER_ID).data(), 6);

        QCOMPARE(model.index(2, FamilyTreeWindowAncestorModel::CHILD_ID).data(), 4);
        QCOMPARE(model.index(2, FamilyTreeWindowAncestorModel::FATHER_ID).data(), 7);
        QCOMPARE(model.index(2, FamilyTreeWindowAncestorModel::MOTHER_ID).data(), 8);

        QCOMPARE(model.index(3, FamilyTreeWindowAncestorModel::CHILD_ID).data(), 5);
        QVERIFY(model.index(3, FamilyTreeWindowAncestorModel::FATHER_ID).data().isNull());
        QVERIFY(model.index(3, FamilyTreeWindowAncestorModel::MOTHER_ID).data().isNull());

        QCOMPARE(model.index(4, FamilyTreeWindowAncestorModel::CHILD_ID).data(), 6);
        QCOMPARE(model.index(4, FamilyTreeWindowAncestorModel::FATHER_ID).data(), 9);
        QVERIFY(model.index(4, FamilyTreeWindowAncestorModel::MOTHER_ID).data().isNull());

        QCOMPARE(model.index(5, FamilyTreeWindowAncestorModel::CHILD_ID).data(), 7);
        QCOMPARE(model.index(5, FamilyTreeWindowAncestorModel::FATHER_ID).data(), 9);
        QVERIFY(model.index(5, FamilyTreeWindowAncestorModel::MOTHER_ID).data().isNull());

        QCOMPARE(model.index(6, FamilyTreeWindowAncestorModel::CHILD_ID).data(), 8);
        QVERIFY(model.index(6, FamilyTreeWindowAncestorModel::FATHER_ID).data().isNull());
        QVERIFY(model.index(6, FamilyTreeWindowAncestorModel::MOTHER_ID).data().isNull());

        QCOMPARE(model.index(7, FamilyTreeWindowAncestorModel::CHILD_ID).data(), 9);
        QVERIFY(model.index(7, FamilyTreeWindowAncestorModel::FATHER_ID).data().isNull());
        QVERIFY(model.index(7, FamilyTreeWindowAncestorModel::MOTHER_ID).data().isNull());
    }

    void testParentGetsLessAncestors() {
        FamilyTreeWindowAncestorModel model {3};

        QCOMPARE(model.rowCount(), 4);

        QCOMPARE(model.index(0, FamilyTreeWindowAncestorModel::CHILD_ID).data(), 3);
        QCOMPARE(model.index(0, FamilyTreeWindowAncestorModel::FATHER_ID).data(), 5);
        QCOMPARE(model.index(0, FamilyTreeWindowAncestorModel::MOTHER_ID).data(), 6);

        QCOMPARE(model.index(1, FamilyTreeWindowAncestorModel::CHILD_ID).data(), 5);
        QVERIFY(model.index(1, FamilyTreeWindowAncestorModel::FATHER_ID).data().isNull());
        QVERIFY(model.index(1, FamilyTreeWindowAncestorModel::MOTHER_ID).data().isNull());

        QCOMPARE(model.index(2, FamilyTreeWindowAncestorModel::CHILD_ID).data(), 6);
        QCOMPARE(model.index(2, FamilyTreeWindowAncestorModel::FATHER_ID).data(), 9);
        QVERIFY(model.index(2, FamilyTreeWindowAncestorModel::MOTHER_ID).data().isNull());

        QCOMPARE(model.index(3, FamilyTreeWindowAncestorModel::CHILD_ID).data(), 9);
        QVERIFY(model.index(3, FamilyTreeWindowAncestorModel::FATHER_ID).data().isNull());
        QVERIFY(model.index(3, FamilyTreeWindowAncestorModel::MOTHER_ID).data().isNull());
    }

    void testGrandParentGetsNoAncestors() {
        FamilyTreeWindowAncestorModel model {5};

        QCOMPARE(model.rowCount(), 1);

        QCOMPARE(model.index(0, FamilyTreeWindowAncestorModel::CHILD_ID).data(), 5);
        QVERIFY(model.index(0, FamilyTreeWindowAncestorModel::FATHER_ID).data().isNull());
        QVERIFY(model.index(0, FamilyTreeWindowAncestorModel::MOTHER_ID).data().isNull());
    }
};

QTEST_MAIN(TestFamilyTreeWindowAncestorModel)

#include "family_tree_window_ancestor_model_test.moc"
