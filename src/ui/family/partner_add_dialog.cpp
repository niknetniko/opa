/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "partner_add_dialog.h"

#include "database/database.h"
#include "database/event/event_types.h"
#include "database/family/family_editing.h"
#include "database/family/family_repository.h"
#include "database/name/names.h"
#include "database/person/person_repository.h"
#include "dates/date_formatter.h"
#include "ui/date/genealogical_date_edit.h"
#include "ui/location/location_field.h"
#include "ui/person/person_field.h"
#include "ui/person/person_label.h"
#include "utils/enum_utils.h"
#include "widgets/form_spacing.h"
#include "widgets/hint_label.h"

#include <KComboBox>
#include <KLocalizedString>
#include <KSeparator>
#include <QCheckBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

PartnerAddDialog::PartnerAddDialog(
    const IntegerPrimaryKey personId,
    const QList<IntegerPrimaryKey>& checkedChildren,
    QWidget* parent
) :
    QDialog(parent),
    personId(personId),
    personName(::personName(personId)) {
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowTitle(
        i18nc("@title:window %1 is a person with their ID", "Add Partner of %1", personLabel(personId, personName))
    );

    partnerField = new PersonField(this);

    typeComboBox = new KComboBox(this);
    for (const auto type: EventTypes::relationshipEventsInOrder()) {
        const auto value = enumToString(type);
        typeComboBox->addItem(EventTypes::toDisplayString(value), value);
    }
    typeComboBox->addItem(i18nc("@item:inlistbox no relationship event between the partners", "Not recorded"));

    dateEdit = new GenealogicalDateEdit(this);
    dateEdit->setContextProvider([this] {
        return i18nc("%1 is an event type", "Date of %1", typeComboBox->currentText());
    });
    locationField = new LocationField(this);

    auto* form = new QFormLayout;
    form->addRow(i18nc("@label:chooser", "Partner:"), partnerField);
    form->addRow(new KSeparator(this));
    form->addRow(i18nc("@label:listbox the kind of relationship event", "Recorded as:"), typeComboBox);
    form->addRow(i18nc("@label", "Date:"), dateEdit);
    form->addRow(i18nc("@label", "Place:"), locationField);
    applyFormSpacing(form);

    // The children of the person without another parent: those of the single-parent families of the person.
    for (const auto& member: FamilyRepository().findFamiliesOfPerson(personId)) {
        if (member.personPosition == FamilyPosition::Partner && member.position == FamilyPosition::Child &&
            !member.family.isCouple()) {
            const auto name = construct_display_name(member.titles, member.givenNames, member.prefix, member.surname);
            QString text = personLabel(member.personId, name);
            if (const auto born = formatDate(member.bornDate); !born.isEmpty()) {
                text = i18nc("@option:check %1 is a person with their ID, %2 their birth", "%1, born %2", text, born);
            }
            auto* checkBox = new QCheckBox(text, this);
            checkBox->setChecked(checkedChildren.contains(member.personId));
            children.append({.child = member, .checkBox = checkBox});
        }
    }
    childrenChangedByUser = !checkedChildren.isEmpty();

    if (!children.isEmpty()) {
        childrenIntro = new QLabel(this);
        childrenIntro->setWordWrap(true);
        auto* childrenLayout = new QVBoxLayout;
        childrenLayout->addWidget(childrenIntro);
        for (const auto& choice: children) {
            childrenLayout->addWidget(choice.checkBox);
            connect(choice.checkBox, &QCheckBox::clicked, this, [this] {
                childrenChangedByUser = true;
                updateState();
            });
        }
        auto* hint = new HintLabel(this);
        hint->setWordWrap(true);
        hint->setHint(i18nc("@info", "Children born after the date are checked; the others keep an unknown parent."));
        childrenLayout->addWidget(hint);
        form->addRow(new KSeparator(this));
        form->addRow(i18nc("@label", "Children:"), childrenLayout);
    }

    buttonBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttonBox, &QDialogButtonBox::accepted, this, &PartnerAddDialog::accept);
    connect(buttonBox, &QDialogButtonBox::rejected, this, &PartnerAddDialog::reject);

    auto* layout = new QVBoxLayout(this);
    layout->addLayout(form);
    layout->addStretch();
    layout->addWidget(buttonBox);

    connect(partnerField, &PersonField::personChanged, this, [this] { updateState(); });
    connect(typeComboBox, &QComboBox::currentIndexChanged, this, [this] { updateState(); });
    connect(dateEdit, &GenealogicalDateEdit::dateChanged, this, [this] { checkChildrenAfterDate(); });

    checkChildrenAfterDate();
    updateState();
    resize(sizeHint().expandedTo({560, 0}));
}

QString PartnerAddDialog::chosenType() const {
    return typeComboBox->currentData().toString();
}

void PartnerAddDialog::checkChildrenAfterDate() {
    if (!childrenChangedByUser) {
        const auto date = dateEdit->date().sortKey();
        for (const auto& [child, checkBox]: children) {
            const auto born = child.bornDate.sortKey();
            checkBox->setChecked(date && born && *born >= *date);
        }
    }
    updateState();
}

void PartnerAddDialog::updateState() const {
    const auto partner = partnerField->person();
    const auto partnerName = partner ? ::personName(*partner) : QString();
    if (childrenIntro != nullptr) {
        childrenIntro->setText(
            partner ? i18nc(
                          "@info %1 is the partner, %2 the person",
                          "Make %1 the other parent of the children of %2 without one:",
                          partnerName.isEmpty() ? personLabel(*partner, partnerName) : partnerName,
                          personName
                      )
                    : i18nc(
                          "@info %1 is the person",
                          "Make the partner the other parent of the children of %1 without one:",
                          personName
                      )
        );
    }

    const bool recorded = !chosenType().isEmpty();
    dateEdit->setEnabled(recorded);
    locationField->setEnabled(recorded);

    const bool anyChild = std::ranges::any_of(children, [](const ChildChoice& c) { return c.checkBox->isChecked(); });
    buttonBox->button(QDialogButtonBox::Ok)
        ->setEnabled(partner.has_value() && *partner != personId && (recorded || anyChild));
}

void PartnerAddDialog::accept() {
    if (executeInTransaction([this] { return save() ? std::optional(true) : std::nullopt; })) {
        QDialog::accept();
        return;
    }
    qWarning() << "Failed to add a partner to person" << personId;
    QMessageBox::critical(
        this,
        i18nc("@title:window", "Save Failed"),
        i18n("Could not save the partner. Please try again.")
    );
}

bool PartnerAddDialog::save() const {
    const auto partner = partnerField->person();
    if (!partner) {
        return false;
    }
    if (const auto type = chosenType();
        !type.isEmpty() &&
        !FamilyEditing::addRelationshipEvent(type, personId, *partner, dateEdit->date(), locationField->locationId())) {
        return false;
    }

    const auto person = PersonRepository().findDisplayById(*partner);
    const auto sex = person ? person->sex : QString();
    return std::ranges::all_of(children, [&](const ChildChoice& choice) {
        return !choice.checkBox->isChecked() ||
               FamilyEditing::addOtherParent(choice.child.personId, personId, *partner, sex);
    });
}
