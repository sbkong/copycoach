// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/theme/divider.h"

#include "ui/theme/theme.h"

#include <QWidget>

namespace cc::ui
{

QWidget *makeDivider(const Theme &theme, QWidget *parent)
{
    auto *line = new QWidget(parent);
    line->setFixedHeight(1);
    line->setAutoFillBackground(true);
    QPalette palette = line->palette();
    palette.setColor(QPalette::Window, theme.color(theme::Token::BorderColorEmphasis));
    line->setPalette(palette);
    return line;
}

} // namespace cc::ui
