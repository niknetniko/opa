/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "main_window.h"

#include "ai_settings_widget.h"
#include "database/database.h"
#include "database/name/names.h"
#include "import/import_wizard.h"
#include "list_sidebar.h"
#include "person_placeholder_widget.h"
#include "ui/family/family_list_dock.h"
#include "ui/location/location_management_window.h"
#include "ui/person/detail/person_detail_view.h"
#include "ui/person/person_create_dialog.h"
#include "ui/person/person_list_dock.h"
#include "ui/source/source_editor_dialog.h"
#include "ui/source/source_list_dock.h"
#include "ui_settings.h"
#include "welcome_view.h"
#include "widgets/action_list_client.h"
#include "widgets/placeholder_widget.h"
#include <kddockwidgets/Config.h>
#include <kddockwidgets/MainWindow.h>

#include <KActionCollection>
#include <KConfigDialog>
#include <KLocalizedString>
#include <KToggleAction>
#include <KXMLGUIFactory>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QSqlError>

PersonDock::PersonDock(IntegerPrimaryKey personId) :
    DockWidget(QStringLiteral("Person %1").arg(personId), KDDockWidgets::DockWidgetOption_DeleteOnClose),
    personId(personId),
    detailView(new PersonDetailView(personId, this)) {
    setWidget(detailView);
    setTitle(detailView->getDisplayName());
    connect(detailView, &PersonDetailView::nameChanged, this, [this] { setTitle(detailView->getDisplayName()); });
    connect(detailView, &PersonDetailView::activeGuiClientsChanged, this, &PersonDock::activeGuiClientsChanged);
    connect(detailView, &PersonDetailView::personActivated, this, [](const IntegerPrimaryKey id) {
        openOrSelectPerson(id);
    });
}

QList<KXMLGUIClient*> PersonDock::activeGuiClients() const {
    return detailView->activeGuiClients();
}

void openOrSelectPerson(IntegerPrimaryKey personId, bool activate) {
    const auto allWindows = QApplication::topLevelWidgets();
    const auto it = std::find_if(allWindows.constBegin(), allWindows.constEnd(), [](QWidget* element) {
        return qobject_cast<MainWindow*>(element) != nullptr;
    });

    if (it == allWindows.constEnd()) {
        qCritical() << "There does not seem to be a main window. How is that possible?";
        return;
    }

    auto* mainWindow = qobject_cast<MainWindow*>(*it);
    Q_ASSERT(mainWindow != nullptr);
    mainWindow->openOrSelectPerson(personId);
    if (activate) {
        mainWindow->activateWindow();
    }
}

