/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "database/person/person_entities.h"
#include "database/schema.h"

#include <QFrame>
#include <optional>

namespace Ui {
class PersonDetailView;
}

class PersonDetailView : public QFrame {
    Q_OBJECT

public:
    explicit PersonDetailView(IntegerPrimaryKey id, QWidget* parent);

    [[nodiscard]] bool hasId(IntegerPrimaryKey id) const;

    [[nodiscard]] QString getDisplayName() const;

    [[nodiscard]] IntegerPrimaryKey getId() const;

    ~PersonDetailView() override;

public Q_SLOTS:
    /**
     * Populate the UI with the data from the field.
     */
    void populateName();
    void populateDates() const;

Q_SIGNALS:
    /**
     * Emitted when the UI has been re-populated.
     */
    void nameChanged(IntegerPrimaryKey id);

private:
    std::optional<PersonDisplayEntity> personData;
    Ui::PersonDetailView* ui;
    IntegerPrimaryKey id;
};
