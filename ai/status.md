# Status

Where I left off. Update at the end of every session, even with one line.

Last updated: 2026-11-10

## Focus

Make the data layer pleasant before adding features.
To do: sortable dates, and the last models and views on the old pattern.

After the clean-up: [ui_plan.md](ui_plan.md) (tabbed views, navigation, research questions; what the core is
missing; what to research first, such as undo/redo). UI style rules: [ui_design.md](ui_design.md). Dates: the
model, calendars and the date dialog are done; the parser and formatter are placeholders (see below).

## Next

0. Person view from the "Person view · improved" mockup (canvas in ui_plan.md). Done: title header
   (`KTitleWidget`), tab order and counts, events list (ID, Date sorted on `date_sort`, Event, Place, Role,
   Description; grouped by role (default), by type or flat, optionally only Primary/Partner events, in a View menu that is also merged into the global View menu while the tab is
   active), English names
   tab without the order column. The View options are not remembered yet. Left: Add Partner… (no dialog creates a partner
   relationship; events made in the event editor get no `family_id`), the age and source-count columns, the place
   path instead of the place name, "Son of … · Married to …" line, Edit Person…, Sources tab, family events.
   The Relationships tab is replaced by the family pane (see Families below).
1. Extractors per role: done (`BaseObjectModel::setExtractorFor`). Left: use the sort role for dates in the
   views that still sort on the localized text, and formatted IDs in models instead of
   `FormattedIdentifierDelegate`. `ObjectTreeModel` group rows only have a `DisplayRole` name in column 0 (no sort
   value, font or tooltip).
2. Remove the old pattern (below).
3. Import: people, families, events.
4. The real date parser and formatter, replacing the placeholders (plan in `dates/date_parser.h`): more languages,
   the words and tests of Gramps, maybe GEDCOM import through the same parser.

## Families

Pull the family into the model more. Decisions (2026-11-08):

- Membership comes from events, not from a separate table: partners through the relationship event (Marriage),
  children through their Birth. An event needs no date, place or source, so a couple or a child without records
  still gets an event.
- The event is the basic data type: a family exists through its events. "Relationship" is meant broadly, and a
  Birth alone also makes its parents partners, so a relationship event is possible but not needed.
- Rule (by type, 2026-11-10): every event of a family type (`relationshipEventsInOrder()` +
  `birthEventsInOrder()`, later Adoption) has a `family_id`; other events have none. Roles never change the family.
  A family may have no known partners (siblings, parents unknown). One known parent is a family with one parent.
  Different parents on Birth and Baptism are two families. Later the user may choose which types count; the
  `family_members` view would then be generated.
- The repository enforces the rule on the whole entity (`insertEvent`/`updateEvent`, see Migrations): a family event
  without a family gets a new one; the repository never guesses an existing family, the caller (family dialog, family
  picker in the event editor) chooses. Moving an event to another family is an update. Open: delete a family when
  its last event goes (my preference; warn if it has a note) or keep empty families. Reads trust `family_id` and
  never fall back to roles. `families` only holds what events can't: note, external
  IDs, later the relationship type.
- For now, assume `family_id` is set. Only the seed data has it: the event editor doesn't write it
  (`event_editor_dialog.cpp:113`), import writes no families, and `FamilyCreateDialog` is on the old pattern. Data
  entered through the app will not show in family views until that is fixed.

Steps:

1. Queries on `family_id`, all from one definition. Done: the `family_members` view in schema.sql (family,
   person, position Partner/Child; its type and role lists must match `EventTypes::birthEventsInOrder()`,
   `relationshipEventsInOrder()` and `EventRoles::familyParentRoles()`, checked by a test) and
   `FamilyRepository::findFamiliesOfPerson` for the pane. Left: move `ANCESTORS_SQL` (pedigree chart; uses the
   Father/Mother roles directly, and groups by child so different parents on Birth and Baptism give an undefined
   result) and `FAMILIES_OVERVIEW_SQL` onto the view. A setting for which roles count would make the view generated
   (recreated from C++); not needed yet.
2. The family pane (`PersonFamilyPane`, left of the tabs in a splitter): mockup "D2 · Cards with person IDs" in the
   canvas, restyled after a design review. Plain widgets, no view or model. Toolbar on top (Add Parent…, still the
   old `FamilyCreateDialog`; Pedigree Chart). Per family a bold heading ("Parents", "Family with Anna Claeys", plus
   the family ID) and a card (Base background, thin rounded border in the faded text colour) with one grid, so all
   years line up: the couple one per row ("Name [P0012] ♂", the second partner after a ⚭ at 1.5× size, "unknown"
   if missing), the relationship event as a sentence ("Married 14 May 1880, Gent", "Divorced …"), the children, and
   in the parents' card the half-siblings per shared parent ("Half-siblings through Pieter Peeters";
   `FamilyRepository::findHalfSiblingsOfPerson`). All text in the default font and colour; only IDs in KDE's
   InactiveText. The person themselves is bold and not a link. Rebuilt (once per event loop pass) when the data or
   the palette changes; names are links that ask to open the person. Left: Add Partner…, Add Child per family (as a
   button in the family heading), Edit Family, context menus, keyboard navigation between relatives, remembering the
   splitter width, long names (no word wrap). `RelationKind`/`RelativeEntity` in `family_entities.h` are unused.
