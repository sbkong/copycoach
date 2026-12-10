// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/routine/chorddiagram.h"

#include "ui/theme/theme.h"

#include <QFontMetrics>
#include <QPainter>

#include <algorithm>
#include <utility>

namespace cc::ui
{

namespace
{

constexpr int strings = 6;
constexpr int minFrets = 4; // the window is at least this many frets wide, so a two-fret voicing is not cramped
constexpr int windowFrets = 4; // frets shown from the lowest fretted note
constexpr int dotRadius = 7;
constexpr int stringGap = 15;
constexpr int topPad = 4;
constexpr int stringTop = 8; // the first string sits this far below topPad (room for the thick nut's top)
constexpr int numberRow = 13; // the fret-number row below the lowest string's dot (user 2026-12-07: it was covered)
constexpr int leftPad = 22; // a gutter on the left for the open-string letters, so the chart reads as a guitar neck
constexpr int rightPad = 6;
constexpr int cellTarget = 22; // the width stretches with the number of frets, so a scale form is not squeezed

} // namespace

ChordDiagram::ChordDiagram(const Theme &theme, QWidget *parent)
    : QWidget(parent)
    , m_theme(&theme)
{
}

void ChordDiagram::computeWindow()
{
    int low = 0;
    bool anyFretted = false;
    for (const DiagramDot &dot : m_dots) {
        if (dot.position.fret > 0) {
            low = anyFretted ? std::min(low, dot.position.fret) : dot.position.fret;
            anyFretted = true;
        }
    }
    int high = 0;
    for (const DiagramDot &dot : m_dots) {
        high = std::max(high, dot.position.fret);
    }
    m_firstFret = anyFretted ? std::max(low - 1, 0) : 0; // the wire before the lowest fretted note, or the nut
    m_lastFret = std::max({high, m_firstFret + windowFrets, m_firstFret + minFrets});
}

void ChordDiagram::setDots(std::vector<DiagramDot> dots)
{
    m_dots = std::move(dots);
    computeWindow();
    setFixedHeight(sizeHint().height()); // pin the height so the card cannot clip the low strings and fret numbers
    updateGeometry();
    update();
}

const std::vector<DiagramDot> &ChordDiagram::dots() const
{
    return m_dots;
}

int ChordDiagram::firstFret() const
{
    return m_firstFret;
}

int ChordDiagram::lastFret() const
{
    return m_lastFret;
}

/// The board's pixel geometry for the current size and fret window.
struct ChordDiagram::Geometry {
    int firstFret;
    qreal cellW;
    [[nodiscard]] qreal fretX(int fret) const
    {
        return leftPad + ((fret - firstFret) * cellW);
    }
    /// The middle of fret `fret`'s cell: between the wire before it and its own wire, where the finger goes and
    /// where its number is printed. (Until 2026-12-10 this was the cell after the wire: every dot sat one number to
    /// the right, and a note on the window's last fret was cut off.)
    [[nodiscard]] qreal cellX(int fret) const
    {
        return fretX(fret) - (cellW / 2.0);
    }
    [[nodiscard]] static qreal stringY(int string)
    {
        return topPad + stringTop + ((string - 1) * stringGap);
    }
};

QSize ChordDiagram::sizeHint() const
{
    const int cols = std::max(m_lastFret - m_firstFret, 1);
    const int height = topPad + stringTop + ((strings - 1) * stringGap) + dotRadius + 2 + numberRow + 2;
    return {leftPad + rightPad + (cols * cellTarget), height};
}

QSize ChordDiagram::minimumSizeHint() const
{
    return sizeHint(); // the board keeps its size: a strip of diagrams must not squeeze them flat
}

bool ChordDiagram::isPlayed(int string) const
{
    return std::ranges::any_of(m_dots, [string](const DiagramDot &dot) {
        return dot.position.string == string;
    });
}

/// The frets (a thick nut at fret 0), the strings (a played string solid, an unused one a faint dashed line so the
/// shape reads as a real fingering) and the fret numbers below the board.
void ChordDiagram::paintBoard(QPainter &painter, const Geometry &geom) const
{
    const QColor line = m_theme->color(theme::Token::BorderColorEmphasis);
    const QColor faint = m_theme->color(theme::Token::BorderColorDefault);
    for (int fret = m_firstFret; fret <= m_lastFret; ++fret) {
        painter.setPen(QPen(line, fret == 0 ? 2.5 : 1.0));
        painter.drawLine(QPointF(geom.fretX(fret), Geometry::stringY(1) - 6),
                         QPointF(geom.fretX(fret), Geometry::stringY(strings) + 6));
    }
    for (int string = 1; string <= strings; ++string) {
        QPen pen(isPlayed(string) ? line : faint, 1.0);
        pen.setStyle(isPlayed(string) ? Qt::SolidLine : Qt::DashLine); // an unused string: dashed (user 2026-12-07)
        painter.setPen(pen);
        painter.drawLine(QPointF(geom.fretX(m_firstFret), Geometry::stringY(string)),
                         QPointF(geom.fretX(m_lastFret), Geometry::stringY(string)));
    }
    QFont small = m_theme->font(theme::TypeStyle::Caption);
    small.setPointSizeF(small.pointSizeF() - 2);
    painter.setFont(small);
    painter.setPen(m_theme->color(theme::Token::ContentColorSecondary));
    for (int string = 1; string <= strings; ++string) { // the open-string letters in the left gutter (E B G D A E)
        if (!m_stringNames[static_cast<std::size_t>(string - 1)].isEmpty()) {
            painter.drawText(QRectF(0, Geometry::stringY(string) - 7, leftPad - 5.0, 14),
                             Qt::AlignRight | Qt::AlignVCenter,
                             m_stringNames[static_cast<std::size_t>(string - 1)]);
        }
    }
    const qreal numberY = Geometry::stringY(strings) + dotRadius + 2; // below the lowest string's dot
    for (int fret = m_firstFret + 1; fret <= m_lastFret; ++fret) {
        painter.drawText(QRectF(geom.fretX(fret - 1), numberY, geom.cellW, numberRow),
                         Qt::AlignCenter,
                         QString::number(fret));
    }
}

void ChordDiagram::setStringNames(std::array<QString, 6> names)
{
    m_stringNames = std::move(names);
    update();
}

void ChordDiagram::paintEvent(QPaintEvent * /*event*/)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    const int cols = std::max(m_lastFret - m_firstFret, 1);
    const Geometry geom{m_firstFret, (width() - leftPad - rightPad) / static_cast<qreal>(cols)};
    paintBoard(painter, geom);
    QFont dotFont = m_theme->font(theme::TypeStyle::Caption, true);
    dotFont.setPointSizeF(dotFont.pointSizeF() - 1);
    for (const DiagramDot &dot : m_dots) {
        const qreal cx = dot.position.fret == 0 ? geom.fretX(0) : geom.cellX(dot.position.fret);
        const qreal cy = Geometry::stringY(dot.position.string);
        painter.setPen(Qt::NoPen);
        painter.setBrush(dot.fill);
        painter.drawEllipse(QPointF(cx, cy), dotRadius, dotRadius);
        painter.setFont(dotFont);
        painter.setPen(m_theme->color(theme::Token::BackgroundContentColor));
        painter.drawText(QRectF(cx - dotRadius, cy - dotRadius, 2.0 * dotRadius, 2.0 * dotRadius),
                         Qt::AlignCenter,
                         dot.label);
    }
}

} // namespace cc::ui
