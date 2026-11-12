# Family model: families derived from events

How families work (implemented 2026-11-11, except the import; see Steps). There is no stored family: no
`events.family_id`, no `families` table.

## Why

The current model states the parents twice:

1. per child: the parent roles on the child's Birth, Adoption, …;
2. per family: `events.family_id` groups the events, and the `family_members` view takes the partners of a family as
   the union over all its events.

The two can disagree. If a family holds Jan (birth names Pieter and Maria) and Rosalie (birth names only Pieter), the
view shows Maria as Rosalie's mother as well. Adding, replacing or removing a parent on one birth implicitly changes
the siblings, and correcting a role ("that was the godfather, not the father") means the event belongs in another
family.

Rejected alternatives:

- **Keep `family_id` in sync by hand** (UI chooses, check in tests): the duplicate stays and drifts.
- **Assign `family_id` automatically in the repository** from the parent set: silently moves events on a role change,
  stores computed data, and a per-event match is wrong for real records (an adoption names only the adopter, a
  recognition only the recognising father).
- **UI suggests the family, repository checks it**: needs a check at the end of the transaction (relations are written
  one by one before the family); complicated, and every write path has to remember the rule.
- **`family_id` only on relationship events, pins on child events**: still a stored family identity that can drift
  when a couple has two families.

Storing `family_id` again to make the views simpler only moves the work to every write path and brings the drift back.
The complexity that remains is the genealogy itself (step-families, adoption, single parents); it lives in a few views.

## Decisions

- The event is the basic data type. A family is not a record but a pattern in events.
- Each fact is stored once. Nothing about families is stored that the events already say.
- The same couple is always one family: married, divorced and remarried is one family with several relationship
  events.
- Single-parent families are first-class, not a fallback.
- Placeholders are fine: an undated event, or a placeholder person ("Unknown mother"). No placeholder flag on people
  for now; placeholder people show up in lists and counts.

## The model

Tables: `events` and `event_relations`. `events.family_id`, `families` and `family_external_ids` go.

Stored, each in one place:

- **Parentage:** X is a parent of Y when X has a parent role (`EventRoles::familyParentRoles()`: Father, Mother,
  AdoptiveParent, RecognizedParent, …) on a child event (`EventTypes::childEventsInOrder()`: Birth, Baptism, Adoption,
  Recognition) where Y is the Primary.
- **Facts about a couple:** a relationship event (`EventTypes::relationshipEventsInOrder()`: Marriage, Divorce, later
  a broad Relationship type) with one partner as Primary and the other as Partner, with its date, place, note,
  sources and external IDs.

Computed in views:

1. **Parents of a child:** the union of the parents over all the child's child events.
2. **Couples:** unordered pairs that are
   - Primary and Partner on a relationship event, or
   - two parents on one child event with the same role, or both one of Father, Mother and RecognizedParent. Other
     combinations on one event never pair (an adoption record naming the birth mother and the adoptive parents gives
     one couple, the adoptive parents; the birth mother has her own single-parent family).

   Parents on different events of the same child never pair: a presumed father on the Birth and another man on the
   Recognition would otherwise become a couple.
3. **Children of a couple {A, B}:** everyone who has both A and B as parents.
4. **Single-parent family of P:** P's children who are not a child of any couple that includes P. Shown as "other
   parent unknown"; in the half-siblings query these children are half or full siblings, not certainly full.

A relationship event is optional: two parents on one birth already make a couple. It adds facts about the couple
(marriage, divorce) or gives a family a place for a note.

### Family-level information

- A couple's note, sources and external IDs (a Gramps family handle) go on one of its relationship events. Convention
  for new information, such as the import handle: the earliest relationship event; a placeholder Relationship event
  if there is none. Information already entered stays on its event; the family view shows the notes and sources of
  all the couple's relationship events together.
- A single-parent family that needs a note, sources or an external ID gets a relationship event with only that parent
  as Primary. With one participant it forms no couple; it only anchors P's single-parent family.
- The UI names a family by its parents ("Pieter Peeters [P0007] & Maria De Smet [P0008]", or one person), not by a
  family ID. Parents in father/mother order where known, else by person ID. A family's key (links, tabs, history) is
  the pair of person IDs, or one person ID.

## Worked cases

These are the scenario tests for the views.

