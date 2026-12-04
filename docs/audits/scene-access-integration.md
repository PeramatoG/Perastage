# Scene access integration

Baseline reviewed on `main` at `a1b67a7db66aacaacc49615f40393f5517b2c499`. See the [PR6 checkpoint audit](scene-visibility-and-locking.md) for the existing policy and persistence contracts.

| Entry points | Owner and inputs at baseline | Target expansion and commit boundary at baseline |
| --- | --- | --- |
| Layers, Classes, Positions, Groups | LayerPanel uses project scope flags. DefinitionTab and GroupTab only expose whole-scene visibility. | Definition and hierarchy services call GUI publication immediately before a domain mutation. Only Layers has explicit checks for definition edits. |
| Interactive scene drawing and bounds | VisibilitySystem, BoundsCacheSystem and controller resource priority use layer and fixture-type filters. Both viewports use the controller. | Camera and sorted-list caches have no inherited visibility input. |
| Selection and overlays | SelectionSystem, Viewer2D support hit tests, label rendering and the hoist symbol renderer each use legacy filters. Magnet queries Index before evaluating connectors. | Gesture target expansion is shared with scene grouping. Initial drag checks do not prove final commit protection. |
| Layout document preview and output | Layout viewport state and label selection supply authored layer and type filters. | Rendering and paper edits have their own document context. |
| Typed table edits and ordered names | Scene table properties adapter checks access. Fixture ordered naming directly calls the neutral property service. | Neutral service resolves changed targets and calls a snapshot callback. No policy is mandatory at that boundary. |
| Specialized fixture, truss, support and object edits | Table edit services, fixture patch and replacement own full-row, resource and propagation updates. | Some actions affect additional rows or resources. Typed coordinate/name checks do not cover these writers. |
| Delete, cut, paste, conversions and insertion | MainWindow, Data Views, clipboard placement and primitive/model editors publish their own scene changes. | Resolve source, destination and implicit membership before snapshots and revalidate after dialogs or provisional placement. |
| Command and transport mutations | GUI project mutation host checks target plans for immediate and batch transforms. Standalone commands have separate mutation hosts. | Command scene tools, live merge routes and OSC/MCP routing need individual checks for effective targets and publication. |
| Rigging | Support table and Position load services own stored load calculations. | Recalculation can write to supports outside the initiating selection. Read-only totals continue to use complete scene data. |
| Persistence | ConfigManager and HistoryManager own snapshots and preserve opaque metadata. | Recovery, history restore and canonical exports are separate from editing. |

## Implemented and verified boundaries

| Path | Integration and verification |
| --- | --- |
| `LayerPanel`, `DefinitionTab`, `GroupTab`, `ConfigManager::SetSceneAccess` | Existing Layers controls and stable Class/Position model columns share the Boolean renderer. Groups expose eye and padlock buttons beside the selected group details and show effective reasons there. The native table regression rasterizes the Class and Position icons from the production definition model and checks that synthetic rows have no access cells. All tabs call the same dimension and whole-scene operations. Project tests cover access-only revisions, selection pruning, Undo/Redo, save/reopen and independent visibility and locks. |
| `VisibilitySystem`, `SelectionSystem`, `id_pick_pass`, 2D support hit tests, fixture/support labels, hoist symbols | Main viewport controllers receive an immutable typed exclusion snapshot derived from `Index`. The render candidate and selection caches retain the snapshot identity. Lock-only changes reuse an identical visibility snapshot. Existing fixture-type filters remain an independent input. Layout controllers retain their authored filters. The policy tests cover the projection and persistence; live GL parity, PDF/SVG parity and hover transitions still need native verification. |
| `ApplyPropertyEdits`, scene data views, fixture ordered names | The neutral service requires an injected project access index or an explicit standalone tag. The service validates the changed batch before the snapshot callback and returns a typed access rejection. `ScenePropertySchema` exercises atomic denial, a no-op, standalone editing and retry after unlocking. |
| Specialized data view editors, `ApplyFixturePatch`, `AutoPatch`, `ProjectFixtureGdtfApplyAdapter`, primitive editor | Modal editors revalidate typed targets. Automatic patch validates the fixtures whose addresses would change before history publication. GDTF applies require a policy callback and validate same-family propagation before file writes. Fixture and truss replacement revalidate the selected set after the final dialog and before resource publication or history. Automatic color and category updates stage changed targets before policy checks and their shared history entries. Adapter regression verifies that a protected unselected fixture prevents the file writer and row updates. |
| Navigator assignment and group operations, MainWindow and table delete/cut, layer deletion, paste initiation, conversions, fixture/truss/object/primitive insertion | Additional target and destination preflights run at the respective commit boundaries. Removal includes affected owners and motor references. Cut stages the clipboard until allowed. Paste checks copied memberships and live parent before creating the first provisional instance. Command group creation, ungroup and conversions go through the command mutation host. Several routes still need an end-to-end locked-target test. |
| Explicit distribution, automatic recalc prompt, support table | Validate the affected automatic supports without filtering read-only totals. A denied recalculation leaves stored weights in place. The support table reports unavailable automatic values when its initialization batch is denied. |
| Viewport drag preparation, Position Tool, and Fixture Summary | Both viewports check their effective transform targets before arming and when drawing movement controls. Placement confirmation also rechecks access and leaves the preview pending when denied. Read-only inspection remains available. Position Tool uses explicit-edit policy and preserves coordinate selection and copying. Summary uses the same visibility renderer and revalidates fixture-type color propagation after its modal editor. |

