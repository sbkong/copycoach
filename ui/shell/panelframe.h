// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include <QDockWidget>
#include <QWidget>

class QIcon;
class QLabel;
class QToolButton;

// Dock panel chrome (spike (d), components.md section 2.1): PanelChrome holds the only values that differ
// between the flat look and the JetBrains Islands look; PanelHeader is the custom title bar (title, collapse);
// PanelFrame paints the panel background and hosts the header + content. Islands stay on hold (TODO.md), so
// the chrome is flat for now but nothing outside this file knows.
namespace cc::ui
{

class Theme;

struct PanelChrome {
    int gap = 0;
    int radius = 0;
    bool border = false; // 선 2 (2026-12-03): the dock separator and the toolbar / status bar edges are the rules

    [[nodiscard]] static PanelChrome flat();
};

class PanelHeader final : public QWidget
{
    Q_OBJECT
public:
    PanelHeader(const QString &title, const Theme &theme, QWidget *parent = nullptr);

    void setTitle(const QString &title);
    /// The collapse button at the right edge (user 2026-11-27); the icon points where the dock folds away.
    void setCollapseIcon(const QIcon &icon);

signals:
    void collapseRequested();

private:
    QLabel *m_label;
    QToolButton *m_collapse;
};

class PanelFrame final : public QWidget
{
    Q_OBJECT
public:
    PanelFrame(const QString &title, const Theme &theme, QWidget *content, QWidget *parent = nullptr);

    [[nodiscard]] PanelHeader *header() const;
    [[nodiscard]] QWidget *content() const;
    void applyTheme();
    /// Collapsing (user 2026-11-27): the header's fold button shrinks the frame to a thin rail along the dock's
    /// edge that holds the unfold button; the icons point where the panel goes and comes back from.
    void setCollapsible(Qt::DockWidgetArea area, const QIcon &fold, const QIcon &unfold);
    void setCollapsed(bool collapsed);
    [[nodiscard]] bool isCollapsed() const;
    /// The caption row and its rule; off in the routine workspace (N 칠판 has none, user 2026-12-06).
    void setHeaderVisible(bool visible);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    const Theme *m_theme;
    PanelChrome m_chrome;
    PanelHeader *m_header;
    QWidget *m_headerRule; // under the header, edge to edge (선 2)
    QWidget *m_content;
    QWidget *m_rail;
    QToolButton *m_expand;
    bool m_vertical = true; // left / right dock: the rail is a column
    bool m_collapsed = false;
    bool m_headerVisible = true;
    QSize m_expandedMinimum;
};

/// A QDockWidget whose objectName is the panel id and whose title bar is a PanelHeader.
QDockWidget *
makeDock(const QString &panelId, const QString &title, const Theme &theme, QWidget *content, QWidget *parent);

} // namespace cc::ui
