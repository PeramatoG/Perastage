# Create from Text

Use **Tools → Create from text** to turn rider-style text into a starting scene. Review the generated result before using it as show documentation.

## Inputs and workflow

Pasted text, `.txt` files and `.pdf` files are supported; PDFs have their text extracted before parsing.

1. Open **Tools → Create from text** and paste text or load a rider file.
2. Choose **Apply filter** to clean candidate lines, then review and edit the filtered text.
3. Choose **Create**.
4. If **Resolve fixture types** opens because fixture definitions require resolution, review the proposed resolutions and choose **Resolve and create** to confirm the plan and begin any selected downloads.

## Fixture-type resolution

Known types use the active fixture dictionary. For unresolved types, review cached GDTF Share suggestions, use **Use suggested** for a strong match, or **Search...** to choose a profile. You can correct a type in the table and clear **Create** to omit that row's fixtures while retaining other rider elements.

Opening the review does not require sign-in. A first catalog acquisition or download may require it. Accepted mappings are remembered for later riders only after confirmation. Cancelling before creation leaves scene content and dictionary mappings unchanged.

### Generic fallback

**Use generic** provides a one-import fallback without saving a dummy mapping. An absent catalog, cancelled sign-in or network failure still permits Generic creation. If a download fails, review the warning for affected types. A usable downloaded profile remains available to this import if saving its dictionary entry fails.

### DMX modes

Double-click **Mode** to change the proposed mode. **Review required** can have a real profile selected. Confirming downloads that revision and checks its modes. If the catalog lacks mode names, Perastage chooses from the downloaded file. Check the footprint before using the patch. A generic fixture reserves one provisional address until you assign a profile.

Check the filtered quantities before creating the scene. The importer accepts structured lists. It cannot interpret general prose reliably. Split large inputs if a line exceeds 2,048 bytes or the estimated quantity exceeds 20,000.

## Created content and parser highlights

Depending on the text, the workflow creates fixtures, trusses, hoists/motors and scene objects such as screens. Screen/video-control entries are not treated as lighting fixtures.

Useful patterns include quantities (`12 Spot`), combined lines (`8 Wash + 4 Beam`), positions such as `LX1`, `FLOOR` and `SIDES`, and truss/pipe or hoist entries. Rider Import [preferences](preferences.md#import) control automatic patching, layer organization and default LX placement.

In metric projects, `1 TRUSS 40X40 16m FOR LX1 (-2, 9)` centers the span at X = 0, Y = -2 m, Z = 9 m. The three-coordinate form `(0, -2, 9)` starts at X = 0 and ends at X = 16 m. Pipes follow the same convention. Review missing weights in Supports before relying on estimated loads.

Use Add Truss → Lighting pipe or enter `1 PIPE 14m PARA LX1`. Double-click the row in Trusses to change length, outer diameter and optional wall thickness in mm. Resizing keeps the start of the centerline fixed and leaves fixtures in place. Older cylinders remain scene objects. PSTG and MVR retain editing while Perastage metadata is present. The mesh does not certify load capacity.

## Autocomplete and validation

The editor suggests common keywords and local dictionary terms. Use Up/Down to navigate, Enter or Tab to accept, and Esc to close suggestions.

After creation, check the Fixtures, Trusses, Supports and Objects tables, DMX modes and patch. Verify placement in [2D and 3D](views.md), save PSTG and [export MVR](opening-mvr-files.md#export-mvr) if needed.

For detailed parsing and placement contracts, see [Text-to-scene rules](../developer/text_to_scene_rules.md).
