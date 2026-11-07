/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "database/schema.h"

#include <KXMLGUIClient>
#include <QSet>
#include <QWidget>
#include <optional>

struct PersonEventEntity;
class QAction;
class QMenu;
class QToolBar;
class QTreeView;
class PersonEventTabModel;

/**
 * The events of a person, as a tab of the person view.
 *
 * While the tab is active, the main window merges its actions into the global menus (see person_event_tab.rc).
 * The buttons in the tab use the same actions.
 */
class PersonEventTab : public QWidget, public KXMLGUIClient {
    Q_OBJECT

public:
    explicit PersonEventTab(IntegerPrimaryKey person, QWidget* parent);

    ~PersonEventTab() override;

    [[nodiscard]] const PersonEventTabModel* model() const;

public Q_SLOTS:
    /**
     * Enable the actions that need a selected event.
     */
    void onEventSelected() const;

    /**
     * Open the editor for a new event of this person.
     */
    void onAddNewEvent();

    /**
     * Open the editor for the selected event.
     */
    void onEditSelectedEvent();

    /**
     * Delete the selected event, for everyone linked to it, after confirmation.
     */
    void onRemoveSelectedEvent() const;

    /**
     * Remove this person from the selected event, after confirmation. The event itself stays.
     */
    void onUnlinkSelectedEvent();

    /**
     * Link this person to an existing event.
     */
    void onLinkExistingEvent();

private:
    /**
     * Create the actions on events and add them to the action collection. The menus show their text, the buttons in
     * the tab their shorter icon text.
     */
    void createEditActions();

    [[nodiscard]] QToolBar* createToolbar();

    /**
     * Create the view options and add them to the action collection.
     */
    void createViewActions();

    /**
     * The menu of the View button in the tab, with the actions of the action collection.
     */
    [[nodiscard]] QMenu* createViewMenu(QWidget* parent) const;

    /**
     * After the rows changed: let group rows span all columns, and expand the groups that were not shown before.
     * Groups that were already shown keep the state the user gave them.
     */
    void updateGroupRows();

    [[nodiscard]] std::optional<PersonEventEntity> selectedEvent() const;

    IntegerPrimaryKey person;

    QAction* addAction = nullptr;
    QAction* editAction = nullptr;
    QAction* removeAction = nullptr;
    QAction* linkAction = nullptr;
    QAction* unlinkAction = nullptr;

    QTreeView* treeView = nullptr;
    PersonEventTabModel* baseModel = nullptr;

    /**
     * The identifiers of the groups shown after the last update.
     */
    QSet<QString> shownGroups;
};
