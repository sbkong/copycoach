// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/shell/contentlayer.h"

#include "ui/theme/theme.h"

#include <QPainter>

namespace cc::ui
{

ContentLayer::ContentLayer(const Theme &theme, QWidget *parent)
    : QWidget(parent)
    , m_theme(&theme)
{
}

void ContentLayer::paintEvent(QPaintEvent * /*event*/)
{
    QPainter painter(this);
    painter.fillRect(rect(), m_theme->color(theme::Token::BackgroundContentColor));
}

} // namespace cc::ui
