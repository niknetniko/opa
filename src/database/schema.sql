CREATE TABLE people (
  id INTEGER NOT NULL PRIMARY KEY AUTOINCREMENT,
  root BOOLEAN,
  sex TEXT
);

CREATE TABLE person_external_ids (
  person_id INTEGER NOT NULL REFERENCES people (id) ON DELETE CASCADE,
  type TEXT NOT NULL,
  external_id TEXT NOT NULL,
  PRIMARY KEY (person_id, external_id)
);

CREATE TABLE names (
  id INTEGER NOT NULL PRIMARY KEY AUTOINCREMENT,
  person_id INTEGER NOT NULL REFERENCES people (id) ON DELETE CASCADE,
  sort INTEGER NOT NULL,
  titles TEXT,
  given_names TEXT,
  prefix TEXT,
  surname TEXT,
  note TEXT,
  origin TEXT NULL DEFAULT NULL
);

CREATE TABLE locations (
  id INTEGER NOT NULL PRIMARY KEY AUTOINCREMENT,
  name TEXT NOT NULL,
  type TEXT NOT NULL,
  parent_id INTEGER NULL REFERENCES locations (id) ON DELETE SET NULL,
  note TEXT,
  latitude REAL,
  longitude REAL,
  date_start TEXT,
  date_start_sort INTEGER,
  date_end TEXT,
  date_end_sort INTEGER
);

CREATE TABLE location_external_ids (
  location_id INTEGER NOT NULL REFERENCES locations (id) ON DELETE CASCADE,
  type TEXT NOT NULL,
  external_id TEXT NOT NULL,
  PRIMARY KEY (location_id, external_id)
);

CREATE TABLE events (
  id INTEGER NOT NULL PRIMARY KEY AUTOINCREMENT,
  type TEXT NOT NULL,
  date TEXT,
  name TEXT,
  note TEXT,
  location_id INTEGER NULL REFERENCES locations (id) ON DELETE SET NULL
);

CREATE TABLE event_external_ids (
  event_id INTEGER NOT NULL REFERENCES events (id) ON DELETE CASCADE,
  type TEXT NOT NULL,
  external_id TEXT NOT NULL,
  PRIMARY KEY (event_id, external_id)
);

CREATE TABLE event_relations (
  id INTEGER NOT NULL PRIMARY KEY AUTOINCREMENT,
  event_id INTEGER NOT NULL REFERENCES events (id) ON DELETE CASCADE,
  person_id INTEGER NOT NULL REFERENCES people (id) ON DELETE CASCADE,
  role TEXT NOT NULL,
  UNIQUE (event_id, person_id, role)
);

CREATE TABLE sources (
  id INTEGER NOT NULL PRIMARY KEY AUTOINCREMENT,
  title TEXT NOT NULL,
  type TEXT NOT NULL,
  author TEXT,
  publication TEXT,
  confidence INTEGER DEFAULT 3,
  note TEXT,
  parent_id INTEGER REFERENCES sources (id) ON DELETE SET NULL
);

CREATE TABLE citations (
  id INTEGER NOT NULL PRIMARY KEY AUTOINCREMENT,
  source_id INTEGER NOT NULL REFERENCES sources (id) ON DELETE CASCADE,
  event_id INTEGER NULL REFERENCES events (id) ON DELETE CASCADE,
  event_relation_id INTEGER NULL REFERENCES event_relations (id) ON DELETE CASCADE,
  name_id INTEGER NULL REFERENCES names (id) ON DELETE CASCADE,
  person_id INTEGER NULL REFERENCES people (id) ON DELETE CASCADE,
  media_id INTEGER NULL REFERENCES media (id) ON DELETE CASCADE,
  CHECK (
    (event_id IS NOT NULL) + (event_relation_id IS NOT NULL) + (name_id IS NOT NULL) + (person_id IS NOT NULL) + (media_id IS NOT NULL) = 1
  ),
  UNIQUE (event_id, source_id),
  UNIQUE (event_relation_id, source_id),
  UNIQUE (name_id, source_id),
  UNIQUE (person_id, source_id),
  UNIQUE (media_id, source_id)
);

CREATE TABLE source_external_ids (
  source_id INTEGER NOT NULL REFERENCES sources (id) ON DELETE CASCADE,
  type TEXT NOT NULL,
  external_id TEXT NOT NULL,
  PRIMARY KEY (source_id, external_id)
);

CREATE TABLE media (
  id INTEGER NOT NULL PRIMARY KEY AUTOINCREMENT,
  path TEXT NOT NULL,
  title TEXT,
  note TEXT,
  mime_type TEXT NOT NULL
);

CREATE TABLE media_external_ids (
  media_id INTEGER NOT NULL REFERENCES media (id) ON DELETE CASCADE,
  type TEXT NOT NULL,
  external_id TEXT NOT NULL,
  PRIMARY KEY (media_id, external_id)
);

