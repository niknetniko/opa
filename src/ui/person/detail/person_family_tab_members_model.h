/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "database/family/family_entities.h"
#include "model/object_tree_model.h"

/**
 * A tree model that renders partners and children of a person.
 *
 * Top-level rows are partner rows (marriage/relationship events) or a pseudo-row for
 * children without a known co-parent. Each top-level row has children as sub-rows.
 *
 * Column layout matches FamilyDisplayModel: TYPE, DATE, PERSON_ID, DISPLAY_NAME, EVENT_ID.
 */
class PersonFamilyTabMembersModel : public ObjectTreeModel<FamilyMemberEntity> {
    Q_OBJECT

public:
    enum Columns { TYPE = 0, DATE, PERSON_ID, DISPLAY_NAME, EVENT_ID };
    Q_ENUM(Columns);

    explicit PersonFamilyTabMembersModel(IntegerPrimaryKey personId, QObject* parent = nullptr);

public Q_SLOTS:
    void reload();

private:
    IntegerPrimaryKey personId;

    [[nodiscard]] static bool isRelationship(const FamilyMemberEntity& item);
};
