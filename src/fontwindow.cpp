// SPDX-FileCopyrightText: 2026 LingmoOS Contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "fontwindow.h"

#include "font_install.h"
#include "globalmenu.h"

#include "base/event_loop.h"
#include "base/i18n.h"
#include "base/thread_pool.h"
#include "ui/about_dialog.h"
#include "ui/application.h"
#include "ui/button.h"
#include "ui/color_provider.h"
#include "ui/glass_surface.h"
#include "ui/header_button.h"
#include "ui/image.h"
#include "ui/label.h"
#include "ui/menu.h"
#include "ui/painter.h"
#include "ui/scroll_view.h"
#include "ui/sidebar.h"
#include "ui/slider.h"
#include "ui/text_field.h"
#include "ui/theme.h"
#include "ui/view.h"
#include "ui/window.h"
#include "ui/window_header.h"

#include <algorithm>
#include <cmath>
#include <string>

using Lingmo::I18n::tr;

namespace font {

namespace {

constexpr double kHeaderHeight = 46;
constexpr double kSidebarWidth = 176;
constexpr double kListWidth = 240;
constexpr double kCardSpacing = 14;

// The glyph sampler card: the sample text rasterised at the chosen size and
// drawn centred on a white card, with a hairline baseline.
class GlyphSampleCard : public Lingmo::ui::View
{
public:
    GlyphSampleCard()
    {
        m_placeholder = addChild<Lingmo::ui::Label>();
        m_placeholder->setName("glyph-placeholder");
        m_placeholder->setVerticallyCentered(true);
        m_placeholder->setTextAlignment(Lingmo::ui::Label::TextAlignment::Center);
        m_placeholder->setColor(Lingmo::ui::ColorId::DisabledText);
        m_placeholder->setVisible(false);
    }

    void setSample(const Lingmo::ui::Image& image, double baseline)
    {
        m_image = image;
        m_baseline = baseline;
        m_placeholder->setVisible(false);
        requestPaint();
    }

    void setMessage(std::string message)
    {
        m_placeholder->setText(std::move(message));
        m_placeholder->setVisible(true);
        m_image = Lingmo::ui::Image();
        requestPaint();
    }

    Lingmo::ui::SizeF sizeHint() const override { return {0, 200}; }

protected:
    void layout() override
    {
        const Lingmo::ui::RectF rect = localRect();
        const Lingmo::ui::SizeF hint = m_placeholder->sizeHint();
        m_placeholder->setGeometry({12, std::max(0.0, (rect.height - hint.height) / 2),
                                    std::max(0.0, rect.width - 24), hint.height});
    }

    void paint(Lingmo::ui::Painter& painter) override
    {
        const Lingmo::ui::RectF rect = localRect();
        const Lingmo::ui::Theme& theme = Lingmo::ui::Theme::current();
        const double radius = theme.bigRadius;
        // A white card (dark: slightly raised) the glyphs sit on.
        painter.drawOuterShadow(rect, radius, 8, Lingmo::ui::Color{0, 0, 0, theme.darkMode ? 30 : 16}, {0, 2},
                                Lingmo::ui::Corners::Circular);
        painter.fillRoundedRect(rect, radius,
                                theme.darkMode ? Lingmo::ui::color(Lingmo::ui::ColorId::SecondBackground)
                                               : Lingmo::ui::Color{255, 255, 255, 255});
        if (m_image.isNull())
            return;

        const double availW = rect.width - 48;
        const double availH = rect.height - 48;
        const double scale = std::min({1.0, availW / m_image.width(), availH / m_image.height()});
        const double w = m_image.width() * scale;
        const double h = m_image.height() * scale;
        const double x = (rect.width - w) / 2;
        const double y = (rect.height - h) / 2;
        painter.drawImage(m_image, {x, y, w, h});

        const double baseY = y + m_baseline * scale;
        painter.drawHorizontalLine(x, baseY, w, theme.text.withAlpha(0.16));
    }

private:
    Lingmo::ui::Label* m_placeholder;
    Lingmo::ui::Image m_image;
    double m_baseline = 0;
};

// One row of the font list: the family name, a selected plate, and a trailing
// chevron.
class FontRow : public Lingmo::ui::View
{
public:
    explicit FontRow(std::string family, std::string style, bool selected)
        : m_family(std::move(family)), m_style(std::move(style)), m_selected(selected)
    {
        m_label = addChild<Lingmo::ui::Label>(m_family);
        m_label->setFontSize(Lingmo::ui::Theme::current().fontSize());
        m_label->setElide(Lingmo::ui::Label::Elide::Right);
        setCursorShape(Lingmo::ui::CursorShape::Pointer);
        updateColor();
    }

