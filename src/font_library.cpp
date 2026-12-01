// SPDX-FileCopyrightText: 2026 LingmoOS Contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "font_library.h"

#include <fontconfig/fontconfig.h>

#include <algorithm>
#include <set>

namespace font {

std::vector<LibraryFace> installedFaces()
{
    std::vector<LibraryFace> faces;

    FcConfig* config = FcInitLoadConfigAndFonts();
    if (!config)
        return faces;

    // Enumerate every installed family and its faces.
    FcPattern* pattern = FcPatternCreate();
    FcObjectSet* objects = FcObjectSetBuild(FC_FAMILY, FC_STYLE, FC_FILE, FC_INDEX, nullptr);
    FcFontSet* set = FcFontList(config, pattern, objects);

    if (set) {
        for (int i = 0; i < set->nfont; ++i) {
            FcPattern* font = set->fonts[i];
            LibraryFace face;

            FcChar8* family = nullptr;
            if (FcPatternGetString(font, FC_FAMILY, 0, &family) != FcResultMatch || !family)
                continue;
            face.family = reinterpret_cast<const char*>(family);

            FcChar8* style = nullptr;
            if (FcPatternGetString(font, FC_STYLE, 0, &style) == FcResultMatch && style)
                face.style = reinterpret_cast<const char*>(style);

            FcChar8* file = nullptr;
            if (FcPatternGetString(font, FC_FILE, 0, &file) == FcResultMatch && file)
                face.path = reinterpret_cast<const char*>(file);

            int index = 0;
            if (FcPatternGetInteger(font, FC_INDEX, 0, &index) == FcResultMatch)
                face.index = index;

            faces.push_back(std::move(face));
        }
        FcFontSetDestroy(set);
    }

    if (objects)
        FcObjectSetDestroy(objects);
    FcPatternDestroy(pattern);

    std::sort(faces.begin(), faces.end(), [](const LibraryFace& a, const LibraryFace& b) {
        if (a.family != b.family)
            return a.family < b.family;
        return a.style < b.style;
    });

    return faces;
}

std::string previewSampleText()
{
    // A pangram-ish sample covering the Latin and CJK glyphs most fonts carry.
    return "The quick brown fox jumps over the lazy dog 0123456789";
}

} // namespace font
