# Native scene file drops

The 2D and 3D OpenGL canvases each own a wxFileDropTarget. They share the
same adapter. The native callback copies the filenames into a request that
runs on the main event queue. A request tracks the receiving canvas and
the project epoch. Drag-over updates the native copy cursor and a status-bar
hint. Classification, filesystem access and dialogs run after the drop.

GDTF insertion uses the existing preparation and Add Fixture dialog. The
request supplies the canvas, client position and placement-end callback.
Dropped definitions are copied into a temporary workspace before parsing.
Accepting the dialog transfers the workspace lease to the scene. The
existing placement workflow removes the lease when no fixture was committed
and keeps it with confirmed fixtures through undo, redo and project save.
A GDTF queue continues only after the current dialog or placement ends and
the user chooses to process the next file.

MVR drops use the existing import-choice dialog and preserve source
coordinates. PSTG drops and **File → Open Project** use the same runtime
opening method, including the dirty-project check for unnamed projects.
The native load and MVR import services retain responsibility for validation,
recovery, world transforms and archive publication.

Model batches use the same continuation and receiver checks. Add Scene
Object stages 3DS and binary GLB resource trees below the source directory.
OBJ uses the existing mesh converter. JSON glTF remains unsupported.
The acquisition limit is 256 files, 64 MiB per file and 128 MiB total.
One TXT or PDF opens Create from Text after managed background extraction.
A stale project epoch or a closed viewer discards the result.

## Acceptance checks

Run these checks using Explorer on Windows, Finder on macOS and a file
manager on Linux.

| Action | Expected result |
| --- | --- |
| Drop GLB, OBJ and 3DS together | Confirm or stop after each model. Check texture paths, delete originals, undo, redo, save and reopen. |
| Drop one TXT or PDF | Review the source and cancel without scene changes. Repeat with Apply. |
| Drop GDTF on each docked viewer, on a floating viewer, and with both shown | Add Fixture opens. The pointer preview starts in the receiving viewer, near the drop position. |
| Cancel Add Fixture, or confirm one fixture and then cancel placement | The first case leaves the scene unchanged. The second keeps the confirmed fixture only. |
| Turn off continuous placement and set a quantity | The fixtures are inserted through the usual fixed-quantity workflow. |
| Drop several GDTFs, then stop after the first | One dialog appears at a time. Cancel the remaining queue without removing confirmed fixtures. |
| Drop during active native or clipboard placement, during a modal operation, or when loading | No second workflow starts. |
| Drop MVR and choose Merge, Open as new, or Cancel | Merge preserves world positions. Open prompts for unsaved work. Cancel preserves the current scene. |
| Drop PSTG over a dirty named or unnamed project | Save, Discard and Cancel are available. Cancel or a failed save prevents project replacement. |
| Drop unsupported, mixed, multiple project, unavailable or corrupt files | The current project remains editable and saveable. |
| Drop GDTF onto a locked layer | Existing lock policy prevents insertion. |
| Save after placement, remove the external GDTF and reopen | The saved definition still resolves. Before save, Undo and Redo preserve the fixture and resource ownership. |
| Drag out of the viewer, or end a drag without dropping | The drop hint clears and the project stays unchanged. |

The file classification test runs without wxWidgets or OpenGL. The Linux
native viewport smoke exercises the adapter callback and application dialogs
under Xvfb. It does not substitute for a drag from an operating-system file
manager.
