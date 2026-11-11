/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "family_list_dock.h"

#include "family_list_dock_model.h"
#include "model/model_utils.h"
#include "model/object_view_state_saver.h"
#include "widgets/formatted_identifier_delegate.h"

#include <KLocalizedString>
#include <QHeaderView>
#include <QLineEdit>
#include <QSortFilterProxyModel>
#include <QVBoxLayout>

FamilyListWidget::FamilyListWidget(QWidget* parent) : QWidget(parent) {
    auto* familyModel = new FamilyListDockModel(this);

    auto* filtered = new QSortFilterProxyModel(this);
    filtered->setSourceModel(familyModel);
    filtered->setFilterKeyColumn(FamilyListDockModel::DISPLAY_NAME);
    filtered->setFilterCaseSensitivity(Qt::CaseInsensitive);
    filtered->setRecursiveFilteringEnabled(true);

    auto* searchBox = new QLineEdit(this);
    searchBox->setPlaceholderText(i18n("Search.."));
    searchBox->setClearButtonEnabled(true);
    connect(searchBox, &QLineEdit::textEdited, filtered, &QSortFilterProxyModel::setFilterFixedString);

    treeView = new QTreeView(this);
    treeView->setModel(filtered);
    treeView->setSelectionBehavior(QTreeView::SelectRows);
    treeView->setSelectionMode(QTreeView::SingleSelection);
    treeView->setSortingEnabled(true);
    treeView->setEditTriggers(QAbstractItemView::NoEditTriggers);
    treeView->header()->setSectionResizeMode(FamilyListDockModel::DISPLAY_NAME, QHeaderView::Stretch);
    treeView->setItemDelegateForColumn(
        FamilyListDockModel::PERSON_ID,
        new FormattedIdentifierDelegate(treeView, FormattedIdentifierDelegate::PERSON)
    );
    treeView->setItemDelegateForColumn(
        FamilyListDockModel::EVENT_ID,
        new FormattedIdentifierDelegate(treeView, FormattedIdentifierDelegate::EVENT)
    );
    treeView->setUniformRowHeights(true);
    treeView->expandToDepth(1);
    stateMaintainer = new ObjectViewStateMaintainer(treeView);

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(searchBox);
    layout->addWidget(treeView);

    connect(
        treeView->selectionModel(),
        &QItemSelectionModel::selectionChanged,
        this,
        &FamilyListWidget::handleSelectedNewRow
    );
}

void FamilyListWidget::handleSelectedNewRow(const QItemSelection& selected) {
    // Restoring the selection after a reload is not a new selection.
    if (selected.empty() || stateMaintainer->isRestoring()) {
        return;
    }

    const auto source = mapToSourceModel(selected.indexes().first());
    const auto* sourceModel = qobject_cast<const FamilyListDockModel*>(source.model());
    if (!sourceModel) {
        return;
    }

    if (const auto* row = sourceModel->itemAt(source)) {
        Q_EMIT personSelected(row->personId);
    } else if (const auto* group = sourceModel->groupAt(source)) {
        if (const auto family = FamilyKey::fromString(group->key.toString())) {
            Q_EMIT familySelected(*family);
        }
    }
}

FamilyListDock::FamilyListDock() :
    DockWidget(QStringLiteral("Families"), KDDockWidgets::DockWidgetOption_DeleteOnClose) {
    auto* widget = new FamilyListWidget(this);
    setWidget(widget);
    connect(widget, &FamilyListWidget::familySelected, this, &FamilyListDock::familySelected);
    connect(widget, &FamilyListWidget::personSelected, this, &FamilyListDock::personSelected);
}
