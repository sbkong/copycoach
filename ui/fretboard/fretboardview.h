// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include "core/theory/constants.h"
#include "core/theory/tuning.h"

#include <QColor>
#include <QString>
#include <QWidget>

#include <optional>
#include <vector>

// The fretboard painter (components.md section 2.3): frets 0..22, string 1 on top, dots = circle (chord tone),
// diamond (upper structure), dashed (next-slot preview), label always drawn. The dot grows with the room,
// 24..44 px (user 2026-11-29: a maximized 1080p window left the board small in a white field). Reads tokens
// only through Theme.
namespace cc::ui
{

class Theme;

enum class DotShape : std::uint8_t {
    Circle,
    Diamond,
    Dashed, // next-slot preview of a chord tone
    DashedDiamond, // next-slot preview of an upper note (user 2026-11-27: "where to press next" was missing)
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

    explicit FretboardView(const Theme &theme, QWidget *parent = nullptr);

    void setScene(FretboardScene scene);
    [[nodiscard]] const FretboardScene &scene() const;
    void setStringCount(int count);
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
        qreal left, top, fretWidth, stringGap, radius;
        [[nodiscard]] qreal fretX(int fret) const;
        [[nodiscard]] qreal stringY(int string) const;
    };
    [[nodiscard]] Geometry geometry() const;
    [[nodiscard]] std::optional<theory::StringFret> hitTest(QPointF point) const;
    void paintBoard(QPainter &painter, const Geometry &g) const;
    void paintDots(QPainter &painter, const Geometry &g) const;
    void paintDotShape(QPainter &painter, const FretDot &dot, const QRectF &box) const;
    void paintNextRing(QPainter &painter, const FretDot &dot, const QRectF &box) const;
    void paintNextLabel(QPainter &painter, const FretDot &dot, const QRectF &box) const;
    void paintLines(QPainter &painter, const Geometry &g) const;
    void paintFaintDot(QPainter &painter, const FretDot &dot, const Geometry &g) const;
    void paintNames(QPainter &painter, const Geometry &g) const;
    [[nodiscard]] qreal namesHeight() const;
    const Theme *m_theme;
    FretboardScene m_scene;
    int m_strings = 6;
};

} // namespace cc::ui