| Case | Events | Result |
|---|---|---|
| Couple with a child | Birth of Jan: Father Pieter, Mother Maria | Pieter + Maria is a couple; Jan is their child. |
| One recorded parent | Birth of Rosalie: Father Pieter | Rosalie is in Pieter's single-parent family; nothing is implied about her mother. Adding Maria to her birth moves her to the couple, with no other write. |
| Step-parent adoption | Birth of B: Mother A, Father C. Marriage A + E (or a Birth of F: Mother A, Father E). Adoption of B: AdoptiveParent E. | B's parents are {A, C, E}. B is a child of {A, C} and of {A, E} (shown as adopted by E); F only of {A, E}. B is in no single-parent family. |
| Step-parent adoption, no couple record | As above, without the marriage and without F | A and E are no couple, so B shows in E's single-parent family. A placeholder Relationship event A + E fixes it. |
| Recognition | Birth of B: Mother A. Recognition of B: RecognizedParent C, Mother A (pre-filled by the dialog) | A + C is a couple through the Recognition; B is their child. Without the mother on the Recognition, B shows in A's and in C's single-parent family. |
| Unknown parents | Births of two siblings, both with the placeholder "Unknown mother" as Mother | One single-parent family of the placeholder holds both. |
| Correcting a role | Pieter's role on Jan's birth changes from Father to Godfather | Jan leaves the couple on the next read. No family write. |
| Conflicting records | Birth names Father C, Baptism names Father D, both with Mother A | B shows under A + C and under A + D: the evidence genuinely conflicts. |
| Marriage with an unknown spouse | Marriage with only Primary P | No couple; it anchors P's single-parent family. |
| Remarriage | Marriage A + B, Divorce A + B, Marriage A + B | One family with three relationship events. |
| Grandparents adopt | Birth of B: Mother M (daughter of G1 + G2). Adoption of B: AdoptiveParent G1, AdoptiveParent G2 | B is a child of G1 + G2 next to its own mother; the pane shows "adopted". |

Accepted false positive: a biological father and an adoptive mother who later marry each other show the child under
them as a couple.

## Views

In `schema.sql`:

- The lists, as views over `VALUES` so the other views and the repository share them: `family_child_event_types`,
  `family_relationship_event_types`, `family_partner_roles`, `family_parent_roles (role, sort, kind)`,
  `birth_event_types (type, sort)` and `death_event_types (type, sort)`. A test in `family_repository_test` checks
  them against `EventTypes` and `EventRoles`. Two parents pair as a couple when their `kind` is the same: Father,
  Mother and RecognizedParent are one kind (`Biological`). The kinds are the values of `ParentKinds`
  (`event_roles.h`), which the test also checks.
- Building blocks: `partner_relations` (a person with two partner roles on one event counts once),
  `parent_roles_on_child_events`, `parent_links` (one row per child event and parent) and `couple_pairs` (the evidence
  for a couple, per event and in both orders; use it in `EXISTS`).
- `parentage (child_id, parent_id, role)`: one row per child and parent. If a parent has several roles for a
  child (Father on the Birth, RecognizedParent on the Recognition), the first in `familyParentRoles()` counts.
- `family_relationship_events (event_id, a, b)`: the relationship events with their partners, `a < b`; `b` is NULL
  when the event has one partner.
- `couples (a, b)`, `couple_children (a, b, child_id, role_a, role_b)` and
  `single_parent_children (parent_id, child_id, role)`: rules 2 to 4.
- `families (a, b)` and `family_children (a, b, child_id, role_a, role_b)`: couples and single-parent families
  together, `b` NULL for a single parent. A person with a relationship event without a partner also has a
  single-parent family. Compare `b` with `IS`.
- `person_summaries`: what a list shows of a person (first name, first birth with its event ID, and death, with their
  places). Join it with JOIN, not LEFT JOIN.
- `primary_names`: the first name of each person, without a join, so it can be the right side of a LEFT JOIN.

The views can have `/* */` comments, without `;` in them. `--` comments are not supported by the script runner.

### Speed

SQLite only uses indexes inside a view if it can merge the view into the query that uses it. It cannot merge a view
with `GROUP BY`, `DISTINCT`, an aggregate or `UNION` when the filter comes through a join; it then computes the view
for the whole tree first. So the views that other queries join on have none of these: they deduplicate with
`NOT EXISTS` (a better row exists) and test couples with `EXISTS` on `couple_pairs`. Only the views at the top
(`couples`, `families`, `family_children`) deduplicate or combine with `UNION`. SQLite can also not merge a view that
contains a join into the right side of a LEFT JOIN, so such views are joined with JOIN.

