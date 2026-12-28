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

`SelectionState` adds `OrderedSceneSelection`, a runtime vector of typed UUIDs;
vector position is the selection sequence. Category setters reconcile membership:
surviving identities never move, removal deletes the identity, and a later addition
appends it. Thus sorted table/viewer refreshes do not replace chronology. A batch of
new identities in one setter uses ascending UUID order. Calls replacing several
categories use their explicit call order (the existing shared adapters call fixture,
truss, support, scene object, group). This policy makes no claim to individual click
chronology within a rectangle/range selection. Explicit neutral replacement through
`OrderedSceneSelection::Replace` honors caller order, removes duplicates, and does
not reconstruct history from maps. No metadata, dirty state or Undo entry is added
for chronology. Existing Undo snapshots retain order so history restoration does not
change first/last reference identity. Shared command publication uses atomic
`SetSceneSelection` membership synchronization to avoid clearing/re-adding groups. Project replacement clears the selection through existing Reset/load
paths; the ordered-query boundary prunes deleted UUIDs before use.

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
