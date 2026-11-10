## Project Overview

**Opa** is an early-stage genealogy desktop application written in C++23 using Qt 6 and KDE Frameworks 6.
It uses SQLite for storage.

Development dependencies are managed via the included Nix flake (`flake.nix`). 
Run `nix develop` for a reproducible shell with all dependencies.

Code formatting uses `.clang-format` (LLVM style). Static analysis config is in `.clang-tidy`.

## Code

Opa must use modern Qt and C++ features.
For example, avoid raw pointers and use smart pointers instead.
Prefer C++20 features like `std::optional` and `std::variant`.
Use Qt's modern signal-slot syntax with lambdas and `auto` for type inference.

Do not use Hungarian notation.
Do not put comments on closing braces, like classes or namespaces.

If multiple strings are used in a file, use the shorthand Qt string literals: `u"string"_s`.

Opa must use built-in functionality of KDE where possible and integrate with KDE Frameworks.

## Architecture

Read `ai/status.md` first: current focus, next steps and open migrations. Update it at the end of a session.
Read `ai/architecture.md` before making changes. It is the authoritative source for patterns.
Read `ai/ui_design.md` before designing or changing dialogs, forms and other UI. The long-term UI direction is in
`ai/ui_plan.md`.
### Layer Stack

```
View Layer         (Qt Widgets, Dialogs, Docks — shell in src/app/, everything else in src/ui/<domain>/)
     ↓
Model/ViewModel    (ObjectTableModel<T>, ObjectTreeModel<T> — src/model/; view-specific models next to their view)
     ↓
Repository Layer   (SQL execution, returns typed entities — src/database/*/  e.g. PersonRepository)
     ↓
Database Layer     (SQLite via QSqlQuery — src/database/)
```

### Key Patterns

**Entities** — Plain C++ structs (no `QObject`) with `static T fromSql(const QSqlQuery&)` factory. Stored in `QList<T>` or `std::vector<T>`. Defined in `*_entities.h` per domain.

**Repositories** — All SQL lives here. Inherit `BaseRepository` (`src/database/base_repository.h`). Use `fetchAll<T>()` / `fetchOne<T>()` helpers. Never return `QAbstractItemModel`. Emit `DataEventBroker` notifications on write.

**ObjectTableModel<T> / ObjectTreeModel<T>** (`src/model/`) — Generic read-only models for all entities, as a list or a tree. Columns defined with extractor lambdas or member pointers; load with `loadAndWatch<Schema::Table...>(loader)` after defining the columns. In views, get the entity behind a row with `itemAt()` (or the group with `groupAt()`), not from hidden ID columns. Do not write custom `QAbstractItemModel` subclasses.

**DataEventBroker** (`src/database/data_event_broker.h`) — Singleton signal bus. Repositories call `notifyChanged<Schema::Table>(id)` after INSERT/UPDATE. Models usually listen through `loadAndWatch` (shorthand for the same thing); otherwise connect with `connectToTable<Schema::Table>(this, [this]{ reload(); })`.

**QueryHelper** (`src/database/query_helper.h`) — Dynamic SQL builder for WHERE/ORDER BY/LIMIT. Use for filterable/sortable lists. Use raw SQL with CTEs for complex queries.

### Editing Approaches (CQRS)

Models are **read-only**. All writes go through repositories.

- **Form-based (preferred)**: Dialog keeps the entity as a draft → copies the widgets into it on OK → calls `repository.insert(entity)` or `update(entity)`. Owned links stay pending until then. Details in `ai/architecture.md`.
- **Inline**: `ObjectTableModel` setter lambda → calls repository → broker notifies refresh.

Never write SQL in UI code. Never modify the DB from a model directly.

## Database Schema

SQLite.
Schema defined in `src/database/schema.sql`. Initialized via `seed.sql`.
Read `ai/database_design.md` for database design guidelines, including nullability rules and migration conventions.

Logging categories: `opa` (general), `opa.sql` (SQL queries).
