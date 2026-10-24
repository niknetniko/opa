# Status

Where I left off. Update at the end of every session, even with one line.

Last updated: 2026-10-24

## Focus

Make the data layer pleasant before adding features. Done: one tree model instead of proxy chains
(`ObjectTreeModel`, with real parents, keyed groups and both mixed) and one way to load and reload models
(`loadAndWatch`, see [architecture.md](architecture.md)). Left: keep view state on reload, sortable dates, and the
last models and views on the old pattern.

After the clean-up: [ui_plan.md](ui_plan.md) (tabbed views, navigation, research questions; what the core is
missing; what to research first, such as undo/redo). UI style rules: [ui_design.md](ui_design.md).

2026-10-24: moved most models to `loadAndWatch`; replaced the hand-written tree models of
the family dock and the person family tab with `ObjectTreeModel`; removed `TreeProxyModel`, the person detail
birth/death models, `CustomSqlRelationalModel`, `SimpleListManager`, `BuiltinModel`, `SourcesTableModel` and
`GenealogicalDateProxyModel`; moved the enum helpers to `utils/enum_utils.h` and `model_utils` to `model/`.

## Next

1. Finish the tooling change: fix the `[[nodiscard]]` call sites (`person_create_dialog.cpp:81,112` ignore
   `updatePerson`/`deletePerson` results; tests: wrap setup calls in `QVERIFY`, e.g. `event_repository_test.cpp:115-116`),
   build, run tests.
2. `KViewStateMaintainer` on list/tree views, so selection, expansion and scroll survive a reload. Until then trees
   collapse after every reload (`expandAll()`/`expandToDepth()` only run in the constructor): person event tab,
   family dock, sources dock, locations window.
3. Extractors per role in `BaseObjectModel` columns. `setColumn` keeps registering the `DisplayRole` extractor;
   add e.g. `setRole(column, role, extractor or field)`. Fallbacks: `EditRole` → `DisplayRole`; a custom sort role →
   `EditRole` → `DisplayRole`; other roles return nothing. Main use: sort dates by `date_sort` instead of the
   localized text (sorting by date is alphabetical in every view with `setSortingEnabled(true)`); set the proxies'
   `sortRole`. Also allows tooltips, `DecorationRole` icons, and formatted IDs in the model instead of
   `FormattedIdentifierDelegate`. `ObjectTreeModel` group rows bypass the extractors, so give groups a sort value too.
4. Use `itemAt()`/`groupAt()` in views instead of reading hidden ID columns. Left: `media_list_dock.cpp:75,85`,
   `location_management_window.cpp:101`, `source_list_dock.cpp:70,82`, `person_family_tab.cpp:115,125`,
   `person_list_dock.cpp:77`.
5. Remove the old pattern (below).
6. Import: people, families, events.

## Migrations

**Old `QSqlTableModel`/mapper code → repositories**

- [ ] `ui/editor_dialog.*` (`AbstractEditorDialog`): move `NameEditorDialog`, `PersonCreateDialog`, `FamilyCreateDialog` to form-based editing
- [ ] `family_create_dialog.cpp:256-260,282-286`: commented-out code that still refers to the deleted
  `PersonDetailViewBirthModel`; rewrite with `EventRepository::findPrimaryBirthEventForPerson` or delete

**Clean-up**

- [ ] `ui/source/source.h` only holds the `Confidence` enum now; move it to `database/source/` (e.g.
  `source_confidence.h`) next to the other value helpers.
- [ ] `utils/read_only_proxy_model.*`: no users left in `src/` (only its test); delete with the test.
- [ ] Media (`media_list_widget`, its `loadFn` and manual reloads; also `citation_list_widget`): old and partly
  generated; rethink as a whole instead of migrating piece by piece.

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
