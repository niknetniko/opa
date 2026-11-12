/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "family_create_dialog.h"

#include "database/database.h"
#include "database/event/event_repository.h"
#include "database/event/event_roles.h"
#include "database/event/event_types.h"
#include "database/family/family_editing.h"
#include "database/family/family_repository.h"
#include "database/name/names.h"
#include "database/person/person_repository.h"
#include "dates/date_formatter.h"
#include "ui/person/person_chooser.h"
#include "ui/person/person_create_dialog.h"
#include "ui/person/person_label.h"
#include "ui_family_create_dialog.h"
#include "utils/enum_utils.h"
#include "widgets/form_spacing.h"
#include "widgets/formatted_identifier_delegate.h"
#include "widgets/hint_label.h"

#include <KLocalizedString>
#include <KMessageWidget>
#include <QAction>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>
#include <algorithm>

using namespace Qt::StringLiterals;

namespace {
/**
 * A date and a place, as in "14 May 1880, Gent", leaving out what is missing.
 */
QString dateAndPlace(const GenealogicalDate& date, const QString& place) {
    QStringList parts;
    if (const auto text = formatDate(date); !text.isEmpty()) {
        parts.append(text);
    }
    if (!place.isEmpty()) {
        parts.append(place);
    }
    return parts.join(i18nc("@item separator between a date and a place", ", "));
}

QString displayName(const PersonFamilyMemberEntity& member) {
    return personLabel(
        member.personId,
        construct_display_name(member.titles, member.givenNames, member.prefix, member.surname)
    );
}

/**
 * The other partners of a person, over all families where they are a partner.
 */
QList<IntegerPrimaryKey> partnersOf(const QList<PersonFamilyMemberEntity>& members, const IntegerPrimaryKey personId) {
    QList<IntegerPrimaryKey> partners;
    for (const auto& member: members) {
        if (member.personPosition == FamilyPosition::Partner && member.position == FamilyPosition::Partner &&
            member.personId != personId && !partners.contains(member.personId)) {
            partners.append(member.personId);
        }
    }
    return partners;
}
}

FamilyCreateDialog::FamilyCreateDialog(const IntegerPrimaryKey personId, QWidget* parent) :
    QDialog(parent),
    form(new Ui::NewFamilyEditorForm),
    childId(personId) {
    // Replaced by the loaded birth below, if the child has one.
    birth.type = enumToString(EventTypes::Values::Birth);
    form->setupUi(this);
    setAttribute(Qt::WA_DeleteOnClose);
    applyFormSpacing(form->formLayout);

    if (const auto person = PersonRepository().findDisplayById(childId)) {
        childName = construct_display_name(person->titles, person->givenNames, person->prefix, person->surname);
    }
    setWindowTitle(
        i18nc("@title:window %1 is a person with their ID", "Parents of %1", personLabel(childId, childName))
    );
    const EventRepository events;
    if (const auto found = events.findPrimaryBirthEventForPerson(childId)) {
        if (auto loaded = events.findEventById(found->id)) {
            birth = std::move(*loaded);
        }
    }

    showOtherParents();

    form->partnerMessage->setMessageType(KMessageWidget::Information);
    form->partnerMessage->hide();
    auto* usePartner = new QAction(form->partnerMessage);
    form->partnerMessage->addAction(usePartner);
    connect(usePartner, &QAction::triggered, this, [this] {
        if (!suggestedPartner) {
            return;
        }
        if (suggestAsFather) {
            setParent(fatherId, form->fatherEdit, *suggestedPartner);
        } else {
            setParent(motherId, form->motherEdit, *suggestedPartner);
        }
    });

    setupParentRow(form->fatherEdit, fatherId);
    setupParentRow(form->motherEdit, motherId);
    connect(form->fatherSelectButton, &QPushButton::clicked, this, [this] {
        if (const auto id = PersonChooser::selectPerson(this); id.isValid()) {
            setParent(fatherId, form->fatherEdit, id.toLongLong());
        }
    });
    connect(form->motherSelectButton, &QPushButton::clicked, this, [this] {
        if (const auto id = PersonChooser::selectPerson(this); id.isValid()) {
            setParent(motherId, form->motherEdit, id.toLongLong());
        }
    });
    connect(form->fatherNewButton, &QPushButton::clicked, this, [this] {
        PersonCreateDialog addDialog(this);
        addDialog.exec();
        if (addDialog.addedPersonId.isValid()) {
            setParent(fatherId, form->fatherEdit, addDialog.addedPersonId.toLongLong());
        }
    });
    connect(form->motherNewButton, &QPushButton::clicked, this, [this] {
        PersonCreateDialog addDialog(this);
        addDialog.exec();
        if (addDialog.addedPersonId.isValid()) {
            setParent(motherId, form->motherEdit, addDialog.addedPersonId.toLongLong());
        }
    });

    updateBirthDetails();
    loadRecordedParents();

    connect(form->relationshipComboBox, &QComboBox::currentIndexChanged, this, [this] { updateRelationshipDetails(); });

    updateCouple();
}

