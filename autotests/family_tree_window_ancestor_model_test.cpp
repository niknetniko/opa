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

    /**
     * The rows of the model as "person child", with "-" for the person whose ancestors these are.
     */
    static QStringList rows(const IntegerPrimaryKey person) {
        FamilyTreeWindowAncestorModel model {person, {ParentKinds::Values::Biological}};
        QAbstractItemModelTester tester {&model};
        QStringList result;
        for (int row = 0; row < model.rowCount(); ++row) {
            const auto child = model.index(row, FamilyTreeWindowAncestorModel::CHILD_ID).data();
            result.append(u"%1 %2"_s.arg(model.index(row, FamilyTreeWindowAncestorModel::PERSON_ID).data().toString())
                              .arg(child.isNull() ? u"-"_s : child.toString()));
        }
        return result;
    }

    void testRootPersonGetsAllAncestors() {
        // Person 9 is the father of both 6 and 7, so a great-grandfather through two grandparents.
        QCOMPARE(
            rows(1),
            QStringList({u"1 -"_s, u"3 1"_s, u"4 1"_s, u"5 3"_s, u"6 3"_s, u"7 4"_s, u"8 4"_s, u"9 6"_s, u"9 7"_s})
        );
    }

    void testSiblingGetsAllAncestors() {
        QCOMPARE(
            rows(2),
            QStringList({u"2 -"_s, u"3 2"_s, u"4 2"_s, u"5 3"_s, u"6 3"_s, u"7 4"_s, u"8 4"_s, u"9 6"_s, u"9 7"_s})
        );
    }

    void testParentGetsLessAncestors() {
        QCOMPARE(rows(3), QStringList({u"3 -"_s, u"5 3"_s, u"6 3"_s, u"9 6"_s}));
    }

    void testGrandParentGetsNoAncestors() {
        QCOMPARE(rows(5), QStringList({u"5 -"_s}));
    }

    void testShowsTheNameAndRole() {
        const FamilyTreeWindowAncestorModel model {3, {ParentKinds::Values::Biological}};

        QVERIFY(!model.index(0, FamilyTreeWindowAncestorModel::DISPLAY_NAME).data().toString().isEmpty());
        QVERIFY(model.index(0, FamilyTreeWindowAncestorModel::ROLE).data().toString().isEmpty());
        QVERIFY(!model.index(1, FamilyTreeWindowAncestorModel::ROLE).data().toString().isEmpty());
    }
};

QTEST_MAIN(TestFamilyTreeWindowAncestorModel)

#include "family_tree_window_ancestor_model_test.moc"
