# Perastage 1.9.0

## Scene Editing & Organization

## DMX & Fixture Management

- Inspect and edit individual DMX breaks without moving the others. The fixture table warns about conflicts on any break and blocks unsafe automatic placement.

- Fixed selection order across viewports and tables so sequential edits and DMX drag-and-drop patching follow your selection.

## MVR & GDTF

- Fixed the garbled separator between fixture and DMX assignment counts in the Windows MVR import summary.

- Create a passive device, a one-channel dimmer or a dimmer with RGB from **File → New GDTF**. Duplicate an existing definition as a new fixture type while keeping its resources and revision history.

- Dedicated GDTF file icons and default-enabled Open With integration in the Windows installer, including GDTF support in the Microsoft Store package.

- Open a GDTF directly or choose **File → Open GDTF**. Inspect the model, modes and resources, edit names, description, weight and input power, then validate and save a revision or a separate copy.

- Correct input power in the GDTF definition for all linked fixtures or one variant. Older manual watt values are ignored and dropped on save, so check project totals before replacing older files.

- Edit fixture IDs, organization and mode independently. Review shared GDTF description and weight changes or create a variant for one fixture while keeping the original file.

- Restored numeric fixture selection and DMX patch editing in MVR files with incomplete IDs or empty network entries. Import preferences control ID completion and conflict handling. The import summary groups repairs and flags unavailable GDTFs.

- Fixed missing video screens in older MVR files. Static 3DS images now appear on the correct faces and travel with the model through project saves and MVR exports.

## Layouts & Technical Documentation

## Performance & Usability

## Connectivity & Automation

## Languages & Documentation

## Downloads & Installation

### Windows

- **Microsoft Store:** Install or update directly through the [Microsoft Store](https://apps.microsoft.com/detail/9NM4CFTK4H6Z).
- **Standalone installer:** Download and run the Windows x64 `.exe` installer.

### Linux

**AppImage — x86_64**

Compatible with Ubuntu 22.04 and newer compatible Linux distributions. Download the AppImage, make it executable and launch it:

```sh
chmod +x Perastage-*.AppImage
./Perastage-*.AppImage
```

**Arch Linux — x86_64**

Download the native package and install it using:

```sh
sudo pacman -U ./Perastage-*-arch-x86_64.pkg.tar.zst
```

### macOS — Apple Silicon

Two separate DMG packages are available:

- macOS 15 — Compatibility build.
- macOS 26 — Current build.

Open the appropriate DMG and drag Perastage into your Applications folder.

These builds are not Developer ID signed or notarized. Please refer to the official installation guide if macOS displays a security warning. Intel Macs are not supported by these packages.

---

Thank you to everyone who has tested Perastage, reported issues, shared projects and suggested improvements. Your feedback has been an important part of this release.

Perastage remains free and open-source software, licensed under GPL-3.0-or-later.

[Official Website](https://perastage.luismaperamato.com/) · [Documentation & Installation Guide](https://perastage.luismaperamato.com/documentation.html) · [Issues & Feedback](https://github.com/PeramatoG/Perastage/issues)
