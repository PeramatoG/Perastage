# Table identity and safety audit

Audited Perastage 1.7.55 on `main` at `a9669a3d`. The scope covers Fixtures, Trusses, Supports, Scene Objects and Layers, plus the Summary, Rigging, Dictionary and shared export entry points. The application uses wxWidgets 3.2.8 in its pinned package configuration.

## Confirmed defects and exposure

| Area | Finding | Correction |
| --- | --- | --- |
| Column events | wxWidgets normally provides the model field through the associated column. Cocoa mouse activation can send a control position with no associated column. Keyboard activation and row-only change events may lack a column. | Resolve the associated column and verify its owner. Use the verified Cocoa mouse-activation fallback. Field-specific actions drop ambiguous events. Numeric field classification names each field explicitly, so adding a model field between coordinates or rotations does not change which editor handles it. |
| Headers and export | Print and CSV paired a control-position header with a model-row field. Unit relabeling also walked control positions as model indices. The mismatch becomes visible when display and model order differ. | Resolve headings by model column. Use an export descriptor carrying the heading and its model index. Obtain available headings from the model schema, including fields hidden in the control. |
| Rows | Four panels used their own UUID or metadata bookkeeping, and several inverse lookups scanned row vectors. Positional drag ranges could select different items from the displayed range in sorted tables. | Share the bidirectional identity index across the five primary panels. Restore through UUID, batch native selection and resolve a sorted drag range once per gesture. |
| Edits | A full writeback could read rounded translation, rotation, load or dimensions from unrelated cells. Unchecked rotations could become zero. Some edits carried model row numbers across a modal loop. | Pass the edited field to the edit services. Preserve unchanged values and original matrix bases for translations. Validate numeric input and revalidate table generation after modal loops. |
| Diagnostics | Fixture patch coloring and some tooltip and dictionary lookups used unlabelled column ordinals. | Use named model fields for the applicable diagnostics and handlers. |
| Preferences | Export column choices were stored as labels or short historical defaults. Language and unit changes could silently lose matches. | Resolve recognized historical labels and defaults to stable semantic IDs, then save those IDs when the user accepts a choice. |

The backend behavior was inspected in wxWidgets `v3.2.8`, including `src/common/datavcmn.cpp`, `src/generic/datavgen.cpp`, `src/gtk/dataview.cpp` and `src/osx/cocoa/dataview.mm`. [wxWidgets 3.2.8 source](https://github.com/wxWidgets/wxWidgets/tree/v3.2.8)

## Contracts

A control position is for native presentation operations such as removing the first control column. Any cell access, event interpretation, formatting or sort policy uses a model column index obtained through a table-specific field or an owned native column. Persistent preferences use semantic IDs. Additions or edits to the model column enum must update named headers, sort policies and export descriptors together. Reordering display columns needs only control changes.

Native `wxDataViewItem` handles belong to the current model generation. Sorting preserves the underlying list-store model row and native item. Deleting rows changes subsequent model row numbers and invalidates removed handles. Reset can recycle native item IDs. The panel generates monotonic GUI item data, separate from scene identity, and resolves it to the MVR UUID. Deferred work across reset must carry UUIDs or a captured and revalidated generation. Native inputs should be validated before reading item data.

Panels own the index. Delete paths invalidate positional lookup before removing rows and rebuild their derived caches before allowing selection events to propagate. Reload clears the index before assigning new keys. An attempted duplicate UUID leaves existing metadata and both directions of the mapping intact. UUID order is preserved where the caller records selection chronology. Resource paths and support load state remain associated with stable keys. Model row vectors remain for adapting older edit services and are rebuilt from stable keys only after structural changes.

## Editing and export

Single-field paths keep other properties in the authoritative scene. Related fields still travel together where required, including paired DMX address cells, resource replacement and shared type dimensions. Multi-field specialized editors keep their existing transaction services and undo boundaries. Matrix edits use the existing world-transform apply path, so group-local transforms continue to be reconciled by the scene services. Full-row compatibility calls still exist for editor workflows that stage multiple columns.

Interactive Hang Position choices come from the active scene and resolve UUID-backed names where available. Names shared by several standard definitions are excluded from the legacy name-only rename and delete choices. Existing position UUIDs are retained. The legacy label-based propagation and rigging load groups still require a dedicated UUID-aware domain edit. Layer editing remains on the existing layer identity service.

Print and CSV use the model index from the same descriptor as the displayed title. Unknown or ambiguous legacy entries are ignored. Recognized entries are retained in selection order and deduplicated. When no entries resolve, the existing selection dialog defaults apply. Aliases cover historical short keys and translations shipped in the audited catalogs, including titles with historical metric or imperial suffixes. Preferences remain untouched until a choice is accepted, and resolving a stable ID is independent of language. Custom labels from older third-party catalogs can require reselection.

## Verification and performance

The lookup test compares the previous linear model-row search with the indexed path for 1,000 deterministic requests. Selection pruning and targeted metadata updates use the same requests. The following measurements are a single Linux Debug run in microseconds, excluding setup and GUI rendering. CI validates results and selection order without timing thresholds.

| Rows | Linear comparisons | Linear lookup | Indexed lookup | Selection pruning | Metadata updates |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 100 | 50,500 | 1,159 | 201 | 221 | 420 |
| 1,000 | 500,500 | 10,824 | 284 | 540 | 466 |
| 10,000 | 4,851,500 | 109,111 | 537 | 526 | 448 |

Run `stable_dataview_identity_index_test --benchmark` from the Debug build. The timings describe only identity operations. wxWidgets' internal lookup can still become linear after deletion or insertion in a list model. Sorting a drag range requires one model sort after the pointer begins moving, and native drawing, reindexing and large selection presentation remain separate costs.

`StableDataViewIdentityIndex` covers duplicate rejection, cache rebuilding, metadata and ordered restoration at the three workload sizes. `TableIdentitySafety` covers rearranged and hidden columns, invalid event associations, sorted selection and stale deletes, legacy preference migration and preservation of unrelated matrix components. The existing edit-service, sort, unit, layer and MVR suites provide additional coverage.

The focused Linux Debug run under Xvfb passed all ten tests, including TableIdentitySafety, StableDataViewIdentityIndex, ColorfulDataViewStoreBounds, TrussTableEditService, HoistTableEditService, FixtureTableParser, LayerVisibilityState, UiUnitUtilsRoundTrip, ProjectPreservedFieldsRoundtrip and ProjectStructuredMvrRoundtrip. The named-column, module-boundary, configuration-access, source-size and repository-hygiene checks also passed. The pull request runs the existing Debug CI matrix for Linux, Windows and macOS.

## Follow-up

A future table schema can make field descriptors the common source for control creation, presentation settings and export. Move the remaining multi-field compatibility writebacks to typed changes as each editor is migrated. Hanging Position assignment, legacy names used by rigging and shared ownership propagation require dedicated UUID-based domain work. Validate native keyboard and context activation, modeless reloads, selection capture and sorting on Windows and macOS with the platform builds. User-configurable presentation and changes to interchange schemas are outside this PR.
