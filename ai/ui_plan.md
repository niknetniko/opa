# Big UI plan

Where the UI is heading and what the core needs before it gets there. Not started; first the clean-up in
[status.md](status.md). Style rules are in [ui_design.md](ui_design.md).

Mockups of everything below: https://claude.ai/artifact/Ea8izEvzo2pzwiRbLCv1vU

## Direction

Keep the tabbed KDDockWidgets layout, but every view is a kind of tab, and any two can sit side by side:
Person, Tree, Family group, Place, Network, Research question, Source, later Record entry.

- A tab has a subject (a person, place, question) and a view on it.
- A sidebar opens a list or view quickly: people, families, events, places, sources, media, bookmarks, saved
  searches, open research questions. Started: `ListSidebar` (`app/list_sidebar.h`), a `KMultiTabBar` as in Kate, with
  people, families and sources. A button opens its list as a new tab or brings the open tab to the front; it is not a
  toggle and shows no state (highlighting the list you are in, as Dolphin's Places does, is possible later). Each
  button has the same action in the Go menu; View → Show Sidebar hides the strip. Not the KDDockWidgets side bar: that only holds docks that exist, and the
  buttons here must stay after a list is closed. Add a button when a list exists.
- Saved layouts and default layouts ("Research": question left, person right, tree below). Open tabs come back after
  a restart.

Navigation rules, to keep the number of tabs under control:

- In a tab about moving around (Person, Tree, Family group), clicking a relative moves that tab. Each tab has its own
  back/forward history and remembers the person it started from, with "Back to <person>".
- In a tab whose subject should stay put (Research, Place, Network), clicking a person opens them next to it.
- Single click opens a shared preview tab (italic) that the next click replaces. It becomes a normal tab when you
  edit in it or double-click. Ctrl+click or middle-click opens a new tab.
- The current person ties tabs together. Tree and Network tabs have "Follow current person".
- A trail and a relationship line show where you are relative to where the tab started.

Research questions: a question links to one or more people, families or places. A person tab has a Research tab
with that person's questions; a question involving several people opens as its own tab. Open questions show as a
marker on people in the tree, and a dock lists them as a to-do list.

Later, as purpose-built screens: record entry (source first, one record creates the event, links people and cites
the source; AI "Fill from text" fits here), duplicates and merge, places and time, network of associates.

## What the core is missing

### Relationships

Open question: relationships are derived from events (Birth with Father/Mother roles, Marriage with
Primary/Partner). That is clean in theory; we'll see how far it goes. Either way:

- There must be one definition. Now the family members query (`family_repository.cpp`) only uses Birth events with
  a `family_id`, while the ancestors query uses any event where the person is Primary. The ancestors query also
  groups by child, so with different parents on birth and baptism the result is undefined.
- One place in the code for parents, children, partners, siblings, ancestors and descendants (N generations), and
  the path between two people. Must survive loops in the data.
- Relationship naming ("husband of Jan's aunt"), translatable. Hard; needs its own tests.
- Cases to check against the derived model: unmarried couples, a family without events, the order of partners and
  children, adoptive and step-parents (roles exist), conflicting parents across events.
- `families` only has `id` and `note`; membership follows from events with that `family_id`. Revisit if the derived
  model breaks down.
- `format_id` has no family prefix yet.

### Dates

- Age and date difference in `GenealogicalDate`: "about 30", year-only dates, ranges. Needed for age columns, the
  tree and the timeline.

### Data the views assume

- Per participant in a record: age as stated, name as written, occupation, residence. Nowhere to store this now.
- Occupation and residence for a person: probably as event types (as Gramps and GEDCOM do).
- Research: questions (status, hypothesis, subjects), evidence (source, what it says, supports or conflicts),
  searches without results, next steps / to-dos (also without a question).

### Navigation infrastructure

- A record reference type ("person 12", "source 19") for links, IDs, navigation, bookmarks, research subjects and
  the command bar, plus parsing `P0012` back into a reference.
- A navigator: opens a reference in place, in the preview tab or in a new tab; holds each tab's history; signals the
  current person. Now "current" is just the focused person dock.
- Describable tabs (kind + subject + view state), so layouts can be saved. KDDockWidgets' `LayoutSaver` only restores
  the arrangement; a factory has to rebuild each tab from its description.
- All actions in a `KActionCollection`, so `KCommandBar` and shortcuts can find them. Tabs now create their own
  `QAction`s.
- Tab actions in the global menus, as Kate and Konsole do: each tab is a `KXMLGUIClient` with its own action
  collection (fixed action names) and a small `.rc` that merges into the main menus by name (`<Menu name="view">`).
  `MainWindow` calls `guiFactory()->addClient()` when a tab becomes active and `removeClient()` when it stops, so the
  tab's shortcuts only work while it is active, and the shortcut dialog and `KCommandBar` see them. Buttons inside the
  tab (such as the View menu on the person event tab) keep using the same `QAction`s, so checked state and shortcuts
  stay in sync. Needs an "active tab changed" hook from KDDockWidgets (the navigator, or a small hook first). Tabs in
  tabs (Events/Names inside the person tab): make the inner tabs the clients; `PersonDetailView` swaps them when the
  inner tab changes. Done for the person event tab (pattern in architecture.md), with a small hook on
  `isFocusedChanged`/`isCurrentTabChanged` of each person dock instead of the navigator. Edit menu done for Events and
  Names (below). Left: the other tabs.
- The tab's edit actions in the Edit menu (built for Events and Names; Relationships left): one block for the active tab, at a fixed place
  (`<DefineGroup>` in `opaui.rc`; Undo/Redo above it later, the global New Person…/New Source… below). Full names in
  the menu ("Add Event…", "Unlink Event"), short ones on the tab's buttons through `QAction::setIconText`; the same
  actions in a context menu on the rows. A tab with several lists (Relationships) shows the actions of all its lists
  at once, named after the list ("Add Parent…", "Add Partner…"), with a separator per list; not generic actions that
  follow the focus. Shortcuts later: maybe only for the main list of a tab, or per list
  view with `Qt::WidgetWithChildrenShortcut`.

### Search

- `QueryCriteria` filters on one column with text. "Go to" and the command bar need search across record types:
  name variants, IDs, years. SQLite FTS5 is a candidate.

### Editing safety

- No undo. Deleting a person is a TODO (`MainWindow::onDeleteCurrentPerson`). No merge of two people.
- Failed queries return empty results (see status.md), so with more views bugs look like missing data.

### Later

- Indexes: none in the schema. Not a problem now; add when large imports get slow.
- Views should load in a few queries, not one per box in the tree.
- Tree view: `family_tree_window` uses QtNodes, a node-graph editor library. Family tree layout is a different
  problem; compare with a custom `QGraphicsScene`.
- Places view: summary queries per place subtree and decade; map via Marble.
- Duplicate detection: name normalisation, including Dutch spelling variants.

## To research

- Edit, undo and redo with the database: command objects around repository calls (`QUndoStack`/`KUndoStack`)?
  Inverse operations, or snapshots of affected rows? How it combines with `executeInTransaction` and
  `DataEventBroker`, and with multi-step dialogs (pending lists).
- How far relationships derived from events go (cases above), and what a family is in that model.
- KDDockWidgets: `LayoutSaver` with a dock factory, preview tabs, restoring tabs after a restart.
- `KCommandBar` with a dynamic list (people as results, not only actions).
- Tree layout: an algorithm for an hourglass around a focus person (several partners, pedigree collapse); QtNodes or
  custom.
- Search: FTS5 with Qt's SQLite driver, and name variants.
- Where research data lives and how it links to citations.

## Approach

1. Clean up the codebase first: the items in status.md (`[[nodiscard]]` fixes, `ObjectTreeModel` replacing the
   proxies, `KViewStateMaintainer`, `QueryModel<T>`, removing the old pattern). Every new view reloads after
   changes, so this matters.
2. Research the open questions above, starting with undo/redo and the relationship model. Write the decisions down
   (`database_design.md`, `architecture.md`).
3. Core without UI: one relationship definition, age calculation, record reference and ID parsing. Lots of tests:
   loops, half-siblings, remarriage, missing parents. Move the existing queries onto it.
4. One complete slice before the full framework: a person tab with history and the preview tab, plus a tree tab that
   follows the current person. Build the navigator only as far as these need.
5. Generalise: describable tabs, saved and default layouts, the sidebar, the action collection and `KCommandBar`.
6. Further views by value: research (tab, dock, markers), family group, then places, network, record entry with
   merge, duplicate detection.

The smaller UI improvements (event editor dialog, person detail view) can happen at any point; they follow
[ui_design.md](ui_design.md) and don't depend on the plan.
