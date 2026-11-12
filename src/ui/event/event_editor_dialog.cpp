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
#include "database/name/names.h"
#include "database/person/person_repository.h"
#include "dates/genealogical_date.h"
#include "event_editor_dialog_location_paths_model.h"
#include "event_editor_dialog_types_model.h"
#include "event_participants_widget.h"
#include "event_roles_model.h"
#include "ui/date/genealogical_date_edit.h"
#include "ui/location/location_editor_dialog.h"
#include "ui/note/note_editor_dialog.h"
#include "ui/person/person_label.h"
#include "ui/source/citation_list_widget.h"
#include "ui_event_editor_dialog.h"
#include "utils/enum_utils.h"
#include "widgets/form_spacing.h"
#include "widgets/formatted_identifier_delegate.h"

#include <KContextualHelpButton>
#include <KLocalizedString>
#include <KMessageWidget>
#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QSignalBlocker>

using namespace Qt::StringLiterals;

EventEditorDialog::EventEditorDialog(const IntegerPrimaryKey personId, QWidget* parent) :
    QDialog(parent),
    form(new Ui::EventEditorForm),
    personId(personId),
    role(enumToString(EventRoles::Values::Primary)) {
    setupUi();
    updateWindowTitle();
}

EventEditorDialog::EventEditorDialog(
    const EventEntity& event,
    const QString& role,
    IntegerPrimaryKey relationId,
    const IntegerPrimaryKey personId,
    QWidget* parent
) :
    QDialog(parent),
    form(new Ui::EventEditorForm),
    event(event),
    personId(personId),
    role(role),
    relationId(relationId),
    eventCitationsPending(EventRepository().findCitationsForEvent(event.id)) {
    setupUi();

    form->eventDateEdit->setDate(GenealogicalDate::fromDatabase(event.date));
    form->eventNameEdit->setText(event.name);
    form->noteEdit->setTextOrHtml(event.note);
    form->eventTypeComboBox->setCurrentText(event.type);
    if (event.locationId) {
        selectLocation(*event.locationId);
    }

    updateWindowTitle();
}

void EventEditorDialog::showDialogForNewEvent(const IntegerPrimaryKey personId, QWidget* parent) {
    auto* dialog = new EventEditorDialog(personId, parent);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->show();
}

void EventEditorDialog::showDialogForNewEvent(
    const IntegerPrimaryKey personId,
    const QString& role,
    const QString& type,
    const QList<OtherParticipant>& others,
    QWidget* parent
) {
    auto* dialog = new EventEditorDialog(personId, parent);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    // The list only has the types of existing events, and a new tree may have no event of this type yet.
    dialog->typesModel->addFixedValue(type);
    dialog->form->eventTypeComboBox->setCurrentText(type);
    dialog->form->eventRoleComboBox->setCurrentText(role);
    dialog->participantsWidget->setOwnRole(role);
    for (const auto& [otherId, otherRole]: others) {
        dialog->addParticipant(otherId, otherRole);
    }
    dialog->show();
}

void EventEditorDialog::addParticipant(const IntegerPrimaryKey otherPersonId, const QString& otherRole) const {
    participantsWidget->addPendingParticipant(otherPersonId, otherRole);
}

EventEditorDialog* EventEditorDialog::showDialogForExistingEvent(
    const IntegerPrimaryKey eventId,
    const QString& role,
    const IntegerPrimaryKey relationId,
    const IntegerPrimaryKey personId,
    QWidget* parent
) {
    auto event = EventRepository().findEventById(eventId);

    if (!event) {
        qWarning() << "Event" << eventId << "not found in database";
        return nullptr;
    }
    auto* dialog = new EventEditorDialog(*event, role, relationId, personId, parent);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->show();
    return dialog;
}

void EventEditorDialog::showSourcesTab() const {
    form->tabWidget->setCurrentWidget(sourcesTab);
}

