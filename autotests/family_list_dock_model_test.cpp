/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// ReSharper disable CppMemberFunctionMayBeStatic
// ReSharper disable CppMemberFunctionMayBeConst
// ReSharper disable CppDFAUnreachableFunctionCall
#include "ui/family/family_list_dock_model.h"

#include "database/database.h"
#include "test_utils.h"

#include <QAbstractItemModelTester>
#include <QSqlDatabase>
#include <QTest>

using namespace Qt::Literals::StringLiterals;

class TestFamilyListDockModel : public QObject {
    Q_OBJECT

    /**
     * The ID of the family shown in the given top-level row.
     */
    static IntegerPrimaryKey familyIdAt(const FamilyListDockModel& model, int row) {
        const auto* group = model.groupAt(model.index(row, 0));
        VERIFY_OR_THROW(group != nullptr);
        return group->key.toLongLong();
    }

    /**
     * Insert a family with one child, whose father has the given surname. The family is named after the father.
     */
    static IntegerPrimaryKey insertFamilyWithFather(const QString& surname) {
        const auto familyId = insertQuery(u"INSERT INTO families DEFAULT VALUES"_s);
        const auto fatherId = insertQuery(u"INSERT INTO people (root, sex) VALUES (false, 'Unknown')"_s);
        insertQuery(u"INSERT INTO names (person_id, sort, surname) VALUES (%1, 1, '%2')"_s.arg(fatherId).arg(surname));
        const auto childId = insertQuery(u"INSERT INTO people (root, sex) VALUES (false, 'Unknown')"_s);
        const auto birthId = insertQuery(u"INSERT INTO events (type, family_id) VALUES ('Birth', %1)"_s.arg(familyId));
        insertQuery(u"INSERT INTO event_relations (event_id, person_id, role) VALUES (%1, %2, 'Primary')"_s.arg(birthId)
                        .arg(childId));
        insertQuery(u"INSERT INTO event_relations (event_id, person_id, role) VALUES (%1, %2, 'Father')"_s.arg(birthId)
                        .arg(fatherId));
        return familyId;
    }

private Q_SLOTS:
    void init() {
        QVERIFY(QSqlDatabase::isDriverAvailable(u"QSQLITE"_s));
        openDatabase(u":memory:"_s, true);
    }

    void cleanup() {
        QSqlDatabase::database().close();
    }

    void testPassesModelTester() {
        FamilyListDockModel model;
        new QAbstractItemModelTester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
    }

    void testTopLevelRowCountEqualsFamilyCount() {
        FamilyListDockModel model;
        // Seed data has 4 families.
        QCOMPARE(model.rowCount(), 4);
    }

    void testTopLevelRowCountIsZeroWithNoFamilies() {
        QSqlDatabase::database().close();
        openDatabase(u":memory:"_s, false);

        FamilyListDockModel model;
        QCOMPARE(model.rowCount(), 0);
    }

    void testTopLevelParentIsInvalid() {
        FamilyListDockModel model;
        for (int i = 0; i < model.rowCount(); ++i) {
            QVERIFY(!model.index(i, 0).parent().isValid());
        }
    }

    void testFamilyRowsHaveFamilyId() {
        FamilyListDockModel model;
        // All four seed families should appear as top-level rows.
        QSet<IntegerPrimaryKey> ids;
        for (int i = 0; i < model.rowCount(); ++i) {
            ids.insert(familyIdAt(model, i));
        }
        QCOMPARE(ids.size(), 4);
        QVERIFY(ids.contains(1));
        QVERIFY(ids.contains(2));
        QVERIFY(ids.contains(3));
        QVERIFY(ids.contains(4));
    }

    void testFamilyDisplayNameIsShownAtTopLevel() {
        FamilyListDockModel model;
        // Every top-level row must have a non-empty display name.
        for (int i = 0; i < model.rowCount(); ++i) {
            auto name = model.index(i, FamilyListDockModel::DISPLAY_NAME).data().toString();
            QVERIFY(!name.isEmpty());
        }
    }

    void testChildRowsExistUnderFamilies() {
        FamilyListDockModel model;
        // Every family in the seed has at least one child row.
        for (int i = 0; i < model.rowCount(); ++i) {
            auto parent = model.index(i, 0);
            QVERIFY(model.rowCount(parent) > 0);
        }
    }

    void testChildRowCountsMatchSeedData() {
        FamilyListDockModel model;

        // Build family_id -> top-level row index map.
        QHash<IntegerPrimaryKey, int> familyRow;
        for (int i = 0; i < model.rowCount(); ++i) {
            familyRow[familyIdAt(model, i)] = i;
        }

        // Family 1: marriage (Michael, Emily) + births (John, Jane) = 4 child rows
        QCOMPARE(model.rowCount(model.index(familyRow[1], 0)), 4);
        // Family 2: marriage (William, Elizabeth) + birth (Michael) = 3 child rows
        QCOMPARE(model.rowCount(model.index(familyRow[2], 0)), 3);
        // Family 3: marriage (George, Mary) + birth (Emily) = 3 child rows
        QCOMPARE(model.rowCount(model.index(familyRow[3], 0)), 3);
        // Family 4: births (Elizabeth, George) only = 2 child rows
        QCOMPARE(model.rowCount(model.index(familyRow[4], 0)), 2);
    }

    void testChildRowHasDisplayName() {
        FamilyListDockModel model;
        auto parent = model.index(0, 0);
        for (int i = 0; i < model.rowCount(parent); ++i) {
            auto name = model.index(i, FamilyListDockModel::DISPLAY_NAME, parent).data().toString();
            QVERIFY(!name.isEmpty());
        }
    }

