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
#include "database/source/source_repository.h"
#include "dates/genealogical_date.h"
#include "event_editor_dialog_location_paths_model.h"
#include "event_editor_dialog_types_model.h"
#include "event_list_model.h"
#include "event_roles_model.h"
#include "ui/date/genealogical_date_edit.h"
#include "ui/location/location_editor_dialog.h"
#include "ui/media/media_list_widget.h"
#include "ui/note/note_editor_dialog.h"
#include "ui/source/citation_list_widget.h"
#include "ui_event_editor_dialog.h"
#include "widgets/form_spacing.h"
#include "widgets/formatted_identifier_delegate.h"

#include <KLocalizedString>
#include <QComboBox>
#include <QLabel>
#include <QMessageBox>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

EventEditorDialog::EventEditorDialog(IntegerPrimaryKey personId, QWidget* parent) :
    QDialog(parent),
    form(new Ui::EventEditorForm),
    personId(personId),
    eventCitationsPending(
        {},
        [](const SourceEntity& e) { return e.id; },
        [](IntegerPrimaryKey id) { return SourceRepository().findById(id); }
    ),
    relationCitationsPending(
        {},
        [](const SourceEntity& e) { return e.id; },
        [](IntegerPrimaryKey id) { return SourceRepository().findById(id); }
    ) {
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
    eventCitationsPending(
        EventRepository().findCitationsForEvent(eventId),
        [](const SourceEntity& e) { return e.id; },
        [](IntegerPrimaryKey id) { return SourceRepository().findById(id); }
    ),
    relationCitationsPending(
        EventRepository().findCitationsForEventRelation(relationId),
        [](const SourceEntity& e) { return e.id; },
        [](IntegerPrimaryKey id) { return SourceRepository().findById(id); }
    ) {
    setupUi();

    // Load the event data and pre-fill the form.
    const EventRepository repo;
    if (const auto event = repo.findEventById(eventId); event) {
        form->eventDateEdit->setDate(GenealogicalDate::fromDatabase(event->date));
        form->eventNameEdit->setText(event->name);
        form->noteEdit->setTextOrHtml(event->note);
        form->eventTypeComboBox->setCurrentText(event->type);
        form->eventRoleComboBox->setCurrentText(role);

        if (event->locationId.has_value()) {
            selectLocation(*event->locationId);
        }
    } else {
        qWarning() << "Event" << eventId << "not found in database — form will open with empty fields";
    }

    showOthersInvolved();
    updateWindowTitle();
}

void EventEditorDialog::setupUi() {
    form->setupUi(this);

    if (const auto person = PersonRepository().findDisplayById(personId); person) {
        personName = construct_display_name(person->titles, person->givenNames, person->prefix, person->surname);
    }

    form->eventDateEdit->setContextProvider([this] {
        const auto type = EventTypes::toDisplayString(form->eventTypeComboBox->currentText());
        if (eventId.has_value()) {
            return i18nc(
                "%1 is the event type, %2 its ID",
                "Date of %1 [%2]",
                type,
                format_id(FormattedIdentifierDelegate::EVENT, *eventId)
            );
        }
        return i18nc("%1 is the event type", "Date of %1", type);
    });
    connect(form->noteEditButton, &QPushButton::clicked, this, &EventEditorDialog::editNoteWithEditor);

    auto* typesModel = new EventEditorDialogTypesModel(this);
    form->eventTypeComboBox->setModel(typesModel);
    connect(form->eventTypeComboBox, &QComboBox::currentTextChanged, this, [this] { updateWindowTitle(); });

    auto* rolesModel = new EventRolesModel(this);
    form->eventRoleComboBox->setModel(rolesModel);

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

    form->noteEdit->enableRichTextMode();

    applyFormSpacing(form->generalLayout);

    // Without other participants, there is nothing to show.
    form->othersHintLabel->hide();

    // Sources tab — always present.
    auto* sourcesTab = new QWidget;
    auto* sourcesLayout = new QVBoxLayout(sourcesTab);

    auto* relationLabel = new QLabel(i18n("Participation sources"), sourcesTab);
    sourcesLayout->addWidget(relationLabel);
    eventRelationCitationsWidget = new CitationListWidget(
        [this] {
            updateTabTitles();
            return relationCitationsPending.items();
        },
        [this](IntegerPrimaryKey sourceId) { return relationCitationsPending.add(sourceId); },
        [this](IntegerPrimaryKey sourceId) { return relationCitationsPending.remove(sourceId); },
        sourcesTab
    );
    sourcesLayout->addWidget(eventRelationCitationsWidget);

    auto* eventCitationsLabel = new QLabel(i18n("Event sources"), sourcesTab);
    sourcesLayout->addWidget(eventCitationsLabel);
    eventCitationsWidget = new CitationListWidget(
        [this] {
            updateTabTitles();
            return eventCitationsPending.items();
        },
        [this](IntegerPrimaryKey sourceId) { return eventCitationsPending.add(sourceId); },
        [this](IntegerPrimaryKey sourceId) { return eventCitationsPending.remove(sourceId); },
        sourcesTab
    );
    sourcesLayout->addWidget(eventCitationsWidget);
    sourcesLayout->addStretch();
    sourcesTabIndex = form->tabWidget->addTab(sourcesTab, QString());

    // Media tab — only when editing an existing event.
    if (eventId.has_value() || relationId.has_value()) {
        auto* mediaTab = new QWidget;
        auto* mediaLayout = new QVBoxLayout(mediaTab);

        if (eventId.has_value()) {
            const auto capturedEventId = *eventId;
            auto* eventMediaLabel = new QLabel(i18n("Event media"), mediaTab);
            mediaLayout->addWidget(eventMediaLabel);
            auto* eventMediaWidget = new MediaListWidget(
                [this, capturedEventId] {
                    auto media = MediaRepository().findForEvent(capturedEventId);
                    eventMediaCount = media.size();
                    updateTabTitles();
                    return media;
                },
                [capturedEventId](IntegerPrimaryKey mediaId) {
                    return MediaRepository().attachToEvent(capturedEventId, mediaId);
                },
                [capturedEventId](IntegerPrimaryKey mediaId) {
                    return MediaRepository().detachFromEvent(capturedEventId, mediaId);
                },
                mediaTab
            );
            mediaLayout->addWidget(eventMediaWidget);
        }

        if (relationId.has_value()) {
            const auto capturedRelationId = *relationId;
            auto* relationMediaLabel = new QLabel(i18n("Participation media"), mediaTab);
            mediaLayout->addWidget(relationMediaLabel);
            auto* relationMediaWidget = new MediaListWidget(
                [this, capturedRelationId] {
                    auto media = MediaRepository().findForEventRelation(capturedRelationId);
                    relationMediaCount = media.size();
                    updateTabTitles();
                    return media;
                },
                [capturedRelationId](IntegerPrimaryKey mediaId) {
                    return MediaRepository().attachToEventRelation(capturedRelationId, mediaId);
                },
                [capturedRelationId](IntegerPrimaryKey mediaId) {
                    return MediaRepository().detachFromEventRelation(capturedRelationId, mediaId);
                },
                mediaTab
            );
            mediaLayout->addWidget(relationMediaWidget);
        }

        mediaLayout->addStretch();
        mediaTabIndex = form->tabWidget->addTab(mediaTab, QString());
    }

    updateTabTitles();
}

void EventEditorDialog::updateWindowTitle() {
    const auto formattedPersonId = format_id(FormattedIdentifierDelegate::PERSON, personId);

    if (!eventId.has_value()) {
        if (personName.isEmpty()) {
            setWindowTitle(i18nc("@title:window %1 is the ID of a person", "New Event for %1", formattedPersonId));
        } else {
            setWindowTitle(i18nc(
                "@title:window %1 is the name of a person, %2 their ID",
                "New Event for %1 [%2]",
                personName,
                formattedPersonId
            ));
        }
        return;
    }

    const auto type = EventTypes::toDisplayString(form->eventTypeComboBox->currentText());
    const auto formattedEventId = format_id(FormattedIdentifierDelegate::EVENT, *eventId);
    if (personName.isEmpty()) {
        setWindowTitle(
            i18nc("@title:window %1 is the event type, %2 the ID of the event", "Edit %1 [%2]", type, formattedEventId)
        );
    } else {
        setWindowTitle(i18nc(
            "@title:window %1 is the event type, %2 the name of a person, %3 the ID of the event",
            "Edit %1 of %2 [%3]",
            type,
            personName,
            formattedEventId
        ));
    }
}

void EventEditorDialog::updateTabTitles() {
    // Called from the loaders of the list widgets, which may run before the tabs exist.
    if (sourcesTabIndex >= 0) {
        const auto sources = eventCitationsPending.items().size() + relationCitationsPending.items().size();
        form->tabWidget->setTabText(
            sourcesTabIndex,
            i18nc("@title:tab %1 is the number of sources", "Sources (%1)", sources)
        );
    }
    if (mediaTabIndex >= 0) {
        form->tabWidget->setTabText(
            mediaTabIndex,
            i18nc("@title:tab %1 is the number of media items", "Media (%1)", eventMediaCount + relationMediaCount)
        );
    }
}

void EventEditorDialog::showOthersInvolved() {
    QStringList others;
    const PersonRepository personRepo;
    for (const auto& relation: EventRepository().findRelationsForEvent(*eventId)) {
        if (relation.id == relationId) {
            continue;
        }
        const auto id = format_id(FormattedIdentifierDelegate::PERSON, relation.personId);
        const auto otherRole = EventRoles::toDisplayString(relation.role);
        if (const auto person = personRepo.findDisplayById(relation.personId); person) {
            const auto name =
                construct_display_name(person->titles, person->givenNames, person->prefix, person->surname);
            others.append(i18nc(
                "@info %1 is the name of a person, %2 their ID, %3 their role in the event",
                "%1 [%2] (%3)",
                name,
                id,
                otherRole
            ));
        } else {
            others.append(
                i18nc("@info %1 is the ID of a person, %2 their role in the event", "%1 (%2)", id, otherRole)
            );
        }
    }

    if (others.isEmpty()) {
        form->othersHintLabel->hide();
        return;
    }
    form->othersHintLabel->setHint(
        i18nc("@info %1 is a list of people", "Also involved: %1", others.join(i18nc("@info list separator", ", ")))
    );
    form->othersHintLabel->show();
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

void EventEditorDialog::accept() {
    // Collect values from widgets before the transaction.
    auto type = form->eventTypeComboBox->currentText();

    auto date = form->eventDateEdit->date().toDatabaseFormat();
    auto name = form->eventNameEdit->text();
    auto note = form->noteEdit->textOrHtml();
    auto role = form->eventRoleComboBox->currentText();
    auto selectedLocationId = this->selectedLocationId();

    const auto result = executeInTransaction([&] -> std::optional<bool> {
        EventRepository repo;

        if (!eventId.has_value()) {
            // New event: create everything.
            // TODO: allow assigning the new event to a family (family_id) so that marriage and
            // birth events created here participate in explicit family grouping.
            // Issue URL: https://github.com/niknetniko/opa/issues/62
            auto newEventId = repo.insertFullEvent(type, date, name, note, personId, role, selectedLocationId);
            if (!newEventId) {
                return std::nullopt;
            }

            auto createdEventId = *newEventId;
            eventId = createdEventId;

            // Look up the relation id for the just-created relation.
            auto relations = repo.findRelationsForEvent(createdEventId);
            if (relations.isEmpty()) {
                return std::nullopt;
            }
            relationId = relations.first().id;

            // Commit pending citations using the newly created relationId.
            eventCitationsPending.commit(
                [&](IntegerPrimaryKey sourceId) { return repo.addEventCitation(createdEventId, sourceId); },
                [&](IntegerPrimaryKey sourceId) { return repo.removeEventCitation(createdEventId, sourceId); }
            );
            relationCitationsPending.commit(
                [&](IntegerPrimaryKey sourceId) { return repo.addEventRelationCitation(*relationId, sourceId); },
                [&](IntegerPrimaryKey sourceId) { return repo.removeEventRelationCitation(*relationId, sourceId); }
            );
        } else {
            // Existing event: update fields.
            if (!repo.updateEvent(*eventId, type, date, name, note, selectedLocationId)) {
                return std::nullopt;
            }
            if (role != this->role && !repo.updateEventRelationRole(*relationId, role)) {
                return std::nullopt;
            }

            // Commit pending citation changes.
            eventCitationsPending.commit(
                [&](IntegerPrimaryKey sourceId) { return repo.addEventCitation(*eventId, sourceId); },
                [&](IntegerPrimaryKey sourceId) { return repo.removeEventCitation(*eventId, sourceId); }
            );
            relationCitationsPending.commit(
                [&](IntegerPrimaryKey sourceId) { return repo.addEventRelationCitation(*relationId, sourceId); },
                [&](IntegerPrimaryKey sourceId) { return repo.removeEventRelationCitation(*relationId, sourceId); }
            );
        }

        return true;
    });

    if (result) {
        QDialog::accept();
    } else {
        qWarning() << "Failed to save event for person" << personId;
        QMessageBox::critical(this, i18n("Save failed"), i18n("Could not save the event. Please try again."));
    }
}

void EventEditorDialog::reject() {
    QDialog::reject();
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

void EventEditorDialog::editNoteWithEditor() {
    const auto currentText = form->noteEdit->textOrHtml();
    if (const auto note = NoteEditorDialog::editText(currentText, i18n("Edit note"), this); !note.isEmpty()) {
        form->noteEdit->setTextOrHtml(note);
    }
}
