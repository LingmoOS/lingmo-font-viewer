// SPDX-FileCopyrightText: 2026 LingmoOS Contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The font library: the system's installed fonts, enumerated through
// fontconfig as families with their faces. The viewer's middle column lists
// these and the preview panel shows the selected face. Kept UI-free so it can
// be enumerated on a worker thread and unit tested.

#pragma once

#include <string>
#include <vector>

namespace font {

// One face of an installed family.
struct LibraryFace
{
    std::string family;   // the family name
    std::string style;    // the style / subfamily name
    std::string path;     // the file the face lives in
    long index = 0;       // the face's place in a collection
};

// The installed families, each with its faces, ordered by family name.
std::vector<LibraryFace> installedFaces();

// The sample line the preview shows, localised where practical.
std::string previewSampleText();

} // namespace font
