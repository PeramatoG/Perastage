# Perastage 1.8.0

- Layout PDF printing reuses equivalent vector geometry within each view and shows progress in the status bar.

- Malformed GLB geometry fails safely. Model textures are restricted to local resources and GDTF Share transfers require HTTPS.
- MVR-xchange explains network exposure and clears published revisions when stopped.

**Already using Microsoft Store?** Update through [Microsoft Store](https://apps.microsoft.com/detail/9NM4CFTK4H6Z).
Do not install the standalone Windows installer to upgrade a Store copy,
even if 1.7.0 shows a GitHub notification.

- Print one, several or all seven Data Views in a single preview, including Focus Points, Video and Dimensions.
- Export one or several Data Views as CSV, including Focus Points, Video and Dimensions. Multiple tables share a destination folder and a single overwrite prompt.
- Create from Text skips numbering instructions such as `101 en adelante:`, assigns named Positions and handles large Auto Patch groups more efficiently. Review suggested profiles and DMX modes before confirming.
- Build and organize fixtures, stock trusses, native pipes and video screens in the open project through experimental live CLI and MCP tools. Preview asset choices before applying them and patch the resulting UUIDs separately.
- Add lighting pipes as editable trusses from Add Truss or Create from Text. Resize each pipe independently in Trusses. Stock runs retain their requested span when library lengths differ.
- Copy local MCP configuration for Codex, Claude Desktop, VS Code, LM Studio or generic JSON. Windows Store packages support experimental MCP launch through the CLI execution alias.
- Standalone desktop packages now include the experimental local MCP adapter. Live CLI and MCP access starts disabled on every launch, including upgrades. Pair one trusted client under Preferences → Interface → External Control. Start read-only, grant scene edits or GDTF Share and fixture imports separately, and revoke immediately. Copy the updated client configuration once and authorize again when switching projects. Offline CLI inspection remains available.
- Preview and replace fixture profiles by UUID from the CLI or MCP using a downloaded GDTF. A batch keeps the current selection and patch and takes one Undo step.
- Fixture selection, Properties and Position Tool now refresh together after external edits, Undo and Redo.
- Search the cached GDTF catalog, compare rider matches and download a chosen revision to the fixtures library through the live CLI or MCP.
- Inspect and edit DMX patches and fixture modes in the active scene from the CLI or MCP. Preview AutoPatch before applying it and review overlap warnings.
- Limit disk cache usage in General → Cache. Choose LRU, FIFO or Stop caching, change the 5 GB default or select Unlimited.
- Work in the scene while reviewing grouped MVR import findings. Open Details to inspect each message.
- Save and Save As show the current step and counts when available. Projects with many repeated symbols save faster.

- Choose Italiano or Português do Brasil in Preferences and restart for the translated interface and offline Help.
- Store installations open Microsoft Store from Help. Direct installations continue to check GitHub for stable major and minor releases.

- Type absolute XYZ coordinates during 2D or 3D placement. Double-click the Active layer cell to choose the creation layer independently of rows selected for bulk actions. Compact eye and lock controls distinguish hidden and locked scopes by color.
- Press Alt+Enter to reveal Object Properties. Select a dimension to edit its font and colors. Distance units appear in the table header.
- Focus Point and Video buttons and Position Tool use compact layouts. The label editor shows the same symbol contours as legends.
- Object Properties follows the selected object immediately after MVR import and when changing selections.
- The Inspector shows package folders while analysis continues and opens large resource lists faster.
- Selecting a catalog candidate loads its package modes immediately. Unused downloads are removed when the queue closes. Compatible profiles with a console lens annotation can now be suggested for review.
- Review a GDTF variant identified by family, manufacturer, mode and channel count. Numeric channel-count modes now prefer a native option over an explicitly named emulation. The queue preselects one equally supported match for review and lets you change it before accepting.
- Review GDTF Share matches when a console adds a packaging suffix or reports one fewer channel than the patch suggests. Consistent spacing across multiple universes now counts as evidence.

- Fixed 3D hover and selection when a diagonal truss overlaps a visible fixture. Picking now respects the active table before comparing depth.
- Pan at the picked depth in 3D, constrain drags with X, Y and Z, and optionally invert vertical panning in 2D.
- Delete several layers in one undoable step, and edit fixture names and layers by double-clicking. Replace fixtures from either viewer or the fixture table.
- Reopen recent projects, browse Inspector actions by icon and edit Rider positions in a compact grid.

- Review proposed GDTF revisions and numbered modes before applying them with OK.
  Share downloads restore encoded filename characters such as `@`.
- Preserve Focus Point and Video selection across native macOS table sorting.
- Edit selections in Dimensions, Focus Points and Video. Tables sort measurements by value and preserve text in MVR Function fields.

- See manufacturer, fixture and DMX mode together in the GDTF queue.
  Revision IDs appear in details. Model File and MVR exports use the
  original package name when available, with suffixes for collisions.

- Scroll through long lists of GDTF source conflicts. MVR matching keeps
  the embedded manufacturer even without a dictionary entry and logs
  catalog decisions in the application log.

- Review inferred DMX modes in the MVR download queue. Matching checks
  model variants, authored mode names and available patch space.
- Export a separate MVR without extended provider data for strict readers.
  Keep the PSTG project for recovery and application metadata.

- Search GDTF Share by model and long name, review revision provenance and
  choose matching preferences. The import queue batches results and reuses
  catalog evidence. Cache statistics run when the Cache page opens.
- Recover original embedded profiles before generating substitutes so their
  network geometries remain available. Imports respect disabled dictionary lookup.
- Keep fixtures editable when their GDTF is unavailable. Saving and exporting
  can now embed provisional cube profiles with the original references and
  modes. Check the warnings before patching or exchanging the scene.
- Review downloaded profiles separately from applied replacements. Repeated
  symbols and Layout legends reuse prepared data during scene setup and zoom.
- Layout keeps the previous view and legend visible during navigation. Zooming
  out reuses sharper previews, and automatic symbol updates refresh affected
  layouts together after preparation finishes. Layout rendering reports progress
  in the status bar without changing the mouse pointer. Text and images load
  before detailed symbols. Legends show temporary color markers while loading.
- Use the Layout toolbar to toggle snapping when moving or resizing frames.
  Resize individual frames from all four sides and corners, keeping the opposite
  edge or corner anchored.
  Set grid spacing for each page in Properties. The default is 2 mm.

- Choose from 19 fixture label fields, including MVR Fixture ID, hang position,
  focus, DMX mode and technical data. Edit Function in Properties or the optional
  Fixtures column. Additional fields start hidden.
- Right-click fixtures in either viewer or the table to edit labels. Rotate
  fields independently, press Enter to preview numbers, and use Auto Zoom,
  Fit View, the wheel or middle-button panning to position long labels.

- Filter each Layout view independently by layer, class, group, hang position,
  fixture type and category. Link fixture legends to a view or use custom
  filters. Add manufacturer, DMX mode and total quantities in preview and PDF.

- Imports and project loads detect incomplete archive resources before applying
  changes. Layout previews can regenerate when a saved preview cache fails validation.

- Perastage can close safely during update checks and PDF generation. PDF exports
  finish writing before replacing an existing file.

- Aim fixtures automatically at assigned Focus Points. Choose compatible fixture types in Preferences and show focus lines in the scene viewports. Original fixture placement and GDTF resources are preserved in saved and exported projects.
- Add scale labels and graduated bars for fixed and free orthographic Layout
  views. Both use the effective drawing scale, complete text and vector PDF
  output and dedicated toolbar icons. The 2D editor displays the effective
  scale as you zoom. Existing bars keep their paper length and update their
  tick values. Bar tick labels display at most two decimal places.
  Enable Two-sided to center zero without changing the paper length. Rotate
  tick labels vertically and place them above or below the bar.
- Regenerate incompatible Layout preview caches automatically on reopening
  and draw complete fixture geometry with black contours in Layout legends.

- Drop 3DS, GLB and OBJ models into either scene viewport. Drop a single TXT or PDF to review it in Create from Text.
- Edit width, height and depth at the top of Object Properties for a primitive video screen, including after exporting and reimporting an MVR. The viewport menu no longer offers Convert to Truss for screens or projectors. Dimension geometry and measured distances display to the nearest millimetre without changing annotation precision.
- Open the localized MCP instructions directly from Help in External Control preferences.
- Drop GDTF, MVR or PSTG files from your file manager into either scene viewport. Place fixtures in the receiving viewport, or open and merge projects through their usual dialogs.

- Scene rotation values now follow a consistent right-hand rule in tables,
  exports, properties and commands. Existing projects keep their physical
  orientation and MVR/GDTF interoperability. Displayed angles can change, and
  scripts using earlier rotation values may need updating.

- When a normal project save fails, Perastage attempts to preserve the current
  scene and layouts in a separate recovery project and reports its location.
  Fixed project saves blocked by recoverable GroupObject layer mismatches and
  corrected persistent IDs for new continuous placements.
- Fixture Summary follows the active table after layer updates. Replace Fixtures
  groups scene choices by resource and mode, reads project-embedded definitions,
  and validates existing patch assignments before replacing selected fixtures.
  Viewport clicks use the current hit target and position ranges follow selection order.

- Dock the **Scene Navigator** to manage Layers, Classes, Groups and Hang
  Positions. Use the icon toolbar to manage entries and open member summaries.
  Assign selected objects by UUID and select members explicitly.
  Data Views offer Class and Group columns in the Organization preset.
  Rigging keeps separate totals for distinct hang positions with the same
  name and identifies legacy weights that need a destination.
- **No Layer** stays at the top of the Layers list. Show or hide all layers
  from the Layers menu in one undoable action. Use Show entire scene to also
  restore fixture types hidden in Summary. The Layers table has separate eye
  and padlock controls for visibility and editability.
- Scene Navigator adds visibility and editability controls for Classes, Groups
  and Positions, with actions for each tab and the entire scene. Interactive
  2D and 3D views use inherited visibility for scene candidates and picking.
  Locked objects remain selectable without showing movement handles. The
  Fixture Summary uses the same visibility icons as the Scene Navigator.
  Use the eye and padlock in Groups to change the selected group’s access.
- Applying a scene lock during a drag cancels the unconfirmed movement. Saving
  or exporting MVR excludes unconfirmed placements. MVR merges check the final
  collision decisions and protected destinations before publishing changes.

- Select and drag editable focus points directly in both viewports from the **Focus Points** tab. Newly placed markers are included in project saves and MVR exports.
- Use the **Focus Points** and **Video** icon toolbars to place standard MVR focus points,
  screens and projectors. Assign focus points to fixtures and edit source
  metadata for supported video devices. Complex imported devices appear as
  retained read-only records.

- Open **View → Object Properties** in 2D or 3D to inspect the current scene
  selection. Edit names, positions, individual rotations, Class and Hang
  Position assignments, and a fixture’s DMX address and mode inline. The panel
  identifies mixed values and protected objects and remembers its layout locally.
  Position, rotation, Fixture ID and Unit Number have numeric step arrows.
  Edit layer assignment, fixture colors, power and weight in the same panel.
  Changes that affect multiple matching fixtures ask for confirmation.
- Direct coordinate and patch edits preserve authored transforms when an active
  drag is cancelled.

- Customize column visibility, order and width in the Data Views tables and
  main Layers pane. Use the quick selector or Preferences to switch factory
  layouts and save up to five named profiles per table. Table presentation
  follows your user settings across projects and keeps print and CSV choices
  independent.

- Layout Mode now has a compact page list and a dockable **Properties** panel.
  Edit paper settings, element frames in millimeters, and uniform Text Box
  formatting alongside the sheet. Existing editors remain available for
  specialized settings and mixed rich text.
  Shared appearance controls set outline color and width and support colored
  or transparent backgrounds for text, legends, and event tables. Selecting
  a Layout viewport keeps the standalone 2D scene settings intact.
  Compact controls include one-decimal millimeter fields, numeric step arrows,
  and the shared document font picker for text, legends, and event tables.
  Stacking order can be adjusted one position at a time in Properties.
  Properties follows the Metric or Imperial distance preference for paper
  dimensions, element geometry, and viewport centers.

- Right-click scene elements in 2D and 3D to open their existing editors, select
  similar elements, focus the Position Tool or apply supported selection commands.
  Existing multi-selection is preserved. Fixed missing 3D menus after mouse
  capture loss; drags no longer open menus. Quick fixture patch edits now validate
  DMX assignments and support atomic Undo/Redo.
  **Duplicate** copies the current selection and starts placement in one step.

- The **Supports** tab, summary and export dialogs now use MVR Support
  terminology for the general entity. Rigging labels identify totals for all
  supports. Existing print and CSV column preferences carry over.

- Fixed 3D repaints using another viewport's OpenGL context to prepare meshes.

- Choose PerastageSans, Noto Serif, Source Sans 3 or Noto Sans Mono for fixture
  labels, Layout text, legends and event tables. Rich text supports genuine
  serif and Source Sans italics. Layout and PDF use shared glyph placement for
  kerning, ligatures, combining marks and supported Arabic and Hebrew.
  The Layout text editor includes a document preview and a font refresh action.
  Saved selections survive temporary substitutions. When editing legacy Layout
  text, Perastage keeps a recovery copy of formatting the editor cannot round-trip.

- Reuse named fixture label styles across Layout viewports and pages, with local
  viewport and selected-fixture adjustments in the existing label editor. Styles
  and positions stay independent of scene labels, support Undo/Redo, and travel
  with projects and portable templates. Sizes remain in scene metres.
- Corrected mismatched fixture-label contours and fills in the label preview and
  2D viewport, retaining the established scene halo weight at different zooms
  and display scales. The Layout 2D View Editor now supports local fixture label
  selection by click and Shift-click while dragging continues to pan the camera.

- Layout pages support mixed multi-selection with Ctrl/Shift clicks and selection
  rectangles, moving selected frames together, atomic deletion, and the shared
  Alignment toolbar with Extents/First/Last references. Viewport scales and cameras
  are preserved; completed moves and alignments undo in one step.

- Layout 2D viewports now offer optional fixed physical drawing scales alongside
  the default free/variable workflow, numeric world centers and millimeter frame
  properties. Fixed viewports keep their scale when moved or resized and require
  document-size PDF output. Layout paper size can be selected as A3 or A4 without
  resizing content; viewport settings support Undo/Redo, projects and templates.
  The fixed-scale editor shows the actual crop in its red frame with zoom locked
  and pan available. Millimeter properties display without unnecessary decimals
  while retaining stored precision. Viewport property changes preview immediately;
  Cancel restores the previous properties and framing, and OK keeps the draft.
  Numeric arrow buttons allow incremental adjustments without losing fractional
  precision, and a visible fixed-scale notice explains the zoom lock. Page position
  stays on the Layout page; properties focus on viewport scale, center and size.
  Switching modes in either direction keeps the latest view center, including
  framing adjusted while fixed; unlocking restores the previous free zoom. Both modes now use
  the ordinary 2D renderer for Layout previews, preserving scene and symbol
  appearance while fixed views retain their precise physical projection.
- Fixed oversized strokes in fixed-scale Layout previews and restored thin,
  correctly rendered Legend fallback fixture symbols before optimized symbols
  have been generated. Corrected upside-down Layout 2D command-buffer previews,
  keeping scene geometry and labels aligned with the editor’s red-frame crop.

<!--
RELEASE NOTES — WORK IN PROGRESS

This is the living draft for the next Perastage release.

Maintenance rules for Codex and contributors:
- Update this file in the same pull request as each meaningful user-facing change, before merge.
- Describe only implemented and adequately verified behavior; do not announce plans or unsupported capabilities.
- A pull request may include its own new entry while under review; main contains only merged entries.
- For internal-only changes or justified exceptions, explain why no entry is necessary in the PR description.
- Focus on benefits and observable behavior, using clear, concise English.
- Group related changes and avoid duplicate entries or detailed implementation histories.
- Do not repeat features already announced in Perastage 1.7.0.
- Preserve the overall structure and existing verified entries.
- Before publication, validate all claims, remove empty sections and placeholders, and check release assets.
-->

<!-- Replace this placeholder with a short release overview after the feature set is finalized. -->

## Highlights

- Enable **Patch** to drag one fixture or a selection from the 2D or 3D view, Fixtures table or DMX grid. Preview consecutive primary addresses and universe changes before dropping. An amber warning lets you share occupied channels intentionally. Undo restores the whole batch in one step.
- Added an optional DMX Patch grid below the 2D/3D viewport, showing physical GDTF channels, fixture colors, overlap indicators and scrollable diagnostics without changing addressing, with compact adaptive columns, clear fixture boundaries, names shown once, and standard close/maximize controls. The declared-offset preview is enabled by default and distinguishes provisional channels from confirmed physical occupancy without altering addressing. The grid populates automatically on startup, keeps the universe number visible and closes diagnostics on a second click. More rounded fixture boundaries replace heavy separators, and selection/hover outlines follow the fixture table and viewers. Bold fixture names improve readability; channel clicks select fixtures across tables and viewers, with additive/toggle selection and existing group preferences, without repatching. Pointer hover now highlights fixtures across the patch, table and viewers, and table refreshes retain the green feedback.
- Position Tool uses a shorter sidebar panel with flexible X/Y/Z fields on one row and compact arrows that match the height of each coordinate field.

- New dockable **Position Tool**, shown below Summary by default in 2D and 3D, supports precise absolute coordinates and incremental axis arrows, mixed-value multi-selection, group positioning, Undo/Redo and 2D insertion-point indicators.
- Manual single-fixture patch edits preserve valid start addresses when the primary footprint exceeds a universe. Red Channel warnings explain compatibility and overlaps without changing AutoPatch or secondary DMX breaks.
- Shared scene Alignment toolbar in 2D and 3D, with geometric edges and centers or explicitly selected insertion points, exclusive anchor/reference/plane icon buttons, group-aware movement and one-step Undo. The 2D plane follows the view; 3D alignment and dragging share the selected XY/XZ/YZ plane. Disabled alignment icons now match the existing Layout toolbar artwork. Alignment controls remain visible after restoring saved workspaces, with a second row when the window is too narrow.

- More reliable MVR import and export, with improved preservation of standard scene data, assignments, references, and transforms.
- Smarter GDTF matching and DMX mode selection during MVR import, with clearer manual choices.
- New Fixture Label Editor with a shared label presentation across the 2D viewer, Layout captures, and vector PDF output.
- More reliable Layout Undo/Redo, including page operations, element editing, and cancelled interactions.
- Canonical MVR export by default, with compatibility output available through an explicit choice.
- Easier platform downloads and installation guidance on the Perastage website.

- Create persistent linear dimensions with the 2D toolbar, select them in either viewer, and edit them through the Dimensions table or Object Properties. Use 2D handles or enter an exact distance. Layers and individual views control visibility. PSTG projects retain the annotations, and compatible Layout views and vector PDFs display them.

## MVR / GDTF

- Find replacement profiles on GDTF Share directly from the Fixtures table or either viewer. Review mixed selections by profile and mode, then undo the accepted batch in one step.
- Cancel catalog refreshes and downloads while keeping original profiles. Review recoverable import findings together and silence further prompts for that import.

- MVR-xchange releases stalled connections and handles interrupted transfers without importing an incomplete scene. Auto now selects one IPv4 address for discovery and both TCP directions. Refresh the interface list while stopped. Discover Now reports fresh responses, and publication feedback separates local storage from remote acknowledgements.

- GDTF catalog loading handles unavailable and invalid ratings without repeated conversion exceptions, improving stability during profile resolution.

- Preserve imported Truss and SceneObject model geometry when Symbol instances
  reuse their Symdef UUID, including shared 3DS resources through project
  save/reopen and canonical MVR export.

- Repair repeated imported object identities consistently across editable objects and retained source structure, preserving placements, Class assignments and shared model bytes through project save/reopen and canonical MVR export. Empty optional GDTF fields no longer block saving; incomplete optional Truss/Support bindings are omitted with specific warnings.

- Project saving and canonical MVR export now retain validated source-only fixture fields such as shadow settings and custom commands. Failed saves keep the previous file and session path, with complete diagnostic details available in the error dialog.

- Fixed the fixture table channel count and mode/channel browser for GDTF fixtures with RGB channels on children of referenced pixel geometries, including 60-pixel fixtures occupying 180 DMX channels.

- Accepted GDTF replacements and their selected modes are retained through project save/reopen and MVR export, including legacy Windows resource references. Unavailable assigned profiles now report an error and protect the previous saved file instead of silently publishing a dummy.

- The GDTF download window now stays open after a completed MVR import queue until acknowledged. A preference can restore automatic closing.

- Automatic GDTF matching better distinguishes suitable fixture models from ambiguous candidates. Matching DMX modes can be inferred from the imported mode name or unambiguous channel-count evidence, including after manual GDTF selection; uncertain matches retain the original profile for review.

- Direct-geometry MVR FocusPoints and their Fixture references now survive supported import, project save/reopen, and export workflows. Additional Fixture properties, including Function, inversion, custom identifiers, and unchanged authored CIE color, are preserved.

- Standard MVR Classes and Classing references are retained for supported scene objects, including definitions and assignments that do not belong to the same layer.

- Nested MVR Symdefs, Symbol instances and geometry placements now survive project saves, merges and canonical exports, including model textures and unused definitions. VideoScreen/Projector data, file media and parametric children are retained even without an editor. Editing an instance’s geometry retains its original definition. Unavailable resources and invalid source relationships receive precise recovery warnings.

- Recoverable MVR import defects no longer veto supported project saves and exports: canonical publication repairs identities and invalid values, preserves wide integer labels, and reports specific omitted or substituted content. Recovery disclosures survive reopening; real write failures preserve the previous file.

- Authored MVR fixture identifiers and UnitNumber presence are preserved without automatically renumbering valid imported values. High-precision matrices are retained through supported canonical saves and edits.

- Standalone MVR export now replaces the destination only after the complete archive closes successfully; failed writes retain the previous file.

- Normal MVR export now uses the same canonical representation as project saving. An explicit option is required to use a preferred compatibility representation for an individual export.

- Truss nodes now preserve supported DMX and network assignments through project save/reopen and MVR export, retaining their original GDTF interfaces.

- Support nodes now retain DMX and network assignments through project saves and MVR export; Fixture-to-Support conversion preserves compatible data and refuses conversions that would discard authored information.

- Fixture network interface assignments now survive MVR import, project save/reopen and export, including alongside multiple DMX breaks and through patch edits.

- MVR fixtures now retain all DMX-break assignments through project saves and exports; editing the primary patch leaves other breaks unchanged.

- MVR layer elevations now survive import, project save/reopen and MVR export, keeping child objects correctly placed through grouping, merging and Undo/Redo.

<!--
Document further completed MVR/GDTF improvements here. Preservation applies only
within the supported and validated scope; do not claim universal losslessness,
full MVR/GDTF conformance, or interoperability with every third-party application.
-->

## Layout, Symbols and Plotting

- Layout PDFs now scale 2D views, Legends, Event Tables, text and images together when changing paper size, preserving alignment, proportions and the 2D crop. Printing no longer marks the Layout project dirty.
- Layout Event Tables now share measured text, bold styles, clipping and ellipsis between preview and selectable vector PDF, independent of zoom and output scale.
- Layout Legends now share font selection, line wrapping, row geometry and symbol columns in the editable preview and vector PDF. Enabled Side symbols remain vector geometry, independent settings refresh reliably, and unsupported glyphs are identified in PDF completion details.

- A new **Fixture Label Editor** lets users adjust Name, ID, and DMX Address labels, including visibility, font weight, size, colors, outlines, alignment, anchors, and position. It supports project defaults, per-fixture overrides, and preview dragging.

- The font picker groups included and installed families and supports search. Browse fonts with a reversible live preview when editing fixture labels or Layout text.

- Fixture labels, Layout text, legends and Event Tables accept compatible fonts installed on the computer. Projects retain their font choices when moved between systems. PDF export embeds eligible TrueType faces and reports substitutions for fonts that require a portable fallback.

- Edited fixture labels share their positioned presentation between the interactive 2D viewer, Layout view captures, and vector PDF. Legacy name wrapping and small-text zoom appearance are retained more consistently.

- Layout page operations and element edits now participate reliably in project Undo/Redo. Selection-only actions, unchanged edits, and cancelled moves or resizes no longer create unwanted history entries; image resources are retained across undo and redo.

<!--
Further work may include annotations, dimensions,
reusable label styles, and shared typography for free text, legends and tables.
Do not list these as delivered until implemented and verified.
-->

## CLI and External Integrations

- MVR-xchange runs network operations in the background. Stop or close the dialog to cancel a transfer and notify joined peers when reachable.
- The experimental MCP adapter limits CLI execution time and output, reports malformed responses and preserves structured inspection findings.

- Successful CLI MVR exports now report recovery warnings in JSON and human output. Equivalent temporary-directory path aliases no longer cause unnecessary GDTF substitution warnings.

<!--
Add completed, user-facing CLI, OSC or external-integration changes here.
Clearly identify experimental functionality; do not repeat 1.7.0 features.
-->

## Performance and Usability

- Panning in the 2D Top, Front and Side views now follows the mouse in every direction.

- Fixture symbol preparation now waits for worker completion without continuously waking the GUI idle loop, and repeated rendering requests share one preparation job.

- The 2D viewport reuses fixture label layouts while panning and zooming and skips drawing labels outside the view.

- Fixture placement and selection dragging in both viewports defer resource and patch refreshes while the pointer moves. New fixture labels appear once placement is confirmed.

- Project saving now reports more actionable errors when MVR data or resources cannot be preserved. The saving overlay closes before displaying the error, so the application does not remain blocked behind the dialog.

<!-- Add further verified user-visible performance or usability changes here. -->

## Compatibility and Stability

- Malformed 3DS models now fail cleanly when chunk data is truncated or face indices are invalid, improving stability during model loading and previews.

- Improved macOS 15 build compatibility for decimal-number parsing used by GDTF electrical information and SVG geometry.

- Unsupported or ambiguous MVR changes are rejected more safely, helping prevent accidental data loss during affected conversions, imports, project saves, and exports.

- Fixed washed-out edges in transparent Layout text boxes. Legacy text boxes now open and render in black. Edit Text uses the fixture label font picker and includes a text color picker. Opening or accepting a legacy text box without edits preserves its original rich text.

- Table edits preserve unrelated transform values and their original precision. Print and CSV exports use matching headers and values, and saved export column choices follow the field across language and unit changes.

<!-- Add other verified cross-platform and stability fixes here without duplicating detailed MVR entries. -->

## Documentation and Help

- Updated user guidance for the GDTF import queue, fixture labels, and Layout editing.

- Platform-specific installation guidance and direct-download information are available on the Perastage website.

<!-- Add further verified documentation and Help changes here. -->

## Downloads

The Perastage website offers direct links to supported release packages, with installation guidance and a fallback to GitHub Releases. The Windows download area also offers a Microsoft Store option alongside the standalone installer.

Choose the appropriate official package from the release page or the assets attached to this GitHub release.

<!--
Before publication:
- Follow packaging/windows/msix/README.md for WACK, certification, actual Store 1.7.0 upgrade and rollout before GitHub publication.
- Smoke-test standalone updates, CLI and offline Help on each platform including Ubuntu 22.04 AppImage, experimental Arch and unsigned macOS variants.
- Verify GDTF cancellation (C11), MVR-xchange with a real peer including grandMA3 where available, and a live MCP client.
- Verify the available release artifacts and platform/architecture support.
- Confirm the macOS 15 compatibility build if provided.
- Confirm the Microsoft Store listing and all download links.
- Verify installation instructions and whether the experimental CLI is bundled.
-->

Documentation and installation instructions:
https://perastage.luismaperamato.com/

Issues and feedback:
https://github.com/PeramatoG/Perastage/issues
