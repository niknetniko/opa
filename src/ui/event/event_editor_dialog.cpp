/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "event_editor_dialog.h"

#include "database/database.h"
#include "database/event/event_repository.h"
#include "database/event/event_roles.h"
#include "database/event/event_types.h"
#include "database/media/media_repository.h"
#include "database/name/names.h"
#include "database/person/person_repository.h"
#include "dates/genealogical_date.h"
#include "event_editor_dialog_location_paths_model.h"
#include "event_editor_dialog_types_model.h"
#include "event_participants_widget.h"
#include "event_roles_model.h"
#include "ui/date/genealogical_date_edit.h"
#include "ui/location/location_editor_dialog.h"
#include "ui/media/media_list_widget.h"
#include "ui/note/note_editor_dialog.h"
#include "ui/person/person_label.h"
#include "ui/source/citation_list_widget.h"
#include "ui_event_editor_dialog.h"
#include "utils/enum_utils.h"
#include "widgets/form_spacing.h"
#include "widgets/formatted_identifier_delegate.h"

#include <KContextualHelpButton>
#include <KLocalizedString>
#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QSignalBlocker>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

EventEditorDialog::EventEditorDialog(IntegerPrimaryKey personId, QWidget* parent) :
    QDialog(parent),
    form(new Ui::EventEditorForm),
    personId(personId),
    role(enumToString(EventRoles::Values::Primary)) {
    setupUi();
    updateWindowTitle();
}

EventEditorDialog::EventEditorDialog(
    IntegerPrimaryKey eventId,
    const QString& role,
    IntegerPrimaryKey relationId,
    IntegerPrimaryKey personId,
    QWidget* parent
) :
    QDialog(parent),
    form(new Ui::EventEditorForm),
    eventId(eventId),
    personId(personId),
    role(role),
    relationId(relationId),
    eventCitationsPending(EventRepository().findCitationsForEvent(eventId)) {
    setupUi();

    if (const auto event = EventRepository().findEventById(eventId); event) {
        form->eventDateEdit->setDate(GenealogicalDate::fromDatabase(event->date));
        form->eventNameEdit->setText(event->name);
        form->noteEdit->setTextOrHtml(event->note);
        form->eventTypeComboBox->setCurrentText(event->type);
        if (event->locationId) {
            selectLocation(*event->locationId);
        }
    } else {
        qWarning() << "Event" << eventId << "not found in database — form will open with empty fields";
    }

    updateWindowTitle();
}

void EventEditorDialog::showDialogForNewEvent(IntegerPrimaryKey personId, QWidget* parent) {
    auto* dialog = new EventEditorDialog(personId, parent);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->show();
}

void EventEditorDialog::showDialogForExistingEvent(
    IntegerPrimaryKey eventId,
    const QString& role,
    IntegerPrimaryKey relationId,
    IntegerPrimaryKey personId,
    QWidget* parent
) {
    auto* dialog = new EventEditorDialog(eventId, role, relationId, personId, parent);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->show();
}

void EventEditorDialog::accept() {
    const auto type = form->eventTypeComboBox->currentText();
    const auto date = form->eventDateEdit->date().toDatabaseFormat();
    const auto name = form->eventNameEdit->text();
    const auto note = form->noteEdit->textOrHtml();
    const auto locationId = selectedLocationId();

    // Only stored in the dialog once the transaction succeeded, so a retry after a rollback starts over.
    auto savedEventId = eventId;

    const auto result = executeInTransaction([&] -> std::optional<bool> {
        const EventRepository repo;

        if (!savedEventId) {
            // The participants, including the person this editor was opened for, are added below.
            // TODO: allow assigning the new event to a family (family_id) so that marriage and
            // birth events created here participate in explicit family grouping.
            // Issue URL: https://github.com/niknetniko/opa/issues/62
            savedEventId = repo.insertEvent(type);
        }
        if (!savedEventId || !repo.updateEvent(*savedEventId, type, date, name, note, locationId)) {
            return std::nullopt;
        }
        if (!participantsWidget->save(*savedEventId)) {
            return std::nullopt;
        }
        if (!eventCitationsPending.commit(
                [&](SourceEntity& source) { return repo.addEventCitation(*savedEventId, source.id); },
                [&](const SourceEntity& source) { return repo.removeEventCitation(*savedEventId, source.id); }
            )) {
            return std::nullopt;
        }
        return true;
    });

    if (result) {
        eventId = savedEventId;
        QDialog::accept();
    } else {
        qWarning() << "Failed to save event for person" << personId;
        QMessageBox::critical(
            this,
            i18nc("@title:window", "Save Failed"),
            i18n("Could not save the event. Please try again.")
        );
    }
}

