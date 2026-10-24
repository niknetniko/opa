/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "database/event/event_entities.h"
#include "database/schema.h"
#include "model/object_table_model.h"

class PersonDetailViewBirthModel : public ObjectTableModel<PersonEventEntity> {
    Q_OBJECT
public:
    enum Columns { ID = 0, ROLE, TYPE, DATE, NAME, DATE_RAW };
    Q_ENUM(Columns);

    explicit PersonDetailViewBirthModel(IntegerPrimaryKey personId, QObject* parent = nullptr);

public Q_SLOTS:
    void reload();

private:
    IntegerPrimaryKey personId;
};
