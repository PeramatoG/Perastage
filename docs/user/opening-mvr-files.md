# Opening MVR Files

## Open or import

Use **File → Import MVR...** and choose:

- **Open as new project** to replace the scene after the usual unsaved-project checks.
- **Merge into current project** to add content while keeping your existing work.

Opening an `.mvr` directly through startup or a supported operating-system file association opens it as a new project. Cancelling the import choice leaves the current project unchanged.

Review the imported scene in [2D/3D](views.md) and the Fixtures, Trusses, Supports and Objects tables. Use the [Inspector](inspector.md) to examine a package without importing it.

## Video screens

Older MVR files can contain video screens without a fixture ID or video source. Perastage imports the available geometry and leaves unassigned screens unpatched. In the textured 3D view, a static image referenced by a 3DS material appears on the faces assigned to that material. The image stays with the model when you save or export.

If an image is missing, you can still inspect the geometry. Check the import diagnostics and restore the missing file in the source package before exporting. Unusable field values can also require repair before a canonical save or export.

## Drag and drop into a scene viewport

Drag files from your system file manager into the **2D Viewport** or **3D Viewport**.

- **3DS / GLB / OBJ** Drop models together, separately from other files. Confirm each placement in the receiving viewport. The project copies local resources and converts OBJ to GLB. Keep dependencies under the model folder.
- **TXT / PDF** Drop a single file to review and edit it in Create from Text. Only Apply creates objects. Scanned PDFs require a text layer.
- **GDTF** opens **Add Fixture** with continuous placement enabled. Confirm the settings, then click in the receiving viewport to place each fixture. Press Escape or right-click to finish and remove the unplaced preview. Clear **Place continuously in the viewer** to use a fixed quantity. The project keeps its own copy of the definition.
- **MVR** opens the normal choice to open as a new project or merge into the current project. Imported objects keep their original coordinates.
- **PSTG** opens the project, with the usual save prompt when the current project has changes.

Drop one project file at a time, or drop several GDTFs together. After each GDTF workflow, choose whether to continue with the next file or cancel the rest. Fixtures already placed stay in the scene. Finish any active placement before starting another drop.
Object Properties shows dimension geometry and measured distances to the nearest millimetre. Decimal feet are approximate. For a single editable video screen, change width, height or depth under Geometry without changing its position.

## Merge conflicts

When UUIDs collide, choose whether to create new UUIDs for incoming objects (the default, keeping both scenes), replace matching project objects, or skip incoming colliding objects.

When a fixture type name refers to a different GDTF definition or mode, choose the current project definition, keep the imported definition under a renamed type, or cancel the merge. A cancelled or failed merge restores the current project.

Duplicate DMX patch addresses are non-blocking warnings in the Console. Review and correct the patch after merging.

## Layers

Imported layers retain their MVR UUIDs, including unnamed layers and layers with
the same name. The layer list adds a UUID to labels when needed to distinguish
these layers. Renaming a layer keeps its objects assigned to it, and export
preserves the authored layer name independently of that display label.

Authored MVR layer elevations are retained when saving and reopening a project
or exporting MVR. Objects keep their world placement when regrouped or moved
between layers. Layer rotation and scale are not supported by MVR 1.6.

## Resources and project storage

Imported GDTFs, symbols and models are retained with project resources so they can be resolved after saving and reopening. Check missing profiles and modes before export; see [GDTF Download](gdtf-download.md) and [Troubleshooting](troubleshooting.md).

Save ongoing work as `.pstg`, which preserves Perastage project context, layouts and project symbols. MVR is the exchange format. Perastage stores its own exchange metadata in standards-compatible, application-owned UserData; other applications may not retain that metadata.

Imported FocusPoint objects with direct geometry retain their identities,
transforms and fixture Focus links through project save/reopen and MVR export.
Standard Class definitions and Classing links on supported objects are retained
across layers, project save/reopen, MVR export and merge, including unused classes.
Class names are preserved; there are no class visibility controls yet.
MVR Symdef definitions and nested Symbol instances retain names, UUIDs, shared
references and geometry placements, including unused definitions. VideoScreen
and Projector data, file-based media, and children of parametric objects survive
normal PSTG save/reopen and canonical MVR export even though they have no
editor. Model textures and other relative dependencies travel with their model;
the imported archive remains unchanged. Editing an instance's geometry keeps
its original definition and gives the edited instance a separate definition.