MainWindow::MainWindow() {
    const KSharedConfigPtr config = KSharedConfig::openConfig();

    setAttribute(Qt::WA_DeleteOnClose);

    manageLocations_ = new QAction(this);
    manageLocations_->setText(i18n("Manage locations"));
    connect(manageLocations_, &QAction::triggered, this, &MainWindow::openLocationManager);

    addNewPersonAction_ = new QAction(this);
    addNewPersonAction_->setText(i18n("Add new person"));
    addNewPersonAction_->setIcon(QIcon::fromTheme(QStringLiteral("list-add-user")));
    connect(addNewPersonAction_, &QAction::triggered, this, &MainWindow::onOpenNewPersonEditor);

    removePersonAction_ = new QAction(this);
    removePersonAction_->setText(i18n("Delete person"));
    removePersonAction_->setIcon(QIcon::fromTheme(QStringLiteral("list-remove-user")));
    connect(removePersonAction_, &QAction::triggered, this, &MainWindow::onDeleteCurrentPerson);

    addNewSourceAction_ = new QAction(this);
    addNewSourceAction_->setText(i18n("Add new source"));
    connect(addNewSourceAction_, &QAction::triggered, this, &MainWindow::onOpenNewSourceEditor);

    // The lists in the sidebar; the sidebar connects them when a file is opened.
    showPeopleListAction_ = new QAction(this);
    showPeopleListAction_->setText(i18nc("@action:inmenu go to the list of people", "People"));
    showPeopleListAction_->setIcon(QIcon::fromTheme(QStringLiteral("system-user-list")));

    showFamiliesListAction_ = new QAction(this);
    showFamiliesListAction_->setText(i18nc("@action:inmenu go to the list of families", "Families"));
    showFamiliesListAction_->setIcon(QIcon::fromTheme(QStringLiteral("view-group")));

    showSourcesListAction_ = new QAction(this);
    showSourcesListAction_->setText(i18nc("@action:inmenu go to the list of sources", "Sources"));
    showSourcesListAction_->setIcon(QIcon::fromTheme(QStringLiteral("view-calendar-list")));

    showSidebarAction_ = new KToggleAction(this);
    showSidebarAction_->setText(i18nc("@option:check", "Show Sidebar"));
    showSidebarAction_->setIcon(QIcon::fromTheme(QStringLiteral("sidebar-show-symbolic")));
    showSidebarAction_->setChecked(true);
    connect(showSidebarAction_, &KToggleAction::toggled, this, [this](const bool shown) {
        if (listSidebar) {
            listSidebar->setVisible(shown);
        }
    });

    importAction_ = new QAction(this);
    importAction_->setText(i18n("Import..."));
    importAction_->setIcon(QIcon::fromTheme(QStringLiteral("document-import")));
    connect(importAction_, &QAction::triggered, this, &MainWindow::importData);

    auto* actionCollection = KXMLGUIClient::actionCollection();
    actionCollection->addAction(QStringLiteral("manage_locations"), manageLocations_);
    actionCollection->addAction(QStringLiteral("person_add_new"), addNewPersonAction_);
    actionCollection->addAction(QStringLiteral("person_delete_existing"), removePersonAction_);
    actionCollection->addAction(QStringLiteral("source_add_new"), addNewSourceAction_);
    actionCollection->addAction(QStringLiteral("show_people_list"), showPeopleListAction_);
    actionCollection->addAction(QStringLiteral("show_sources_list"), showSourcesListAction_);
    actionCollection->addAction(QStringLiteral("show_families_list"), showFamiliesListAction_);
    actionCollection->addAction(QStringLiteral("show_sidebar"), showSidebarAction_);
    // As the Places panel in Dolphin.
    KActionCollection::setDefaultShortcut(showSidebarAction_, Qt::Key_F9);
    actionCollection->addAction(QStringLiteral("import_data"), importAction_);

    openNewAction_ = KStandardAction::openNew(this, &MainWindow::newFile, actionCollection);
    openAction_ = KStandardAction::open(this, &MainWindow::openFile, actionCollection);
    quitAction_ = KStandardAction::quit(QCoreApplication::instance(), &QApplication::closeAllWindows, actionCollection);
    closeAction_ = KStandardAction::close(this, &MainWindow::closeFile, actionCollection);

    KStandardAction::preferences(this, &MainWindow::settingsConfigure, actionCollection);
    recentFilesAction_ = KStandardAction::openRecent(this, &MainWindow::openUrl, actionCollection);
    recentFilesAction_->loadEntries(config->group(QStringLiteral("RecentFiles")));

    setupGUI();
    showWelcomeScreen();
    syncActions();

    connect(this, &MainWindow::onPersonOpenedOrClosed, this, &MainWindow::syncRemoveAction);
}

KRecentFilesAction* MainWindow::recentFilesAction() const {
    return recentFilesAction_;
}

void MainWindow::showWelcomeScreen() {
    clearUi();
    auto* welcomeScreen = new WelcomeView(this);
    setCentralWidget(welcomeScreen);
    syncActions();
}

void MainWindow::saveProperties(KConfigGroup& config) {
    config.writePathEntry("currentFile", currentFile);
}

void MainWindow::readProperties(const KConfigGroup& config) {
    if (config.hasKey("currentFile")) {
        loadFile(config.readPathEntry("currentFile", QString()));
    }
}

void MainWindow::newFile() {
    // TODO: support using in-memory databases here.
    qDebug() << "Open new file...";
    const auto fileNameFromDialog = QFileDialog::getSaveFileName(this, i18n("Save File As"));
    if (!fileNameFromDialog.isEmpty()) {
        loadFile(fileNameFromDialog, true);
    }
}

void MainWindow::openFile() {
    qDebug() << "Open file...";
    const auto fileNameFromDialog = QFileDialog::getOpenFileName(this, i18n("Open File"));
    if (!fileNameFromDialog.isEmpty()) {
        loadFile(fileNameFromDialog);
    }
}

