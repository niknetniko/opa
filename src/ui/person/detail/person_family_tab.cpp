/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "person_family_tab.h"

#include "app/main_window.h"
#include "person_family_tab_members_model.h"
#include "person_family_tab_parents_model.h"
#include "ui/family/family_create_dialog.h"
#include "ui/family/family_tree_window.h"
#include "utils/model_utils.h"
#include "widgets/formatted_identifier_delegate.h"

#include <KLocalizedString>
#include <QGroupBox>
#include <QToolBar>
#include <QTreeView>
#include <QVBoxLayout>


PersonFamilyTab::PersonFamilyTab(IntegerPrimaryKey person, QWidget* parent) : QWidget(parent) {
    personId = person;

    auto* familyModel = new PersonFamilyTabMembersModel(personId, this);

    auto* familyGroupBox = new QGroupBox(i18n("Partners and children"), this);
    familyGroupBox->setFlat(true);

    // Create the tree view.
    partnerAndDescendantTreeView = new QTreeView(familyGroupBox);
    partnerAndDescendantTreeView->setEditTriggers(QAbstractItemView::NoEditTriggers);
    partnerAndDescendantTreeView->setSelectionBehavior(QAbstractItemView::SelectRows);
    partnerAndDescendantTreeView->setModel(familyModel);
    partnerAndDescendantTreeView->setUniformRowHeights(true);
    partnerAndDescendantTreeView->expandAll();
    partnerAndDescendantTreeView->setItemDelegateForColumn(
        PersonFamilyTabMembersModel::PERSON_ID,
        new FormattedIdentifierDelegate(this, FormattedIdentifierDelegate::PERSON)
    );
    partnerAndDescendantTreeView->setItemDelegateForColumn(
        PersonFamilyTabMembersModel::EVENT_ID,
        new FormattedIdentifierDelegate(this, FormattedIdentifierDelegate::EVENT)
    );
    if (familyModel->hasBastardChildren()) {
        partnerAndDescendantTreeView->setFirstColumnSpanned(familyModel->rowCount() - 1, {}, true);
    }
    connect(partnerAndDescendantTreeView, &QTreeView::doubleClicked, this, &PersonFamilyTab::onPartnerOrChildClicked);

    auto* toolbar = new QToolBar(familyGroupBox);

    auto* addPartnerAction = new QAction(toolbar);
    addPartnerAction->setText(i18n("Add new partner"));
    addPartnerAction->setIcon(QIcon::fromTheme(QStringLiteral("list-add")));
    toolbar->addAction(addPartnerAction);

    auto* familyLayout = new QVBoxLayout(familyGroupBox);
    familyLayout->addWidget(toolbar);
    familyLayout->addWidget(partnerAndDescendantTreeView);

    auto* parentsGroupBox = new QGroupBox(i18n("Parents"), this);
    parentsGroupBox->setFlat(true);

    auto* parentsModel = new PersonFamilyTabParentsModel(person, this);
    parentsTreeView = new QTreeView(parentsGroupBox);
    parentsTreeView->setEditTriggers(QAbstractItemView::NoEditTriggers);
    parentsTreeView->setSelectionBehavior(QAbstractItemView::SelectRows);
    parentsTreeView->setUniformRowHeights(true);
    parentsTreeView->setModel(parentsModel);
    parentsTreeView->setRootIsDecorated(false);
    parentsTreeView->setSortingEnabled(false);
    parentsTreeView->setMinimumHeight(100);
    parentsTreeView->setSizeAdjustPolicy(QAbstractScrollArea::AdjustToContents);
    parentsTreeView->setItemDelegateForColumn(
        PersonFamilyTabParentsModel::PERSON_ID,
        new FormattedIdentifierDelegate(this, FormattedIdentifierDelegate::PERSON)
    );
    connect(parentsTreeView, &QTreeView::doubleClicked, this, &PersonFamilyTab::onParentClicked);

    auto* parentsToolbar = new QToolBar(parentsGroupBox);

    auto* showPedigreeChart = new QAction(parentsToolbar);
    showPedigreeChart->setText(i18n("Show pedigree chart"));
    showPedigreeChart->setIcon(QIcon::fromTheme(QStringLiteral("distribute-graph-directed")));
    parentsToolbar->addAction(showPedigreeChart);
    connect(showPedigreeChart, &QAction::triggered, this, &PersonFamilyTab::onShowPedigreeChart);

    auto* addParentAction = new QAction(parentsToolbar);
    addParentAction->setText(i18n("Add new parent"));
    addParentAction->setIcon(QIcon::fromTheme(QStringLiteral("list-add-user")));
    parentsToolbar->addAction(addParentAction);
    connect(addParentAction, &QAction::triggered, this, &PersonFamilyTab::onAddParent);

    auto* parentsLayout = new QVBoxLayout(parentsGroupBox);
    parentsLayout->addWidget(parentsToolbar);
    parentsLayout->addWidget(parentsTreeView);

    // Main layout
    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->addWidget(parentsGroupBox);
    mainLayout->addWidget(familyGroupBox);
    mainLayout->setStretch(0, 0);
    mainLayout->setStretch(1, 1);
}

void PersonFamilyTab::onShowPedigreeChart() const {
    auto* pedigree = new FamilyTreeWindow(personId);
    pedigree->show();
}

void PersonFamilyTab::onParentClicked(const QModelIndex& index) const {
    if (!index.isValid()) {
        return;
    }
    Q_ASSERT(index.model() == parentsTreeView->model());
    const auto personId =
        index.model()->index(index.row(), PersonFamilyTabParentsModel::PERSON_ID, index.parent()).data();
    openOrSelectPerson(personId.toLongLong());
}

void PersonFamilyTab::onPartnerOrChildClicked(const QModelIndex& index) const {
    if (!index.isValid()) {
        return;
    }
    Q_ASSERT(index.model() == partnerAndDescendantTreeView->model());
    const auto personId =
        index.model()->index(index.row(), PersonFamilyTabMembersModel::PERSON_ID, index.parent()).data();
    openOrSelectPerson(personId.toLongLong());
}

void PersonFamilyTab::onAddParent() {
    auto* dialog = new FamilyCreateDialog(personId, this);
    dialog->show();
}
