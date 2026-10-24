/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once
#include "database/person/person_entities.h"
#include "model/object_table_model.h"

class PersonDisplayModel : public ObjectTableModel<PersonDisplayEntity> {
    Q_OBJECT
public:
    enum Columns { ID = 0, NAME, ROOT };
    Q_ENUM(Columns);

    explicit PersonDisplayModel(QObject* parent = nullptr);

public Q_SLOTS:
    void reload();
};
