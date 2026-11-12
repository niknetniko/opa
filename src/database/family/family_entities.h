/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "database/query_utils.h"
#include "database/schema.h"
#include "dates/genealogical_date.h"

#include <QSqlQuery>
#include <QString>
#include <algorithm>
#include <optional>

using namespace Qt::StringLiterals;

/**
 * Identifies a family. A family is derived from the events and thus not stored.
 * So its key is the pair of person IDs, or one person ID.
 */
struct FamilyKey {
    /**
     * The partner with the lowest ID, or the only parent.
     */
    IntegerPrimaryKey first = -1;
    /**
     * The other partner; empty for a single-parent family.
     */
    std::optional<IntegerPrimaryKey> second;

    bool operator==(const FamilyKey&) const = default;

    [[nodiscard]] bool isCouple() const {
        return second.has_value();
    }

    [[nodiscard]] bool contains(const IntegerPrimaryKey personId) const {
        return first == personId || second == personId;
    }

    /**
     * A family of one or two people, in any order.
     */
    static FamilyKey of(const IntegerPrimaryKey person, const std::optional<IntegerPrimaryKey> other = std::nullopt) {
        if (!other) {
            return {.first = person, .second = std::nullopt};
        }
        return {.first = std::min(person, *other), .second = std::max(person, *other)};
    }

    /**
     * The key as text, for links, model keys and saved state: "7+8", or "7" for a single-parent family.
     */
    [[nodiscard]] QString toString() const {
        return second ? u"%1+%2"_s.arg(first).arg(*second) : QString::number(first);
    }

    static std::optional<FamilyKey> fromString(const QString& text) {
        const auto parts = text.split(u'+');
        bool ok = false;
        const auto first = parts.first().toLongLong(&ok);
        if (!ok || parts.size() > 2) {
            return std::nullopt;
        }
        if (parts.size() == 1) {
            return FamilyKey {.first = first, .second = std::nullopt};
        }
        const auto second = parts.last().toLongLong(&ok);
        if (!ok) {
            return std::nullopt;
        }
        return of(first, second);
    }

    /**
     * Reads the columns `<prefix>_a` and `<prefix>_b`, created by the views/queries.
     */
    static FamilyKey fromSql(const QSqlQuery& query, const QString& prefix = u"family"_s) {
        return {
            .first = query.value(prefix + u"_a"_s).toLongLong(),
            .second = validOrOptional<IntegerPrimaryKey>(query.value(prefix + u"_b"_s)),
        };
    }
};

enum class FamilyPosition { Partner, Child };

inline FamilyPosition familyPositionFromSql(const QVariant& value) {
    return value.toString() == u"Child"_s ? FamilyPosition::Child : FamilyPosition::Partner;
}

/**
 * A member of one of the families of a person, with what the family pane shows about them.
 *
 * For a person, there is one row for every member of every family they are in, including the person themselves.
 * Together, `position` and `personPosition` give the relationship: in a family where the person is a child, the
 * partners are the parents and the other children the siblings; in a family where the person is a partner, the other
 * partner is a partner and the children are the children.
 */
struct PersonFamilyMemberEntity {
    FamilyKey family;
    IntegerPrimaryKey personId = -1;
    /**
     * The position of this member in the family.
     */
    FamilyPosition position = FamilyPosition::Partner;
    /**
     * The position of the person whose families these are, in this family.
     */
    FamilyPosition personPosition = FamilyPosition::Partner;
    /**
     * For a child: the parent role of the first and of the second partner of the family for this child, such as
     * "Father" or "AdoptiveParent". Empty for a partner, and `roleOfSecond` also in a single-parent family.
     */
    QString roleOfFirst;
    QString roleOfSecond;
    QString sex;
    QString titles;
    QString givenNames;
    QString prefix;
    QString surname;

    GenealogicalDate bornDate;
    QString bornPlace;
    GenealogicalDate diedDate;
    QString diedPlace;

