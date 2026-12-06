// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/routine/chordballoon.h"

#include "generated/settingkeys.h"
#include "ui/routine/notelabel.h"
#include "ui/shell/settings.h"
#include "ui/theme/theme.h"

#include <QFontMetrics>
#include <QPainter>
#include <QPainterPath>

#include <algorithm>

namespace cc::ui
{

namespace
{

using theme::Token;

constexpr int windowFrets = 6; // the mockup's mini fingering: six strings by six frets
constexpr int cellPx = 24; // one string by one fret
constexpr int tailPx = 8; // the tail under the bubble, pointing at the chord name
constexpr qreal dotShare = 0.72; // a dot's diameter as a share of a cell
constexpr qreal lightnessForDarkInk = 0.6; // the same threshold as the fretboard's label ink

QColor inkFor(const QColor &fill, const Theme &theme)
{
    return fill.lightnessF() > lightnessForDarkInk ? theme.color(Token::LabelInkDarkColor)
                                                   : theme.color(Token::LabelInkLightColor);
}

} // namespace

ChordBalloon::ChordBalloon(const Theme &theme, const Settings &settings, QWidget *parent)
    : QWidget(parent)
    , m_theme(&theme)
    , m_settings(&settings)
    , m_tuning(theory::Tuning::standardSix())
{
    setAttribute(Qt::WA_TransparentForMouseEvents); // the pointer keeps moving on the score under it
    setAccessibleName(tr("코드 풍선"));
    hide();
}

/// "IVmaj7 · 5번줄 · 윗 4음 Am7 · 다음 Bm7♭5": what the board's head row said until design review 10; the upper
/// four read as drop 2 once the root is hidden (spec 2.4, user 2026-11-27).
void ChordBalloon::showSlot(const Slot &slot, const Slot *next, const theory::Tuning &tuning, QPoint anchor)
{
    m_slot = slot;
    m_tuning = tuning;
    QStringList detail;
    if (!slot.roman.isEmpty()) {
        detail << slot.roman;
    }
    if (!slot.rootString.isEmpty()) {
        detail << slot.rootString;
    }
    if (!slot.upperFour.isEmpty()) {
        const bool rootHidden =
            rootDisplayOf(m_settings->stringValue(setting::Key::ViewFretboardRoot)) == RootDisplay::Hide;
        detail << (rootHidden ? tr("드랍 2 = %1").arg(slot.upperFour) : tr("윗 4음 %1").arg(slot.upperFour));
    }
    if (next != nullptr) {
        detail << tr("다음 %1").arg(next->name);
    }
    m_detail = detail.join(QStringLiteral(" · "));
    const int edge = m_theme->spacing(theme::Spacing::ContentArea);
    const QFontMetrics title(m_theme->font(theme::TypeStyle::BodyStrong));
    const QFontMetrics caption(m_theme->font(theme::TypeStyle::Caption));
    const int textWidth = std::max(title.horizontalAdvance(slot.name), caption.horizontalAdvance(m_detail));
    const int width = std::max(textWidth, cellPx * windowFrets) + (2 * edge);
    const int height = edge + title.height() + caption.height() + edge + caption.height()
        + (cellPx * m_tuning.stringCount()) + edge + tailPx;
    const QWidget *host = parentWidget();
    int x = anchor.x() - (width / 2);
    x = std::clamp(x, 0, std::max(0, host->width() - width));
    m_tail = anchor.x() - x;
    setGeometry(x, std::max(0, anchor.y() - height), width, height);
    show();
    raise();
    update();
}

QString ChordBalloon::title() const
{
    return m_slot.name;
}

QString ChordBalloon::detail() const
{
    return m_detail;
}

/// The window starts a fret under the voicing's lowest fret (an open position starts at the nut).
int ChordBalloon::firstFret() const
{
    int lowest = 0;
    bool any = false;
    for (const SlotNote &note : m_slot.notes) {
        lowest = any ? std::min(lowest, note.position.fret) : note.position.fret;
        any = true;
    }
    return std::max(0, lowest - 1);
}

QRectF ChordBalloon::gridRect() const
{
    const int edge = m_theme->spacing(theme::Spacing::ContentArea);
    const QFontMetrics title(m_theme->font(theme::TypeStyle::BodyStrong));
    const QFontMetrics caption(m_theme->font(theme::TypeStyle::Caption));
    const int top = edge + title.height() + caption.height() + edge + caption.height();
    return {static_cast<qreal>(edge),
            static_cast<qreal>(top),
            static_cast<qreal>(cellPx * windowFrets),
            static_cast<qreal>(cellPx * m_tuning.stringCount())};
}

void ChordBalloon::paintEvent(QPaintEvent * /*event*/)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    paintBubble(painter);
    const int edge = m_theme->spacing(theme::Spacing::ContentArea);
    painter.setPen(m_theme->color(Token::ContentColorDefault));
    painter.setFont(m_theme->font(theme::TypeStyle::BodyStrong));
    const QFontMetrics title(painter.font());
    painter.drawText(QPoint(edge, edge + title.ascent()), m_slot.name);
    painter.setPen(m_theme->color(Token::ContentColorSecondary));
    painter.setFont(m_theme->font(theme::TypeStyle::Caption));
    const QFontMetrics caption(painter.font());
    painter.drawText(QPoint(edge, edge + title.height() + caption.ascent()), m_detail);
    const QRectF grid = gridRect();
    paintWindow(painter, grid);
    paintDots(painter, grid);
}

