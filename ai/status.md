# Status

Where I left off. Update at the end of every session, even with one line.

Last updated: 2026-10-24

## Focus

Make the data layer pleasant before adding features: one tree model instead of proxy chains, keep view state on
reload, then a generic `QueryModel<T>`.

After the clean-up: [ui_plan.md](ui_plan.md) (tabbed views, navigation, research questions; what the core is
missing; what to research first, such as undo/redo). UI style rules: [ui_design.md](ui_design.md). 2026-10-24:
mockups for the event dialog, person view and the big UI plan, no code changes.

## Next

1. Finish the tooling change: fix the `[[nodiscard]]` call sites (`person_create_dialog.cpp:81,112` ignore
   `updatePerson`/`deletePerson` results; tests: wrap setup calls in `QVERIFY`, e.g. `event_repository_test.cpp:115-116`),
   build, run tests.
2. `KViewStateMaintainer` on list/tree views, so selection, expansion and scroll survive a reload. Until then the
   person event tab collapses all groups after every edit (`expandAll()` only runs in the constructor).
3. `QueryModel<T>` (loader + tables it depends on); migrate the models below.
4. Use `itemAt()` in views instead of reading hidden ID columns.
5. Extractors per role in `BaseObjectModel` columns. `setColumn` keeps registering the `DisplayRole` extractor;
   add e.g. `setRole(column, role, extractor or field)`. Fallbacks: `EditRole` → `DisplayRole`; a custom sort role →
   `EditRole` → `DisplayRole`; other roles return nothing. Main use: sort dates by `date_sort` instead of the
   localized text (sorting by date is alphabetical in every view with `setSortingEnabled(true)`); set the proxies'
   `sortRole`. Also allows tooltips, `DecorationRole` icons, and formatted IDs in the model instead of
   `FormattedIdentifierDelegate`. `ObjectTreeModel` group rows bypass the extractors, so give groups a sort value too.
6. Remove the old pattern (below).
7. Import: people, families, events.

## Migrations

**Old `QSqlTableModel`/mapper code → repositories**

- [ ] `ui/source/source.*` (`SourcesTableModel`): looks unused, delete
- [ ] `utils/simple_list_manager.*`: looks unused, delete with `utils/custom_sql_relational_model.*`, `utils/builtin_model.*`
- [ ] `utils/model_utils.h` `modelTransaction`: looks unused
- [ ] `ui/editor_dialog.*` (`AbstractEditorDialog`): move `NameEditorDialog`, `PersonCreateDialog`, `FamilyCreateDialog` to form-based editing

**`ObjectTableModel` subclasses → `QueryModel<T>`** (all in `src/ui/`)

- [ ] person: `person_display`; detail: `person_name_tab`, `person_family_tab_parents`, `person_event_tab` and
  `person_family_tab_members` (both `ObjectTreeModel`)
- [ ] event: `event_list`, `event_editor_dialog_location_paths`
- [ ] family: `family_tree_window_ancestor`, `family_create_dialog_person`
- [ ] location: `location_list` (chooser), `location_tree` (management window, `ObjectTreeModel`)
- [ ] source: `source_list` (chooser), `source_tree` (dock, `ObjectTreeModel`)
- [ ] `media_list`

**Layering** (rules in [architecture.md](architecture.md))

- [ ] `database` ↔ `utils` cycle: the value helpers (`database/*/*_types.h`, `event_roles.h`, `names.h`,
  `person_sex.h`) include `utils/model_utils.h` for the enum helpers; move `enumToString`, `isValidEnum`,
  `genericToDisplayString` to `utils/enum_utils.h`. The other way, `utils/`, `model/` and `widgets/` include
  `database/schema.h` for `IntegerPrimaryKey`; move it to a header without dependencies.
- [ ] `model/distinct_string_model.cpp` builds SQL (`SELECT DISTINCT`); give it a repository loader.

## Known issues

- `simple_list_manager.cpp` warns "Could not remove row" when `removeRow` succeeds (missing `!`). File is slated for
  deletion.
- `llvmPackages_23.openmp` fails to build in nixpkgs (standalone build removed upstream); removed from the flake, Opa
  doesn't use OpenMP. Clazy stays on `clangStdenv` (plugin must match its LLVM version).
- `run-tidy -fix` duplicates fixes in headers included by several `.cpp` files (got 14× `[[nodiscard]]`). Fix
  headers through one `.cpp` at a time.
- `ObjectTableModel` columns must be defined before `setItems` (asserted); `headerData` is empty for vertical headers.
- `ObjectTreeModel`: the caller must prevent parent loops; items in a loop are silently left out of the tree (an item
  that is its own parent becomes a root). With duplicate keys, children attach to the last item with that key. Group keys
  use `QVariant::operator==`, so `1`, `1LL` and `"1"` are one group. `rowCount`/`columnCount` narrow `qsizetype` to
  `int` implicitly.
- Import writes raw SQL on its own connection (repositories are main-thread only); never removes that connection.
- Import errors aren't shown to the user; leftover `QThread::msleep(10)` in `parseGrampsData`.
- Failed queries log a warning and return empty results, so bugs look like "no data".
- Person event tab (since it became an `ObjectTreeModel`): column 0 repeats the role on event rows and the formatted
  event ID is no longer shown; put `ID` in column 0 with `FormattedIdentifierDelegate` if the old look is wanted.
- `QT_MIN_VERSION` is `6.0.0`; the code needs much newer (dev shell: 6.11).