void MainWindow::openUrl(const QUrl& url) {
    qDebug() << "Opening url" << url;
    loadFile(url.toLocalFile());
}

void MainWindow::closeFile() {
    closeDatabase();
    currentFile.clear();
    this->showWelcomeScreen();
}

void MainWindow::openOrSelectPerson(IntegerPrimaryKey personId) {
    // First, check if we already have a tab for the person in question.
    auto* existingDock = findDockFor(personId);
    if (existingDock != nullptr) {
        if (existingDock->isFloating()) {
            existingDock->raise();
            existingDock->activateWindow();
        }
        existingDock->setAsCurrentTab();
        setActivePersonDock(existingDock);
        return;
    }

    auto* dock = new PersonDock(personId);
    // A dock becomes active when something in it gets focus, or when its tab is chosen without moving the focus.
    const auto activateWhen = [this, dock](const bool condition) {
        if (condition) {
            setActivePersonDock(dock);
        }
    };
    connect(dock, &PersonDock::isFocusedChanged, this, activateWhen);
    connect(dock, &PersonDock::isCurrentTabChanged, this, activateWhen);
    connect(dock, &PersonDock::activeGuiClientsChanged, this, [this, dock] {
        if (dock == activePersonDock) {
            setActiveTabClients(dock->activeGuiClients());
        }
    });

    auto* container = getMainDockHost();

    // Attempt to find a non-floating dock to add new person tab next to.
    PersonDock* nonFloating = nullptr;
    auto theChildren = findChildren<PersonDock*>();
    for (auto* personDock: std::as_const(theChildren)) {
        if (!personDock->isFloating()) {
            nonFloating = personDock;
            break;
        }
    }
    if (nonFloating == nullptr) {
        container->addDockWidget(dock, KDDockWidgets::Location_OnRight);
    } else {
        nonFloating->addDockWidgetAsTab(dock);
    }
    setActivePersonDock(dock);

    Q_EMIT onPersonOpenedOrClosed();
}

void MainWindow::setActivePersonDock(PersonDock* dock) {
    activePersonDock = dock;
    setActiveTabClients(dock == nullptr ? QList<KXMLGUIClient*>() : dock->activeGuiClients());
}

void MainWindow::setActiveTabClients(const QList<KXMLGUIClient*>& clients) {
    auto* factory = guiFactory();
    // Not stored pointers to the previous clients: a tab removes itself from the factory when it is deleted, so the
    // factory never holds a deleted tab. The clients without a parent, other than the window, are tabs; the
    // toolbar menu of the window is a child client.
    QList<KXMLGUIClient*> current;
    for (auto* other: factory->clients()) {
        if (other != this && other->parentClient() == nullptr) {
            current.append(other);
        }
    }
    if (current == clients) {
        return;
    }
    // All of them again, so their actions keep the order of the list.
    for (auto* other: std::as_const(current)) {
        factory->removeClient(other);
    }
    for (auto* client: clients) {
        factory->addClient(client);
        // KXMLGUI drops the action lists of a client when it is removed.
        if (auto* lists = dynamic_cast<ActionListClient*>(client)) {
            lists->plugActionLists();
        }
    }
}

void MainWindow::settingsConfigure() {
    if (KConfigDialog::showDialog(QStringLiteral("settings"))) {
        return;
    }

    auto* dialog = new KConfigDialog(this, QStringLiteral("settings"), opaSettings::self());
    auto* generalSettingsPage = new QWidget;
    m_settings = new Ui::Settings();
    m_settings->setupUi(generalSettingsPage);
    dialog->addPage(generalSettingsPage, i18nc("@title:tab", "General"), QStringLiteral("package_setting"));

    auto* aiWidget = new AiSettingsWidget;
    dialog->addPage(aiWidget, i18n("AI"), QStringLiteral("tools-wizard"));
    connect(dialog, &KConfigDialog::settingsChanged, aiWidget, &AiSettingsWidget::saveApiKey);

    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->show();
}
void MainWindow::openLocationManager() const {
    auto* window = new LocationManagementWindow;
    window->setAttribute(Qt::WA_DeleteOnClose);
    window->show();
}

