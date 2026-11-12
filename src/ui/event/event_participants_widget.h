/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "database/event/event_entities.h"
#include "database/schema.h"
#include "database/source/source_entities.h"
#include "model/object_table_model.h"
#include "utils/pending_list.h"

#include <QWidget>
#include <optional>

class CitationListWidget;
class QPushButton;
class QTableView;

/**
 * A participant of an event as edited in the event editor: the relation, with the sources for that participation.
 * New participants have no relation ID yet.
 */
struct EventParticipant {
    EventParticipantEntity relation;
    PendingList<SourceEntity> citations;
};

/**
 * The participants tab of the event editor: everyone who took part in the event, their roles and the sources for
 * their part in it. Nothing is saved until save() is called.
 *
 * The person the editor was opened for is always a participant and cannot be removed here.
 */
class EventParticipantsWidget : public QWidget {
    Q_OBJECT

public:
    /**
     * @param eventId The event, or nothing for a new event.
     * @param personId The person the editor was opened for.
     * @param ownRelationId Their relation to an existing event. For a new event, they are added with ownRole.
     */
    EventParticipantsWidget(
        std::optional<IntegerPrimaryKey> eventId,
        IntegerPrimaryKey personId,
        std::optional<IntegerPrimaryKey> ownRelationId,
        const QString& ownRole,
        QWidget* parent = nullptr
    );

    [[nodiscard]] qsizetype count() const;

    /**
     * Changes the role of the person the editor was opened for, as chosen on the General tab.
     */
    void setOwnRole(const QString& role);

    /**
     * Adds a participant, as with the Add button; for an editor that opens with more people than its own person.
     * Nothing happens if the person already has the role.
     */
    void addPendingParticipant(IntegerPrimaryKey personId, const QString& role);

    /**
     * The participants as they are now, with the changes that are not saved yet.
     */
    [[nodiscard]] QList<EventParticipantEntity> currentParticipants() const;

    /**
     * Saves the changes for the given event. Call inside the transaction of the editor.
     */
    [[nodiscard]] bool save(IntegerPrimaryKey eventId);

Q_SIGNALS:
    /**
     * A participant was added or removed.
     */
    void countChanged();

    /**
     * The role of the person the editor was opened for was changed on this tab.
     */
    void ownRoleChanged(const QString& role);

    /**
     * A participant was added or removed, or their role changed.
     */
    void participantsChanged();

private:
    using Key = PendingList<EventParticipant>::Key;

    void refresh(std::optional<Key> select);
    void updateSelection();
    void addParticipant();
    void changeRole();
    void removeParticipant();
    void addCitation(IntegerPrimaryKey sourceId);
    void removeCitation(IntegerPrimaryKey sourceId);

    [[nodiscard]] std::optional<QString> askRole(const QString& person, const QString& current);
    [[nodiscard]] bool refuseDuplicateRole(const EventParticipantEntity& participant, const QString& role);
    [[nodiscard]] std::optional<Key> selectedKey() const;

    PendingList<EventParticipant> participants;
    const Key ownKey;

    ObjectTableModel<EventParticipant>* model;
    QTableView* view;
    QPushButton* changeRoleButton;
    QPushButton* removeButton;
    CitationListWidget* citationsWidget;
};