CREATE TABLE person_media (
  person_id INTEGER NOT NULL REFERENCES people (id) ON DELETE CASCADE,
  media_id INTEGER NOT NULL REFERENCES media (id) ON DELETE CASCADE,
  PRIMARY KEY (person_id, media_id)
);

CREATE TABLE name_media (
  name_id INTEGER NOT NULL REFERENCES names (id) ON DELETE CASCADE,
  media_id INTEGER NOT NULL REFERENCES media (id) ON DELETE CASCADE,
  PRIMARY KEY (name_id, media_id)
);

CREATE TABLE event_media (
  event_id INTEGER NOT NULL REFERENCES events (id) ON DELETE CASCADE,
  media_id INTEGER NOT NULL REFERENCES media (id) ON DELETE CASCADE,
  PRIMARY KEY (event_id, media_id)
);

CREATE TABLE event_relation_media (
  event_relation_id INTEGER NOT NULL REFERENCES event_relations (id) ON DELETE CASCADE,
  media_id INTEGER NOT NULL REFERENCES media (id) ON DELETE CASCADE,
  PRIMARY KEY (event_relation_id, media_id)
);

CREATE TABLE location_media (
  location_id INTEGER NOT NULL REFERENCES locations (id) ON DELETE CASCADE,
  media_id INTEGER NOT NULL REFERENCES media (id) ON DELETE CASCADE,
  PRIMARY KEY (location_id, media_id)
);

CREATE INDEX event_relations_person_role ON event_relations (person_id, role);

CREATE INDEX names_person_sort ON names (person_id, sort);

CREATE VIEW family_child_event_types (type) AS
VALUES
  ('Birth'),
  ('Baptism'),
  ('Adoption'),
  ('Recognition');

CREATE VIEW family_relationship_event_types (type) AS
VALUES
  ('Marriage'),
  ('Divorce');

CREATE VIEW family_partner_roles (role) AS
VALUES
  ('Primary'),
  ('Partner');

/* The kinds are the values of ParentKinds. */
CREATE VIEW family_parent_roles (role, sort, kind) AS
VALUES
  ('Mother', 0, 'Biological'),
  ('Father', 1, 'Biological'),
  ('RecognizedParent', 2, 'Biological'),
  ('AdoptiveParent', 3, 'Adoptive'),
  ('FosterParent', 4, 'Foster'),
  ('Stepparent', 5, 'Step');

/* One row per partner role on any event: a person with two partner roles on one event counts once. */
CREATE VIEW partner_relations AS
SELECT
  r.event_id,
  r.person_id
FROM
  event_relations AS r
WHERE
  r.role IN family_partner_roles
  AND NOT EXISTS (
    SELECT
      1
    FROM
      event_relations AS d
    WHERE
      d.event_id = r.event_id
      AND d.person_id = r.person_id
      AND d.id < r.id
      AND d.role IN family_partner_roles
  );

/* One row per parent role on a child event. */
CREATE VIEW parent_roles_on_child_events AS
SELECT
  r.event_id,
  r.person_id,
  r.role,
  pr.sort,
  pr.kind,
  r.id AS relation_id
FROM
  event_relations AS r
  JOIN events AS e ON e.id = r.event_id
  JOIN family_parent_roles AS pr ON pr.role = r.role
WHERE
  e.type IN family_child_event_types;

/*
One row per child event and parent, with the relations of both to the event. The + keeps SQLite from building an index on role over all of event_relations
when it has no statistics yet, which makes the family queries take seconds.
*/
CREATE VIEW parent_links AS
SELECT
  c.person_id AS child_id,
  p.person_id AS parent_id,
  p.role,
  p.sort,
  p.relation_id,
  p.event_id,
  c.id AS child_relation_id
FROM
  event_relations AS c
  JOIN parent_roles_on_child_events AS p ON p.event_id = c.event_id
  AND p.person_id <> c.person_id
WHERE
  + c.role = 'Primary';

/* One row per child and parent: the link with the first role wins. */
CREATE VIEW parentage AS
SELECT
  l.child_id,
  l.parent_id,
  l.role
FROM
  parent_links AS l
WHERE
  NOT EXISTS (
    SELECT
      1
    FROM
      parent_links AS o
    WHERE
      o.child_id = l.child_id
      AND o.parent_id = l.parent_id
      AND (o.sort, o.relation_id) < (l.sort, l.relation_id)
  );

CREATE VIEW family_relationship_events AS
SELECT
  x.event_id,
  x.person_id AS a,
  y.person_id AS b
FROM
  partner_relations AS x
  JOIN events AS e ON e.id = x.event_id
  LEFT JOIN partner_relations AS y ON y.event_id = x.event_id
  AND y.person_id <> x.person_id
WHERE
  e.type IN family_relationship_event_types
  AND (
    y.person_id IS NULL
    OR x.person_id < y.person_id
  );

/*
Evidence that a and b are a couple, in both orders: partners on a relationship event, or parents of the same kind
on a child event (Father, Mother and RecognizedParent are one kind).
*/
CREATE VIEW couple_pairs AS
SELECT
  x.person_id AS a,
  y.person_id AS b
