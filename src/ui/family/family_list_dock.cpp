/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "family_list_dock.h"

#include "family_list_dock_model.h"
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
    treeView->hideColumn(FamilyListDockModel::FAMILY_ID);
    treeView->setUniformRowHeights(true);
    treeView->expandToDepth(1);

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
    if (selected.empty()) {
        return;
    }
    const auto index = selected.indexes().first();
    if (index.parent().isValid()) {
        const auto personId =
            treeView->model()->index(index.row(), FamilyListDockModel::PERSON_ID, index.parent()).data().toLongLong();
        if (personId > 0) {
            Q_EMIT personSelected(personId);
        }
        return;
    }
    const auto familyId =
        treeView->model()->index(index.row(), FamilyListDockModel::FAMILY_ID, index.parent()).data().toLongLong();
    if (familyId > 0) {
        Q_EMIT familySelected(familyId);
    }
}

FamilyListDock::FamilyListDock() :
    DockWidget(QStringLiteral("Families"), KDDockWidgets::DockWidgetOption_DeleteOnClose) {
    auto* widget = new FamilyListWidget(this);
    setWidget(widget);
    connect(widget, &FamilyListWidget::familySelected, this, &FamilyListDock::familySelected);
    connect(widget, &FamilyListWidget::personSelected, this, &FamilyListDock::personSelected);
}
