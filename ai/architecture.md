# Architecture

How the code is structured. Describes the code as it is; planned changes are in [status.md](status.md).

```
View        Widgets, dialogs, docks         src/app (shell), src/ui/<x>
Model       ObjectTableModel<T>, read-only  generic: src/model; per view: next to the view
Repository  all SQL, returns entities       src/database/*/*_repository.*
Database    SQLite via QSqlQuery            src/database
```

## Folders

Data and UI are both sorted by domain. Only the app shell is separate.

```
src/
  app/           shell: main window, settings, welcome view, placeholder
  database/      connection, schema, migrations, BaseRepository, QueryHelper, DataEventBroker
    <x>/         entities, repository, value helpers (types, roles, name formatting)
  model/         generic models (ObjectTableModel, ObjectTreeModel, DistinctStringModel) and model helpers
                 (model_utils.h: proxy/index helpers, enum models)
  utils/         generic infrastructure and tools, no QtWidgets (enum helpers, proxies, async, keychain keys)
  widgets/       generic UI components and tools (delegates, placeholder widget)
  dates/         GenealogicalDate
  ui/            base classes: reference_chooser, editor_dialog (legacy)
    <x>/         all UI for domain x: docks, tabs, views, windows, dialogs, choosers, their models
  import/ ai/    features without a domain
```

Where a file goes:

- Generic, no genealogy knowledge: `utils/`, or `widgets/` if it needs QtWidgets.
- SQL, an entity or a value helper: `database/<x>/`.
- Domain-aware UI: `ui/<x>/`, where x is the entity the screen is about. The event tab shows a person's events on
  the person screen, so it is in `ui/person/`.
- A view that contains other views gets a subfolder with everything it owns: `ui/person/detail/`.
- Assembling the window, settings, start screen: `app/`.

Only `database/` has SQL. `database/` does not include from `model/`, `ui/` or `app/`; value helpers get the enum
functions (`enumToString`, `enumFromString`, `isValidEnum`, `genericToDisplayString`, `enumsToJsonString`) from
`utils/enum_utils.h`, which has no project dependencies. `app/` uses `ui/`; `ui/` does not use `app/`.

### Naming

Files are `<domain>_<name>_<kind>`, and the class matches the file (`person_list_dock.h` → `PersonListDock`).
Kinds: `_view`, `_tab`, `_pane`, `_dock`, `_dialog`, `_chooser`, `_widget`, `_window`, `_model`, `_delegate`. A
`_pane` is a fixed part of a view next to its tabs (`person_family_pane`), not a dock.

A file owned by one view starts with that view's full name: `person_event_tab_model` belongs to
`person_event_tab`, `event_editor_dialog_types_model` to `event_editor_dialog`. A model without a view prefix
(`person_display_model`, `media_list_model`) is shared by several views of its domain. When a domain has both a
flat list and a tree of the same entities, the flat one is `_list_model` (for choosers) and the tree one
`_tree_model` (`source_list_model` / `source_tree_model`). Tests are `<file>_test.cpp`.

## Entities

Plain structs in `src/database/*/*_entities.h`, no `QObject`. Each has `static T fromSql(const QSqlQuery&)`.
Nullable columns are `std::optional` (see [database_design.md](database_design.md)).

## Repositories

All SQL lives here. Inherit `BaseRepository` (`src/database/base_repository.h`).

- Read: `fetchAll<T>(sql, bindings)` and `fetchOne<T>(sql, bindings)`. Return `QList<T>` or `std::optional<T>`,
  never a Qt model.
- Dynamic filtering/sorting: `QueryHelper::SqlQueryBuilder` (`src/database/query_helper.h`). Complex queries: raw SQL
  with CTEs.
- Write a record: `insert(const T&)` returns the new id (ignores `entity.id`), `update(const T&)` writes every
  column of the entity. No insert of an empty row that is filled in later. Rules about the record are checked here,
  on the whole entity. Narrow functions that change one thing on purpose
  (`updateNameSort`, `updateEventRelationRole`) are fine, as long as they cannot break such a rule.
- Notify: after a successful INSERT/UPDATE/DELETE, call
  `DataEventBroker::instance().notifyChanged<Schema::Table>(id)`, or use `QueryHelper::executeAndNotify<T>`.
