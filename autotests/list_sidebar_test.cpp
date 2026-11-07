/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// ReSharper disable CppMemberFunctionMayBeStatic
// ReSharper disable CppMemberFunctionMayBeConst
#include "app/list_sidebar.h"

#include <kddockwidgets/DockWidget.h>
#include <kddockwidgets/KDDockWidgets.h>
#include <kddockwidgets/MainWindow.h>
#include <kddockwidgets/core/DockWidget.h>

#include <KMultiTabBar>
#include <QAction>
#include <QPointer>
#include <QTest>

using namespace Qt::Literals::StringLiterals;

using Dock = ListSidebar::Dock;

class TestListSidebar : public QObject {
    Q_OBJECT

    std::unique_ptr<KDDockWidgets::QtWidgets::MainWindow> host;
    int created = 0;

    /**
     * A factory that adds an empty dock as a tab next to the first dock in the host.
     */
    ListSidebar::DockFactory factoryFor(const QString& name, QPointer<Dock>* tabNextTo = nullptr) {
        return [this, name, tabNextTo] {
            ++created;
            auto* dock = new Dock(name, KDDockWidgets::DockWidgetOption_DeleteOnClose);
            dock->setWidget(new QWidget);
            if (tabNextTo != nullptr && *tabNextTo) {
                (*tabNextTo)->addDockWidgetAsTab(dock);
            } else {
                host->addDockWidget(dock, KDDockWidgets::Location_OnRight);
            }
            return dock;
        };
    }

    /**
     * Process the deferred deletes of closed docks.
     */
    static void processDeletes() {
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    }

private Q_SLOTS:
    void initTestCase() {
        KDDockWidgets::initFrontend(KDDockWidgets::FrontendType::QtWidgets);
    }

    void init() {
        created = 0;
        host = std::make_unique<KDDockWidgets::QtWidgets::MainWindow>(u"TestHost"_s);
        host->show();
    }

    void cleanup() {
        host.reset();
        processDeletes();
    }

    void addListDoesNotOpen() {
        ListSidebar sidebar(nullptr);
        QAction action(u"People"_s);
        sidebar.addList(&action, factoryFor(u"people"_s));

        QVERIFY(!action.isCheckable());
        QCOMPARE(created, 0);
    }

    void triggerOpensList() {
        ListSidebar sidebar(nullptr);
        QAction action(u"People"_s);
        sidebar.addList(&action, factoryFor(u"people"_s));

        action.trigger();
        QCOMPARE(created, 1);
        QVERIFY(host->findChild<Dock*>()->isOpen());
    }

    void triggerAgainKeepsListOpen() {
        ListSidebar sidebar(nullptr);
        QAction action(u"People"_s);
        sidebar.addList(&action, factoryFor(u"people"_s));

        action.trigger();
        action.trigger();
        QCOMPARE(created, 1);
        QVERIFY(host->findChild<Dock*>()->isOpen());
    }

    void buttonOpensListAndStaysUp() {
        ListSidebar sidebar(nullptr);
        QAction action(u"People"_s);
        sidebar.addList(&action, factoryFor(u"people"_s));

        sidebar.tab(0)->click();
        QCOMPARE(created, 1);
        QVERIFY(!sidebar.isTabRaised(0));
    }

    void triggerBringsListBehindTabToFront() {
        ListSidebar sidebar(nullptr);
        QAction people(u"People"_s);
        QAction sources(u"Sources"_s);
        QPointer<Dock> peopleDock;
        sidebar.addList(&people, [&, factory = factoryFor(u"people"_s)] {
            auto* dock = factory();
            peopleDock = dock;
            return dock;
        });
        sidebar.addList(&sources, factoryFor(u"sources"_s, &peopleDock));

        people.trigger();
        sources.trigger();
        QVERIFY(!peopleDock->dockWidget()->isCurrentTab());

        people.trigger();
        QVERIFY(peopleDock->dockWidget()->isCurrentTab());
        QCOMPARE(created, 2);
    }

    void triggerReopensClosedList() {
        ListSidebar sidebar(nullptr);
        QAction action(u"People"_s);
        sidebar.addList(&action, factoryFor(u"people"_s));
        action.trigger();

        // Closing the dock itself, with the close button of its tab.
        const QPointer<Dock> closed = host->findChild<Dock*>();
        closed->close();
        // Before the closed dock is deleted.
        action.trigger();
        QCOMPARE(created, 2);
        // The closed dock is gone, so only one dock has the name.
        QVERIFY(closed.isNull());
        QCOMPARE(host->findChildren<Dock*>().size(), 1);
    }

    void deletedSidebarDisconnectsActions() {
        QAction action(u"People"_s);
        {
            ListSidebar sidebar(nullptr);
            sidebar.addList(&action, factoryFor(u"people"_s));
        }
        action.trigger();
        QCOMPARE(created, 0);
    }
};

QTEST_MAIN(TestListSidebar)
#include "list_sidebar_test.moc"
