/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "database/schema.h"

#include <KXMLGUIClient>
#include <QWidget>


class PersonNameTabModel;
class QAction;
class QTreeView;
class QItemSelection;
class QAbstractItemModel;

/**
 * Tab for displaying and managing the names of a given person.
 *
 * While the tab is active, the main window merges its actions into the global menus (see person_name_tab.rc).
 * The buttons in the tab use the same actions.
 */
class PersonNameTab : public QWidget, public KXMLGUIClient {
    Q_OBJECT

public:
    explicit PersonNameTab(IntegerPrimaryKey person, QWidget* parent);

    ~PersonNameTab() override;

    [[nodiscard]] const PersonNameTabModel* model() const;

public Q_SLOTS:
    /**
     * Called when a name is selected in the table.
     *
     * @param selected The selection (can only be one at a time).
     */
    void onNameSelected(const QItemSelection& selected) const;

    /**
     * Initiate adding a new name.
     */
    void onAddNewName();

    /**
     * Initiate editing the currently selected name.
     */
    void onEditSelectedName();

    /**
     * Remove the currently selected name.
     */
    void onRemoveSelectedName() const;

    /**
     * Move the selected name down one row.
     */
    void onMoveSelectedNameDown() const;

    /**
     * Move the selected name up one row.
     */
    void onMoveSelectedNameUp() const;

private:
    /**
     * Create the actions on names and add them to the action collection. The menus show their text, the buttons in
     * the tab their shorter icon text.
     */
    void createActions();

    IntegerPrimaryKey person;

    QAction* addAction = nullptr;
    QAction* removeAction = nullptr;
    QAction* editAction = nullptr;
    QAction* upAction = nullptr;
    QAction* downAction = nullptr;

    QTreeView* treeView = nullptr;
    PersonNameTabModel* baseModel = nullptr;

    /**
     * Move a name from one row to another row.
     *
     * @param sourceRow The original, current row in the tree view.
     * @param destinationRow The destination row in the tree view.
     */
    void moveSelectedNameToPosition(int sourceRow, int destinationRow) const;
};
