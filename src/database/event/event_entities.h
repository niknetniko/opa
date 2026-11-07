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

struct EventEntity {
    IntegerPrimaryKey id = -1;
    QString type;
    QString date;
    QString name;
    QString note;
    std::optional<IntegerPrimaryKey> locationId;
    std::optional<IntegerPrimaryKey> familyId;

    static EventEntity fromSql(const QSqlQuery& query) {
        return {
            .id = query.value(u"id").toLongLong(),
            .type = query.value(u"type").toString(),
            .date = query.value(u"date").toString(),
            .name = query.value(u"name").toString(),
            .note = query.value(u"note").toString(),
            .locationId = validOrOptional<IntegerPrimaryKey>(query.value(u"location_id")),
            .familyId = validOrOptional<IntegerPrimaryKey>(query.value(u"family_id")),
        };
    }
};

struct EventDisplayEntity {
    IntegerPrimaryKey id = -1;
    QString type;
    QString date;
    QString name;

    static EventDisplayEntity fromSql(const QSqlQuery& query) {
        return {
            .id = query.value(u"id").toLongLong(),
            .type = query.value(u"type").toString(),
            .date = query.value(u"date").toString(),
            .name = query.value(u"name").toString(),
        };
    }
};

struct PersonEventEntity {
    IntegerPrimaryKey id = -1;
    IntegerPrimaryKey relationId = -1;
    QString role;
    QString type;
    GenealogicalDate date;
    QString name;
    QString place;

    static PersonEventEntity fromSql(const QSqlQuery& query) {
        return {
            .id = query.value(u"id").toLongLong(),
            .relationId = query.value(u"relation_id").toLongLong(),
            .role = query.value(u"role").toString(),
            .type = query.value(u"type").toString(),
            .date = GenealogicalDate::fromDatabase(query.value(u"date").toString()),
            .name = query.value(u"name").toString(),
            .place = query.value(u"place").toString(),
        };
    }
};

struct EventRelationEntity {
    IntegerPrimaryKey id = -1;
    IntegerPrimaryKey eventId = -1;
    IntegerPrimaryKey personId = -1;
    QString role;

    static EventRelationEntity fromSql(const QSqlQuery& query) {
        return {
            .id = query.value(u"id").toLongLong(),
            .eventId = query.value(u"event_id").toLongLong(),
            .personId = query.value(u"person_id").toLongLong(),
            .role = query.value(u"role").toString(),
        };
    }
};


struct EventParticipantEntity : EventRelationEntity {
    QString titles;
    QString givenNames;
    QString prefix;
    QString surname;

    static EventParticipantEntity fromSql(const QSqlQuery& query) {
        EventParticipantEntity e;

        static_cast<EventRelationEntity&>(e) = EventRelationEntity::fromSql(query);

        e.titles = query.value(u"titles"_s).toString();
        e.givenNames = query.value(u"given_names"_s).toString();
        e.prefix = query.value(u"prefix"_s).toString();
        e.surname = query.value(u"surname"_s).toString();

        return e;
    }
};
