// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/theme/ink.h"

#include "ui/theme/theme.h"

#include <QWidget>

namespace cc::ui
{

namespace
{

constexpr const char *roleProperty = "inkRole";
constexpr const char *tokenProperty = "inkToken";
constexpr const char *boundProperty = "inkBound";

void applyInk(QWidget *widget, const Theme &theme)
{
    const auto role = static_cast<QPalette::ColorRole>(widget->property(roleProperty).toInt());
    const auto token = static_cast<theme::Token>(widget->property(tokenProperty).toInt());
    QPalette palette = widget->palette();
    palette.setColor(role, theme.color(token));
    widget->setPalette(palette);
}

} // namespace

void bindInk(QWidget *widget, QPalette::ColorRole role, theme::Token token, const Theme &theme)
{
    widget->setProperty(roleProperty, static_cast<int>(role));
    widget->setProperty(tokenProperty, static_cast<int>(token));
    applyInk(widget, theme);
    if (!widget->property(boundProperty).toBool()) {
        widget->setProperty(boundProperty, true);
        QObject::connect(&theme, &Theme::changed, widget, [widget, &theme] {
            applyInk(widget, theme);
        });
    }
}

} // namespace cc::ui
