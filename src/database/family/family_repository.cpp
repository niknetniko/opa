/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "family_repository.h"

#include "utils/enum_utils.h"

#include <QRegularExpression>
#include <QSqlQuery>

using namespace Qt::StringLiterals;

/**
 * The families the person is in, as a child or as a partner. `a` and `b` are two lookups: with an OR, SQLite computes
 * the whole view.
 */
static const auto PERSON_FAMILIES_CTE = uR"-(
person_families AS (
    SELECT a, b, 'Child' AS person_position FROM family_children WHERE child_id = :person
    UNION
    SELECT a, b, 'Partner' FROM families WHERE a = :person
    UNION
    SELECT a, b, 'Partner' FROM families WHERE b = :person
)
)-"_s;

/**
 * Fills in the placeholders of the queries below: `{person_families}` and `{date:column}`, the order of a date column
 * (QueryHelper::dateOrderBy).
 */
static QString familyQuery(QString sql) {
    static const QRegularExpression datePlaceholder(uR"(\{date:([\w.]+)\})"_s);
    sql.replace(u"{person_families}"_s, PERSON_FAMILIES_CTE);
    for (auto match = datePlaceholder.match(sql); match.hasMatch(); match = datePlaceholder.match(sql)) {
        sql.replace(match.capturedStart(), match.capturedLength(), QueryHelper::dateOrderBy(match.captured(1)));
    }
    return sql;
}

// Speed, for the queries below: the CROSS JOINs make SQLite start from the few families of the person instead of from
// the view; without them, a query takes seconds. The children come from `couple_children` and
// `single_parent_children`, because SQLite cannot push a join condition into the UNION ALL of `family_children`.

static const auto FAMILIES_OF_PERSON_SQL = familyQuery(uR"-(
WITH {person_families},
members AS (
    SELECT a, b, person_position, a AS person_id, 'Partner' AS position, NULL AS role_a, NULL AS role_b
    FROM person_families
    UNION ALL
    SELECT a, b, person_position, b, 'Partner', NULL, NULL
    FROM person_families
    WHERE b IS NOT NULL
    UNION ALL
    SELECT f.a, f.b, f.person_position, cc.child_id, 'Child', cc.role_a, cc.role_b
    FROM person_families AS f
    CROSS JOIN couple_children AS cc ON cc.a = f.a AND cc.b = f.b
    UNION ALL
    SELECT f.a, NULL, f.person_position, sc.child_id, 'Child', sc.role, NULL
    FROM person_families AS f
    CROSS JOIN single_parent_children AS sc ON sc.parent_id = f.a AND f.b IS NULL
),
family_dates AS (
    SELECT f.a,
           f.b,
           (SELECT e.date
            FROM family_relationship_events AS fe
            JOIN events AS e ON e.id = fe.event_id
            WHERE fe.a = f.a AND fe.b IS f.b
            ORDER BY {date:e.date}, e.id
            LIMIT 1) AS date
    FROM person_families AS f
)
SELECT m.a AS family_a,
       m.b AS family_b,
       m.person_id,
       m.position,
       m.person_position,
       m.role_a,
       m.role_b,
       s.sex,
       s.titles,
       s.given_names,
       s.prefix,
       s.surname,
       s.born_date,
       s.born_place,
       s.died_date,
       s.died_place
FROM members AS m
JOIN person_summaries AS s ON s.person_id = m.person_id
JOIN family_dates AS fd ON fd.a = m.a AND fd.b IS m.b
ORDER BY m.person_position = 'Partner',
         {date:fd.date},
         m.a,
         m.b,
         m.position = 'Child',
         {date:s.born_date},
         m.person_id;
)-"_s);

static const auto RELATIONSHIP_EVENTS_OF_PERSON_SQL = familyQuery(uR"-(
WITH {person_families}
SELECT fe.a AS family_a,
       fe.b AS family_b,
       e.id AS event_id,
       e.type,
       e.date,
       l.name AS place,
       (SELECT COUNT(*) FROM citations AS c WHERE c.event_id = e.id) AS source_count,
       COALESCE(e.note, '') <> '' AS has_note
FROM person_families AS f
CROSS JOIN family_relationship_events AS fe ON fe.a = f.a AND fe.b IS f.b
JOIN events AS e ON e.id = fe.event_id
LEFT JOIN locations AS l ON l.id = e.location_id
ORDER BY {date:e.date}, e.id;
)-"_s);

