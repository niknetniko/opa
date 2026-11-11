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
#include "widgets/formatted_identifier_delegate.h"

#include <QAbstractItemModelTester>
#include <QSqlDatabase>
#include <QTest>

using namespace Qt::Literals::StringLiterals;

class TestFamilyListDockModel : public QObject {
    Q_OBJECT

    /**
     * The key of the family shown in the given top-level row, as FamilyKey::toString() gives it.
     */
    static QString familyKeyAt(const FamilyListDockModel& model, int row) {
        const auto* group = model.groupAt(model.index(row, 0));
        VERIFY_OR_THROW(group != nullptr);
        return group->key.toString();
    }

    static IntegerPrimaryKey insertPerson(const QString& surname) {
        const auto personId = insertQuery(u"INSERT INTO people (root, sex) VALUES (false, 'Unknown')"_s);
        insertQuery(u"INSERT INTO names (person_id, sort, surname) VALUES (%1, 1, '%2')"_s.arg(personId).arg(surname));
        return personId;
    }

    /**
     * Insert a child of a father with the given surname, and no known mother. Returns the father, whose
     * single-parent family this is.
     */
    static IntegerPrimaryKey insertFamilyWithFather(const QString& surname) {
        const auto fatherId = insertPerson(surname);
        const auto childId = insertPerson(surname);
        const auto birthId = insertQuery(u"INSERT INTO events (type) VALUES ('Birth')"_s);
        insertQuery(u"INSERT INTO event_relations (event_id, person_id, role) VALUES (%1, %2, 'Primary')"_s.arg(birthId)
                        .arg(childId));
        insertQuery(u"INSERT INTO event_relations (event_id, person_id, role) VALUES (%1, %2, 'Father')"_s.arg(birthId)
                        .arg(fatherId));
        return fatherId;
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
        // Seed data has 4 families: three couples and a father with children without a known mother.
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

    void testFamilyRowsHaveFamilyKey() {
        FamilyListDockModel model;
        // All four seed families should appear as top-level rows, keyed by their parents.
        QSet<QString> keys;
        for (int i = 0; i < model.rowCount(); ++i) {
            keys.insert(familyKeyAt(model, i));
        }
        QCOMPARE(keys, QSet({u"3+4"_s, u"5+6"_s, u"7+8"_s, u"9"_s}));
    }

    void testFamilyIsNamedAfterItsParents() {
        FamilyListDockModel model;
        for (int i = 0; i < model.rowCount(); ++i) {
            const auto name = model.index(i, FamilyListDockModel::DISPLAY_NAME).data().toString();
            const auto key = familyKeyAt(model, i);
            if (key == u"3+4"_s) {
                // The father before the mother, each with their ID.
                QCOMPARE(
                    name,
                    u"Michael Doe [%1] & Emily Smith [%2]"_s.arg(
                        format_id(FormattedIdentifierDelegate::PERSON, 3),
                        format_id(FormattedIdentifierDelegate::PERSON, 4)
                    )
                );
            } else if (key == u"9"_s) {
                QCOMPARE(name, u"Ebenezer No name [%1]"_s.arg(format_id(FormattedIdentifierDelegate::PERSON, 9)));
            } else {
                QVERIFY(name.contains(u" & "_s));
            }
        }
    }

    void testRoleColumn() {
        FamilyListDockModel model;
        for (int i = 0; i < model.rowCount(); ++i) {
            const auto parent = model.index(i, 0);
            for (int j = 0; j < model.rowCount(parent); ++j) {
                const auto type = model.index(j, FamilyListDockModel::TYPE, parent).data().toString();
                const auto role = model.index(j, FamilyListDockModel::ROLE, parent).data().toString();
                QCOMPARE(role, type == u"Marriage"_s ? u"Partner"_s : u"Child"_s);
            }
        }
    }

    void testRoleColumnSaysHowAChildIsLinked() {
        QSqlDatabase::database().close();
        openDatabase(u":memory:"_s, false);
        const auto parentId = insertPerson(u"Peeters"_s);
        const auto childId = insertPerson(u"Claeys"_s);
        const auto adoptionId = insertQuery(u"INSERT INTO events (type) VALUES ('Adoption')"_s);
        insertQuery(u"INSERT INTO event_relations (event_id, person_id, role) VALUES (%1, %2, 'Primary')"_s
                        .arg(adoptionId)
                        .arg(childId));
        insertQuery(u"INSERT INTO event_relations (event_id, person_id, role) VALUES (%1, %2, 'AdoptiveParent')"_s
                        .arg(adoptionId)
                        .arg(parentId));

        FamilyListDockModel model;
        QCOMPARE(model.rowCount(), 1);
        const auto family = model.index(0, 0);
        QCOMPARE(model.rowCount(family), 1);
        QCOMPARE(model.index(0, FamilyListDockModel::ROLE, family).data().toString(), u"Child, adopted"_s);
        // An adoption is no birth, so there is no event to show for the child.
        QVERIFY(!model.index(0, FamilyListDockModel::EVENT_ID, family).data().isValid());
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

        // Build family key -> top-level row index map.
        QHash<QString, int> familyRow;
        for (int i = 0; i < model.rowCount(); ++i) {
            familyRow[familyKeyAt(model, i)] = i;
        }

        // Michael and Emily: marriage (Michael, Emily) + births (John, Jane) = 4 child rows
        QCOMPARE(model.rowCount(model.index(familyRow[u"3+4"_s], 0)), 4);
        // William and Elizabeth: marriage (William, Elizabeth) + birth (Michael) = 3 child rows
        QCOMPARE(model.rowCount(model.index(familyRow[u"5+6"_s], 0)), 3);
        // George and Mary: marriage (George, Mary) + birth (Emily) = 3 child rows
        QCOMPARE(model.rowCount(model.index(familyRow[u"7+8"_s], 0)), 3);
        // Ebenezer alone: births (Elizabeth, George) only = 2 child rows
        QCOMPARE(model.rowCount(model.index(familyRow[u"9"_s], 0)), 2);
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

    void testFamiliesOfParentsWithTheSameNameStaySeparate() {
        QSqlDatabase::database().close();
        openDatabase(u":memory:"_s, false);
        const auto first = insertFamilyWithFather(u"Peeters"_s);
        const auto second = insertFamilyWithFather(u"Peeters"_s);

        FamilyListDockModel model;
        QCOMPARE(model.rowCount(), 2);
        // The IDs in the names tell the two fathers apart.
        QVERIFY(model.index(0, FamilyListDockModel::DISPLAY_NAME).data().toString().startsWith(u"Peeters ["_s));
        QVERIFY(model.index(1, FamilyListDockModel::DISPLAY_NAME).data().toString().startsWith(u"Peeters ["_s));
        QCOMPARE(familyKeyAt(model, 0), QString::number(first));
        QCOMPARE(familyKeyAt(model, 1), QString::number(second));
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

    void testFamilyIdentifierIsFamilyKey() {
        FamilyListDockModel model;
        for (int i = 0; i < model.rowCount(); ++i) {
            QCOMPARE(model.index(i, 0).data(IdentifierRole).toString(), u"g:%1"_s.arg(familyKeyAt(model, i)));
        }
    }

    void testChildIdentifierIsFamilyEventAndPerson() {
        FamilyListDockModel model;
        for (int i = 0; i < model.rowCount(); ++i) {
            const auto parent = model.index(i, 0);
            for (int j = 0; j < model.rowCount(parent); ++j) {
                const auto eventId = model.index(j, FamilyListDockModel::EVENT_ID, parent).data().toLongLong();
                const auto personId = model.index(j, FamilyListDockModel::PERSON_ID, parent).data().toLongLong();
                QCOMPARE(
                    model.index(j, 0, parent).data(IdentifierRole).toString(),
                    u"i:%1:%2:%3"_s.arg(familyKeyAt(model, i)).arg(eventId).arg(personId)
                );
            }
        }
    }

    void testIdentifiersAreUnique() {
        FamilyListDockModel model;
        const auto identifiers = collectFirstColumnData(model, IdentifierRole);
        QVERIFY(!identifiers.contains(QString()));
        QCOMPARE(QSet(identifiers.begin(), identifiers.end()).size(), identifiers.size());
    }
};

QTEST_MAIN(TestFamilyListDockModel)

#include "family_list_dock_model_test.moc"
