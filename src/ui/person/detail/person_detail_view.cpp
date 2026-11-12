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
#include "person_event_tab_model.h"
#include "person_family_pane.h"
#include "person_name_tab.h"
#include "person_name_tab_model.h"
#include "ui/event/life_event_formatter.h"
#include "ui_person_detail_view.h"
#include "widgets/formatted_identifier_delegate.h"

#include <KLocalizedString>
#include <KXMLGUIClient>


PersonDetailView::PersonDetailView(const IntegerPrimaryKey id, QWidget* parent) :
    QFrame(parent),
    ui(std::make_unique<Ui::PersonDetailView>()),
    id(id) {
    ui->setupUi(this);

    reloadName();
    populateDates();

    auto* eventTab = new PersonEventTab(id, ui->tabWidget);
    ui->tabWidget->addTab(eventTab, QString());
    showCountInTabTitle(eventTab, eventTab->model(), [eventTab] {
        // Not the row count: when grouped, the top-level rows are the groups.
        return i18nc("@title:tab", "Events (%1)", eventTab->model()->getItems().size());
    });

    auto* nameTab = new PersonNameTab(id, ui->tabWidget);
    ui->tabWidget->addTab(nameTab, QString());
    showCountInTabTitle(nameTab, nameTab->model(), [nameTab] {
        return i18nc("@title:tab", "Names (%1)", nameTab->model()->rowCount());
    });

    familyPane = new PersonFamilyPane(id, ui->splitter);
    ui->splitter->insertWidget(0, familyPane);
    // The pane keeps its width when the view is resized; the tabs get the rest.
    ui->splitter->setStretchFactor(0, 0);
    ui->splitter->setStretchFactor(1, 1);
    connect(familyPane, &PersonFamilyPane::personActivated, this, &PersonDetailView::personActivated);

    connect(ui->tabWidget, &QTabWidget::currentChanged, this, &PersonDetailView::activeGuiClientsChanged);

    connectToTable<Schema::People>(this, [this](const std::optional<IntegerPrimaryKey> changedId) {
        if (!changedId || changedId == this->id) {
            reloadName();
        }
    });
    // The notifications carry the ID of the name, not of the person, so this cannot filter on the person.
    connectToTable<Schema::Names>(this, [this] { reloadName(); });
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

QList<KXMLGUIClient*> PersonDetailView::activeGuiClients() const {
    // The tab first: its actions are about what fills most of the view.
    QList<KXMLGUIClient*> clients;
    if (auto* tab = dynamic_cast<KXMLGUIClient*>(ui->tabWidget->currentWidget())) {
        clients.append(tab);
    }
    clients.append(familyPane);
    return clients;
}

PersonDetailView::~PersonDetailView() {
    // Deleting the tabs changes the current tab, but the tabs and the ui are half gone by then.
    disconnect(ui->tabWidget, nullptr, this, nullptr);
}

void PersonDetailView::reloadName() {
    personData = PersonRepository().findDisplayById(id);
    populateName();
}

void PersonDetailView::populateName() {
    QString sex;
    if (personData.has_value()) {
        sex = personData->sex;
    }
    ui->titleWidget->setText(i18nc(
        "@title person header, %1 is the name with the ID, %2 the sex symbol",
        "%1 %2",
        getDisplayName(),
        Sex::toIcon(sex)
    ));

    Q_EMIT this->nameChanged(id);
}

void PersonDetailView::populateDates() const {
    const EventRepository repo;

    const auto birthEvent = repo.findPrimaryBirthEventForPerson(id);
    const auto deathEvent = repo.findPrimaryDeathEventForPerson(id);

    QStringList parts;
    for (const auto& information:
         {constructBirthInformation(birthEvent), constructDeathInformation(birthEvent, deathEvent)}) {
        if (information) {
            parts.append(
                i18nc("@info symbol and date of birth or death", "%1 %2", information->symbol, information->date)
            );
        }
    }

    ui->titleWidget->setComment(parts.join(i18nc("@info separator between birth and death", " · ")));
}

void PersonDetailView::showCountInTabTitle(
    QWidget* tab,
    const QAbstractItemModel* model,
    const std::function<QString()>& title
) const {
    const auto update = [this, tab, title] { ui->tabWidget->setTabText(ui->tabWidget->indexOf(tab), title()); };
    connect(model, &QAbstractItemModel::modelReset, this, update);
    connect(model, &QAbstractItemModel::rowsInserted, this, update);
    connect(model, &QAbstractItemModel::rowsRemoved, this, update);
    update();
}
