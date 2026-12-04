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
| Viewport drag preparation, Position Tool, and Fixture Summary | Both viewports check their effective transform targets before arming and when drawing movement controls. Placement confirmation also rechecks access and cancels denied previews. Read-only inspection remains available. Position Tool uses explicit-edit policy and preserves coordinate selection and copying. Summary uses the same visibility renderer and revalidates fixture-type color propagation after its modal editor. |

## Final commit boundaries

PR6C starts from `main` at `12dc4c1e6fe0a180dcb21a3124eb9359af361d35` (1.7.65, after PR #2535).

| Production path | Commit and cancellation behavior |
| --- | --- |
| `Viewer2DPanel::ApplySelectionDelta` / `FinalizeSelectionDrag` and `Viewer3DPanel::ApplySelectionDragDelta` / `FinalizeSelectionDrag` | `scene_motion::Preview` tracks the affected world and local matrices, explicit local-transform flags, parent links and Magnet detach ownership. Restore checks that each field still holds the preview value. The gesture rechecks epoch, render revision and effective access before commit. One authored preimage is captured at commit. Escape, capture loss and a separate authored mutation release the preview without using project Undo. |
| Native and clipboard placement | A provisional registration identifies the active typed objects. Explicit scene writers cannot edit those identities while pointer placement is active. Single and batch confirmation capture an authored history entry with the unconfirmed instances excluded. Cancellation removes only the owned instances, label overrides and any initial resource lease. Save and standard MVR export settle the unconfirmed preview before synchronization or serialization. Transient refreshes skip publishing automatic fixture colors, and scene-object creation resolves its template by UUID after settling any earlier preview. Explicit Undo during native repeated placement ends the provisional preview before undoing the last confirmed placement. |
| `MainWindowIoController::MergeMvrFromPath` and `mvr_merge_access.cpp` | After the last modal choice, the controller compares scene epoch, render revision and access revision. The project adapter runs the canonical remapping on an isolated scene without publishing resources, then checks the typed old/new identities, scope definitions, effective legacy position membership and retained ownership. Successful validation permits canonical staged merge publication and one history entry. Cancellation, denial and stale plans preserve newer scene state. |
| `GuiProjectMutationHost` and `MutationTransaction` | Live, MCP and OSC semantic scene edits share the existing project mutation host. It settles the preview before the authored snapshot. Transport and command request formats are unchanged. |

## Verification and residual checks

- The focused Linux Debug run passed 27 CTest checks, including the GTK/Xvfb table test. Unit tests exercise lock changes during preview, narrow matrix rollback that keeps an unrelated fixture edit, provisional edit denial and Save without provisional objects (`ProjectSceneAccess`), Magnet and clipboard commit ordering (`MagnetSnapCore`, `ClipboardPlacementConfirmation`), and the real project MVR adapter (`MvrMergeAnalyzerApplier`). MVR tests exercise locked replacement, protected insertion, resource nonpublication on denial, retry after unlock, and safe additive import with unrelated locks. The current-definition conflict option remaps incoming fixture data only. The test verifies that it leaves the protected existing fixture unchanged.
- `MvrTrussRoundtripStructure` passed on Linux Debug with the production `GuiProjectMutationHost` behind both the local Live request executor and OSC adapter. It checks rejection without scene, revision, dirty-state or history changes for a truss in a locked group, then success and Undo after unlocking. MCP reaches the same Live executor. A separate end-to-end MCP bridge session was not run.
- Active MVR modal stale/cancel handling and the viewer-owned lifecycle were reviewed in code. The native smoke matrix below is still needed for pointer capture, protected group promotion, successive native and clipboard placements, and visual parity of labels, picking and Layout preview/PDF/SVG. Linux compilation of the modified viewer and GUI paths does not establish those runtime results.
- Existing secondary Layer UI operations retain their guards. `layerdomain` remains an unrestricted neutral utility so standalone operations and recovery can use it. No new compound assignment or secondary creation route was introduced. Canonical project and MVR formats are unchanged.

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
