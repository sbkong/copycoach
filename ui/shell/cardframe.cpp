// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/shell/cardframe.h"

#include "ui/theme/theme.h"

#include <QPainter>
#include <QPainterPath>

namespace cc::ui
{

namespace
{

constexpr qreal halfPixel = 0.5;

} // namespace

CardFrame::CardFrame(const Theme &theme, QWidget *parent)
    : QWidget(parent)
    , m_theme(&theme)
{
}

void CardFrame::paintEvent(QPaintEvent * /*event*/)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const qreal radius = m_theme->shape(theme::Shape::ButtonRadius).value_or(0.0);
    QPainterPath path;
    path.addRoundedRect(QRectF(rect()).adjusted(halfPixel, halfPixel, -halfPixel, -halfPixel), radius, radius);
    painter.fillPath(path, m_theme->color(theme::Token::BackgroundContentColor));
    painter.setPen(QPen(m_theme->color(theme::Token::BorderColorDefault), 1.0));
    painter.drawPath(path);
}

} // namespace cc::ui
