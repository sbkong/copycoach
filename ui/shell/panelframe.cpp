// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "ui/shell/panelframe.h"

#include "ui/theme/divider.h"
#include "ui/theme/theme.h"

#include <QBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QToolButton>
#include <QVBoxLayout>

namespace cc::ui
{

using theme::Spacing;
using theme::Token;

PanelChrome PanelChrome::flat()
{
    return PanelChrome{};
}

PanelHeader::PanelHeader(const QString &title, const Theme &theme, QWidget *parent)
    : QWidget(parent)
    , m_label(new QLabel(title, this))
    , m_collapse(new QToolButton(this))
{
    auto *layout = new QHBoxLayout(this);
    const int edge = theme.spacing(Spacing::ContentArea);
    const int control = theme.spacing(Spacing::Control);
    layout->setContentsMargins(edge, control, theme.spacing(Spacing::Unit), control); // a row like the today row
    m_label->setFont(theme.font(theme::TypeStyle::BodyStrong));
    layout->addWidget(m_label);
    layout->addStretch();
    m_collapse->setAutoRaise(true);
    m_collapse->setToolTip(tr("접기 · 보기 메뉴에서 다시 엽니다"));
    m_collapse->setAccessibleName(tr("%1 접기").arg(title));
    m_collapse->hide(); // until the shell gives it an icon
    layout->addWidget(m_collapse);
    setAccessibleName(title);
    connect(m_collapse, &QToolButton::clicked, this, &PanelHeader::collapseRequested);
}

void PanelHeader::setTitle(const QString &title)
{
    m_label->setText(title);
}

void PanelHeader::setCollapseIcon(const QIcon &icon)
{
    m_collapse->setIcon(icon);
    m_collapse->show();
}

PanelFrame::PanelFrame(const QString &title, const Theme &theme, QWidget *content, QWidget *parent)
    : QWidget(parent)
    , m_theme(&theme)
    , m_chrome(PanelChrome::flat())
    , m_header(new PanelHeader(title, theme, this))
    , m_headerRule(makeDivider(theme, this))
    , m_content(content)
    , m_rail(new QWidget(this))
    , m_expand(new QToolButton(m_rail))
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(m_header);
    layout->addWidget(m_headerRule);
    content->setParent(this);
    layout->addWidget(content, 1);
    m_expand->setAutoRaise(true);
    m_expand->setToolTip(tr("펴기"));
    m_expand->setAccessibleName(tr("%1 펴기").arg(title));
    m_rail->hide();
    layout->addWidget(m_rail);
    connect(m_header, &PanelHeader::collapseRequested, this, [this] {
        setCollapsed(true);
    });
    connect(m_expand, &QToolButton::clicked, this, [this] {
        setCollapsed(false);
    });
    applyTheme();
}

void PanelFrame::setCollapsible(Qt::DockWidgetArea area, const QIcon &fold, const QIcon &unfold)
{
    m_vertical = area == Qt::LeftDockWidgetArea || area == Qt::RightDockWidgetArea;
    m_header->setCollapseIcon(fold);
    m_expand->setIcon(unfold);
    // the unfold button sits where the fold button was: top of a side rail, right end of a bottom rail
    const auto direction = m_vertical ? QBoxLayout::TopToBottom : QBoxLayout::RightToLeft;
    if (auto *existing = qobject_cast<QBoxLayout *>(m_rail->layout())) {
        existing->setDirection(direction); // a dock moved to another edge (routine: inspector left, copy: right)
        return;
    }
    auto *rail = new QBoxLayout(direction, m_rail);
    rail->setContentsMargins(0, 0, 0, 0);
    rail->addWidget(m_expand);
    rail->addStretch();
}

void PanelFrame::setCollapsed(bool collapsed)
{
    if (collapsed == m_collapsed) {
        return;
    }
    m_collapsed = collapsed;
    m_header->setVisible(!collapsed && m_headerVisible);
    m_headerRule->setVisible(!collapsed && m_headerVisible);
    m_content->setVisible(!collapsed);
    m_rail->setVisible(collapsed);
    if (collapsed) {
        m_expandedMinimum = minimumSize(); // the shell's dock minimum width comes back on expand
        setMinimumSize(0, 0);
        const int rail = m_theme->spacing(Spacing::TargetMin);
        if (m_vertical) {
            setFixedWidth(rail);
        } else {
            setFixedHeight(rail);
        }
        return;
    }
    setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);
    setMinimumSize(m_expandedMinimum);
}

bool PanelFrame::isCollapsed() const
{
    return m_collapsed;
}

void PanelFrame::setHeaderVisible(bool visible)
{
    m_headerVisible = visible;
    m_header->setVisible(!m_collapsed && visible);
    m_headerRule->setVisible(!m_collapsed && visible);
}

PanelHeader *PanelFrame::header() const
{
    return m_header;
}

QWidget *PanelFrame::content() const
{
    return m_content;
}

void PanelFrame::applyTheme()
{
    setPalette(m_theme->palette(Surface::Panel));
    setAutoFillBackground(false); // paintEvent fills, so the radius can apply later
    update();
}

void PanelFrame::paintEvent(QPaintEvent * /*event*/)
{
    QPainter painter(this);
    const QColor fill = m_theme->color(Token::BackgroundContentColor); // one layer with the central area (선 2)
    if (m_chrome.radius > 0) {
        painter.setRenderHint(QPainter::Antialiasing);
        QPainterPath path;
        path.addRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), m_chrome.radius, m_chrome.radius);
        painter.fillPath(path, fill);
        return;
    }
    painter.fillRect(rect(), fill);
    if (m_chrome.border) {
        painter.setPen(m_theme->color(Token::BorderColorDefault));
        painter.drawRect(rect().adjusted(0, 0, -1, -1));
    }
}

namespace
{

/// The dock's own title bar, empty: the frame paints the header. A bare QWidget reports a size hint of -1,
/// which QDockWidget adds to its content hint, so every dock came out one pixel short of its content.
class NoTitleBar final : public QWidget
{
public:
    using QWidget::QWidget;
    [[nodiscard]] QSize sizeHint() const override
    {
        return {0, 0};
    }
};

} // namespace

QDockWidget *
makeDock(const QString &panelId, const QString &title, const Theme &theme, QWidget *content, QWidget *parent)
{
    auto *dock = new QDockWidget(title, parent);
    dock->setObjectName(panelId);
    auto *frame = new PanelFrame(title, theme, content, dock);
    dock->setTitleBarWidget(new NoTitleBar(dock));
    dock->setFeatures(QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetClosable);
    dock->setWidget(frame);
    return dock;
}

} // namespace cc::ui