/**
 * The other children of the parents of the person: per parent, the children in that parent's other families.
 */
static const auto HALF_SIBLINGS_SQL = familyQuery(uR"-(
WITH {person_families},
parents AS (
    SELECT a AS parents_a, b AS parents_b, a AS parent_id FROM person_families WHERE person_position = 'Child'
    UNION ALL
    SELECT a, b, b FROM person_families WHERE person_position = 'Child' AND b IS NOT NULL
),
children_of_parents AS (
    SELECT p.*, cc.a, cc.b, cc.child_id
    FROM parents AS p
    CROSS JOIN couple_children AS cc ON cc.a = p.parent_id
    UNION ALL
    SELECT p.*, cc.a, cc.b, cc.child_id
    FROM parents AS p
    CROSS JOIN couple_children AS cc ON cc.b = p.parent_id
    UNION ALL
    SELECT p.*, sc.parent_id, NULL, sc.child_id
    FROM parents AS p
    CROSS JOIN single_parent_children AS sc ON sc.parent_id = p.parent_id
),
half_siblings AS (
    SELECT parents_a, parents_b, parent_id, MIN(a) AS a, b, child_id
    FROM children_of_parents AS c
    WHERE child_id <> :person
      AND NOT (a = parents_a AND b IS parents_b)
      AND NOT EXISTS (SELECT 1
                      FROM couple_children AS own
                      WHERE own.a = c.parents_a AND own.b = c.parents_b AND own.child_id = c.child_id)
      AND NOT EXISTS (SELECT 1
                      FROM single_parent_children AS own
                      WHERE c.parents_b IS NULL AND own.parent_id = c.parents_a AND own.child_id = c.child_id)
    GROUP BY parents_a, parents_b, parent_id, child_id
)
SELECT h.parents_a,
       h.parents_b,
       h.parent_id AS shared_parent_id,
       h.a         AS family_a,
       h.b         AS family_b,
       h.child_id  AS person_id,
       'Child'     AS position,
       'Child'     AS person_position,
       NULL        AS role_a,
       NULL        AS role_b,
       s.sex,
       s.titles,
       s.given_names,
       s.prefix,
       s.surname,
       s.born_date,
       s.born_place,
       s.died_date,
       s.died_place
FROM half_siblings AS h
JOIN person_summaries AS s ON s.person_id = h.child_id
ORDER BY h.parents_a, h.parents_b, h.parent_id, {date:s.born_date}, h.child_id;
)-"_s);

/**
 * The links between a child and the parents of one family, by event. `:b` is NULL for a single-parent family.
 */
static const auto CHILD_LINKS_SQL = familyQuery(uR"-(
SELECT l.event_id, e.type, l.parent_id, l.role, l.relation_id, l.child_relation_id
FROM parent_links AS l
JOIN events AS e ON e.id = l.event_id
WHERE l.child_id = :child
  AND (l.parent_id = :a OR l.parent_id = :b)
ORDER BY {date:e.date}, l.event_id, l.sort, l.relation_id;
)-"_s);

/**
 * The ancestors of the person, one row per parent link: the person with `child_id` NULL, then each ancestor with the
 * child they are a parent of. An ancestor through two children has two rows. The UNION also stops a cycle in the data.
 */
static const auto ANCESTORS_SQL = uR"-(
WITH RECURSIVE ancestry(child_id, person_id, role) AS (
    SELECT NULL, :person, NULL
    UNION
    SELECT a.person_id, p.parent_id, p.role
    FROM ancestry AS a
    CROSS JOIN parentage AS p ON p.child_id = a.person_id
    JOIN family_parent_roles AS r ON r.role = p.role
    WHERE r.kind IN (SELECT value FROM json_each(:kinds))
)
SELECT a.child_id,
       a.person_id,
       a.role,
       s.sex,
       s.titles,
       s.given_names,
       s.prefix,
       s.surname
