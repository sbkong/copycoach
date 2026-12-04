// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/theme/segmentframe.h"

#include "ui/theme/theme.h"

#include <QApplication>
#include <QEasingCurve>
#include <QGridLayout>
#include <QMouseEvent>
#include <QPainter>
#include <QToolButton>
#include <QVariantAnimation>

#include <algorithm>
#include <cmath>
#include <utility>

namespace cc::ui
{

namespace
{

constexpr int borderPx = 1;
constexpr qreal halfPixel = 0.5;
constexpr qint64 velocityWindowMs = 100; // the pointer's path over the last 100 ms gives the release velocity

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

/// The same inset the style gives a tool button's own panel, so the pill and the old fill match to the pixel.
QRectF pillFor(const QToolButton *button)
{
    return QRectF(button->geometry()).adjusted(halfPixel, halfPixel, -halfPixel, -halfPixel);
}

/// Keeps a pill (dragged or overshooting) inside the frame's border.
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
    m_grid->setContentsMargins(borderPx, borderPx, borderPx, borderPx);
    m_grid->setSpacing(0);
    connect(m_slide, &QVariantAnimation::valueChanged, this, [this] {
        update();
    });
    m_clock.start();
}

void SegmentFrame::setColumns(int columns)
{
    m_columns = columns;
}

QToolButton *SegmentFrame::addButton(const QString &text, const QString &accessible)
{
    auto *button = new QToolButton(this);
    button->setText(text);
    button->setAccessibleName(accessible);
    button->setCheckable(true);
    button->setAutoExclusive(true);
    button->setAutoRaise(true);
    button->setFont(m_theme->font(theme::TypeStyle::Body, true));
    button->installEventFilter(this);
    connect(button, &QToolButton::toggled, button, [this, button](bool on) {
        const bool strong = on || std::ranges::find(m_alwaysStrong, button) != m_alwaysStrong.end();
        button->setFont(m_theme->font(strong ? theme::TypeStyle::BodyStrong : theme::TypeStyle::Body, true));
        if (on) {
            slideTo(button);
        }
    });
    const int index = static_cast<int>(m_buttons.size());
    const int columns = m_columns > 0 ? m_columns : index + 1;
    m_grid->addWidget(button, index / columns, index % columns);
    m_buttons.push_back(button);
    return button;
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

const std::vector<QToolButton *> &SegmentFrame::buttons() const
{
    return m_buttons;
}

QRectF SegmentFrame::highlightRect() const
{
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
    return QRectF(rect()).adjusted(borderPx, borderPx, -borderPx, -borderPx);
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

/// The buttons see the pointer first; a press on the checked one may become a drag of the pill, and then the
/// button must not act on the release itself (it would re-check itself over the button the pill landed on).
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
            release(mouse);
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
    m_samples.clear();
    m_samples.push_back({m_pressPos, m_clock.elapsed()});
}

/// Past the start-drag distance the pill follows the pointer, kept inside the frame's border.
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
    const qint64 now = m_clock.elapsed();
    m_samples.push_back({pos, now});
    while (m_samples.size() > 2 && now - m_samples[1].ms > velocityWindowMs) {
        m_samples.erase(m_samples.begin());
    }
    update();
}

/// Where the pill's momentum would carry its centre decides the button; a short slow drag thus falls back.
void SegmentFrame::release(const QMouseEvent *event)
{
    const QToolButton *origin = m_pressed;
    m_pressed = nullptr;
    if (!m_dragPill.has_value()) {
        return;
    }
    const QPointF velocity = releaseVelocity(mapFromGlobal(event->globalPosition()));
    const QPointF centre = m_dragPill->center() + velocity * m_theme->motion(theme::Motion::FlickProjection);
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

/// Measured up to the release itself, so a pointer that stopped before letting go has no momentum left
/// (user 2026-12-03 "멈췄다고 놔도 더 멀리 간다"): only the path inside the window before the release counts.
QPointF SegmentFrame::releaseVelocity(QPointF at) const
{
    const qint64 now = m_clock.elapsed();
    const auto from = std::ranges::find_if(m_samples, [now](const Sample &sample) {
        return now - sample.ms <= velocityWindowMs;
    });
    if (from == m_samples.end()) {
        return {};
    }
    const qint64 ms = std::max<qint64>(now - from->ms, 1);
    return (at - from->pos) / static_cast<qreal>(ms);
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

void SegmentFrame::paintEvent(QPaintEvent * /*event*/)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const qreal radius = m_theme->shape(theme::Shape::ControlRadius).value_or(0.0) / 2.0;
    m_pill = highlightRect();
    if (m_pill.isValid()) { // the checked button draws no fill of its own (CopyCoachStyle leaves it to us)
        painter.setPen(Qt::NoPen);
        painter.setBrush(m_theme->color(theme::Token::SelectionColor));
        painter.drawRoundedRect(m_pill, radius, radius);
    }
    painter.setPen(QPen(m_theme->color(theme::Token::BorderColorEmphasis), 1.0)); // control border, like PE_Frame
    painter.setBrush(Qt::NoBrush);
    painter.drawRoundedRect(QRectF(rect()).adjusted(halfPixel, halfPixel, -halfPixel, -halfPixel), radius, radius);
}

} // namespace cc::ui
