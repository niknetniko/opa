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

#include <KLocalizedString>
#include <KSeparator>
#include <QHeaderView>
#include <QMessageBox>
#include <QToolBar>
#include <QTreeView>
#include <QVBoxLayout>
#include <numeric>

PersonNameTab::PersonNameTab(IntegerPrimaryKey person, QWidget* parent) : QWidget(parent) {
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

    // Create a toolbar.
    auto* nameToolbar = new QToolBar(this);
    nameToolbar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);

    addAction = new QAction(nameToolbar);
    addAction->setText(i18n("Add Name…"));
    addAction->setIcon(QIcon::fromTheme(QStringLiteral("list-add")));
    nameToolbar->addAction(addAction);

    editAction = new QAction(nameToolbar);
    editAction->setText(i18n("Edit…"));
    editAction->setIcon(QIcon::fromTheme(QStringLiteral("edit-entry")));
    editAction->setEnabled(false);
    nameToolbar->addAction(editAction);

    removeAction = new QAction(nameToolbar);
    removeAction->setText(i18n("Delete"));
    removeAction->setIcon(QIcon::fromTheme(QStringLiteral("edit-delete")));
    removeAction->setEnabled(false);
    nameToolbar->addAction(removeAction);

    nameToolbar->addSeparator();

    upAction = new QAction(nameToolbar);
    upAction->setText(i18n("Move Up"));
    upAction->setIcon(QIcon::fromTheme(QStringLiteral("go-up")));
    upAction->setEnabled(false);
    nameToolbar->addAction(upAction);

    downAction = new QAction(nameToolbar);
    downAction->setText(i18n("Move Down"));
    downAction->setIcon(QIcon::fromTheme(QStringLiteral("go-down")));
    downAction->setEnabled(false);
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

    // Connect the buttons and stuff.
    connect(addAction, &QAction::triggered, this, &PersonNameTab::onAddNewName);
    connect(editAction, &QAction::triggered, this, &PersonNameTab::onEditSelectedName);
    connect(removeAction, &QAction::triggered, this, &PersonNameTab::onRemoveSelectedName);
    connect(upAction, &QAction::triggered, this, &PersonNameTab::onMoveSelectedNameUp);
    connect(downAction, &QAction::triggered, this, &PersonNameTab::onMoveSelectedNameDown);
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