void EventEditorDialog::editNoteWithEditor() {
    const auto currentText = form->noteEdit->textOrHtml();
    if (const auto note = NoteEditorDialog::editText(currentText, i18n("Edit note"), this); !note.isEmpty()) {
        form->noteEdit->setTextOrHtml(note);
    }
}

void EventEditorDialog::setupUi() {
    form->setupUi(this);

    if (const auto person = PersonRepository().findDisplayById(personId); person) {
        personName = construct_display_name(person->titles, person->givenNames, person->prefix, person->surname);
    }

    setupGeneralTab();
    setupParticipantsTab();
    setupSourcesTab();
    // Media is saved immediately instead of on OK, so it needs an event that exists.
    if (eventId) {
        setupMediaTab();
    }

    updateOthersLink();
    updateTabTitles();
}

void EventEditorDialog::setupGeneralTab() {
    form->eventTypeComboBox->setModel(new EventEditorDialogTypesModel(this));
    connect(form->eventTypeComboBox, &QComboBox::currentTextChanged, this, &EventEditorDialog::updateWindowTitle);

    form->eventDateEdit->setContextProvider([this] {
        const auto type = EventTypes::toDisplayString(form->eventTypeComboBox->currentText());
        if (eventId) {
            return i18nc(
                "%1 is the event type, %2 its ID",
                "Date of %1 [%2]",
                type,
                format_id(FormattedIdentifierDelegate::EVENT, *eventId)
            );
        }
        return i18nc("%1 is the event type", "Date of %1", type);
    });

    locationsModel = new EventEditorDialogLocationPathsModel(this);
    form->eventLocationComboBox->setModel(locationsModel);
    form->eventLocationComboBox->setModelColumn(EventEditorDialogLocationPathsModel::FULL_PATH);
    form->eventLocationComboBox->setPlaceholderText(i18n("No place"));
    form->eventLocationComboBox->setCurrentIndex(-1);
    connect(form->eventLocationNewButton, &QPushButton::clicked, this, [this] {
        if (const auto newId = LocationEditorDialog::showDialogForNewLocation(std::nullopt, this); newId.isValid()) {
            selectLocation(newId.toLongLong());
        }
    });

    form->eventRoleComboBox->setModel(new EventRolesModel(this));
    form->eventRoleComboBox->setInsertPolicy(QComboBox::NoInsert);
    form->eventRoleComboBox->setCurrentText(role);

    form->othersHelpButton->setHeightHintWidget(form->othersLabel);
    form->othersHelpButton->setContextualHelpText(xi18nc(
        "@info",
        "<para>The participants of an event share its type, date, place, title and description. Only their roles "
        "differ: the main person (for a birth, the one who was born), the parents, the witnesses and so on.</para>"
        "<para>Add and remove participants on the Participants tab.</para>"
    ));

    form->noteEdit->enableRichTextMode();
    connect(form->noteEditButton, &QPushButton::clicked, this, &EventEditorDialog::editNoteWithEditor);

    applyFormSpacing(form->generalLayout);
}

void EventEditorDialog::setupParticipantsTab() {
    participantsWidget = new EventParticipantsWidget(eventId, personId, relationId, role);
    form->tabWidget->addTab(participantsWidget, QString());

    connect(participantsWidget, &EventParticipantsWidget::countChanged, this, [this] {
        updateOthersLink();
        updateTabTitles();
    });
    connect(participantsWidget, &EventParticipantsWidget::ownRoleChanged, this, [this](const QString& newRole) {
        const QSignalBlocker blocker(form->eventRoleComboBox);
        form->eventRoleComboBox->setCurrentText(newRole);
    });
    connect(form->eventRoleComboBox, &QComboBox::currentTextChanged, participantsWidget, [this](const QString& text) {
        participantsWidget->setOwnRole(text.trimmed());
    });
    connect(form->othersLabel, &QLabel::linkActivated, this, [this] {
        form->tabWidget->setCurrentWidget(participantsWidget);
    });
}

void EventEditorDialog::setupSourcesTab() {
    sourcesTab = new QWidget;

    auto* label = new QLabel(i18nc("@label", "Sources for the event:"), sourcesTab);
    auto* helpButton = new KContextualHelpButton(
        xi18nc(
            "@info",
            "<para>These sources are for the event itself, such as the record of a birth.</para><para>Sources for "
            "the participation of one person are on the Participants tab, but in most cases sources should go on the "
            "event itself.</para>"
        ),
        label,
        sourcesTab
    );
    auto* header = new QHBoxLayout;
    header->addWidget(label);
    header->addWidget(helpButton);
    header->addStretch();

    eventCitationsWidget = new CitationListWidget(
        [this] { return eventCitationsPending.items(); },
        [this](IntegerPrimaryKey sourceId) { addPendingCitation(eventCitationsPending, sourceId); },
        [this](IntegerPrimaryKey sourceId) { removePendingCitation(eventCitationsPending, sourceId); },
        sourcesTab
    );
    connect(eventCitationsWidget, &CitationListWidget::reloaded, this, &EventEditorDialog::updateTabTitles);

    auto* layout = new QVBoxLayout(sourcesTab);
    layout->addLayout(header);
    layout->addWidget(eventCitationsWidget, 1);
    form->tabWidget->addTab(sourcesTab, QString());
}

