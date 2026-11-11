/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "family_repository.h"

#include "database/event/event_types.h"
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
SELECT fe.a AS family_a, fe.b AS family_b, e.id AS event_id, e.type, e.date, l.name AS place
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

static const auto ANCESTORS_SQL = QStringLiteral(R"-(
WITH RECURSIVE
  parent_of(child_id, father_id, mother_id) AS
    (SELECT child_relation.person_id       AS child_id,
            MIN(father_relation.person_id) AS father_id,
            MIN(mother_relation.person_id) AS mother_id
     FROM event_relations AS child_relation
            LEFT JOIN events AS child_event
                      ON child_event.id = child_relation.event_id
                        AND child_event.type IN (SELECT type FROM family_child_event_types)
            LEFT JOIN event_relations AS father_relation
                      ON father_relation.event_id = child_event.id
                        AND father_relation.role = 'Father'
            LEFT JOIN event_relations AS mother_relation
                      ON mother_relation.event_id = child_event.id
                        AND mother_relation.role = 'Mother'
     WHERE child_relation.role = 'Primary'
     GROUP BY child_relation.person_id

     UNION ALL

     SELECT er.person_id AS child_id, NULL AS father_id, NULL AS mother_id
     FROM event_relations er
     WHERE er.role IN ('Father', 'Mother')
       AND er.person_id NOT IN (SELECT person_id
                                FROM event_relations
                                WHERE role = 'Primary')
     GROUP BY er.person_id

     UNION ALL

     SELECT :person, NULL, NULL),
  ancestor_tree(child_id, father_id, mother_id, visited) AS
    (SELECT child_id,
            father_id,
            mother_id,
            CAST(child_id AS TEXT) AS visited
     FROM parent_of
     WHERE child_id = :person

     UNION ALL

     SELECT parent_of.child_id                                 AS child_id,
            parent_of.father_id                                AS father_id,
            parent_of.mother_id                                AS mother_id,
            ancestor_tree.visited || ',' || parent_of.child_id AS visited
     FROM ancestor_tree
            LEFT JOIN parent_of
                      ON parent_of.child_id = ancestor_tree.father_id
                        OR parent_of.child_id = ancestor_tree.mother_id
     WHERE parent_of.child_id IS NOT NULL
       AND ',' || ancestor_tree.visited || ',' NOT LIKE '%,' || parent_of.child_id || ',%')
SELECT child_id,
       father_id,
       mother_id,
       visited,
       json_array_length('[' || visited || ']') AS level,
       names.titles,
       names.given_names,
       names.prefix,
       names.surname
FROM ancestor_tree
       LEFT JOIN names ON ancestor_tree.child_id = names.person_id
WHERE names.sort = (SELECT MIN(n2.sort) FROM names AS n2 WHERE n2.person_id = ancestor_tree.child_id) OR names.sort IS NULL
GROUP BY child_id
ORDER BY level, child_id
)-");

static const auto FAMILIES_OVERVIEW_SQL = QStringLiteral(R"-(
WITH primary_names AS (
    SELECT n.person_id, n.titles, n.given_names, n.prefix, n.surname
    FROM names AS n
    WHERE n.sort = (SELECT MIN(n2.sort) FROM names AS n2 WHERE n2.person_id = n.person_id)
),
members AS (
    SELECT fe.a, fe.b, er.person_id, 'Partner' AS position, NULL AS role_a, NULL AS role_b, fe.event_id
    FROM family_relationship_events AS fe
    JOIN event_relations AS er ON er.event_id = fe.event_id AND er.person_id IN (fe.a, fe.b)
    WHERE er.role IN (SELECT role FROM family_partner_roles)
    GROUP BY fe.event_id, fe.a, fe.b, er.person_id
    UNION ALL
    SELECT fc.a,
           fc.b,
           fc.child_id,
           'Child',
           fc.role_a,
           fc.role_b,
           (SELECT e.id
            FROM events AS e
            JOIN event_relations AS er ON er.event_id = e.id
            JOIN json_each(:birth_types) AS t ON t.value = e.type
            WHERE er.person_id = fc.child_id AND er.role = 'Primary'
            ORDER BY t.key, %1, e.id
            LIMIT 1)
    FROM family_children AS fc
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
         %1,
         e.id,
         m.person_id
)-")
                                              .arg(QueryHelper::dateOrderBy(u"e.date"_s));

QList<PersonFamilyMemberEntity> FamilyRepository::findFamiliesOfPerson(const IntegerPrimaryKey personId) const {
    return fetchAll<PersonFamilyMemberEntity>(FAMILIES_OF_PERSON_SQL, {{u":person"_s, personId}});
}

QList<FamilyEventEntity> FamilyRepository::findRelationshipEventsOfPerson(const IntegerPrimaryKey personId) const {
    return fetchAll<FamilyEventEntity>(RELATIONSHIP_EVENTS_OF_PERSON_SQL, {{u":person"_s, personId}});
}

QList<HalfSiblingEntity> FamilyRepository::findHalfSiblingsOfPerson(const IntegerPrimaryKey personId) const {
    return fetchAll<HalfSiblingEntity>(HALF_SIBLINGS_SQL, {{u":person"_s, personId}});
}

QList<FamilyOverviewRow> FamilyRepository::findAllFamiliesOverview() const {
    return fetchAll<FamilyOverviewRow>(
        FAMILIES_OVERVIEW_SQL,
        {{u":birth_types"_s, enumsToJsonString(EventTypes::birthEventsInOrder())}}
    );
}

QList<AncestorEntity> FamilyRepository::findAncestorsForPerson(IntegerPrimaryKey personId) const {
    return fetchAll<AncestorEntity>(ANCESTORS_SQL, {{u":person"_s, personId}});
}
