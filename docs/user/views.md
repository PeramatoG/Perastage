# Views

Use 3D to check spatial relationships and orientations, and 2D to check plans, positions and readability. Show hidden viewer panes from **View**.

## Scene Navigator

Open **View → Scene Navigator** to show the dockable panel. **Layers** keeps the
existing layer visibility and active-layer controls. **Classes**, **Groups** and
**Positions** each have a search field and an **Actions** menu. Searching only
changes the rows in the panel. Group search keeps matching rows' ancestors.

Each tab has icon buttons to add, rename, delete and open **Actions**. In Groups, the delete button ungroups and keeps the objects. Choose **View Members...** in Actions to see names, types and UUIDs. A group summary also includes members of nested groups.

Use **Assign Scene Selection** to assign an MVR class or hang position. Select
**Unclassified** or **Unassigned** to clear that relationship. **Select Members**
replaces the scene selection with the editable members. Names can repeat, so
check the UUID shown for the selected definition. Reassign or clear members
before deleting a definition. Retained MVR references can prevent deletion.
In Data Views, choose the **Organization** preset to show **Class** and
**Parent Group**. Double-click **Class** or **Hang Pos** to assign it by UUID.
**Parent Group** shows the immediate parent.

The group menu separates selecting a group, selecting its direct children
and selecting descendant objects. **Ungroup** keeps the contents in place and
promotes them to the group's parent. **Remove Scene Selection from Groups**
moves the selected objects out to their layer at the same world positions.
Group edits keep objects on their current layer.

Rigging calculates totals separately for each position UUID. If legacy data
is ambiguous, affected totals are unavailable and automatic loads are left
unchanged. Use **Resolve Extra Weight…** in Rigging to assign a legacy extra
weight to one position. Existing manual loads are preserved.

Double-click a cell in the Active layer column of the Layers tab to choose
where new objects and dimensions are placed. A green check identifies the active
layer independently of highlighted rows. Single-clicking or clearing the selection
keeps the active layer.
Deleting the active layer restores **No Layer**. **No Layer**
is a valid destination. Ctrl/Cmd-click or Shift-click to select several layers
without changing the creation layer. Delete removes those layers and their
contents together. Locked layers and No Layer are protected. Undo restores the batch.

Double-click a fixture in either viewer to edit its name, layer, ID and address
in one step. Moving a grouped fixture to another layer requires confirmation.
Right-click fixtures in either viewer or the Fixtures table for **Replace fixtures...**.

In Layers, **No Layer** stays first. Use the Layers action menu to **Show all layers** or **Hide all layers**, including No Layer. Both actions can be undone.

Use **Show entire scene** from the action menu on any Navigator tab to also clear the Summary fixture-type filter. **Hide entire scene** hides all layers.

Use the eye in **Visible** to show or hide a layer. Use the padlock in **Editable** to lock or unlock it. The name is dimmed when the layer is hidden or locked. Both controls are also available from the layer’s context menu.

Layers, Classes and Positions show separate **Visible** and **Editable** controls on real definitions. The Actions menu on each tab also applies changes to the whole dimension or the entire scene. Showing the scene clears the Summary fixture-type filter. Unlocking the scene leaves visibility unchanged. Interactive viewport filters are separate from visibility authored in a Layout.

Visible and Editable are the first two columns by default in Layers, Classes and Positions. The eye in **Summary – Fixtures** controls fixture-type visibility. Visible locked objects can still be selected and inspected. They have no movement gizmo, and Position Tool shows their coordinates as read-only.

In Groups, use the eye and padlock beside the selected group’s details. They change the group’s own flags. The details identify any inherited restrictions. Summary rows such as **Unclassified** and **Unassigned** leave the access cells empty.

## Editing table selections

Select a dimension row to open **Object Properties** and edit its font,
point size and colors. The measured distance column shows the current project
unit in its header. The annotation can display a different unit on the drawing.

Select rows and activate the cell to edit the selection together. In **Dimensions**,
a distance edit keeps each first point and moves its second point along its own
measured direction. Activate a layer, color, font or choice cell to change that
setting. Protected targets prevent the whole edit. Use **Undo** once to revert it.

