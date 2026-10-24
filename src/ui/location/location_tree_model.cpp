/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "location_tree_model.h"

#include "database/data_event_broker.h"
#include "database/location/location_repository.h"
#include "database/schema.h"

#include <KLocalizedString>

LocationTreeModel::LocationTreeModel(QObject* parent) : ObjectTreeModel(&LocationEntity::parentId, parent) {
    this->setColumn(ID, i18n("ID"), &LocationEntity::id);
    this->setColumn(NAME, i18n("Name"), &LocationEntity::name);
    this->setColumn(TYPE, i18n("Type"), &LocationEntity::type);

    connectToTable<Schema::Locations>(this);

    reload();
}

void LocationTreeModel::reload() {
    const LocationRepository repo;
    this->setItems(repo.findAll());
}
