// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/fretboard/fretboardview.h"

#include "ui/theme/theme.h"

#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>

#include <algorithm>
#include <array>
#include <cmath>

namespace cc::ui
{

namespace
{

using theme::Token;

constexpr int fretCount = FretboardView::lastFret - FretboardView::firstFret + 1;
constexpr std::array<int, 9> markerFrets{3, 5, 7, 9, 12, 15, 17, 19, 21};
constexpr int doubleMarkerFret = 12;
constexpr qreal markerRadius = 4.0;
constexpr qreal nutWidth = 3.0;
constexpr qreal stringWidthStep = 0.3;
constexpr qreal normalDotPx = 24.0; // ia.md section 2: dot sizes 24 / 44, labels 12 / 18; the dot is scaled
constexpr qreal largeDotPx = 44.0; // between the two from the room the widget gets (user 2026-11-29)
constexpr qreal normalLabelPx = 12.0;
constexpr qreal largeLabelPx = 18.0;
constexpr qreal dotPerFret = 0.7; // a dot takes at most this much of a fret cell
constexpr qreal captionPx = 20.0; // caption line above the fret numbers
constexpr qreal numbersPx = 16.0; // fret number row
constexpr qreal numberGap = 4.0; // between the numbers and the top string's dots (they overlapped, 2026-11-24)
constexpr qreal maxGapPerDot = 2.2; // strings at most this many dot diameters apart (user 2026-11-24: a taller
                                    // panel spread them until the form was hard to read); the rest is centred
constexpr qreal nextRingGap = 4.0; // between a dot and the dashed "next slot too" ring around it
constexpr qreal dashedPen = 1.5;
constexpr qreal lightnessForDarkInk = 0.6;

/// Label ink for a dot: dark text on light fills, light text on dark ones (token fretboard-dot-label-color is
/// declared `on_color(dot fill)` in the theme, i.e. computed here).
QColor inkFor(const QColor &fill, const Theme &theme)
{
    return fill.lightnessF() > lightnessForDarkInk ? theme.color(Token::BackgroundContentColor)
                                                   : theme.color(Token::AccentContentColorOnAccent);
}

/// 12 px labels on 24 px dots, 18 px on 44 px, straight in between.
int labelPxFor(qreal radius)
{
    const qreal t = ((radius * 2.0) - normalDotPx) / (largeDotPx - normalDotPx);
    return static_cast<int>(std::lround(normalLabelPx + (t * (largeLabelPx - normalLabelPx))));
}

} // namespace

qreal FretboardView::Geometry::fretX(int fret) const
{
    return left + ((static_cast<qreal>(fret - FretboardView::firstFret) + 0.5) * fretWidth);
}

qreal FretboardView::Geometry::stringY(int string) const
{
    return top + (static_cast<qreal>(string - 1) * stringGap);
}

FretboardView::FretboardView(const Theme &theme, QWidget *parent)
    : QWidget(parent)
    , m_theme(&theme)
{
    setFocusPolicy(Qt::NoFocus); // click = sound only, no keyboard use; the focus frame a click drew around the
                                 // board looked like a selection (user 2026-11-27)
    setAccessibleName(tr("지판"));
    setMinimumHeight(minimumSizeHint().height());
}

void FretboardView::setScene(FretboardScene scene)
{
    m_scene = std::move(scene);
    update();
}

const FretboardScene &FretboardView::scene() const
{
    return m_scene;
}

void FretboardView::setStringCount(int count)
{
    m_strings = std::clamp(count, theory::minStrings, theory::maxStrings);
    update();
}

QSize FretboardView::sizeHint() const
{
    return {fretCount * 40,
            static_cast<int>(6 * normalDotPx) + (2 * m_theme->spacing(theme::Spacing::SurfaceEdge)) + 40};
}

QSize FretboardView::minimumSizeHint() const
{
    const int gap = m_theme->spacing(theme::Spacing::TargetMin); // one click target per string (WCAG 2.5.8)
    return {fretCount * 16, (m_strings * gap) + (2 * m_theme->spacing(theme::Spacing::SurfaceEdge)) + 32};
}

/// The dot is as big as the room allows between 24 and 44 px: the column under the caption and numbers must
/// hold every string at the maximum gap, and a dot must not fill a fret cell.
FretboardView::Geometry FretboardView::geometry() const
{
    const qreal edge = m_theme->spacing(theme::Spacing::SurfaceEdge);
    const qreal left = edge + 24.0; // room for string names
    const qreal headroom = edge + captionPx + numbersPx + numberGap; // caption, numbers, then the dots
    const qreal fretWidth = (width() - left - edge) / fretCount;
    const qreal column = height() - headroom - edge;
    const qreal rows = ((m_strings - 1) * maxGapPerDot) + 1.0; // dot diameters a fully spread board takes
    const qreal radius = std::clamp(std::min(column / rows, fretWidth * dotPerFret), normalDotPx, largeDotPx) / 2.0;
    const qreal top = headroom + radius;
    const qreal room = height() - top - edge - radius; // the last string's dots need room too
    const qreal stringGap = std::min(room / std::max(1, m_strings - 1), maxGapPerDot * 2.0 * radius);
    const qreal boardTop = top + ((room - (stringGap * (m_strings - 1))) / 2.0);
    return Geometry{left, boardTop, fretWidth, stringGap, radius};
}

void FretboardView::paintEvent(QPaintEvent * /*event*/)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.fillRect(rect(), m_theme->color(Token::BackgroundContentColor));
    const Geometry g = geometry();
    paintBoard(painter, g);
    paintDots(painter, g);
}

