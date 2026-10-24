/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "person_event_tab_model.h"

#include "database/data_event_broker.h"
#include "database/event/event_repository.h"
#include "dates/genealogical_date.h"

#include <KLocalizedString>

PersonEventTabModel::PersonEventTabModel(const IntegerPrimaryKey personId, QObject* parent) :
    ObjectTreeModel(Grouper([](const PersonEventEntity& e) { return e.role; }), parent),
    personId(personId) {

    this->setColumn(ROLE, i18n("Role"), &PersonEventEntity::role);
    this->setColumn(TYPE, i18n("Type"), &PersonEventEntity::type);
    this->setColumn(DATE, i18n("Date"), [](const PersonEventEntity& e) -> QVariant {
        return GenealogicalDate::fromDatabaseRepresentation(e.date).toLocalizedText();
    });
    this->setColumn(NAME, i18n("Name"), &PersonEventEntity::name);

    connectToTable<Schema::Events>(this);
    connectToTable<Schema::EventRelations>(this);

    reload();
}

void PersonEventTabModel::reload() {
    const EventRepository repo;
    this->setItems(repo.findEventsForPerson(personId));
}
