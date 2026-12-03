// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include <QWidget>

// The routine's central area (user 2026-12-03, 선 2 "끝까지 이어지는 선"): one content-coloured layer under the
// chrome, its rows told apart by rules that run from edge to edge, instead of a card on the canvas. Painted,
// not palette-filled, so a theme switch repaints it.
namespace cc::ui
{

class Theme;

class ContentLayer final : public QWidget
{
    Q_OBJECT
public:
    explicit ContentLayer(const Theme &theme, QWidget *parent = nullptr);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    const Theme *m_theme;
};

} // namespace cc::ui
