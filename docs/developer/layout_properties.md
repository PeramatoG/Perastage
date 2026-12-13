# Layout Properties panel

The docked panel consumes a value snapshot and a commit callback. A row carries
an operation ID and a typed control value. It has no project configuration or
Layout dependencies. A future workspace provider can supply its own IDs,
snapshot, and command adapter.

The Layout provider uses the active page name and ordered `LayoutElementRef`
identities. Selection changes and Layout document commits queue one refresh.
The Layout manager revision and current ordered context are checked before
accepting a control event. Replacing the project, changing pages, removing an
element, or updating document history therefore invalidates stale edits even
before the queued repaint. The GL render and mouse-motion paths never query
the panel.

Document edits call the existing Layout manager operations. Element geometry
uses `SetElementFrame` in the neutral document edit service. The operation
validates before publishing one snapshot, retains unedited viewport residuals,
and quantizes integer frames by the existing rules. An unchanged displayed
millimeter value is a no-op. Position-only preview updates reuse existing Layout
rasters. Resizing or editing an element marks its individual raster dirty.

Optional appearance overrides are part of each Layout element and travel with
PSTG projects and Layout templates. The original text and 2D viewport outline
flags retain their existing semantics. The canvas and PDF use the same
explicit stroke color, point width, and background color. The primary Layout
selection no longer applies camera, visibility, or render settings to the
standalone 2D viewer. The 2D edit dialog initializes its own scoped state
when opened.

The text inspector reads the same formatted runs used by Layout rendering and
PDF. Inline style changes apply one property to the whole text box. They use
the existing wx rich-text buffer, font catalog control, installed-font property,
and legacy color rules. Mixed formatting, unsupported rich text, and recovery
archives are inspected read-only and use the existing Edit Text transaction.
The text content itself opens in the full editor.

wxAUI owns panel docking. The stable LayoutProperties pane is hidden outside
Layout Mode. Legacy perspectives retain their existing panes and receive the
new pane on the right. A separate user-only Layout perspective and explicit
visibility preference preserve docking and hiding without a project mutation.

## Native verification

`LayoutExportInput` exercises the native controls and the shared rich-text
adapter on all CI platforms. On Linux, run the workspace smoke with the
application's objects and the platform's wxAUI implementation.

```sh
cmake --build build/wsl-x64-debug --target Perastage
xvfb-run -a -s '-screen 0 1600x1000x24' \
  env LIBGL_ALWAYS_SOFTWARE=1 python3 tests/run_viewport_regression_smoke.py \
  build/wsl-x64-debug --source tests/layout_properties_workspace_smoke.cpp
```

In a Debug build on Windows, macOS, or Linux, open Layout Mode and verify the
left page list, central canvas, and right pane at normal and high display
scales. Resize and float Properties, switch to 2D, 3D, and Inspector, and
return. Hide Properties, repeat the switches, reopen it through View, and then
restart to verify persistence. Opening a legacy perspective should keep its
other positions. Select a fixed-scale viewport and press Enter on an unchanged
frame value, then edit a single dimension and check Undo/Redo. Select several
elements, inspect mixed values, and apply a command from the Alignment toolbar.

Select a legacy Text Box with mixed colors and a recovery archive. Verify the
inspector leaves its XML intact, the Layout and PDF render inherited ink in
black, and Edit Text still preserves the original archive. For a uniform box,
change the color to white, apply a font and alignment, and compare Layout
preview, PDF, PSTG reopen, and a portable Layout template round trip.

## Scale annotations

`LayoutScaleAnnotation` is a native page element with a typed viewport
reference. Position, paper length and typography are stored separately.
The shared scale resolver supplies the ratio, paper length and represented
world distance to Layout, Properties and PDF. Older bars derive the initial
paper length from their existing distance before the first source-scale edit.
An explicit edit of represented distance sets a new paper length. The element participates in document stacking, movement, deletion
and revision-checked properties. Dimensions are derived. View ID allocation
reserves missing references so a new viewport cannot claim an existing annotation.

Fixed orthographic annotations use the document physical mapping. Free
orthographic annotations fit the stored camera's world extents into the paper
frame with the same uniform scale used by the command renderer. The underlying
scale is points per metre. The denominator is 1000 mm converted to points,
divided by points per metre. Panning changes the origin. Screen DPI, raster
resolution and page display zoom are presentation parameters. A missing
source leaves the stable annotation and its paper length intact.

The annotation painter and PDF renderer consume the same shaped text and
ink bounds. Scale text is shaped left-aligned and tick centering is applied
once in the scale plan. Text fitting leaves segment lengths in paper points.

### Native checks