FamilyCreateDialog::~FamilyCreateDialog() {
    delete form;
}

void FamilyCreateDialog::setupParentRow(QLineEdit* edit, std::optional<IntegerPrimaryKey>& parent) {
    // The field is read-only, so the clear button of QLineEdit does not show; this action does the same.
    auto* clear = edit->addAction(QIcon::fromTheme(u"edit-clear"_s), QLineEdit::TrailingPosition);
    clear->setToolTip(i18nc("@info:tooltip", "Clear"));
    clear->setVisible(false);
    connect(clear, &QAction::triggered, this, [this, edit, clear, &parent] {
        parent.reset();
        edit->clear();
        clear->setVisible(false);
        updateCouple();
    });
    connect(edit, &QLineEdit::textChanged, clear, [clear](const QString& text) { clear->setVisible(!text.isEmpty()); });
}

void FamilyCreateDialog::setParent(
    std::optional<IntegerPrimaryKey>& parent,
    QLineEdit* edit,
    const IntegerPrimaryKey personId
) {
    parent = personId;
    edit->setText(personSummary(personId));
    edit->setCursorPosition(0);
    updateCouple();
}

void FamilyCreateDialog::loadRecordedParents() {
    if (birth.id < 0) {
        return;
    }
    const auto father = enumToString(EventRoles::Values::Father);
    const auto mother = enumToString(EventRoles::Values::Mother);
    for (const auto& participant: EventRepository().findRelationsForEvent(birth.id)) {
        if (participant.role == father && !recordedFatherId) {
            recordedFatherId = participant.personId;
            setParent(fatherId, form->fatherEdit, participant.personId);
        } else if (participant.role == mother && !recordedMotherId) {
            recordedMotherId = participant.personId;
            setParent(motherId, form->motherEdit, participant.personId);
        }
    }
}

void FamilyCreateDialog::showOtherParents() {
    form->existingParentsMessage->hide();
    if (birth.id < 0) {
        return;
    }

    const auto father = enumToString(EventRoles::Values::Father);
    const auto mother = enumToString(EventRoles::Values::Mother);
    bool fatherSeen = false;
    bool motherSeen = false;
    QStringList parents;
    for (const auto& participant: EventRepository().findRelationsForEvent(birth.id)) {
        if (!EventRoles::isParentRole(participant.role)) {
            continue;
        }
        // The first father and mother are in the fields.
        if (participant.role == father && !fatherSeen) {
            fatherSeen = true;
            continue;
        }
        if (participant.role == mother && !motherSeen) {
            motherSeen = true;
            continue;
        }
        parents.append(i18nc(
            "@item %1 is a person with their ID, %2 their role",
            "%1 (%2)",
            personLabel(
                participant.personId,
                construct_display_name(
                    participant.titles,
                    participant.givenNames,
                    participant.prefix,
                    participant.surname
                )
            ),
            EventRoles::toDisplayString(participant.role)
        ));
    }
    if (parents.isEmpty()) {
        return;
    }

    form->existingParentsMessage->setMessageType(KMessageWidget::Information);
    form->existingParentsMessage->setText(i18ncp(
        "@info %2 is an event type with its ID, %3 a list of people with their role",
        "%2 also has this parent: %3. They stay on it.",
        "%2 also has these parents: %3. They stay on it.",
        parents.size(),
        i18nc(
            "@item %1 is an event type, %2 its ID",
            "%1 [%2]",
            EventTypes::toDisplayString(birth.type),
            format_id(FormattedIdentifierDelegate::EVENT, birth.id)
        ),
        parents.join(i18nc("@item separator between people", ", "))
    ));
    form->existingParentsMessage->show();
}

void FamilyCreateDialog::updateParentHints() const {
    const auto update = [](HintLabel* hint,
                           const std::optional<IntegerPrimaryKey> recorded,
                           const std::optional<IntegerPrimaryKey> chosen) {
        if (!recorded || recorded == chosen) {
            hint->hide();
            return;
        }
        const auto person = PersonRepository().findDisplayById(*recorded);
        const auto name = personLabel(
            *recorded,
            person ? construct_display_name(person->titles, person->givenNames, person->prefix, person->surname)
                   : QString()
        );
        hint->setHint(
            chosen ? i18nc("@info %1 is a person with their ID", "Replaces %1 on the birth.", name)
                   : i18nc("@info %1 is a person with their ID", "%1 is removed from the birth.", name),
            HintLabel::Kind::Warning
        );
        hint->show();
    };
    update(form->fatherHint, recordedFatherId, fatherId);
    update(form->motherHint, recordedMotherId, motherId);
}

