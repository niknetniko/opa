/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "person_name_tab_model.h"

#include "database/data_event_broker.h"
#include "database/name/name_repository.h"
#include "database/name/names.h"
#include "widgets/formatted_identifier_delegate.h"

#include <KLocalizedString>

PersonNameTabModel::PersonNameTabModel(IntegerPrimaryKey personId, QObject* parent) :
    ObjectTableModel(parent),
    personId(personId) {


    this->setColumn(ID, i18n("ID"), [](const NameEntity& n) {
        return format_id(FormattedIdentifierDelegate::NAME, n.id);
    });
    this->setExtractorFor(ID, SortRole, &NameEntity::id);
    this->setColumn(GIVEN_NAMES, i18n("Given names"), &NameEntity::givenNames);
    this->setColumn(PREFIX, i18n("Prefix"), &NameEntity::prefix);
    this->setColumn(SURNAME, i18n("Surname"), &NameEntity::surname);
    this->setColumn(TITLES, i18n("Titles"), &NameEntity::titles);
    this->setColumn(ORIGIN, i18n("Origin"), [this](const NameEntity& n) {
        const auto origin = NameOrigins::toDisplayString(n.origin);
        // The repository returns the names in order, and the first one is the name shown everywhere.
        if (getItems().isEmpty() || getItems().first().id != n.id) {
            return origin;
        }
        if (origin.isEmpty()) {
            return i18nc("@item name origin column, for the first name", "primary");
        }
        return i18nc("@item name origin column, %1 is the origin", "%1 · primary", origin);
    });

    connectToTable<Schema::People>(this, this->personId);
    connectToTable<Schema::Names>(this);

    reload();
}

void PersonNameTabModel::reload() {
    const NameRepository repo;
    this->setItems(repo.findNamesForPerson(personId));
}
