/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "event_participants_widget.h"

#include "database/event/event_repository.h"
#include "database/event/event_roles.h"
#include "database/name/names.h"
#include "database/person/person_repository.h"
#include "event_roles_model.h"
#include "ui/person/person_chooser.h"
#include "ui/person/person_label.h"
#include "ui/source/citation_list_widget.h"
#include "widgets/hint_label.h"

#include <KContextualHelpButton>
#include <KLocalizedString>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QTableView>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace {

QString participantLabel(const EventParticipantEntity& participant) {
    return personLabel(
        participant.personId,
        construct_display_name(participant.titles, participant.givenNames, participant.prefix, participant.surname)
    );
}

EventParticipantEntity participantForPerson(IntegerPrimaryKey personId, const QString& role) {
    EventParticipantEntity participant;
    participant.personId = personId;
    participant.role = role;
    if (const auto person = PersonRepository().findDisplayById(personId); person) {
        participant.titles = person->titles;
        participant.givenNames = person->givenNames;
        participant.prefix = person->prefix;
        participant.surname = person->surname;
    }
    return participant;
}

QList<EventParticipant> loadParticipants(std::optional<IntegerPrimaryKey> eventId) {
    QList<EventParticipant> result;
    if (!eventId) {
        return result;
    }
    const EventRepository repo;
    for (auto& relation: repo.findRelationsForEvent(*eventId)) {
        auto citations = repo.findCitationsForEventRelation(relation.id);
        result.append({.relation = std::move(relation), .citations = PendingList(std::move(citations))});
    }
    return result;
}

PendingList<EventParticipant>::Key findOrAddOwnParticipant(
    PendingList<EventParticipant>& participants,
    IntegerPrimaryKey personId,
    std::optional<IntegerPrimaryKey> relationId,
    const QString& role
) {
    const auto isOwn = [&](const EventParticipant& p) { return relationId && p.relation.id == *relationId; };
    if (const auto key = participants.findKey(isOwn); key) {
        return *key;
    }
    return participants.add({.relation = participantForPerson(personId, role), .citations = {}});
}

}

EventParticipantsWidget::EventParticipantsWidget(
    std::optional<IntegerPrimaryKey> eventId,
    IntegerPrimaryKey personId,
    std::optional<IntegerPrimaryKey> ownRelationId,
    const QString& ownRole,
    QWidget* parent
) :
    QWidget(parent),
    participants(loadParticipants(eventId)),
    ownKey(findOrAddOwnParticipant(participants, personId, ownRelationId, ownRole)) {

    model = new ObjectTableModel<EventParticipant>(this);
    model->addColumn(i18nc("@title:column", "Person"), [](const EventParticipant& p) {
        return participantLabel(p.relation);
    });
    model->addColumn(i18nc("@title:column", "Role"), [](const EventParticipant& p) {
        return EventRoles::toDisplayString(p.relation.role);
    });
    model->addColumn(i18nc("@title:column number of sources", "Sources"), [](const EventParticipant& p) {
        return p.citations.size();
    });

    view = new QTableView(this);
    view->setModel(model);
    view->setSelectionBehavior(QAbstractItemView::SelectRows);
    view->setSelectionMode(QAbstractItemView::SingleSelection);
    view->setEditTriggers(QAbstractItemView::NoEditTriggers);
    view->setAlternatingRowColors(true);
    view->verticalHeader()->hide();
    view->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    view->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    view->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);

    auto* addButton = new QPushButton(QIcon::fromTheme(u"list-add"_s), i18nc("@action:button", "Add…"), this);
    changeRoleButton =
        new QPushButton(QIcon::fromTheme(u"document-edit"_s), i18nc("@action:button", "Change Role…"), this);
    removeButton = new QPushButton(QIcon::fromTheme(u"list-remove"_s), i18nc("@action:button", "Remove"), this);

    auto* buttons = new QVBoxLayout;
    buttons->addWidget(addButton);
    buttons->addWidget(changeRoleButton);
    buttons->addWidget(removeButton);
    buttons->addStretch();

    auto* listLayout = new QHBoxLayout;
    listLayout->addWidget(view, 1);
    listLayout->addLayout(buttons);

    auto* ownHint = new HintLabel(this);
    ownHint->setHint(i18nc(
        "@info %1 is a person with their ID",
        "%1 can't be removed here, because this editor was opened for them. Delete the event from their event tab "
        "instead.",
        participantLabel(participants.find(ownKey)->relation)
    ));

    auto* citationsLabel = new QLabel(i18nc("@label", "Sources for the selected participant:"), this);
    auto* citationsHelpButton = new KContextualHelpButton(
        xi18nc(
            "@info",
            "<para>These sources are specific to the part of one person in the event, such as a document that names "
            "the person as a witness.</para>"
            "<para>In most cases, sources belong on the event itself, on the Sources tab. For example, a baptism "
            "record goes on the baptism, not on each participant.</para>"
        ),
        citationsLabel,
        this
    );
    auto* citationsHeader = new QHBoxLayout;
    citationsHeader->addWidget(citationsLabel);
    citationsHeader->addWidget(citationsHelpButton);
    citationsHeader->addStretch();

    citationsWidget = new CitationListWidget(
        [this] {
            const auto key = selectedKey();
            return key ? participants.find(*key)->citations.items() : QList<SourceEntity>();
        },
        [this](IntegerPrimaryKey sourceId) { addCitation(sourceId); },
        [this](IntegerPrimaryKey sourceId) { removeCitation(sourceId); },
        this
    );

    auto* layout = new QVBoxLayout(this);
    layout->addLayout(listLayout, 1);
    layout->addWidget(ownHint);
    layout->addLayout(citationsHeader);
    layout->addWidget(citationsWidget, 1);

    connect(addButton, &QPushButton::clicked, this, &EventParticipantsWidget::addParticipant);
    connect(changeRoleButton, &QPushButton::clicked, this, &EventParticipantsWidget::changeRole);
    connect(removeButton, &QPushButton::clicked, this, &EventParticipantsWidget::removeParticipant);
    connect(view, &QAbstractItemView::doubleClicked, this, &EventParticipantsWidget::changeRole);
    connect(view->selectionModel(), &QItemSelectionModel::selectionChanged, this, [this] { updateSelection(); });

    refresh(std::nullopt);
}

