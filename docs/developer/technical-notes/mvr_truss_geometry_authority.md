# MVR Truss Geometry Authority

Perastage now exports truss objects with an explicit geometry authority policy controlled by the `mvr_truss_geometry_authority` configuration key.

## Configuration

- `mvr_truss_geometry_authority = 0` → `MVR_GEOMETRY` (default)
- `mvr_truss_geometry_authority = 1` → `GDTF`

## Export policy

The standard writer emits the mandatory Truss Geometries container. Existing
stock trusses retain their source binding and geometry policy, including
authored GDTFs which can contain models alongside MVR geometry.

For native pipes, default publication uses one direct Geometry3D and references
the generated definition only as an auxiliary GDTF in TrussInfo. GDTF authority
instead writes an empty Geometries list and binds GDTFSpec and GDTFMode
(Default) to the packaged model. Neither route needs private metadata to draw.


## Truss type and instance metadata

Standard truss type properties use the referenced GDTF as their primary
exchange representation:

- manufacturer and model names are stored on `FixtureType`;
- dimensions are stored on `Models/Model`;
- weight is stored in `PhysicalDescriptions/Properties/Weight`;
- visual resources are referenced by `Models/Model/@File`.

Perastage continues to read older `TrussInfoMap` entries containing copies of
these fields, but new exports do not duplicate standard GDTF properties there.
Perastage-only metadata remains in root
`GeneralSceneDescription/UserData/Data[@provider="Perastage"]`, keyed by the
canonical truss UUID. No `UserData` child is written directly below `Truss`.

The optional truss Load value is Perastage instance metadata rather than GDTF
type data. An absent or empty `Load` entry means automatic load calculation.
A non-empty manual override is written as:

```xml
<TrussInfo uuid="...">
  <Load unit="kg" source="Manual">123.45</Load>
</TrussInfo>
```

Clearing the Load table cell restores automatic mode and removes this element
from subsequent exports. Manual values are highlighted in red in the truss
table.

Generated truss definitions use a Structure root. A pipe uses Detail and Tube,
with CrossSectionHeight and model dimensions in meters. Unknown wall thickness
is absent. A known wall produces a hollow mesh. Otherwise the mesh shows only the closed outer envelope.
LinkedGeometry is optional. The published GDTF 1.2 tools schema derives
Structure from GeometryReference, so the generated tube references a real
Body geometry using the same Main model. No framework identifier is added.

## Creation and ownership

`rigging::PlanRun` returns ordered millimeter offsets. `Definitions::Prepare`
resolves one segment against the caller's lookup and a per-import cache.
`PreparePipe` and `ResizePipe` validate dimensions and pose, then return a
detached Truss or a typed error. A temporary workspace lease travels with
the instance through copies and undo history. Equal dimensions and wall state
share a live resource. Callers publish through existing layer, placement and
undo operations. Local X starts at the insertion point, with Y and Z centered.
Resize leaves the start and all other objects fixed.

Root Perastage TrussInfo records key NativePipe version 1 by instance UUID.
Length and diameter are in millimeters, with optional wallMm. Restore requires
matching bounds and compatible section metadata. Stripping UserData preserves
the standard visual but loses native editing. External tubes and older generic
cylinders are never upgraded by name or shape.

## Manual smoke test

Add a pipe through Add Truss and import two LX pipes from text. Check selection
in Trusses and both viewports, layout visibility and centerline snapping.
Double-click one pipe, change its diameter and length, and check its start,
the other pipe and existing fixtures. Undo, redo, save, reopen and resize again.
Check both MVR authority settings in an independent viewer.
