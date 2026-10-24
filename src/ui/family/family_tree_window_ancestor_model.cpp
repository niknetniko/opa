/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "family_tree_window_ancestor_model.h"

#include "database/family/family_repository.h"
#include "database/name/names.h"

#include <KLocalizedString>

FamilyTreeWindowAncestorModel::FamilyTreeWindowAncestorModel(IntegerPrimaryKey personId, QObject* parent) :
    ObjectTableModel(parent) {

    this->setColumn(CHILD_ID, i18n("Child ID"), &AncestorEntity::childId);
    this->setColumn(FATHER_ID, i18n("Father ID"), [](const AncestorEntity& e) -> QVariant {
        return e.fatherId.has_value() ? QVariant(*e.fatherId) : QVariant();
    });
    this->setColumn(MOTHER_ID, i18n("Mother ID"), [](const AncestorEntity& e) -> QVariant {
        return e.motherId.has_value() ? QVariant(*e.motherId) : QVariant();
    });
    this->setColumn(VISITED, i18n("Visited"), &AncestorEntity::visited);
    this->setColumn(LEVEL, i18n("Level"), &AncestorEntity::level);
    this->setColumn(DISPLAY_NAME, i18n("Name"), [](const AncestorEntity& e) {
        return construct_display_name(e.titles, e.givenNames, e.prefix, e.surname);
    });

    this->loadAndWatch<Schema::People, Schema::Names, Schema::Events, Schema::EventRelations>([personId] {
        return FamilyRepository().findAncestorsForPerson(personId);
    });
}
