/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "database/event/event_entities.h"
#include "database/schema.h"
#include "model/object_tree_model.h"

/**
 * The events of a person, sorted by date. Grouped by role by default, by event type, or a flat list.
 */
class PersonEventTabModel : public ObjectTreeModel<PersonEventEntity> {
    Q_OBJECT

public:
    enum Columns { ID = 0, DATE, TYPE, PLACE, ROLE, DESCRIPTION };

    Q_ENUM(Columns);

    enum class Grouping { None, Role, Type };

    Q_ENUM(Grouping);

    explicit PersonEventTabModel(IntegerPrimaryKey personId, QObject* parent = nullptr);

    [[nodiscard]] Grouping grouping() const;
    void setGrouping(Grouping grouping);

    /**
     * Whether events where the person is not the main person or a partner are shown, e.g. as a witness or parent.
     */
    [[nodiscard]] bool isShowingOtherRoles() const;
    void setShowingOtherRoles(bool showing);

private:
    Grouping grouping_ = Grouping::Role;
    bool showingOtherRoles = true;
};
