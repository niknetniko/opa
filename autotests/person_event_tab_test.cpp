/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// ReSharper disable CppMemberFunctionMayBeStatic
// ReSharper disable CppMemberFunctionMayBeConst
#include "ui/person/detail/person_event_tab.h"

#include "database/database.h"
#include "gui_client_test_utils.h"
#include "test_utils.h"
#include "ui/person/detail/person_event_tab_model.h"

#include <KActionCollection>
#include <KLocalizedString>
#include <KXMLGUIFactory>
#include <KXmlGuiWindow>
#include <QDomDocument>
#include <QMenu>
#include <QMenuBar>
#include <QSqlDatabase>
#include <QTest>
#include <QToolButton>

using namespace Qt::Literals::StringLiterals;

using Grouping = PersonEventTabModel::Grouping;

class TestPersonEventTab : public QObject {
    Q_OBJECT

    IntegerPrimaryKey insertPerson() {
        return insertQuery(u"INSERT INTO people (root, sex) VALUES (false, 'Unknown')"_s);
    }

    static QStringList groupingActionNames() {
        return {u"person_events_group_none"_s, u"person_events_group_role"_s, u"person_events_group_type"_s};
    }

    static QStringList viewActionNames() {
        return groupingActionNames() << u"person_events_show_other_roles"_s;
    }

    /**
     * All actions in the menu and its submenus.
     */
    static QList<QAction*> actionsIn(const QMenu* menu) {
        QList<QAction*> result;
        for (auto* action: menu->actions()) {
            if (const auto* submenu = action->menu()) {
                result.append(actionsIn(submenu));
            } else {
                result.append(action);
            }
        }
        return result;
    }

private Q_SLOTS:
    void initTestCase() {
        // The test compares menu titles.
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
        const PersonEventTab tab(insertPerson(), nullptr);
        QVERIFY(tab.xmlFile().endsWith(u"person_event_tab.rc"_s));
        QCOMPARE(tab.domDocument().documentElement().attribute(u"name"_s), u"opa_person_event_tab"_s);
    }

    void viewActionsAreInCollection() {
        const PersonEventTab tab(insertPerson(), nullptr);
        for (const auto& name: viewActionNames()) {
            QVERIFY2(tab.actionCollection()->action(name) != nullptr, qPrintable(name));
        }
    }

    void groupingActionsAreExclusive() {
        const PersonEventTab tab(insertPerson(), nullptr);
        auto* typeAction = tab.actionCollection()->action(u"person_events_group_type"_s);
        typeAction->trigger();

        QCOMPARE(tab.model()->grouping(), Grouping::Type);
        for (const auto& name: groupingActionNames()) {
            QCOMPARE(tab.actionCollection()->action(name)->isChecked(), name == u"person_events_group_type"_s);
        }
    }

    void otherRolesActionChangesModel() {
        const PersonEventTab tab(insertPerson(), nullptr);
        auto* action = tab.actionCollection()->action(u"person_events_show_other_roles"_s);
        const bool showing = tab.model()->isShowingOtherRoles();
        QCOMPARE(action->isChecked(), showing);

        action->trigger();
        QCOMPARE(tab.model()->isShowingOtherRoles(), !showing);
    }

    void viewButtonUsesCollectionActions() {
        const PersonEventTab tab(insertPerson(), nullptr);
        QList<QAction*> menuActions;
        for (const auto* button: tab.findChildren<QToolButton*>()) {
            if (button->menu() != nullptr) {
                menuActions.append(actionsIn(button->menu()));
            }
        }

        for (const auto& name: viewActionNames()) {
            QVERIFY2(menuActions.contains(tab.actionCollection()->action(name)), qPrintable(name));
        }
    }

    void mergesIntoMainWindowMenus() {
        // The window first, so the tab is deleted first and leaves the factory itself.
        KXmlGuiWindow window;
        window.createGUI();
        PersonEventTab tab(insertPerson(), nullptr);

        auto* factory = window.guiFactory();
        factory->addClient(&tab);
        const auto* groupByMenu = qobject_cast<QMenu*>(factory->container(u"person_events_group_by"_s, &tab));
        QVERIFY(groupByMenu != nullptr);
        for (const auto& name: groupingActionNames()) {
            QVERIFY2(groupByMenu->actions().contains(tab.actionCollection()->action(name)), qPrintable(name));
        }

        factory->removeClient(&tab);
        QVERIFY(!factory->clients().contains(&tab));
        factory->addClient(&tab);
    }

    void mergesIntoViewMenuOfApp() {
        const auto window = createAppWindow();
        PersonEventTab tab(insertPerson(), nullptr);
        window->guiFactory()->addClient(&tab);

        const auto* groupByMenu =
            qobject_cast<QMenu*>(window->guiFactory()->container(u"person_events_group_by"_s, &tab));
        QVERIFY(groupByMenu != nullptr);
        // The menu in the menu bar that holds the group by menu.
        QString title;
        for (const auto* action: window->menuBar()->actions()) {
            if (action->menu() != nullptr && action->menu()->actions().contains(groupByMenu->menuAction())) {
                title = action->text();
            }
        }
        QCOMPARE(title, u"&View"_s);
    }

    void editActionsAreAtTopOfEditMenu() {
        const auto window = createAppWindow();
        PersonEventTab tab(insertPerson(), nullptr);
        window->guiFactory()->addClient(&tab);

        const auto names = actionNamesIn(windowMenu(*window, u"edit"_s));
        const QStringList tabNames = {
            u"person_events_add"_s,
            u"person_events_edit"_s,
            u"person_events_delete"_s,
            u"-"_s,
            u"person_events_link"_s,
            u"person_events_unlink"_s,
        };
        QCOMPARE(names.mid(0, tabNames.size()), tabNames);
        QVERIFY(names.indexOf(u"person_add_new"_s) > tabNames.size());

        window->guiFactory()->removeClient(&tab);
        QVERIFY(!actionNamesIn(windowMenu(*window, u"edit"_s)).contains(u"person_events_add"_s));
    }

    void buttonsShowShortText() {
        const PersonEventTab tab(insertPerson(), nullptr);
        const auto* editAction = tab.actionCollection()->action(u"person_events_edit"_s);
        QCOMPARE(editAction->text(), u"Edit Event…"_s);

        const QToolButton* editButton = nullptr;
        for (const auto* button: tab.findChildren<QToolButton*>()) {
            if (button->defaultAction() == editAction) {
                editButton = button;
            }
        }
        QVERIFY(editButton != nullptr);
        QCOMPARE(editButton->text(), u"Edit…"_s);
    }

    void selectionActionsStartDisabled() {
        const PersonEventTab tab(insertPerson(), nullptr);
        for (const auto& name: {u"person_events_edit"_s, u"person_events_delete"_s, u"person_events_unlink"_s}) {
            QVERIFY2(!tab.actionCollection()->action(name)->isEnabled(), qPrintable(name));
        }
        for (const auto& name: {u"person_events_add"_s, u"person_events_link"_s}) {
            QVERIFY2(tab.actionCollection()->action(name)->isEnabled(), qPrintable(name));
        }
    }

    void deletedTabLeavesFactory() {
        KXmlGuiWindow window;
        window.createGUI();
        auto* factory = window.guiFactory();
        const auto clientsBefore = factory->clients();
        {
            PersonEventTab tab(insertPerson(), nullptr);
            factory->addClient(&tab);
            QVERIFY(factory->clients().contains(&tab));
        }
        QCOMPARE(factory->clients(), clientsBefore);
    }
};

QTEST_MAIN(TestPersonEventTab)
#include "person_event_tab_test.moc"