    void setSelected(bool selected)
    {
        if (m_selected == selected)
            return;
        m_selected = selected;
        updateColor();
        requestPaint();
    }

    std::function<void()> onActivated;

    Lingmo::ui::SizeF sizeHint() const override { return {0, 34}; }
    bool acceptsPointer() const override { return true; }

protected:
    void layout() override
    {
        const Lingmo::ui::RectF rect = localRect();
        m_label->setGeometry({14, 0, std::max(0.0, rect.width - 28), rect.height});
    }

    void paint(Lingmo::ui::Painter& painter) override
    {
        if (!m_selected)
            return;
        const Lingmo::ui::Theme& theme = Lingmo::ui::Theme::current();
        Lingmo::ui::paintLitPlate(painter, localRect(), theme.smallRadius, Lingmo::ui::Corners::Circular,
                                  Lingmo::ui::color(Lingmo::ui::ColorId::Highlight), 0.5);
    }

    void pointerRelease(const Lingmo::ui::PointerEvent& event) override
    {
        if (localRect().contains(event.position) && event.button == Lingmo::ui::MouseButton::Left && onActivated)
            onActivated();
    }

private:
    void updateColor()
    {
        m_label->setColor(m_selected ? Lingmo::ui::ColorId::HighlightedText : Lingmo::ui::ColorId::Text);
    }

    std::string m_family;
    std::string m_style;
    Lingmo::ui::Label* m_label;
    bool m_selected = false;
};

// The font list's scrolled content: stacks its FontRow children in a column
// and reports the full height so the ScrollView knows how far it scrolls.
class FontListContent : public Lingmo::ui::View
{
public:
    FontListContent() = default;

    double heightForWidth(double width) const override
    {
        double y = 12;
        for (const auto& child : children()) {
            if (auto* row = dynamic_cast<FontRow*>(child.get()))
                y += row->sizeHint().height + 4;
        }
        return y + 12;
    }

protected:
    void layout() override
    {
        const double width = geometry().width;
        double y = 12;
        for (const auto& child : children()) {
            if (auto* row = dynamic_cast<FontRow*>(child.get())) {
                const Lingmo::ui::SizeF hint = row->sizeHint();
                row->setGeometry({16, y, std::max(0.0, width - 32), hint.height});
                y += hint.height + 4;
            }
        }
    }
};

// The header content: the Install button and the menu fallback on the right.
class HeaderContent : public Lingmo::ui::View
{
public:
    HeaderContent()
    {
        install = addChild<Lingmo::ui::Button>();
        install->setName("install-button");
        menu = addChild<Lingmo::ui::HeaderButton>("menu", 32);
        menu->setName("menu-button");
    }

