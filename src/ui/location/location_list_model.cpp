/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "location_list_model.h"

#include "database/location/location_repository.h"
#include "database/schema.h"

#include <KLocalizedString>

LocationListModel::LocationListModel(QObject* parent) : ObjectTableModel(parent) {
    this->setColumn(ID, i18n("ID"), &LocationEntity::id);
    this->setColumn(NAME, i18n("Name"), &LocationEntity::name);
    this->setColumn(TYPE, i18n("Type"), &LocationEntity::type);

    this->loadAndWatch<Schema::Locations>(&LocationRepository::findAll);
}