void FretboardView::paintBoard(QPainter &painter, const Geometry &g) const
{
    const qreal boardTop = g.stringY(1);
    const qreal boardBottom = g.stringY(m_strings);
    painter.setFont(m_theme->font(theme::TypeStyle::Caption, true));
    for (int fret = firstFret; fret <= lastFret + 1; ++fret) {
        const qreal x = g.left + (static_cast<qreal>(fret - firstFret) * g.fretWidth);
        const bool nut = fret == 1; // the line between the open column and fret 1
        painter.setPen(QPen(m_theme->color(Token::FretboardFretColor), nut ? nutWidth : 1.0));
        painter.drawLine(QPointF(x, boardTop), QPointF(x, boardBottom));
        if (fret <= lastFret) {
            painter.setPen(m_theme->color(Token::ContentColorSecondary));
            const qreal numbersTop = g.top - g.radius - numberGap - numbersPx;
            painter.drawText(QRectF(x, numbersTop, g.fretWidth, numbersPx), Qt::AlignCenter, QString::number(fret));
        }
    }
    for (int string = 1; string <= m_strings; ++string) {
        const qreal y = g.stringY(string);
        painter.setPen(QPen(m_theme->color(Token::FretboardStringColor), 1.0 + ((string - 1) * stringWidthStep)));
        painter.drawLine(QPointF(g.left, y), QPointF(g.left + (fretCount * g.fretWidth), y));
    }
    painter.setBrush(m_theme->color(Token::FretboardMarkerColor));
    painter.setPen(Qt::NoPen);
    const qreal middle = (boardTop + boardBottom) / 2.0;
    for (const int fret : markerFrets) {
        const qreal x = g.fretX(fret);
        if (fret == doubleMarkerFret) {
            painter.drawEllipse(QPointF(x, (g.stringY(1) + g.stringY(2)) / 2.0), markerRadius, markerRadius);
            painter.drawEllipse(QPointF(x, (g.stringY(m_strings - 1) + g.stringY(m_strings)) / 2.0),
                                markerRadius,
                                markerRadius);
        } else {
            painter.drawEllipse(QPointF(x, middle), markerRadius, markerRadius);
        }
    }
    if (!m_scene.caption.isEmpty()) {
        painter.setFont(m_theme->font(theme::TypeStyle::BodyStrong));
        painter.setPen(m_theme->color(Token::AccentColorDefault));
        painter.drawText(QPointF(g.left, g.top - g.radius - numberGap - numbersPx - 6.0), m_scene.caption);
    }
}

namespace
{

/// A rounded square turned 45 degrees inside `box`: the upper-note dot and its preview ring.
void drawDiamond(QPainter &painter, const QRectF &box)
{
    const qreal r = box.width() / 2.0;
    painter.save();
    painter.translate(box.center());
    painter.rotate(45.0);
    painter.drawRoundedRect(QRectF(-r * 0.8, -r * 0.8, r * 1.6, r * 1.6), 2.0, 2.0);
    painter.restore();
}

} // namespace

