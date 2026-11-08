/*
 * SPDX-FileCopyrightText: Niko Strijbol <niko@strijbol.be>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "family_repository.h"

#include "database/data_event_broker.h"
#include "database/event/event_types.h"
#include "utils/enum_utils.h"

#include <QSqlQuery>

using namespace Qt::StringLiterals;

static const auto FAMILY_MEMBERS_SQL = QStringLiteral(R"-(
WITH my_families AS (
    SELECT DISTINCT e.family_id
    FROM events e
    JOIN event_relations er ON e.id = er.event_id
    WHERE er.person_id = :id
      AND er.role IN ('Father', 'Mother')
      AND e.type = 'Birth'
      AND e.family_id IS NOT NULL
)
SELECT e.type            AS event_type,
       er.person_id      AS person_id,
       NULL              AS partner_id,
       e.id              AS event_id,
       e.date            AS event_date,
       e.family_id       AS family_id,
       CASE
           WHEN e.type = 'Birth' AND EXISTS (
               SELECT 1
               FROM events AS rel
               JOIN event_relations AS rel_er ON rel.id = rel_er.event_id
               WHERE rel.family_id = e.family_id
                 AND rel.type = 'Marriage'
                 AND rel_er.role IN ('Primary', 'Partner')
                 AND rel_er.person_id != :id
           )
           THEN e.family_id
       END               AS parent_family_id,
       names.titles      AS titles,
       names.given_names AS given_names,
       names.prefix      AS prefix,
       names.surname     AS surname
FROM events e
JOIN event_relations er ON e.id = er.event_id
LEFT JOIN names ON er.person_id = names.person_id
WHERE e.family_id IN (SELECT family_id FROM my_families)
  AND (
      (e.type = 'Birth' AND er.role = 'Primary')
      OR (e.type = 'Marriage' AND er.role IN ('Primary', 'Partner') AND er.person_id != :id)
  )
  AND (names.sort = (SELECT MIN(n2.sort) FROM names AS n2 WHERE n2.person_id = er.person_id) OR names.sort IS NULL)
ORDER BY event_type, %1;
)-")
                                           .arg(QueryHelper::dateOrderBy(u"e.date"_s));

static const auto FAMILIES_OF_PERSON_SQL = QStringLiteral(R"-(
WITH mine AS (
    SELECT family_id, position AS person_position
    FROM family_members
    WHERE person_id = :person
),
members AS (
    SELECT fm.family_id, fm.person_id, fm.position, mine.person_position
    FROM family_members AS fm
    JOIN mine USING (family_id)
),
primary_names AS (
    SELECT n.person_id, n.titles, n.given_names, n.prefix, n.surname
    FROM names AS n
    WHERE n.sort = (SELECT MIN(n2.sort) FROM names AS n2 WHERE n2.person_id = n.person_id)
),
births AS (
    SELECT p.person_id,
           (SELECT e.id
            FROM events AS e
            JOIN event_relations AS er ON er.event_id = e.id
            JOIN json_each(:birth_types) AS t ON t.value = e.type
            WHERE er.person_id = p.person_id AND er.role = 'Primary'
            ORDER BY t.key, %1, e.id
            LIMIT 1) AS event_id
    FROM (SELECT DISTINCT person_id FROM members) AS p
),
deaths AS (
    SELECT p.person_id,
           (SELECT e.id
            FROM events AS e
            JOIN event_relations AS er ON er.event_id = e.id
            JOIN json_each(:death_types) AS t ON t.value = e.type
            WHERE er.person_id = p.person_id AND er.role = 'Primary'
            ORDER BY t.key, %1, e.id
            LIMIT 1) AS event_id
    FROM (SELECT DISTINCT person_id FROM members) AS p
),
relationships AS (
    SELECT f.family_id,
           (SELECT e.id
            FROM events AS e
            JOIN json_each(:relationship_types) AS t ON t.value = e.type
            WHERE e.family_id = f.family_id
            ORDER BY t.key, %1, e.id
            LIMIT 1) AS event_id
    FROM (SELECT DISTINCT family_id FROM mine) AS f
)
SELECT m.family_id,
       m.person_id,
       m.position,
       m.person_position,
       p.sex,
       n.titles,
       n.given_names,
       n.prefix,
       n.surname,
       be.date  AS born_date,
       bl.name  AS born_place,
       de.date  AS died_date,
       dl.name  AS died_place,
       re.id    AS relationship_event_id,
       re.type  AS relationship_type,
       re.date  AS relationship_date,
       rl.name  AS relationship_place
FROM members AS m
JOIN people AS p ON p.id = m.person_id
LEFT JOIN primary_names AS n ON n.person_id = m.person_id
LEFT JOIN births AS b ON b.person_id = m.person_id
LEFT JOIN events AS be ON be.id = b.event_id
LEFT JOIN locations AS bl ON bl.id = be.location_id
LEFT JOIN deaths AS d ON d.person_id = m.person_id
LEFT JOIN events AS de ON de.id = d.event_id
LEFT JOIN locations AS dl ON dl.id = de.location_id
LEFT JOIN relationships AS r ON r.family_id = m.family_id
LEFT JOIN events AS re ON re.id = r.event_id
LEFT JOIN locations AS rl ON rl.id = re.location_id
ORDER BY m.person_position = 'Partner',
         %2,
         m.family_id,
         m.position = 'Child',
         %3,
         m.person_id;
)-")
                                               .arg(
                                                   QueryHelper::dateOrderBy(u"e.date"_s),
                                                   QueryHelper::dateOrderBy(u"re.date"_s),
                                                   QueryHelper::dateOrderBy(u"be.date"_s)
                                               );

static const auto ANCESTORS_SQL = QStringLiteral(R"-(
WITH RECURSIVE
  parent_of(child_id, father_id, mother_id) AS
    (SELECT child_relation.person_id  AS child_id,
            father_relation.person_id AS father_id,
            mother_relation.person_id AS mother_id
     FROM event_relations AS child_relation
            LEFT JOIN event_relations AS father_relation
                      ON child_relation.event_id = father_relation.event_id
                        AND father_relation.role = 'Father'
            LEFT JOIN event_relations AS mother_relation
                      ON child_relation.event_id = mother_relation.event_id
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
WITH parent_surnames AS (
    SELECT e.family_id, er.person_id, n.surname
    FROM events e
    JOIN event_relations er ON e.id = er.event_id
    JOIN names n ON er.person_id = n.person_id
    WHERE e.type = 'Birth'
      AND er.role IN ('Father', 'Mother')
      AND (n.sort = (SELECT MIN(n2.sort) FROM names n2 WHERE n2.person_id = er.person_id) OR n.sort IS NULL)
    GROUP BY e.family_id, er.person_id
),
parent_names AS (
    SELECT family_id, GROUP_CONCAT(surname, ' — ') AS display_name
    FROM (SELECT family_id, person_id, surname FROM parent_surnames ORDER BY family_id, person_id)
    GROUP BY family_id
)
SELECT f.id                                           AS family_id,
       COALESCE(pn.display_name, 'Family #' || f.id)  AS family_display_name,
       e.id                                           AS event_id,
       e.type                                         AS event_type,
       e.date                                         AS event_date,
       er.person_id                                   AS person_id,
       er.role                                        AS role,
       n.titles                                       AS titles,
       n.given_names                                  AS given_names,
       n.prefix                                       AS prefix,
       n.surname                                      AS surname
FROM families f
LEFT JOIN parent_names pn ON f.id = pn.family_id
JOIN events e ON e.family_id = f.id
JOIN event_relations er ON e.id = er.event_id
LEFT JOIN names n ON er.person_id = n.person_id
WHERE ((e.type = 'Birth' AND er.role = 'Primary')
    OR (e.type = 'Marriage' AND er.role IN ('Primary', 'Partner')))
  AND (n.sort = (SELECT MIN(n2.sort) FROM names n2 WHERE n2.person_id = er.person_id) OR n.sort IS NULL)
ORDER BY f.id,
         CASE WHEN e.type = 'Marriage' THEN 0 ELSE 1 END,
         %1
)-")
                                              .arg(QueryHelper::dateOrderBy(u"e.date"_s));

static const auto PARENTS_SQL = QStringLiteral(R"-(
SELECT parent_relation.person_id,
       parent_relation.role,
       names.titles,
       names.given_names,
       names.prefix,
       names.surname
FROM event_relations AS child_relation
       LEFT JOIN event_relations AS parent_relation ON child_relation.event_id = parent_relation.event_id
       LEFT JOIN names ON parent_relation.person_id = names.person_id
WHERE child_relation.person_id = :person
  AND child_relation.role = 'Primary'
  AND parent_relation.role IN ('Father', 'Mother')
  AND (names.sort = (SELECT MIN(name2.sort) FROM names AS name2 WHERE name2.person_id = parent_relation.person_id) OR names.sort IS NULL)
ORDER BY parent_relation.person_id;
)-");

QList<FamilyMemberEntity> FamilyRepository::findFamilyMembersForPerson(IntegerPrimaryKey personId) const {
    return fetchAll<FamilyMemberEntity>(FAMILY_MEMBERS_SQL, {{u":id"_s, personId}});
}

QList<PersonFamilyMemberEntity> FamilyRepository::findFamiliesOfPerson(const IntegerPrimaryKey personId) const {
    return fetchAll<PersonFamilyMemberEntity>(
        FAMILIES_OF_PERSON_SQL,
        {
            {u":person"_s, personId},
            {u":birth_types"_s, enumsToJsonString(EventTypes::birthEventsInOrder())},
            {u":death_types"_s, enumsToJsonString(EventTypes::deathEventsInOrder())},
            {u":relationship_types"_s, enumsToJsonString(EventTypes::relationshipEventsInOrder())},
        }
    );
}

QList<FamilyOverviewRow> FamilyRepository::findAllFamiliesOverview() const {
    return fetchAll<FamilyOverviewRow>(FAMILIES_OVERVIEW_SQL, {});
}

QList<AncestorEntity> FamilyRepository::findAncestorsForPerson(IntegerPrimaryKey personId) const {
    return fetchAll<AncestorEntity>(ANCESTORS_SQL, {{u":person"_s, personId}});
}

QList<ParentEntity> FamilyRepository::findParentsForPerson(IntegerPrimaryKey personId) const {
    return fetchAll<ParentEntity>(PARENTS_SQL, {{u":person"_s, personId}});
}

std::optional<IntegerPrimaryKey> FamilyRepository::createFamily() {
    QSqlQuery query;
    if (!query.exec(u"INSERT INTO families DEFAULT VALUES"_s)) {
        return std::nullopt;
    }
    auto id = query.lastInsertId().toLongLong();
    DataEventBroker::instance().notifyChanged<Schema::Families>(id);
    return id;
}

bool FamilyRepository::linkEventToFamily(IntegerPrimaryKey eventId, IntegerPrimaryKey familyId) {
    QSqlQuery query;
    query.prepare(u"UPDATE events SET family_id = :fid WHERE id = :eid"_s);
    query.bindValue(u":fid"_s, familyId);
    query.bindValue(u":eid"_s, eventId);
    if (!query.exec()) {
        return false;
    }
    DataEventBroker::instance().notifyChanged<Schema::Events>(eventId);
    return true;
}
