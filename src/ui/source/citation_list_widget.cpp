/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "citation_list_widget.h"

#include "database/source/source_repository.h"
#include "source_chooser.h"
#include "source_editor_dialog.h"
#include "widgets/formatted_identifier_delegate.h"

#include <KLocalizedString>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QPushButton>
#include <QTableView>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

CitationListWidget::CitationListWidget(LoadFn load, AddFn add, RemoveFn remove, QWidget* parent) :
    QWidget(parent),
    loadFn(std::move(load)),
    addFn(std::move(add)),
    removeFn(std::move(remove)) {

    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);

    model = new ObjectTableModel<SourceEntity>(this);
    model->addColumn(i18nc("@title:column", "Title"), &SourceEntity::title);
    model->addColumn(i18nc("@title:column", "Type"), &SourceEntity::type);
    model->addColumn(i18nc("@title:column", "Confidence"), &SourceEntity::confidence);
    model->addColumn(i18nc("@title:column", "ID"), [](const SourceEntity& source) {
        return format_id(FormattedIdentifierDelegate::SOURCE, source.id);
    });

    tableView = new QTableView(this);
    tableView->setModel(model);
    tableView->setSelectionBehavior(QAbstractItemView::SelectRows);
    tableView->setSelectionMode(QAbstractItemView::SingleSelection);
    tableView->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tableView->setAlternatingRowColors(true);
    tableView->verticalHeader()->hide();
    tableView->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    for (int column = 1; column < model->columnCount(); ++column) {
        tableView->horizontalHeader()->setSectionResizeMode(column, QHeaderView::ResizeToContents);
    }
    layout->addWidget(tableView, 1);

    citeButton = new QPushButton(QIcon::fromTheme(u"list-add"_s), i18nc("@action:button", "Cite Source…"), this);
    newButton = new QPushButton(QIcon::fromTheme(u"document-new"_s), i18nc("@action:button", "New Source…"), this);
    openButton = new QPushButton(QIcon::fromTheme(u"document-open"_s), i18nc("@action:button", "Open Source"), this);
    removeButton = new QPushButton(QIcon::fromTheme(u"list-remove"_s), i18nc("@action:button", "Remove"), this);

    auto* buttonLayout = new QVBoxLayout;
    buttonLayout->addWidget(citeButton);
    buttonLayout->addWidget(newButton);
    buttonLayout->addWidget(openButton);
    buttonLayout->addWidget(removeButton);
    buttonLayout->addStretch();
    layout->addLayout(buttonLayout);

    connect(citeButton, &QPushButton::clicked, this, &CitationListWidget::onCite);
    connect(newButton, &QPushButton::clicked, this, &CitationListWidget::onNew);
    connect(openButton, &QPushButton::clicked, this, &CitationListWidget::onOpen);
    connect(tableView, &QAbstractItemView::doubleClicked, this, &CitationListWidget::onOpen);
    connect(removeButton, &QPushButton::clicked, this, &CitationListWidget::onRemove);
    connect(
        tableView->selectionModel(),
        &QItemSelectionModel::selectionChanged,
        this,
        &CitationListWidget::updateButtons
    );

    reload();
}

void CitationListWidget::reload() {
    model->setItems(loadFn());
    updateButtons();
    Q_EMIT reloaded();
}

qsizetype CitationListWidget::count() const {
    return model->rowCount();
}

void CitationListWidget::onCite() {
    if (const auto sourceId = SourceChooser::selectSource(this); sourceId.isValid()) {
        addFn(sourceId.toLongLong());
        reload();
    }
}

void CitationListWidget::onNew() {
    if (const auto sourceId = SourceEditorDialog::showDialogForNewSource(this); sourceId.isValid()) {
        addFn(sourceId.toLongLong());
        reload();
    }
}

void CitationListWidget::onOpen() {
    if (const auto* source = selectedSource(); source) {
        SourceEditorDialog::showDialogForExistingSource(source->id, this);
    }
}

void CitationListWidget::onRemove() {
    if (const auto* source = selectedSource(); source) {
        removeFn(source->id);
        reload();
    }
}

void CitationListWidget::updateButtons() const {
    const auto selected = selectedSource() != nullptr;
    openButton->setEnabled(selected);
    removeButton->setEnabled(selected);
}

const SourceEntity* CitationListWidget::selectedSource() const {
    const auto indexes = tableView->selectionModel()->selectedRows();
    return indexes.isEmpty() ? nullptr : model->itemAt(indexes.constFirst());
}

namespace {

auto isSource(IntegerPrimaryKey sourceId) {
    return [sourceId](const SourceEntity& source) { return source.id == sourceId; };
}

}

void addPendingCitation(PendingList<SourceEntity>& citations, IntegerPrimaryKey sourceId) {
    if (citations.findKey(isSource(sourceId))) {
        return;
    }
    if (const auto source = SourceRepository().findById(sourceId); source) {
        citations.add(*source);
    }
}

void removePendingCitation(PendingList<SourceEntity>& citations, IntegerPrimaryKey sourceId) {
    if (const auto key = citations.findKey(isSource(sourceId)); key) {
        citations.remove(*key);
    }
}
