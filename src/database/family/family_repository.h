/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "database/base_repository.h"
#include "database/event/event_roles.h"
#include "database/schema.h"
#include "family_entities.h"

#include <QList>

/**
 * Reads families. A family is not stored: it follows from the events (see ai/family_model.md), so there is nothing to
 * write here; adding a parent or a partner is a write on an event.
 */
class FamilyRepository : public BaseRepository {
public:
    /**
     * All members of all families the person is in, the person included, as a partner or as a child.
     *
     * Ordered for the family pane: families where the person is a child first, then the families where the
     * person is a partner; both by the date of their first relationship event. In each family, partners come before
     * children, and children are ordered by birth.
     */
    [[nodiscard]] QList<PersonFamilyMemberEntity> findFamiliesOfPerson(IntegerPrimaryKey personId) const;

    /**
     * The relationship events (marriage, divorce) of the families of findFamiliesOfPerson(), ordered by date.
     */
    [[nodiscard]] QList<FamilyEventEntity> findRelationshipEventsOfPerson(IntegerPrimaryKey personId) const;

    /**
     * The parent roles that link a child to the parents of a family, on any child event (birth, baptism, adoption,
     * recognition), ordered by the date of the event.
     */
    [[nodiscard]] QList<ChildLinkEntity> findChildLinks(IntegerPrimaryKey childId, const FamilyKey& family) const;

    /**
     * The half-siblings of a person: the children of the other families of their parents.
     *
     * Ordered by the family of the parents, the shared parent, and birth.
     */
    [[nodiscard]] QList<HalfSiblingEntity> findHalfSiblingsOfPerson(IntegerPrimaryKey personId) const;

    /**
     * All families with their partners (once per relationship event) and children, ordered by family; in a family,
     * the relationship events come before the children.
     */
    [[nodiscard]] QList<FamilyOverviewRow> findAllFamiliesOverview() const;

    /**
     * The ancestors of a person, through the parents of the given kinds (from `parentage`, so the first role of a
     * parent counts), as one row per parent link. The person comes first, as the only row without a child.
     */
    [[nodiscard]] QList<AncestorEntity>
    findAncestorsOfPerson(IntegerPrimaryKey personId, const QList<ParentKinds::Values>& parentKinds) const;
};
