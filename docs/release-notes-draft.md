# Next release

- Fixed missing video screens in older MVR files. Static 3DS images now appear on the correct faces and travel with the model through project saves and MVR exports.

# Perastage 1.8.0

> **Important for Microsoft Store users:** If Perastage 1.7.0 suggests a GitHub update, ignore that notification and update through the [Microsoft Store](https://apps.microsoft.com/detail/9NM4CFTK4H6Z) instead. Do not install the standalone installer over a Store installation. If the update is not available yet, check the Store again later.

A major step forward for Perastage!

Version 1.8.0 brings substantial improvements to scene editing, MVR and GDTF workflows, DMX patching, technical drawings, performance and external integrations. The goal is to make Perastage a more complete, reliable and efficient tool for everyday lighting and production workflows.

## Scene Editing & Organization

- New Scene Navigator for managing layers, classes, groups and hang positions.
- Improved Object Properties, seven Data Views, customizable tables and more flexible CSV export and printing.
- New positioning and alignment tools, precise coordinate entry and improved 2D and 3D navigation.
- Persistent dimensions, editable lighting pipes, focus points and basic video screen support.
- Automatic fixture focusing using assigned Focus Points, where supported.
- Expanded drag-and-drop support for projects, GDTF files, 3D models and rider documents.

## DMX & Fixture Management

- New interactive DMX Patch workspace with visual channel allocation, selection synchronization and drag-and-drop patching.
- Patch multiple fixtures in a single operation, with warnings for overlapping channels and integrated Undo/Redo.
- Improved GDTF Share search, automatic fixture matching, DMX mode selection and fixture replacement workflows.

## MVR & GDTF

- Improved MVR import and export, with better preservation of original resources, scene relationships, fixture properties and DMX assignments.
- More resilient handling of incomplete projects and missing fixture definitions.
- More responsive MVR/GDTF Inspector, clearer import reports and improved project recovery.

## Layouts & Technical Documentation

- Persistent dimensions, fixed drawing scales, scale labels and graduated scale bars.
- Redesigned fixture label editing with reusable styles, independent viewport settings and improved typography.
- More flexible layout editing, filtering, legends, alignment and element properties.
- Improved vector PDF generation, including more efficient handling of repeated geometry and visible export progress.

## Performance & Usability

Numerous improvements to viewport navigation, large-scene interaction, layout rendering, project saving and resource preparation.

New cache management options, recent files, improved contextual menus and many smaller workflow refinements make everyday work more comfortable.

## Connectivity & Automation

- Improved MVR-xchange discovery, network interface selection and file exchange.
- Expanded experimental CLI and MCP integration, opening new possibilities for automation and AI-assisted scene editing.
- Local client authorization with separate reading, editing and catalog permissions. Live external control is disabled by default on every launch.

MCP remains experimental. MVR-xchange should be used on trusted networks.

## Languages & Documentation

Italian and Brazilian Portuguese join English, Spanish, French, German and Simplified Chinese, bringing Perastage to seven languages.

The user manual, offline Help and online documentation have been updated to reflect the new workflows.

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