- Multiple writes: wrap in `executeInTransaction(...)` (`src/database/database.h`). Notifications are batched and
  only sent if the transaction commits.
- Repositories use the main thread's connection, so call them from the main thread only.
- A list of enum values (e.g. which event types count as a birth, in order of preference) is passed as one JSON
  binding and joined with `json_each`: `JOIN json_each(:types) AS preferred ON preferred.value = events.type`, with
  `enumsToJsonString(EventTypes::birthEventsInOrder())` as the value. `preferred.key` is the position in the list,
  so it can be used in `ORDER BY`. See `EventRepository::findPrimaryEventForPerson`.

## Families

A family is not stored; it follows from the events (rules and views in [family_model.md](family_model.md)). So:

- There is nothing to write for a family. Adding a parent, a partner or a child is a write on an event
  (`EventRepository`); `FamilyRepository` only reads.
- A family is identified by `FamilyKey` (`database/family/family_entities.h`): its two partners, or one parent. Use
  `FamilyKey::toString()` where a key must be text (model keys, links).
- Name a family with `familyLabel` (`ui/family/family_label.h`); there is no family ID to show.
- Don't read parents or partners from roles in new queries: use the views (`parentage`, `couples`,
  `family_children`, …), which hold the lists of types and roles that count.

## Models

Use `ObjectTableModel<T>` (`src/model/object_table_model.h`) for lists and `ObjectTreeModel<T>`
(`src/model/object_tree_model.h`) for trees; don't write custom `QAbstractItemModel`s. Both share
`BaseObjectModel<T>`. Columns are extractor lambdas or member pointers, defined in the constructor. Then
`loadAndWatch` loads the items and reloads them whenever one of the listed tables changes:

```cpp
setColumn(TYPE, i18n("Type"), &PersonEventEntity::type);
setColumn(DATE, i18n("Date"), localizedDate(&PersonEventEntity::date));
loadAndWatch<Schema::Events, Schema::EventRelations>([personId] {
    return EventRepository().findEventsForPerson(personId);
});
```

- Call `loadAndWatch` once, after the columns are defined. Capture parameters by value in the loader; the model
  needs no `reload()` slot or id member of its own.
- A loader without parameters can be passed as a repository method: `loadAndWatch<Schema::Events>(
  &EventRepository::findAllEvents)` (see `ui/event/event_list_model.cpp`).
- `reload()` is public, for the rare case a view must reload by hand.
- `loadAndWatch` only shortens the boilerplate; it uses the same broker. Calling `connectToTable` and `setItems` in
  your own `reload()` is still fine, e.g. when the model should only reload for one record
  (`connectToTable<Schema::People>(this, personId)`, see `ui/person/detail/person_name_tab_model.cpp`).
- Small lookup lists (types, roles) use `DistinctStringModel`.

### Trees

`ObjectTreeModel` builds the tree from a flat list in `setItems`. The constructor decides where each item goes:

- `Grouper` (`std::function<QVariant(const T&)>`): items are grouped under a virtual group row with that value;
  an invalid value puts the item at the top level. See `ui/person/detail/person_event_tab_model.cpp`.
- `ParentLink` (`std::function<std::optional<IntegerPrimaryKey>(const T&)>`, e.g. `&SourceEntity::parentId`):
  items are nested under the item with that `id`. See `ui/source/source_tree_model.cpp`.
- The general form takes two functions: which key an item can be found under as a parent (`std::optional`), and
  where it goes (`std::monostate` for top level, `ParentKey {key}` for a real parent, `Group {name, key}` for a
  virtual group). Real parents and groups can be mixed; see `ui/person/detail/person_family_tab_members_model.cpp`.

Groups are identified by `Group::key` and shown with `Group::name`, so two groups with the same name stay apart
(`ui/family/family_list_dock_model.cpp` groups by the key of the family). Groups are always top-level rows, after the items.
An item whose parent key is missing, or that is its own parent, is shown at the top level.

### Using a model in a view

- Get the entity behind a row with `itemAt(index)` (`nullptr` for group rows) and the group with
  `groupAt(index)` (`nullptr` for item rows). Don't read IDs from hidden columns. Indexes from a view usually
  belong to a proxy; map them first with `mapToSourceModel` (`model/model_utils.h`).