In **Focus Points** and **Video**, activate a name, layer, class or world transform
cell to edit modeled objects. Use **Inspect** for device-specific settings and
retained source records. Numeric fields support relative input such as `++1`
and ranges such as `1 thru 5`. Function fields keep these expressions as text.
In Supports, **MVR Function** is independent of the **Hoist function** classification.

## Focus Points and Video

Open **Focus Points** or **Video** in **Data Views**. Use **Add**, **Add
screen**, or **Add projector** and place the object in the active viewport.
The square action buttons show their names on hover. In **Focus Points**,
click a marker in either viewport to select it. Drag the marker to move it
with **Drag Move** enabled and the point unlocked. The markers save as
geometry in the project and travel with exported MVR files. A new screen has a 2 × 1.125 m
face and a 50 mm depth. Use **Object Properties** to edit the name, world
transform, class or layer. Existing ordinary scene objects stay in **Objects**.

Select one or more fixtures and open **Object Properties → Organization →
Focus Point** to assign an existing point or choose **None**. The assignment
is a reference for interchange and leaves fixture positions, rotations and
DMX values unchanged. The **Focus Points** table shows how many fixtures link
to each point. **Select linked fixtures** selects its fixtures. Deleting a
referenced point from that table asks before clearing the links. Protected
dependent fixtures prevent the deletion.

Use **Edit video sources** to edit standard source metadata or projector
projections. Choose a File source to copy a media file into the project's
resources. NDI, CITP and capture-device names are stored as metadata. Video
devices are for planning and file exchange, with no media playback. Complex
imported devices can be marked **Retained (read only)**. Inspect their source
record in **Video**. They are kept in MVR and project files, including their
authored child structure. The Video table does not calculate patch footprints.

## Place an element at exact coordinates

While a single new element follows the pointer in 2D or 3D, type its absolute
X, Y and Z coordinates in the current distance units. For example, enter
`-6, 3, 12` and press **Enter**. Use semicolons with decimal commas, as in
`-6,5; 3; 12`. The entered position ignores snapping. Correct invalid input
in the field. **Escape** clears the field. Press **Escape** with an empty
field to cancel placement. For repeating tools, the next copy follows the pointer.

## Object Properties

Press **Alt+Enter** or open **View → Object Properties** in the 2D or 3D workspace. Select objects
from a viewport, a Data View or Scene Navigator. The pane starts hidden. You
can dock it, float it or close it. Perastage remembers its visibility,
placement and collapsed sections as personal settings. Layout Mode keeps its
own Properties pane.

Edit names and world positions for fixtures, trusses, supports and objects.
The Transform section groups X, Y and Z together and shows Roll, Pitch and
Yaw on a separate row. Enter applies a typed value and Esc discards a draft.
Use the arrows beside a field to step by 0.001 m, 0.01 ft or 1°. Position
arrows move each selected object by the same amount, preserving offsets.
Rotation is editable for one object. Choose a Class or Hang Position from
its drop-down list when available. Duplicate names include an identifier so you can choose the
correct definition. For one editable fixture, open **DMX and GDTF** to select a
mode and edit the universe and channel in one row. The arrows adjust each
address component independently. Enter 0 in either field to unpatch the primary
address. Channel count follows the selected mode and is read-only. Use the
arrows beside **Fixture ID** and **Unit Number** to step each identifier
independently. The **Layer** list moves one selected object to a different
layer while keeping its world position. Moving a grouped object asks before
removing it from the group.

Use **Physical and Rigging** to edit fixture power and weight. Weight follows
the selected mass units. In **Appearance**, pick a type color or a fixture's
individual MVR color filter. The panel asks before applying power or weight
to other fixtures of the same type, or type color to fixtures of the same
type and mode. Shaded text fields are read-only.

Multiple selections show common fields and identify mixed values. Entering a
new shared value edits the whole selection in one Undo step. Group rows are
available for inspection. Locked objects remain readable, and a selection that
includes a protected object cannot be edited as a batch. Read-only fields and
unavailable resource values indicate what the current project can provide.

