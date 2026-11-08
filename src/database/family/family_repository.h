/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "database/base_repository.h"
#include "database/schema.h"
#include "family_entities.h"

#include <QList>

class FamilyRepository : public BaseRepository {
public:
    [[nodiscard]] QList<FamilyMemberEntity> findFamilyMembersForPerson(IntegerPrimaryKey personId) const;

    /**
     * All members of all families the person is in, the person included, as a partner or as a child.
     *
     * Ordered for the family pane: families where the person is a child first, then the families where the
     * person is a partner by the date of their relationship event. In each family, partners come before
     * children, and children are ordered by birth.
     */
    [[nodiscard]] QList<PersonFamilyMemberEntity> findFamiliesOfPerson(IntegerPrimaryKey personId) const;

    [[nodiscard]] QList<FamilyOverviewRow> findAllFamiliesOverview() const;

    [[nodiscard]] QList<AncestorEntity> findAncestorsForPerson(IntegerPrimaryKey personId) const;

    [[nodiscard]] QList<ParentEntity> findParentsForPerson(IntegerPrimaryKey personId) const;

    [[nodiscard]] std::optional<IntegerPrimaryKey> createFamily();

    bool linkEventToFamily(IntegerPrimaryKey eventId, IntegerPrimaryKey familyId);
};
