// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include "core/error.h"
#include "generated/tokens.h"

#include <nlohmann/json_fwd.hpp>

#include <QColor>
#include <QFont>
#include <QObject>
#include <QPalette>
#include <QStringList>

#include <array>
#include <filesystem>
#include <optional>

// The one theme object (PLAN 4-3 decision 1): every color, radius, spacing and type style a painter or palette
// needs comes from here, read from data/ui/theme-<name>.json. Values never appear in code.
namespace cc::ui
{

enum class Surface : std::uint8_t {
    Canvas, // window chrome: menu bar, toolbar, status bar, dialogs (qpalette.md section 1)
    Panel, // dock contents
};

struct TypeMetrics {
    int sizePx = 14;
    int lineHeightPx = 20;
    int weight = 400;
};

class Theme : public QObject
{
    Q_OBJECT
public:
    using ColorTable = std::array<QColor, static_cast<std::size_t>(theme::Token::Count)>;

    explicit Theme(QObject *parent = nullptr);

    /// Replaces every token from the file and emits changed(). FileCorrupt names the first bad token.
    [[nodiscard]] Result<void> load(const std::filesystem::path &path);

    [[nodiscard]] bool isDark() const;
    [[nodiscard]] QColor color(theme::Token token) const;
    /// A chord or degree colour as drawn on the fretboard: the Okabe-Ito originals on a dark wood, the toned
    /// light set on maple, whatever the theme (user 2026-11-30: the dots follow the board). Other tokens fall
    /// through to color().
    [[nodiscard]] QColor onBoard(theme::Token token, bool darkWood) const;
    [[nodiscard]] int spacing(theme::Spacing key) const;
    /// An animation length in ms (the "motion" section); callers drop it to 0 when the OS has animations off.
    [[nodiscard]] int motion(theme::Motion key) const;
    [[nodiscard]] std::optional<double> shape(theme::Shape key) const;
    [[nodiscard]] TypeMetrics metrics(theme::TypeStyle style) const;
    [[nodiscard]] const QStringList &fontFamilies(theme::FontKey key) const;
    [[nodiscard]] QString numbersFeature() const;
    /// Multiplies every type ramp size (appearance.font-size "large" = 1.15, qpalette.md section 4).
    void setFontScale(double scale);
    [[nodiscard]] double fontScale() const;

    /// A QFont for a type ramp entry in the UI family stack; `tabularNumbers` turns on the tnum feature.
    [[nodiscard]] QFont font(theme::TypeStyle style, bool tabularNumbers = false) const;
    [[nodiscard]] QFont monoFont(theme::TypeStyle style) const;
    /// Full palette (all roles, all three groups) for a surface (qpalette.md sections 2 and 3).
    [[nodiscard]] QPalette palette(Surface surface) const;

signals:
    void changed();

private:
    [[nodiscard]] Result<void> loadColors(const nlohmann::json &doc, const std::filesystem::path &path);
    [[nodiscard]] Result<void> loadMetrics(const nlohmann::json &doc, const std::filesystem::path &path);
    [[nodiscard]] Result<void> loadOnBoard(const nlohmann::json &doc, const std::filesystem::path &path);

    bool m_dark = true;
    ColorTable m_colors{};
    ColorTable m_onDarkWood{}; // "on-board" sets: only the domain tokens are valid, the rest fall through
    ColorTable m_onLightWood{};
    std::array<std::optional<double>, static_cast<std::size_t>(theme::Shape::Count)> m_shapes{};
    std::array<int, static_cast<std::size_t>(theme::Spacing::Count)> m_spacing{};
    std::array<int, static_cast<std::size_t>(theme::Motion::Count)> m_motion{};
    std::array<TypeMetrics, static_cast<std::size_t>(theme::TypeStyle::Count)> m_metrics{};
    std::array<QStringList, static_cast<std::size_t>(theme::FontKey::Count)> m_fonts{};
    QString m_numbersFeature;
    double m_fontScale = 1.0;
};

} // namespace cc::ui
