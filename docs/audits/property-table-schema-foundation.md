# Property and table schema foundation

The implementation starts from Perastage 1.7.58 with the
[table identity](table-identity-and-safety-audit.md) and
[Support terminology](support-terminology-consolidation.md) changes integrated.
The Trusses table contains 17 model columns at that baseline.

## Ownership

| API | Responsibility |
| --- | --- |
| `perastage::query::FindProperty` and `ReadProperty` | Property semantics, applicability, origin, type, dimension and authored values |
| `perastage::query::ProjectRow` | Borrowed projection of the authoritative name and world transform for an already resolved row |
| `perastage::query::ApplyPropertyEdits` | Preflight and application of a bounded atomic edit batch |
| `perastage::tables::Registry`, `FindSchema`, `FindColumn` | Stable table and column discovery |
| `perastage::tables::ResolvePresentation` | Pure resolution of order, visibility and optional widths |
| `gui::scene_tables` | wxWidgets labels, model columns, renderers, localized units and typed cell edit adapter |
| `TablePrinter` compatibility adapter | Historical print and CSV aliases and mapping from selected descriptors to stored cells |

The registry contains `fixtures` (21), `trusses` (17), `supports` (18),
`scene_objects` (9) and `layers` (3). Stable column IDs are unique within
each table. An explicit field binding supplies the wxDataView model index.
Native item keys, control order and translated labels are presentation data.
The existing UUID identity index and generation guards continue to own
native selection. Layer records use organization references. Group references
are distinct from a GroupObject's scene identity when used as an assignment.

A column references a property or a named provider. Fixture ID retains the
existing stored integer. Support ID is the existing display ordinal.
Layer and position columns display names, while the properties return UUID
references and their authoritative names. Duplicate names never collapse two
references. Unresolved legacy labels are returned separately from a resolved
reference. Layer visibility uses the existing layer/session service.
Table labels are extracted through `TableLabel` and translated by the wx layer.

## Coverage and mutation ownership

| Property family | Neutral read | Neutral write |
| --- | --- | --- |
| Name and world translation X/Y/Z | Authored name and millimeters for all four scene tables | Validated ordinary single and bulk edits |
| World roll, pitch and yaw | Degrees using the existing matrix convention | Existing transform editor |
| Fixture ID, fixture MVR color, GDTF mode and Support type/chain length | Stored typed values when applicable | Existing specialized paths |
| Layer, position and group references | UUID plus authoritative name, with legacy label reported separately | Existing assignment and hierarchy owners |
| Layer name and color | UUID-backed organization read | Existing layer editor |
| Resources, footprint, rendered colors, physical defaults, loads and Support ordinal | Descriptor identifies the field or provider | Existing providers and editors |

Non-finite numeric values, missing references, unsupported providers, unknown
properties, wrong kinds and inapplicable fields have explicit statuses. Zero
and empty authored text are valid values. The descriptor's `readSource`
identifies fields that need an existing provider independently of their edit
capabilities. The four table reloads share one
borrowed projection and localized formatter. This does not resolve assets
or allocate a scene snapshot. Existing render, GDTF and rigging providers still
supply specialized cells.

The GUI boundary converts display units into millimeters. Relative input
uses the stored world coordinate. An unchanged displayed number leaves the
stored precision intact. Native bounds, generation and UUID checks run
before the direct-edit batch is applied. The property service validates
types, ranges, duplicate targets and entity existence before invoking the
transaction owner. Truss, Support, Object and Fixture translation use the
existing `MutationTransaction` and `GuiProjectMutationHost`; fixture ordered
naming keeps the existing adapter and undo. Fixture and Truss changes use their
existing console messages for the affected UUIDs. The exact world transform
operation updates parent-local data while retaining unrelated axes and the
matrix basis. Existing geometry, rigging, summary and Layout publication paths
continue to run after committed changes.

Full-row writeback remains for existing operations that stage several fields.
Rotations, position and layer reassignment, patch, resource replacement,
type propagation and motor workflows remain with their current validation
owners. Export reads formatted cells for parity, with model bindings from
the schema. Disabling a column on screen has no effect on export eligibility.
Existing keys and historical aliases are unchanged, including the three
`hoist.*` aliases documented in PR2.

## PR4 handoff

Use `FindSchema` and `ResolvePresentation` with a sequence of
`ColumnPreference` values. The first duplicate wins. Unknown IDs are ignored.
Missing IDs append in default order with their default visibility and width.
Nonpositive widths use the schema default and positive settings clamp to
32–1200. An all-hidden arrangement falls back to the full default presentation.
Returned columns retain their explicit model index. The resolver does not
persist preferences. A native list store can continue registering model
columns before applying the returned control layout.

To add a column, bind the named model field in the schema and link its
property or provider. Implement row formatting only where an existing
projection or provider is insufficient. The compile-time completeness check
guards the model binding. Export automatically discovers eligible columns.
A future editor can call `ReadProperty` and the bounded edit API with stable
references. Secondary tables may adopt the same pattern with their own
schemas and providers.

## Verification

`ScenePropertySchema` covers binding completeness, presentation repair and
schema evolution, typed values, duplicate reference names, atomic validation,
world/local transforms and one borrowed projection per row at 100, 1,000
and 10,000 rows. `TableIdentitySafety` checks native column construction,
unit headings and compatibility of export with visually hidden or reordered
columns. The native viewport smoke exercises Name and translation in all four
scene tables, the Fixture and Truss console messages, Support undo and redo,
and the legacy export cancellation path. Timing output from the projection
test is informational and has no CI threshold. Linux native verification
and the GitHub Debug matrix are recorded in the pull request.

In five local Linux Debug runs, median core projection times were 5, 93
and 5,045 microseconds for 100, 1,000 and 10,000 rows. A background build
ran concurrently and the largest case varied substantially. The deterministic
check is the exact number of projections with the original transform references.
These timings exclude row setup, native formatting, sorting and drawing.
