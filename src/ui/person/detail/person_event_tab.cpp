/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "person_event_tab.h"

#include "database/event/event_repository.h"
#include "model/model_utils.h"
#include "model/object_view_state_saver.h"
#include "person_event_tab_model.h"
#include "ui/event/event_chooser.h"
#include "ui/event/event_editor_dialog.h"

#include <KActionCollection>
#include <KLocalizedString>
#include <KSeparator>
#include <KXMLGUIFactory>
#include <QAbstractButton>
#include <QActionGroup>
#include <QHeaderView>
#include <QMenu>
#include <QMessageBox>
#include <QSortFilterProxyModel>
#include <QToolBar>
#include <QToolButton>
#include <QTreeView>
#include <QVBoxLayout>

using namespace Qt::Literals::StringLiterals;
using Grouping = PersonEventTabModel::Grouping;

namespace {
struct GroupingOption {
    Grouping grouping;
    QString actionName;
    QString text;
};

QList<GroupingOption> groupingOptions() {
    return {
        {Grouping::None, u"person_events_group_none"_s, i18nc("@item:inmenu group events by", "None")},
        {Grouping::Role, u"person_events_group_role"_s, i18nc("@item:inmenu group events by", "Role")},
        {Grouping::Type, u"person_events_group_type"_s, i18nc("@item:inmenu group events by", "Event Type")},
    };
}

QString showOtherRolesActionName() {
    return u"person_events_show_other_roles"_s;
}
}

PersonEventTab::PersonEventTab(const IntegerPrimaryKey person, QWidget* parent) : QWidget(parent), person(person) {
    setComponentName(u"opa"_s, i18n("opa"));
    setXMLFile(u"person_event_tab.rc"_s);

    baseModel = new PersonEventTabModel(person, this);

    auto* sortModel = new QSortFilterProxyModel(this);
    sortModel->setSourceModel(baseModel);
    sortModel->setSortRole(SortRole);

    treeView = new QTreeView(this);
    treeView->setModel(sortModel);
    treeView->setEditTriggers(QAbstractItemView::NoEditTriggers);
    treeView->setSelectionBehavior(QAbstractItemView::SelectRows);
    treeView->setUniformRowHeights(true);
    treeView->setRootIsDecorated(baseModel->grouping() != Grouping::None);
    treeView->setAlternatingRowColors(true);
    treeView->setSortingEnabled(true);
    treeView->sortByColumn(PersonEventTabModel::DATE, Qt::AscendingOrder);
    auto* header = treeView->header();
    header->setSortIndicatorClearable(false);
    header->setSectionResizeMode(PersonEventTabModel::ID, QHeaderView::ResizeToContents);
    header->setSectionResizeMode(PersonEventTabModel::DATE, QHeaderView::ResizeToContents);
    new ObjectViewStateMaintainer(treeView);

    connect(treeView->selectionModel(), &QItemSelectionModel::selectionChanged, this, &PersonEventTab::onEventSelected);
    // A reset clears the selection without emitting selectionChanged.
    connect(sortModel, &QAbstractItemModel::modelReset, this, &PersonEventTab::onEventSelected);
    connect(sortModel, &QAbstractItemModel::modelReset, this, &PersonEventTab::updateGroupRows);
    // Sorting moves the group rows, and a span belongs to a row number.
    connect(sortModel, &QAbstractItemModel::layoutChanged, this, &PersonEventTab::updateGroupRows);
    connect(treeView, &QTreeView::doubleClicked, this, &PersonEventTab::onEditSelectedEvent);
    // The model loaded its events before the view existed.
    updateGroupRows();

    // The toolbar and the list fill the tab, so the frame of the tab is their only border.
    treeView->setFrameShape(QFrame::NoFrame);
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins({});
    layout->setSpacing(0);
    createEditActions();
    createViewActions();
    layout->addWidget(createToolbar());
    layout->addWidget(new KSeparator(Qt::Horizontal, this));
    layout->addWidget(treeView);
}

PersonEventTab::~PersonEventTab() {
    // The main window does not know when a tab is deleted, so the tab takes its actions out of the menus itself.
    if (auto* guiFactory = factory()) {
        guiFactory->removeClient(this);
    }
}

