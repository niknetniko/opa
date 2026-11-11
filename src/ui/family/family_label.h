/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "database/family/family_entities.h"

#include <QString>
#include <optional>

/**
 * Whether the second partner of a family is shown before the first: partners are shown in father/mother order where
 * their sexes say so, else by ID (the order of the family key).
 */
bool showSecondPartnerFirst(const QString& sexOfFirst, const QString& sexOfSecond);

/**
 * A family as shown in titles and lists. A family has no ID of its own, so it is named after its parents:
 * "Pieter Peeters [P0007] & Maria De Smet [P0008]", or one person for a single-parent family.
 */
QString familyLabel(const FamilyPartnerEntity& first, const std::optional<FamilyPartnerEntity>& second);

/**
 * How a child is linked to the partners of a family when not by birth: "adopted" if that holds for every partner,
 * "adopted by Anna Claeys" if only for one. Empty for a child by birth.
 *
 * @param roleOfFirst The parent role of the first partner for the child.
 * @param roleOfSecond The parent role of the second partner; ignored when there is no second partner.
 */
QString childLinkDescription(
    const QString& roleOfFirst,
    const QString& nameOfFirst,
    const QString& roleOfSecond,
    const std::optional<QString>& nameOfSecond
);
