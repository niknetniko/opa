/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "person_name_tab.h"

#include "database/name/name_repository.h"
#include "database/name/names.h"
#include "model/model_utils.h"
#include "person_name_tab_model.h"
#include "ui/name/name_editor_dialog.h"

#include <KActionCollection>
#include <KLocalizedString>
#include <KSeparator>
#include <KXMLGUIFactory>
#include <QHeaderView>
#include <QMessageBox>
#include <QToolBar>
#include <QTreeView>
#include <QVBoxLayout>
#include <numeric>

using namespace Qt::Literals::StringLiterals;

PersonNameTab::PersonNameTab(IntegerPrimaryKey person, QWidget* parent) : QWidget(parent) {
    setComponentName(u"opa"_s, i18n("opa"));
    setXMLFile(u"person_name_tab.rc"_s);

    this->person = person;
    this->baseModel = new PersonNameTabModel(person, this);

    this->treeView = new QTreeView(this);
    treeView->setModel(baseModel);
    treeView->setEditTriggers(QAbstractItemView::NoEditTriggers);
    treeView->setSelectionBehavior(QAbstractItemView::SelectRows);
    treeView->setUniformRowHeights(true);
    treeView->setRootIsDecorated(false);
    treeView->setAlternatingRowColors(true);
    // The rows are in the order of the names, which the user changes with Move Up and Move Down.
    treeView->setSortingEnabled(false);
    treeView->header()->setSectionResizeMode(PersonNameTabModel::ID, QHeaderView::ResizeToContents);

    connect(treeView->selectionModel(), &QItemSelectionModel::selectionChanged, this, &PersonNameTab::onNameSelected);
    // A reset clears the selection without emitting selectionChanged.
    connect(treeView->model(), &QAbstractItemModel::modelReset, this, [this] { this->onNameSelected({}); });
    connect(treeView, &QTreeView::doubleClicked, this, &PersonNameTab::onEditSelectedName);

    createActions();

    auto* nameToolbar = new QToolBar(this);
    nameToolbar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    nameToolbar->addAction(addAction);
    nameToolbar->addAction(editAction);
    nameToolbar->addAction(removeAction);
    nameToolbar->addSeparator();
    nameToolbar->addAction(upAction);
    nameToolbar->addAction(downAction);

    // Add them together.
    // The toolbar and the list fill the tab, so the frame of the tab is their only border.
    treeView->setFrameShape(QFrame::NoFrame);
    auto* container = new QVBoxLayout(this);
    container->setContentsMargins({});
    container->setSpacing(0);
    container->addWidget(nameToolbar);
    container->addWidget(new KSeparator(Qt::Horizontal, this));
    container->addWidget(treeView);
}

PersonNameTab::~PersonNameTab() {
    // The main window does not know when a tab is deleted, so the tab takes its actions out of the menus itself.
    if (auto* guiFactory = factory()) {
        guiFactory->removeClient(this);
    }
}

void PersonNameTab::createActions() {
    auto* collection = actionCollection();
    const auto create =
        [collection](const QString& name, const QString& icon, const QString& text, const QString& iconText) {
            auto* action = collection->addAction(name);
            action->setIcon(QIcon::fromTheme(icon));
            action->setText(text);
            action->setIconText(iconText);
            return action;
        };

    addAction = create(u"person_names_add"_s, u"list-add"_s, i18n("Add Name…"), i18nc("@action:button", "Add Name…"));
    connect(addAction, &QAction::triggered, this, &PersonNameTab::onAddNewName);

    editAction = create(u"person_names_edit"_s, u"edit-entry"_s, i18n("Edit Name…"), i18nc("@action:button", "Edit…"));
    connect(editAction, &QAction::triggered, this, &PersonNameTab::onEditSelectedName);

    removeAction =
        create(u"person_names_delete"_s, u"edit-delete"_s, i18n("Delete Name"), i18nc("@action:button", "Delete"));
    connect(removeAction, &QAction::triggered, this, &PersonNameTab::onRemoveSelectedName);

    upAction = create(u"person_names_move_up"_s, u"go-up"_s, i18n("Move Name Up"), i18nc("@action:button", "Move Up"));
    connect(upAction, &QAction::triggered, this, &PersonNameTab::onMoveSelectedNameUp);

    downAction =
        create(u"person_names_move_down"_s, u"go-down"_s, i18n("Move Name Down"), i18nc("@action:button", "Move Down"));
    connect(downAction, &QAction::triggered, this, &PersonNameTab::onMoveSelectedNameDown);

    // Nothing is selected yet.
    onNameSelected({});

    // The same actions on a right click; a right click also selects the row.
    auto* separator = new QAction(this);
    separator->setSeparator(true);
    treeView->setContextMenuPolicy(Qt::ActionsContextMenu);
    treeView->addActions({editAction, removeAction, upAction, downAction, separator, addAction});
}