    static PersonFamilyMemberEntity fromSql(const QSqlQuery& query) {
        return {
            .family = FamilyKey::fromSql(query),
            .personId = query.value(u"person_id"_s).toLongLong(),
            .position = familyPositionFromSql(query.value(u"position"_s)),
            .personPosition = familyPositionFromSql(query.value(u"person_position"_s)),
            .roleOfFirst = query.value(u"role_a"_s).toString(),
            .roleOfSecond = query.value(u"role_b"_s).toString(),
            .sex = query.value(u"sex"_s).toString(),
            .titles = query.value(u"titles"_s).toString(),
            .givenNames = query.value(u"given_names"_s).toString(),
            .prefix = query.value(u"prefix"_s).toString(),
            .surname = query.value(u"surname"_s).toString(),
            .bornDate = GenealogicalDate::fromDatabase(query.value(u"born_date"_s).toString()),
            .bornPlace = query.value(u"born_place"_s).toString(),
            .diedDate = GenealogicalDate::fromDatabase(query.value(u"died_date"_s).toString()),
            .diedPlace = query.value(u"died_place"_s).toString(),
        };
    }
};

/**
 * A relationship event of a family (a marriage, a divorce): of a couple, or with only one partner, which then belongs
 * to the single-parent family of that partner.
 */
struct FamilyEventEntity {
    FamilyKey family;
    IntegerPrimaryKey eventId = -1;
    QString type;
    GenealogicalDate date;
    QString place;
    /**
     * The number of sources cited for the event itself.
     */
    qsizetype sourceCount = 0;
    bool hasNote = false;

    static FamilyEventEntity fromSql(const QSqlQuery& query) {
        return {
            .family = FamilyKey::fromSql(query),
            .eventId = query.value(u"event_id"_s).toLongLong(),
            .type = query.value(u"type"_s).toString(),
            .date = GenealogicalDate::fromDatabase(query.value(u"date"_s).toString()),
            .place = query.value(u"place"_s).toString(),
            .sourceCount = query.value(u"source_count"_s).toLongLong(),
            .hasNote = query.value(u"has_note"_s).toBool(),
        };
    }
};

/**
 * A parent role on a child event: the link between a child and one parent that puts the child in a family. A child
 * can be linked to a parent by several events, such as a birth and a baptism.
 */
struct ChildLinkEntity {
    IntegerPrimaryKey eventId = -1;
    QString eventType;
    IntegerPrimaryKey parentId = -1;
    QString role;
    /**
     * The relation of the parent to the event.
     */
    IntegerPrimaryKey relationId = -1;
    /**
     * The relation of the child to the event, as its Primary.
     */
    IntegerPrimaryKey childRelationId = -1;

    static ChildLinkEntity fromSql(const QSqlQuery& query) {
        return {
            .eventId = query.value(u"event_id"_s).toLongLong(),
            .eventType = query.value(u"type"_s).toString(),
            .parentId = query.value(u"parent_id"_s).toLongLong(),
            .role = query.value(u"role"_s).toString(),
            .relationId = query.value(u"relation_id"_s).toLongLong(),
            .childRelationId = query.value(u"child_relation_id"_s).toLongLong(),
        };
    }
};

/**
 * A half-sibling of a person: a child of another family of one of their parents. In a single-parent family the other
 * parent is not known, so these may also be full siblings.
 */
struct HalfSiblingEntity {
    /**
     * The family of the parents of the person, in which the shared parent is a partner.
     */
    FamilyKey parentsFamily;
    IntegerPrimaryKey sharedParentId = -1;
    /**
     * The half-sibling, as a child of the other family of the shared parent.
     */
    PersonFamilyMemberEntity member;

    static HalfSiblingEntity fromSql(const QSqlQuery& query) {
        return {
            .parentsFamily = FamilyKey::fromSql(query, u"parents"_s),
            .sharedParentId = query.value(u"shared_parent_id"_s).toLongLong(),
            .member = PersonFamilyMemberEntity::fromSql(query),
        };
    }
};

/**
 * One of the partners of a family, with what is needed to name the family after them.
 */
