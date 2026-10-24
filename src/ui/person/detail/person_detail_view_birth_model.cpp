/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "person_detail_view_birth_model.h"

#include "database/data_event_broker.h"
#include "database/event/event_repository.h"
#include "dates/genealogical_date.h"

#include <KLocalizedString>

PersonDetailViewBirthModel::PersonDetailViewBirthModel(IntegerPrimaryKey personId, QObject* parent) :
    ObjectTableModel(parent),
    personId(personId) {

    this->setColumn(ID, i18n("ID"), &PersonEventEntity::id);
    this->setColumn(ROLE, i18n("Role"), &PersonEventEntity::role);
    this->setColumn(TYPE, i18n("Type"), &PersonEventEntity::type);
    this->setColumn(DATE, i18n("Date"), [](const PersonEventEntity& e) -> QVariant {
        if (e.date.isEmpty()) {
            return {};
        }
        return GenealogicalDate::fromDatabaseRepresentation(e.date).toLocalizedText();
    });
    this->setColumn(NAME, i18n("Name"), &PersonEventEntity::name);
    this->setColumn(DATE_RAW, i18n("Date (raw)"), &PersonEventEntity::date);

    connectToTable<Schema::Events>(this);
    connectToTable<Schema::EventRelations>(this);

    reload();
}

void PersonDetailViewBirthModel::reload() {
    const EventRepository repo;
    this->setItems(repo.findBirthEventsForPerson(personId));
}
