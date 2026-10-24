/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "database/event/event_entities.h"
#include "database/schema.h"
#include "model/object_table_model.h"
#include "model/object_tree_model.h"

class PersonEventTabModel : public ObjectTreeModel<PersonEventEntity> {
    Q_OBJECT

public:
    enum Columns { ROLE = 0, TYPE, DATE, NAME, ID, RELATION_ID };

    Q_ENUM(Columns);

    explicit PersonEventTabModel(IntegerPrimaryKey personId, QObject* parent = nullptr);

public Q_SLOTS:
    void reload();

private:
    IntegerPrimaryKey personId;
};
