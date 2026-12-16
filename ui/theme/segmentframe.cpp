// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/theme/segmentframe.h"

#include "ui/theme/theme.h"

#include <QApplication>
#include <QEasingCurve>
#include <QFontMetrics>
#include <QGridLayout>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QToolButton>
#include <QVariantAnimation>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

namespace cc::ui
{

namespace
{

constexpr int borderPx = 1;
constexpr qreal halfPixel = 0.5;
constexpr qreal ovalPenWidth = 2.2; // the marker stroke (routine-chalk.html: 2 px)

// The oval as a hand draws it in one clean stroke (user 2026-12-06 "손으로 그린 타원 느낌", then "쭈글쭈글한
// 원을 원하진 않았음"): the pen starts at the lower left, goes round once and a little past the start with the
// tail drifting inward, and the whole thing leans a touch to the left. No wobble along the way.
constexpr int ovalSteps = 64;
constexpr qreal ovalTurns = 1.05; // the pen overlaps its start by this much of a turn
constexpr qreal ovalStartAngle = 3.6; // radians: lower left
constexpr qreal ovalTailDriftPx = 1.2; // the overlapping tail drifts this far inward
constexpr qreal ovalTiltRadians = -0.035;

QPainterPath chalkOval(const QRectF &rect)
{
    const QPointF centre = rect.center();
    const qreal rx = rect.width() / 2;
    const qreal ry = rect.height() / 2;
    QPainterPath path;
    for (int i = 0; i <= ovalSteps; ++i) {
        const qreal turn = ovalTurns * i / ovalSteps;
        const qreal angle = (2 * std::numbers::pi * turn) + ovalStartAngle;
        const qreal drift = turn > 1 ? ovalTailDriftPx * (turn - 1) / (ovalTurns - 1) : 0.0;
        const QPointF p((rx - drift) * std::cos(angle), (ry - drift) * std::sin(angle));
        const QPointF tilted((p.x() * std::cos(ovalTiltRadians)) - (p.y() * std::sin(ovalTiltRadians)),
                             (p.x() * std::sin(ovalTiltRadians)) + (p.y() * std::cos(ovalTiltRadians)));
        if (i == 0) {
            path.moveTo(centre + tilted);
        } else {
            path.lineTo(centre + tilted);
        }
    }
    return path;
}

/// Windows "Fast Out, Slow In" decelerate curve, cubic-bezier(0, 0, 0, 1) (guidelines.md 1.7).
QEasingCurve decelerate()
{
    QEasingCurve curve(QEasingCurve::BezierSpline);
    curve.addCubicBezierSegment(QPointF(0.0, 0.0), QPointF(0.0, 1.0), QPointF(1.0, 1.0));
    return curve;
}

/// A landing after a drag overshoots and settles like a spring (user 2026-12-03): Qt's OutBack with its default
/// overshoot (1.70158, about a tenth of the distance past the target).
QEasingCurve spring()
{
    return {QEasingCurve::OutBack};
}

/// The same inset the style gives a tool button's own panel, so the oval and a hover fill match to the pixel.
QRectF pillFor(const QToolButton *button)
{
    return QRectF(button->geometry()).adjusted(halfPixel, halfPixel, -halfPixel, -halfPixel);
}

/// Keeps a pill (dragged or overshooting) inside the frame's margins.
QRectF clampInside(QRectF pill, const QRectF &inner)
{
    QPointF topLeft = pill.topLeft();
    topLeft.setX(std::clamp(topLeft.x(), inner.left(), inner.right() - pill.width()));
    topLeft.setY(std::clamp(topLeft.y(), inner.top(), inner.bottom() - pill.height()));
    pill.moveTopLeft(topLeft);
    return pill;
}

} // namespace

SegmentFrame::SegmentFrame(const Theme &theme, QWidget *parent)
    : QWidget(parent)
    , m_theme(&theme)
    , m_grid(new QGridLayout(this))
    , m_slide(new QVariantAnimation(this))
{
    // The oval reaches past a button's sides (an ellipse as wide as the text would clip its ends), so the
    // buttons keep that much room between them and at the frame's edges.
    const int reach = ovalReach();
    m_grid->setContentsMargins(reach + borderPx, borderPx, reach + borderPx, borderPx);
    m_grid->setHorizontalSpacing(2 * reach);
    m_grid->setVerticalSpacing(0);
    connect(m_slide, &QVariantAnimation::valueChanged, this, [this] {
        update();
    });
    connect(m_theme, &Theme::changed, this, &SegmentFrame::applyFaded);
}

int SegmentFrame::ovalReach() const
{
    return m_theme->spacing(theme::Spacing::Control);
}

void SegmentFrame::setColumns(int columns)
{
    m_columns = columns;
}

void SegmentFrame::setCompact()
{
    m_grid->setHorizontalSpacing(ovalReach());
}

void SegmentFrame::setMaxChecked(int count)
{
    m_maxChecked = count;
}

std::vector<QToolButton *> SegmentFrame::checkedButtons() const
{
    if (m_maxChecked > 0) {
        return m_checkOrder;
    }
    std::vector<QToolButton *> checked;
    for (QToolButton *button : m_buttons) {
        if (button->isChecked()) {
            checked.push_back(button);
        }
    }
    return checked;
}

/// Multi-choice bookkeeping: remember the order, and past the limit uncheck the oldest.
void SegmentFrame::noteChecked(QToolButton *button, bool on)
{
    std::erase(m_checkOrder, button);
    if (on) {
        m_checkOrder.push_back(button);
        if (std::cmp_greater(m_checkOrder.size(), m_maxChecked)) {
            m_checkOrder.front()->setChecked(false); // re-enters through toggled(false)
        }
    }
    update();
}

QToolButton *SegmentFrame::addButton(const QString &text, const QString &accessible)
{
    auto *button = new QToolButton(this);
    button->setText(text);
    button->setAccessibleName(accessible);
    button->setCheckable(true);
    button->setAutoExclusive(m_maxChecked == 0);
    button->setAutoRaise(true);
    button->setFont(m_theme->font(theme::TypeStyle::Body, true));
    reserveBoldWidth(button);
    if (m_maxChecked == 0) {
        button->installEventFilter(this); // the oval drag is an exclusive-choice thing
    }
    connect(button, &QToolButton::toggled, button, [this, button](bool on) {
        const bool strong = on || std::ranges::find(m_alwaysStrong, button) != m_alwaysStrong.end();
        button->setFont(m_theme->font(strong ? theme::TypeStyle::BodyStrong : theme::TypeStyle::Body, true));
        if (m_maxChecked > 0) {
            noteChecked(button, on);
        } else if (on) {
            slideTo(button);
        }
    });
    const int index = static_cast<int>(m_buttons.size());
    const int columns = m_columns > 0 ? m_columns : index + 1;
    m_grid->addWidget(button, index / columns, index % columns);
    m_buttons.push_back(button);
    return button;
}

/// The checked label is bold, which is wider: the button is as wide as its bold label from the start, so a
/// check never moves its neighbours (user 2026-12-06 "동그라미 없다가 생기면 자간 틀어짐").
void SegmentFrame::reserveBoldWidth(QToolButton *button) const
{
    const QFontMetrics regular(button->font());
    const QFontMetrics bold(m_theme->font(theme::TypeStyle::BodyStrong, true));
    const int padding = button->sizeHint().width() - regular.horizontalAdvance(button->text());
    button->setFixedWidth(bold.horizontalAdvance(button->text()) + padding);
}

void SegmentFrame::setAlwaysStrong(const QToolButton *button)
{
    m_alwaysStrong.push_back(button);
    for (QToolButton *each : m_buttons) {
        if (each == button) {
            each->setFont(m_theme->font(theme::TypeStyle::BodyStrong, true));
        }
    }
}

void SegmentFrame::setFaded(QToolButton *button)
{
    m_faded.push_back(button);
    applyFaded();
}

/// The secondary ink through the button's own palette (the style draws the label with it); redone on a theme
/// change, since an explicit palette does not follow the application's.
void SegmentFrame::applyFaded()
{
    for (QToolButton *button : m_faded) {
        QPalette palette = button->palette();
        palette.setColor(QPalette::ButtonText, m_theme->color(theme::Token::ContentColorSecondary));
        button->setPalette(palette);
    }
}

const std::vector<QToolButton *> &SegmentFrame::buttons() const
{
    return m_buttons;
}

QRectF SegmentFrame::highlightRect() const
{
    if (m_maxChecked > 0) {
        return {}; // multi-choice: an oval per checked button, nothing slides
    }
    if (m_dragPill.has_value()) {
        return *m_dragPill;
    }
    if (m_slide->state() == QAbstractAnimation::Running) {
        return clampInside(m_slide->currentValue().toRectF(), innerRect());
    }
    for (const QToolButton *button : m_buttons) {
        if (button->isChecked()) {
            return pillFor(button);
        }
    }
    return {};
}

QRectF SegmentFrame::innerRect() const
{
    const int reach = ovalReach();
    return QRectF(rect()).adjusted(reach + borderPx, borderPx, -(reach + borderPx), -borderPx);
}

/// The first check and a frame not shown yet (no geometry) snap instead. The OS "animations" flag is not
/// consulted: a Remote Desktop session reports it off while the user asked for this motion (2026-12-03).
/// A click decelerates in duration-fast; the landing after a drag springs in duration-normal.
void SegmentFrame::slideTo(const QToolButton *button)
{
    m_slide->stop();
    const bool landing = std::exchange(m_landing, false);
    const int duration = m_theme->motion(landing ? theme::Motion::DurationNormal : theme::Motion::DurationFast);
    if (duration > 0 && isVisible() && m_pill.isValid()) {
        m_slide->setEasingCurve(landing ? spring() : decelerate());
        m_slide->setDuration(duration);
        m_slide->setStartValue(m_pill);
        m_slide->setEndValue(pillFor(button));
        m_slide->start();
    }
    update();
}

/// The buttons see the pointer first; a press on the checked one may become a drag of the oval, and then the
/// button must not act on the release itself (it would re-check itself over the button the oval landed on).
bool SegmentFrame::eventFilter(QObject *watched, QEvent *event)
{
    auto *button = qobject_cast<QToolButton *>(watched);
    if (button == nullptr) {
        return QWidget::eventFilter(watched, event);
    }
    const auto *mouse = dynamic_cast<const QMouseEvent *>(event);
    switch (event->type()) {
    case QEvent::MouseButtonPress:
        if (mouse->button() == Qt::LeftButton && button->isChecked()) {
            pressOn(button, mouse);
        }
        return false;
    case QEvent::MouseMove:
        if (m_pressed == button && (mouse->buttons() & Qt::LeftButton) != 0) {
            dragTo(mouse);
            return m_dragPill.has_value();
        }
        return false;
    case QEvent::MouseButtonRelease:
        if (m_pressed == button && mouse->button() == Qt::LeftButton) {
            const bool dragged = m_dragPill.has_value();
            release();
            return dragged;
        }
        return false;
    default:
        return false;
    }
}

void SegmentFrame::pressOn(QToolButton *button, const QMouseEvent *event)
{
    m_pressed = button;
    m_pressPos = mapFromGlobal(event->globalPosition());
    m_grabOffset = pillFor(button).topLeft() - m_pressPos;
}

/// Past the start-drag distance the oval follows the pointer, kept inside the frame's margins.
void SegmentFrame::dragTo(const QMouseEvent *event)
{
    const QPointF pos = mapFromGlobal(event->globalPosition());
    if (!m_dragPill.has_value()) {
        if ((pos - m_pressPos).manhattanLength() < QApplication::startDragDistance()) {
            return;
        }
        m_slide->stop();
        m_pressed->setDown(false);
    }
    QRectF pill = pillFor(m_pressed);
    pill.moveTopLeft(pos + m_grabOffset);
    m_dragPill = clampInside(pill, innerRect());
    update();
}

/// The button nearest to the oval's centre wins: a drag that stops short of the midpoint falls back.
void SegmentFrame::release()
{
    const QToolButton *origin = m_pressed;
    m_pressed = nullptr;
    if (!m_dragPill.has_value()) {
        return;
    }
    const QPointF centre = m_dragPill->center();
    m_pill = *m_dragPill; // the slide home starts where the pointer let go
    m_dragPill.reset();
    QToolButton *target = nearest(centre);
    m_landing = true;
    if (target == origin) {
        slideTo(origin); // nothing toggles, so nothing else would start the slide
    } else {
        target->click(); // checks it (toggled -> slideTo) and tells the owner like a plain click
    }
}

QToolButton *SegmentFrame::nearest(QPointF point) const
{
    QToolButton *best = nullptr;
    qreal bestDistance = 0.0;
    for (QToolButton *button : m_buttons) {
        const QPointF delta = QRectF(button->geometry()).center() - point;
        const qreal distance = std::hypot(delta.x(), delta.y());
        if (best == nullptr || distance < bestDistance) {
            best = button;
            bestDistance = distance;
        }
    }
    return best;
}

/// The chalk oval: an ellipse around the chosen button, reaching ovalReach() past its sides (an ellipse as
/// wide as the text would clip its ends), in the marker colour. No frame, no fill (N 칠판, 2026-12-05).
void SegmentFrame::paintEvent(QPaintEvent * /*event*/)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(
        QPen(m_theme->color(theme::Token::MarkerColor), ovalPenWidth, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.setBrush(Qt::NoBrush);
    if (m_maxChecked > 0) {
        paintChecked(painter);
        return;
    }
    m_pill = highlightRect();
    if (!m_pill.isValid()) {
        return;
    }
    const qreal reach = ovalReach();
    painter.drawPath(chalkOval(m_pill.adjusted(-reach, halfPixel, reach, -halfPixel)));
}

void SegmentFrame::paintChecked(QPainter &painter) const
{
    const qreal reach = ovalReach();
    for (const QToolButton *button : m_buttons) {
        if (button->isChecked()) {
            painter.drawPath(chalkOval(pillFor(button).adjusted(-reach, halfPixel, reach, -halfPixel)));
        }
    }
}

void paintChalkOval(QPainter &painter, const QRectF &rect, const Theme &theme)
{
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(
        QPen(theme.color(theme::Token::MarkerColor), ovalPenWidth, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.setBrush(Qt::NoBrush);
    painter.drawPath(chalkOval(rect));
    painter.restore();
}

} // namespace cc::ui
