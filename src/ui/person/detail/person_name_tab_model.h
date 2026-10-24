/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "database/name/name_entities.h"
#include "database/name/names.h"
#include "database/schema.h"
#include "model/object_table_model.h"

class PersonNameTabModel : public ObjectTableModel<NameEntity> {
    Q_OBJECT
public:
    enum Columns { ID = 0, SORT, TITLES, GIVEN_NAMES, PREFIX, SURNAME, ORIGIN };
    Q_ENUM(Columns);

    explicit PersonNameTabModel(IntegerPrimaryKey personId, QObject* parent = nullptr);

public Q_SLOTS:
    void reload();

private:
    IntegerPrimaryKey personId;
};
