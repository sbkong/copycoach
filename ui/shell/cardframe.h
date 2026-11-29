// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#pragma once

#include <QWidget>

// The practice card (user 2026-11-29, mockup B 흐름 2): one rounded content-coloured surface on the canvas that
// holds the instrument panel and the score strip, so the chrome around it (today row, playback row) reads as
// chrome. Fluent's two-layer rule; radius and colours come from the theme.
namespace cc::ui
{

class Theme;

class CardFrame final : public QWidget
{
    Q_OBJECT
public:
    explicit CardFrame(const Theme &theme, QWidget *parent = nullptr);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    const Theme *m_theme;
};

} // namespace cc::ui