bool FamilyCreateDialog::parentsChanged() const {
    return fatherId != recordedFatherId || motherId != recordedMotherId;
}

void FamilyCreateDialog::updateBirthDetails() {
    if (birth.id < 0) {
        form->birthDetails->setText(i18nc("@info", "None yet. An undated Birth is added for the parents."));
        return;
    }

    const auto type = EventTypes::toDisplayString(birth.type);
    const auto id = format_id(FormattedIdentifierDelegate::EVENT, birth.id);
    const auto found = EventRepository().findPrimaryBirthEventForPerson(childId);
    const auto when = found ? dateAndPlace(found->date, found->place) : QString();
    if (when.isEmpty()) {
        form->birthDetails->setText(
            i18nc("@info %1 is an event type, %2 its ID", "%1 [%2]. The parents are added to it.", type, id)
        );
    } else {
        form->birthDetails->setText(i18nc(
            "@info %1 is an event type, %2 its ID, %3 its date and place",
            "%1 [%2], %3. The parents are added to it.",
            type,
            id,
            when
        ));
    }
}

void FamilyCreateDialog::updateCouple() {
    relationshipChoices.clear();
    siblings.clear();
    familyEvents.clear();

    if (fatherId || motherId) {
        const auto parent = fatherId ? *fatherId : *motherId;
        const auto family = FamilyKey::of(parent, fatherId && motherId ? motherId : std::nullopt);
        const FamilyRepository families;
        for (const auto& member: families.findFamiliesOfPerson(parent)) {
            if (member.family == family && member.position == FamilyPosition::Child && member.personId != childId) {
                siblings.append(member);
            }
        }
        for (const auto& event: families.findRelationshipEventsOfPerson(parent)) {
            if (event.family == family) {
                familyEvents.append(event);
            }
        }
    }

    QStringList labels;
    labels.append(
        familyEvents.isEmpty() ? i18nc("@item:inlistbox no relationship event between the parents", "Not recorded")
                               : i18nc("@item:inlistbox no new relationship event between the parents", "No new event")
    );
    relationshipChoices.append(QString());

    if (fatherId && motherId) {
        for (const auto type: EventTypes::relationshipEventsInOrder()) {
            const auto value = enumToString(type);
            labels.append(i18nc("@item:inlistbox %1 is an event type", "New %1", EventTypes::toDisplayString(value)));
            relationshipChoices.append(value);
        }
    }

    {
        const QSignalBlocker blocker(form->relationshipComboBox);
        form->relationshipComboBox->clear();
        form->relationshipComboBox->addItems(labels);
        form->relationshipComboBox->setCurrentIndex(0);
    }
    updateRelationshipDetails();
    updatePartnerMessage();

    updateParentHints();
}

void FamilyCreateDialog::updatePartnerMessage() {
    suggestedPartner.reset();
    if (fatherId.has_value() != motherId.has_value()) {
        const auto known = fatherId ? *fatherId : *motherId;
        const auto partners = partnersOf(FamilyRepository().findFamiliesOfPerson(known), known);
        if (partners.size() == 1) {
            suggestedPartner = partners.first();
            suggestAsFather = !fatherId;
        }
    }

    if (!suggestedPartner) {
        form->partnerMessage->animatedHide();
        return;
    }

    const auto knownId = fatherId ? *fatherId : *motherId;
    const auto knownPerson = PersonRepository().findDisplayById(knownId);
    const auto knownName = knownPerson ? construct_display_name(
                                             knownPerson->titles,
                                             knownPerson->givenNames,
                                             knownPerson->prefix,
                                             knownPerson->surname
                                         )
                                       : format_id(FormattedIdentifierDelegate::PERSON, knownId);
    form->partnerMessage->setText(i18nc(
        "@info %1 is the name of a parent, %2 their partner with ID",
        "%1 has one partner: %2.",
        knownName,
        personSummary(*suggestedPartner)
    ));
    form->partnerMessage->actions().constFirst()->setText(
        suggestAsFather ? i18nc("@action:button", "Use as Father") : i18nc("@action:button", "Use as Mother")
    );
    form->partnerMessage->animatedShow();
}