bool MainWindow::queryClose() {
    const KSharedConfigPtr config = KSharedConfig::openConfig();
    recentFilesAction_->saveEntries(config->group(QStringLiteral("RecentFiles")));
    if (!currentFile.isEmpty()) {
        auto general = config->group(QStringLiteral("General"));
        general.writeEntry("currentFile", currentFile);
    }
    QApplication::closeAllWindows();
    return KXmlGuiWindow::queryClose();
}

void MainWindow::syncRemoveAction() const {
    // Check if we have an open person, or else disable the action.
    removePersonAction_->setEnabled(!currentFile.isEmpty() && findChildren<PersonDock*>().count() > 0);
}


void MainWindow::onOpenNewPersonEditor() {
    auto* dialog = new PersonCreateDialog(this);
    dialog->show();
}

void MainWindow::onDeleteCurrentPerson() {
    // TODO
    // void* currentTab = nullptr;
    // if (currentTab == nullptr) {
    //     qWarning() << "No person is currently open, so doing nothing";
    //     return;
    // }
    //
    // auto personId = currentTab->getId();
    //
    // KMessageBox::ButtonCode result = KMessageBox::warningContinueCancel(
    //     this,
    //     i18n("You are moments away from deleting person %1. This cannot be undone.").arg(personId),
    //     i18n("Confirm deletion"),
    //     KStandardGuiItem::del()
    // );
    //
    // if (result != KMessageBox::Continue) {
    //     return;
    // }
    //
    // closeTab(getTabWidget()->currentIndex());
    //
    // // First, delete all events where the person is linked.
    // auto* eventRelationModel = DataManager::get().eventRelationsModel();
    // for (int row = eventRelationModel->rowCount() - 1; row >= 0; --row) {
    //     if (eventRelationModel->index(row, EventRelationsModel::PERSON_ID).data() == personId) {
    //         if (!eventRelationModel->removeRow(row)) {
    //             qWarning() << "Could not remove event relation at row" << row;
    //             qDebug() << "Aborting deleting person";
    //             return;
    //         }
    //     }
    // }
    // if (!eventRelationModel->submit()) {
    //     qWarning() << "Could not save event relation changes.";
    //     qDebug() << eventRelationModel->lastError();
    //     return;
    // }
    //
    // // Delete all names associated with the person.
    // auto* namesModel = DataManager::get().namesModel();
    // for (int row = namesModel->rowCount() - 1; row >= 0; --row) {
    //     if (namesModel->index(row, NamesTableModel::PERSON_ID).data() == personId) {
    //         if (!namesModel->removeRow(row)) {
    //             qWarning() << "Could not remove name at row" << row;
    //             qDebug() << "Aborting deleting person";
    //             return;
    //         }
    //     }
    // }
    // if (!namesModel->submit()) {
    //     qWarning() << "Could not save name changes.";
    //     qDebug() << namesModel->lastError();
    //     return;
    // }
    //
    // // Delete the person itself.
    // auto* singlePersonModel = DataManager::get().singlePersonModel(this, personId);
    // if (!singlePersonModel->removeRow(0)) {
    //     qWarning() << "Could not remove person";
    //     qDebug() << "Aborting deleting person";
    //     return;
    // }
    // auto* personModel = DataManager::get().peopleModel();
    // if (!personModel->submit()) {
    //     qWarning() << "Could not save person changes.";
    //     qDebug() << personModel->lastError();
    // }
}

void MainWindow::onOpenNewSourceEditor() {
    SourceEditorDialog::showDialogForNewSource(this);
}

void MainWindow::importData() {
    ImportWizard wizard(this);

    if (wizard.exec() == QDialog::Accepted) {
        qDebug() << "Import accepted";
    }
}

PersonDock* MainWindow::findDockFor(IntegerPrimaryKey personId) const {
    auto dockWidgets = findChildren<PersonDock*>();
    for (auto* personDock: std::as_const(dockWidgets)) {
        if (personDock->personId == personId) {
            return personDock;
        }
    }
    return nullptr;
}

