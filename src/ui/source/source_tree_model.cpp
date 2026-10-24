/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "source_tree_model.h"

#include "database/data_event_broker.h"
#include "database/source/source_repository.h"

#include <KLocalizedString>

SourceTreeModel::SourceTreeModel(QObject* parent) :
    ObjectTreeModel(
        std::function([](const SourceEntity& entity) -> IntegerPrimaryKey { return entity.parentId.value_or(-1); }),
        parent
    ) {
    this->setColumn(ID, i18n("ID"), &SourceEntity::id);
    this->setColumn(TITLE, i18n("Title"), &SourceEntity::title);
    this->setColumn(TYPE, i18n("Type"), &SourceEntity::type);
    this->setColumn(AUTHOR, i18n("Author"), &SourceEntity::author);
    this->setColumn(PUBLICATION, i18n("Publication"), &SourceEntity::publication);
    this->setColumn(CONFIDENCE, i18n("Confidence"), &SourceEntity::confidence);
    this->setColumn(NOTE, i18n("Note"), &SourceEntity::note);
    connectToTable<Schema::Sources>(this);
    reload();
}

void SourceTreeModel::reload() {
    const SourceRepository repo;
    this->setItems(repo.findAll());
}
