/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "family_list_dock_model.h"

#include "database/event/event_types.h"
#include "database/family/family_repository.h"
#include "database/name/names.h"
#include "dates/date_columns.h"

#include <KLocalizedString>

FamilyListDockModel::FamilyListDockModel(QObject* parent) :
    ObjectTreeModel(
        [](const FamilyOverviewRow&) { return std::nullopt; },
        [](const FamilyOverviewRow& row) { return Group {.name = row.familyDisplayName, .key = row.familyId}; },
        parent
    ) {

    this->setColumn(DISPLAY_NAME, i18n("Name"), [](const FamilyOverviewRow& row) {
        return construct_display_name(row.titles, row.givenNames, row.prefix, row.surname);
    });
    this->setColumn(TYPE, i18n("Event type"), [](const FamilyOverviewRow& row) {
        return EventTypes::toDisplayString(row.eventType);
    });
    this->setColumn(DATE, i18n("Date"), localizedDate(&FamilyOverviewRow::eventDate));
    this->setColumn(ROLE, i18n("Role"), &FamilyOverviewRow::role);
    this->setColumn(PERSON_ID, i18n("Person ID"), &FamilyOverviewRow::personId);
    this->setColumn(EVENT_ID, i18n("Event ID"), &FamilyOverviewRow::eventId);
    this->setKeyExtractor([](const FamilyOverviewRow& row) {
        return u"%1:%2"_s.arg(row.eventId).arg(row.personId);
    });

    this->loadAndWatch<Schema::Families, Schema::Events, Schema::EventRelations, Schema::Names>(
        &FamilyRepository::findAllFamiliesOverview
    );
}