qsizetype EventParticipantsWidget::count() const {
    return participants.size();
}

void EventParticipantsWidget::setOwnRole(const QString& role) {
    if (participants.find(ownKey)->relation.role == role) {
        return;
    }
    participants.edit(ownKey, [&](EventParticipant& p) { p.relation.role = role; });
    refresh(selectedKey());
}

void EventParticipantsWidget::addPendingParticipant(const IntegerPrimaryKey personId, const QString& role) {
    const bool known = participants
                           .findKey([&](const EventParticipant& p) {
                               return p.relation.personId == personId && p.relation.role == role;
                           })
                           .has_value();
    if (known) {
        return;
    }
    participants.add({.relation = participantForPerson(personId, role), .citations = {}});
    refresh(std::nullopt);
    Q_EMIT countChanged();
}

bool EventParticipantsWidget::save(IntegerPrimaryKey eventId) {
    const EventRepository repo;
    // A copy: commit() changes the list it saves, but the update step only gets a const participant.
    const auto saveCitations = [&repo](PendingList<SourceEntity> citations, IntegerPrimaryKey relationId) {
        return citations.commit(
            [&](SourceEntity& source) { return repo.addEventRelationCitation(relationId, source.id); },
            [&](const SourceEntity& source) { return repo.removeEventRelationCitation(relationId, source.id); }
        );
    };

    return participants.commit(
        [&](EventParticipant& participant) {
            const auto relationId =
                repo.insertEventRelation(eventId, participant.relation.personId, participant.relation.role);
            if (!relationId) {
                return false;
            }
            participant.relation.id = *relationId;
            participant.relation.eventId = eventId;
            return saveCitations(participant.citations, *relationId);
        },
        [&](const EventParticipant& participant) {
            return repo.updateEventRelationRole(participant.relation.id, participant.relation.role) &&
                   saveCitations(participant.citations, participant.relation.id);
        },
        [&](const EventParticipant& participant) { return repo.deleteEventRelation(participant.relation.id); }
    );
}

QList<EventParticipantEntity> EventParticipantsWidget::currentParticipants() const {
    QList<EventParticipantEntity> result;
    for (const auto& participant: participants.items()) {
        result.append(participant.relation);
    }
    return result;
}