void PersonEventTab::createEditActions() {
    auto* collection = actionCollection();
    const auto create =
        [collection](const QString& name, const QString& icon, const QString& text, const QString& iconText) {
            auto* action = collection->addAction(name);
            action->setIcon(QIcon::fromTheme(icon));
            action->setText(text);
            action->setIconText(iconText);
            return action;
        };

    addAction =
        create(u"person_events_add"_s, u"list-add"_s, i18n("Add Event…"), i18nc("@action:button", "Add Event…"));
    connect(addAction, &QAction::triggered, this, &PersonEventTab::onAddNewEvent);

    editAction =
        create(u"person_events_edit"_s, u"edit-entry"_s, i18n("Edit Event…"), i18nc("@action:button", "Edit…"));
    connect(editAction, &QAction::triggered, this, &PersonEventTab::onEditSelectedEvent);

    removeAction =
        create(u"person_events_delete"_s, u"edit-delete"_s, i18n("Delete Event"), i18nc("@action:button", "Delete"));
    connect(removeAction, &QAction::triggered, this, &PersonEventTab::onRemoveSelectedEvent);

    linkAction = create(
        u"person_events_link"_s,
        u"insert-link"_s,
        i18n("Link Existing Event…"),
        i18nc("@action:button", "Link Existing…")
    );
    connect(linkAction, &QAction::triggered, this, &PersonEventTab::onLinkExistingEvent);

    unlinkAction =
        create(u"person_events_unlink"_s, u"remove-link"_s, i18n("Unlink Event"), i18nc("@action:button", "Unlink"));
    connect(unlinkAction, &QAction::triggered, this, &PersonEventTab::onUnlinkSelectedEvent);

    // Nothing is selected yet.
    onEventSelected();

    // The same actions on a right click; a right click also selects the row.
    auto* separator = new QAction(this);
    separator->setSeparator(true);
    treeView->setContextMenuPolicy(Qt::ActionsContextMenu);
    treeView->addActions({editAction, unlinkAction, removeAction, separator, addAction, linkAction});
}

QToolBar* PersonEventTab::createToolbar() {
    auto* toolbar = new QToolBar(this);
    toolbar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);

    toolbar->addAction(addAction);
    toolbar->addAction(editAction);
    toolbar->addAction(removeAction);
    toolbar->addSeparator();
    toolbar->addAction(linkAction);
    toolbar->addAction(unlinkAction);

    // Push the view options to the right.
    auto* spacer = new QWidget(toolbar);
    spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    toolbar->addWidget(spacer);

    auto* viewButton = new QToolButton(toolbar);
    viewButton->setText(i18n("View"));
    viewButton->setIcon(QIcon::fromTheme(u"view-filter"_s));
    viewButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    viewButton->setPopupMode(QToolButton::InstantPopup);
    viewButton->setMenu(createViewMenu(viewButton));
    toolbar->addWidget(viewButton);

    return toolbar;
}

void PersonEventTab::createViewActions() {
    auto* collection = actionCollection();

    auto* groupingActions = new QActionGroup(this);
    for (const auto& [grouping, name, text]: groupingOptions()) {
        auto* action = collection->addAction(name);
        action->setText(text);
        action->setCheckable(true);
        action->setChecked(baseModel->grouping() == grouping);
        groupingActions->addAction(action);
        connect(action, &QAction::triggered, this, [this, grouping] {
            // The groups of another grouping are all new, so all of them are expanded.
            shownGroups.clear();
            baseModel->setGrouping(grouping);
            treeView->setRootIsDecorated(grouping != Grouping::None);
        });
    }

    auto* otherRolesAction = collection->addAction(showOtherRolesActionName());
    otherRolesAction->setText(i18n("Show All Roles"));
    otherRolesAction->setToolTip(i18n(
        "Also show events where this person is not the main person or a partner, for example as a witness or "
        "a parent."
    ));
    otherRolesAction->setCheckable(true);
    otherRolesAction->setChecked(baseModel->isShowingOtherRoles());
    connect(otherRolesAction, &QAction::toggled, baseModel, &PersonEventTabModel::setShowingOtherRoles);
}

