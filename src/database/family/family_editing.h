/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "database/family/family_entities.h"
#include "database/schema.h"
#include "dates/genealogical_date.h"

#include <QList>
#include <QString>
#include <optional>

/**
 * The writes behind the family actions. A family is not stored (see ai/family_model.md), so each of them changes the
 * roles on events, through EventRepository.
 *
 * None of them starts a transaction: call them inside executeInTransaction(), so a failure halfway leaves nothing.
 */
namespace FamilyEditing {

/**
 * A parent with the role they get on a child event.
 */
struct ParentChoice {
    IntegerPrimaryKey personId = -1;
    QString role;
};

/**
 * The biological parent role for a person: Father or Mother after their sex. Without a known sex, the one of the two
 * that the other parent does not have; Father if there is no other parent.
 */
[[nodiscard]] QString biologicalParentRole(const QString& sex, const QString& otherParentRole = {});

/**
 * The birth of the child (see EventRepository::findPrimaryBirthEventForPerson), or a new undated Birth with the child
 * as its Primary.
 */
[[nodiscard]] std::optional<IntegerPrimaryKey> findOrAddBirth(IntegerPrimaryKey childId);

/**
 * Puts the parents on a child event with their roles. A parent who already has their role keeps it.
 *
 * @param replace Whether other people with the same role on the event are removed from it, also when the parent
 * already had the role. Otherwise everyone stays.
 */
[[nodiscard]] bool setParentsOnEvent(IntegerPrimaryKey eventId, const QList<ParentChoice>& parents, bool replace);

/**
 * The partners of a family with the role they get as the biological parents of a child: Father or Mother after their
 * sex (see biologicalParentRole()).
 */
[[nodiscard]] QList<ParentChoice> biologicalParentsOf(const FamilyKey& family);

/**
 * Adds a relationship event, such as a Marriage, between a person and their partner. By convention, the partner with
 * the lowest ID is the Primary.
 */
[[nodiscard]] std::optional<IntegerPrimaryKey> addRelationshipEvent(
    const QString& type,
    IntegerPrimaryKey person,
    IntegerPrimaryKey partner,
    const GenealogicalDate& date,
    std::optional<IntegerPrimaryKey> locationId
);

/**
 * Makes someone the other parent of a child of a parent: they are added to every child event that links the child to
 * that parent. Opposite a Father or Mother, they become a Mother or Father (after their sex, if known); opposite
 * another role, such as an adoptive parent, they get the same role.
 */
[[nodiscard]] bool addOtherParent(
    IntegerPrimaryKey childId,
    IntegerPrimaryKey parentId,
    IntegerPrimaryKey newParentId,
    const QString& sex
);

/**
 * Removes the parents of a family from the child events of the child, so the child is no longer in that family. The
 * events themselves stay.
 */
[[nodiscard]] bool removeChildFromFamily(IntegerPrimaryKey childId, const FamilyKey& family);

/**
 * The events that removeChildFromFamily() would leave with only the child, other than a birth: an adoption without
 * adoptive parents says nothing.
 */
[[nodiscard]] QList<IntegerPrimaryKey> eventsLeftWithOnlyTheChild(IntegerPrimaryKey childId, const FamilyKey& family);

/**
 * Removes a partner from the relationship events of a couple. The events stay, with the other partner.
 */
[[nodiscard]] bool unlinkPartner(const FamilyKey& couple, IntegerPrimaryKey partnerId);

}