void EventParticipantsWidget::refresh(std::optional<Key> select) {
    model->setItems(participants.items());
    Q_EMIT participantsChanged();
    if (select) {
        if (const auto row = participants.keys().indexOf(*select); row >= 0) {
            view->selectRow(static_cast<int>(row));
        }
    }
    updateSelection();
}

void EventParticipantsWidget::updateSelection() {
    const auto key = selectedKey();

    changeRoleButton->setEnabled(key.has_value());
    removeButton->setEnabled(key && *key != ownKey);
    citationsWidget->setEnabled(key.has_value());
    citationsWidget->reload();
}

void EventParticipantsWidget::addParticipant() {
    const auto personId = PersonChooser::selectPerson(this);
    if (!personId.isValid()) {
        return;
    }

    auto participant = participantForPerson(personId.toLongLong(), {});
    const auto role = askRole(participantLabel(participant), {});
    if (!role || refuseDuplicateRole(participant, *role)) {
        return;
    }
    participant.role = *role;

    refresh(participants.add({.relation = std::move(participant), .citations = {}}));
    Q_EMIT countChanged();
}

void EventParticipantsWidget::changeRole() {
    const auto key = selectedKey();
    if (!key) {
        return;
    }

    const auto relation = participants.find(*key)->relation;
    const auto role = askRole(participantLabel(relation), relation.role);
    if (!role || *role == relation.role || refuseDuplicateRole(relation, *role)) {
        return;
    }

    participants.edit(*key, [&](EventParticipant& p) { p.relation.role = *role; });
    refresh(key);
    if (*key == ownKey) {
        Q_EMIT ownRoleChanged(*role);
    }
}

void EventParticipantsWidget::removeParticipant() {
    const auto key = selectedKey();
    if (!key || *key == ownKey) {
        return;
    }
    participants.remove(*key);
    refresh(std::nullopt);
    Q_EMIT countChanged();
}

void EventParticipantsWidget::addCitation(IntegerPrimaryKey sourceId) {
    if (const auto key = selectedKey(); key) {
        participants.edit(*key, [&](EventParticipant& p) { addPendingCitation(p.citations, sourceId); });
        refresh(key);
    }
}

void EventParticipantsWidget::removeCitation(IntegerPrimaryKey sourceId) {
    if (const auto key = selectedKey(); key) {
        participants.edit(*key, [&](EventParticipant& p) { removePendingCitation(p.citations, sourceId); });
        refresh(key);
    }
}

std::optional<QString> EventParticipantsWidget::askRole(const QString& person, const QString& current) {
    auto roles = EventRolesModel().stringList();
    if (!current.isEmpty() && !roles.contains(current)) {
        roles.prepend(current);
    }
    const auto currentIndex = current.isEmpty() ? 0 : static_cast<int>(roles.indexOf(current));

    bool ok = false;
    const auto chosen = QInputDialog::getItem(
        this,
        i18nc("@title:window %1 is a person with their ID", "Role of %1", person),
        i18nc("@label:listbox", "Role:"),
        roles,
        currentIndex,
        true,
        &ok
    );
    const auto role = chosen.trimmed();
    if (!ok || role.isEmpty()) {
        return std::nullopt;
    }
    return role;
}

bool EventParticipantsWidget::refuseDuplicateRole(const EventParticipantEntity& participant, const QString& role) {
    const auto duplicate = participants.findKey([&](const EventParticipant& p) {
        return p.relation.personId == participant.personId && p.relation.role == role;
    });
    if (duplicate) {
        QMessageBox::information(
            this,
            i18nc("@title:window", "Already a Participant"),
            i18nc(
                "@info %1 is a person with their ID, %2 a role",
                "%1 already has the role %2 in this event.",
                participantLabel(participant),
                EventRoles::toDisplayString(role)
            )
        );
    }
    return duplicate.has_value();
}

std::optional<EventParticipantsWidget::Key> EventParticipantsWidget::selectedKey() const {
    const auto rows = view->selectionModel()->selectedRows();
    if (rows.isEmpty()) {
        return std::nullopt;
    }
    return participants.keys().at(rows.constFirst().row());
}
