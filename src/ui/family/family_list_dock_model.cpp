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
#include "ui/family/family_label.h"

#include <KLocalizedString>

FamilyListDockModel::FamilyListDockModel(QObject* parent) :
    ObjectTreeModel(
        [](const FamilyOverviewRow&) { return std::nullopt; },
        [](const FamilyOverviewRow& row) {
            return Group {.name = familyLabel(row.first, row.second), .key = row.family.toString()};
        },
        parent
    ) {

    this->setColumn(DISPLAY_NAME, i18n("Name"), [](const FamilyOverviewRow& row) {
        return construct_display_name(row.titles, row.givenNames, row.prefix, row.surname);
    });
    this->setColumn(TYPE, i18n("Event type"), [](const FamilyOverviewRow& row) {
        return EventTypes::toDisplayString(row.eventType);
    });
    this->setColumn(DATE, i18n("Date"), localizedDate(&FamilyOverviewRow::eventDate));
    this->setColumn(ROLE, i18n("Role"), [](const FamilyOverviewRow& row) {
        if (row.position == FamilyPosition::Partner) {
            return i18nc("@item the position of a person in a family", "Partner");
        }
        // The names of the parents are in the row of the family, so they are not repeated here.
        const auto link = childLinkDescription(
            row.roleOfFirst,
            {},
            row.roleOfSecond,
            row.second ? std::optional(QString()) : std::nullopt
        );
        return link.isEmpty()
                   ? i18nc("@item the position of a person in a family", "Child")
                   : i18nc("@item the position of a person in a family, %1 how, such as 'adopted'", "Child, %1", link);
    });
    this->setColumn(PERSON_ID, i18n("Person ID"), &FamilyOverviewRow::personId);
    this->setColumn(EVENT_ID, i18n("Event ID"), [](const FamilyOverviewRow& row) {
        return row.eventId ? QVariant(*row.eventId) : QVariant();
    });
    // A child of two families (after an adoption) has a row in both.
    this->setKeyExtractor([](const FamilyOverviewRow& row) {
        return u"%1:%2:%3"_s.arg(row.family.toString()).arg(row.eventId.value_or(0)).arg(row.personId);
    });

    this->loadAndWatch<Schema::People, Schema::Events, Schema::EventRelations, Schema::Names>(
        &FamilyRepository::findAllFamiliesOverview
    );
}
