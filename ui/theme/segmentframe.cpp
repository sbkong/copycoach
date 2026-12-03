// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/theme/segmentframe.h"

#include "ui/theme/theme.h"

#include <QEasingCurve>
#include <QGridLayout>
#include <QPainter>
#include <QToolButton>
#include <QVariantAnimation>

namespace cc::ui
{

namespace
{

constexpr int borderPx = 1;
constexpr qreal halfPixel = 0.5;

/// Windows "Fast Out, Slow In" decelerate curve, cubic-bezier(0, 0, 0, 1) (guidelines.md 1.7).
QEasingCurve decelerate()
{
    QEasingCurve curve(QEasingCurve::BezierSpline);
    curve.addCubicBezierSegment(QPointF(0.0, 0.0), QPointF(0.0, 1.0), QPointF(1.0, 1.0));
    return curve;
}

/// The same inset the style gives a tool button's own panel, so the pill and the old fill match to the pixel.
QRectF pillFor(const QToolButton *button)
{
    return QRectF(button->geometry()).adjusted(halfPixel, halfPixel, -halfPixel, -halfPixel);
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
    m_slide->setEasingCurve(decelerate());
    connect(m_slide, &QVariantAnimation::valueChanged, this, [this] {
        update();
    });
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
    connect(button, &QToolButton::toggled, button, [this, button](bool on) {
        button->setFont(m_theme->font(on ? theme::TypeStyle::BodyStrong : theme::TypeStyle::Body, true));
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

const std::vector<QToolButton *> &SegmentFrame::buttons() const
{
    return m_buttons;
}

QRectF SegmentFrame::highlightRect() const
{
    if (m_slide->state() == QAbstractAnimation::Running) {
        return m_slide->currentValue().toRectF();
    }
    for (const QToolButton *button : m_buttons) {
        if (button->isChecked()) {
            return pillFor(button);
        }
    }
    return {};
}

/// The first check and a frame not shown yet (no geometry) snap instead. The OS "animations" flag is not
/// consulted: a Remote Desktop session reports it off while the user asked for this motion (2026-12-03).
void SegmentFrame::slideTo(const QToolButton *button)
{
    m_slide->stop();
    const int duration = m_theme->motion(theme::Motion::DurationFast);
    if (duration > 0 && isVisible() && m_pill.isValid()) {
        m_slide->setDuration(duration);
        m_slide->setStartValue(m_pill);
        m_slide->setEndValue(pillFor(button));
        m_slide->start();
    }
    update();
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
