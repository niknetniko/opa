# Status

Where I left off. Update at the end of every session, even with one line.

Last updated: 2026-11-12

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
   tab without the order column. The View options are not remembered yet. Left: Add Partner… (no dialog creates a
   relationship event with a partner; the event editor can), the age and source-count columns, the place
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

Families are derived from events; nothing about a family is stored. The model, its views and what is left are in
[family_model.md](family_model.md). Built on 2026-11-11:

- Schema: `events.family_id`, `families` and `family_external_ids` are gone. Family views (`parentage`, `couples`,
  `families`, `family_children`, … and their building blocks), the lists of types and roles they use, and
  `person_summaries`. An index on `names (person_id, sort)`.
- `FamilyKey` (`family_entities.h`) identifies a family: two person IDs, or one for a single-parent family.
  `FamilyRepository` only reads: `findFamiliesOfPerson`, `findRelationshipEventsOfPerson` and
  `findHalfSiblingsOfPerson` for the pane (on the views, written so they stay fast for one person; see "Views" in
  family_model.md), `findAllFamiliesOverview` for the dock (on the views), `findAncestorsOfPerson` for the
  pedigree window (on `parentage`, one row per parent link, through the parent kinds it is given (`ParentKinds`, the
  `kind` of `family_parent_roles`); the window passes Biological, so later the graph can offer a choice).
- Parents dialog (`FamilyCreateDialog`, opened by Add Parent…): writes Father and Mother on the birth and optionally
  a new relationship event. It shows the existing relationship events and the other children of the chosen parents.
- Family pane: no family IDs; the father before the mother in the card of the parents; one sentence per relationship
  event; "adopted", "adopted by …", "recognized", "foster child", "stepchild" after a child
  (`childLinkDescription` in `ui/family/family_label.h`); "other parent unknown" or "partner unknown" in a
  single-parent family. A person with two families of parents (after an adoption) gets two cards titled "Parents".
- Family list dock: families named after their parents with IDs (`familyLabel`), group key `FamilyKey::toString()`;
  the Role column says Partner, Child or "Child, adopted".

The pane and the parents dialog were tried in the running app (2026-11-11).

Editing from the pane, built on 2026-11-12 from the "Family pane: everything left" mockups (canvas in ui_plan.md);
only through the tests so far, not tried in the running app:

- Rows can be selected (click); a right click opens their menu. Child: Go to, Edit <event>… per child event that
  links the child to the parents, Remove from This Family… (offers to delete an adoption left with only the child).
  Other partner: Go to, Add Marriage…/Add Divorce…, Unlink…. Relationship event: Edit…, Sources (n)… (opens the
  editor on the Sources tab), Add Marriage…/Add Divorce…, Delete…. Half-sibling and parents: Go to.
- Card headings: Change… for the parents, Add Child for an own family: New Person…, Existing Person… (the event
  editor on the child's birth, or a new Birth, with the parents added) and Adopted Child… (the event editor on a new
  Adoption with the parents as adoptive parents). Nothing is saved until OK in the editor. Links: "Add…"
  after "other parent unknown" (Add Partner… with those children checked) and after "No marriage recorded".
- Relationship lines show "· n sources · note". Long names wrap; the years are right-aligned.
- Edit menu: the pane is a `KXMLGUIClient` (`person_family_pane.rc`); its actions come after those of the current
  tab, both always while the person is active. The actions of the family and of the selected row are an action list
  (`ActionListClient`, see architecture.md).
- Event editor: warns (`KMessageWidget`) when two people are the Father, or the Mother, on a child event; a new event
  opened with a type keeps that type in the list even if no event has it yet (`DistinctStringModel::addFixedValue`).
- Dialogs: Add Partner… (`PartnerAddDialog`). The parents dialog (still `FamilyCreateDialog`) fills
  in the recorded father and mother and replaces or removes them.
- The writes are in `database/family/family_editing.h`; new query `FamilyRepository::findChildLinks`;
  `parent_links` has `event_id` and `child_relation_id`. No migration: recreate the database.

Left for the pane, on purpose not built: keyboard navigation between relatives, Edit Person… (no dialog to edit a
person yet), the warning and side-by-side cards for conflicting records (mockup 3), remembering the splitter width.
Foster and step links: the roles exist but there is no event type for them; left out of Add Child. New relationship
types (Engagement, the broad Relationship type) are not added: the pane offers Marriage and Divorce only. Later: the
family group view as its own tab kind.

## Migrations

**Old `QSqlTableModel`/mapper code → repositories**

- [ ] `ui/editor_dialog.*` (`AbstractEditorDialog`): move `NameEditorDialog`, `PersonCreateDialog` to form-based editing

**Strict form-based editing** (rules in [architecture.md](architecture.md), Editing)

Every repository still takes loose fields, and some insert an empty row that the dialog fills in with an update.
Per repository: `insert(const T&)`/`update(const T&)`, the dialog keeps the entity, remove the loose-field versions
and move their test callers over.

- [ ] Events: `insertEvent(const EventEntity&)` and `updateEvent(const EventEntity&)` are in, and
  `EventEditorDialog` keeps an `EventEntity`. Left: `insertFullEvent` (tests only). Issue #62 (choosing a family in
  the event editor) can be closed: an event has no family to choose.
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
- Import writes raw SQL on its own connection (repositories are main-thread only); never removes that connection.
- Import errors aren't shown to the user; leftover `QThread::msleep(10)` in `parseGrampsData`.
- Failed queries log a warning and return empty results, so bugs look like "no data".
- `QT_MIN_VERSION` is `6.0.0`; the code needs much newer (dev shell: 6.11).