    void testChildRowHasEventType() {
        FamilyListDockModel model;
        auto parent = model.index(0, 0);
        for (int i = 0; i < model.rowCount(parent); ++i) {
            auto type = model.index(i, FamilyListDockModel::TYPE, parent).data().toString();
            QVERIFY(!type.isEmpty());
        }
    }

    void testChildRowHasPersonId() {
        FamilyListDockModel model;
        auto parent = model.index(0, 0);
        for (int i = 0; i < model.rowCount(parent); ++i) {
            auto personId = model.index(i, FamilyListDockModel::PERSON_ID, parent).data().toLongLong();
            QVERIFY(personId > 0);
        }
    }

    void testChildRowHasEventId() {
        FamilyListDockModel model;
        auto parent = model.index(0, 0);
        for (int i = 0; i < model.rowCount(parent); ++i) {
            auto eventId = model.index(i, FamilyListDockModel::EVENT_ID, parent).data().toLongLong();
            QVERIFY(eventId > 0);
        }
    }

    void testFamilyRowsAreGroupsNotItems() {
        FamilyListDockModel model;
        for (int i = 0; i < model.rowCount(); ++i) {
            const auto index = model.index(i, 0);
            QVERIFY(model.groupAt(index) != nullptr);
            QCOMPARE(model.itemAt(index), nullptr);
        }
    }

    void testChildRowsAreItemsNotGroups() {
        FamilyListDockModel model;
        auto parent = model.index(0, 0);
        for (int i = 0; i < model.rowCount(parent); ++i) {
            const auto index = model.index(i, 0, parent);
            QVERIFY(model.itemAt(index) != nullptr);
            QCOMPARE(model.groupAt(index), nullptr);
        }
    }

    void testFamiliesWithSameNameStaySeparate() {
        QSqlDatabase::database().close();
        openDatabase(u":memory:"_s, false);
        const auto first = insertFamilyWithFather(u"Peeters"_s);
        const auto second = insertFamilyWithFather(u"Peeters"_s);

        FamilyListDockModel model;
        QCOMPARE(model.rowCount(), 2);
        QCOMPARE(model.index(0, FamilyListDockModel::DISPLAY_NAME).data().toString(), u"Peeters"_s);
        QCOMPARE(model.index(1, FamilyListDockModel::DISPLAY_NAME).data().toString(), u"Peeters"_s);
        QCOMPARE(familyIdAt(model, 0), first);
        QCOMPARE(familyIdAt(model, 1), second);
        QCOMPARE(model.rowCount(model.index(0, 0)), 1);
        QCOMPARE(model.rowCount(model.index(1, 0)), 1);
    }

    void testParentOfChildIsTopLevelRow() {
        FamilyListDockModel model;
        auto topLevel = model.index(0, 0);
        auto child = model.index(0, 0, topLevel);
        QVERIFY(child.isValid());
        auto childParent = model.parent(child);
        QVERIFY(childParent.isValid());
        QCOMPARE(childParent.row(), 0);
        QCOMPARE(childParent.column(), 0);
    }

    void testColumnCount() {
        FamilyListDockModel model;
        QCOMPARE(model.columnCount(), 6);
    }

    void testHeaderDataIsSet() {
        FamilyListDockModel model;
        for (int col = 0; col < model.columnCount(); ++col) {
            auto header = model.headerData(col, Qt::Horizontal, Qt::DisplayRole).toString();
            QVERIFY(!header.isEmpty());
        }
    }

    void testTopLevelFlagsAreSelectableAndEnabled() {
        FamilyListDockModel model;
        auto flags = model.flags(model.index(0, 0));
        QVERIFY(flags.testFlag(Qt::ItemIsSelectable));
        QVERIFY(flags.testFlag(Qt::ItemIsEnabled));
    }

    void testChildFlagsAreSelectableAndEnabled() {
        FamilyListDockModel model;
        auto parent = model.index(0, 0);
        auto flags = model.flags(model.index(0, 0, parent));
        QVERIFY(flags.testFlag(Qt::ItemIsSelectable));
        QVERIFY(flags.testFlag(Qt::ItemIsEnabled));
    }

    void testFamilyIdentifierIsFamilyId() {
        FamilyListDockModel model;
        for (int i = 0; i < model.rowCount(); ++i) {
            QCOMPARE(model.index(i, 0).data(IDENTIFIER_ROLE).toString(), u"g:%1"_s.arg(familyIdAt(model, i)));
        }
    }

    void testChildIdentifierIsEventAndPerson() {
        FamilyListDockModel model;
        for (int i = 0; i < model.rowCount(); ++i) {
            const auto parent = model.index(i, 0);
            for (int j = 0; j < model.rowCount(parent); ++j) {
                const auto eventId = model.index(j, FamilyListDockModel::EVENT_ID, parent).data().toLongLong();
                const auto personId = model.index(j, FamilyListDockModel::PERSON_ID, parent).data().toLongLong();
                QCOMPARE(
                    model.index(j, 0, parent).data(IDENTIFIER_ROLE).toString(),
                    u"i:%1:%2"_s.arg(eventId).arg(personId)
                );
            }
        }
    }

    void testIdentifiersAreUnique() {
        FamilyListDockModel model;
        const auto identifiers = collectFirstColumnData(model, IDENTIFIER_ROLE);
        QVERIFY(!identifiers.contains(QString()));
        QCOMPARE(QSet(identifiers.begin(), identifiers.end()).size(), identifiers.size());
    }
};

QTEST_MAIN(TestFamilyListDockModel)

#include "family_list_dock_model_test.moc"