QMenu* PersonEventTab::createViewMenu(QWidget* parent) const {
    auto* menu = new QMenu(parent);
    menu->setToolTipsVisible(true);

    auto* groupByMenu = menu->addMenu(i18n("Group By"));
    for (const auto& option: groupingOptions()) {
        groupByMenu->addAction(actionCollection()->action(option.actionName));
    }
    menu->addAction(actionCollection()->action(showOtherRolesActionName()));

    return menu;
}

void PersonEventTab::updateGroupRows() {
    const auto* model = treeView->model();
    QSet<QString> groups;
    for (int row = 0; row < model->rowCount(); ++row) {
        const auto index = model->index(row, 0);
        const bool isGroup = baseModel->groupAt(mapToSourceModel(index)) != nullptr;
        // A group row only has a name, so it can use the whole row.
        treeView->setFirstColumnSpanned(row, {}, isGroup);
        if (!isGroup) {
            continue;
        }

        const auto key = index.data(IdentifierRole).toString();
        if (!shownGroups.contains(key)) {
            treeView->expand(index);
        }
        groups.insert(key);
    }
    shownGroups = groups;
}

void PersonEventTab::onEventSelected() const {
    const bool hasEventSelection = selectedEvent().has_value();
    editAction->setEnabled(hasEventSelection);
    removeAction->setEnabled(hasEventSelection);
    unlinkAction->setEnabled(hasEventSelection);
}

void PersonEventTab::onAddNewEvent() {
    EventEditorDialog::showDialogForNewEvent(person, this);
}

void PersonEventTab::onEditSelectedEvent() {
    const auto event = selectedEvent();
    if (!event) {
        return;
    }

    EventEditorDialog::showDialogForExistingEvent(event->id, event->role, event->relationId, person, this);
}

void PersonEventTab::onRemoveSelectedEvent() const {
    const auto event = selectedEvent();
    if (!event) {
        return;
    }

    // A person can take part in an event with several roles, so count people, not links.
    const EventRepository repo;
    QSet<IntegerPrimaryKey> otherPeople;
    for (const auto& relation: repo.findRelationsForEvent(event->id)) {
        if (relation.personId != person) {
            otherPeople.insert(relation.personId);
        }
    }

    QMessageBox confirmationBox;
    confirmationBox.setStandardButtons(QMessageBox::Ok | QMessageBox::Cancel);
    confirmationBox.setText(i18n("Delete this event?"));
    confirmationBox.button(QMessageBox::Ok)->setText(i18n("Delete event"));
    confirmationBox.setIcon(QMessageBox::Question);
    if (otherPeople.isEmpty()) {
        confirmationBox.setInformativeText(i18n("This event is not linked to anybody else."));
        confirmationBox.setDefaultButton(QMessageBox::Ok);
    } else {
        confirmationBox.setInformativeText(i18np(
            "This event is also linked to one other person.",
            "This event is also linked to %1 other people.",
            otherPeople.size()
        ));
        confirmationBox.setDefaultButton(QMessageBox::Cancel);
    }

    if (confirmationBox.exec() != QMessageBox::Ok) {
        return;
    }

    if (!repo.deleteEvent(event->id)) {
        qWarning() << "Could not delete event" << event->id;
    }
}

void PersonEventTab::onUnlinkSelectedEvent() {
    const auto event = selectedEvent();
    if (!event) {
        return;
    }

    QMessageBox confirmationBox;
    confirmationBox.setStandardButtons(QMessageBox::Ok | QMessageBox::Cancel);
    confirmationBox.setText(i18n("Unlink this event?"));
    confirmationBox.setInformativeText(
        i18n("This will remove the event from this person, but the event itself will not be deleted.")
    );
    confirmationBox.button(QMessageBox::Ok)->setText(i18n("Unlink"));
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
            i18n("Could not link event"),
            i18n("Problem inserting new event relation into database.")
        );
    }
}

const PersonEventTabModel* PersonEventTab::model() const {
    return baseModel;
}

std::optional<PersonEventEntity> PersonEventTab::selectedEvent() const {
    // A copy, so it stays valid when the model reloads.
    if (const auto* event = itemFromIndex<PersonEventTabModel>(treeView->selectionModel()->selectedRows().value(0))) {
        return *event;
    }
    return std::nullopt;
}
