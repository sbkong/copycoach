// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/theme/style.h"

#include "ui/theme/segmentframe.h"
#include "ui/theme/theme.h"

#include <QPainter>
#include <QPainterPath>
#include <QStyleFactory>
#include <QStyleOption>
#include <QStyleOptionToolButton>

namespace cc::ui
{

namespace
{

using theme::Shape;
using theme::Token;

constexpr qreal halfPixel = 0.5;
constexpr int chromeLineWidth = 1;
constexpr int wideSeparatorPx = 7; // a rule with three pixels of hold on either side

QRectF innerRect(const QRect &rect)
{
    return QRectF(rect).adjusted(halfPixel, halfPixel, -halfPixel, -halfPixel);
}

void fillRounded(QPainter *painter, const QRectF &rect, qreal radius, const QColor &fill, const QColor &outline)
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    QPainterPath path;
    path.addRoundedRect(rect, radius, radius);
    painter->fillPath(path, fill);
    if (outline.isValid()) {
        painter->setPen(QPen(outline, 1.0));
        painter->drawPath(path);
    }
    painter->restore();
}

} // namespace

CopyCoachStyle::CopyCoachStyle(const Theme &theme)
    : QProxyStyle(QStyleFactory::create(QStringLiteral("Fusion")))
    , m_theme(&theme)
{
}

qreal CopyCoachStyle::controlRadius() const
{
    // Shape token is a Swing arc (diameter); the corner radius is half of it (components.md section 0.1).
    return m_theme->shape(Shape::ControlRadius).value_or(0.0) / 2.0;
}

void CopyCoachStyle::drawControlPanel(const QStyleOption *option, QPainter *painter, bool raised) const
{
    const bool enabled = (option->state & State_Enabled) != 0;
    const Token fillToken = raised ? Token::BackgroundLayer3Color : Token::BackgroundInlineColor;
    const Token border = enabled ? Token::BorderColorEmphasis : Token::BorderColorDefault;
    fillRounded(painter, innerRect(option->rect), controlRadius(), m_theme->color(fillToken), m_theme->color(border));
    if (raised && enabled && (option->state & State_Sunken) != 0) {
        fillRounded(painter,
                    innerRect(option->rect),
                    controlRadius(),
                    m_theme->color(Token::BackgroundPressedColor),
                    QColor());
    } else if (raised && enabled && (option->state & State_MouseOver) != 0) {
        fillRounded(painter,
                    innerRect(option->rect),
                    controlRadius(),
                    m_theme->color(Token::BackgroundHoverColor),
                    QColor());
    }
}

void CopyCoachStyle::drawToolButtonPanel(const QStyleOption *option, QPainter *painter, const QWidget *widget) const
{
    const bool on = (option->state & State_On) != 0;
    const bool enabled = (option->state & State_Enabled) != 0;
    if (widget != nullptr && widget->property("accent").toBool()) { // the tray's ▶ (routine-chalk.html)
        fillRounded(painter,
                    innerRect(option->rect),
                    controlRadius(),
                    m_theme->color(Token::AccentColorDefault),
                    QColor());
        return;
    }
    if (widget != nullptr && qobject_cast<const SegmentFrame *>(widget->parentWidget()) != nullptr) {
        return; // the frame paints the marker oval; no hover or pressed fill may cover it (user 2026-12-06)
    }
    if (on) { // a selected choice is the selection colour, not the accent: the accent marks only the playhead
        fillRounded(painter, // and the play button (design review 2026-11-29, Fluent "accent sparingly")
                    innerRect(option->rect),
                    controlRadius(),
                    m_theme->color(Token::SelectionColor),
                    QColor());
        return;
    }
    if (!enabled) {
        return;
    }
    if ((option->state & State_Sunken) != 0) {
        fillRounded(painter,
                    innerRect(option->rect),
                    controlRadius(),
                    m_theme->color(Token::BackgroundPressedColor),
                    QColor());
    } else if ((option->state & State_MouseOver) != 0) {
        fillRounded(painter,
                    innerRect(option->rect),
                    controlRadius(),
                    m_theme->color(Token::BackgroundHoverColor),
                    QColor());
    }
}

void CopyCoachStyle::drawEdge(const QStyleOption *option, QPainter *painter, Qt::Edge edge) const
{
    painter->fillRect(option->rect, m_theme->color(Token::BackgroundCanvasColor));
    const QRect r = option->rect;
    const QColor line = m_theme->color(Token::BorderColorEmphasis); // the same line as makeDivider (선 2)
    if (edge == Qt::BottomEdge) {
        painter->fillRect(QRect(r.left(), r.bottom() - chromeLineWidth + 1, r.width(), chromeLineWidth), line);
    } else {
        painter->fillRect(QRect(r.left(), r.top(), r.width(), chromeLineWidth), line);
    }
}

