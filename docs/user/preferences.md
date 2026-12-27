# Preferences

Open **Edit → Preferences**. Switching categories retains pending edits. **Apply** saves without closing, **OK** saves and closes, and **Cancel** discards changes since the last Apply.

## General

- **Language:** choose the interface language; restart Perastage to apply it.
- **Units:** choose distance and weight units. Unit changes apply immediately.
- **Updates:** **Check on startup (recommended)** checks at most once every 24 hours. You can suppress reminders for a specific version. **Manual only** disables startup checks; **Help → Check for Updates** still checks on demand.

For direct installations, GitHub notifications cover stable major and minor releases only. The Microsoft Store edition uses Store updates instead. **Help → Check for Updates** opens the Store or offers its official web listing if the app cannot open.

Choose Italian or Brazilian Portuguese in **Language** and restart to switch both the interface and offline Help.

### Cache

Choose a preset, enter a custom size in MiB, or select Unlimited. The default is 5 GB. LRU removes entries unused for the longest time. FIFO removes the oldest entries by creation date. Both aim for about 90% usage after cleanup. Stop caching keeps existing entries and skips writes that would exceed the limit. Apply also enforces a lower limit immediately. Limit warnings go to the log and can be turned off.

**General → Cache** shows the read-only cache location and current disk usage.
**Open Cache Folder** opens the folder in your system file manager.
**Clear Cache...** asks for confirmation and immediately deletes regenerable
Perastage caches, independently of Apply, OK or Cancel. Geometry is rebuilt as
needed; the GDTF catalog downloads again when online. Configuration, logs,
credentials, libraries, GDTF files, dictionaries and projects are preserved.
If some files cannot be deleted, Perastage reports the failure and updates the
shown size. Persistent caches live under the per-user application data directory
in `cache/`, rather than beside source assets.

## Import

**Rider Import** controls **Auto patch after import**, automatic layers by position or fixture type, and default LX heights, positions and margins. Distance fields follow your unit settings. See [Create from Text](create-from-text.md).

## Viewer

### 3D Viewer

Choose the rendering presentation and **Performance → Model detail**:

- **Standard** (default) displays available geometry first and prepares reduced detail while idle.
- **Low** simplifies heavy models more aggressively and always uses navigation proxies.
- **High** shows all available authored detail.

**Use a simplified proxy while navigating** is enabled by default in Standard and automatic in Low. High preserves full static detail; you can disable its navigation proxy for full-detail inspection. Available proxies temporarily simplify unselected fixtures during fast navigation, then restore the chosen detail. Large scenes fill in progressively so you can start navigating before every model is ready. Apply changes on the next redraw without reopening the project. Source geometry, GDTF resources, 2D symbols and exported geometry remain unchanged.

During loading, the bottom-left status bar shows completed resource requests, the total and a percentage. New geometry appears automatically, without moving the camera. Loading pauses during navigation and resumes from the same position afterwards. A separate preparation message covers navigation proxies; **Ready** appears after the final scene update. If a resource is unavailable, the status bar points to the Console when loading finishes.

Closing the application pauses viewport work before asking whether to save. **Cancel** resumes pending loading; confirming the close discards remaining runtime preparation.

### Selection & Movement

**Invert vertical panning in 2D Viewer** reverses vertical mouse panning in
standalone orthographic views. It starts off. Dragging objects and zooming keep
their usual directions.

Choose which object types move their containing root group during mouse, Console and Magnet transforms. Grouped trusses move their group by default; fixtures, supports and scene objects move independently. Direct group selection moves the group. Table edits affect only the edited object.

**Show anchor references while moving or inserting elements** displays compatible Magnet anchors during movement or insertion. These guides are not scene or export content. Changing movement preferences does not change the project's hierarchy or mark it as edited.

### Focus Points

**Automatic focusing** defaults to **Conventional fixtures only**. This mode
aims fixtures that have suitable virtual Pan or Tilt and excludes any fixture
with physical DMX Pan or Tilt. **All compatible fixtures** also evaluates
physical articulation. **Disabled** restores the authored view while keeping
the Focus Point assignments.