## Navigate and review

In 3D, drag to orbit, Shift-drag or middle-drag to pan, and use the wheel to zoom. Right-click and choose **Render style** for a different presentation, including type, layer or universe coloring.

In 2D, drag empty space to pan and use the wheel to zoom. Select scene elements to cross-check their rows in Fixtures, Trusses, Supports and Objects. Double-click a cell within a multi-selection to edit that column for the selected rows.

## Context menus

Right-click a scene element for its supported actions. Fixtures offer **Edit
Fixture...**, **Edit DMX Patch...**, selection by matching type or position and
**Position Tool**. Trusses use the existing truss editor; supported primitive
objects offer their existing editor and model conversion where available.
Supports in 2D offer applicable selection actions and the Position Tool. The
**Supports** table includes all MVR supports, including hoists. The summary groups
them by their MVR function and lists supports with no function separately.
**Supports** and **Supports Weight** in Rigging are totals for all supports in
each position. Hoist load distribution is available separately.

Right-clicking an already selected element preserves the complete selection and
its order. Individual editors act on the clicked element. Group, Ungroup,
**Duplicate** and Delete use the current selection. Choose **Duplicate** to
copy the selection and start placing it in that viewport. Click to place the
copy or right-click to cancel placement. Right-click an unselected element to
select it with the current group behavior. The active table limits picking
unless **Cross-table Actions** is enabled.

Empty-space menus preserve selection and keep type/position selection shortcuts.
3D also retains **Render style** and **Export image...**. Escape dismisses a menu
without editing the scene. A drag does not open a menu. During continuous
placement or line-point selection, right-click cancels the active operation.
Patch edits validate the address, preserve DMX break assignments and undo as one
operation; cancelling an editor or accepting unchanged patch values adds no Undo
entry. Camera-only Layout view editors do not expose scene context editing.

## Position Tool

Open **View → Position Tool** in either the 2D or 3D workspace. Dock, float, resize or hide the same panel; its placement and visibility are saved with the workspace. With no selection, the coordinate fields are disabled.

The three axis fields share one flexible row in a compact-height panel. The panel is shown by default below Summary in the right sidebar in 2D and 3D. The arrows beside each axis move every effective target by 1 mm per click in metric units or 0.01 ft in imperial units, preserving mixed values and stored precision. Each click is undoable.

X, Y and Z are absolute world coordinates of the insertion point. Edit one field and press Enter or leave the field to apply it; the other axes, rotation and scale stay unchanged. Escape cancels an uncommitted edit. Each completed edit is one Undo step. Invalid or empty input does not move anything.

For multiple selections, shared coordinates appear normally and mixed coordinates are empty. Entering a value assigns that absolute coordinate to every effective target independently. Grouped children follow **Selection & Movement** preferences.

Small red squares mark the effective insertion points in the interactive 2D viewer in Top, Bottom, Front and Side views. They stay the same screen size and are excluded from captures, printed layouts and exports. There are no markers in 3D.

Distance units follow **Preferences → Units**: metres with three decimals, or the existing imperial feet format. Unit suffixes and feet/inches input are accepted. Display rounding does not change stored positions.

## Move and select

- **Drag Move** enables left-button dragging of scene selections; it is disabled by default.
- **Axis Lock** constrains movement. Disabling it allows free 2D movement or movement on a camera-facing plane in 3D.
- **Local Axes** changes viewport transform axes.
- **Magnet** snaps compatible anchors while moving or inserting elements.
- In 3D, hovering and clicking consider only the active table’s category by default. For example, a truss crossing a fixture on screen cannot intercept a pick in Fixtures.
- **Cross-table Actions** allows viewport tools to target object types beyond the active table; it is disabled by default.