    Lingmo::ui::Button* install;
    Lingmo::ui::HeaderButton* menu;

protected:
    void layout() override
    {
        const double height = geometry().height;
        double right = geometry().width - 8;
        if (menu->isVisible()) {
            menu->setGeometry({right - 32, (height - 32) / 2, 32, 32});
            right -= 32 + 6;
        }
        const Lingmo::ui::SizeF installHint = install->sizeHint();
        if (install->isVisible()) {
            install->setGeometry({right - installHint.width, (height - installHint.height) / 2, installHint.width,
                                  installHint.height});
            right -= installHint.width + 12;
        }
    }
};

// The root: header across the top, then the three panes.
class FontRoot : public Lingmo::ui::View
{
public:
    FontRoot(FontWindow& owner, Lingmo::ui::WindowHeader* header)
        : m_owner(owner), m_header(header)
    {
        setName("font-root");
    }

protected:
    void layout() override
    {
        const Lingmo::ui::RectF rect = localRect();
        m_header->setGeometry({0, 0, rect.width, kHeaderHeight});
        if (Lingmo::ui::Window* surface = window())
            surface->setBackgroundBlur(rect, Lingmo::ui::Theme::current().windowRadius);
        m_owner.layoutContent({0, 0, rect.width, rect.height});
    }

