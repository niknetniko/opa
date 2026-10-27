/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "person_detail_view.h"

#include "database/data_event_broker.h"
#include "database/event/event_repository.h"
#include "database/name/names.h"
#include "database/person/person_repository.h"
#include "database/person/person_sex.h"
#include "database/schema.h"
#include "person_event_tab.h"
#include "person_family_tab.h"
#include "person_media_tab.h"
#include "person_name_tab.h"
#include "ui/event/life_event_formatter.h"
#include "ui_person_detail_view.h"
#include "widgets/formatted_identifier_delegate.h"

#include <KLocalizedString>


PersonDetailView::PersonDetailView(const IntegerPrimaryKey id, QWidget* parent) : QFrame(parent), id(id) {
    this->ui = new Ui::PersonDetailView();
    ui->setupUi(this);

    // Load person data from repository.
    const PersonRepository repo;
    this->personData = repo.findDisplayById(id);

    this->populateName();
    this->populateDates();

    // Create a tab for family.
    auto* familyTab = new PersonFamilyTab(id, ui->tabWidget);
    ui->tabWidget->addTab(familyTab, i18n("Relationships"));

    // Create tab for events
    auto* eventTab = new PersonEventTab(id, ui->tabWidget);
    ui->tabWidget->addTab(eventTab, i18n("Events"));

    // Create tab for names
    auto* nameTab = new PersonNameTab(id, ui->tabWidget);
    ui->tabWidget->addTab(nameTab, i18n("Names"));

    // Create tab for media attachments
    auto* mediaTab = new PersonMediaTab(id, ui->tabWidget);
    ui->tabWidget->addTab(mediaTab, i18n("Media"));

    // Listen for person/name changes to refresh display.
    connectToTable<Schema::People>(this, [this](std::optional<IntegerPrimaryKey> changedId) {
        if (!changedId || changedId == this->id) {
            const PersonRepository r;
            this->personData = r.findDisplayById(this->id);
            populateName();
        }
    });
    connectToTable<Schema::Names>(this, [this](std::optional<IntegerPrimaryKey> changedId) {
        if (!changedId || changedId == this->id) {
            const PersonRepository r;
            this->personData = r.findDisplayById(this->id);
            populateName();
        }
    });
    connectToTable<Schema::Events>(this, [this] { populateDates(); });
    connectToTable<Schema::EventRelations>(this, [this] { populateDates(); });
}

bool PersonDetailView::hasId(IntegerPrimaryKey id) const {
    return getId() == id;
}

QString PersonDetailView::getDisplayName() const {
    QString name;
    if (personData.has_value()) {
        name =
            construct_display_name(personData->titles, personData->givenNames, personData->prefix, personData->surname);
    }
    const auto personId = format_id(FormattedIdentifierDelegate::PERSON, id);
    return QStringLiteral("%1 [%2]").arg(name, personId);
}

IntegerPrimaryKey PersonDetailView::getId() const {
    return id;
}

PersonDetailView::~PersonDetailView() {
    delete ui;
}

void PersonDetailView::populateName() {
    const auto personId = format_id(FormattedIdentifierDelegate::PERSON, id);
    ui->id->setText(personId);
    ui->displayName->setText(this->getDisplayName());

    QString sex;
    if (personData.has_value()) {
        sex = personData->sex;
    }
    const auto sexSymbol = Sex::toIcon(sex);
    const auto sexDescription = Sex::toDisplayString(sex);
    ui->sexIcon->setText(sexSymbol);
    ui->sexIcon->setToolTip(sexDescription);

    Q_EMIT this->nameChanged(id);
}

void PersonDetailView::populateDates() const {
    const EventRepository repo;

    const auto birthEvent = repo.findPrimaryBirthEventForPerson(id);
    const auto deathEvent = repo.findPrimaryDeathEventForPerson(id);

    auto* layout = ui->formLayout;

    const auto birthInformation = constructBirthInformation(birthEvent);
    const auto deathInformation = constructDeathInformation(birthEvent, deathEvent);

    layout->setRowVisible(1, birthInformation.has_value());
    if (birthInformation) {
        ui->birthLabel->setText(birthInformation->symbol);
        ui->birth->setText(birthInformation->date);
    }

    layout->setRowVisible(2, deathInformation.has_value());
    if (deathInformation) {
        ui->deathLabel->setText(deathInformation->symbol);
        ui->death->setText(deathInformation->date);
    }
}