void MainWindow::loadFile(const QString& filename, bool isNew) {
    qDebug() << "Loading file..." << filename << "new?" << isNew;
    // If there is an existing open file, close it.
    if (!currentFile.isEmpty()) {
        closeDatabase();
        currentFile.clear();
    }

    clearUi();

    // Save the file we will open and open it.
    currentFile = filename;
    recentFilesAction_->addUrl(QUrl::fromLocalFile(filename));
    openDatabase(filename, isNew);

    // Configure the docks with the proper options.
    KDDockWidgets::Config::self().setFlags(
        KDDockWidgets::Config::Flag_NativeTitleBar | KDDockWidgets::Config::Flag_HideTitleBarWhenTabsVisible |
        KDDockWidgets::Config::Flag_AllowReorderTabs | KDDockWidgets::Config::Flag_TabsHaveCloseButton |
        KDDockWidgets::Config::Flag_CloseOnlyCurrentTab | KDDockWidgets::Config::Flag_AlwaysShowTabs |
        KDDockWidgets::Config::Flag_ShowButtonsOnTabBarIfTitleBarHidden
    );

    auto* dockContainer = new KDDockWidgets::QtWidgets::MainWindow(QStringLiteral("MyMainWindow"), {}, this);
    dockPlaceholder = new KDDockPlaceholderWidget;
    dockPlaceholder->setDockContainer(dockContainer);
    dockPlaceholder->setPlaceholder(new PersonPlaceholderWidget);

    auto* central = new QWidget;
    auto* layout = new QHBoxLayout(central);
    layout->setContentsMargins({});
    layout->setSpacing(0);
    listSidebar = new ListSidebar(central);
    layout->addWidget(listSidebar);
    listSidebar->setVisible(showSidebarAction_->isChecked());
    layout->addWidget(dockPlaceholder, 1);
    setCentralWidget(central);

    listSidebar->addList(showPeopleListAction_, [this] {
        auto* dock = new PersonListDock;
        connect(dock, &PersonListDock::handlePersonSelected, this, &MainWindow::openOrSelectPerson);
        getMainDockHost()->addDockWidget(dock, KDDockWidgets::Location_OnRight);
        return dock;
    });
    listSidebar->addList(showFamiliesListAction_, [this] {
        auto* dock = new FamilyListDock;
        connect(dock, &FamilyListDock::personSelected, this, &MainWindow::openOrSelectPerson);
        getMainDockHost()->addDockWidget(dock, KDDockWidgets::Location_OnRight);
        return dock;
    });
    listSidebar->addList(showSourcesListAction_, [this] {
        auto* dock = new SourceListDock;
        getMainDockHost()->addDockWidget(dock, KDDockWidgets::Location_OnRight);
        return dock;
    });
    listSidebar->showList(showPeopleListAction_);

    syncActions();
}

void MainWindow::clearUi() {
    // The docks are only deleted later; take their actions out of the menus now.
    setActivePersonDock(nullptr);
    // Now, not later: the actions of the lists are connected to the sidebar, and the next file connects them again.
    delete listSidebar;
    // Now, not later: the next file creates docks and a dock host with the same names, and names must be unique.
    // The docks first, including floating ones and closed ones waiting to be deleted, while their host still exists.
    const auto docks = findChildren<KDDockWidgets::QtWidgets::DockWidget*>();
    for (const QPointer dock: docks) {
        delete dock.data();
    }
    delete dockPlaceholder;
    // Remove the main widget. Later: it can be the welcome screen that asked to open a file.
    auto* oldCentralWidget = takeCentralWidget();
    if (oldCentralWidget != nullptr) {
        oldCentralWidget->deleteLater();
    }
}

void MainWindow::syncActions() {
    const QList<QAction*> fileActions = {
        manageLocations_,
        addNewPersonAction_,
        addNewSourceAction_,
        showPeopleListAction_,
        showSourcesListAction_,
        showFamiliesListAction_,
        showSidebarAction_,
        importAction_,
    };
    for (auto* manageAction: fileActions) {
        manageAction->setEnabled(!currentFile.isEmpty());
    }
    closeAction_->setEnabled(!currentFile.isEmpty());

    if (currentFile.isEmpty()) {
        setWindowTitle(QStringLiteral("opa"));
    } else {
        setWindowTitle(QStringLiteral("%1 - opa").arg(currentFile));
    }
    syncRemoveAction();
}

KDDockWidgets::QtWidgets::MainWindow* MainWindow::getMainDockHost() const {
    Q_ASSERT(dockPlaceholder != nullptr);
    return dockPlaceholder->getDockContainer();
}