    void paint(Lingmo::ui::Painter& painter) override
    {
        const Lingmo::ui::RectF rect = localRect();
        const Lingmo::ui::Theme& theme = Lingmo::ui::Theme::current();
        // macOS 27: flat light sidebar, near-white content plane, hairlines.
        // Full-height so the translucent header overlays them, not a band.
        painter.fillRect({0, 0, rect.width, rect.height}, theme.background);
        const double side = std::min(kSidebarWidth, rect.width);
        painter.fillRect({0, 0, side, rect.height}, theme.secondBackground);
        painter.fillRect({side, 0, 1, rect.height}, theme.text.withAlpha(0.08));
    }

private:
    FontWindow& m_owner;
    Lingmo::ui::WindowHeader* m_header;
};

} // namespace

FontWindow::FontWindow(std::string path)
    : m_path(std::move(path))
    , m_window(std::make_unique<Lingmo::ui::Window>())
{
    m_window->setTitle(tr("Font Manager"));
    m_window->setRestoresSize("fontManager");
    m_window->setMinimumSize({820, 540});
    m_window->resize({1080, 640});

    m_about = std::make_unique<Lingmo::ui::AboutDialog>(m_window.get());
    m_about->setName(tr("Font Manager"));
    m_about->setIconSource("lingmo-font-viewer");
    m_about->setDescription(tr("Browse, preview and install fonts."));

    m_menu = std::make_unique<GlobalMenu>(Lingmo::ui::Application::instance()->sessionBus(), [this](int32_t id) {
        if (id == 6) {
            showAbout();
        } else if (id == 3) {
            doInstall();
        } else if (id == 4) {
            Lingmo::ui::Application::instance()->quit();
        }
    });

    auto header = std::make_unique<Lingmo::ui::WindowHeader>(kHeaderHeight);
    header->setMinimizeVisible(true);
    header->setMaximizeVisible(true);
    header->setCloseVisible(true);
    header->setButtonMargin(4);
    header->setButtonsCentered(true);
    m_header = header.get();
    auto headerContent = std::make_unique<HeaderContent>();
    m_installButton = headerContent->install;
    m_installButton->setText(tr("Install"));
    m_installButton->onClicked = [this] { doInstall(); };
    m_menuButton = headerContent->menu;
    m_menuButton->onClicked = [this] { showMenu(); };
    header->setContentView(std::move(headerContent));

    auto root = std::make_unique<FontRoot>(*this, m_header);
    m_root = root.get();
    root->addChild(std::move(header));

    // Left: category sidebar.
    m_sidebarTitle = root->addChild<Lingmo::ui::Label>(tr("Collections"));
    m_sidebarTitle->setVerticallyCentered(true);
    m_sidebarTitle->setFontSize(Lingmo::ui::Theme::current().fontSize() + 2);
    m_sidebarTitle->setWeight(600);
    m_sidebar = root->addChild<Lingmo::ui::SidebarList>(std::vector<Lingmo::ui::SidebarList::Entry>{
        {"all", tr("All Fonts"), "font-x-generic"},
        {"recent", tr("Recently Added"), "document-open-recent"},
        {"favorites", tr("Favorites"), "starred"},
    });
    m_sidebar->onActivated = [this](const std::string&) {};

    // Middle: the font list.
    m_list = root->addChild<Lingmo::ui::ScrollView>();
    m_list->setName("font-list");
    m_list->setScrollDirections(false, true);

    // Right: the preview detail.
    m_detail = root->addChild<Lingmo::ui::View>();
    m_detail->setName("font-detail");

    m_familyLabel = m_detail->addChild<Lingmo::ui::Label>();
    m_familyLabel->setFontSize(Lingmo::ui::Theme::current().fontSize() + 8);
    m_familyLabel->setWeight(600);
    m_familyLabel->setColor(Lingmo::ui::ColorId::Text);
    m_styleLabel = m_detail->addChild<Lingmo::ui::Label>();
    m_styleLabel->setFontSize(Lingmo::ui::Theme::current().fontSize());
    m_styleLabel->setColor(Lingmo::ui::ColorId::DisabledText);

    m_preview = m_detail->addChild<GlyphSampleCard>();

    m_sample = m_detail->addChild<Lingmo::ui::TextField>();
    m_sample->setName("sample-text");
    m_sample->setText(previewSampleText());
    m_sample->onTextChanged = [this] { rebuildPreview(); };

    m_size = m_detail->addChild<Lingmo::ui::Slider>();
    m_size->setName("size-slider");
    m_size->setRange(12, 120);
    m_size->setStepSize(1);
    m_size->setValue(48);
    m_size->setValueToolTip([](double value) { return std::to_string(int(value)) + " px"; });
    m_size->onMoved = [this](double) { rebuildPreview(); };

    m_metaLabel = m_detail->addChild<Lingmo::ui::Label>();
    m_metaLabel->setFontSize(Lingmo::ui::Theme::current().smallFontSize());
    m_metaLabel->setColor(Lingmo::ui::ColorId::DisabledText);
    m_metaLabel->setWrap(true);

    m_statusLabel = m_detail->addChild<Lingmo::ui::Label>();
    m_statusLabel->setFontSize(Lingmo::ui::Theme::current().smallFontSize());
    m_statusLabel->setWrap(true);
    m_statusLabel->setVisible(false);

    m_window->setContentView(std::move(root));

    const Lingmo::ui::Theme& theme = Lingmo::ui::Theme::current();
    const bool glass = m_window->backgroundGlassAvailable();
    m_window->setBackgroundColor(glass ? Lingmo::ui::Color{0, 0, 0, 0} : theme.background);
    if (glass) {
        Lingmo::ui::GlassMaterial material;
        material.blurSigma = 20;
        if (theme.darkMode) {
            material.tintRed = 0.18;
            material.tintGreen = 0.18;
            material.tintBlue = 0.20;
        }
        m_window->setBackgroundGlass(material);
    } else {
        m_window->setBackgroundGlass(std::nullopt);
    }
    m_window->setBackgroundBlur({0, 0, kSidebarWidth, 640}, theme.windowRadius);

    m_window->onCloseRequested = [this] {
        Lingmo::base::EventLoop::current()->post([this] { Lingmo::ui::Application::instance()->quit(); });
    };

    m_menuSubscription = m_menu->availabilityChanged.connect([this](bool available) {
        m_menuButton->setVisible(!available);
        m_header->requestLayout();
    });
    m_menuButton->setVisible(!m_menu->available());

    loadLibrary();
}

FontWindow::~FontWindow() = default;

void FontWindow::show()
{
    m_window->show();
}

void FontWindow::showAbout()
{
    m_about->show();
}

const FontFile* FontWindow::fontFile() const
{
    return m_file ? &*m_file : nullptr;
}

void FontWindow::loadLibrary()
{
    m_loading = true;
    const std::string explicitPath = m_path;
    m_loadJob = Lingmo::base::ThreadPool::global().run(
        [explicitPath]() -> std::vector<LibraryFace> {
            std::vector<LibraryFace> faces = installedFaces();
            // If a specific file was opened, make it first so it is selected.
            if (!explicitPath.empty()) {
                std::string family = faceFamily(explicitPath);
                std::stable_sort(faces.begin(), faces.end(), [&family](const LibraryFace& a, const LibraryFace&) {
                    return a.family == family;
                });
            }
            return faces;
        },
        [this](std::vector<LibraryFace> faces) {
            m_loading = false;
            m_faces = std::move(faces);
            if (m_faces.empty()) {
                static_cast<GlyphSampleCard*>(m_preview)->setMessage(tr("No fonts found."));
                return;
            }
            // Prefer a common family that carries the Latin sample glyphs, so
            // the first preview is meaningful rather than a box of "?" marks.
            m_selected = 0;
            static const char* const preferred[] = {"DejaVu Sans", "Noto Sans", "Liberation Sans", "FreeSans"};
            for (size_t i = 0; i < m_faces.size(); ++i) {
                for (const char* name : preferred) {
                    if (m_faces[i].family == name) {
                        m_selected = i;
                        break;
                    }
                }
                if (m_selected != 0)
                    break;
            }
            rebuildList();
            selectFace(m_selected);
        });
}

void FontWindow::selectFace(size_t index)
{
    if (index >= m_faces.size())
        return;
    m_selected = index;
    rebuildList();
    rebuildPreview();

    // Load the face's file for the name table and rasterisation.
    const LibraryFace face = m_faces[index];
    m_loadJob = Lingmo::base::ThreadPool::global().run(
        [face]() -> std::optional<FontFile> {
            std::string error;
            return FontFile::open(face.path, face.index, &error);
        },
        [this](std::optional<FontFile> file) {
            m_file = std::move(file);
            m_installed = m_file && familyInstalled(m_file->info().family);
            m_installButton->setEnabled(m_file && !m_installed);
            m_installButton->setText(m_installed ? tr("Installed") : tr("Install"));
            rebuildPreview();
        });
}

void FontWindow::rebuildList()
{
    auto content = std::make_unique<FontListContent>();

    // Group the faces by family, one row per family.
    std::string lastFamily;
    for (size_t i = 0; i < m_faces.size(); ++i) {
        const LibraryFace& face = m_faces[i];
        if (face.family == lastFamily)
            continue;
        lastFamily = face.family;
        auto* row = content->addChild<FontRow>(face.family, face.style, i == m_selected);
        row->onActivated = [this, i] { selectFace(i); };
    }
    m_list->setContentView(std::move(content));
    m_list->requestLayout();
}

void FontWindow::rebuildPreview()
{
    if (m_selected >= m_faces.size())
        return;
    const LibraryFace& face = m_faces[m_selected];
    m_familyLabel->setText(face.family);
    m_styleLabel->setText(face.style);

    GlyphSampleCard* card = static_cast<GlyphSampleCard*>(m_preview);
    const std::string text = m_sample->text();
    if (text.empty()) {
        card->setMessage(tr("Type a sample to preview."));
        return;
    }

    // Rasterise through the loaded face if available, else re-open on demand.
    if (m_file) {
        const int size = int(m_size->value());
        auto raster = m_file->rasterize(text, size);
        if (raster) {
            const Lingmo::ui::Color ink = Lingmo::ui::Theme::current().text;
            Lingmo::ui::Image image(raster->width, raster->height);
            for (int y = 0; y < raster->height; ++y) {
                for (int x = 0; x < raster->width; ++x) {
                    const uint8_t coverage = raster->pixels[size_t(y) * size_t(raster->width) + size_t(x)];
                    image.setPixel(x, y, Lingmo::ui::Color{ink.r, ink.g, ink.b, coverage});
                }
            }
            card->setSample(image, raster->baseline);
        } else {
            card->setMessage(tr("This sample has no glyphs in the font."));
        }
    } else {
        card->setMessage(tr("Loading…"));
    }

    if (m_file) {
        std::string meta = m_file->info().fullName;
        if (!m_file->info().version.empty())
            meta += "  ·  " + m_file->info().version;
        m_metaLabel->setText(meta);
    }
}

void FontWindow::doInstall()
{
    if (!m_file || m_installed)
        return;
    std::string error;
    const InstallResult result = installForUser(m_faces[m_selected].path, &error);
    if (result == InstallResult::Failed) {
        m_statusLabel->setVisible(true);
        m_statusLabel->setText(tr("Could not install the font: ") + error);
        m_statusLabel->setColor(Lingmo::ui::ColorId::DestructiveAction);
        return;
    }
    m_installed = true;
    m_statusLabel->setVisible(true);
    m_statusLabel->setText(result == InstallResult::AlreadyInstalled ? tr("This font is already installed.")
                                                                     : tr("Font installed."));
    m_statusLabel->setColor(Lingmo::ui::ColorId::Text);
    m_installButton->setEnabled(false);
    m_installButton->setText(tr("Installed"));
}

void FontWindow::showMenu()
{
    m_localMenu = std::make_unique<Lingmo::ui::Menu>();
    Lingmo::ui::Menu& menu = *m_localMenu;
    menu.addItem(tr("Install Font"), [this] { doInstall(); });
    menu.addSeparator();
    menu.addItem(tr("Quit"), [] { Lingmo::ui::Application::instance()->quit(); });
    menu.addSeparator();
    Lingmo::ui::Menu* help = menu.addSubmenu(tr("Help"));
    help->addItem(tr("About Font Manager"), [this] { showAbout(); });
    menu.popupFor(m_menuButton, 4);
}

void FontWindow::layoutContent(const Lingmo::ui::RectF& area)
{
    const Lingmo::ui::Theme& theme = Lingmo::ui::Theme::current();
    const double side = std::min(kSidebarWidth, area.width);
    const double listW = std::min(kListWidth, std::max(0.0, area.width - side));

    // The category title sits at the top of the sidebar, inside the header
    // band; the list and preview begin below the translucent header.
    m_sidebarTitle->setGeometry({20, 0, side - 40, kHeaderHeight});
    m_sidebar->setGeometry({0, kHeaderHeight, side, std::max(0.0, area.height - kHeaderHeight)});
    m_list->setGeometry({side, kHeaderHeight, listW, std::max(0.0, area.height - kHeaderHeight)});
    m_detail->setGeometry({side + listW, kHeaderHeight, std::max(0.0, area.width - side - listW),
                           std::max(0.0, area.height - kHeaderHeight)});

    // Lay out the preview detail column.
    const double detailW = std::max(0.0, area.width - side - listW);
    const double pad = 32;
    const double innerW = std::max(0.0, detailW - 2 * pad);
    double dy = 28;

    const Lingmo::ui::SizeF familyHint = m_familyLabel->sizeHint();
    m_familyLabel->setGeometry({pad, dy, innerW, familyHint.height});
    dy += familyHint.height + 4;
    const Lingmo::ui::SizeF styleHint = m_styleLabel->sizeHint();
    m_styleLabel->setGeometry({pad, dy, innerW, styleHint.height});
    dy += styleHint.height + theme.largeSpacing;

    m_preview->setGeometry({pad, dy, innerW, 200});
    dy += 200 + theme.largeSpacing;

    const Lingmo::ui::SizeF sampleHint = m_sample->sizeHint();
    m_sample->setGeometry({pad, dy, innerW, sampleHint.height});
    dy += sampleHint.height + theme.mediumSpacing;

    const Lingmo::ui::SizeF sizeHint = m_size->sizeHint();
    m_size->setGeometry({pad, dy, innerW, sizeHint.height});
    dy += sizeHint.height + theme.largeSpacing;

    if (!m_metaLabel->text().empty()) {
        const double h = m_metaLabel->heightForWidth(innerW);
        m_metaLabel->setGeometry({pad, dy, innerW, h});
        dy += h + theme.mediumSpacing;
    }
    if (m_statusLabel->isVisible()) {
        const double h = m_statusLabel->heightForWidth(innerW);
        m_statusLabel->setGeometry({pad, dy, innerW, h});
    }
}

} // namespace font
