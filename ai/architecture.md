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
  model/         generic models: ObjectTableModel, ObjectTreeModel, DistinctStringModel
  utils/         generic infrastructure and tools, no QtWidgets (proxies, async, keychain keys)
  widgets/       generic UI components and tools (delegates, placeholder widget)
  dates/         GenealogicalDate and its editor
  ui/            base classes: reference_chooser, editor_dialog (legacy)
    <x>/         all UI for domain x: docks, tabs, views, windows, dialogs, choosers, their models
  import/ ai/    features without a domain
```

Where a file goes:

- Generic, no genealogy knowledge: `utils/`, or `widgets/` if it needs QtWidgets. Exception: the legacy
  `utils/custom_sql_relational_model.*` and `utils/simple_list_manager.*` use QtWidgets until they are deleted.
- SQL, an entity or a value helper: `database/<x>/`.
- Domain-aware UI: `ui/<x>/`, where x is the entity the screen is about. The event tab shows a person's events on
  the person screen, so it is in `ui/person/`.
- A view that contains other views gets a subfolder with everything it owns: `ui/person/detail/`.
- Assembling the window, settings, start screen: `app/`.

Only `database/` has SQL. `database/` does not include from `model/`, `ui/` or `app/`. `app/` uses `ui/`; `ui/`
does not use `app/`.

### Naming

Files are `<domain>_<name>_<kind>`, and the class matches the file (`person_list_dock.h` → `PersonListDock`).
Kinds: `_view`, `_tab`, `_dock`, `_dialog`, `_chooser`, `_widget`, `_window`, `_model`, `_delegate`.

A file owned by one view starts with that view's full name: `person_event_tab_model` belongs to
`person_event_tab`, `event_editor_dialog_types_model` to `event_editor_dialog`. A model without a view prefix
(`person_display_model`, `media_list_model`) is shared by several views of its domain. Tests are
`<file>_test.cpp`.

## Entities

Plain structs in `src/database/*/*_entities.h`, no `QObject`. Each has `static T fromSql(const QSqlQuery&)`.
Nullable columns are `std::optional` (see [database_design.md](database_design.md)).

## Repositories

All SQL lives here. Inherit `BaseRepository` (`src/database/base_repository.h`).

- Read: `fetchAll<T>(sql, bindings)` and `fetchOne<T>(sql, bindings)`. Return `QList<T>` or `std::optional<T>`,
  never a Qt model.
- Dynamic filtering/sorting: `QueryHelper::SqlQueryBuilder` (`src/database/query_helper.h`). Complex queries: raw SQL
  with CTEs.
- Write: after a successful INSERT/UPDATE/DELETE, call
  `DataEventBroker::instance().notifyChanged<Schema::Table>(id)`, or use `QueryHelper::executeAndNotify<T>`.
- Multiple writes: wrap in `executeInTransaction(...)` (`src/database/database.h`). Notifications are batched and
  only sent if the transaction commits.
- Repositories use the main thread's connection, so call them from the main thread only.

## Models

Use `ObjectTableModel<T>` (`src/model/object_table_model.h`); don't write custom `QAbstractTableModel`s.
Columns are extractor lambdas or member pointers:

```cpp
setColumn(DATE, i18n("Date"), [](const PersonEventEntity& e) -> QVariant { ... });
setColumn(NAME, i18n("Name"), &PersonEventEntity::name);
connectToTable<Schema::Events>(this);  // calls reload() on changes
```

`reload()` re-runs the repository query and calls `setItems`. See `ui/person/detail/person_name_tab_model.cpp`.
Small lookup lists (types, roles) use `DistinctStringModel`.

## Change notifications

`DataEventBroker` (`src/database/data_event_broker.h`) emits `entityChanged(table, id)`. Listen with
`connectToTable<Schema::Table>(receiver, ...)`: with no callback it calls `receiver->reload()`, with an id it only
fires for that row (or for table-wide changes). Table tags live in `src/database/schema.h`.

## Editing

Models are read-only; all writes go through repositories. Never write SQL in UI code.

- **Form-based (preferred):** the dialog reads its widgets, builds or updates an entity, calls the repository.
  See `LocationEditorDialog::accept()`.
- **Inline:** `ObjectTableModel::setColumn(index, header, extractor, setter)`; the setter lambda updates the row
  and calls the repository, which notifies the broker.

## Legacy

`QSqlTableModel`, `QDataWidgetMapper` and `AbstractEditorDialog` code is being removed (list in status.md).
Don't use it for new code.
