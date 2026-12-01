// SPDX-FileCopyrightText: 2026 LingmoOS Contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The font manager window: a three-pane layout (per docs/app-layouts.md, the
// first layout) — a category sidebar on the left, the installed font list in
// the middle, and a card-based preview of the selected face on the right.

#pragma once

#include "font_file.h"
#include "font_library.h"

#include "base/signal.h"
#include "base/thread_pool.h"
#include "ui/geometry.h"

#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace Lingmo::ui {
class Window;
class View;
class Label;
class Slider;
class TextField;
class Button;
class HeaderButton;
class Menu;
class ScrollView;
class SidebarList;
class WindowHeader;
class AboutDialog;
}

namespace font {

class FontWindow
{
public:
    explicit FontWindow(std::string path = {});
    ~FontWindow();

    FontWindow(const FontWindow&) = delete;
    FontWindow& operator=(const FontWindow&) = delete;

    void show();
    void showAbout();

    Lingmo::ui::Window& window() const { return *m_window; }
    const FontFile* fontFile() const;

    // Lays the three panes out inside `area` (below the header).
    void layoutContent(const Lingmo::ui::RectF& area);

private:
    void loadLibrary();
    void selectFace(size_t index);
    void rebuildList();
    void rebuildPreview();
    void doInstall();
    void showMenu();

    std::string m_path;                // an explicitly opened font file, if any
    std::vector<LibraryFace> m_faces;  // the installed faces
    size_t m_selected = 0;
    std::optional<FontFile> m_file;
    bool m_loading = false;
    bool m_installed = false;

    std::unique_ptr<Lingmo::ui::Window> m_window;
    Lingmo::ui::View* m_root = nullptr;
    Lingmo::ui::SidebarList* m_sidebar = nullptr;
    Lingmo::ui::Label* m_sidebarTitle = nullptr;
    Lingmo::ui::ScrollView* m_list = nullptr;
    Lingmo::ui::View* m_detail = nullptr;

    Lingmo::ui::View* m_preview = nullptr; // the glyph sample card
    Lingmo::ui::TextField* m_sample = nullptr;
    Lingmo::ui::Slider* m_size = nullptr;
    Lingmo::ui::Label* m_familyLabel = nullptr;
    Lingmo::ui::Label* m_styleLabel = nullptr;
    Lingmo::ui::Label* m_metaLabel = nullptr;
    Lingmo::ui::Label* m_statusLabel = nullptr;

    Lingmo::ui::WindowHeader* m_header = nullptr;
    Lingmo::ui::Button* m_installButton = nullptr;
    Lingmo::ui::HeaderButton* m_menuButton = nullptr;

    std::unique_ptr<Lingmo::ui::Menu> m_localMenu;
    std::unique_ptr<Lingmo::ui::AboutDialog> m_about;
    std::unique_ptr<class GlobalMenu> m_menu;
    Lingmo::base::Subscription m_menuSubscription;
    Lingmo::base::Job m_loadJob;
};

} // namespace font
