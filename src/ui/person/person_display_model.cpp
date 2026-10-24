/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "person_display_model.h"

#include "database/name/names.h"
#include "database/person/person_repository.h"
#include "database/schema.h"

#include <KLocalizedString>

PersonDisplayModel::PersonDisplayModel(QObject* parent) : ObjectTableModel(parent) {

    this->setColumn(ID, i18n("ID"), &PersonDisplayEntity::id);
    this->setColumn(NAME, i18n("Name"), [](const PersonDisplayEntity& p) {
        return construct_display_name(p.titles, p.givenNames, p.prefix, p.surname);
    });
    this->setColumn(ROOT, i18n("Root"), &PersonDisplayEntity::root);

    this->loadAndWatch<Schema::People, Schema::Names>([] {
        return PersonRepository().findPeopleWithPrimaryName();
    });
}
