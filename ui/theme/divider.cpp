// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/theme/divider.h"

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
    QPalette palette = line->palette();
    palette.setColor(QPalette::Window, theme.color(theme::Token::BorderColorEmphasis));
    line->setPalette(palette);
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
        painter.setPen(QPen(m_theme->color(theme::Token::BorderColorEmphasis), dashedPenWidth, Qt::DashLine));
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

} // namespace cc::ui
