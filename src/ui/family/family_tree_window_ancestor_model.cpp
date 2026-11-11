/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "family_tree_window_ancestor_model.h"

#include "database/family/family_repository.h"
#include "database/name/names.h"

#include <KLocalizedString>

FamilyTreeWindowAncestorModel::FamilyTreeWindowAncestorModel(
    IntegerPrimaryKey personId,
    const QList<ParentKinds::Values>& parentKinds,
    QObject* parent
) :
    ObjectTableModel(parent) {

    this->setColumn(PERSON_ID, i18n("Person ID"), &AncestorEntity::personId);
    this->setColumn(CHILD_ID, i18n("Child ID"), &AncestorEntity::childId);
    this->setColumn(ROLE, i18n("Role"), [](const AncestorEntity& e) { return EventRoles::toDisplayString(e.role); });
    this->setColumn(DISPLAY_NAME, i18n("Name"), [](const AncestorEntity& e) {
        return construct_display_name(e.titles, e.givenNames, e.prefix, e.surname);
    });

    this->loadAndWatch<Schema::People, Schema::Names, Schema::Events, Schema::EventRelations>([personId, parentKinds] {
        return FamilyRepository().findAncestorsOfPerson(personId, parentKinds);
    });
}
