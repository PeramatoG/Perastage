# Contextual Object Properties

Development base is Perastage 1.7.67 at `df8c8f5e9066ffa9991c5f8d3960ec39fa7ad467`. It includes PR6C and its passing Windows, macOS and Linux Debug checks. No file format or transport change is required.

## Ownership and editing scope

`core/properties/object_properties` projects the common registry fields from the authoritative typed selection. It uses `ReadProperty`, the existing patch/address parser, Position index, shared Support table ordering and an injected footprint lookup. `scene_properties_provider` formats those results for wxWidgets. `mainwindow_scene_properties` captures the edit context and submits to the existing mutation owners. `gui::properties::Panel` renders the new sheet using stable row keys, generation-checked handlers and explicit UUID choices. The Layout inspector uses its existing API. Another provider can build a sheet and submit through its own typed commit service.

| Properties | Applicability and source | Edit boundary |
| --- | --- | --- |
| `object.name`, UUID | Authored name and typed UUID for Fixture, Truss, Support, SceneObject, modeled FocusPoint and Group | Names for physical kinds through `ApplyPropertyEdits`, including atomic batches. UUID and Group name are copyable. |
| `fixture.id`, `support.id`, `object.unit_number` | Fixture integer, computed Support table ordinal, and authored unit number for applicable types. Unit number retains absence versus imported zero. | Fixture ID and Unit Number can be authored for one object. Support ID is computed and read only. Explicit zero and an absent Unit Number remain distinct. |
| `layer.reference`, `group.reference` | Authored references for modeled scene nodes | The Layer picker moves one physical object at a time, preserves its world transform and confirms detachment from a parent group. Parent Group is read only. |
| `class.reference`, `position.reference` | Authored Class for modeled entities. Authored or explicitly resolved legacy Position for Fixtures, Trusses and Supports. | Class and Position picker calls existing access-aware organization assignment for exact physical nodes, including compatible batches and explicit unassignment. Groups remain inspectable. |
| `transform.position.*`, `transform.rotation.*` | World coordinates in mm, converted to user units. Roll/Pitch/Yaw in degrees from the shared right-handed Z-up orientation. | Exact translation for physical nodes, including batches. One absolute rotation component per edit, using the affine-preserving orientation helper. Group transforms are read only. |
| DMX and resources | Fixture primary universe/channel, mode, GDTF spec and cached footprint. Support mode, GDTF and stored addresses by break. Model references for Truss and SceneObject. | A single editable Fixture supports inline primary-address and mode edits independent of table visibility. The channel count and remaining resource fields are read only. Mode choices use prepared metadata when available and read the GDTF description on a cache miss. Resource replacements keep their existing propagation checks and owners. Uncached footprints report unavailable. Patch validation errors exposed here come from stored address validation. Full overlap visualization remains in DMX Patch. |
| Identity, Physical and Rigging | Fixture type/category, planning power and weight. Truss manufacturer/model, dimensions, weight and stored load. Support function, motor/preset, weight, chain length, capacity, load and relevant source indicators. | Fixture power and weight edits apply to all fixtures of the same type after confirmation. The snapshot uses stored values and does not trigger a rigging calculation. Weight edits offer the existing hoist load recalculation. |
| Appearance | Authored Fixture MVR filter color and distinct project/presentation fixture type color | The type color applies to matching fixture type and mode after confirmation. The MVR color filter is an instance edit. Shared edits validate every affected fixture before publishing. |

The controller checks project epoch, render, access and selection revisions and display units before publication. The inline fixture controls recheck their context after settling any active transform preview. The controller rejects stale drafts and validates the whole selected batch against the current access index. Hidden unlocked nodes remain explicitly editable under project policy. For related Group and child selections the inspector keeps exact identities and disables shared edits, avoiding duplicate or implicitly promoted transforms. Existing history and publication services remain the source of Undo/Redo.

The initial PR6C regression exercised a truss with X at 4,800 mm, then moved its preview to 6,300 mm before editing Y. The existing typed editor used a copy of the provisional matrix after the history callback cancelled the drag. The writer now stages only named coordinate components and reads the remaining matrix after preview settlement. Table-relative coordinates settle the preview before parsing the authored baseline. Fixture patch publication also settles a preview and writes only the patch fields. The existing MVR truss round-trip target checks world, local and Undo/Redo behavior.

## Workspace and performance

The pane uses the stable `ObjectProperties` AUI identity and starts hidden, including when restoring an older perspective. The two scene workspaces share one personal visibility, floating/docking and collapsed-section preference. Layout and Inspector workspaces hide the pane. Native project persistence preserves the current user's preferences and strips the pane from archived perspectives. No additional MVR metadata is written.

Projection runs when the visible pane's relevant revisions or units change. The controller preserves the semantic selection order. The shared renderer updates compatible controls in place and preserves unrelated drafts. Changed selection and incompatible row structures rebuild the sheet with new handlers. Footprint reads consult the existing metadata cache and perform at most one lookup per distinct resource and mode per projection. They do not extract assets. The neutral benchmark includes mixed values and locked targets at 100, 1,000 and 10,000 fixtures and checks exact provider invocation counts. It excludes the access-index build, GUI layout and resource I/O.

One Linux Debug run (`-O0 -g0`) measured 2.44 ms, 25.34 ms and 283.31 ms
for 100, 1,000 and 10,000 fixtures. The measured provider invocation counts
were 100, 1,000 and 10,000. Timing is informational and does not gate CI. The
largest selection remains a noticeable operation in an unoptimized build.


## Verification

- `SceneObjectProperties` covers exact selection, shared values, duplicate references, provider availability, real name, coordinate and rotation edits and access rejection. `ScenePropertySchema` covers the registry and table adapter contract.
- `ProjectSceneAccess` covers personal settings across reset, save and reopen. `MvrTrussRoundtripStructure` covers the rollback regression and an existing real project mutation host.
- `LayoutExportInput` exercises the shared wxWidgets renderer with layout text, integer precision, duplicate option labels, stale generations and in-place updates. The production viewport smoke also includes an Object Properties workflow. The focused Linux Debug checks passed, including the shared widget test through GTK/Xvfb. The full viewport smoke was compiled and still needs an application-level run.

For native smoke, open a project with a nested group and duplicate Class and Position names. Open Object Properties from View, change selection from a table and from both viewports, and try edits with a hidden table. Check Unlock and Undo/Redo, world coordinate units, float and narrow the pane, and reopen the saved project after closing the pane. Use mixed protected/unprotected selections and change selection with a pending inline fixture address draft. Switch through Layout and Inspector and confirm that their existing panels retain their behavior. The full viewport smoke requires an application build.