- Text for display is made in the model's column extractors: `localizedDate(&T::field)` (`dates/date_columns.h`),
  `EventTypes::toDisplayString`, `construct_display_name`. Delegates are for rendering only (rich text, formatted
  IDs).
- Choosers (`ReferenceChooser` subclasses) show a flat table, so give them a flat `_list_model`, not a tree model.
  `ReferenceChooser` takes ownership of the model passed to it; create it without a parent.

### Tab actions in the global menus

A tab with actions for the main window's menus is a `KXMLGUIClient` (see `PersonEventTab`, `PersonNameTab`):

- `setComponentName(u"opa"_s, …)` and `setXMLFile(u"<tab>.rc"_s)` in the constructor. The `.rc` goes in the
  `opa-lib-tab-ui` resource (prefix `/kxmlgui5/opa`) and merges into the main menus by name (`<Menu name="view">`).
  The menu must exist in `opaui.rc` with at least one action of the window: KXMLGUI drops empty menus, and the
  tab's menu then appears without a title.
- Actions go in its `actionCollection()` under fixed names. Buttons inside the tab use the same `QAction`s, so
  checked and enabled state stay in sync.
- Actions on the tab's records go in the Edit menu, in the `tab_actions` group (`group="tab_actions"` on each
  element, also on separators), so they appear at the top. Full names as text ("Delete Event"), the short button
  label as icon text (`setIconText`, "Delete"). The same actions as the context menu of the list
  (`Qt::ActionsContextMenu`). A tab with several lists names each action after its list ("Add Parent…").
- The destructor calls `factory()->removeClient(this)`; `MainWindow` keeps no pointer to the client.
- Actions that change with the selection (their number or text) go in an `<ActionList>` with `group="tab_actions"`.
  KXMLGUI drops plugged lists when a client is removed and ignores lists plugged before it is added, so such a client
  also implements `ActionListClient` (`widgets/action_list_client.h`); the main window calls `plugActionLists()`
  after adding it. Use one list per place in the menu: two lists in the same group do not keep their order. Example:
  `PersonFamilyPane`.
- Tabs in tabs: the container exposes `activeGuiClients()` and `activeGuiClientsChanged` (`PersonDetailView`,
  `PersonDock`): the current tab and the parts next to the tabs, such as the family pane, all at once and not
  following the focus, so the Edit menu has the actions of everything that is shown. Their actions are named after
  what they act on ("Add Event…", "Add Partner…"), so they don't clash. `MainWindow::setActivePersonDock` plugs in the
  clients of the last focused or chosen person dock, in order.

## Change notifications

`DataEventBroker` (`src/database/data_event_broker.h`) emits `entityChanged(table, id)`. Models usually listen
through `loadAndWatch`. Other code (e.g. a view that shows a single record) listens with
`connectToTable<Schema::Table>(receiver, ...)`: with no callback it calls `receiver->reload()`, with an id it only
fires for that row (or for table-wide changes). Table tags live in `src/database/schema.h`.

## Editing

Models are read-only; all writes go through repositories. Never write SQL in UI code.

- **Form-based (preferred):** the dialog edits a draft and writes it once, on OK.
  - It keeps the entity as a member: loaded with `findById` for an existing record, default-built for a new one.
    Nothing is written while the user edits, so Cancel just closes.
  - On OK it copies the widgets into the entity (fields the form doesn't show keep their loaded value) and calls
    `insert(entity)` or `update(entity)`.
  - What the record owns (links and children: participants, citations) is kept in a `PendingList`
    (`src/utils/pending_list.h`) and committed after the record, in the same `executeInTransaction`, so a new record
    has its id by then.
  - Separate entities (a source, a place) are created by their own editor, which saves them when it closes. The
    dialog only adds the link to its pending list; cancelling leaves the new source or place in place, unlinked.
  - Example: `EventEditorDialog` (once migrated; see status.md).
- **Inline:** `ObjectTableModel::setColumn(index, header, extractor, setter)`; the setter lambda updates the row
  and calls the repository, which notifies the broker.

## Legacy

`QSqlTableModel`, `QDataWidgetMapper` and `AbstractEditorDialog` code is being removed (list in status.md).
Don't use it for new code.