void FretboardView::paintDotShape(QPainter &painter, const FretDot &dot, const QRectF &box) const
{
    const bool preview = dot.shape == DotShape::Dashed || dot.shape == DotShape::DashedDiamond;
    const bool diamond = dot.shape == DotShape::Diamond || dot.shape == DotShape::DashedDiamond;
    if (preview) {
        painter.setBrush(m_theme->color(Token::BackgroundLayer3Color));
        painter.setPen(QPen(m_theme->color(Token::BorderColorEmphasis), dashedPen, Qt::DashLine));
    } else {
        const QColor outline =
            dot.emphasized ? m_theme->color(Token::AccentColorDefault) : m_theme->color(Token::BackgroundContentColor);
        painter.setBrush(dot.fill);
        painter.setPen(QPen(outline, dot.emphasized ? 3.0 : 2.0));
    }
    if (diamond) {
        drawDiamond(painter, box);
    } else {
        painter.drawEllipse(box);
    }
    if (preview) {
        painter.setPen(m_theme->color(Token::ContentColorSecondary));
        return;
    }
    if (dot.nextToo) {
        paintNextRing(painter, box, dot.nextUpper);
    }
    painter.setPen(inkFor(dot.fill, *m_theme));
}

/// The next slot plays this position too. The dashed preview dot used to sit under the solid one, unseen (user
/// 2026-11-27), so the preview becomes a dashed ring outside it instead, shaped like the next note's dot.
void FretboardView::paintNextRing(QPainter &painter, const QRectF &box, bool diamond) const
{
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(m_theme->color(Token::BorderColorEmphasis), dashedPen, Qt::DashLine));
    const QRectF ring = box.adjusted(-nextRingGap, -nextRingGap, nextRingGap, nextRingGap);
    if (diamond) {
        drawDiamond(painter, ring);
    } else {
        painter.drawEllipse(ring);
    }
}

void FretboardView::paintDots(QPainter &painter, const Geometry &g) const
{
    const qreal r = g.radius;
    QFont labelFont = m_theme->font(theme::TypeStyle::Caption);
    labelFont.setPixelSize(labelPxFor(r));
    labelFont.setWeight(QFont::Bold);
    painter.setFont(labelFont);
    for (const FretDot &dot : m_scene.dots) {
        const QPointF center(g.fretX(dot.position.fret), g.stringY(dot.position.string));
        const QRectF box(center.x() - r, center.y() - r, 2 * r, 2 * r);
        paintDotShape(painter, dot, box);
        painter.drawText(box, Qt::AlignCenter, dot.label);
        if (!dot.nextLabel.isEmpty()) {
            paintNextLabel(painter, dot, box);
            painter.setFont(labelFont);
        }
    }
}

/// The next slot's degree at a shared position (user 2026-11-27): small, in the preview ink, just outside the
/// ring at two o'clock, so the dot keeps its own label readable.
void FretboardView::paintNextLabel(QPainter &painter, const FretDot &dot, const QRectF &box) const
{
    QFont small = painter.font();
    small.setPixelSize(std::max(8, (labelPxFor(box.width() / 2.0) * 3) / 4));
    painter.setFont(small);
    painter.setPen(m_theme->color(Token::ContentColorSecondary));
    const qreal lineHeight = small.pixelSize() + 2.0;
    const QRectF at(box.right() - (box.width() / 4.0), box.top() - nextRingGap - lineHeight, box.width(), lineHeight);
    painter.drawText(at, Qt::AlignLeft | Qt::AlignBottom, dot.nextLabel);
}

std::optional<theory::StringFret> FretboardView::hitTest(QPointF point) const
{
    const Geometry g = geometry();
    const int fret = static_cast<int>(std::floor((point.x() - g.left) / g.fretWidth)) + firstFret;
    const int string = static_cast<int>(std::lround((point.y() - g.top) / g.stringGap)) + 1;
    if (fret < firstFret || fret > lastFret || string < 1 || string > m_strings) {
        return std::nullopt;
    }
    return theory::StringFret{string, fret};
}

void FretboardView::mousePressEvent(QMouseEvent *event)
{
    if (const auto hit = hitTest(event->position())) {
        emit positionClicked(*hit);
    }
}

} // namespace cc::ui
