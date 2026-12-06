// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/theme/divider.h"

#include "ui/theme/ink.h"
#include "ui/theme/theme.h"

#include <QPainter>
#include <QPen>
#include <QWidget>

namespace cc::ui
{

namespace
{

constexpr int titleRulePx = 2;
constexpr int dashedRuleHeight = 3;
constexpr qreal dashedPenWidth = 1.5;

QWidget *solidRule(const Theme &theme, QWidget *parent, int height)
{
    auto *line = new QWidget(parent);
    line->setFixedHeight(height);
    line->setAutoFillBackground(true);
    bindInk(line, QPalette::Window, theme::Token::BorderColorEmphasis, theme);
    return line;
}

class DashedRule final : public QWidget
{
public:
    explicit DashedRule(const Theme &theme, QWidget *parent)
        : QWidget(parent)
        , m_theme(&theme)
    {
        setFixedHeight(dashedRuleHeight);
    }

protected:
    void paintEvent(QPaintEvent * /*event*/) override
    {
        QPainter painter(this);
        QPen pen(m_theme->color(theme::Token::BorderColorEmphasis), dashedPenWidth);
        pen.setDashPattern(dashedPattern());
        painter.setPen(pen);
        const qreal y = height() / 2.0;
        painter.drawLine(QPointF(0, y), QPointF(width(), y));
    }

private:
    const Theme *m_theme;
};

} // namespace

QWidget *makeDivider(const Theme &theme, QWidget *parent)
{
    return solidRule(theme, parent, 1);
}

QWidget *makeTitleRule(const Theme &theme, QWidget *parent)
{
    return solidRule(theme, parent, titleRulePx);
}

QWidget *makeDashedRule(const Theme &theme, QWidget *parent)
{
    return new DashedRule(theme, parent);
}

// Dash and gap in pen widths: 3 px each at 1.5 px, like the mockup's CSS "1.5px dashed" (user 2026-12-06: Qt's
// DashLine dashes, 6 px, were too long).
const QList<qreal> &dashedPattern()
{
    static const QList<qreal> pattern{2.0, 2.0};
    return pattern;
}

} // namespace cc::ui