void EventEditorDialog::accept() {
    event.type = form->eventTypeComboBox->currentText();
    event.date = form->eventDateEdit->date().toDatabaseFormat();
    event.name = form->eventNameEdit->text();
    event.note = form->noteEdit->textOrHtml();
    event.locationId = selectedLocationId();

    const auto savedId = executeInTransaction([&] -> std::optional<IntegerPrimaryKey> {
        const EventRepository repo;

        // The participants, including the person this editor was opened for, are added below.
        const auto id = existingEventId() ? (repo.updateEvent(event) ? std::optional(event.id) : std::nullopt)
                                          : repo.insertEvent(event);
        if (!id) {
            return std::nullopt;
        }
        if (!participantsWidget->save(*id)) {
            return std::nullopt;
        }
        if (!eventCitationsPending.commit(
                [&](const SourceEntity& source) { return repo.addEventCitation(*id, source.id); },
                [&](const SourceEntity& source) { return repo.removeEventCitation(*id, source.id); }
            )) {
            return std::nullopt;
        }
        return id;
    });

    if (savedId) {
        event.id = *savedId;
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

    parentsWarning = new KMessageWidget(this);
    parentsWarning->setMessageType(KMessageWidget::Warning);
    parentsWarning->setWordWrap(true);
    parentsWarning->setCloseButtonVisible(false);
    parentsWarning->hide();
    form->verticalLayout->insertWidget(0, parentsWarning);

    if (const auto person = PersonRepository().findDisplayById(personId); person) {
        personName = construct_display_name(person->titles, person->givenNames, person->prefix, person->surname);
    }

    setupGeneralTab();
    setupParticipantsTab();
    setupSourcesTab();

    updateOthersLink();
    updateTabTitles();

    connect(participantsWidget, &EventParticipantsWidget::participantsChanged, this, [this] {
        updateParentsWarning();
    });
    connect(form->eventTypeComboBox, &QComboBox::currentTextChanged, this, [this] { updateParentsWarning(); });
    updateParentsWarning();
}

void EventEditorDialog::updateParentsWarning() const {
    QStringList problems;
    const auto type = form->eventTypeComboBox->currentText();
    if (isValidEnum<EventTypes::Values>(type) &&
        EventTypes::childEventsInOrder().contains(enumFromString<EventTypes::Values>(type))) {
        const auto participants = participantsWidget->currentParticipants();
        for (const auto parentRole: {EventRoles::Values::Father, EventRoles::Values::Mother}) {
            const auto role = enumToString(parentRole);
            QStringList people;
            for (const auto& participant: participants) {
                if (participant.role == role) {
                    people.append(personLabel(
                        participant.personId,
                        construct_display_name(
                            participant.titles,
                            participant.givenNames,
                            participant.prefix,
                            participant.surname
                        )
                    ));
                }
            }
            if (people.size() > 1) {
                problems.append(i18nc(
                    "@info %1 is a role such as Father, %2 a list of people",
                    "%1: %2.",
                    EventRoles::toDisplayString(role),
                    people.join(i18nc("@item separator between people", ", "))
                ));
            }
        }
    }
    if (problems.isEmpty()) {
        parentsWarning->hide();
        return;
    }
    parentsWarning->setText(i18nc(
        "@info %1 lists the roles with the people who have them",
        "More than one person has the same parent role: %1 Remove the wrong one on the Participants tab.",
        problems.join(u' ')
    ));
    parentsWarning->show();
}

void EventEditorDialog::setupGeneralTab() {
    typesModel = new EventEditorDialogTypesModel(this);
    form->eventTypeComboBox->setModel(typesModel);
    connect(form->eventTypeComboBox, &QComboBox::currentTextChanged, this, &EventEditorDialog::updateWindowTitle);

    form->eventDateEdit->setContextProvider([this] {
        const auto type = EventTypes::toDisplayString(form->eventTypeComboBox->currentText());
        if (const auto id = existingEventId()) {
            return i18nc(
                "%1 is the event type, %2 its ID",
                "Date of %1 [%2]",
                type,
                format_id(FormattedIdentifierDelegate::EVENT, *id)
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
    participantsWidget = new EventParticipantsWidget(existingEventId(), personId, relationId, role);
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
        [this](const IntegerPrimaryKey sourceId) { addPendingCitation(eventCitationsPending, sourceId); },
        [this](const IntegerPrimaryKey sourceId) { removePendingCitation(eventCitationsPending, sourceId); },
        sourcesTab
    );
    connect(eventCitationsWidget, &CitationListWidget::reloaded, this, &EventEditorDialog::updateTabTitles);

    auto* layout = new QVBoxLayout(sourcesTab);
    layout->addLayout(header);
    layout->addWidget(eventCitationsWidget, 1);
    form->tabWidget->addTab(sourcesTab, QString());
}

void EventEditorDialog::updateWindowTitle() {
    const auto id = existingEventId();
    if (!id) {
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
        format_id(FormattedIdentifierDelegate::EVENT, *id)
    ));
}

void EventEditorDialog::updateTabTitles() const {
    auto* tabs = form->tabWidget;
    tabs->setTabText(
        tabs->indexOf(participantsWidget),
        i18nc("@title:tab %1 is the number of participants", "Participants (%1)", participantsWidget->count())
    );
    tabs->setTabText(
        tabs->indexOf(sourcesTab),
        i18nc("@title:tab %1 is the number of sources", "Sources (%1)", eventCitationsWidget->count())
    );
}

void EventEditorDialog::updateOthersLink() {
    const auto others = participantsWidget->count() - 1;
    const auto text = others > 0 ? i18ncp("@info", "%1 other person involved", "%1 other people involved", others)
                                 : i18nc("@info", "Nobody else involved");
    form->othersLabel->setText(u"<a href=\"#participants\">%1</a>"_s.arg(text.toHtmlEscaped()));
}

void EventEditorDialog::selectLocation(const IntegerPrimaryKey locationId) {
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

std::optional<IntegerPrimaryKey> EventEditorDialog::existingEventId() const {
    if (event.id < 0) {
        return std::nullopt;
    }
    return event.id;
}