3. Write side: the family dialog redone (Add Parent, Add Partner, Add Child, creating the undated event when
   missing), the event editor choosing a family, the repository rule above.
4. Later: the family group view as its own tab kind.

## Migrations

**Old `QSqlTableModel`/mapper code → repositories**

- [ ] `ui/editor_dialog.*` (`AbstractEditorDialog`): move `NameEditorDialog`, `PersonCreateDialog`, `FamilyCreateDialog` to form-based editing
- [ ] `family_create_dialog.cpp:256-260,282-286`: commented-out code that still refers to the deleted
  `PersonDetailViewBirthModel`; rewrite with `EventRepository::findPrimaryBirthEventForPerson` or delete

**Strict form-based editing** (rules in [architecture.md](architecture.md), Editing)

Every repository still takes loose fields, and some insert an empty row that the dialog fills in with an update.
Per repository: `insert(const T&)`/`update(const T&)`, the dialog keeps the entity, remove the loose-field versions
and move their test callers over.

- [ ] Events (first, the family rule depends on it): `insertEvent(type)`, `insertFullEvent` (tests only),
  `insertEventWithRelation` (only `FamilyCreateDialog`) and the loose `updateEvent` go. `findEventById` does not
  select `family_id` yet: fix this first, or an entity-based update clears the family. `EventEditorDialog` keeps an
  `EventEntity`; the family picker (issue #62) sets `familyId`.
- [ ] Locations: `insert(name, type, parentId)` + `update(...)` in `LocationEditorDialog::accept()`.
- [ ] Sources.
- [ ] Names: `insertName(personId, sort)` inserts an empty name.
- [ ] People.

**Clean-up**


- [ ] `citations` table replaces `event_citations`, `event_relation_citations`, `name_citations` and
  `person_citations`; `source_media` is gone. Schema and seed are done. Still on the old tables:
  `event_repository.cpp:185-243` and `schema.h:47-62,96-99`.
- [ ] `ui/source/source.h` only holds the `Confidence` enum now; move it to `database/source/` (e.g.
  `source_confidence.h`) next to the other value helpers.
- [ ] `utils/read_only_proxy_model.*`: no users left in `src/` (only its test); delete with the test.
- [ ] Media: the old code (repository, `MediaService`, all UI, the `mediaDirectory` setting) is deleted; only the
  schema and the Gramps import into it remain. Rebuild from scratch: first decide the model (what `path` is
  relative to, media folder per tree, data on links such as order/region/citations, family and citation links, one
  generic link table or one per entity, what happens to files on delete), then one slice for persons, then the rest.
  `citation_list_widget` has the same `loadFn`/manual-reload pattern.

**Layering** (rules in [architecture.md](architecture.md))

- [ ] `model/distinct_string_model.cpp` builds SQL (`SELECT DISTINCT`); give it a repository loader.

## Future improvements

- `ObjectTreeModel`: a public `regroup()` (or `rebuild()`) that places the items again after the placement rules
  changed. `PersonEventTabModel::setGrouping` now does `setItems(QList(getItems()))` only to trigger that.

## Known issues

- `transaction_batching_test`: `testCallerTransactionWithMultipleRepoCalls` and
  `testCallerTransactionWithCitations` fail: they store dates as `"1900-01-01"`, not in the JSON date format, so
  `findAllEvents` returns nothing.

- The sidebar (`ListSidebar`) does not remember which lists were open; a new file always opens the people list.
  View → Show Sidebar is not remembered either.


- `llvmPackages_23.openmp` fails to build in nixpkgs (standalone build removed upstream); removed from the flake, Opa
  doesn't use OpenMP. Clazy stays on `clangStdenv` (plugin must match its LLVM version).
- `run-tidy -fix` duplicates fixes in headers included by several `.cpp` files (got 14× `[[nodiscard]]`). Fix
  headers through one `.cpp` at a time.
- `ObjectTableModel` columns must be defined before `setItems` (asserted); `headerData` is empty for vertical headers.
- `ObjectTreeModel`: the caller must prevent parent loops; items in a loop are silently left out of the tree (an item
  that is its own parent becomes a root). With duplicate parent keys, children attach to the last item with that key.
  Groups compare on `Group::key` with `QVariant::operator==`, so `1`, `1LL` and `"1"` are one group, and groups without
  a key all merge into one. A group gets its name from its first item. `rowCount`/`columnCount` narrow `qsizetype` to
  `int` implicitly.
- Family dock: families are groups, so a family without events doesn't appear.
- The "Children with no other parent" group in the person family tab means "no partner row for that family"; the
  child may still have a second parent on its birth event.
- Import writes raw SQL on its own connection (repositories are main-thread only); never removes that connection.
- Import errors aren't shown to the user; leftover `QThread::msleep(10)` in `parseGrampsData`.
- Failed queries log a warning and return empty results, so bugs look like "no data".
- `QT_MIN_VERSION` is `6.0.0`; the code needs much newer (dev shell: 6.11).