void PersonNameTab::onNameSelected(const QItemSelection& selected) const {
    if (selected.isEmpty()) {
        this->editAction->setEnabled(false);
        this->removeAction->setEnabled(false);
        this->downAction->setEnabled(false);
        this->upAction->setEnabled(false);
        return;
    }

    this->editAction->setEnabled(true);

    // The rows are in the order of the names, so the first row is the primary name.
    const int row = selected.indexes().first().row();
    const int rowCount = treeView->model()->rowCount();

    // Do not allow removal of the primary name.
    this->removeAction->setEnabled(row > 0);
    // Do not allow moving the first name up.
    this->upAction->setEnabled(row > 0);
    // Do not allow moving the last name down.
    this->downAction->setEnabled(row < rowCount - 1);
}

const PersonNameTabModel* PersonNameTab::model() const {
    return baseModel;
}

void PersonNameTab::onAddNewName() {
    const NameRepository nameRepo;
    const int nextSort = treeView->model()->rowCount() + 1;
    const auto newNameId = nameRepo.insertName(this->person, nextSort);
    if (!newNameId.has_value()) {
        QMessageBox::warning(this, i18n("Could not insert name"), i18n("Problem inserting new name into database."));
        return;
    }

    NameEditorDialog::showDialogForNewName(*newNameId, this);
}

void PersonNameTab::onEditSelectedName() {
    const auto* name = itemFromIndex<PersonNameTabModel>(treeView->selectionModel()->selectedIndexes().value(0));
    if (!name) {
        return;
    }

    NameEditorDialog::showDialogForExistingName(name->id, this);
}

void PersonNameTab::onRemoveSelectedName() const {
    const auto* name = itemFromIndex<PersonNameTabModel>(treeView->selectionModel()->selectedIndexes().value(0));
    if (!name) {
        return;
    }

    const NameRepository nameRepo;
    if (!nameRepo.deleteName(name->id)) {
        qWarning() << "Could not remove name" << name->id;
    }
}

void PersonNameTab::onMoveSelectedNameDown() const {
    const auto* selection = treeView->selectionModel();
    if (!selection->hasSelection()) {
        return;
    }

    Q_ASSERT(selection->selectedRows().size() == 1);
    const auto selectRow = selection->selectedRows().first().row();
    const auto newRow = selectRow + 1;
    moveSelectedNameToPosition(selectRow, newRow);
}

void PersonNameTab::onMoveSelectedNameUp() const {
    const auto* selection = treeView->selectionModel();
    if (!selection->hasSelection()) {
        return;
    }

    Q_ASSERT(selection->selectedRows().size() == 1);
    const auto selectRow = selection->selectedRows().first().row();
    const auto newRow = selectRow - 1;
    moveSelectedNameToPosition(selectRow, newRow);
}

void PersonNameTab::moveSelectedNameToPosition(const int sourceRow, const int destinationRow) const {
    Q_ASSERT(sourceRow >= 0 && sourceRow < this->baseModel->rowCount());
    Q_ASSERT(destinationRow >= 0 && destinationRow < this->baseModel->rowCount());

    QVector<int> sortValues(this->baseModel->rowCount());
    std::ranges::iota(sortValues, 1);
    std::swap(sortValues[sourceRow], sortValues[destinationRow]);

    const NameRepository nameRepo;
    for (int row = 0; row < this->baseModel->rowCount(); ++row) {
        const auto nameId = this->baseModel->itemAt(this->baseModel->index(row, 0))->id;
        if (!nameRepo.updateNameSort(nameId, sortValues[row])) {
            qWarning() << "Could not update sort for name" << nameId;
        }
    }

    treeView->selectionModel()->select(
        this->baseModel->index(destinationRow, 0),
        QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows
    );
}
