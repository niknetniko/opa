/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "person_family_tab_members_model.h"

#include "database/data_event_broker.h"
#include "database/event/event_types.h"
#include "database/family/family_repository.h"
#include "database/name/names.h"
#include "dates/genealogical_date.h"

#include <KLocalizedString>


PersonFamilyTabMembersModel::PersonFamilyTabMembersModel(const IntegerPrimaryKey personId, QObject* parent) :
    ObjectTreeModel(
        [](const FamilyMemberEntity& e) -> std::optional<IntegerPrimaryKey> {
            return isRelationship(e) ? e.familyId : std::nullopt;
        },
        [](const FamilyMemberEntity& e) -> Placement {
            if (isRelationship(e)) {
                return std::monostate {};
            }
            if (e.parentFamilyId) {
                return ParentKey {.key = *e.parentFamilyId};
            }
            return Group {.name = i18n("Children with no other parent")};
        },
        parent
    ),
    personId(personId) {

    this->setColumn(TYPE, i18n("Type"), [](const FamilyMemberEntity& e) {
        return EventTypes::toDisplayString(e.eventType);
    });
    this->setColumn(DATE, i18n("Date"), [](const FamilyMemberEntity& e) {
        return GenealogicalDate::fromDatabaseRepresentation(e.date).toLocalizedText();
    });
    this->setColumn(PERSON_ID, i18n("Person ID"), &FamilyMemberEntity::personId);
    this->setColumn(DISPLAY_NAME, i18n("Name"), [](const FamilyMemberEntity& e) {
        return construct_display_name(e.titles, e.givenNames, e.prefix, e.surname);
    });
    this->setColumn(EVENT_ID, i18n("Event ID"), &FamilyMemberEntity::eventId);

    connectToTable<Schema::People>(this);
    connectToTable<Schema::Names>(this);
    connectToTable<Schema::Families>(this);
    connectToTable<Schema::Events>(this);
    connectToTable<Schema::EventRelations>(this);

    reload();
}

void PersonFamilyTabMembersModel::reload() {
    const FamilyRepository repo;
    this->setItems(repo.findFamilyMembersForPerson(personId));
}

bool PersonFamilyTabMembersModel::isRelationship(const FamilyMemberEntity& item) {
    const auto eventType = enumFromString<EventTypes::Values>(item.eventType);
    return EventTypes::relationshipStartingEvents().contains(eventType) && item.familyId.has_value();
}