FROM ancestry AS a
JOIN person_summaries AS s ON s.person_id = a.person_id
ORDER BY a.child_id IS NOT NULL, a.child_id, a.person_id;
)-"_s;

/**
 * The partners come once per relationship event they are a partner on; a child comes with their birth, if they have
 * one.
 */
static const auto FAMILIES_OVERVIEW_SQL = familyQuery(uR"-(
WITH members AS (
    SELECT fe.a, fe.b, pr.person_id, 'Partner' AS position, NULL AS role_a, NULL AS role_b, fe.event_id
    FROM family_relationship_events AS fe
    JOIN partner_relations AS pr ON pr.event_id = fe.event_id AND pr.person_id IN (fe.a, fe.b)
    UNION ALL
    SELECT fc.a, fc.b, fc.child_id, 'Child', fc.role_a, fc.role_b, s.born_event_id
    FROM family_children AS fc
    JOIN person_summaries AS s ON s.person_id = fc.child_id
)
SELECT m.a            AS family_a,
       m.b            AS family_b,
       pa.id          AS a_id,
       pa.sex         AS a_sex,
       na.titles      AS a_titles,
       na.given_names AS a_given_names,
       na.prefix      AS a_prefix,
       na.surname     AS a_surname,
       pb.id          AS b_id,
       pb.sex         AS b_sex,
       nb.titles      AS b_titles,
       nb.given_names AS b_given_names,
       nb.prefix      AS b_prefix,
       nb.surname     AS b_surname,
       m.person_id,
       m.position,
       m.role_a,
       m.role_b,
       n.titles,
       n.given_names,
       n.prefix,
       n.surname,
       e.id           AS event_id,
       e.type         AS event_type,
       e.date         AS event_date
FROM members AS m
JOIN people AS pa ON pa.id = m.a
LEFT JOIN primary_names AS na ON na.person_id = m.a
LEFT JOIN people AS pb ON pb.id = m.b
LEFT JOIN primary_names AS nb ON nb.person_id = m.b
LEFT JOIN primary_names AS n ON n.person_id = m.person_id
LEFT JOIN events AS e ON e.id = m.event_id
ORDER BY m.a,
         m.b,
         m.position = 'Child',
         {date:e.date},
         e.id,
         m.person_id;
)-"_s);

QList<PersonFamilyMemberEntity> FamilyRepository::findFamiliesOfPerson(const IntegerPrimaryKey personId) const {
    return fetchAll<PersonFamilyMemberEntity>(FAMILIES_OF_PERSON_SQL, {{u":person"_s, personId}});
}

QList<FamilyEventEntity> FamilyRepository::findRelationshipEventsOfPerson(const IntegerPrimaryKey personId) const {
    return fetchAll<FamilyEventEntity>(RELATIONSHIP_EVENTS_OF_PERSON_SQL, {{u":person"_s, personId}});
}

QList<ChildLinkEntity>
FamilyRepository::findChildLinks(const IntegerPrimaryKey childId, const FamilyKey& family) const {
    return fetchAll<ChildLinkEntity>(
        CHILD_LINKS_SQL,
        {
            {u":child"_s, childId},
            {u":a"_s, family.first},
            {u":b"_s, family.second ? QVariant(*family.second) : QVariant(QMetaType::fromType<IntegerPrimaryKey>())},
        }
    );
}

QList<HalfSiblingEntity> FamilyRepository::findHalfSiblingsOfPerson(const IntegerPrimaryKey personId) const {
    return fetchAll<HalfSiblingEntity>(HALF_SIBLINGS_SQL, {{u":person"_s, personId}});
}

QList<FamilyOverviewRow> FamilyRepository::findAllFamiliesOverview() const {
    return fetchAll<FamilyOverviewRow>(FAMILIES_OVERVIEW_SQL);
}

QList<AncestorEntity> FamilyRepository::findAncestorsOfPerson(
    const IntegerPrimaryKey personId,
    const QList<ParentKinds::Values>& parentKinds
) const {
    return fetchAll<AncestorEntity>(
        ANCESTORS_SQL,
        {{u":person"_s, personId}, {u":kinds"_s, enumsToJsonString(parentKinds)}}
    );
}
