# Font Viewer

Native Lingmo desktop application that previews a font file and installs it
for the current user. It renders a live glyph sampler from the font's own
outlines (FreeType), with a size slider and an editable sample line, and shows
the font's name table (family, style, version, copyright).

## Features

- **Live glyph preview** — the sample text is rasterised from the font's
  outlines at the chosen pixel size, not drawn with a substitute face.
- **Size slider** — 12–200 px, with a value tool tip.
- **Editable sample** — type any line to see how the font sets it.
- **Install for the user** — copies the file into `~/.local/share/fonts` and
  refreshes fontconfig; no privileges needed. The Install button turns into
  "Installed" when the family is already present.
- **Global menu** — exports `com.canonical.dbusmenu` and registers with
  `com.canonical.AppMenu.Registrar`; a compact in-window fallback (⋮) stays
  while the registration is unconfirmed.
- **Themed** — light and dark, with the header as glass over an opaque content
  area (upper glass / lower solid, per `application-design.md`).

## Build

Requires the Lingmo SDK (5.3.0), CMake 3.22+, a C++20 compiler, FreeType and
Fontconfig.

```sh
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build --parallel
```

## Preview

`lingmo-font-viewer-capture` renders the viewer headlessly and writes PNGs:

```sh
build/tests/lingmo-font-viewer-capture /tmp/preview /usr/share/fonts/.../SomeFont.ttf
# writes font-viewer-light.png and font-viewer-dark.png
```

## File manager integration

The file manager's Quick Look (Space) preview and its "Install" affordance are
backed by the same `font::FontFile` backend in `src/font_file.cpp`, so a font
previewed from the file manager and opened in the viewer show the same glyphs.

## License

GPL-3.0-or-later.
