/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "database/schema.h"
#include "database/source/source_entities.h"
#include "utils/pending_list.h"

#include <QDialog>
#include <optional>

class CitationListWidget;
class EventEditorDialogLocationPathsModel;
class EventParticipantsWidget;
class MediaListWidget;

namespace Ui {
class EventEditorForm;
}

class EventEditorDialog : public QDialog {
    Q_OBJECT

public:
    EventEditorDialog(IntegerPrimaryKey personId, QWidget* parent);
    EventEditorDialog(
        IntegerPrimaryKey eventId,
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
    void setupMediaTab();

    void updateWindowTitle();
    void updateTabTitles();
    void updateOthersLink();
    void selectLocation(IntegerPrimaryKey locationId);
    [[nodiscard]] std::optional<IntegerPrimaryKey> selectedLocationId() const;

    Ui::EventEditorForm* form;
    std::optional<IntegerPrimaryKey> eventId;
    IntegerPrimaryKey personId;
    QString role;
    std::optional<IntegerPrimaryKey> relationId;
    QString personName;

    PendingList<SourceEntity> eventCitationsPending;

    EventEditorDialogLocationPathsModel* locationsModel {};
    EventParticipantsWidget* participantsWidget {};
    QWidget* sourcesTab {};
    CitationListWidget* eventCitationsWidget {};
    QWidget* mediaTab {};
    MediaListWidget* eventMediaWidget {};
    MediaListWidget* relationMediaWidget {};
};
