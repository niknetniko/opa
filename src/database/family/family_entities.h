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
#include <optional>

using namespace Qt::StringLiterals;

struct FamilyEntity {
    IntegerPrimaryKey id = -1;
    std::optional<QString> note;

    static FamilyEntity fromSql(const QSqlQuery& query) {
        return {
            .id = query.value(u"id"_s).toLongLong(),
            .note = validOrOptional<QString>(query.value(u"note"_s)),
        };
    }
};

struct FamilyMemberEntity {
    QString eventType;
    IntegerPrimaryKey personId = -1;
    std::optional<IntegerPrimaryKey> partnerId;
    std::optional<IntegerPrimaryKey> familyId;
    /**
     * For children: the family whose partner they belong under, or empty if the family has no partner.
     */
    std::optional<IntegerPrimaryKey> parentFamilyId;
    IntegerPrimaryKey eventId = -1;
    GenealogicalDate date;
    QString titles;
    QString givenNames;
    QString prefix;
    QString surname;

    static FamilyMemberEntity fromSql(const QSqlQuery& query) {
        FamilyMemberEntity e;
        e.eventType = query.value(u"event_type"_s).toString();
        e.personId = query.value(u"person_id"_s).toLongLong();
        e.partnerId = validOrOptional<IntegerPrimaryKey>(query.value(u"partner_id"_s));
        e.familyId = validOrOptional<IntegerPrimaryKey>(query.value(u"family_id"_s));
        e.parentFamilyId = validOrOptional<IntegerPrimaryKey>(query.value(u"parent_family_id"_s));
        e.eventId = query.value(u"event_id"_s).toLongLong();
        e.date = GenealogicalDate::fromDatabase(query.value(u"event_date"_s).toString());
        e.titles = query.value(u"titles"_s).toString();
        e.givenNames = query.value(u"given_names"_s).toString();
        e.prefix = query.value(u"prefix"_s).toString();
        e.surname = query.value(u"surname"_s).toString();
        return e;
    }
};

/**
 * The position of a person in a family: one of the partners (the parents) or one of the children.
 * Stored as text in the `family_members` view.
 */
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
    IntegerPrimaryKey familyId = -1;
    IntegerPrimaryKey personId = -1;
    /**
     * The position of this member in the family.
     */
    FamilyPosition position = FamilyPosition::Partner;
    /**
     * The position of the person whose families these are, in this family.
     */
    FamilyPosition personPosition = FamilyPosition::Partner;
    QString sex;
    QString titles;
    QString givenNames;
    QString prefix;
    QString surname;

    GenealogicalDate bornDate;
    QString bornPlace;
    GenealogicalDate diedDate;
    QString diedPlace;

    /**
     * The first relationship event of the family (a marriage, then a divorce), the same on every row of the family.
     */
    std::optional<IntegerPrimaryKey> relationshipEventId;
    QString relationshipType;
    GenealogicalDate relationshipDate;
    QString relationshipPlace;

    static PersonFamilyMemberEntity fromSql(const QSqlQuery& query) {
        return {
            .familyId = query.value(u"family_id"_s).toLongLong(),
            .personId = query.value(u"person_id"_s).toLongLong(),
            .position = familyPositionFromSql(query.value(u"position"_s)),
            .personPosition = familyPositionFromSql(query.value(u"person_position"_s)),
            .sex = query.value(u"sex"_s).toString(),
            .titles = query.value(u"titles"_s).toString(),
            .givenNames = query.value(u"given_names"_s).toString(),
            .prefix = query.value(u"prefix"_s).toString(),
            .surname = query.value(u"surname"_s).toString(),
            .bornDate = GenealogicalDate::fromDatabase(query.value(u"born_date"_s).toString()),
            .bornPlace = query.value(u"born_place"_s).toString(),
            .diedDate = GenealogicalDate::fromDatabase(query.value(u"died_date"_s).toString()),
            .diedPlace = query.value(u"died_place"_s).toString(),
            .relationshipEventId = validOrOptional<IntegerPrimaryKey>(query.value(u"relationship_event_id"_s)),
            .relationshipType = query.value(u"relationship_type"_s).toString(),
            .relationshipDate = GenealogicalDate::fromDatabase(query.value(u"relationship_date"_s).toString()),
            .relationshipPlace = query.value(u"relationship_place"_s).toString(),
        };
    }
};

