// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/theme/segmentframe.h"

#include "ui/theme/theme.h"

#include <QGridLayout>
#include <QPainter>
#include <QToolButton>

namespace cc::ui
{

namespace
{

constexpr int borderPx = 1;
constexpr qreal halfPixel = 0.5;

} // namespace

SegmentFrame::SegmentFrame(const Theme &theme, QWidget *parent)
    : QWidget(parent)
    , m_theme(&theme)
    , m_grid(new QGridLayout(this))
{
    m_grid->setContentsMargins(borderPx, borderPx, borderPx, borderPx);
    m_grid->setSpacing(0);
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

void SegmentFrame::paintEvent(QPaintEvent * /*event*/)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const qreal radius = m_theme->shape(theme::Shape::ControlRadius).value_or(0.0) / 2.0;
    painter.setPen(QPen(m_theme->color(theme::Token::BorderColorEmphasis), 1.0)); // control border, like PE_Frame
    painter.setBrush(Qt::NoBrush);
    painter.drawRoundedRect(QRectF(rect()).adjusted(halfPixel, halfPixel, -halfPixel, -halfPixel), radius, radius);
}

} // namespace cc::ui
