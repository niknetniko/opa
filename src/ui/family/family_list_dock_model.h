/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "database/family/family_entities.h"
#include "model/object_tree_model.h"

/**
 * Two-level tree model for all families.
 *
 * Top-level rows are the families, named after their parents; their key is FamilyKey::toString().
 * The rows below are the partners, once per relationship event of the family, and the children with their birth.
 */
class FamilyListDockModel : public ObjectTreeModel<FamilyOverviewRow> {
    Q_OBJECT

public:
    enum Columns { DISPLAY_NAME = 0, TYPE, DATE, ROLE, PERSON_ID, EVENT_ID };
    Q_ENUM(Columns);

    explicit FamilyListDockModel(QObject* parent = nullptr);
};