/// The bubble and its tail in one path: elevated surface, emphasis border.
void ChordBalloon::paintBubble(QPainter &painter) const
{
    const qreal radius = m_theme->shape(theme::Shape::ControlRadius).value_or(0.0);
    const QRectF body = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -tailPx - 0.5);
    QPainterPath path;
    path.addRoundedRect(body, radius, radius);
    QPainterPath tail;
    const qreal tip = std::clamp(static_cast<qreal>(m_tail), body.left() + tailPx, body.right() - tailPx);
    tail.moveTo(tip - tailPx, body.bottom());
    tail.lineTo(tip, body.bottom() + tailPx);
    tail.lineTo(tip + tailPx, body.bottom());
    tail.closeSubpath();
    path = path.united(tail);
    painter.setPen(QPen(m_theme->color(Token::BorderColorEmphasis), 1.0));
    painter.setBrush(m_theme->color(Token::BackgroundElevatedColor));
    painter.drawPath(path);
}

/// Six strings (string 1 on top, like the board) by six frets, the first and last fret numbers above.
void ChordBalloon::paintWindow(QPainter &painter, const QRectF &grid) const
{
    const int first = firstFret();
    painter.setPen(m_theme->color(Token::ContentColorSecondary));
    painter.setFont(m_theme->font(theme::TypeStyle::Caption, true));
    const QFontMetrics caption(painter.font());
    const qreal numbers = grid.top() - (cellPx / 2.0) + (caption.ascent() / 2.0);
    painter.drawText(QPointF(grid.left(), numbers), QString::number(first));
    const QString last = QString::number(first + windowFrets - 1);
    painter.drawText(QPointF(grid.right() - caption.horizontalAdvance(last), numbers), last);
    painter.setPen(QPen(m_theme->color(Token::BorderColorEmphasis), 1.0));
    const int strings = m_tuning.stringCount();
    for (int s = 0; s < strings; ++s) { // strings: horizontal, through the cell centres
        const qreal y = grid.top() + ((s + 0.5) * cellPx);
        painter.drawLine(QPointF(grid.left(), y), QPointF(grid.right(), y));
    }
    for (int f = 0; f <= windowFrets; ++f) { // fret wires: the cell borders; the nut is thicker
        const qreal x = grid.left() + (f * cellPx);
        painter.setPen(QPen(m_theme->color(Token::BorderColorEmphasis), first == 0 && f == 0 ? 3.0 : 1.0));
        painter.drawLine(QPointF(x, grid.top()), QPointF(x, grid.bottom()));
    }
}

/// The voicing's notes in their degree colours (the chord colour would make every dot the same), labelled by
/// the label setting; upper notes as diamonds like on the board.
void ChordBalloon::paintDots(QPainter &painter, const QRectF &grid) const
{
    const int first = firstFret();
    const qreal diameter = cellPx * dotShare;
    painter.setFont(m_theme->font(theme::TypeStyle::Caption, true));
    for (const SlotNote &note : m_slot.notes) {
        const int column = note.position.fret - first;
        if (column < 0 || column >= windowFrets) {
            continue; // a stretch beyond the window (the window is six frets wide, routine voicings are narrower)
        }
        const QPointF centre(grid.left() + ((column + 0.5) * cellPx),
                             grid.top() + ((note.position.string - 0.5) * cellPx));
        const QColor fill = m_theme->color(note.degreeColor);
        painter.setPen(Qt::NoPen);
        painter.setBrush(fill);
        const QRectF dot(centre.x() - (diameter / 2), centre.y() - (diameter / 2), diameter, diameter);
        if (note.kind == DotKind::Upper) {
            painter.save();
            painter.translate(centre);
            painter.rotate(45.0);
            painter.drawRect(QRectF(-diameter / 2, -diameter / 2, diameter, diameter));
            painter.restore();
        } else {
            painter.drawEllipse(dot);
        }
        painter.setPen(inkFor(fill, *m_theme));
        painter.drawText(dot, Qt::AlignCenter, noteLabel(note, *m_settings));
    }
}

} // namespace cc::ui
