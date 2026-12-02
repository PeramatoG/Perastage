# Scene Navigator

Audit base: `696e1d875dc02023f099ba7ac5f5e87f487ac5a3` (1.7.60), after the table identity, Support terminology, property schema and configurable-table changes.

## Standards and ownership

The official MVR 1.6 schema and the repository's pinned XSD define Class and Position in scene-level AUXData. Classing is an optional direct Class reference on Fixture, Truss, Support, SceneObject, FocusPoint, GroupObject, VideoScreen and Projector. Fixture, Truss and Support own the optional Position reference. GroupObject uses a standard child list and parent-local matrix. Layer ownership, class membership, group parentage and the logical Position reference use separate fields and operations. [MVR specification](https://github.com/mvrdevelopment/spec/blob/main/mvr-spec.md) · [MVR 1.6 file format definition](https://gdtf-development.com/help/developers/mvr_1_6/file-format-definition/index.html) · [Upstream XSD](https://github.com/mvrdevelopment/tools/blob/main/mvr.xsd) · [Pinned MVR 1.6 XSD](../../resources/standards/mvr/1.6/mvr.xsd)

`core/organization` projects definition identities and direct membership from the active scene. It keeps unused and duplicate definitions and separates synthetic rows, missing references and label-only position entries. Mutations validate typed targets before a history snapshot. Assignment uses editable node UUIDs, including modeled FocusPoints and GroupObjects for Class. Retained source-only Classing and Position references are counted and block deletion. Known source-only content remains in MVR source structures. Publication takes edited Classing and Position values from the modeled node. Retained evidence and existing validation remain in force.

The grouping wrapper validates parent links, single ownership, affected subtrees and layer compatibility before using existing grouping and transform helpers. Exact ungrouping targets the chosen GroupObject and promotes its contents to that group's parent. Removing selected members moves them to the layer root. Unsupported retained descendants block affected structural edits. Scene selection uses typed node IDs, including selected groups. The group tree keeps authored child order and uses its own native expansion rather than flat-table presets.

## Presentation and refresh

The single main LayerPanel is a child of the notebook. The AUI pane keeps its `LayerPanel` identity, original position and menu command ID. The caption of restored perspectives uses the current locale. Search and expansion are session state. The tab choice and two new table presentations are local user settings.

The new flat schemas are `classes` and `positions`, with Name, Members and an optional UUID. Required columns are schema metadata. Class and Parent Group are appended to physical Data View models and appear under Organization and All. Existing column IDs, compact layouts and saved print/CSV lists carry forward. Advanced fields can be selected explicitly for export. The tree has no flat-table presets.

Scene notifications coalesce into one queued refresh while the pane is visible. The class/position projection visits each modeled object and retained source node once, then orders results deterministically. Search filters cached projections. The selected tab owns the native row rebuild. Scene replacement clears selection, filters and expansion through the project epoch. Selection alone neither rebuilds the scene nor changes project metadata.

## Rigging compatibility

The weight engine and distribution prompt use typed Position keys for resolved UUIDs, legacy labels and the unassigned bucket. Duplicate display labels never identify load groups. Missing explicit references and ambiguous label-only data block affected automatic totals. Legacy extra weights resolve by name only where unique. A position rename pins a unique legacy extra weight to the UUID in the same history operation. The existing project config key accepts a backward-compatible optional `target` per record. Undo/Redo restores the extra-weight payload alongside scene and selection. Ambiguous records remain available in Rigging's explicit resolution dialog. Manual loads and numeric algorithms retain their existing policy.

MVR publication preserves unused UUID definitions and authored names. Legacy links can resolve by name only if there is exactly one matching definition. Ambiguous label-only links block publication with a diagnostic until their owner is assigned explicitly. This also protects legacy evidence when saving a project archive. Position definitions are modeled as a string name in this release, so an absent and explicitly empty Position name share the unnamed display. Classes preserve the optional name independently.

## Verification

Run the standard Debug build and the focused CTest suites for organization, schema, presets, scene query/grouping, layer identity/visibility, MVR class and source structure, archive round trips and hoist weight distribution. `SceneOrganization` prints projection timing samples for 100, 1,000 and 10,000 fixtures. These timings describe the query only and do not gate CI. `MvrClassIntegrity` exercises deliberate unassignment after import and checks the published standard portion against the pinned XSD. It separately checks the baseline provider-extension validation difference on the unmodified output.

Local Linux Debug results during development: the organization domain and prior numeric hoist tests passed, as did eight architecture/source tests, strict gettext checks and generated manual verification. One unoptimized domain run measured 0.35 ms for 100 fixtures, 3.64 ms for 1,000 and 44.78 ms for 10,000 while a Debug build was running. These are individual timings on the development machine. Native UI costs and other platforms are reported separately in the pull request.

The Linux checks exercised the production wxWidgets build under Xvfb. All four navigator tabs opened. Creating a class through Actions and saving the PSTG produced the new Class definition alongside the original nested groups and FocusPoints. The native table checks verified default advanced-column visibility, presentation transitions and stable row identities. The class integration and independent archive tests passed with the new ambiguous-position rejection, explicit class removal and PSTG extra-weight Undo/Redo coverage.

Focused commands, with a Debug build directory named `build`:

```sh
ctest --test-dir build --output-on-failure -R 'SceneOrganization|SceneGroupingPreservesTransforms|MvrClassIntegrity|MvrClassIndependent|HoistWeightDistribution'
xvfb-run -a ctest --test-dir build --output-on-failure -R 'TableIdentitySafety|ScenePropertySchema|TablePresentationSettings|SupportTableEditService|TrussTableEditService'
cmake --build build --target perastage_check_translations
node tools/docs/build_static_docs.cjs --check
```

For native testing, open a PSTG with nested groups and duplicate position names. In both 2D and 3D, hide and restore Scene Navigator from View, float and narrow it, and switch between the four tabs. Check Layers visibility and the active layer, change the class/position table preset, search for a nested member and check its ancestors. Assign via the navigation pane and a sorted Data View, confirm selection highlighting and Undo/Redo, then close and reopen the project. Verify that class/group labels are presented under Organization, table visibility does not change print defaults, and an ambiguous legacy extra weight stays present until explicitly resolved. Include an existing saved AUI perspective and repeat on Windows, Linux and macOS where available.

PR6 owns generalized visibility, filtering and inherited locking. Source-only entities still require a dedicated editor to change their assignments. Group actions explicitly reject changes across layers.