## Open acceptance gates

- `Viewer2DPanel::ApplySelectionDelta` / `FinalizeSelectionDrag` and `Viewer3DPanel::ApplySelectionDragDelta` / `FinalizeSelectionDrag` write provisional transforms to the active scene before finalizing history. The `CommitActiveMagnetSnap` paths recheck the attachment and destination before grouping. Transform preview and continuous placement cancellation still need a rollback boundary that can restore the gesture's own changes without undoing a separate lock or scene edit. Native and clipboard placement both refuse confirmation while their current provisional targets are protected.
- `MainWindowIoController` applies active MVR merges with `ApplyImportedSceneMergeAtomically` after saving the pre-import state. Its exact collision, shared-definition and destination plan still needs a protection check before project history and resource publication. `app/local_live_controller.cpp` and `app/osc_controller.cpp` dispatch on the GUI thread through `ActiveProjectCommandContext` and `GuiProjectMutationHost`. The live bridge and OSC coverage still need protected-target adapter tests on that production route.
- Import-driven and secondary creation routes and compound assignments need a complete affected-target audit. Position rename checks the modeled members whose UUID or legacy label will be updated. Layer rename still uses layer migration and display-label synchronization. The secondary Layer panel shares the visible guards; direct `layerdomain` operations still have an unrestricted contract.
- Effective visibility reaches candidates, picking and ordinary overlays. Bounds calculation and progressive asset priority continue to use legacy inputs. Native tests still need to cover group-selection promotion, Magnet, Layout preview/export isolation, keyboard actions and moved or hidden Class/Position columns. Synthetic and unsupported scope rows have no writable toggle; inherited details are currently shown in the group tree.
- Persistence still uses the existing PSTG metadata and recovery policy. The focused run is not an exhaustive persistence matrix for import, merge/remapping, malformed/future metadata and failed I/O. There is no schema change.

## Native smoke checklist

1. Open Scene Navigator and show **Visible** and **Editable** on Layers, Classes and Positions. Move both columns and test them through the renderer and Actions menu. Repeat after search and with a collapsed nested group. Confirm a synthetic row cannot acquire a flag and **No Layer** stays first.
2. In a project with a mixed selection, hide a parent scope. Check which objects, labels, supports and highlights disappear in 2D and 3D. A locked visible fixture should still be inspectable. Compare the same Layout preview and PDF before and after the interactive filter.
3. Lock one fixture reached through a different Class or Position. Try typed edits, auto patch, a shared GDTF update, mixed Cut/Delete, and paste into a locked layer. Verify the scene, resource files, history and clipboard after denial. Unlock and retry.
4. Exercise drag, Magnet, repeated placement, replacement and active MVR merge with protected targets. Confirm that the replacement dialogs and Magnet grouping independently enforce access. Verify in each case that cancellation preserves unrelated edits and the original transforms.
5. Undo and redo each access batch. Save the locked project, reopen it, and compare the standard MVR export with the same project before access changes.

## Local performance samples

`tests/scene_access_test` builds an index for fixture and nested group pairs, then queries fixture access. Example timings from Linux Debug (`-O0 -g0`, Xeon Platinum 8573C, one run after the tests):

| Fixture/group pairs | Index construction | All fixture queries |
| ---: | ---: | ---: |
| 100 | 1.75 ms | 0.014 ms |
| 1,000 | 11.61 ms | 0.233 ms |
| 10,000 | 168.81 ms | 6.772 ms |

A parallel build increased index construction for 10,000 pairs to 353 ms in a second sample. These timings exclude project history snapshots, render-candidate rebuilding, native repaint and GPU rendering. `ProjectSceneAccess` asserts that a lock-only change reuses the cached visibility snapshot. Native `TableIdentitySafety` exercised table/preset presentation under GTK and Xvfb; it does not measure repaint after an access change.
