/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "location_editor_dialog.h"

#include "database/location/location_repository.h"
#include "database/location/location_types.h"
#include "dates/genealogical_date.h"
#include "location_chooser.h"
#include "location_editor_dialog_types_model.h"
#include "ui/note/note_editor_dialog.h"
#include "ui_location_editor_dialog.h"
#include "widgets/formatted_identifier_delegate.h"
#include "widgets/genealogical_date_edit.h"

#include <KLocalizedString>

using namespace Qt::StringLiterals;

// Sentinel value used by the spin box "specialValueText" to represent "not set".
static constexpr double LATITUDE_NOT_SET = -91.0;
static constexpr double LONGITUDE_NOT_SET = -181.0;

LocationEditorDialog::LocationEditorDialog(
    std::optional<IntegerPrimaryKey> locationId,
    std::optional<IntegerPrimaryKey> initialParentId,
    QWidget* parent
) :
    QDialog(parent),
    form(std::make_unique<Ui::LocationEditorForm>()),
    locationId(locationId),
    parentId(initialParentId) {
    form->setupUi(this);

    connect(form->noteEditButton, &QPushButton::clicked, this, &LocationEditorDialog::editNoteWithEditor);
    connect(form->parentAddButton, &QPushButton::clicked, this, &LocationEditorDialog::addNewLocationAsParent);
    connect(form->parentPickButton, &QPushButton::clicked, this, &LocationEditorDialog::selectExistingLocationAsParent);
    form->dateStartEdit->setContextProvider([this] { return dateContext(true); });
    form->dateEndEdit->setContextProvider([this] { return dateContext(false); });

    auto* typesModel = new LocationEditorDialogTypesModel(this);
    form->typeComboBox->setModel(typesModel);
    // Start with no type selected (nullable)
    form->typeComboBox->setCurrentIndex(-1);

    form->noteEdit->enableRichTextMode();

    updateParentDisplay();

    if (locationId.has_value()) {
        const LocationRepository repo;
        if (const auto entity = repo.findById(*locationId)) {
            form->nameEdit->setText(entity->name);
            form->noteEdit->setTextOrHtml(entity->note);
            form->typeComboBox->setCurrentText(entity->type);

            if (entity->coordinates.has_value()) {
                form->latitudeSpinBox->setValue(entity->coordinates->latitude);
                form->longitudeSpinBox->setValue(entity->coordinates->longitude);
            }

            form->dateStartEdit->setDate(GenealogicalDate::fromDatabase(entity->dateStart));
            form->dateEndEdit->setDate(GenealogicalDate::fromDatabase(entity->dateEnd));

            parentId = entity->parentId;
            updateParentDisplay();

            this->setWindowTitle(i18n("Editing %1", format_id(FormattedIdentifierDelegate::LOCATION, *locationId)));
        }
    } else {
        this->setWindowTitle(i18n("Add new location"));
    }
}

LocationEditorDialog::~LocationEditorDialog() = default;

void LocationEditorDialog::accept() {
    const LocationRepository repo;

    const auto name = form->nameEdit->text();
    if (name.isEmpty()) {
        return;
    }
    const auto type = form->typeComboBox->currentText();
    if (type.isEmpty()) {
        return;
    }
    const auto note = form->noteEdit->textOrHtml();

    std::optional<Coordinates> coordinates;
    const auto lat = form->latitudeSpinBox->value();
    const auto lon = form->longitudeSpinBox->value();
    if (lat != LATITUDE_NOT_SET && lon != LONGITUDE_NOT_SET) {
        coordinates = Coordinates {.latitude = lat, .longitude = lon};
    }

    const auto dateStart = form->dateStartEdit->date().toDatabaseFormat();
    const auto dateEnd = form->dateEndEdit->date().toDatabaseFormat();

    if (!locationId.has_value()) {
        const auto newId = repo.insert(name, type, parentId);
        if (!newId) {
            qWarning() << "Could not insert new location";
            return;
        }
        locationId = newId;
        if (!repo.update(*locationId, name, type, parentId, note, coordinates, dateStart, dateEnd)) {
            qWarning() << "Could not update newly inserted location" << *locationId;
            return;
        }
    } else if (!repo.update(*locationId, name, type, parentId, note, coordinates, dateStart, dateEnd)) {
        qWarning() << "Could not save location" << *locationId;
        return;
    }

    QDialog::accept();
}

QVariant LocationEditorDialog::showDialogForNewLocation(std::optional<IntegerPrimaryKey> parentId, QWidget* parent) {
    LocationEditorDialog dialog(std::nullopt, parentId, parent);
    if (dialog.exec() != Accepted || !dialog.locationId) {
        return {};
    }
    return QVariant::fromValue(*dialog.locationId);
}

void LocationEditorDialog::showDialogForExistingLocation(IntegerPrimaryKey locationId, QWidget* parent) {
    auto* dialog = new LocationEditorDialog(locationId, std::nullopt, parent);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->show();
}

void LocationEditorDialog::editNoteWithEditor() {
    const auto currentText = form->noteEdit->textOrHtml();
    if (const auto note = NoteEditorDialog::editText(currentText, i18n("Edit note"), this); !note.isEmpty()) {
        form->noteEdit->setTextOrHtml(note);
    }
}

void LocationEditorDialog::addNewLocationAsParent() {
    if (const auto newId = showDialogForNewLocation(std::nullopt, this); newId.isValid()) {
        parentId = newId.toLongLong();
        updateParentDisplay();
    }
}

void LocationEditorDialog::selectExistingLocationAsParent() {
    if (const auto selected = LocationChooser::selectLocation(this); selected.isValid()) {
        parentId = selected.toLongLong();
        updateParentDisplay();
    }
}

QString LocationEditorDialog::dateContext(const bool start) const {
    const auto name = form->nameEdit->text();
    if (name.isEmpty()) {
        return start ? i18nc("@title date of a place", "Start Date") : i18nc("@title date of a place", "End Date");
    }
    if (locationId.has_value()) {
        const auto id = format_id(FormattedIdentifierDelegate::LOCATION, *locationId);
        return start ? i18nc("@title %1 is the place name, %2 its ID", "Start Date of %1 [%2]", name, id)
                     : i18nc("@title %1 is the place name, %2 its ID", "End Date of %1 [%2]", name, id);
    }
    return start ? i18nc("@title %1 is the place name", "Start Date of %1", name)
                 : i18nc("@title %1 is the place name", "End Date of %1", name);
}

void LocationEditorDialog::updateParentDisplay() const {
    if (parentId.has_value()) {
        const LocationRepository repo;
        if (const auto entity = repo.findById(*parentId)) {
            form->parentDisplay->setText(entity->name);
        } else {
            qWarning() << "Parent location" << *parentId << "not found in database";
            form->parentDisplay->setText(format_id(FormattedIdentifierDelegate::LOCATION, *parentId));
        }
    } else {
        form->parentDisplay->setText(i18n("No parent selected"));
    }
}
