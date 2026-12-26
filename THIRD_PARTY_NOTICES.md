# Third-Party Notices

Perastage is licensed separately under the GNU General Public License version 3 or later. This document records third-party software and assets that are committed to the repository or used directly at runtime. The corresponding legal texts are distributed in the [`licenses/`](licenses) directory.

## Source and assets committed to this repository

| Component | License | Notice |
|---|---|---|
| [nlohmann/json](https://github.com/nlohmann/json) | MIT | [License](licenses/nlohmann_json_LICENSE.txt) |
| [stb_easy_font](https://github.com/nothings/stb) | MIT or public domain | [License](licenses/stb_easy_font_LICENSE.txt) |
| [Noto Sans](https://packages.debian.org/bookworm/fonts-noto-core) | SIL Open Font License 1.1 | [License](licenses/noto_sans_LICENSE.txt) |
| [Noto Serif](https://packages.debian.org/bookworm/fonts-noto-core) | SIL Open Font License 1.1 | [License](licenses/noto_sans_LICENSE.txt) |
| [Noto Sans Mono](https://packages.debian.org/bookworm/fonts-noto-mono) | SIL Open Font License 1.1 | [License](licenses/noto_sans_LICENSE.txt) |
| [Noto Sans Arabic and Hebrew](https://packages.debian.org/bookworm/fonts-noto-core) | SIL Open Font License 1.1 | [License](licenses/noto_sans_LICENSE.txt) |
| [Source Sans 3](https://github.com/adobe-fonts/source-sans/tree/ed1808970eb3c7301c9a523bee26473ba0bb62fa) | SIL Open Font License 1.1 | [License](licenses/source_sans_3_LICENSE.txt) |
| [Lucide icons 0.562.0](https://github.com/lucide-icons/lucide/tree/0.562.0) | ISC for Lucide portions; MIT for Feather-derived portions | [Combined upstream license](licenses/lucide_LICENSE.txt) |

Perastage created the `scale-label.svg` and `scale-bar.svg` icons and their
disabled variants in its outline style. These assets are covered by the
Perastage project license.

## Direct runtime libraries

The versions resolved by a package manager can vary for system-package builds. Official vcpkg builds use the repository's pinned baseline and also stage the package-generated copyright files described below.

| Component | License | Notice |
|---|---|---|
| [wxWidgets](https://www.wxwidgets.org/) | LGPL-2.0-or-later WITH WxWindows-exception-3.1 | [License](licenses/wxwidgets_LICENSE.txt) |
| [tinyxml2](https://github.com/leethomason/tinyxml2) | Zlib | [License](licenses/tinyxml2_LICENSE.txt) |
| [libxml2](https://gitlab.gnome.org/GNOME/libxml2) | MIT | [License](licenses/libxml2_LICENSE.txt) |
| [libcurl](https://curl.se/libcurl/) | curl license, with an additional ISC notice in the pinned vcpkg package | [Primary license](licenses/curl_LICENSE.txt); [inet_ntop notice](licenses/curl_inet_ntop_NOTICE.txt) |
| [GLEW](https://github.com/nigels-com/glew) | BSD-3-Clause, MIT, and SGI-B-2.0 combined notices | [Combined upstream notices](licenses/glew_LICENSE.txt) |
| [zlib](https://www.zlib.net/) | Zlib | [License](licenses/zlib_LICENSE.txt) |
| [NanoVG](https://github.com/memononen/nanovg) | Zlib (zlib-style) | [License](licenses/nanovg_LICENSE.txt) |
| [PoDoFo](https://github.com/podofo/podofo) | LGPL-2.0-or-later OR MPL-2.0 | [LGPL terms](licenses/podofo_COPYING.LGPL.txt); [MPL terms](licenses/podofo_COPYING.MPL.txt) |
| [HarfBuzz](https://github.com/harfbuzz/harfbuzz) | MIT-Modern-Variant AND MIT | [License](licenses/harfbuzz_LICENSE.txt), [Universal Shaping Engine notice](licenses/harfbuzz_ms_use_NOTICE.txt) |
| [FreeType](https://www.freetype.org/) | FreeType License or GPL-2.0-or-later | [FreeType License](licenses/freetype_FTL.txt), [GPLv2 text](licenses/freetype_GPLv2.txt) |
| [Fontconfig](https://www.freedesktop.org/wiki/Software/fontconfig/) | MIT-style Fontconfig license | [License](licenses/fontconfig_LICENSE.txt) (Linux font discovery) |
| [ICU](https://icu.unicode.org/) | Unicode/ICU license and accompanying third-party notices | [License](licenses/icu_LICENSE.txt) |
| [meshoptimizer](https://github.com/zeux/meshoptimizer) | MIT | [License](licenses/meshoptimizer_LICENSE.txt) |
| [backward-cpp](https://github.com/bombela/backward-cpp) | MIT | [License](licenses/backward-cpp_LICENSE.txt) |
| [mdns](https://github.com/mjansson/mdns) | Unlicense | [License](licenses/mdns_LICENSE.txt) |

## Package-manager and platform dependencies

Official builds made with vcpkg copy the available `share/*/copyright` metadata into `licenses/vcpkg/` in the staged application. Those generated files supplement this curated notice set and can include notices for transitive dependencies and build helpers. System and platform packages may supply additional notices through their own package metadata.

This curated document is not an exhaustive inventory of every operating-system library that a downstream packager may choose to bundle. Distributors remain responsible for preserving notices required by the exact dependency set they redistribute.

The bundled faces are unmodified static TrueType fonts. PerastageSans is an
application alias for Noto Sans and the font's internal names are unchanged.
Adobe's reserved name **Source** remains in the original Adobe binaries. The
SIL OFL 1.1 permits bundling the fonts with software and embedding them in
documents. All shipped faces have `OS/2.fsType = 0`. The application checks
both embedding flags and the pinned SHA-256 of each approved face.

| Files in `resources/fonts/` | Exact source |
| --- | --- |
| `PerastageSans.ttf`, `PerastageSans-Bold.ttf`, `PerastageSans-Italic.ttf`, `PerastageSans-BoldItalic.ttf` | Noto Sans 2.004, Debian `fonts-noto-core_20201225-2_all.deb`. Original `NotoSans-{Regular,Bold,Italic,BoldItalic}.ttf`. |
| `NotoSerif-{Regular,Bold,Italic,BoldItalic}.ttf` | Noto Serif 2.004 from the same Debian package. |
| `SourceSans3-{Regular,Bold,It,BoldIt}.ttf` | Adobe Source Sans 3 3.052R, tag commit `ed1808970eb3c7301c9a523bee26473ba0bb62fa`, `TTF/` directory. |
| `NotoSansMono-{Regular,Bold}.ttf` | Noto Sans Mono 2.006, Debian `fonts-noto-mono_20201225-2_all.deb`. |
| `NotoSansArabic-{Regular,Bold}.ttf` | Noto Sans Arabic 2.005, Debian `fonts-noto-core_20201225-2_all.deb`. |
| `NotoSansHebrew-{Regular,Bold}.ttf` | Noto Sans Hebrew 3.000, Debian `fonts-noto-core_20201225-2_all.deb`. |

The pinned face records and SHA-256 values are in
[`core/typography/font_resources.cpp`](core/typography/font_resources.cpp).

## Experimental MCP adapter

Distributions containing perastage-mcp include the native Rust dependency inventory
and license texts in `licenses/MCP-NOTICES.txt` alongside these notices.
