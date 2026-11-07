/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "database/schema.h"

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
 */
class PersonEventTab : public QWidget {
    Q_OBJECT

public:
    explicit PersonEventTab(IntegerPrimaryKey person, QWidget* parent);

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
    [[nodiscard]] QToolBar* createToolbar();
    [[nodiscard]] QMenu* createViewMenu(QWidget* parent);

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
