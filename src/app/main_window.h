/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "database/schema.h"
#include "opaSettings.h"
#include <kddockwidgets/DockWidget.h>

#include <KXmlGuiWindow>
#include <QAction>
#include <QPointer>


class KDDockPlaceholderWidget;
class KRecentFilesAction;
class KToggleAction;
class KXMLGUIClient;
class ListSidebar;
namespace Ui {
class Settings;
}

namespace KDDockWidgets::QtWidgets {
class MainWindow;
}

class opaView;
class PersonDetailView;

class PersonDock : public KDDockWidgets::QtWidgets::DockWidget {
    Q_OBJECT

public:
    const IntegerPrimaryKey personId;

    explicit PersonDock(IntegerPrimaryKey personId);

    /**
     * The client with the actions of the current tab of the person, to merge into the menus of the main window.
     */
    [[nodiscard]] KXMLGUIClient* activeGuiClient() const;

Q_SIGNALS:
    void activeGuiClientChanged(KXMLGUIClient* client);

private:
    PersonDetailView* detailView;
};

/**
 * Open a person in the main window from anywhere.
 *
 * TODO: is this the best way of doing this?
 *
 * @param personId The ID to open.
 * @param activate If the window with the person should be activated.
 */
void openOrSelectPerson(IntegerPrimaryKey personId, bool activate = false);

/**
 * The main window of the program.
 *
 * This window is responsible for putting together the various views,
 * menus, toolbars and status bars.
 *
 * This class serves as the main window for opa.  It handles the
 * menus, toolbars and status bars.
 */
class MainWindow : public KXmlGuiWindow {
    Q_OBJECT

public:
    MainWindow();

    ~MainWindow() override = default;

    [[nodiscard]] KRecentFilesAction* recentFilesAction() const;

    void showWelcomeScreen();

protected:
    void saveProperties(KConfigGroup& config) override;
    void readProperties(const KConfigGroup& config) override;

Q_SIGNALS:
    /**
     * Called when a new person has been opened in the main view, or an existing person has been closed.
     * Note that selecting an existing open person does not trigger this.
     */
    void onPersonOpenedOrClosed();

public Q_SLOTS:
    void newFile();
    void openFile();
    void openUrl(const QUrl& url);
    void closeFile();
    void openOrSelectPerson(IntegerPrimaryKey personId);

private Q_SLOTS:
    void settingsConfigure();

    void openLocationManager() const;

    bool queryClose() override;

    void syncRemoveAction() const;

    void onOpenNewPersonEditor();
    void onDeleteCurrentPerson();

    void onOpenNewSourceEditor();

    void importData();

private:
    QString currentFile;

    // this is the name of the root widget inside our Ui file
    // you can rename it in designer and then change it here
    Ui::Settings* m_settings = nullptr;
    QAction* m_switchAction = nullptr;

    QAction* manageLocations_ = nullptr;
    KRecentFilesAction* recentFilesAction_ = nullptr;
    QAction* openNewAction_ = nullptr;
    QAction* openAction_ = nullptr;
    QAction* quitAction_ = nullptr;
    QAction* closeAction_ = nullptr;
    QAction* addNewPersonAction_ = nullptr;
    QAction* removePersonAction_ = nullptr;
    QAction* addNewSourceAction_ = nullptr;
    QAction* showPeopleListAction_ = nullptr;
    QAction* showSourcesListAction_ = nullptr;
    QAction* showFamiliesListAction_ = nullptr;
    KToggleAction* showSidebarAction_ = nullptr;

    QAction* importAction_ = nullptr;

    [[nodiscard]] PersonDock* findDockFor(IntegerPrimaryKey personId) const;

    /**
     * Make the dock the active person: its current tab merges its actions into the menus.
     * It stays active until another person dock becomes active, so focusing a list keeps the menus.
     */
    void setActivePersonDock(PersonDock* dock);

    /**
     * Merge the actions of the client into the menus, instead of the actions of the previous tab.
     * Nullptr only removes the actions of the previous tab.
     */
    void setActiveTabClient(KXMLGUIClient* client);

    QPointer<PersonDock> activePersonDock;

    /**
     * The buttons for the lists, next to the docks. Only while a file is open.
     */
    QPointer<ListSidebar> listSidebar;
    QPointer<KDDockPlaceholderWidget> dockPlaceholder;

    void loadFile(const QString& filename, bool isNew = false);

    void clearUi();

    void syncActions();

    [[nodiscard]] KDDockWidgets::QtWidgets::MainWindow* getMainDockHost() const;
};
