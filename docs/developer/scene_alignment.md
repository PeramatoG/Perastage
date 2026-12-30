# Scene alignment

PR1 supplies scene alignment. Layout document selection and alignment reuse its
geometry engine through the [document adapter](layout_document_alignment.md).
Universal distribution remains deferred. Existing fixture distribution is unchanged.

## Ownership and command publication

`alignment_geometry` accepts immutable projected rectangles and implements the six
anchors once. The Layout adapter supplies document rectangles directly.
`scene_alignment` resolves typed chronological scene identities with
`BuildInteractiveTransformTargets` and the existing interactive promotion policy,
collects the explicitly selected anchors, and passes world-axis translations to `ExecuteBatch`.
The batch validates a complete candidate scene, preserves transform bases and
hierarchy, and publishes through `MutationTransaction` exactly once. A no-op
publishes nothing. Failed validation/loading/publication leaves scene and selection
unchanged. Capture and execution run synchronously on the GUI event thread, so
there is no event yield between geometry capture and commit. Other frontends must
serialize scene mutation on their execution thread too.

The GUI owns controls, localized messages, diagnostics and normal scene/selection
refresh. It performs no bounds or alignment arithmetic. The toolbar remains
accessible in scene and Layout workspaces; Layout mode routes to its document service. Scene enablement
resolves identities only and never loads geometry. Publication uses the established
scene refresh boundary; incremental renderer notifications remain owned there.

## Selection chronology

SelectionState keeps a runtime sequence of typed identities and typed lists in
the same relative order. ReconcileOrdered retains survivors and appends unique
additions. Removing and selecting an object again puts it last. Reconcile sorts
only unordered membership. History uses Replace to restore the saved order.
Selection has no MVR or GDTF representation.

The 2D and 3D pickers keep their existing intersection and visibility tests.
On release, ProjectedSelection combines all eligible types. It sorts projected
bounds centres (support points in 2D) by their dot product with the screen
drag vector (dx, dy), then by projection onto (-dy, dx). This sweeps diagonal
and multi-row layouts without a row tolerance or camera-dependent world axis.
Reversing the gesture reverses both axes. A stationary click uses positive X,
then positive Y. Coincident centres fall back to type and UUID.

Table events provide membership. The active model comparator orders displayed
rows, with model row breaking equal keys. Stable anchor and endpoint keys give
the range direction. Presentation updates restore rows without publishing a
new gesture. SetSceneSelection publishes interleaved additions atomically.
SetCommandSelection honours explicit sequences from the Console and live
CLI/MCP commands, retaining the longest surviving prefix for each type.

Alignment uses the mixed sequence. Distribution and sequential fixture edits
use its fixture order. Position edits retain their existing transform policy.
DMX expands explicit groups at their chronological position in recursive child
order, counting each fixture once. A drag on any selected fixture freezes this
order for preview and commit. Unordered patch membership uses UUID fallback.

Normalization preserves the earliest chronological occurrence of each surviving
effective target. A group selected with a descendant or several leaves promoted to
one group produces one target. Suppressed descendants inherit their surviving
group identity using the same interactive target resolver. Missing identities or unresolved
promotion abort with deterministic diagnostics. Reference selection happens after
normalization, so first/last references stay fixed. Explicit group identities are
accepted by the neutral adapter; existing GUI group highlighting/promotion continues
to select groups through their members.

## Anchor policy

`alignment::Anchor` separates geometric bounds (default) from insertion points.
The scene command takes this policy independently of reference, operation and plane.
Insertion-point mode reads `GetTargetWorldTransform(...).o` after effective-target
normalization, validates finite coordinates and projects a zero-area rectangle
representing that known point through the same six algorithms. It never calls the
bounds provider or loads resources. A promoted group uses the group's world origin;
its descendants move once through the existing transactional transform batch.
This is explicit point alignment, never invented physical geometry or an automatic
fallback. Reference/plane semantics and Undo/no-op contracts remain the same.
The toolbar exposes an independent exclusive pair of monochrome icons, defaulting
to geometric bounds each session; switching the anchor creates no history or dirty state.

