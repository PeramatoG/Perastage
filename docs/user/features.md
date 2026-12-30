# Feature Overview

Perastage is an open-source desktop tool for lighting and rigging scene work and technical documentation.

## MVR project workflows

[Open, merge and export MVR](opening-mvr-files.md), review conflicts and save ongoing work as PSTG projects.

## GDTF and GDTF Share

Use fixture definitions and local dictionaries, [search/download GDTFs](gdtf-download.md), browse cached catalog data offline and review revisions and DMX modes. The Fixture Editor inspects Models and preserves authored GDTF resources.

## MVR / GDTF Inspector

[Inspect](inspector.md) project snapshots and external packages without editing them. Browse scene/package trees, fixture definitions, XML, previews and reported issues.

## 2D and 3D visualization

[Review plans and spatial relationships](views.md), choose rendering styles and use movement, axis and snapping controls. Adjust model detail for larger scenes.

## Scene editing, tables, patch and grouping

Edit fixtures, trusses, supports and objects; review metadata and patch; organize layers and groups. Use table edits, continuous placement, Undo/Redo and the embedded [Console](shortcuts-and-command-bar.md).

## Create from Text

[Generate starting scenes](create-from-text.md) from pasted text, TXT or PDF riders, review fixture-type matches, choose modes or continue with Generic fallback.

## Layouts and PDF documentation

[Arrange printable pages](layouts.md) with 2D views, legends, event tables, text and images. Share templates and export layout PDFs.

## Experimental local integration

OSC and [MCP](../developer/mcp_adapter.md) offer experimental local integration for separately configured automation. Technical contracts belong in the [developer documentation](../developer/index.md).

## Platforms and source

Perastage supports Windows, macOS and Linux and is licensed under GNU GPL version 3 or later. See [Installation](installation.md) for release packages and the [repository](https://github.com/PeramatoG/Perastage) for source and contribution information.

## Manual DMX patching

Manual patching of one fixture preserves a valid Universe/Channel start (channel 1–512), even when its primary GDTF footprint exceeds that universe. A red Channel cell explains overflow, unresolved footprints or overlaps on hover. For example, 180 channels at 1.400 would span 1.400–1.512 and 2.1–2.67 under hypothetical continuous Auto Span routing. This is informational: standard MVR stores the start, does not guarantee that routing, and the receiving/controller application must support it. Secondary DMX breaks stay unchanged. AutoPatch and intentional multi-fixture sequential patching retain their existing universe-wrapping behavior.

## DMX Patch viewer

Open **View → DMX Patch** to inspect the 512 channels of any universe below the active 2D/3D viewport. The compact cells and column count adapt automatically to the available width; enter a universe number to inspect an empty universe. Colors follow fixture presentation colors, labels show physical GDTF channel attributes, and hover text identifies every occupant and break. Striped cells indicate overlaps. The diagnostic list explains missing definitions, assignments and overflow; channels beyond 512 are not continued into another universe. The grid opens in inspection mode. Close it to reclaim viewport space; visibility and height are remembered. It is temporarily hidden in Layout and Inspector modes. Use the caption controls to close or maximize the panel. The warning icon opens a scrollable diagnostic list instead of a long tooltip.

Each fixture name appears only on its first row; centered channel numbers, a boxed first channel and rounded start/end corners identify its extent. **Declared offsets** is enabled by default for ambiguous definitions to inspect explicitly provisional bytes relative to the primary start: dashed borders and question marks distinguish them, and the provisional count is separate from confirmed occupancy and conflicts. This option does not repair breaks, rewrite files or span into another universe. Selection and hover outlines stay synchronized with the fixture table and viewers, using the table’s cyan selection and green hover colors without changing fixture fill colors. Fixture names are bold. Click a channel to select its fixture(s) in the table and both viewers; Ctrl-click adds and Shift-click toggles. A plain click on a free channel clears selection. Group-promotion preferences apply; overlapping channels select all occupying fixtures. Selection never changes DMX addresses. Moving the pointer over a patch channel or fixture-table row highlights the same fixture in the patch, table and viewers; leaving clears the hover while selection stays cyan.

### Assign primary addresses by dragging

Enable **Patch** on the scene toolbar and choose the destination universe. Drag a fixture from the 2D or 3D viewport, the Fixtures table or an occupied grid cell. Dragging a selected fixture keeps the selection. Even a secondary cell moves only the primary assignment. Secondary breaks and network mappings stay in place.

Drag any selected fixture to patch the entire selection in order, starting with the first fixture you selected. Rectangles follow the direction of your drag on screen. Table ranges follow the displayed rows in the direction you select them. Explicit groups expand in child order and duplicates count once. Each fixture reserves its full primary span including gaps. The first must fit at the exact drop address. Subsequent fixtures can start at channel 1 of the next universe. Check the range on the badge before releasing. Hold near a vertical edge to scroll.

Amber marks the first shared channel. Release to keep both fixtures on that channel. Red blocks a drop for reasons such as uncertain occupancy, a locked fixture or an unresolved mode. Press Escape or release outside the grid to cancel. Undo restores the whole batch. Turn **Patch** off to resume normal scene dragging while keeping the grid open. Closing the grid or leaving the scene turns the tool off.