**Rotate complete fixture model when suitable articulation is unavailable**
is off by default. It requires a reliable Beam direction and may rotate
mounting components. It cannot extend a fixture's physical movement limits.

**Focus lines** can be hidden, shown for selected fixtures and points, or
shown for all visible links. Amber marks a link where the beam is not known
to reach the target. Lines are viewport guides. Technical symbols keep
their installation orientation. Object Properties shows aiming status and
angles under **Focus orientation**.

MVR and PSTG retain the original installation matrices, GDTF and Focus
references. Perastage computes the pose when displaying the scene. Other
applications may interpret the same Focus Point differently.

## Interface

### Tables

Open **Preferences → Interface → Tables** and choose Fixtures, Trusses,
Supports, Objects or Layers. Tick the columns to show, use **Up** and **Down**
to change their order, and enter a width in logical pixels. The preview
shows the visible headers. Keep at least one column visible. Layers always
show their name.

Use the selector above the table to switch presets immediately. The gear
opens the same editor and provides **Save as Preset**, **Manage Presets**
and **Reset to Defaults**. **Default** restores the original presentation.
**All** shows every column. **Essential** and the other factory presets
offer shorter layouts for specific tasks.

Keep up to five named presets per table. Edits to a saved preset produce
a **Custom** working layout. Use **Update preset** to replace the saved
snapshot, or **Save As** to keep a separate copy. Switching presets replaces
the working layout. Reset restores Default and keeps saved presets.
Table presentation follows your user preferences across projects. Print
and CSV selections remain independent, including for hidden columns.

### Print Table

Choose **File → Print Table**. The active Data View is checked initially. Select one table to choose and order its columns, or check several tables for one combined print preview. **Select All** prints Fixtures, Trusses, Supports, Objects, Focus Points, Video and Dimensions together.

Printing multiple tables includes all rows and exportable columns. Each table starts on a new page. Wide tables continue in groups of up to six columns, repeating the first column to help identify each row.

### Export CSV

Open **File → Export CSV**. The active Data View is checked initially. Select one table to choose and order columns, then edit the suggested filename in the Save dialog. Multiple tables use all exportable columns and all rows, including unselected objects and objects hidden in the viewport. **Select All** includes Fixtures, Trusses, Supports, Objects, Focus Points, Video and Dimensions.

Choose a directory for multiple files. For example, `Aurora Tour.pstg` produces `fixtures_Aurora Tour.csv` and `video_Aurora Tour.csv`. Unsaved scenes use `untitled`. Files use UTF-8 and commas. Empty tables contain headers. Review the list of existing files before replacing them. A failed file is reported separately from the completed files.

## Formats

### GDTF resources

GDTF preferences manage Share credentials. Perastage automatically stores
fixture-wide Top/Front/Side/Bottom symbols in PSTG. Save the project to retain
generated symbols and user overrides; they do not become GDTF or MVR resources.
The Fixture Editor inspects authored SVGs per Model and preserves their bytes
and offsets. Explicit physical-property edits remain available.

### MVR Import / Export

**Automatically close the GDTF download window when finished** is off by
default, including for existing installations. After downloading, the queue
keeps its final statuses, colors, progress and summary visible until you click
**OK** or close the window. The import then continues. Enable this option to
continue automatically when the queue finishes. During downloads, **Cancel**
or the window close button requests cancellation; completed downloads are kept
and remaining fixtures use the existing fallbacks. This preference is saved
across restarts and is independent of GDTF Share credentials.

**Truss geometry export mode** offers:

- **Standard MVR representation** (default): preserve imported symbol references where possible.
- **Direct Geometry3D for truss symbols:** expand truss symbol references for receiving applications that need direct geometry.

Both write MVR 1.6-compatible output. Project saves keep the standard representation. Import choices are described in [Opening MVR Files](opening-mvr-files.md).

Normal export always uses canonical MVR, matching `scene.mvr` saved in PSTG for the same scene state. To create an alternate file, enable **Use compatibility export for this file** in the export dialog and choose the representation. The saved preference suggests that choice; it does not enable compatibility export automatically. Direct Geometry3D expands truss Symbol/Symdef references without changing the project scene or its identifiers.
