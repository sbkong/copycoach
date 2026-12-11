// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include "core/theory/constants.h"
#include "core/theory/tuning.h"

#include <QColor>
#include <QPixmap>
#include <QString>
#include <QWidget>

#include <array>
#include <optional>
#include <vector>

// The fretboard painter (components.md section 2.3): frets 0..22, string 1 on top, dots = circle (chord tone),
// diamond (upper structure), dashed (next-slot preview), label always drawn. The dot grows with the room,
// 24..44 px (user 2026-11-29: a maximized 1080p window left the board small in a white field). Since 2026-11-30
// the board is painted as a real fingerboard (user: "실제 기타 프렛처럼"): 12-TET fret spacing, a wood with grain,
// bone nut, nickel wires, plain and wound strings, pearl inlays — ebony, rosewood or maple. Reads tokens only
// through Theme.
namespace cc::ui
{

class Theme;

enum class DotShape : std::uint8_t {
    Circle,
    Diamond,
    Dashed, // next-slot preview of a chord tone
    DashedDiamond, // next-slot preview of an upper note (user 2026-11-27: "where to press next" was missing)
};

enum class Wood : std::uint8_t {
    Ebony,
    Rosewood,
    Maple, // the light one: dots take the toned light colour set on it
};

/// appearance.fretboard-wood ("ebony" / "rosewood" / "maple") -> the wood; anything else is ebony.
[[nodiscard]] Wood woodNamed(const QString &settingValue);

enum class WoodPart : std::uint8_t {
    Board,
    Shade, // the darker tone at the bottom edge; also the outline that lifts a dot off the strings
    Grain,
};

struct FretDot {
    theory::StringFret position{1, 0};
    QString label;
    QColor fill;
    DotShape shape = DotShape::Circle;
    bool emphasized = false; // accent outline: an altered note (routine-spec.md section 2.5) / the cursor note
    bool nextToo = false; // the next slot plays this position as well: a dashed ring outside the dot
    bool nextUpper = false; // ... and there it is an upper note: the ring is a diamond (user 2026-11-28)
    QString nextLabel; // its label there when it differs from ours (a degree; the note name never differs)
    bool faint = false; // another slot's note in the whole-progression view: smaller, hollow, its chord colour
    QColor nextFill; // the next chord's colour for the ring and its label (user 2026-11-29: grey was invisible)
    bool avoid = false; // a modal avoid note: black fill with a light ring; light fill with a dark ring when sounding
};

/// Whole-progression view (user 2026-11-29, mockup C): a voice-leading line between two slots on a string.
struct FretLine {
    theory::StringFret from{1, 0};
    theory::StringFret to{1, 0};
    QColor color;
};

/// ... and a chord name under the board at its root's fret; row 0 or 1 keeps neighbours from overlapping.
struct FretName {
    int fret = 0;
    int row = 0;
    QString text;
    QColor color;
    bool bold = false; // the slot shown
};

struct FretboardScene {
    std::vector<FretDot> dots;
    std::vector<FretLine> lines;
    std::vector<FretName> names;
    QString caption; // top-left, e.g. "Cmaj7 → Fmaj7" (empty since 2026-11-29: the head row names the chords)
};

class FretboardView final : public QWidget
{
    Q_OBJECT
public:
    static constexpr int firstFret = 0;
    static constexpr int lastFret = 22;
    static constexpr int wireCount = lastFret - firstFret + 2; // wire 0 = left edge, 1 = nut, n = fret n-1

    explicit FretboardView(const Theme &theme, QWidget *parent = nullptr);

    void setScene(FretboardScene scene);
    [[nodiscard]] const FretboardScene &scene() const;
    void setStringCount(int count);
    void setWood(Wood wood);
    [[nodiscard]] Wood wood() const;
    /// Ebony and rosewood are dark; the dot colours on them are the Okabe-Ito originals, on maple the light set.
    [[nodiscard]] static bool isDarkWood(Wood wood);
    [[nodiscard]] QSize sizeHint() const override;
    [[nodiscard]] QSize minimumSizeHint() const override;

signals:
    /// Click in play mode: the position under the pointer (string 1..N, fret 0..22).
    void positionClicked(cc::theory::StringFret position);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;

private:
    struct Geometry {
        qreal left, top, fretWidth, stringGap, radius; // fretWidth = the average cell, for the dot size
        std::array<qreal, FretboardView::wireCount> wires; // x of each wire, 12-TET spaced from the nut
        [[nodiscard]] qreal fretX(int fret) const; // the cell centre
        [[nodiscard]] qreal stringY(int string) const;
        [[nodiscard]] qreal boardTop() const;
        [[nodiscard]] qreal boardBottom(int strings) const;
    };
    [[nodiscard]] Geometry geometry() const;
    [[nodiscard]] std::optional<theory::StringFret> hitTest(QPointF point) const;
    void paintBoard(QPainter &painter, const Geometry &g) const;
    void paintCaption(QPainter &painter, const Geometry &g) const;
    void paintWood(QPainter &painter, const QRectF &board) const;
    void paintInlays(QPainter &painter, const Geometry &g) const;
    void paintWires(QPainter &painter, const Geometry &g, const QRectF &board) const;
    void paintStrings(QPainter &painter, const Geometry &g) const;
    void paintNumbers(QPainter &painter, const Geometry &g) const;
    void paintDots(QPainter &painter, const Geometry &g) const;
    void paintDotShape(QPainter &painter, const FretDot &dot, const QRectF &box) const;
    void paintNextRing(QPainter &painter, const FretDot &dot, const QRectF &box) const;
    void paintNextLabel(QPainter &painter, const FretDot &dot, const QRectF &box) const;
    void paintLines(QPainter &painter, const Geometry &g) const;
    void paintFaintDot(QPainter &painter, const FretDot &dot, const Geometry &g) const;
    void paintNames(QPainter &painter, const Geometry &g) const;
    [[nodiscard]] qreal namesHeight() const;
    [[nodiscard]] QColor woodColor(WoodPart part) const;
    [[nodiscard]] const QPixmap &grainTile() const;
    [[nodiscard]] const QPixmap &boardTile(const Geometry &g) const; // the static board (wood, frets, strings), cached
    const Theme *m_theme;
    FretboardScene m_scene;
    int m_strings = 6;
    Wood m_wood = Wood::Ebony;
    mutable QPixmap m_grain; // the grain map of m_wood in its colours (ui/wood/*.png), made on first paint
    mutable std::optional<Wood> m_grainWood;
    // The static board (wood + inlays + frets + strings + numbers) is the same until the wood or the size
    // changes, but scaling the grain pixmap smoothly each paint is costly. It is rendered once into this cache
    // and blitted; only the dots, lines and names are drawn fresh. Without it, the per-slot repaint during
    // playback stalled the score playhead every measure (user 2026-12-07).
    mutable QPixmap m_boardCache;
    mutable std::optional<Wood> m_boardCacheWood;
    mutable QSize m_boardCacheSize;
    // where the cached board's rows stand (top, string gap, dot radius): the row of chord names under the board
    // (전체 진행) moves them without the widget changing size
    mutable std::array<qreal, 3> m_boardCacheRows{};
};

} // namespace cc::ui
