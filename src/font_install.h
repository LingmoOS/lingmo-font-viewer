// SPDX-FileCopyrightText: 2026 LingmoOS Contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Installing a font for the current user: copy the file into the user's font
// directory and refresh fontconfig. A user install needs no privileges; it is
// what the viewer's "Install" button and the file manager's preview do.

#pragma once

#include <optional>
#include <string>

namespace font {

enum class InstallResult {
    Installed,
    AlreadyInstalled, // a same-named file is already there
    Failed,
};

// Installs the font at `path` for the current user. Copies into
// ~/.local/share/fonts (created if absent) and refreshes fontconfig. Returns
// the outcome and, on failure, a message.
InstallResult installForUser(const std::string& path, std::string* error = nullptr);

// Whether a font with this family is already installed (system or user).
bool familyInstalled(const std::string& family);

// The user font directory, as the copy destination: ~/.local/share/fonts.
std::string userFontDirectory();

} // namespace font
