# MVR / GDTF Inspector

Open **View → Layout Views → MVR / GDTF Inspector** to examine the current project's snapshot. Inspection is read-only: it does not modify the project or the inspected file, change project selection, or mark the project as edited.

Hover over the square action buttons to see their names. Drag either vertical
divider to allocate more space to the XML source or preview.

## Choose what to inspect

- The current-project view is a snapshot, not a continuously updating scene. Use **Refresh** after editing to capture the latest project state.
- Use **Open external...** to inspect an external `.mvr` or `.gdtf` without importing it.

## Create a GDTF

Choose **File → New GDTF** in the project or the GDTF editor. **Ctrl+N** starts a definition in the editor and a project in the main window.

1. Choose a starting profile. **Passive device** has no DMX channels. **Generic 1ch Dimmer** uses offset 1. **Generic Dimmer + RGB** adds red, green and blue at offsets 2, 3 and 4. Check these mappings against your fixture before patching it.
2. Enter the names and positive box dimensions in the units shown. Set dimensions here before creating the definition. Leave weight blank for unknown or enter zero for a known zero. Power stays unknown until the definition includes electrical wiring.
3. Choose **OK** to open an unsaved definition in a separate editor. Review it and choose **Save** to create the file. Use **Add Fixture** or **Replace Fixture** to assign the saved file in a project.

To base a new type on an existing one, open the saved GDTF and choose **File → Duplicate as new type**. The new type gets its own ID and retains the resources and previous revisions. Save it to a different file. Choose **Save As** to keep the same type ID.

## Edit a standalone GDTF

Choose **File → Open GDTF** or use **Open with → Perastage** in your file manager. Opening a definition leaves your project and recent projects alone. Dropping a GDTF on the viewport still inserts it into the scene.

1. Review the type ID, version, thumbnail and model in **Overview**. Turn off **Preview** to make more room. Choose a part to inspect it in isolation.
2. Select a mode in **Modes and channels** to inspect its footprint and DMX mappings. Browse wheels and symbols under **Visual resources**. Changing the inspection mode leaves the definition unchanged.
3. Edit the type name, manufacturer, short and long names, description, weight or input watts under **General / Physical**. Unknown weight and power are distinct from zero. Input power requires an unambiguous electrical target. A lamp's emitter power does not establish device input.
4. Choose **File → GDTF validation** to check a draft. **Revisions / Validation** shows findings for the opened file and its history. Use **Reset changes** to undo the draft.
5. **Save** updates an external file. **Save with backup** keeps the previous file beside it with a `.bak` suffix. Move an existing backup first. **Save As** copies the same type and keeps its ID. Use a separate external destination for protected, extracted or read-only resources. If another editor changed the file, reopen it before editing again.

Use **Edit Fixture** or **Edit Truss** for project changes, including shared revisions and fixture variants. The standalone editor never assigns its changes to project instances.

## Browse MVR and GDTF content

You can expand folders in **Package** while inspection continues. Resource
previews and scene details become available when analysis finishes. Switching
tabs does not restart the analysis.

For MVR, navigate the package tree to inspect archive entries, or use the scene tree to examine scene objects and their names, types and UUIDs. Activate an embedded GDTF to open its fixture definition, then return to the parent MVR.

For GDTF, review FixtureType identity, physical information and revisions. Select a DMX mode to inspect its channels, functions and sets. Review wheels, slots, filters and resource references in the detail pages.

## Source and preview

Select a package resource to examine its source or preview. XML and plain text appear in **Source**; SVG offers XML and a rendered preview. Supported images and GLB/3DS models appear in **Preview**. Unsupported or oversized resources remain listed with a preview status.

Use source search, folding and copy controls to examine XML. Large documents may start with a bounded view and offer an explicit action to load the complete text. Drag pane dividers to give navigation, source, details or preview more room.

## Issues and diagnostics

**Issues** groups reported problems; **Diagnostics** provides more detail for investigation. A preview limitation alone does not mean the file is invalid. The Inspector does not repair packages or download missing resources. Use the normal editing workflows for corrections, or [export a diagnostic report](troubleshooting.md#logs-and-diagnostic-reports) when reporting a problem.

## Editing a fixture

In **Edit Fixture**, use **Fixture instance** for the selected fixture’s name, patch, transform, layer, position, group, class and focus point. FixtureID keeps text such as `LX-007`. Edit FixtureIDNumeric, Unit Number, Custom ID and Custom ID Type separately. The visual color is a project preference independent of the MVR color filter.

Choose the assigned file and mode on the instance side. Apply a file change before editing the definition. Browsing other modes and channels leaves the assignment intact.

**GDTF definition** shows how many fixtures use the file. Changing the description or weight updates all of them by default, including fixtures in different modes. Select **Create variant for this fixture only** to give the selected fixture a separate definition. Review the differences and affected count before confirming. Perastage writes a project copy and keeps the original file. Undo restores the previous assignment.

## Fixture planning power

Fixture power is the maximum input consumption used for planning. A missing value
appears as **Unknown** in Edit Fixture and **—** in the table. An explicitly declared zero stays
zero. Beam power is informational and never substitutes for missing input power.
The GDTF overview shows the electrical source and informational Beam total. Review
Issues/Diagnostics for ambiguous inputs, conflicting declarations or Beam totals
above declared input.

To correct input power, open **Edit Fixture → GDTF definition**. Check the source
and diagnostics, enter the verified watts and review the affected fixtures.
Choose a variant for a single fixture. An existing, unambiguous electrical input
is required. If the field is locked, check the wiring in the source definition.
The table and Object Properties show the GDTF value for comparison.

**Older projects** may show different totals. Perastage ignores manual watts
stored in older projects and MVR metadata. Saving drops those values. Keep a
copy of the original project if you need to consult them. MVR export uses the
assigned GDTF definition.

## Fixture Editor previews

In the Fixture Editor, Preview starts with **All fixture**. Select a Geometry
to inspect its subtree in Solo mode; repeated Model instances remain separate
choices. The GDTF thumbnail below it supports canonical root PNG and SVG.

On Symbols, select a **Standard GDTF** Model to see its exact Top/Front/Side
resources, dimensions and PrimitiveType. Tooltips show paths, insertion offsets
and diagnostics. A present resource may have an unsupported preview. The
independent **Perastage project (PSTG)** group shows fixture-wide
Top/Front/Side/Bottom, with distinct provenance for user overrides. Opening these
previews and generating project symbols preserve authored GDTF resources.
