/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "database/schema.h"

#include <QWidget>
#include <optional>

class EventEditorDialogLocationPathsModel;
class KComboBox;

/**
 * A field in a form for the place of an event: a list of all places by their full path, as in the event editor, and a
 * New… button to create one. Empty means no place.
 */
class LocationField : public QWidget {
    Q_OBJECT

public:
    explicit LocationField(QWidget* parent = nullptr);

    [[nodiscard]] std::optional<IntegerPrimaryKey> locationId() const;

    void setLocationId(std::optional<IntegerPrimaryKey> locationId) const;

private:
    KComboBox* comboBox;
    EventEditorDialogLocationPathsModel* model;
};