## Bounds and resource ownership

`SceneBounds` is a CPU provider independent of renderer initialization. It reuses
`GeometryBoundsResolver` for 3DS/GLB, the existing cached GDTF geometry tree for
fixtures and GDTF-backed trusses/supports, and the shared renderer resource path
resolver for scene/library resolution. No new resource manager is introduced.
GDTF mesh coordinates are millimeters and node translations are meters; the provider
converts translations once before measuring local fixture bounds. Immutable fixture
bounds have a bounded 128-entry derived cache keyed by resource identity, mode,
file size and modification time. The loader retains canonical archive ownership,
content validation and extraction leases. Mesh cache invalidation remains in the
existing resolver. World projection transforms all eight local AABB corners using
the full matrix. SceneObject and Support geometry-instance matrices are composed
with the node world matrix. Group bounds union descendants' world bounds; cycles,
missing children and multiply owned geometry abort instead of double counting.

Only actual loaded meshes or authored GDTF primitives with complete positive
dimensions qualify. GDTF dimension-box
fallbacks are explicitly marked nonphysical without changing rendering behavior.
In geometric-bounds mode, missing resources, absent/empty geometry and non-finite
values fail the operation;
there is no implicit insertion-point or invented-size fallback. AABB projection is
conservative for irregular geometry. Dummy supports without physical resources
cannot use geometric alignment; the explicit insertion-point mode remains available.

## Work planes

All calculation uses scene millimeters, independent of UI units and zoom.
Scene alignment uses a 0.01 mm anchor tolerance and predicts the transform
command's float addition before publication. Significant unrepresentable movements
at extreme coordinates abort rather than falsely reporting successful alignment.
The reusable rectangle API accepts an explicit tolerance for document adapters.
The toolbar has separate reference and anchor choices and three independent
X, Y and Z toggles. In 2D the toggles indicate the view plane and are disabled.
In 3D, `Viewer3DPanel` uses one selected axis for a line constraint and two
for a world plane. Zero or three allow free screen-plane dragging when Axis
Lock is off. Orbit before dragging if a constraint is edge-on. Magnet rejects
snaps outside the active constraint.

Alignment always needs a plane. Two selected axes define it. Otherwise the
last alignment plane persists (initially XY) and standard views can change it.
Orbiting does not change alignment. Layout aligns page frames independently
of these controls.

| Plane | Screen horizontal | Screen vertical | Unchanged axis |
| --- | --- | --- | --- |
| XY | +X | +Y | Z |
| XZ | +X | +Z | Y |
| YZ | -Y | +Z | X |

Left/right refer to projected visual edges, including mirrored Side Y. Top uses
maximum projected vertical extent. Only one corresponding world translation
component changes per operation; rotation, scale and the other two coordinates
are preserved. Extents and all deltas use one original immutable bounds snapshot.

## Validation

`SceneAlignment` exercises the pure calculations, mixed chronology, policy
normalization, repeated no-ops and transactional publication failure without GL.
`SceneAlignmentPhysicalBounds` uses production CPU loaders, a real primitive GDTF
archive and a bundled 3DS, including rotated fixtures/trusses, instance transforms,
nested groups, missing resources, invalid transforms and dimension-box rejection.
The existing batch, grouping and MVR interchange regressions remain relevant.
`SceneAlignmentBoundary` guards the GUI-independent geometry/command boundary.
Insertion-point regressions cover all reference/operation/plane combinations,
no resource-provider calls, differing physical widths, group origins, non-finite
points and the same transaction/no-op/transform-basis contracts.
These CTest tests run through the existing platform CI matrix.

For a native regression check, select three rotated objects in an order
different from their table order. Align to the first selection, repeat to
check for a no-op, then Undo and Redo. Switch views and confirm chronology,
unchanged depth, rotation and scale after saving and reopening.
