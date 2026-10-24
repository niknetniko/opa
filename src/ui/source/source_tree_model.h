/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "database/source/source_entities.h"
#include "model/object_table_model.h"
#include "model/object_tree_model.h"

class SourceTreeModel : public ObjectTreeModel<SourceEntity> {
    Q_OBJECT

public:
    enum Columns { ID = 0, TITLE, TYPE, AUTHOR, PUBLICATION, CONFIDENCE, NOTE };
    Q_ENUM(Columns)

    explicit SourceTreeModel(QObject* parent = nullptr);

public Q_SLOTS:
    void reload();
};
