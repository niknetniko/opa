/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "person_family_tab_members_model.h"

#include "database/event/event_types.h"
#include "database/family/family_repository.h"
#include "database/name/names.h"
#include "dates/date_columns.h"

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
            return Group {.name = i18n("Children with no other parent"), .key = u"bastards"_s};
        },
        parent
    ) {

    this->setColumn(TYPE, i18n("Type"), [](const FamilyMemberEntity& e) {
        return EventTypes::toDisplayString(e.eventType);
    });
    this->setColumn(DATE, i18n("Date"), localizedDate<FamilyMemberEntity>());
    this->setColumn(PERSON_ID, i18n("Person ID"), &FamilyMemberEntity::personId);
    this->setColumn(DISPLAY_NAME, i18n("Name"), [](const FamilyMemberEntity& e) {
        return construct_display_name(e.titles, e.givenNames, e.prefix, e.surname);
    });
    this->setColumn(EVENT_ID, i18n("Event ID"), &FamilyMemberEntity::eventId);
    this->setKeyExtractor([](const FamilyMemberEntity& e) {
        return u"%1:%2"_s.arg(e.eventId).arg(e.personId);
    });

    this->loadAndWatch<Schema::People, Schema::Names, Schema::Families, Schema::Events, Schema::EventRelations>(
        [personId] { return FamilyRepository().findFamilyMembersForPerson(personId); }
    );
}

bool PersonFamilyTabMembersModel::isRelationship(const FamilyMemberEntity& item) {
    const auto eventType = enumFromString<EventTypes::Values>(item.eventType);
    return EventTypes::relationshipStartingEvents().contains(eventType) && item.familyId.has_value();
}
