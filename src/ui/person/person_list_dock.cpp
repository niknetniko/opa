/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "person_list_dock.h"

#include "model/model_utils.h"
#include "person_display_model.h"
#include "widgets/formatted_identifier_delegate.h"

#include <KLocalizedString>
#include <QHeaderView>
#include <QLineEdit>
#include <QPushButton>
#include <QSortFilterProxyModel>
#include <QVBoxLayout>

PersonListWidget::PersonListWidget(QWidget* parent) : QWidget(parent) {
    auto* baseModel = new PersonDisplayModel(this);

    // Create a searchable model.
    auto* filtered = new QSortFilterProxyModel(this);
    filtered->setSourceModel(baseModel);
    filtered->setFilterKeyColumn(PersonDisplayModel::NAME);
    filtered->setFilterCaseSensitivity(Qt::CaseInsensitive);

    auto* searchBox = new QLineEdit(this);
    searchBox->setPlaceholderText(i18n("Search.."));
    searchBox->setClearButtonEnabled(true);

    // Allow searching...
    connect(searchBox, &QLineEdit::textEdited, filtered, &QSortFilterProxyModel::setFilterFixedString);

    tableView = new QTableView(this);
    tableView->setModel(filtered);
    tableView->setShowGrid(false);
    tableView->setSelectionBehavior(QTableView::SelectRows);
    tableView->setSelectionMode(QTableView::SelectionMode::SingleSelection);
    tableView->setSortingEnabled(true);
    tableView->verticalHeader()->hide();
    tableView->horizontalHeader()->resizeSections(QHeaderView::Stretch);
    tableView->horizontalHeader()->setSectionResizeMode(PersonDisplayModel::ID, QHeaderView::ResizeToContents);
    tableView->horizontalHeader()->setSectionResizeMode(PersonDisplayModel::NAME, QHeaderView::Stretch);
    tableView->horizontalHeader()->setSectionResizeMode(PersonDisplayModel::ROOT, QHeaderView::ResizeToContents);
    tableView->horizontalHeader()->setHighlightSections(false);
    tableView->setItemDelegateForColumn(
        PersonDisplayModel::ID,
        new FormattedIdentifierDelegate(tableView, FormattedIdentifierDelegate::PERSON)
    );

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(searchBox);
    layout->addWidget(tableView);

    connect(
        tableView->selectionModel(),
        &QItemSelectionModel::selectionChanged,
        this,
        &PersonListWidget::handleSelectedNewRow
    );
}

void PersonListWidget::handleSelectedNewRow(const QItemSelection& selected) {
    const auto* person = itemFromIndex<PersonDisplayModel>(selected.indexes().value(0));
    if (!person) {
        return;
    }

    Q_EMIT handlePersonSelected(person->id);
}

PersonListDock::PersonListDock() : DockWidget(QStringLiteral("People"), KDDockWidgets::DockWidgetOption_DeleteOnClose) {
    auto* tableView = new PersonListWidget(this);
    setWidget(tableView);

    connect(tableView, &PersonListWidget::handlePersonSelected, this, &PersonListDock::handlePersonSelected);
}