Create a fixed viewport at 1:50 and a free viewport. Select each viewport and
add both annotation types, then change only content zoom, panning and page zoom
in turn. Resize the paper frame and use Fit. Check that a 5 m bar at 1:50 is
100 mm in the vector PDF. Delete a source, verify the unresolved state, and
restore it through Undo. Save and reopen a PSTG and import a portable template
on another page to verify source relationships.

## Legend symbol resolution

Legend resolution checks persisted project symbols first. A valid dedicated
fixture SVG supplies a complete view. Otherwise the resolver walks the mode
root's effective geometry, expands references, applies SVG insertion offsets
and composes model drawings in fixture space. Tilted components, ambiguous
mode roots or missing model drawings use a native projection of canonical
fixture meshes. Performance and scene viewer symbol policies are unchanged.


To check the PAR64 CP60/CP61/CP62 regression, open a copy of the supplied
`PAR64CP60v1.pstg` directly in Layout Mode. Inspect the first viewport and
all three rows of the legend before changing workspace. Compare with the
view after returning from 2D and after saving and reopening. In a separate
copy, remove the cached viewport raster entry from the PSTG ZIP and repeat.
Keep `scene.mvr` and the authored Layout configuration intact. Export the
page at document size and compare the fixture silhouettes with the preview.

### Project dimensions

The PSTG configuration key `technical_dimensions` owns versioned dimension records. World endpoints use double-precision metres. The dimension history field travels with all scene and Layout undo snapshots. User preferences and canonical MVR exclude this key. Unsupported records are retained in native data and reported when omitted from drawing.

`core/dimensions` derives geometry in signed plane metres. Each renderer supplies its presentation scale to resolve extension spacing, arrow size and text margin. No output adapter changes the world distance. Layout captures fingerprint visible dimensions per plane and honor the viewport's independent render option. PDF options own dimension snapshots before the worker starts. Portable Layout templates carry the viewport option and exclude project records.

## Native scene dimensions

Persistent dimensions are native annotations stored as versioned PSTG metadata.
The MVR scene identity, serializers and transform-target APIs remain dedicated
to exchange entities. The native table uses the existing presentation schema
and stores a stable annotation UUID for each row. The same mutation validates
table edits, Object Properties edits and 2D drag commits. Layer access is checked
on both the original and the proposed annotation before publishing a batch.

Version 1 annotations acquire a stable No Layer reference when loaded. Version
2 retains unrecognized document fields, extra fields on supported records and
unsupported records. An unsupported document version is preserved without native
edits. New annotations use No Layer until the application provides a unified
active-layer policy. A future MVR UserData extension would require a separately
documented interoperability agreement.

Viewer and Layout drawing use the shared dimension composition. Layout preview
and PDF apply the selected viewport's layer filters. Selection and 2D gesture
previews are transient. The 3D viewer supports selection, with endpoint and line
editing available through Object Properties.

Future work includes chain and baseline dimensions, associative references to
scene UUIDs, angular and radial dimensions, configurable arrow styles, reusable
dimension styles, and contextual Render Options in Object Properties.

## Layout content and legend populations

Each viewport owns a LayoutContentFilter in its existing layers field.
LegendOptions selects project, custom or one page-local View2D reference.
LegendFilter returns a valid empty filter for the whole project and a null
pointer for an unresolved source. A valid filter may exclude every fixture.
Both cases have dedicated message rows. Neither triggers a project-wide retry.

ResolveContent builds a scene_access::Index with hidden scopes only. This
retains inherited group visibility and ignores locks and standalone display
flags. Direct unassigned keys are empty strings in the relevant typed list.
PositionIndex resolves legacy names. A legacy label exclusion is only active
while that label is unresolved and unambiguous. UUID exclusions remain dormant
when missing, including after portable import. Older layer names retain the
existing legacy resolver. The scoped 2D adapter continues to supply the live
layer and fixture type controls. Its additional immutable visibility snapshot
covers organization and categories. Native dimensions have separate layer,
category and Show Dimensions checks.

AggregateLegend accepts a const scene, filter and metadata resolver. It tests
eligibility before requesting any resource. Per-legend population snapshots
depend on scene epoch, render revision, filter and manufacturer demand.
Composition applies row order, custom names, visibility and symbols afterward.
The mode and manufacturer columns use a dash for disagreements and leave
uniformly unavailable values blank. The channel column reports one fixture's
footprint. LegendComposition assigns text and symbol slots in paper points
for both output adapters. PDF receives owned rows and options before dispatch.

The LayoutManager transaction duplicates selected views and legends together.
It remaps references after allocating all copies and reserves missing view IDs
during creation and normalization. A page copy retains its local IDs.
Undo restores the original relationships. PSTG metadata and template JSON
own these fields independently of canonical MVR scene publication.
