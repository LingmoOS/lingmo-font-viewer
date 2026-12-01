// SPDX-FileCopyrightText: 2026 LingmoOS Contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "font_install.h"

#include <fontconfig/fontconfig.h>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

namespace font {

namespace fs = std::filesystem;

std::string userFontDirectory()
{
    const char* data = std::getenv("XDG_DATA_HOME");
    std::string base = data && *data ? data : std::string(std::getenv("HOME") ? std::getenv("HOME") : "") + "/.local/share";
    return base + "/fonts";
}

InstallResult installForUser(const std::string& path, std::string* error)
{
    const std::string dir = userFontDirectory();
    std::error_code ec;
    fs::create_directories(dir, ec);
    if (ec) {
        if (error)
            *error = ec.message();
        return InstallResult::Failed;
    }

    const fs::path source(path);
    const fs::path destination = fs::path(dir) / source.filename();
    if (fs::exists(destination)) {
        // A file of the same name is already installed; consider it done.
        return InstallResult::AlreadyInstalled;
    }

    std::ifstream input(path, std::ios::binary);
    if (!input) {
        if (error)
            *error = "cannot read the source file";
        return InstallResult::Failed;
    }
    std::ofstream output(destination, std::ios::binary);
    if (!output) {
        if (error)
            *error = "cannot write into the font directory";
        return InstallResult::Failed;
    }
    output << input.rdbuf();
    output.flush();
    if (!output) {
        fs::remove(destination, ec);
        if (error)
            *error = "copy failed";
        return InstallResult::Failed;
    }

    // Refresh fontconfig so the new family is visible immediately.
    if (FcInitReinitialize() == 0 && error)
        *error = "fontconfig refresh failed";

    return InstallResult::Installed;
}

bool familyInstalled(const std::string& family)
{
    if (family.empty())
        return false;
    FcPattern* pattern = FcPatternCreate();
    FcPatternAddString(pattern, FC_FAMILY, reinterpret_cast<const FcChar8*>(family.c_str()));
    FcObjectSet* objects = FcObjectSetBuild(FC_FAMILY, nullptr);
    FcFontSet* fonts = FcFontList(nullptr, pattern, objects);
    const bool found = fonts && fonts->nfont > 0;
    if (fonts)
        FcFontSetDestroy(fonts);
    FcObjectSetDestroy(objects);
    FcPatternDestroy(pattern);
    return found;
}

} // namespace font
