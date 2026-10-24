/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "database/location/location_entities.h"
#include "model/object_tree_model.h"


class LocationTreeModel : public ObjectTreeModel<LocationEntity> {
    Q_OBJECT
public:
    enum Columns { ID = 0, NAME, TYPE };
    Q_ENUM(Columns);

    explicit LocationTreeModel(QObject* parent = nullptr);

public Q_SLOTS:
    void reload();
};
