/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "source_chooser.h"

#include "source_list_model.h"
#include "source_tree_model.h"
#include "widgets/formatted_identifier_delegate.h"

#include <KLocalizedString>
#include <KRearrangeColumnsProxyModel>
#include <QHeaderView>
#include <QLabel>
#include <QTableView>

QVariant SourceChooser::selectSource(QWidget* parent) {
    SourceChooser dialog(parent);
    dialog.exec();
    return dialog.selected;
}

// TODO: use tree selector here instead of flat view
SourceChooser::SourceChooser(QWidget* parent) :
    ReferenceChooser(-1, SourceTreeModel::ID, new SourceListModel(this), parent) {
    setWindowTitle(i18n("Link existing source"));
    tableHelpText->setText(i18n("Choose an existing source"));
    displayModel->setSourceColumns({SourceTreeModel::ID, SourceTreeModel::AUTHOR, SourceTreeModel::TITLE});
    tableView->setItemDelegateForColumn(
        SourceTreeModel::ID,
        new FormattedIdentifierDelegate(tableView, FormattedIdentifierDelegate::SOURCE)
    );
    tableView->horizontalHeader()->setSectionResizeMode(SourceTreeModel::ID, QHeaderView::ResizeToContents);
    tableView->horizontalHeader()->setSectionResizeMode(SourceTreeModel::AUTHOR, QHeaderView::ResizeToContents);
    tableView->horizontalHeader()->setStretchLastSection(true);
    tableView->setEditTriggers(QAbstractItemView::NoEditTriggers);
}
