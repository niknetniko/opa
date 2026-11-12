/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "database/event/event_entities.h"
#include "database/schema.h"
#include "database/source/source_entities.h"
#include "utils/pending_list.h"

#include <QDialog>
#include <optional>

class CitationListWidget;
class EventEditorDialogLocationPathsModel;
class EventParticipantsWidget;

class EventEditorDialogTypesModel;
class KMessageWidget;

namespace Ui {
class EventEditorForm;
}

class EventEditorDialog : public QDialog {
    Q_OBJECT

public:
    EventEditorDialog(IntegerPrimaryKey personId, QWidget* parent);
    EventEditorDialog(
        const EventEntity& event,
        const QString& role,
        IntegerPrimaryKey relationId,
        IntegerPrimaryKey personId,
        QWidget* parent
    );

    /**
     * A participant of a new event other than the person the editor is opened for.
     */
    struct OtherParticipant {
        IntegerPrimaryKey personId = -1;
        QString role;
    };

    static void showDialogForNewEvent(IntegerPrimaryKey personId, QWidget* parent);
    /**
     * Opens the editor for a new event of the given type, such as a Marriage, with the person in the given role and
     * the other participants already added. Nothing is saved until OK.
     */
    static void showDialogForNewEvent(
        IntegerPrimaryKey personId,
        const QString& role,
        const QString& type,
        const QList<OtherParticipant>& others,
        QWidget* parent
    );
    /**
     * Opens the editor for an existing event, for one of its participants.
     *
     * @return The dialog, or nullptr if the event does not exist.
     */
    static EventEditorDialog* showDialogForExistingEvent(
        IntegerPrimaryKey eventId,
        const QString& role,
        IntegerPrimaryKey relationId,
        IntegerPrimaryKey personId,
        QWidget* parent
    );

public Q_SLOTS:
    void accept() override;

    void editNoteWithEditor();

    /**
     * Shows the Sources tab, for an editor opened to change the sources of the event.
     */
    void showSourcesTab() const;

    /**
     * Adds a participant that is saved on OK, such as a parent for an editor opened to add a child to a family.
     * Nothing happens if the person already has the role.
     */
    void addParticipant(IntegerPrimaryKey otherPersonId, const QString& otherRole) const;

private:
    void setupUi();
    void setupGeneralTab();
    void setupParticipantsTab();
    void setupSourcesTab();

    void updateWindowTitle();
    /**
     * Warns when two people are the father, or the mother, on a child event such as a birth.
     */
    void updateParentsWarning() const;
    void updateTabTitles() const;
    void updateOthersLink();
    void selectLocation(IntegerPrimaryKey locationId);
    [[nodiscard]] std::optional<IntegerPrimaryKey> selectedLocationId() const;
    /**
     * The ID of the event, or empty for a new event that has not been saved yet.
     */
    [[nodiscard]] std::optional<IntegerPrimaryKey> existingEventId() const;

    Ui::EventEditorForm* form;
    /**
     * The event being edited: loaded from the database, or default-built for a new event (with id -1).
     * The form is copied into it on accept; fields the form doesn't show keep their value.
     */
    EventEntity event;
    IntegerPrimaryKey personId;
    QString role;
    std::optional<IntegerPrimaryKey> relationId;
    QString personName;

    PendingList<SourceEntity> eventCitationsPending;

    EventEditorDialogTypesModel* typesModel {};
    EventEditorDialogLocationPathsModel* locationsModel {};
    EventParticipantsWidget* participantsWidget {};
    QWidget* sourcesTab {};
    KMessageWidget* parentsWarning {};
    CitationListWidget* eventCitationsWidget {};
};