Repeated imported object UUIDs are repaired per occurrence while retaining
separate instances, placements and Class assignments. Empty optional GDTF
fields are normalized away. An incomplete optional Truss/Support GDTF binding
is omitted with a warning, including any Network assignments that depend on
it; geometry and DMX addresses remain. Review the log and export warning details.
The imported MVR is never overwritten by these operations.

Recoverable import anomalies are repaired on an export copy. Invalid or
unavailable relationships and resources are omitted only where necessary, with
precise warnings in the log and MVR export details. A missing required fixture
profile can use a provisional cube. Its DMX footprint is unknown. The source
reference, mode and addresses stay available. Check the download queue for
unresolved modes and choose the correct profile before using the patch.
Warnings and original field evidence survive reopening; missing asset bytes
still require the original source package. Saving never changes the imported MVR.
See the [data-integrity coverage report](../audits/mvr-1.6-data-integrity-and-roundtrip.md)
for verified interchange coverage.

### Fixture identifiers

The primary ID column uses a positive FixtureIDNumeric first. Otherwise, the
entire FixtureID must be a positive integer in range. Spaces around a number
and leading zeros are fine. Labels such as LX-12 and 109.1 remain text.
UnitNumber is independent. Duplicate IDs can refer to distinct fixtures.
Show the optional **FixtureID** and **FixtureIDNumeric** columns or open
**Object Properties** to inspect both values.

Under **Preferences → MVR**, **Complete missing fixture identifiers** is on by
default. It fills an unassigned ID from the other field when possible.
Turn it off to keep a zero numeric field even when the text gives a usable
selection ID. **Use numeric ID for conflicts** is off by default. Enabling
it can replace meaningful text such as LX-12 with the numeric ID. These
preferences apply when importing or merging an MVR. Reopening a saved
project keeps the choices made at import.

Empty network and protocol placeholders are removed. A network assignment
with real settings is checked separately when changing profiles. You can
still edit the primary DMX address without losing the other breaks.

## Project recovery

If a normal save fails, Perastage attempts to save your current work in a
separate `.recovery.pstg` file and shows its full path. The previous project
file remains unchanged and the editing session stays unsaved. Open the file
shown in the message with **File → Open**, then use **Save As** to create a
normal project once the reported issue is resolved. If a referenced resource
was already missing, find the original file and restore the link.

If a regular save reports scene repairs, reopen the saved project to continue
editing with the repaired scene. The diagnostic log lists the repairs.

## Export MVR

1. Choose **File → Export MVR...**.
2. Choose a destination; the suggested filename uses the project name when available.
3. Export and check the result in the receiving application.

[Preferences](preferences.md#mvr-import--export) offers a truss-geometry compatibility option. Project symbols saved in PSTG are not exported into MVR or embedded GDTFs.

Screens created in Perastage keep their editable width, height and depth when exported and imported again. Leave **Omit extended UserData** unchecked to retain the link to the original primitive. If the link is missing, Perastage can still recognize its own unchanged cube resource. Other screen models keep their imported geometry.

Normal export always uses canonical MVR, matching `scene.mvr` saved in PSTG for the same scene state. To create an alternate file, enable **Use compatibility export for this file** in the export dialog and choose the representation. The saved preference suggests that choice; it does not enable compatibility export automatically. Direct Geometry3D expands truss Symbol/Symdef references without changing the project scene or its identifiers.

After a successful import, the summary shows fixture and DMX counts, repairs,
and unresolved profiles. It closes after ten seconds unless an error requires
review. Interact with the report or choose **Details** to keep it open and
read individual messages. Fatal errors still stop the import and preserve the previous scene. Cancelling the GDTF queue keeps the original MVR profiles or the existing fallback.
