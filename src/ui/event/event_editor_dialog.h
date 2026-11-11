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

    static void showDialogForNewEvent(IntegerPrimaryKey personId, QWidget* parent);
    static void showDialogForExistingEvent(
        IntegerPrimaryKey eventId,
        const QString& role,
        IntegerPrimaryKey relationId,
        IntegerPrimaryKey personId,
        QWidget* parent
    );

public Q_SLOTS:
    void accept() override;

    void editNoteWithEditor();

private:
    void setupUi();
    void setupGeneralTab();
    void setupParticipantsTab();
    void setupSourcesTab();

    void updateWindowTitle();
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

    EventEditorDialogLocationPathsModel* locationsModel {};
    EventParticipantsWidget* participantsWidget {};
    QWidget* sourcesTab {};
    CitationListWidget* eventCitationsWidget {};
};
