
/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "person_chooser.h"

#include "person_display_model.h"
#include "widgets/formatted_identifier_delegate.h"

#include <KLocalizedString>
#include <KRearrangeColumnsProxyModel>
#include <QHeaderView>
#include <QLabel>
#include <QTableView>

QVariant PersonChooser::selectPerson(QWidget* parent) {
    PersonChooser dialog(parent);
    dialog.exec();

    return dialog.selected;
}

PersonChooser::PersonChooser(QWidget* parent) :
    ReferenceChooser(-1, PersonDisplayModel::ID, new PersonDisplayModel(parent), parent) {
    setWindowTitle(i18n("Link existing person"));
    tableHelpText->setText(i18n("Choose an existing person"));
    displayModel->setSourceColumns({PersonDisplayModel::ID, PersonDisplayModel::NAME});

    tableView->setItemDelegateForColumn(
        PersonDisplayModel::ID,
        new FormattedIdentifierDelegate(tableView, FormattedIdentifierDelegate::PERSON)
    );
    tableView->horizontalHeader()->setSectionResizeMode(PersonDisplayModel::ID, QHeaderView::ResizeToContents);
    tableView->horizontalHeader()->setSectionResizeMode(PersonDisplayModel::NAME, QHeaderView::ResizeToContents);
    tableView->horizontalHeader()->setStretchLastSection(true);
    tableView->setEditTriggers(QAbstractItemView::NoEditTriggers);
}
