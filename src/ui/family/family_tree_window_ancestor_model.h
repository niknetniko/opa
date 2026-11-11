/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once
#include "database/event/event_roles.h"
#include "database/family/family_entities.h"
#include "model/object_table_model.h"

/**
 * The ancestors of a person, one row per parent link (see FamilyRepository::findAncestorsOfPerson()).
 */
class FamilyTreeWindowAncestorModel : public ObjectTableModel<AncestorEntity> {
    Q_OBJECT
public:
    enum Columns { PERSON_ID = 0, CHILD_ID, ROLE, DISPLAY_NAME };
    Q_ENUM(Columns);

    FamilyTreeWindowAncestorModel(
        IntegerPrimaryKey personId,
        const QList<ParentKinds::Values>& parentKinds,
        QObject* parent = nullptr
    );
};
