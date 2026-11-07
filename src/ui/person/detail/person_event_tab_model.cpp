/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "person_event_tab_model.h"

#include "database/event/event_repository.h"
#include "database/event/event_roles.h"
#include "database/event/event_types.h"
#include "dates/date_columns.h"
#include "widgets/formatted_identifier_delegate.h"

#include <KLocalizedString>
#include <limits>

// The placement and the loader read grouping_ and showingOtherRoles, which are only initialised after the base class.
// That is safe because the base constructor calls neither: the first call is loadAndWatch at the end of the body.
PersonEventTabModel::PersonEventTabModel(const IntegerPrimaryKey personId, QObject* parent) :
    ObjectTreeModel(
        // Events are never the parent of other events.
        [](const PersonEventEntity&) -> std::optional<IntegerPrimaryKey> { return std::nullopt; },
        [this](const PersonEventEntity& e) -> Placement {
            switch (grouping_) {
                case Grouping::Role:
                    return Group {.name = EventRoles::toDisplayString(e.role), .key = e.role};
                case Grouping::Type:
                    return Group {.name = EventTypes::toDisplayString(e.type), .key = e.type};
                case Grouping::None:
                    break;
            }
            return std::monostate {};
        },
        parent
    ) {

    this->setColumn(ID, i18n("ID"), [](const PersonEventEntity& e) {
        return format_id(FormattedIdentifierDelegate::EVENT, e.id);
    });
    this->setExtractorFor(ID, SortRole, &PersonEventEntity::id);
    this->setColumn(DATE, i18n("Date"), localizedDate<PersonEventEntity>());
    // Events without a date go last when sorting ascending.
    this->setExtractorFor(DATE, SortRole, [](const PersonEventEntity& e) {
        return QVariant::fromValue(e.date.sortKey().value_or(std::numeric_limits<qint64>::max()));
    });
    this->setColumn(TYPE, i18n("Event"), [](const PersonEventEntity& e) {
        return EventTypes::toDisplayString(e.type);
    });
    this->setColumn(PLACE, i18n("Place"), &PersonEventEntity::place);
    this->setColumn(ROLE, i18n("Role"), [](const PersonEventEntity& e) { return EventRoles::toDisplayString(e.role); });
    this->setColumn(DESCRIPTION, i18n("Description"), &PersonEventEntity::name);

    this->loadAndWatch<Schema::Events, Schema::EventRelations, Schema::Locations>([this, personId] {
        auto events = EventRepository().findEventsForPerson(personId);
        if (!showingOtherRoles) {
            events.removeIf([](const PersonEventEntity& e) { return !EventRoles::isOwnRole(e.role); });
        }
        return events;
    });
}

PersonEventTabModel::Grouping PersonEventTabModel::grouping() const {
    return grouping_;
}

void PersonEventTabModel::setGrouping(const Grouping grouping) {
    if (grouping_ == grouping) {
        return;
    }
    grouping_ = grouping;
    // Rebuild the tree with the new placement.
    setItems(QList(getItems()));
}

bool PersonEventTabModel::isShowingOtherRoles() const {
    return showingOtherRoles;
}

void PersonEventTabModel::setShowingOtherRoles(const bool showing) {
    if (showingOtherRoles == showing) {
        return;
    }
    showingOtherRoles = showing;
    reload();
}
