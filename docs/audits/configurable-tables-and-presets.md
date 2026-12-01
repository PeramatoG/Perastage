# Configurable tables and presentation presets

PR4 builds on [the table schema](property-table-schema-foundation.md).
Fixtures, Trusses, Supports, Objects and the main Layers pane share one
editor and native presentation controller. The Data Views notebook and
AUI pane identities remain the same. A contextual Layers panel opts out.

## Ownership and persistence

- `core/tables/table_presentation_settings.*` owns the column-value records
  and preset operations. `table_presets.cpp` uses each schema's semantic
  column IDs. The editor discovers registered tables and column labels
  directly and uses core property categories for search.
- `table_presentation_json.cpp` owns version 1 of
  `ui_table_presentation_v1` in the user's `user_config.json`. Its
  `tables` object keys are stable schema keys. Each record has
  `activePreset`, `working` and `customPresets`. A column record contains
  `id`, `visible` and optionally `width` in device-independent pixels.
  A saved profile contains a stable `user:…` ID, its Unicode name and
  the complete ordered column list. Native model indices are runtime
  bindings supplied by the schema.
- The preference adapter stages edits, merges changes to independent
  tables and detects competing edits to the same table. Save failure
  restores the previous table preference and keeps the editor open.
  User preference files replace atomically after serialization succeeds.
  The project configuration reader and writer retain the user's value
  independently and exclude it from project archives. Reset preserves it.
  The preference key bypasses project revision and scene notifications.
- Each panel has one compact selector and gear. The full Preferences page
  and the focused gear dialog use the same staged editor. A successful
  commit refreshes only changed native presentations. Export continues to
  consume full model titles and rows along with its own preference keys.

## Working and factory layouts

Default uses the schema's order, visibility and widths. All always enables
every column. Compact profiles specify the order of the visible fields and
append all remaining fields hidden. Fixtures provide Essential, Patch,
Geometry, Organization and Technical. Trusses and Supports provide
Essential, Geometry, Organization and Technical / Rigging. Objects
provide Essential, Geometry and Organization. Layers provide Essential.

The working layout persists outside the named profile slots. Changing a
named layout displays Custom until a new snapshot is saved or the named
profile is explicitly updated. Switching replaces the working layout.
Deleting the active profile keeps its arrangement as Custom. Resetting
applies Default and keeps named profiles. The initial creation limit is
five profiles per table. Previously stored profiles above this limit
remain manageable. Unicode comparison folds case and normalization and
the editor checks built-in names in the active locale. User profiles
remain visibly identified after a language change.

PR3's resolver still repairs duplicate, unknown, missing, invalid-width
and all-hidden column preferences. Layers always display their name.
Known columns newly added to a compact custom snapshot append hidden.
Full layouts add them with the schema default. All and factory compact
profiles also derive the correct value from their current semantics.
Unknown tables and unknown column records in supported documents are
preserved where the format can still be interpreted. Unsupported versions
and oversized documents display defaults with table editing disabled.
Broken JSON leaves the stored value in place until the user deliberately
saves usable settings.

## Native controls

The adapter registers every backing field at initial construction.
Widths and visibility update in place. Reordering rebuilds only the
native control columns when required. It retains the backing model, item
handles, stable row keys, sort key, direction and selection. Programmatic
changes block selection and sort notifications. The Layers fitter looks
up the current native columns and applies its automatic sizes to fields
with default widths.

The wxWidgets generic header emits completed resize and reorder events.
Cocoa also emits completed column reorder events. The toolbar saves these
changes after a short debounce. The wxWidgets GTK backend uses explicit width
and order controls, and Cocoa uses the explicit width editor. The quick
Save as Preset action on backends without a completed resize event
backends can capture visible widths on scene tables, excluding the
automatically stretched final visible column. Layers also retain their
automatic sizing until a width is entered in the editor.

## Extension

Register the schema and field binding in `table_schema.cpp` and install the
shared controls when constructing its main table. Default and All appear
automatically. To add a compact profile, declare a stable ID and a
`TableLabel` key in `table_presets.cpp` along with the ordered visible
column IDs. For example, an Essential profile can list an existing
`object.name` field followed by a table's identifier. Presentation
changes neither create nor reorder scene entities.

## Verification

The neutral settings suite covers preset membership, normalization,
Unicode names, the creation limit, round trips, schema evolution and
unknown data. Native tests exercise the shared Preferences and quick
controls, Apply, Cancel, save-failure rollback and table isolation.
The presentation test compares backing row and field storage before and
after repeated changes at 100, 1,000 and 10,000 rows. One Linux Debug GTK
sample took 7.3, 5.4 and 7.9 ms, respectively, for the Fixtures native column
transition. This measures the synchronous adapter, including native sort
restoration. It excludes repaint and row setup. The PSTG round-trip
test inspects the archive and opens a project with an injected preference
value. The native application smoke also reloads the personal settings on
a second launch, switches live tables, and edits the original model columns.
Run it under Xvfb with `tests/run_viewport_regression_smoke.py`. Runtime timings
are informational and have no hardware threshold.