FROM
  event_relations AS x
  JOIN events AS e ON e.id = x.event_id
  JOIN event_relations AS y ON y.event_id = x.event_id
  AND y.person_id <> x.person_id
WHERE
  e.type IN family_relationship_event_types
  AND x.role IN family_partner_roles
  AND y.role IN family_partner_roles
UNION ALL
SELECT
  x.person_id,
  y.person_id
FROM
  parent_roles_on_child_events AS x
  JOIN parent_roles_on_child_events AS y ON y.event_id = x.event_id
  AND y.person_id <> x.person_id
  AND y.kind = x.kind;

CREATE VIEW couples AS
SELECT DISTINCT
  a,
  b
FROM
  couple_pairs
WHERE
  a < b;

CREATE VIEW couple_children AS
SELECT
  pa.parent_id AS a,
  pb.parent_id AS b,
  pa.child_id,
  pa.role AS role_a,
  pb.role AS role_b
FROM
  parentage AS pa
  JOIN parentage AS pb ON pb.child_id = pa.child_id
  AND pb.parent_id > pa.parent_id
WHERE
  EXISTS (
    SELECT
      1
    FROM
      couple_pairs AS c
    WHERE
      c.a = pa.parent_id
      AND c.b = pb.parent_id
  );

CREATE VIEW single_parent_children AS
SELECT
  p.parent_id,
  p.child_id,
  p.role
FROM
  parentage AS p
WHERE
  NOT EXISTS (
    SELECT
      1
    FROM
      parent_links AS o
    WHERE
      o.child_id = p.child_id
      AND o.parent_id <> p.parent_id
      AND EXISTS (
        SELECT
          1
        FROM
          couple_pairs AS c
        WHERE
          c.a = p.parent_id
          AND c.b = o.parent_id
      )
  );

CREATE VIEW families AS
SELECT
  a,
  b
FROM
  couples
UNION
SELECT
  parent_id,
  NULL
FROM
  single_parent_children
UNION
SELECT
  a,
  NULL
FROM
  family_relationship_events
WHERE
  b IS NULL;

CREATE VIEW family_children AS
SELECT
  a,
  b,
  child_id,
  role_a,
  role_b
FROM
  couple_children
UNION ALL
SELECT
  parent_id,
  NULL,
  child_id,
  role,
  NULL
FROM
  single_parent_children;

CREATE VIEW birth_event_types (type, sort) AS
VALUES
  ('Birth', 0),
  ('Baptism', 1);

CREATE VIEW death_event_types (type, sort) AS
VALUES
  ('Death', 0),
  ('Funeral', 1);

/*
The first name of each person. Without a join, so it can be the right side of a LEFT JOIN.
*/
CREATE VIEW primary_names AS
SELECT
  n.person_id,
  n.titles,
  n.given_names,
  n.prefix,
  n.surname
FROM
  names AS n
WHERE
  n.id = (
    SELECT
      f.id
    FROM
      names AS f
    WHERE
      f.person_id = n.person_id
    ORDER BY
      f.sort,
      f.id
    LIMIT
      1
  );

/*
What a list shows of a person: the first name, and the first birth and death event (by type, then date).
Join it with JOIN, not LEFT JOIN: SQLite cannot merge a view with joins into the right side of a LEFT JOIN.
*/
CREATE VIEW person_summaries AS
SELECT
  p.id AS person_id,
  p.sex,
  n.titles,
  n.given_names,
  n.prefix,
  n.surname,
  be.id AS born_event_id,
  be.date AS born_date,
  bl.name AS born_place,
  de.date AS died_date,
  dl.name AS died_place
FROM
  people AS p
  LEFT JOIN primary_names AS n ON n.person_id = p.id
  LEFT JOIN events AS be ON be.id = (
    SELECT
      e.id
    FROM
      event_relations AS r
      JOIN events AS e ON e.id = r.event_id
      JOIN birth_event_types AS t ON t.type = e.type
    WHERE
      r.person_id = p.id
      AND r.role = 'Primary'
    ORDER BY
      t.sort,
      COALESCE(e.date ->> '$.earliest', e.date ->> '$.latest') NULLS LAST,
      e.date ->> '$.latest' NULLS LAST,
      e.id
    LIMIT
      1
  )
  LEFT JOIN locations AS bl ON bl.id = be.location_id
  LEFT JOIN events AS de ON de.id = (
    SELECT
      e.id
    FROM
      event_relations AS r
      JOIN events AS e ON e.id = r.event_id
      JOIN death_event_types AS t ON t.type = e.type
    WHERE
      r.person_id = p.id
      AND r.role = 'Primary'
    ORDER BY
      t.sort,
      COALESCE(e.date ->> '$.earliest', e.date ->> '$.latest') NULLS LAST,
      e.date ->> '$.latest' NULLS LAST,
      e.id
    LIMIT
      1
  )
  LEFT JOIN locations AS dl ON dl.id = de.location_id;
