/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "event_editor_dialog_location_paths_model.h"

#include "database/data_event_broker.h"
#include "database/location/location_repository.h"
#include "database/schema.h"

#include <KLocalizedString>

EventEditorDialogLocationPathsModel::EventEditorDialogLocationPathsModel(QObject* parent) : ObjectTableModel(parent) {
    this->setColumn(ID, i18n("ID"), &LocationDisplayEntity::id);
    this->setColumn(FULL_PATH, i18n("Location"), &LocationDisplayEntity::fullPath);

    connectToTable<Schema::Locations>(this);

    reload();
}

void EventEditorDialogLocationPathsModel::reload() {
    const LocationRepository repo;
    this->setItems(repo.findAllWithPaths());
}