Grouped movement follows [Selection & Movement preferences](preferences.md#selection--movement). Review the final position in both views and use Undo if needed.

See [Shortcuts and Command Bar](shortcuts-and-command-bar.md) for keyboard, mouse and Console input. For printable pages, use [Layouts and PDF](layouts.md).

## Fixture labels

Right-click an editable fixture in 2D, 3D or the Fixtures table and choose **Edit Fixture Labels...**. Right-clicking a selected fixture keeps the selection. In a Layout view editor this changes only its local presentation. You can also open the editor in 2D View settings.

**Auto Zoom** fits the symbol and visible text, including outlines. Turn the wheel over the preview to zoom around the pointer or drag with the middle button to pan. Either gesture disables automatic fitting. **Fit View** frames everything once. Check **Auto Zoom** to resume fitting after edits. The camera freezes during a label drag. Only dragging the selected label with the left button changes its offsets.

Press Enter in a numeric field to update the draft and keep editing. Set **Rotation** separately for each field and view. Positive angles rotate counterclockwise about the aligned anchor after applying offsets. Negative and fractional degrees work too. Older Bottom views inherit Side until customized. Perspective highlights use Top angles in screen space.

Choose **Project defaults** or **Selected project fixtures**, then choose Top, Front, Side or Bottom and check the fields you need. The preview uses a resolved project/GDTF symbol when available; a marked placeholder appears otherwise. For multiple fixtures, the preview shows the first fixture and edits affect the whole selection.

The list groups fields by identity (name, Fixture ID, MVR Fixture ID, unit number,
type, manufacturer, category), DMX (address, mode, footprint), organization
(layer, class, immediate group, hang position, focus point) and technical data
(function, color filter, weight and power). Only the three original fields inherit
legacy visibility. Select a row to style it and check the box to display it.
Missing values leave no text. A linked Focus Point can be hidden and still named.

Fixture ID keeps the numeric selection ID. MVR Fixture ID shows the source text.
Footprint uses the validated primary break of the selected mode. **Function**
is editable for unlocked fixtures in Properties and as an optional Fixtures
column. Color Filter shows the authored MVR color in hex, independent of the
plan color. It does not identify a commercial gel.

Layout profiles override project styles. A viewport can override the profile and
then override individual fixtures. New fields require a version 5 presentation
reader. Keep a backup before using extended styles with older releases.

Each field supports visibility, Regular or Bold in PerastageSans, Noto Serif, Source Sans 3 or Noto Sans Mono, fractional scene-metre sizes, color, a symbol-bound anchor, alignment and numeric X/Y offsets. Each field has an independent outline switch, color and thickness in scene metres; preview, viewer and PDF use the same positioned glyphs. The on-screen halo and PDF outline follow those glyphs. New styles default to a 0.004 m radius. On screen this maps to a one-framebuffer-pixel halo, independent of zoom; larger values proportionally increase its screen weight. The editor preview uses the same pixel policy, including high-DPI conversion. PDF keeps the authored physical radius in scene metres. Saved thickness values are retained. Fixture names keep the traditional break after every two space-delimited words, including after moving or styling the Name field; this compatibility rule is currently fixed. Changing only an ink property preserves the displayed position and the full stored offset precision. Positive Y moves upward. Drag the selected text in the preview to position it; Escape cancels the gesture. White/dark backgrounds affect only the preview, with display-only light contours on dark backgrounds. **Apply** updates the visible 2D viewport while the dialog stays open and commits one Undo step; **OK** applies and closes; **Cancel** discards edits since the last Apply. **Reset to Default** clears the current scope's overrides: selected fixtures inherit project defaults, while project defaults return to the existing legacy configuration. Apply the reset to keep it.

Open the font picker and hover or use the arrow keys to preview a family.
Click or press **Enter** to put the font in the draft. **Escape** or an
outside click restores the draft's previous appearance.

Opening the editor does not modify settings. Choose a bundled or compatible
installed family and use Bold or Italic where the face is available. The editor,
2D viewport and Layout share the glyph positions and outlines. Sizes remain
in scene metres. The preview fits its own frame, so its on-screen magnification
can differ. PDF export reports any required font substitutions. See
[Installed fonts and portability](layouts.md#installed-fonts-and-portability)
and [reusable fixture label styles](layouts.md#reusable-fixture-label-styles).

## Align scene objects

Use the shared **Alignment** toolbar in the 2D or 3D scene workspace. Select at
least two effective scene targets in a viewer or in the scene tables. Choose
**Extents**, **First selected** or **Last selected**, then click **Align Top**,
**Align Bottom**, **Align Left**, **Align Right**, **Center Horizontally** or
**Center Vertically**. First/last refers to selection order across object types;
the reference stays fixed. Removing and selecting an object again makes it newest.
A rectangle adds objects in the direction you drag. Imagine a line perpendicular
to your drag moving across the screen. Each object joins the selection as the
line crosses its projected centre. Reverse the drag to reverse the sweep.
In tables, ranges follow the displayed rows from the starting row to the end
of the range. Sorting afterwards keeps the existing selection order.

In 2D the X, Y and Z indicators follow the view (XY for Top, XZ for Front and
YZ for Side). In 3D select one axis to move along it or two to move in that
world plane. With none or all three selected, free drag follows the screen.
The separate Axis Lock option still chooses the drag direction automatically.
Turn it off for free dragging. Magnet skips snaps outside the allowed axes.
If a plane is edge-on, orbit before dragging. Alignment always uses a plane,
starting with XY and retaining the last plane when the toggles do not specify
one. Standard views also set the alignment plane unless two axes are selected.
Alignment preserves the third coordinate, rotation and scale.

3D panning uses the depth under the pointer at the start of the gesture,
falling back to the camera target over empty space.

Groups follow the same movement preferences as dragging; a group and its selected
children are never moved twice.

Choose **Align using geometric bounds** (default) to align physical edges and
centers, or **Align using insertion points** to align object world origins. These
two icon buttons are mutually exclusive and work with every reference and plane.
With First/Last references and insertion points, Left/Right/Center horizontally
produce the same result, as do Top/Bottom/Center vertically.
With Extents, edge operations use the minimum/maximum selected point coordinate
and center operations use their midpoint. A promoted group uses its own world
origin, moving its descendants together. Insertion-point alignment needs no model
geometry; it is an explicit choice, never an automatic fallback for missing bounds.

One changed alignment is one Undo step. Repeating an already satisfied operation
creates no history. In geometric-bounds mode, missing physical geometry cancels
the entire operation; see diagnostics for the affected UUID/resource. Dummy hoists without physical geometry
cannot be aligned by extents. Layout alignment is not included.

## Persistent dimensions

Open **Dimension Tool** beside the two measurement tools in the 2D toolbar. The main button uses the last type, initially Aligned. Its arrow and **Tools → Dimensions** offer Horizontal, Vertical and Aligned dimensions, **Manage Dimensions…**, and **Create Dimension from Measurement**. Click the two endpoints, move to set the line offset, and click to confirm. Hold Ctrl when placing endpoints to snap to a scene item’s centre. Press Escape to cancel.

Use **Manage Dimensions…** to open the Dimensions table, including hidden entries. Select a row or pick the visible annotation in either viewer while the Dimensions tab is active or Cross-table Actions is enabled. In 2D, drag either endpoint handle, move the dimension line with the centre handle, or drag from the text or an extension line to move the entire annotation. In 3D, select an annotation and edit its coordinates in **Object Properties**. Entering a measured distance keeps the first point and adjusts the second within the measurement plane. Coordinates and appearance can also be edited in the table or Properties. Mixed values are shown explicitly. Copy, paste, duplicate and delete support native dimension selections, with one Undo step per accepted change.

Top measures XY, Front measures XZ, and Side measures YZ. Horizontal and vertical dimensions use one axis. Aligned dimensions use the projected distance between both points. Moving or deleting an object used for snapping leaves the endpoints in place.

New dimensions use the active layer. Reassign them in the table or Object Properties. Locked layers protect edits. Toggle dimension rendering independently through **Show Dimensions** in 2D, **View → Show Dimensions in 3D**, and each Layout viewport. Visible dimensions are included in applicable vector PDFs, and PSTG saves the annotations with the project. MVR exchange omits them.