void CopyCoachStyle::drawPrimitive(PrimitiveElement element,
                                   const QStyleOption *option,
                                   QPainter *painter,
                                   const QWidget *widget) const
{
    switch (element) {
    case PE_PanelButtonCommand:
        drawControlPanel(option, painter, true);
        return;
    case PE_Frame:
    case PE_FrameLineEdit:
        drawControlPanel(option, painter, false);
        return;
    case PE_PanelButtonTool:
        drawToolButtonPanel(option, painter, widget);
        return;
    case PE_FrameFocusRect: // no focus ring anywhere (user 2026-12-06: a box stayed on a clicked checkbox)
        return;
    case PE_PanelStatusBar:
        drawEdge(option, painter, Qt::TopEdge);
        return;
    case PE_IndicatorDockWidgetResizeHandle: // the rule between the central area and a dock
        if (widget != nullptr && widget->property(wideSeparatorsProperty).toBool()) {
            const QRect r = option->rect; // the rule in the middle, the hold around it left as it is
            const bool flat = r.width() > r.height();
            const QRect rule = flat ? QRect(r.left(), r.center().y(), r.width(), chromeLineWidth)
                                    : QRect(r.center().x(), r.top(), chromeLineWidth, r.height());
            painter->fillRect(rule, m_theme->color(Token::BorderColorEmphasis));
            return;
        }
        painter->fillRect(option->rect, m_theme->color(Token::BorderColorEmphasis));
        return;
    case PE_FrameDockWidget:
        painter->setPen(m_theme->color(Token::BorderColorEmphasis));
        painter->drawRect(option->rect.adjusted(0, 0, -1, -1));
        return;
    case PE_IndicatorToolBarSeparator:
        painter->fillRect(option->rect.adjusted(option->rect.width() / 2, 2, -option->rect.width() / 2, -2),
                          m_theme->color(Token::SeparatorColor));
        return;
    default:
        QProxyStyle::drawPrimitive(element, option, painter, widget);
    }
}

void CopyCoachStyle::drawControl(ControlElement element,
                                 const QStyleOption *option,
                                 QPainter *painter,
                                 const QWidget *widget) const
{
    if (element == CE_ToolBar) {
        drawEdge(option, painter, Qt::BottomEdge);
        return;
    }
    if (element == CE_MenuBarEmptyArea) {
        painter->fillRect(option->rect, m_theme->color(Token::BackgroundCanvasColor));
        return;
    }
    if (element == CE_ToolButtonLabel && (option->state & State_On) != 0
        && (widget == nullptr || qobject_cast<const SegmentFrame *>(widget->parentWidget()) == nullptr)) {
        // the chosen item is an ink fill (selection-color = accent-background-color-default, 2026-12-04), so its
        // label takes the colour that reads on it instead of the button text colour. A segment's chosen button
        // has no fill (an oval around it, N 칠판 2026-12-05): its label keeps the button text colour.
        if (const auto *button = qstyleoption_cast<const QStyleOptionToolButton *>(option)) {
            QStyleOptionToolButton onInk = *button;
            onInk.palette.setColor(QPalette::ButtonText, m_theme->color(Token::AccentContentColorOnBackground));
            QProxyStyle::drawControl(element, &onInk, painter, widget);
            return;
        }
    }
    QProxyStyle::drawControl(element, option, painter, widget);
}

int CopyCoachStyle::pixelMetric(PixelMetric metric, const QStyleOption *option, const QWidget *widget) const
{
    switch (metric) {
    case PM_DockWidgetSeparatorExtent:
        return widget != nullptr && widget->property(wideSeparatorsProperty).toBool() ? wideSeparatorPx
                                                                                      : chromeLineWidth;
    case PM_ToolBarItemMargin:
    case PM_ToolBarFrameWidth:
        return 0;
    case PM_ToolBarItemSpacing:
        return m_theme->spacing(theme::Spacing::Unit);
    case PM_FocusFrameHMargin:
    case PM_FocusFrameVMargin:
        return 0;
    default:
        return QProxyStyle::pixelMetric(metric, option, widget);
    }
}

QPalette CopyCoachStyle::standardPalette() const
{
    return m_theme->palette(Surface::Canvas);
}

} // namespace cc::ui
