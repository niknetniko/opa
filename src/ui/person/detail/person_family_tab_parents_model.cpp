/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "person_family_tab_parents_model.h"

#include "database/family/family_repository.h"
#include "database/name/names.h"

#include <KLocalizedString>

PersonFamilyTabParentsModel::PersonFamilyTabParentsModel(IntegerPrimaryKey personId, QObject* parent) :
    ObjectTableModel(parent) {

    this->setColumn(ROLE, i18n("Role"), &ParentEntity::role);
    this->setColumn(PERSON_ID, i18n("Person ID"), &ParentEntity::personId);
    this->setColumn(DISPLAY_NAME, i18n("Name"), [](const ParentEntity& e) {
        return construct_display_name(e.titles, e.givenNames, e.prefix, e.surname);
    });

    this->loadAndWatch<Schema::People, Schema::Names, Schema::Events, Schema::EventRelations>([personId] {
        return FamilyRepository().findParentsForPerson(personId);
    });
}
