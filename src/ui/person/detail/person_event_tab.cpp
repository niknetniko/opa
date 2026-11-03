/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "person_event_tab.h"

#include "database/event/event_repository.h"
#include "model/object_tree_model.h"
#include "model/object_view_state_saver.h"
#include "person_event_tab_model.h"
#include "ui/event/event_chooser.h"
#include "ui/event/event_editor_dialog.h"

#include <KLocalizedString>
#include <QAbstractButton>
#include <QHeaderView>
#include <QMessageBox>
#include <QToolBar>
#include <QTreeView>
#include <QVBoxLayout>

PersonEventTab::PersonEventTab(const IntegerPrimaryKey person, QWidget* parent) : QWidget(parent) {
    this->person = person;
    this->baseModel = new PersonEventTabModel(person, this);

    this->treeView = new QTreeView(this);
    treeView->setModel(this->baseModel);
    treeView->setEditTriggers(QAbstractItemView::NoEditTriggers);
    treeView->setSelectionBehavior(QAbstractItemView::SelectRows);
    treeView->setUniformRowHeights(true);

    // Change resizes.
    treeView->header()->setSortIndicatorClearable(false);
    treeView->expandAll();
    new ObjectViewStateMaintainer(treeView);

    // Handle a naming being selected.
    connect(treeView->selectionModel(), &QItemSelectionModel::selectionChanged, this, &PersonEventTab::onEventSelected);
    // Clear the selection when the model is reset.
    //  TODO: is this a bug in Qt?
    connect(treeView->model(), &QAbstractItemModel::modelReset, this, &PersonEventTab::onEventSelected);
    // Edit a name on double-click.
    connect(treeView, &QTreeView::doubleClicked, this, &PersonEventTab::onEditSelectedEvent);

    // Create a toolbar.
    auto* toolbar = new QToolBar(this);

    addAction = new QAction(toolbar);
    addAction->setText(i18n("Add new event"));
    addAction->setIcon(QIcon::fromTheme(QStringLiteral("list-add")));
    toolbar->addAction(addAction);

    editAction = new QAction(toolbar);
    editAction->setText(i18n("Edit event"));
    editAction->setIcon(QIcon::fromTheme(QStringLiteral("edit-entry")));
    editAction->setEnabled(false);
    toolbar->addAction(editAction);

    removeAction = new QAction(toolbar);
    removeAction->setText(i18n("Remove event"));
    removeAction->setIcon(QIcon::fromTheme(QStringLiteral("edit-delete")));
    removeAction->setEnabled(false);
    toolbar->addAction(removeAction);

    linkAction = new QAction(toolbar);
    linkAction->setText(i18n("Link event"));
    linkAction->setIcon(QIcon::fromTheme(QStringLiteral("insert-link")));
    toolbar->addAction(linkAction);

    unlinkAction = new QAction(toolbar);
    unlinkAction->setText(i18n("Unlink event"));
    unlinkAction->setIcon(QIcon::fromTheme(QStringLiteral("remove-link")));
    unlinkAction->setEnabled(false);
    toolbar->addAction(unlinkAction);

    // Add them together.
    auto* container = new QVBoxLayout(this);
    container->addWidget(toolbar);
    container->addWidget(treeView);

    // Connect the buttons and stuff.
    connect(addAction, &QAction::triggered, this, &PersonEventTab::onAddNewEvent);
    connect(editAction, &QAction::triggered, this, &PersonEventTab::onEditSelectedEvent);
    connect(removeAction, &QAction::triggered, this, &PersonEventTab::onRemoveSelectedEvent);
    connect(unlinkAction, &QAction::triggered, this, &PersonEventTab::onUnlinkSelectedEvent);
    connect(linkAction, &QAction::triggered, this, &PersonEventTab::onLinkExistingEvent);
}

void PersonEventTab::onEventSelected() const {
    const bool hasEventSelection = this->selectedEvent().has_value();
    this->editAction->setEnabled(hasEventSelection);
    this->removeAction->setEnabled(hasEventSelection);
    this->unlinkAction->setEnabled(hasEventSelection);
}

void PersonEventTab::onAddNewEvent() {
    EventEditorDialog::showDialogForNewEvent(person, this);
}

void PersonEventTab::onEditSelectedEvent() {
    const auto event = this->selectedEvent();
    if (!event) {
        return;
    }

    EventEditorDialog::showDialogForExistingEvent(event->id, event->role, event->relationId, person, this);
}

void PersonEventTab::onRemoveSelectedEvent() const {
    const auto event = this->selectedEvent();
    if (!event) {
        return;
    }

    // Look up where it is linked.
    const EventRepository repo;
    const auto usedCount = repo.findRelationsForEvent(event->id).size();

    QMessageBox confirmationBox;
    confirmationBox.setStandardButtons(QMessageBox::Ok | QMessageBox::Cancel);
    confirmationBox.setText(i18n("Delete this event?"));
    confirmationBox.button(QMessageBox::Ok)->setText(i18n("Delete event"));
    confirmationBox.setIcon(QMessageBox::Question);
    if (usedCount == 1) {
        confirmationBox.setInformativeText(i18n("This event is not linked to anybody else."));
        confirmationBox.setDefaultButton(QMessageBox::Ok);
    } else {
        confirmationBox.setInformativeText(
            i18np("This event is linked to one other person", "This event is linked to %1 other people", usedCount)
        );
        confirmationBox.setDefaultButton(QMessageBox::Cancel);
    }

    if (confirmationBox.exec() != QMessageBox::Ok) {
        return;
    }

    qDebug() << "Will delete event with ID " << event->id;
    if (!repo.deleteEvent(event->id)) {
        qWarning() << "Could not delete event" << event->id;
    }
}

void PersonEventTab::onUnlinkSelectedEvent() {
    const auto event = this->selectedEvent();
    if (!event) {
        return;
    }

    QMessageBox confirmationBox;
    confirmationBox.setStandardButtons(QMessageBox::Ok | QMessageBox::Cancel);
    confirmationBox.setText(i18n("Unlink this event?"));
    confirmationBox.setInformativeText(
        i18n("This will remove the event from this person, but the event itself will not be deleted.")
    );
    confirmationBox.button(QMessageBox::Ok)->setText(i18n("Unlink event"));
    confirmationBox.setIcon(QMessageBox::Question);
    confirmationBox.setDefaultButton(QMessageBox::Ok);

    if (confirmationBox.exec() != QMessageBox::Ok) {
        return;
    }

    if (const EventRepository repo; !repo.deleteEventRelation(event->relationId)) {
        qWarning() << "Could not unlink event relation" << event->relationId;
    }
}

void PersonEventTab::onLinkExistingEvent() {
    // TODO: allow setting the role of this link!
    const auto selectedEvent = EventChooser::selectEventAndRole(this);
    if (!selectedEvent.isValid()) {
        return;
    }

    if (const EventRepository repo;
        !repo.insertEventRelation(selectedEvent.eventId.toLongLong(), person, selectedEvent.role).has_value()) {
        QMessageBox::warning(
            this,
            tr("Could not link event"),
            tr("Problem inserting new event relation into database.")
        );
        qDebug() << "Could not insert event relation for some reason";
    }
}


std::optional<PersonEventEntity> PersonEventTab::selectedEvent() const {
    // Make a copy so the data stays valid after the model is updated
    if (const auto* event = baseModel->itemAt(treeView->selectionModel()->selectedRows().value(0))) {
        return *event;
    }
    return std::nullopt;
}
