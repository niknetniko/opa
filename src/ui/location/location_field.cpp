/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "location_field.h"

#include "location_editor_dialog.h"
#include "ui/event/event_editor_dialog_location_paths_model.h"

#include <KComboBox>
#include <KLocalizedString>
#include <QHBoxLayout>
#include <QPushButton>

LocationField::LocationField(QWidget* parent) : QWidget(parent) {
    model = new EventEditorDialogLocationPathsModel(this);
    comboBox = new KComboBox(this);
    comboBox->setModel(model);
    comboBox->setModelColumn(EventEditorDialogLocationPathsModel::FULL_PATH);
    comboBox->setPlaceholderText(i18n("No place"));
    comboBox->setCurrentIndex(-1);

    auto* newButton = new QPushButton(i18nc("@action:button", "New…"), this);
    connect(newButton, &QPushButton::clicked, this, [this] {
        if (const auto newId = LocationEditorDialog::showDialogForNewLocation(std::nullopt, this); newId.isValid()) {
            setLocationId(newId.toLongLong());
        }
    });

    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins({});
    layout->addWidget(comboBox, 1);
    layout->addWidget(newButton);
    setFocusProxy(comboBox);
}

std::optional<IntegerPrimaryKey> LocationField::locationId() const {
    if (const auto* location = model->itemAt(model->index(comboBox->currentIndex(), 0)); location) {
        return location->id;
    }
    return std::nullopt;
}

void LocationField::setLocationId(const std::optional<IntegerPrimaryKey> locationId) const {
    for (int row = 0; locationId && row < model->rowCount(); ++row) {
        if (const auto* location = model->itemAt(model->index(row, 0)); location && location->id == *locationId) {
            comboBox->setCurrentIndex(row);
            return;
        }
    }
    comboBox->setCurrentIndex(-1);
}