void FamilyCreateDialog::updateRelationshipDetails() {
    const auto newEventType = relationshipChoices.value(form->relationshipComboBox->currentIndex());

    QStringList hints;
    if (!familyEvents.isEmpty()) {
        QStringList events;
        for (const auto& event: familyEvents) {
            const auto type = EventTypes::toDisplayString(event.type);
            const auto id = format_id(FormattedIdentifierDelegate::EVENT, event.eventId);
            const auto when = dateAndPlace(event.date, event.place);
            events.append(
                when.isEmpty() ? i18nc("@item %1 is an event type, %2 its ID", "%1 [%2]", type, id)
                               : i18nc(
                                     "@item %1 is an event type, %2 its ID, %3 its date and place",
                                     "%1 [%2], %3",
                                     type,
                                     id,
                                     when
                                 )
            );
        }
        hints.append(i18nc(
            "@info %1 is a list of events",
            "Already recorded: %1.",
            events.join(i18nc("@item separator between events", "; "))
        ));
    }
    if (!fatherId || !motherId) {
        hints.append(i18nc("@info", "Choose both parents to add an event between them."));
    } else if (!newEventType.isEmpty()) {
        hints.append(i18nc(
            "@info %1 is an event type",
            "An undated %1 is added between the parents.",
            EventTypes::toDisplayString(newEventType)
        ));
    } else if (familyEvents.isEmpty()) {
        hints.append(i18nc("@info", "A shared child already makes the parents a couple; no event is needed."));
    }
    form->relationshipHint->setHint(hints.join(u' '));

    QStringList names;
    for (const auto& member: siblings) {
        names.append(displayName(member));
    }
    const auto list = names.join(i18nc("@item separator between people", ", "));
    if (names.isEmpty()) {
        form->siblings->setText(i18nc("@info no other children of these parents", "None recorded"));
    } else if (fatherId && motherId) {
        form->siblings->setText(i18nc("@info %1 is a list of people", "Also children of this couple: %1", list));
    } else {
        form->siblings->setText(i18nc(
            "@info %1 is a list of people",
            "Also children of this parent, without another known parent: %1",
            list
        ));
    }

    form->buttonBox->button(QDialogButtonBox::Ok)->setEnabled(parentsChanged() || !newEventType.isEmpty());
}

void FamilyCreateDialog::accept() {

    const auto saved = executeInTransaction([this] -> std::optional<bool> {
        if (!saveParents()) {
            return std::nullopt;
        }
        return true;
    });

    if (saved) {
        QDialog::accept();
    } else {
        qWarning() << "Failed to save the parents of person" << childId;
        QMessageBox::critical(
            this,
            i18nc("@title:window", "Save Failed"),
            i18n("Could not save the parents. Please try again.")
        );
    }
}

bool FamilyCreateDialog::saveParents() const {
    const EventRepository events;
    const auto father = enumToString(EventRoles::Values::Father);
    const auto mother = enumToString(EventRoles::Values::Mother);

    if (parentsChanged()) {
        IntegerPrimaryKey birthId = birth.id;
        if (birthId < 0) {
            const auto newId = FamilyEditing::findOrAddBirth(childId);
            if (!newId) {
                qWarning() << "Could not add a birth event for person" << childId;
                return false;
            }
            birthId = *newId;
        }

        // The parent roles are all it takes: the family of the child follows from them. A new parent replaces the
        // recorded one; a cleared parent is removed.
        QList<FamilyEditing::ParentChoice> chosen;
        if (fatherId && fatherId != recordedFatherId) {
            chosen.append({.personId = *fatherId, .role = father});
        }
        if (motherId && motherId != recordedMotherId) {
            chosen.append({.personId = *motherId, .role = mother});
        }
        for (const auto& participant: events.findRelationsForEvent(birthId)) {
            const bool clearedFather = !fatherId && participant.role == father &&
                                       participant.personId == recordedFatherId;
            const bool clearedMother = !motherId && participant.role == mother &&
                                       participant.personId == recordedMotherId;
            if ((clearedFather || clearedMother) && !events.deleteEventRelation(participant.id)) {
                return false;
            }
        }
        if (!FamilyEditing::setParentsOnEvent(birthId, chosen, true)) {
            qWarning() << "Could not add the parents to birth event" << birthId;
            return false;
        }
    }

    const auto newEventType = relationshipChoices.value(form->relationshipComboBox->currentIndex());
    if (!newEventType.isEmpty() && fatherId && motherId &&
        !FamilyEditing::addRelationshipEvent(newEventType, *fatherId, *motherId, {}, std::nullopt)) {
        qWarning() << "Could not add a relationship event between" << *fatherId << "and" << *motherId;
        return false;
    }

    return true;
}
