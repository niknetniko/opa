/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "database/schema.h"

#include <QWidget>
#include <optional>

struct PersonEventEntity;
class QAction;
class QTreeView;
class PersonEventTabModel;

class PersonEventTab : public QWidget {
    Q_OBJECT

public:
    explicit PersonEventTab(IntegerPrimaryKey person, QWidget* parent);

public Q_SLOTS:
    /**
     * Called when an event is selected in the table.
     */
    void onEventSelected() const;

    /**
     * Initiate adding a new name.
     */
    void onAddNewEvent();

    /**
     * Initiate editing the currently selected name.
     */
    void onEditSelectedEvent();

    /**
     * Remove the currently selected name.
     */
    void onRemoveSelectedEvent() const;

    /**
     * Unlink the selected event.
     */
    void onUnlinkSelectedEvent();

    /**
     * Link an existing event.
     */
    void onLinkExistingEvent();

private:
    IntegerPrimaryKey person;

    QAction* addAction;
    QAction* removeAction;
    QAction* linkAction;
    QAction* unlinkAction;
    QAction* editAction;

    QTreeView* treeView;
    PersonEventTabModel* baseModel;

    [[nodiscard]] std::optional<PersonEventEntity> selectedEvent() const;
};
