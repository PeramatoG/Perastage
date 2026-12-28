# Perastage 1.8.0

Welcome to Perastage 1.8.0! This release makes it easier to follow a fixture from an incoming rig through patching and positioning to the final printed plan. You can review more of the scene directly in the editor and keep your drawings connected to the objects they describe.

> **Using Microsoft Store 1.7.0?** Update through [Microsoft Store](https://apps.microsoft.com/detail/9NM4CFTK4H6Z). Skip any GitHub update prompt in that version. Do not install the standalone installer over a Store copy. If the update is not listed yet, check the Store again later.

## Organize and edit the scene

- Use Scene Navigator to review layers, classes, groups and positions. Choose the active layer for new objects and lock elements you want to protect.
- Customize columns in seven Data Views, edit selections in Object Properties and print tables or export CSV files.
- Place objects at exact coordinates or align their edges and centers. In 3D, drag freely or choose axes to constrain movement. Existing projects keep their physical orientations, but displayed rotation angles may differ. Check scripts that depend on numeric angles.

## Patch and replace fixtures

- Drag one or more fixtures onto the DMX Patch grid. Shared channels are allowed and highlighted so you can distinguish intentional overlaps from mistakes. Undo a batch in one step.
- Compare GDTF Share candidates, review uncertain matches and choose the revision and mode before replacing fixtures. Provisional profiles can keep a rig usable while you locate the correct definitions. Check their modes and channel counts before relying on them.

## Exchange files and keep working

- Review import problems and inspect MVR and GDTF resources. Exchange preserves more scene relationships, original profiles and secondary DMX addresses.
- Keep an editable PSTG project alongside exchange files. If a normal save fails and Perastage offers a recovery copy, open it and resolve the reported issue before saving again.
- Drop supported models or project files onto the editor, or review a text or PDF list in Create from Text before placement. Add lighting pipes, focus points and video screens. Complex imported video geometry may have no editable dimensions.

## Prepare technical drawings

- Add persistent dimensions, set independent view filters and tailor legends and reusable fixture labels for each drawing.
- Choose a fixed or free scale and add linked scale bars. Vector PDF export reuses repeated geometry and shows progress in the status bar.

## Connect on your terms

MVR-xchange gives clearer feedback on discovery and publication. Use a trusted network. Group names do not restrict access to published files. Test exchanges with your receiving application.

Experimental live CLI and MCP access starts off. Authorize a trusted local client for the current project and grant editing or catalog access only when needed. Offline CLI commands work independently.

## Downloads and Help

Direct installations use [GitHub stable releases](https://github.com/PeramatoG/Perastage/releases/latest). Choose Windows x64, Linux x86_64 (AppImage targeting Ubuntu 22.04 or newer, experimental Arch package), or the appropriate macOS 15 or 26 Apple Silicon build. Mac builds are not Developer ID signed or notarized.

Offline Help includes English, Spanish, French, German, Simplified Chinese, Italian and Brazilian Portuguese.

[Website](https://perastage.luismaperamato.com/) · [Documentation](https://perastage.luismaperamato.com/documentation.html) · [Feedback](https://github.com/PeramatoG/Perastage/issues)
