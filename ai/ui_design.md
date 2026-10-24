# UI design

Opa is a traditional desktop application. Follow the [KDE Human Interface Guidelines](https://develop.kde.org/hig/)
with Qt Widgets and let the platform style (Breeze on KDE) draw everything. No web-style UI: no cards, custom colours,
hardcoded fonts or flat custom-painted buttons.

Reference mockups (event editor dialog, person view, the views in [ui_plan.md](ui_plan.md)):
https://claude.ai/artifact/Ea8izEvzo2pzwiRbLCv1vU

## Identifiers

Show the formatted ID (`P0012`, `E0042`, `S0019`, via `format_id`) wherever a record is shown: next to names in
titles and headers ("Jan Peeters [P0012]"), as a column in lists, and next to linked people. Users rely on IDs to tell
records apart, for example two people with the same name. Don't hide them to save space; show them in a smaller or
grey style if needed.

## Dialogs

- Buttons come from `QDialogButtonBox`: OK and Cancel on the right, Help on the left when there is help.
- The window title names what is edited, in words plus its ID: "Edit Birth of Jan Peeters [E0042]", not just
  "E0042 bewerken".
- A button that opens another dialog ends in an ellipsis: "Add…", "Cite source…".
- Split a dialog into tabs (`QTabWidget`) when it has more than one kind of content. Put the item count in the tab
  label: "Sources (2)". With more than about five pages, use `KPageDialog` in list mode instead.

## Forms

- Use `QFormLayout`. Labels are right-aligned and end with a colon: "Date:".
- Avoid group boxes. Separate related fields with a separator line or spacing.
- Optional fields get placeholder text with an example: "Optional, e.g. "Baptism in Sint-Baafs"".
- Fields with parsed input, such as dates, show how the input was read in a small hint line under the field.
- Prefer editing in place over a button that opens a second dialog. For rich text, use `KRichTextWidget` with its
  formatting actions; a button for a larger editor is fine as an extra.

## Feedback

- Warnings about the data (impossible dates, conflicts) go in a `KMessageWidget` at the top of the dialog. They do
  not block saving.
- Use `QMessageBox` only when an action failed or needs confirmation.

## Lists

- `QTreeView`/`QTableView` with alternating row colours and a header.
- Actions for a list go in a column of buttons to its right: Add…, Change, Remove, Go to…. Disable buttons that do not
  apply to the selection instead of hiding them.
- Explain non-obvious rules in a short grey line under the list, for example why an item cannot be removed.

## AI extraction

Dialogs can be filled from pasted free text through `AiService` (`src/ai/ai_service.h`). Mockups: the "Fill from
text" row in the canvas linked above.

- A "Fill from Text…" button at the bottom left of the dialog, next to Help, opens a small dialog to paste the text.
  Not a box inside one tab: one paste can fill several tabs.
- The paste dialog says which provider the text is sent to.
- Empty fields are filled and marked with the `tools-wizard` icon. Fields the user already filled are not
  overwritten: show a suggestion line under them with Use and Dismiss. Tabs with suggestions show the same icon.
- A `KMessageWidget` at the top summarises what was filled, with actions to show the pasted text and undo.
- Nothing is saved, linked or created until OK. Extracted lists (people, sources) go in pending lists.
- The model only reads the text. Opa matches the result to existing people, places and sources itself, through the
  repositories; the tree is never sent to the provider. Extracted people get a choice per row: an existing person,
  create a new person or don't add.
- Limit fixed values (types, roles) to the known values in the JSON schema. Parse dates with `GenealogicalDate`; if
  that fails, show the text as a suggestion instead of filling the field.

## KDE widgets first

Use the KDE widget when one exists: `KMessageWidget`, `KPageDialog`, `KRichTextWidget`, `KComboBox`,
`KCollapsibleGroupBox`, `KStandardGuiItem` for button texts. Icons come from the theme with `QIcon::fromTheme`.
