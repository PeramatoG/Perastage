# Troubleshooting

## MVR open and import problems

Confirm the extension is `.mvr`, try another file to isolate the problem, and review import messages in the Console. Use the [Inspector](inspector.md) to examine an external package without importing it. For merge conflicts, see [Opening MVR Files](opening-mvr-files.md).

## Missing or incorrect GDTF fixtures

Check the fixture definition and selected DMX mode. Use **Tools → Download GDTF** for profiles and **Tools → Edit dictionaries** for local mappings. Reopen and review the scene after correcting missing profiles. Review the selected Model in the Fixture Editor; project symbols are stored independently in PSTG.

## User library

Use **Tools → Open user library folder**; on Windows the default is `%LOCALAPPDATA%\Perastage\library\`. Confirm your user profile is writable and back up custom content before replacing files. Edit user-library files rather than installed defaults.

## Layout and PDF problems

Select a non-empty layout, check its frames and orientation, and verify scene/table content before **File → Print Layout...**. Choose a writable destination and a non-empty filename. Review the exported PDF; see [Layouts and PDF](layouts.md) for the workflow.

## Project save failures

Save and Save As close the saving indicator and re-enable Perastage before
showing a failure dialog. The indicator belongs to the Perastage window and
has no system-wide always-on-top style.

Duplicate imported SceneObject UUIDs and empty optional Truss GDTF fields no
longer prevent normal project saving or canonical MVR export. Separate objects,
Class assignments and shared model resources are retained. Incomplete optional
Truss/Support bindings are omitted with precise warnings in the log; the MVR
export result also exposes the warning details.

Standard video/projector nodes, nested Symbols and parametric children are
retained during normal project saving and MVR export; they do not need an
editor to survive. Recoverable source defects are repaired or projected with
field-specific warnings in the log. Missing media/model references and invalid
relationships may be omitted while other project content remains available;
missing required fixture profiles may use the installed generic definition.
Recovery disclosures remain in the saved scene and are logged on reopen. Keep
the original source package to restore missing assets. For an actual archive
error, check the destination, permissions and free space. Failed writes preserve
the previous file and unsaved session state. The imported MVR is never rewritten.

## Project and runtime problems

Save a separate project copy when possible, restart Perastage and reopen it. Recheck critical data in 2D, 3D and tables. For slow 3D navigation, lower [Model detail](preferences.md#3d-viewer) or enable the navigation proxy. Compare with a small project to isolate scene-specific problems.

## GDTF Share credentials

Online loads and downloads require an account and network access; [cached catalog browsing](gdtf-download.md#cached-and-offline-browsing) remains available offline.

If Perastage warns that the runtime secure credential store is unavailable, the password is usable for the current operation but is not retained. Check that your operating-system credential store is available; Linux needs an active Secret Service provider such as GNOME Keyring or KWallet. If the warning persists in a release package, include it in your report. Do not include passwords.

## Logs and diagnostic reports

Use **Help → Open Logs Folder** to find `perastage.log`, the previous launch's `perastage.previous.log`, and the `crash_reports` subfolder.

Default log locations:

- Windows: `%LOCALAPPDATA%\Perastage\logs\`
- macOS: `~/Library/Logs/Perastage/`
- Linux: `${XDG_STATE_HOME}/perastage/logs/`, or `~/.local/state/perastage/logs/` if unset.

Use **Help → Export Diagnostic Report...** for a text report with build/platform details, available OpenGL information and recent log lines. Reports stay local and are not uploaded automatically. Review the report before sharing it, together with reproduction steps and a small example file when possible.

Source-build, dependency and toolchain failures belong in the [developer build guide](../developer/build.md).
