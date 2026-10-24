/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "event_list_model.h"

#include "database/event/event_repository.h"

#include <KLocalizedString>

EventListModel::EventListModel(QObject* parent) : ObjectTableModel(parent) {
    this->setColumn(ID, i18n("ID"), &EventDisplayEntity::id);
    this->setColumn(TYPE, i18n("Type"), &EventDisplayEntity::type);
    this->setColumn(DATE, i18n("Date"), &EventDisplayEntity::date);
    this->setColumn(NAME, i18n("Name"), &EventDisplayEntity::name);

    this->loadAndWatch<Schema::Events>(&EventRepository::findAllEvents);
}