Queries for one person (the pane, in `family_repository.cpp`):

- compare `a` and `b` with the person in two lookups, not with OR;
- take the children from `couple_children` and `single_parent_children`, not from the UNION ALL in `family_children`:
  SQLite cannot push a join condition into a UNION ALL;
- join from the few families of the person into a view with CROSS JOIN, which makes SQLite keep that order. Without
  it, a query takes seconds, also with statistics.

No `MATERIALIZED`: SQLite already computes a CTE that is used more than once only once, and the keyword made no
difference.

Without statistics, SQLite builds an automatic index on `event_relations.role` over the whole table inside
`parent_links`: the pane queries then take 0.5 to 3 s and the overview more than two minutes. Two guards: the `+` in
`+c.role` in `parent_links` stops it (needed for a database created and filled in one session, which has no
statistics yet), and `openDatabase` runs `PRAGMA optimize = 0x10002` when it opens an existing database.

Measured on a generated tree of 21 000 people, with statistics (2026-11-11): each pane query takes at most about
6 ms, the ancestors of a person at most about 27 ms (the old ancestors query, before `parentage`, took more than
15 s), the overview of the family list 1.6 s.

## Consequences

Removed:

- `events.family_id`, `families`, `family_external_ids`, `FamilyRepository::createFamily`.
- The type-based family rule, `assignFamily` and any family logic on write.
- The Family choice in the parents dialog.

Changed:

- **Writes:** dialogs only write roles on events and, optionally, a relationship event.
- **Parents dialog** (`FamilyCreateDialog`, to be renamed "Parents…"): writes Father and Mother on the child's birth;
  the "Relationship event" part (type, date, place) stays. The existing-parents warning and partner suggestion stay.
- **Recognition dialog** (when there is one): pre-fills the known mother, so the couple forms on the same event.
- **Repository queries:** `findFamiliesOfPerson`, `findHalfSiblingsOfPerson`, `FAMILIES_OVERVIEW_SQL` and the family
  list dock move onto the new views. `ANCESTORS_SQL` moves onto `parentage`.
- **Family pane:** headings by parents instead of family ID; "adopted" (or another kind) next to a child whose link to
  a parent is not biological; a single-parent family reads "other parent unknown".
- **Navigation:** a tab or history entry for a family can point to a family that no longer exists after a role
  correction; it needs a "no longer a family" state.
- **Import:**
  - A Gramps family or GEDCOM `FAM` becomes roles on the children's events (a placeholder Birth or Adoption if the
    child has none) plus a relationship event for its handle, note and sources (a placeholder if there is no
    marriage; with one parent, a relationship event with only that parent).
  - Two Gramps families of the same couple merge into one.
  - Gramps' manual child order is lost. Children are ordered by date; undated children need a tie-break (event ID)
    or, later, a sort field on the child event.
- **Export:** `FAM` records are generated per couple and per single-parent family, with an ID derived from the person
  IDs or the anchor event.
- **Later family-level data** (media, tags, privacy) hangs on the anchor relationship event.

## Steps

Done: the lists with their test, the views with the worked cases as tests, the repository queries (pane,
half-siblings, overview, ancestors), the parents dialog without a family choice, the pane and the family list dock,
and dropping `events.family_id`, `families`, `family_external_ids`, `createFamily` and the type-based rule.

Left:

1. Import: map families to roles and relationship events as described. The Gramps import writes no people or events
   yet, so this comes with that.
2. The broad relationship type (see Open questions), and with it a way to add a note to a family without a marriage.
3. Show the notes and sources of a family (those of its relationship events) somewhere. The pane shows their counts
   and opens the sources in the event editor; the content itself is not shown yet.
4. Rename the class `FamilyCreateDialog` (its title already says "Parents of …"); a Recognition dialog that pre-fills
   the mother.
5. The "no longer a family" state, once a family has a tab or a history entry (`FamilyListDock::familySelected` has
   no receiver yet).

## Open questions

- The name of the broad relationship type, which also anchors single-parent families: "Relationship" reads oddly with
  one participant; "Family" or "Household" may fit both uses better.
- Whether undated children need a stored sort order.
- How the pane shows a child that appears under two couples through conflicting records.
