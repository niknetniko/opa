/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "database/person/person_entities.h"
#include "database/schema.h"
#include "model/object_table_model.h"

class FamilyCreateDialogPersonModel : public ObjectTableModel<PersonDisplayEntity> {
    Q_OBJECT
public:
    enum Columns { ID = 0, TITLES, GIVEN_NAMES, PREFIXES, SURNAME, ROOT, SEX, DISPLAY_NAME };
    Q_ENUM(Columns);

    explicit FamilyCreateDialogPersonModel(IntegerPrimaryKey personId, QObject* parent = nullptr);

public Q_SLOTS:
    void reload();

private:
    IntegerPrimaryKey personId;
};
