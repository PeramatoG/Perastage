# Additional MVR entities

The implementation starts from `ce7563c903ea3e9130d356443650dd0d72ccf6c6`,
Perastage 1.7.68, with PR1–PR7 on main. The public scene selection token
`scene_object` and SceneObject UUID owner are shared. A subtype identifies the
standard MVR node, and only modeled devices own a typed video payload.

## Standard field ownership

| Field | Focus Point | Editable video | Retained video |
| --- | --- | --- | --- |
| UUID and standard kind | Stable, displayed | Stable, displayed | Source identity |
| Name, world transform, Class, Layer | Editable through shared services | Editable through shared services | Source provenance |
| Geometry and exact source placements | Imported geometry and source precision preserved. New points have a sphere. | Imported geometry preserved. New devices use primitive geometry exported as a model. | Existing source structure and resource writer |
| Fixture Focus link | Typed fixture assignment by UUID, independent of coordinates and patch | Inapplicable | Inapplicable |
| Sources and screen Function | Inapplicable | Typed ordered sources and text Function | Source provenance |
| Projections and ScaleHandeling | Inapplicable | Typed ordered projections and scaling. Multiple scaling entries in one projection remain read-only. | Source provenance |
| GDTF binding, patch breaks and networks, identifiers, CastShadow | Inapplicable | Authored values preserved. The binding and patch are inspectable. | Source provenance |
| Non-group ChildList, multipatch, connections and auxiliary fields | FocusPoint has no ChildList | Devices with these structures remain in source ownership | Retained and inspectable as validated shallow XML; the hierarchy is restored on export |

The published MVR prose specifies numeric FixtureID for video devices, while
the pinned XSD allows its absence for compatibility. New devices emit zero
for the unset numeric identifier. Imported absence stays absent. New
projectors emit their mandatory Projections container. The exporter uses the
pinned `ScaleHandeling Enum` representation. The example text in the prose
uses element content and a different example value. The supported enum values
are ScaleKeepRatio, ScaleIgnoreRatio and KeepSizeCenter. Linked geometry is
stored by its authored name. The editor requires a nonempty name. When a
device has an assigned GDTF, a new link must uniquely identify a Display for
a screen or a rectangular Beam for a projector. Existing authored geometry
links remain intact when changing the source identifier or file.

Only a validated, representable leaf under a layer or a modeled GroupObject
can be promoted. Unsupported payload and topology continue through the
source-structure and recovery services. A referenced archive resource that
is already missing at import keeps the device in that path. If an acquired
File source later becomes unavailable, export fails without replacing a
valid destination. A modeled descendant under a retained video subtree
is protected from independent editing. The visible record is
owned by either the modeled table row or source projection.

## Integration

- `mvr_video_device_reader`, the shared SceneObject reader and writer, source
  geometry projection, merge resource rewriting and project recovery own
  serialization and persistence. File media uses collision-safe packaging.
  NDI, CITP and capture-device values remain unchanged as metadata.
- `fixture_focus`, scene access and removal planning validate all affected
  identities. A protected dependent blocks point deletion from the new table.
  Generic deletion routes require the dedicated Focus Points confirmation
  when fixture links would need clearing.
- Data Views partition the SceneObject set and use the shared schema,
  presentation and identity utilities. Fixture focus is an appended optional
  column. New table print and CSV export are outside the current scope.
- Object Properties uses the shared snapshot renderer and mutation host. New
  placement uses current layer access and the existing provisional transform
  workflow. Layer, Class and Group access retain their existing policy.

## Automated verification

The focused Linux Debug run exercised independent MVR inspection, project
reopen after removing the initial extraction, canonical Focus and Video
export, media byte preservation, collision remapping, class integrity,
hierarchy access, table identity and presets, and Layout preview/export
inputs. The media regression also checks that a missing source file leaves
the previous archive readable. The clipboard regression now checks both a
valid shared focus target and a missing target. The local publication suite passed all 42 selected cases after the media
recovery correction. The Linux native viewport smoke passed for a new and
reopened project. An explicit Xvfb run also exercised placement cancellation
for all three subtypes in both the 2D and 3D workspaces. Three-platform CI
results are recorded in the pull request.

The follow-up smoke test exercises click, drag and rectangle selection from
the Focus Points tab in both viewports. The native save regression creates
all three standard object types, reopens the PSTG and checks the exported
MVR 1.6 structure and embedded model bytes. A new focus marker uses a
generated GLB referenced by `Geometry3D`. The point requires no GDTF
definition, and an unavailable authored model still blocks publication.

## Native inspection

Open a project with two same-named points, multiple fixtures, a screen with a
File source and a retained projector. Create and cancel one placement, then
confirm another. Assign both fixtures to one point, move the point, and
verify the fixture transforms stay fixed. Lock one fixture and confirm the
point cannot be removed while it is a dependent. In Video, edit a source,
then save, reopen and inspect the exported MVR. Check both workspaces for the
same modeled UUID, scene visibility and preserved group membership.

## Limitations

Video playback, optical simulation and mapping authoring are outside scope.
Media addresses are preserved outside the fixture overlap calculator. The
source editor is bounded to supported typed fields and does not author GDTF
bindings, connections or multipatch. Complex records remain in the project
even if their media geometry is unavailable in the interactive viewer.
