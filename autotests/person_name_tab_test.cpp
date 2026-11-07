/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// ReSharper disable CppMemberFunctionMayBeStatic
// ReSharper disable CppMemberFunctionMayBeConst
#include "ui/person/detail/person_name_tab.h"

#include "database/database.h"
#include "database/name/name_repository.h"
#include "gui_client_test_utils.h"
#include "test_utils.h"

#include <KLocalizedString>
#include <QDomDocument>
#include <QSqlDatabase>
#include <QTest>
#include <QToolButton>
#include <QTreeView>

using namespace Qt::Literals::StringLiterals;

class TestPersonNameTab : public QObject {
    Q_OBJECT

    IntegerPrimaryKey insertPerson() {
        return insertQuery(u"INSERT INTO people (root, sex) VALUES (false, 'Unknown')"_s);
    }

    void insertName(IntegerPrimaryKey personId, int sort) {
        const NameRepository repo;
        const auto id = repo.insertName(personId, sort);
        VERIFY_OR_THROW(id.has_value());
    }

    static QAction* action(const PersonNameTab& tab, const QString& name) {
        return tab.actionCollection()->action(name);
    }

    static void selectRow(const PersonNameTab& tab, int row) {
        auto* view = tab.findChild<QTreeView*>();
        view->selectionModel()->select(
            view->model()->index(row, 0),
            QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows
        );
    }

private Q_SLOTS:
    void initTestCase() {
        // The test compares menu texts.
        KLocalizedString::setLanguages({u"en_US"_s});
    }

    void init() {
        QVERIFY(QSqlDatabase::isDriverAvailable(u"QSQLITE"_s));
        openDatabase(u":memory:"_s, false);
    }

    void cleanup() {
        QSqlDatabase::database().close();
    }

    void findsItsXmlFile() {
        const PersonNameTab tab(insertPerson(), nullptr);
        QVERIFY(tab.xmlFile().endsWith(u"person_name_tab.rc"_s));
        QCOMPARE(tab.domDocument().documentElement().attribute(u"name"_s), u"opa_person_name_tab"_s);
    }

    void editActionsAreAtTopOfEditMenu() {
        const auto window = createAppWindow();
        PersonNameTab tab(insertPerson(), nullptr);
        window->guiFactory()->addClient(&tab);

        const auto names = actionNamesIn(windowMenu(*window, u"edit"_s));
        const QStringList tabNames = {
            u"person_names_add"_s,
            u"person_names_edit"_s,
            u"person_names_delete"_s,
            u"-"_s,
            u"person_names_move_up"_s,
            u"person_names_move_down"_s,
        };
        QCOMPARE(names.mid(0, tabNames.size()), tabNames);
        QVERIFY(names.indexOf(u"person_add_new"_s) > tabNames.size());
    }

    void buttonsShowShortText() {
        const PersonNameTab tab(insertPerson(), nullptr);
        const auto* editAction = action(tab, u"person_names_edit"_s);
        QCOMPARE(editAction->text(), u"Edit Name…"_s);

        const QToolButton* editButton = nullptr;
        for (const auto* button: tab.findChildren<QToolButton*>()) {
            if (button->defaultAction() == editAction) {
                editButton = button;
            }
        }
        QVERIFY(editButton != nullptr);
        QCOMPARE(editButton->text(), u"Edit…"_s);
    }

    void actionsFollowSelection() {
        const auto personId = insertPerson();
        insertName(personId, 1);
        insertName(personId, 2);
        const PersonNameTab tab(personId, nullptr);

        QVERIFY(action(tab, u"person_names_add"_s)->isEnabled());
        QVERIFY(!action(tab, u"person_names_edit"_s)->isEnabled());

        // The primary name cannot be deleted or moved up.
        selectRow(tab, 0);
        QVERIFY(action(tab, u"person_names_edit"_s)->isEnabled());
        QVERIFY(!action(tab, u"person_names_delete"_s)->isEnabled());
        QVERIFY(!action(tab, u"person_names_move_up"_s)->isEnabled());
        QVERIFY(action(tab, u"person_names_move_down"_s)->isEnabled());

        selectRow(tab, 1);
        QVERIFY(action(tab, u"person_names_delete"_s)->isEnabled());
        QVERIFY(action(tab, u"person_names_move_up"_s)->isEnabled());
        QVERIFY(!action(tab, u"person_names_move_down"_s)->isEnabled());
    }

    void deletedTabLeavesFactory() {
        const auto window = createAppWindow();
        auto* factory = window->guiFactory();
        const auto clientsBefore = factory->clients();
        {
            PersonNameTab tab(insertPerson(), nullptr);
            factory->addClient(&tab);
        }
        QCOMPARE(factory->clients(), clientsBefore);
    }
};

QTEST_MAIN(TestPersonNameTab)
#include "person_name_tab_test.moc"
