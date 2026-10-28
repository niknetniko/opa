# Status

Where I left off. Update at the end of every session, even with one line.

Last updated: 2026-10-27

## Focus

Make the data layer pleasant before adding features.
To do:  keep view state on reload, sortable dates, and the  last models and views on the old pattern.

After the clean-up: [ui_plan.md](ui_plan.md) (tabbed views, navigation, research questions; what the core is
missing; what to research first, such as undo/redo). UI style rules: [ui_design.md](ui_design.md). Dates: the
model, calendars and the date dialog are done; the parser and formatter are placeholders (see below).

## Next

1. `KViewStateMaintainer` on list/tree views, so selection, expansion and scroll survive a reload. Until then trees
   collapse after every reload (`expandAll()`/`expandToDepth()` only run in the constructor): person event tab,
   family dock, sources dock, locations window.
2. Extractors per role in `BaseObjectModel` columns. `setColumn` keeps registering the `DisplayRole` extractor;
   add e.g. `setRole(column, role, extractor or field)`. Fallbacks: `EditRole` → `DisplayRole`; a custom sort role →
   `EditRole` → `DisplayRole`; other roles return nothing. Main use: sort dates by `date_sort` instead of the
   localized text (sorting by date is alphabetical in every view with `setSortingEnabled(true)`); set the proxies'
   `sortRole`. Also allows tooltips, `DecorationRole` icons, and formatted IDs in the model instead of
   `FormattedIdentifierDelegate`. `ObjectTreeModel` group rows bypass the extractors, so give groups a sort value too.
3. Use `itemAt()`/`groupAt()` in views instead of reading hidden ID columns. Left:
   `location_management_window.cpp:101`, `source_list_dock.cpp:70,82`, `person_family_tab.cpp:115,125`,
   `person_list_dock.cpp:77`.
4. Remove the old pattern (below).
5. Import: people, families, events.
6. The real date parser and formatter, replacing the placeholders (plan in `dates/date_parser.h`): more languages,
   the words and tests of Gramps, maybe GEDCOM import through the same parser.

## Migrations

**Old `QSqlTableModel`/mapper code → repositories**

- [ ] `ui/editor_dialog.*` (`AbstractEditorDialog`): move `NameEditorDialog`, `PersonCreateDialog`, `FamilyCreateDialog` to form-based editing
- [ ] `family_create_dialog.cpp:256-260,282-286`: commented-out code that still refers to the deleted
  `PersonDetailViewBirthModel`; rewrite with `EventRepository::findPrimaryBirthEventForPerson` or delete

**Clean-up**


- [ ] `ui/source/source.h` only holds the `Confidence` enum now; move it to `database/source/` (e.g.
  `source_confidence.h`) next to the other value helpers.
- [ ] `utils/read_only_proxy_model.*`: no users left in `src/` (only its test); delete with the test.
- [ ] Media: the old code (repository, `MediaService`, all UI, the `mediaDirectory` setting) is deleted; only the
  schema and the Gramps import into it remain. Rebuild from scratch: first decide the model (what `path` is
  relative to, media folder per tree, data on links such as order/region/citations, family and citation links, one
  generic link table or one per entity, what happens to files on delete), then one slice for persons, then the rest.
  `citation_list_widget` has the same `loadFn`/manual-reload pattern.

**Layering** (rules in [architecture.md](architecture.md))

- [x] `database` ↔ `utils` cycle: enum helpers moved to `utils/enum_utils.h`; `database/` no longer includes
  `model/` or `utils/model_utils.h`.
- [ ] `utils/`, `model/` and `widgets/` include `database/schema.h` for `IntegerPrimaryKey`; move it to a header
  without dependencies.
- [ ] `model/distinct_string_model.cpp` builds SQL (`SELECT DISTINCT`); give it a repository loader.

## Known issues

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
- Person event tab (since it became an `ObjectTreeModel`): column 0 repeats the role on event rows and the formatted
  event ID is no longer shown; put `ID` in column 0 with `FormattedIdentifierDelegate` if the old look is wanted.
- `QT_MIN_VERSION` is `6.0.0`; the code needs much newer (dev shell: 6.11).