void EventEditorDialog::setupMediaTab() {
    mediaTab = new QWidget;
    const auto event = *eventId;
    const auto relation = *relationId;

    eventMediaWidget = new MediaListWidget(
        [event] { return MediaRepository().findForEvent(event); },
        [event](IntegerPrimaryKey mediaId) { return MediaRepository().attachToEvent(event, mediaId); },
        [event](IntegerPrimaryKey mediaId) { return MediaRepository().detachFromEvent(event, mediaId); },
        mediaTab
    );
    relationMediaWidget = new MediaListWidget(
        [relation] { return MediaRepository().findForEventRelation(relation); },
        [relation](IntegerPrimaryKey mediaId) { return MediaRepository().attachToEventRelation(relation, mediaId); },
        [relation](IntegerPrimaryKey mediaId) { return MediaRepository().detachFromEventRelation(relation, mediaId); },
        mediaTab
    );
    connect(eventMediaWidget, &MediaListWidget::reloaded, this, &EventEditorDialog::updateTabTitles);
    connect(relationMediaWidget, &MediaListWidget::reloaded, this, &EventEditorDialog::updateTabTitles);

    auto* layout = new QVBoxLayout(mediaTab);
    layout->addWidget(new QLabel(i18n("Event media"), mediaTab));
    layout->addWidget(eventMediaWidget);
    layout->addWidget(new QLabel(i18n("Participation media"), mediaTab));
    layout->addWidget(relationMediaWidget);
    layout->addStretch();
    form->tabWidget->addTab(mediaTab, QString());
}

void EventEditorDialog::updateWindowTitle() {
    if (!eventId) {
        setWindowTitle(
            i18nc("@title:window %1 is a person with their ID", "New Event for %1", personLabel(personId, personName))
        );
        return;
    }

    const auto person = personName.isEmpty() ? format_id(FormattedIdentifierDelegate::PERSON, personId) : personName;
    setWindowTitle(i18nc(
        "@title:window %1 is the event type, %2 a person, %3 the ID of the event",
        "Edit %1 of %2 [%3]",
        EventTypes::toDisplayString(form->eventTypeComboBox->currentText()),
        person,
        format_id(FormattedIdentifierDelegate::EVENT, *eventId)
    ));
}

void EventEditorDialog::updateTabTitles() {
    auto* tabs = form->tabWidget;
    tabs->setTabText(
        tabs->indexOf(participantsWidget),
        i18nc("@title:tab %1 is the number of participants", "Participants (%1)", participantsWidget->count())
    );
    tabs->setTabText(
        tabs->indexOf(sourcesTab),
        i18nc("@title:tab %1 is the number of sources", "Sources (%1)", eventCitationsWidget->count())
    );
    if (mediaTab) {
        tabs->setTabText(
            tabs->indexOf(mediaTab),
            i18nc(
                "@title:tab %1 is the number of media items",
                "Media (%1)",
                eventMediaWidget->count() + relationMediaWidget->count()
            )
        );
    }
}

void EventEditorDialog::updateOthersLink() {
    const auto others = participantsWidget->count() - 1;
    const auto text = others > 0 ? i18ncp("@info", "%1 other person involved", "%1 other people involved", others)
                                 : i18nc("@info", "Nobody else involved");
    form->othersLabel->setText(u"<a href=\"#participants\">%1</a>"_s.arg(text.toHtmlEscaped()));
}

void EventEditorDialog::selectLocation(IntegerPrimaryKey locationId) {
    for (int row = 0; row < locationsModel->rowCount(); ++row) {
        if (const auto* location = locationsModel->itemAt(locationsModel->index(row, 0));
            location && location->id == locationId) {
            form->eventLocationComboBox->setCurrentIndex(row);
            return;
        }
    }
}

std::optional<IntegerPrimaryKey> EventEditorDialog::selectedLocationId() const {
    const auto row = form->eventLocationComboBox->currentIndex();
    if (const auto* location = locationsModel->itemAt(locationsModel->index(row, 0)); location) {
        return location->id;
    }
    return std::nullopt;
}