struct FamilyPartnerEntity {
    IntegerPrimaryKey id = -1;
    QString sex;
    QString titles;
    QString givenNames;
    QString prefix;
    QString surname;

    /**
     * Reads the columns `<prefix>_id`, `<prefix>_sex`, `<prefix>_titles`, and so on.
     */
    static FamilyPartnerEntity fromSql(const QSqlQuery& query, const QString& prefix) {
        return {
            .id = query.value(prefix + u"_id"_s).toLongLong(),
            .sex = query.value(prefix + u"_sex"_s).toString(),
            .titles = query.value(prefix + u"_titles"_s).toString(),
            .givenNames = query.value(prefix + u"_given_names"_s).toString(),
            .prefix = query.value(prefix + u"_prefix"_s).toString(),
            .surname = query.value(prefix + u"_surname"_s).toString(),
        };
    }
};

/**
 * A row of the overview of all families: a partner on one of the relationship events of the family, or a child with
 * their birth.
 */
struct FamilyOverviewRow {
    FamilyKey family;
    FamilyPartnerEntity first;
    /**
     * Empty for a single-parent family.
     */
    std::optional<FamilyPartnerEntity> second;

    IntegerPrimaryKey personId = -1;
    FamilyPosition position = FamilyPosition::Partner;
    /**
     * For a child, as in PersonFamilyMemberEntity.
     */
    QString roleOfFirst;
    QString roleOfSecond;
    QString titles;
    QString givenNames;
    QString prefix;
    QString surname;

    /**
     * The relationship event for a partner; the birth for a child, if they have one.
     */
    std::optional<IntegerPrimaryKey> eventId;
    QString eventType;
    GenealogicalDate eventDate;

    static FamilyOverviewRow fromSql(const QSqlQuery& query) {
        FamilyOverviewRow row;
        row.family = FamilyKey::fromSql(query);
        row.first = FamilyPartnerEntity::fromSql(query, u"a"_s);
        if (row.family.isCouple()) {
            row.second = FamilyPartnerEntity::fromSql(query, u"b"_s);
        }
        row.personId = query.value(u"person_id"_s).toLongLong();
        row.position = familyPositionFromSql(query.value(u"position"_s));
        row.roleOfFirst = query.value(u"role_a"_s).toString();
        row.roleOfSecond = query.value(u"role_b"_s).toString();
        row.titles = query.value(u"titles"_s).toString();
        row.givenNames = query.value(u"given_names"_s).toString();
        row.prefix = query.value(u"prefix"_s).toString();
        row.surname = query.value(u"surname"_s).toString();
        row.eventId = validOrOptional<IntegerPrimaryKey>(query.value(u"event_id"_s));
        row.eventType = query.value(u"event_type"_s).toString();
        row.eventDate = GenealogicalDate::fromDatabase(query.value(u"event_date"_s).toString());
        return row;
    }
};

/**
 * An ancestor of a person, as a parent of one child; see FamilyRepository::findAncestorsOfPerson().
 */
struct AncestorEntity {
    IntegerPrimaryKey personId = -1;
    /**
     * The child this ancestor is a parent of; empty for the person whose ancestors these are.
     */
    std::optional<IntegerPrimaryKey> childId;
    /**
     * The parent role for the child, such as "Father"; empty for the person whose ancestors these are.
     */
    QString role;
    QString sex;
    QString titles;
    QString givenNames;
    QString prefix;
    QString surname;

    static AncestorEntity fromSql(const QSqlQuery& query) {
        return {
            .personId = query.value(u"person_id"_s).toLongLong(),
            .childId = validOrOptional<IntegerPrimaryKey>(query.value(u"child_id"_s)),
            .role = query.value(u"role"_s).toString(),
            .sex = query.value(u"sex"_s).toString(),
            .titles = query.value(u"titles"_s).toString(),
            .givenNames = query.value(u"given_names"_s).toString(),
            .prefix = query.value(u"prefix"_s).toString(),
            .surname = query.value(u"surname"_s).toString(),
        };
    }
};
