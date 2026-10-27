/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "database/schema.h"
#include "database/source/source_entities.h"
#include "utils/pending_list_model.h"

#include <QDialog>
#include <optional>

class CitationListWidget;
class EventEditorDialogLocationPathsModel;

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
    void reject() override;

    void editNoteWithEditor();

private:
    void setupUi();
    void updateWindowTitle();
    void updateTabTitles();
    void showOthersInvolved();
    void selectLocation(IntegerPrimaryKey locationId);
    [[nodiscard]] std::optional<IntegerPrimaryKey> selectedLocationId() const;

    Ui::EventEditorForm* form;
    std::optional<IntegerPrimaryKey> eventId;
    IntegerPrimaryKey personId;
    QString role;
    std::optional<IntegerPrimaryKey> relationId;
    QString personName;

    int sourcesTabIndex = -1;
    int mediaTabIndex = -1;
    qsizetype eventMediaCount = 0;
    qsizetype relationMediaCount = 0;

    EventEditorDialogLocationPathsModel* locationsModel {};

    CitationListWidget* eventRelationCitationsWidget {};
    CitationListWidget* eventCitationsWidget {};

    PendingListModel<SourceEntity> eventCitationsPending;
    PendingListModel<SourceEntity> relationCitationsPending;
};
