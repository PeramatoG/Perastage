# Scene rotation conventions

## Scene matrices and file formats

Perastage uses an active, right-handed, Z-up scene coordinate system. In
`Matrix`, `u`, `v` and `w` are columns containing the transformed local X, Y
and Z basis vectors. `o` is the origin. A local point `(x,y,z)` maps to
`o + x*u + y*v + z*w`. A parent and child's local transform compose as
`parent * childLocal`.

MVR stores world or parent-local scene translations in millimeters, with four
triples in the order `{u1,u2,u3}{v1,v2,v3}{w1,w2,w3}{o1,o2,o3}`. The reader
retains source matrix values and local transforms, including the existing
elevation-only handling of Layer matrices. PSTG saves the canonical MVR scene
with the same transforms and uses the existing recovery path. The correction
requires no persistence migration. It leaves source precision, group
ownership, symbols and geometry instances under the existing MVR contracts.
[MVR 1.6 matrix definition](https://gdtf-development.com/help/developers/mvr_1_6/file-format-definition/index.html)

GDTF Position matrices are four rows, with the origin in metres in the fourth
column. The 3D viewer converts scene millimeters to metres and applies GDTF
geometry translations directly. Magnet converts GDTF translations to scene
millimeters before composing them with the MVR instance transform. The
direction and range of physical DMX Pan and Tilt channels, fixture model axes,
mesh import and symbol offsets belong to their existing format-specific paths.
[GDTF 1.2 file format](https://gdtf-development.com/help/developers/gdtf_1_2/file-format-definition/index.html) · [GDTF positioning and orientation](https://gdtf-development.com/help/users/gdtf_howto/position_orientation/index.html)

Scene storage, the typed Command API, OSC and MCP use millimeters for positions.
Console position and pivot input use meters. GUI tables and CSV keep their
existing distance-unit formatting. Angles exposed as scene properties or
commands use degrees.

## Euler angles

Roll is around X, Pitch around Y and Yaw around Z. The active rotation is
`Rz(yaw) * Ry(pitch) * Rx(roll)`, equivalent to extrinsic XYZ or intrinsic ZYX.
The application helper takes angles in Yaw, Pitch, Roll order. Independent
references for the sequence and singularities are available in the SciPy
documentation. [from_euler](https://docs.scipy.org/doc/scipy/reference/generated/scipy.spatial.transform.Rotation.from_euler.html) · [as_euler](https://docs.scipy.org/doc/scipy/reference/generated/scipy.spatial.transform.Rotation.as_euler.html)

| Rotation | Result on positive unit axes |
| --- | --- |
| Roll +90° (X) | +Y to +Z, +Z to −Y |
| Pitch +90° (Y) | +Z to +X, +X to −Z |
| Yaw +90° (Z) | +X to +Y, +Y to −X |

Yaw and Roll decompose into [−180°, 180°) and Pitch into [−90°, 90°].
The helper uses double-precision trigonometry and normalizes signed zero.
At either gimbal pole, within 1e-8 of zero horizontal X projection, Yaw is
zero and Roll recovers the combined angle through `atan2(-r12, r11)`. Angles
from different Euler triplets can describe the same basis. Test equivalence
with matrices.

The shared orientation extractor uses normalized X and orthogonalized Y to
form a right-handed frame `R`. Positive nonuniform scale is factored out.
Reflection and shear remain in the residual `R^T * A`, where `A` is the
stored basis. Singular finite bases use surviving columns and deterministic
perpendicular fallbacks to define a frame. Their missing directions have no
unique Euler representation. A non-finite basis displays the identity
orientation and is preserved by rotation helpers. Command and GUI input
boundaries reject non-finite rotation values.

## Edits and compatibility

An absolute edit starts from full-precision world Euler components and
replaces the requested angle. The new basis is `Q * R^T * A`, with `Q`
the requested orientation. Position-only and unchanged displayed edits keep
the original basis. An incremental world rotation applies `D * A`. An
incremental local rotation applies `R * D * R^T * A`, equivalent to
`R * D` for a pure orientation. Group rotation uses a common world delta
to rotate both bases and positions around the pivot. A local group pivot
operation takes its axes from the first effective target. The scene hierarchy
writer converts edited world transforms back into parent-local transforms.

The former Euler builder wrote the rows as columns and the former reader
interpreted the columns as rows. These two errors canceled in Euler round trips
while producing the reverse physical direction for a single-axis edit.
For example, a legacy matrix displayed as Yaw +30° now displays Yaw −30°.
A legacy combined Roll/Pitch/Yaw of 30°/45°/60° now reads approximately
24.60°/−47.66°/−58.33°. Reopen and inspect the original scene to update an
external absolute preset. Independently review relative deltas in scripts.
The Command API, OSC and MCP retain their argument types, property IDs, and
endpoint names. The JSON schema versions still identify the same envelope,
argument units, and axis mappings. The physical sign correction is an
application behavior change within those contracts.

The data tables, property queries and CSV use the canonical angles. Generic
CSV export still uses formatted table values, including one decimal place on
rotation columns. Typed high-precision CSV cells would require a separate
export change and are deferred.

## Code paths reviewed

- `models/matrixutils.h` owns the convention and affine orientation math.
  `core/transform_space.h`, `core/scene_grouping.cpp` and Command Core
  consume it for local, world, pivot, selection and explicit-target edits.
- `core/properties/scene_properties.cpp` uses the common reader with stable
  `transform.rotation.{roll,pitch,yaw}` field IDs. CLI, live CLI, OSC and MCP
  forward their parameters to Command Core. Their transport mappings are shared
  with the Console behavior.
- Fixture, Truss, Support and Object tables use the same presentation and
  `gui/table_transform_edit.h` edits authoritative transforms. The CSV exporter
  consumes the selected model columns. Primitive placement and the temporary
  model capture scene use the same orientation operations.
- MVR and PSTG load/save, hierarchy conversion, model and GDTF import, fixture
  beam Pan/Tilt, Magnet attachments, viewer matrix assembly, screen axes,
  Layout and camera rotations continue to operate in their existing domains.
  Their matrix boundary requires no remapping.

## Manual verification

1. Open a copy of a project containing an asymmetric fixture, a nested group
   and a raised layer. Save without editing and reopen. Compare fixture
   placement, truss direction, symbols and group membership in 2D and 3D.
   Export MVR and compare the affected Matrix nodes with the input.
2. With a new asymmetric object on +X and no initial rotation, run
   `rot z ++ 90 --group 0,0,0`. Verify +Y position and that its local +X
   points along world +Y in both viewers. Use Undo and Redo to compare both
   states. For local-versus-world rotation, start with this yaw and compare
   `rot x ++ 90` with `rot x ++ 90 --local` from the same initial state.
3. Edit just the Roll column on an object with nonzero Pitch and Yaw. Check
   the other dimensions and angles, then export rotation columns through the
   CSV chooser. Compare those values with the tables and the typed property
   query, allowing for CSV rounding.
4. Open an existing primitive with fractional placement, choose OK without
   changes and verify that Undo history and the scene matrix are unchanged.
   Change only one position, then one angle, and verify Undo restores each
   previous transform. Repeat with Apply followed by OK.