struct FamilyOverviewRow {
    IntegerPrimaryKey familyId = -1;
    QString familyDisplayName;
    IntegerPrimaryKey eventId = -1;
    QString eventType;
    GenealogicalDate eventDate;
    IntegerPrimaryKey personId = -1;
    QString role;
    QString titles;
    QString givenNames;
    QString prefix;
    QString surname;

    static FamilyOverviewRow fromSql(const QSqlQuery& query) {
        FamilyOverviewRow e;
        e.familyId = query.value(u"family_id"_s).toLongLong();
        e.familyDisplayName = query.value(u"family_display_name"_s).toString();
        e.eventId = query.value(u"event_id"_s).toLongLong();
        e.eventType = query.value(u"event_type"_s).toString();
        e.eventDate = GenealogicalDate::fromDatabase(query.value(u"event_date"_s).toString());
        e.personId = query.value(u"person_id"_s).toLongLong();
        e.role = query.value(u"role"_s).toString();
        e.titles = query.value(u"titles"_s).toString();
        e.givenNames = query.value(u"given_names"_s).toString();
        e.prefix = query.value(u"prefix"_s).toString();
        e.surname = query.value(u"surname"_s).toString();
        return e;
    }
};

struct AncestorEntity {
    IntegerPrimaryKey childId = -1;
    std::optional<IntegerPrimaryKey> fatherId;
    std::optional<IntegerPrimaryKey> motherId;
    QString visited;
    int level = 0;
    QString titles;
    QString givenNames;
    QString prefix;
    QString surname;

    static AncestorEntity fromSql(const QSqlQuery& query) {
        AncestorEntity e;
        e.childId = query.value(u"child_id"_s).toLongLong();
        const auto fatherValue = query.value(u"father_id"_s);
        e.fatherId = fatherValue.isNull() ? std::nullopt : std::optional<IntegerPrimaryKey> {fatherValue.toLongLong()};
        const auto motherValue = query.value(u"mother_id"_s);
        e.motherId = motherValue.isNull() ? std::nullopt : std::optional<IntegerPrimaryKey> {motherValue.toLongLong()};
        e.visited = query.value(u"visited"_s).toString();
        e.level = query.value(u"level"_s).toInt();
        e.titles = query.value(u"titles"_s).toString();
        e.givenNames = query.value(u"given_names"_s).toString();
        e.prefix = query.value(u"prefix"_s).toString();
        e.surname = query.value(u"surname"_s).toString();
        return e;
    }
};

struct ParentEntity {
    IntegerPrimaryKey personId = -1;
    QString role;
    QString titles;
    QString givenNames;
    QString prefix;
    QString surname;

    static ParentEntity fromSql(const QSqlQuery& query) {
        return {
            .personId = query.value(u"person_id"_s).toLongLong(),
            .role = query.value(u"role"_s).toString(),
            .titles = query.value(u"titles"_s).toString(),
            .givenNames = query.value(u"given_names"_s).toString(),
            .prefix = query.value(u"prefix"_s).toString(),
            .surname = query.value(u"surname"_s).toString(),
        };
    }
};

enum RelationKind {
    PARENT,
    SIBLING,
    CHILD,
    PARTNER,
};

struct RelativeEntity {
    RelationKind kind = PARENT;

    IntegerPrimaryKey familyId = -1;
    QString familyDisplayName;

    IntegerPrimaryKey eventId = -1;
    QString eventType;
    GenealogicalDate eventDate;

    IntegerPrimaryKey personId = -1;
    QString role;
    QString titles;
    QString givenNames;
    QString prefix;
    QString surname;
    QString sex;
};
